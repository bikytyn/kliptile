#include "http.h"
#include "net.h"
#include <sys/time.h>

static constexpr size_t BLK = 1024; static UsbCh U[3]; static constexpr uint8_t MARK = 1;
bool Http::usb() { return cfg.usb; }
void usb_init() { for (int i = 0; i < 3; i++) { U[i].id = '0' + i; if (cfg.usb && i < 2) U[i].buf = (uint8_t *)malloc(BLK); U[i].setTimeout(3000); } }

static void ack(char ch, uint8_t seq) { uint8_t m[5] = {MARK, 'A', (uint8_t)ch, (uint8_t)('a' + seq), '\n'}; Serial.write(m, 5); }
int UsbCh::take(uint8_t *b, size_t k) {
  if (n == pos) return got >= len ? -1 : 0;
  __sync_synchronize(); if (k > (size_t)(n - pos)) k = n - pos; memcpy(b, buf + pos, k); pos += k; got += k;
  if (pos == n) { n = pos = 0; __sync_synchronize(); ack(id, seq); } return k;
}
// Frames from the bridge (little endian): 01 'H' ch seq status:u16 length:u32 epoch:u32 | 01 'D' ch seq n:u16 data
bool usb_rx(uint8_t b) {
  static uint8_t hd[14]; static uint8_t k = 0; static uint16_t left = 0, at = 0; static UsbCh *to = nullptr; static uint32_t t = 0;
  if ((k || left) && millis() - t > 1000) k = left = 0;      // a broken frame must not swallow the line for ever
  t = millis();
  if (left) { if (to) to->buf[at++] = b; if (!--left) { UsbCh &u = U[hd[2] - '0']; if (to) { __sync_synchronize(); to->n = at; } else if (hd[3] == 'a' + u.seq) ack(hd[2], u.seq); to = nullptr; } return true; }
  if (!k) { if (b != MARK) return false; hd[k++] = b; return true; }
  hd[k++] = b;
  if ((k == 2 && b != 'H' && b != 'D') || (k == 3 && (b < '0' || b > '2'))) { k = 0; return true; }
  if (k < 4 || k < (hd[1] == 'H' ? 14 : 6)) return true;
  k = 0; UsbCh &u = U[hd[2] - '0']; bool mine = hd[3] == 'a' + u.seq; uint16_t v = hd[4] | hd[5] << 8;
  if (hd[1] == 'D') { left = v; at = 0; to = mine && u.buf && !u.n && v <= BLK ? &u : nullptr; return true; }
  if (!mine) return true; uint32_t ln, ep; memcpy(&ln, hd + 6, 4); memcpy(&ep, hd + 10, 4);
  if (ep > 1700000000 && labs((long)(time(nullptr) - ep)) > 2) { timeval tv = {(time_t)ep, 0}; settimeofday(&tv, nullptr); }
  u.len = ln; __sync_synchronize(); u.status = v; return true;
}

int Http::open(const String &path, bool post, uint32_t tmo) {
  if (usb()) {
    UsbCh &u = U[ch]; static uint8_t cnt[3]; uint8_t s = cnt[ch] = (cnt[ch] + 1) % 26; u.seq = 99; delay(1); u.status = 0; u.len = u.got = 0; u.n = u.pos = 0; __sync_synchronize(); u.seq = s;
    String m; m.reserve(path.length() + 12); m += (char)MARK; m += 'Q'; m += u.id; m += (char)('a' + s); m += post ? " POST " : " GET "; m += path; m += '\n'; Serial.write(m.c_str(), m.length());
    uint32_t t = millis(); while (!u.status) { if (millis() - t > tmo) return -1; delay(2); } return u.status == 599 ? -1 : u.status;
  }
  if (WiFi.status() != WL_CONNECTED) return -1; PrinterCfg p; cfg_active(p); if (!p.host[0]) return -1;
  h.setReuse(true); h.setTimeout(min<uint32_t>(tmo, 60000)); h.setConnectTimeout(3000);
  if (!h.begin(c, String("http://") + p.host + ":" + p.port + path)) return -1;
  if (p.key[0]) h.addHeader("X-Api-Key", p.key);
  return post ? h.POST("") : h.GET();
}
int Http::read(uint8_t *b, size_t n) { if (usb()) return U[ch].take(b, n); int r = h.getStreamPtr() ? h.getStreamPtr()->read(b, n) : -1; return r > 0 ? r : 0; }
Stream &Http::stream() { if (usb()) return U[ch]; WiFiClient *s = h.getStreamPtr(); Stream &r = s ? (Stream &)*s : (Stream &)c; r.setTimeout(3000); return r; }
String Http::body() {
  if (!usb()) return h.getString();
  String r; UsbCh &u = U[ch]; if (!u.buf || !r.reserve(u.len)) return r; uint8_t b[128]; uint32_t t = millis(); int k;
  while ((k = u.take(b, sizeof b)) >= 0) if (k) { r.concat((const char *)b, k); t = millis(); } else if (millis() - t > 4000) break; else delay(1);
  return r;
}
void Http::end() { if (!usb()) h.end(); else U[ch].seq = 99; }

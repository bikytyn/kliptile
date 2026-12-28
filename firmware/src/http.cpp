#include "http.h"
#include "net.h"
#include <sys/time.h>

static constexpr size_t BLK = 1024; static UsbCh U[3]; static constexpr uint8_t MARK = 1;
bool Http::usb() { return cfg.usb; }
void usb_init() { for (int i = 0; i < 3; i++) { U[i].id = '0' + i; if (cfg.usb && i < 2) U[i].buf = (uint8_t *)malloc(BLK); U[i].setTimeout(3000); } }

static uint16_t crc(const uint8_t *b, size_t n, uint16_t c = 0xFFFF) { while (n--) { c ^= *b++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1; } return c; }
static void ack(char ch, uint8_t seq, uint8_t idx) { char m[16]; m[0] = MARK; sprintf(m + 1, "A%c%c%02x", ch, 'a' + seq, idx); sprintf(m + 6, "*%04x\n", crc((uint8_t *)m + 1, 5)); Serial.write((uint8_t *)m, 12); }
int UsbCh::take(uint8_t *b, size_t k) {
  if (n == pos) return got >= len ? -1 : 0;
  __sync_synchronize(); if (k > (size_t)(n - pos)) k = n - pos; memcpy(b, buf + pos, k); pos += k; got += k;
  if (pos == n) { uint8_t i = next - 1; n = pos = 0; __sync_synchronize(); ack(id, seq, i); } return k;
}
// The serial line may lose bytes (a CH340 on a busy USB bus does), so every message has a CRC and is repeated until it is confirmed.
// To the bridge:   01 text '*' crc:4 hex '\n', text = "Q" ch seq id:8 hex " GET|POST " path | "A" ch seq block:2 hex
// From the bridge: 01 'K' ch seq crc (request received) | 01 'H' ch seq 0 status:u16 length:u32 epoch:u32 crc | 01 'D' ch seq block n:u16 data crc
bool usb_rx(uint8_t b) {
  static uint8_t hd[17]; static uint8_t k = 0; static uint16_t left = 0, at = 0, n = 0, c = 0, got = 0; static UsbCh *to = nullptr; static uint32_t t = 0;
  if ((k || left) && millis() - t > 300) k = left = 0;       // a broken frame must not swallow the line for ever
  t = millis();
  if (left) {
    if (at < n) { if (to) to->buf[at] = b; c = crc(&b, 1, c); at++; } else got = got >> 8 | b << 8;
    if (--left) return true;
    UsbCh &u = U[hd[2] - '0']; if (got != c || hd[3] != 'a' + u.seq) return true;
    if (to) { u.next++; __sync_synchronize(); u.n = n; } else if (!u.buf || (!u.n && hd[4] == (uint8_t)(u.next - 1))) ack(hd[2], u.seq, hd[4]);   // already read, only the confirmation got lost
    return true;
  }
  if (!k) { if (b != MARK) return false; hd[k++] = b; return true; }
  hd[k++] = b;
  if ((k == 2 && b != 'H' && b != 'D' && b != 'K') || (k == 3 && (b < '0' || b > '2'))) { k = 0; return true; }
  int need = hd[1] == 'H' ? 17 : hd[1] == 'D' ? 7 : 6; if (k < 4 || k < need) return true;
  k = 0; UsbCh &u = U[hd[2] - '0']; bool mine = hd[3] == 'a' + u.seq;
  if (hd[1] == 'D') { n = hd[5] | hd[6] << 8; if (!n || n > BLK) return true; left = n + 2; at = 0; c = crc(hd + 1, 6); to = mine && u.buf && !u.n && hd[4] == u.next ? &u : nullptr; return true; }
  if (!mine || crc(hd + 1, need - 3) != (hd[need - 2] | hd[need - 1] << 8)) return true;
  u.heard = true; if (hd[1] == 'K') return true;
  uint32_t ln, ep; memcpy(&ln, hd + 7, 4); memcpy(&ep, hd + 11, 4);
  if (ep > 1700000000 && labs((long)(time(nullptr) - ep)) > 2) { timeval tv = {(time_t)ep, 0}; settimeofday(&tv, nullptr); }
  if (!u.status) { u.len = ln; __sync_synchronize(); u.status = hd[5] | hd[6] << 8; }
  ack(hd[2], u.seq, 0); return true;
}

int Http::open(const String &path, bool post, uint32_t tmo) {
  if (usb()) {
    UsbCh &u = U[ch]; static uint8_t cnt[3]; uint8_t s = cnt[ch] = (cnt[ch] + 1) % 26; u.seq = 99; delay(1); u.status = 0; u.len = u.got = 0; u.n = u.pos = 0; u.next = 1; u.heard = false; __sync_synchronize(); u.seq = s;
    char x[20]; String m; m.reserve(path.length() + 32); snprintf(x, sizeof x, "\1Q%c%c%08x ", u.id, 'a' + s, (unsigned)esp_random()); m = x; m += post ? "POST " : "GET "; m += path;
    snprintf(x, sizeof x, "*%04x\n", crc((const uint8_t *)m.c_str() + 1, m.length() - 1)); m += x; uint32_t t = millis(), ls = t - 1000;
    while (!u.status) { if (millis() - t > tmo) return -1; if (!u.heard && millis() - ls > 400) { ls = millis(); Serial.write(m.c_str(), m.length()); } delay(2); }   // the bridge knows a repeated request by its id and runs it once
    return u.status == 599 ? -1 : u.status;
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

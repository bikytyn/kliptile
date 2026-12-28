#include "net.h"
#include "http.h"
#include <Arduino.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <time.h>
#include "rom/miniz.h"
#include <esp_partition.h>

Cfg cfg; lv_image_dsc_t thumbImg;
static State st; static SemaphoreHandle_t mx; static QueueHandle_t q;
struct Cmd { Act a; float v; char s[96]; };
static char toastTxt[80]; static bool toastErr; static volatile bool toastNew = false; static volatile bool wantFiles = true; static volatile bool cmdBusy = false;
#define LOCK xSemaphoreTake(mx, portMAX_DELAY)
#define UNLOCK xSemaphoreGive(mx)

// ---- nastaveni -------------------------------------------------------------
static const char *pk(const char *k, int i) { static char b[8]; if (!i) return k; snprintf(b, sizeof b, "%s%d", k, i); return b; }   // tiskarna 0 ma klice bez cisla
void cfg_load() {
  Preferences p; if (!p.begin("displej", true)) return;
  p.getString("ssid", cfg.ssid, sizeof cfg.ssid); p.getString("pass", cfg.pass, sizeof cfg.pass);
  for (int i = 0; i < NPRN; i++) {
    PrinterCfg &c = cfg.prn[i]; p.getString(pk("host", i), c.host, sizeof c.host); p.getString(pk("key", i), c.key, sizeof c.key);
    p.getString(pk("name", i), c.name, sizeof c.name); c.port = p.getUShort(pk("port", i), 7125);
  }
  cfg.act = min<uint8_t>(p.getUChar("act", 0), NPRN - 1); cfg.inv = p.getBool("inv"); cfg.usb = p.getBool("usb"); prefs.rot = p.getBool("rot"); prefs.en = p.getBool("en", true);
  prefs.bright = constrain(p.getUChar("jas", 100), 10, 100); prefs.led = min<uint8_t>(p.getUChar("led", 40), 100); prefs.autoBright = p.getBool("auto");
  prefs.dim = min<uint8_t>(p.getUChar("dim", 2), sizeof DIM_MIN - 1); prefs.off = min<uint8_t>(p.getUChar("off", 3), sizeof OFF_MIN - 1);
  prefs.snd = min<uint8_t>(p.getUChar("snd", 0), 3); prefs.click = p.getBool("click"); prefs.night = p.getBool("night", true); prefs.tz = min<uint8_t>(p.getUChar("tz", 0), NTZ - 1); p.end();
}
void cfg_save() {
  Preferences p; p.begin("displej", false); p.putString("ssid", cfg.ssid); p.putString("pass", cfg.pass);
  for (int i = 0; i < NPRN; i++) {
    const PrinterCfg &c = cfg.prn[i]; if (i && !c.host[0] && !p.isKey(pk("host", i))) continue;
    p.putString(pk("host", i), c.host); p.putString(pk("key", i), c.key); p.putString(pk("name", i), c.name); p.putUShort(pk("port", i), c.port);
  }
  p.putUChar("act", cfg.act); p.putBool("usb", cfg.usb); p.putBool("en", prefs.en); p.putUChar("snd", prefs.snd); p.putBool("click", prefs.click); p.putBool("night", prefs.night); p.putUChar("tz", prefs.tz);
  p.putUChar("jas", prefs.bright); p.putUChar("led", prefs.led); p.putUChar("dim", prefs.dim); p.putUChar("off", prefs.off); p.putBool("auto", prefs.autoBright); p.putBool("rot", prefs.rot); p.putBool("inv", cfg.inv); p.end();
}
void cfg_active(PrinterCfg &p) { LOCK; p = cfg.prn[cfg.act]; UNLOCK; }
bool app_host(PrinterCfg &p, const char *t) {
  if (!strncmp(t, "http://", 7)) t += 7; snprintf(p.host, sizeof p.host, "%s", t); char *c = strchr(p.host, '/'); if (c) *c = 0;
  p.port = 7125; if ((c = strchr(p.host, ':'))) { *c = 0; int v = atoi(c + 1); if (v > 0 && v < 65536) p.port = v; } return p.host[0];
}

// ---- pomocne ------------------------------------------------------------------
static void say(const char *t, bool err) { strlcpy(toastTxt, t, sizeof toastTxt); toastErr = err; toastNew = true; }
bool net_toast(char *t, size_t n, bool &err) { if (!toastNew) return false; strlcpy(t, toastTxt, n); err = toastErr; toastNew = false; return true; }
void net_get(State &o) { LOCK; o = st; UNLOCK; o.busy = cmdBusy; if (!cfg.usb && WiFi.status() == WL_CONNECTED) { strlcpy(o.ip, WiFi.localIP().toString().c_str(), sizeof o.ip); o.rssi = WiFi.RSSI(); } ota_state(o); }
static String enc(const char *s, bool slash = false) {
  String r; r.reserve(strlen(s) * 2); char b[4];
  for (; *s; s++) if (isalnum((uint8_t)*s) || strchr("-_.~", *s) || (slash && *s == '/')) r += *s; else { snprintf(b, 4, "%%%02X", (uint8_t)*s); r += b; }
  return r;
}
static int get(Http &h, const String &path, JsonDocument &d, JsonDocument *filter = nullptr) {
  int r = h.open(path);
  if (r > 0) { String body = h.body(); DeserializationError e = filter ? deserializeJson(d, body, DeserializationOption::Filter(*filter)) : deserializeJson(d, body); if (e && r == 200) r = -2; }
  h.end(); return r;
}

// ---- nahled: postupne dekodovani PNG 300x300 -> THUMB x THUMB bez velkych bufferu ------------
// Hotovy obrazek lezi v oddilu spiffs a kresli se primo z flash (setri 66 kB RAM, prezije restart).
static const esp_partition_t *part; static const uint8_t *mapd; static constexpr size_t TOFF = 4096, TMAX = THUMB * THUMB * 2;
static constexpr uint32_t TMAGIC = 0x54484D32; struct THead { uint32_t magic; uint16_t w, h; char name[120]; };
static constexpr size_t SOFF = (TOFF + TMAX + 4095) & ~4095, SLEN = 8192, SHDR = 64; static constexpr int SLOTS = 32; static constexpr uint32_t SMAGIC = 0x53544831;
struct SHead { uint32_t magic, key, modified; int32_t est; uint16_t w, h; };          // male nahledy pro seznam, prezijou restart
static const SHead *slot(int i) { return (const SHead *)(mapd + SOFF + i * SLEN); }
static uint32_t fkey(const char *s) { uint32_t h = 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
static int slotFind(const FileItem &f) { uint32_t k = fkey(f.path); for (int i = 0; i < SLOTS; i++) if (slot(i)->magic == SMAGIC && slot(i)->key == k && slot(i)->modified == f.modified) return i; return -1; }
static void thumbDesc(int w, int h) {
  thumbImg = {}; thumbImg.header.magic = LV_IMAGE_HEADER_MAGIC; thumbImg.header.cf = LV_COLOR_FORMAT_RGB565;
  thumbImg.header.w = w; thumbImg.header.h = h; thumbImg.header.stride = w * 2; thumbImg.data = mapd + TOFF; thumbImg.data_size = w * h * 2;
}
static void thumbInit() {
  part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr); spi_flash_mmap_handle_t hd;
  if (part && esp_partition_mmap(part, 0, part->size & ~0xFFFF, SPI_FLASH_MMAP_DATA, (const void **)&mapd, &hd) != ESP_OK) mapd = nullptr;
}
volatile uint8_t thumbState = 0, wantMem = 0; volatile bool reThumb = false; uint8_t *bigBuf;
struct Png {                     // zmensi obrazek na policko THUMB x THUMB plosnym prumerem, rohy zaobli podle karty
  uint32_t w = 0, h = 0, ow = 0, oh = 0; int bpp = 0; uint8_t *cur = nullptr, *prev = nullptr; uint32_t *acc = nullptr; size_t pos = 0, base = TOFF; uint32_t y = 0; int T = THUMB, R = 10;
  bool begin() {
    uint32_t m = max(w, h); if (!w || !h) return false; ow = m > T ? max(1u, w * T / m) : w; oh = m > T ? max(1u, h * T / m) : h;
    size_t n = w * bpp + 1; cur = (uint8_t *)calloc(n, 1); prev = (uint8_t *)calloc(n, 1); acc = (uint32_t *)calloc(ow * 3, 4); return cur && prev && acc;
  }
  ~Png() { free(cur); free(prev); free(acc); }
  void add(const uint8_t *c, uint32_t wy) {
    static const uint8_t B[3] = {0x10, 0x14, 0x16}; uint32_t ox = 0, a = 0;
    for (uint32_t x = 0; x < w; x++, c += bpp) {
      uint32_t al = bpp == 4 ? c[3] : 255, v[3], e = a + ow; for (int k = 0; k < 3; k++) v[k] = (c[k] * al + B[k] * (255 - al)) / 255;
      while (a < e) { uint32_t lim = (ox + 1) * w, t = min(e, lim), wt = (t - a) * wy; for (int k = 0; k < 3; k++) acc[ox * 3 + k] += v[k] * wt; a = t; if (a == lim) ox++; }
    }
  }
  void out(uint32_t j) {
    uint16_t o[THUMB]; uint32_t dv = w * h; int fy = (T - (int)oh) / 2 + j; static const uint8_t K[3] = {0x18, 0x1D, 0x20};
    for (uint32_t x = 0; x < ow; x++) {
      uint32_t p[3]; for (int k = 0; k < 3; k++) p[k] = acc[x * 3 + k] / dv;
      int fx = (T - (int)ow) / 2 + x; float dx = fx < R ? R - fx - .5f : fx >= T - R ? fx - (T - R) + .5f : 0, dy = fy < R ? R - fy - .5f : fy >= T - R ? fy - (T - R) + .5f : 0;
      if (dx > 0 && dy > 0) { float cov = constrain(R + .5f - sqrtf(dx * dx + dy * dy), 0.f, 1.f); for (int k = 0; k < 3; k++) p[k] = p[k] * cov + K[k] * (1 - cov); }
      o[x] = (p[0] >> 3) << 11 | (p[1] >> 2) << 5 | (p[2] >> 3);
    }
    esp_partition_write(part, base + j * ow * 2, o, ow * 2); memset(acc, 0, ow * 12);
  }
  void row() {
    size_t n = w * bpp; uint8_t t = cur[0], *c = cur + 1, *p = prev + 1;
    for (size_t i = 0; i < n; i++) {
      int a = i >= (size_t)bpp ? c[i - bpp] : 0, b = p[i], d = i >= (size_t)bpp ? p[i - bpp] : 0, v = 0;
      if (t == 1) v = a; else if (t == 2) v = b; else if (t == 3) v = (a + b) / 2;
      else if (t == 4) { int e = a + b - d, pa = abs(e - a), pb = abs(e - b), pc = abs(e - d); v = pa <= pb && pa <= pc ? a : pb <= pc ? b : d; }
      c[i] += v;
    }
    uint32_t a = y * oh, e = a + oh; while (a < e) { uint32_t j = a / h, lim = (j + 1) * h, z = min(e, lim); add(c, z - a); a = z; if (a == lim) out(j); }
    y++; uint8_t *z = cur; cur = prev; prev = z; pos = 0;
  }
  void feed(const uint8_t *d, size_t n) { size_t need = w * bpp + 1; while (n && y < h) { size_t k = min(n, need - pos); memcpy(cur + pos, d, k); pos += k; d += k; n -= k; if (pos == need) row(); } }
};
static bool rd(Http &s, uint8_t *b, size_t n) {
  uint32_t t = millis(); while (n) { int k = s.read(b, n); if (k < 0) return false; if (k > 0) { b += k; n -= k; t = millis(); } else { if (millis() - t > 4000) return false; delay(2); } } return true;
}
static uint32_t be(const uint8_t *b) { return b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; }
// Stahne PNG a zmenseny zapise do oddilu na base + hdr; oblast base..base+len predtim smaze
static bool decode(const String &path, size_t base, size_t hdr, size_t len, int side, int rad, uint16_t &ow, uint16_t &oh) {
  Http h(0); if (h.open("/server/files/gcodes/" + enc(path.c_str(), true)) != 200) { h.end(); return false; }
  Http &s = h; uint8_t b[29]; bool ok = false; Png p; p.base = base + hdr; p.T = side; p.R = rad; int step = 0, tsv = 9;
  uint8_t *dict = bigBuf; auto *inf = (tinfl_decompressor *)malloc(sizeof(tinfl_decompressor)); auto *in = (uint8_t *)malloc(1024);
  if (inf && dict && in && rd(s, b, 8) && be(b) == 0x89504E47 && rd(s, b, 25)) {
    p.w = be(b + 8); p.h = be(b + 12); int ct = b[17]; p.bpp = ct == 6 ? 4 : ct == 2 ? 3 : 0;
    if (b[16] == 8 && p.bpp && !b[20] && p.w <= 400 && (step = 1) && p.begin() && (step = 2) && esp_partition_erase_range(part, base, len) == ESP_OK) {
      tinfl_init(inf); size_t dp = 0; tinfl_status ts = TINFL_STATUS_NEEDS_MORE_INPUT;
      while (ts != TINFL_STATUS_DONE && ts >= 0 && rd(s, b, 8)) {
        uint32_t len = be(b); bool idat = !memcmp(b + 4, "IDAT", 4); if (!memcmp(b + 4, "IEND", 4)) break;
        while (len) {
          size_t k = min<uint32_t>(len, 1024); if (!rd(s, in, k)) { len = 0; ts = TINFL_STATUS_FAILED; break; } len -= k; if (!idat) continue;
          const uint8_t *ip = in; size_t left = k;
          do {
            size_t il = left, ol = TINFL_LZ_DICT_SIZE - dp;
            ts = tinfl_decompress(inf, ip, &il, dict, dict + dp, &ol, TINFL_FLAG_HAS_MORE_INPUT | TINFL_FLAG_PARSE_ZLIB_HEADER);
            ip += il; left -= il; p.feed(dict + dp, ol); dp = (dp + ol) & (TINFL_LZ_DICT_SIZE - 1);
          } while (ts == TINFL_STATUS_HAS_MORE_OUTPUT || (left && ts >= 0 && ts != TINFL_STATUS_DONE));
        }
        if (ts != TINFL_STATUS_FAILED && !rd(s, b, 4)) break;
      }
      ok = p.y == p.h; tsv = ts; step = 3;
    }
  }
  ow = p.ow; oh = p.oh;
  Serial.printf("nahled %s: %s, pamet %d%d%d, radku %u/%u krok %d stav %d (volno %u, nejvetsi blok %u)\n", path.c_str(), ok ? "ok" : "chyba", !!dict, !!inf, !!in, p.y, p.h, step, tsv, ESP.getFreeHeap(), ESP.getMaxAllocHeap());
  free(inf); free(in); h.end(); return ok;
}
static bool loadThumb(const String &path) {
  if (!mapd) return false; const THead *old = (const THead *)mapd;
  if (!reThumb && old->magic == TMAGIC && !strncmp(old->name, path.c_str(), sizeof old->name)) { thumbDesc(old->w, old->h); return true; }
  THead t = {TMAGIC}; if (!decode(path, 0, TOFF, SOFF, THUMB, 10, t.w, t.h)) return false;
  strlcpy(t.name, path.c_str(), sizeof t.name); esp_partition_write(part, 0, &t, sizeof t); thumbDesc(t.w, t.h); return true;
}

// ---- cteni stavu ---------------------------------------------------------------------------
static struct { String file, thumb; int tries = 0; uint32_t tryT = 0; float lh = 0, flh = 0, oh = 0; int est = 0; uint32_t b0 = 0, b1 = 0; } meta;
static void loadMeta(Http &h, const String &file) {
  meta = {}; meta.file = file;
  uint32_t t = millis(); if (thumbState == 3) { thumbState = 1; while (thumbState == 1 && millis() - t < 1000) delay(10); }
  thumbState = 0; if (!file.length()) return;
  JsonDocument f, d; JsonObject r = f["result"].to<JsonObject>(); for (const char *k : {"layer_height", "first_layer_height", "object_height", "estimated_time", "gcode_start_byte", "gcode_end_byte"}) r[k] = true;
  r["thumbnails"][0]["width"] = true; r["thumbnails"][0]["relative_path"] = true;
  if (get(h, "/server/files/metadata?filename=" + enc(file.c_str()), d, &f) != 200) return;
  JsonObject m = d["result"]; meta.lh = m["layer_height"] | 0.f; meta.flh = m["first_layer_height"] | meta.lh; meta.oh = m["object_height"] | 0.f;
  meta.est = m["estimated_time"] | 0; meta.b0 = m["gcode_start_byte"] | 0; meta.b1 = m["gcode_end_byte"] | 0;
  int best = 0; String bp; for (JsonObject t : m["thumbnails"].as<JsonArray>()) { int w = t["width"] | 0; if (w <= 300 && w > best) { best = w; bp = t["relative_path"].as<String>(); } }
  int sl = file.lastIndexOf('/'); if (sl > 0) bp = file.substring(0, sl + 1) + bp;
  if (best >= 48) meta.thumb = bp;
}
static void smallFill() {             // napoji ulozene nahledy na soubory v seznamu (st.files meni jen tahle uloha)
  if (!mapd) return; FileThumb t[MAX_FILES] = {};
  for (int i = 0; i < st.nfiles; i++) { int k = slotFind(st.files[i]); if (k >= 0) t[i] = {slot(k)->w ? mapd + SOFF + k * SLEN + SHDR : nullptr, (uint8_t)slot(k)->w, (uint8_t)slot(k)->h, slot(k)->est}; }
  LOCK; if (memcmp(t, st.ft, sizeof t)) { memcpy(st.ft, t, sizeof t); st.thumbRev++; } UNLOCK;
}
static bool smallStep(Http &h) {     // doplni jeden chybejici maly nahled; false = vse hotovo
  static uint32_t none[MAX_FILES]; static int nn = 0; static uint32_t nt = 0; if (!mapd) return false;
  if (millis() - nt > 600000) { nt = millis(); nn = 0; memset(none, 0, sizeof none); }                  // soubory bez nahledu zkusi znovu po 10 min
  for (int i = 0; i < st.nfiles; i++) {
    const FileItem &f = st.files[i]; uint32_t key = fkey(f.path) ^ f.modified; bool skip = slotFind(f) >= 0; for (int k = 0; k < min(nn, MAX_FILES) && !skip; k++) skip = none[k] == key; if (skip) continue;
    JsonDocument q, d; q["result"]["estimated_time"] = true; q["result"]["thumbnails"][0]["width"] = true; q["result"]["thumbnails"][0]["relative_path"] = true;
    int r = get(h, String("/server/files/metadata?filename=") + enc(f.path), d, &q); if (r < 0) return true;
    int best = 0; String bp; for (JsonObject t : d["result"]["thumbnails"].as<JsonArray>()) { int w = t["width"] | 0; if (w <= 400 && (best < STHUMB ? w > best : w >= STHUMB && w < best)) { best = w; bp = t["relative_path"].as<String>(); } }
    int use = -1; for (int k = 0; k < SLOTS && use < 0; k++) { bool live = false; if (slot(k)->magic == SMAGIC) for (int n = 0; n < st.nfiles && !live; n++) live = slotFind(st.files[n]) == k; if (!live) use = k; }
    SHead sh = {SMAGIC, fkey(f.path), f.modified, d["result"]["estimated_time"] | 0}; bool ok = false;
    if (best && use >= 0) {
      const char *sl = strrchr(f.path, '/'); if (sl) bp = String(f.path).substring(0, sl + 1 - f.path) + bp;
      wantMem = 1; while (wantMem == 1) delay(5); h.drop();                    // buffer zustane pujceny, dokud neni hotovy cely seznam
      ok = decode(bp, SOFF + use * SLEN, SHDR, SLEN, STHUMB, 10, sh.w, sh.h);
    }
    if (ok) { esp_partition_write(part, SOFF + use * SLEN, &sh, sizeof sh); smallFill(); } else none[nn++ % MAX_FILES] = key;
    return true;
  }
  return false;
}
static void loadFiles(Http &h) {
  if (h.open("/server/files/list?root=gcodes") == 200) {                       // seznam se cte po polozkach, vejde se i dlouhy
    static FileItem top[MAX_FILES]; int n = 0; Stream &s = h.stream(); JsonDocument f, d; f["path"] = true; f["modified"] = true;
    if (s.find("[")) do {
      if (deserializeJson(d, s, DeserializationOption::Filter(f))) break;
      const char *p = d["path"] | ""; uint32_t m = d["modified"].as<double>(); if (!*p || strlen(p) >= sizeof top[0].path) continue;
      int i = n < MAX_FILES ? n++ : MAX_FILES; if (i == MAX_FILES) { if (top[MAX_FILES - 1].modified >= m) continue; i = MAX_FILES - 1; }
      while (i && top[i - 1].modified < m) { top[i] = top[i - 1]; i--; }
      strlcpy(top[i].path, p, sizeof top[i].path); top[i].modified = m;
    } while (s.findUntil(",", "]"));
    LOCK; bool ch = n != st.nfiles; for (int i = 0; i < n && !ch; i++) ch = st.files[i].modified != top[i].modified || strcmp(st.files[i].path, top[i].path); if (ch || !st.filesRev) { memcpy(st.files, top, sizeof top); st.nfiles = n; st.filesRev++; } UNLOCK; smallFill();
  }
  h.drop();
}
static MacroList macs[2]; static int macN = 0; static volatile bool wantMac = true;
static void loadMacros(Http &h) {                          // jmena se vybiraji primo z proudu, odpoved muze mit pres 10 kB
  if (h.open("/printer/objects/list") != 200) { h.end(); return; }
  MacroList &m = macs[macN ^ 1]; m.n = 0; Stream &s = h.stream();
  while (m.n < MAX_MACROS && s.findUntil("\"gcode_macro ", "]")) {
    char b[64]; int n = s.readBytesUntil('"', b, sizeof b - 1); b[n] = 0; if (!n || n >= (int)sizeof m.name[0] || *b == '_') continue;   // _NAZEV je v Klipperu zvykem pro skryta makra
    for (char *c = b; *c; c++) *c = toupper(*c); if (!strcmp(b, "PAUSE") || !strcmp(b, "RESUME") || !strcmp(b, "CANCEL_PRINT")) continue;
    int i = m.n++; while (i && strcmp(m.name[i - 1], b) > 0) { strcpy(m.name[i], m.name[i - 1]); i--; } strcpy(m.name[i], b);
  }
  h.drop(); bool ch = m.n != macs[macN].n; for (int i = 0; i < m.n && !ch; i++) ch = strcmp(m.name[i], macs[macN].name[i]);
  if (ch) { LOCK; macN ^= 1; st.mac = &macs[macN]; st.macRev++; UNLOCK; }
}
static void hhmm(char *b, time_t t) { struct tm m; localtime_r(&t, &m); strftime(b, 6, "%H:%M", &m); }
static bool klippyInfo(Http &h) {
  JsonDocument d; int r = get(h, "/printer/info", d); LOCK; st.link = r > 0 ? LINK_KLIPPER : LINK_MOONRAKER;
  strlcpy(st.message, d["result"]["state_message"] | (r > 0 ? L("Klipper se spouští, nebo je tiskárna vypnutá.", "Klipper is starting or the printer is off.") : ""), sizeof st.message); UNLOCK; return r > 0;
}
static String hist, hstat; static int hel = 0;
static void poll(Http &h, int &fails) {
  static const char *Q = "/printer/objects/query?print_stats&webhooks&virtual_sdcard=progress,file_position&extruder=temperature,target,can_extrude&heater_bed=temperature,target&fan=speed&toolhead=homed_axes&gcode_move=speed_factor,extrude_factor,homing_origin,gcode_position";
  JsonDocument d; int r = get(h, Q, d);
  if (r != 200) { if (++fails >= 2) klippyInfo(h); return; }
  fails = 0; JsonObject s = d["result"]["status"];
  if (strcmp(s["webhooks"]["state"] | "", "ready")) { LOCK; st.link = LINK_KLIPPER; strlcpy(st.message, s["webhooks"]["state_message"] | "", sizeof st.message); UNLOCK; return; }
  String file = s["print_stats"]["filename"] | ""; const char *ps = s["print_stats"]["state"] | "standby"; int el = s["print_stats"]["print_duration"] | 0.f;
  if (!file.length()) {                                 // po zapnuti: ukaz posledni tisk z historie
    if (!hstat.length()) {
      JsonDocument f, j; JsonObject k = f["result"]["jobs"][0].to<JsonObject>(); for (const char *n : {"filename", "status", "exists", "print_duration"}) k[n] = true;
      if (get(h, "/server/history/list?limit=1&order=desc", j, &f) == 200) { JsonObject o = j["result"]["jobs"][0]; hstat = o["status"] | "none"; hist = (o["exists"] | false) ? (o["filename"] | "") : ""; hel = o["print_duration"] | 0.f; }
      else hstat = "none";
    }
    file = hist; el = hel; ps = !file.length() ? "standby" : hstat == "completed" ? "complete" : "cancelled";
  } else hstat = "";
  if (file != meta.file || reThumb) loadMeta(h, file);
  if (meta.thumb.length() && thumbState == 0 && meta.tries < 6 && (!meta.tries || millis() - meta.tryT > 4000)) { meta.tries++; h.drop(); wantMem = 1; while (wantMem == 1) delay(5); if (loadThumb(meta.thumb)) thumbState = 3; wantMem = 0; reThumb = false; meta.tryT = millis(); }
  float pr = s["virtual_sdcard"]["progress"] | 0.f; uint32_t pos = s["virtual_sdcard"]["file_position"] | 0;
  if (meta.b1 > meta.b0) pr = pos <= meta.b0 ? 0 : min(1.f, (float)(pos - meta.b0) / (meta.b1 - meta.b0));
  LOCK;
  st.link = LINK_OK; st.message[0] = 0; strlcpy(st.file, file.c_str(), sizeof st.file); st.elapsed = el; st.progress = pr;
  st.ps = !strcmp(ps, "printing") ? PS_PRINTING : !strcmp(ps, "paused") ? PS_PAUSED : !strcmp(ps, "complete") ? PS_COMPLETE : !strcmp(ps, "cancelled") ? PS_CANCELLED : !strcmp(ps, "error") ? PS_ERROR : PS_IDLE;
  float rs = meta.est ? meta.est - el : -1, rf = pr > .02f ? el / pr - el : -1;
  // Odhad ze sliceru je presnejsi nez podil prectenych bajtu (ten u konce hlasil 4 min misto 14); bajty az kdyz slicer dojde
  float sf = max(.1f, s["gcode_move"]["speed_factor"] | 1.f); st.remaining = rs > 60 ? rs / sf : rf > 0 ? (meta.est ? min(rf, 600.f) : rf) : -1;
  if (meta.est && st.remaining >= 0 && el > 0) st.progress = min(.99f, el / (el + (float)st.remaining));   // procenta podle casu, at sedi se zbyvajicim
  st.noz = s["extruder"]["temperature"] | 0.f; st.nozT = s["extruder"]["target"] | 0.f; st.canExtrude = s["extruder"]["can_extrude"] | false;
  st.bed = s["heater_bed"]["temperature"] | 0.f; st.bedT = s["heater_bed"]["target"] | 0.f; st.fan = s["fan"]["speed"] | 0.f;
  const char *ax = s["toolhead"]["homed_axes"] | ""; st.homedXY = strchr(ax, 'x') && strchr(ax, 'y'); st.homedZ = strchr(ax, 'z');
  JsonObject g = s["gcode_move"]; st.x = g["gcode_position"][0] | 0.f; st.y = g["gcode_position"][1] | 0.f; st.z = g["gcode_position"][2] | 0.f;
  st.zofs = g["homing_origin"][2] | 0.f; st.speed = lroundf((g["speed_factor"] | 1.f) * 100); st.flow = lroundf((g["extrude_factor"] | 1.f) * 100);
  if (meta.lh > 0 && meta.oh > 0) { st.layers = lroundf((meta.oh - meta.flh) / meta.lh) + 1; int l = lroundf((st.z - meta.flh) / meta.lh) + 1; if (el < 1) st.layer = 0; else if (l >= st.layer || l < st.layer - 3) st.layer = constrain(l, 1, st.layers); }
  else st.layers = 0;
  time_t now = time(nullptr); if (now > 1700000000) { hhmm(st.clock, now); if (st.remaining >= 0) hhmm(st.eta, now + st.remaining); else st.eta[0] = 0; }
  UNLOCK;
}
// ---- Wi-Fi a hlavni smycka site ------------------------------------------------------------------
static ScanItem nets[MAX_SCAN]; static volatile bool wantScan = false, wantJoin = false, wantReset = false; static char joinS[33], joinP[65];
static void doScan() {
  if (WiFi.status() != WL_CONNECTED) WiFi.disconnect(); int r = WiFi.scanNetworks(), n = 0;
  for (int i = 0; i < r; i++) {
    ScanItem it; strlcpy(it.ssid, WiFi.SSID(i).c_str(), sizeof it.ssid); it.rssi = WiFi.RSSI(i); it.lock = WiFi.encryptionType(i) != WIFI_AUTH_OPEN; if (!it.ssid[0]) continue;
    bool dup = false; for (int k = 0; k < n; k++) dup |= !strcmp(nets[k].ssid, it.ssid); if (dup || n == MAX_SCAN) continue; nets[n++] = it;      // vysledky jsou serazene od nejsilnejsi
  }
  WiFi.scanDelete(); LOCK; st.nets = nets; st.nscan = n; st.scan = 2; UNLOCK;
}
static bool join(const char *s, const char *p, uint32_t ms) {
  WiFi.disconnect(); delay(100); WiFi.begin(s, *p ? p : nullptr); uint32_t t = millis(); while (WiFi.status() != WL_CONNECTED && millis() - t < ms && !wantScan) delay(100); return WiFi.status() == WL_CONNECTED;
}
void app_wifi_scan() { LOCK; st.scan = 1; UNLOCK; wantScan = true; }
void app_wifi_set(const char *s, const char *p) { strlcpy(joinS, s, sizeof joinS); strlcpy(joinP, p, sizeof joinP); wantJoin = true; }
const PrinterCfg &app_printer(int i) { return cfg.prn[i]; }
int app_printer_cur() { return cfg.act; }
void app_printer_set(int i, const PrinterCfg &p) { bool same = !strcmp(cfg.prn[i].host, p.host) && cfg.prn[i].port == p.port && !strcmp(cfg.prn[i].key, p.key); LOCK; cfg.prn[i] = p; UNLOCK; cfg_save(); if (i == cfg.act && !same) wantReset = true; }
void app_printer_use(int i) { LOCK; cfg.act = i; UNLOCK; cfg_save(); wantReset = true; }
bool app_usb() { return cfg.usb; }
void app_usb_set(bool on) { cfg.usb = on; cfg_save(); delay(50); ESP.restart(); }
static void setLink(Link l) { LOCK; st.link = l; UNLOCK; }
static void pollTask(void *) {
  Http h(0); int fails = 0; uint32_t lastF = 0, lost = 0;
  for (;;) {
    if (netPause) { delay(200); continue; }
    if (wantReset) {                              // jina tiskarna: zapomen vse z te predchozi
      wantReset = false; h.drop(); fails = 0; hist = hstat = ""; meta.file = "\x01"; wantFiles = wantMac = true;
      LOCK; st.ps = PS_IDLE; st.file[0] = 0; st.nfiles = 0; st.filesRev++; st.link = LINK_MOONRAKER; macs[macN ^= 1].n = 0; st.mac = &macs[macN]; st.macRev++; UNLOCK;
    }
    if (!cfg.usb) {
      if (wantScan) { wantScan = false; doScan(); lost = 0; continue; }
      if (wantJoin) {
        wantJoin = false; h.drop(); LOCK; st.link = LINK_WIFI; strlcpy(st.ssid, joinS, sizeof st.ssid); UNLOCK;
        if (join(joinS, joinP, 15000)) { LOCK; strlcpy(cfg.ssid, joinS, sizeof cfg.ssid); strlcpy(cfg.pass, joinP, sizeof cfg.pass); UNLOCK; cfg_save(); say(L("Wi-Fi připojena", "Wi-Fi connected"), false); }
        else { say(L("Nepřipojeno, zkontroluj heslo", "Not connected, check the password"), true); LOCK; strlcpy(st.ssid, cfg.ssid, sizeof st.ssid); UNLOCK; if (cfg.ssid[0]) join(cfg.ssid, cfg.pass, 10000); else WiFi.disconnect(); }
        memset(joinP, 0, sizeof joinP); lost = 0; continue;
      }
      if (!cfg.ssid[0]) { setLink(LINK_NOCONF); delay(200); continue; }
      if (WiFi.status() != WL_CONNECTED) { setLink(LINK_WIFI); if (millis() - lost > 15000 || !lost) { lost = millis(); WiFi.disconnect(); WiFi.begin(cfg.ssid, cfg.pass[0] ? cfg.pass : nullptr); } delay(250); continue; }
      lost = millis(); if (!cfg.prn[cfg.act].host[0]) { setLink(LINK_NOHOST); delay(200); continue; }
    }
    uint32_t t = millis(); poll(h, fails);
    if (st.link != LINK_MOONRAKER && (wantFiles || millis() - lastF > 60000)) { wantFiles = false; lastF = millis(); loadFiles(h); }
    if (wantMac && st.link == LINK_OK) { wantMac = false; loadMacros(h); }
    if (st.link == LINK_OK && (!meta.thumb.length() || thumbState == 3 || meta.tries >= 6)) { if (!smallStep(h)) { if (wantMem) wantMem = 0; } }
    int32_t w = 700 - (int32_t)(millis() - t); w = w > 50 ? w : 50; while (w > 0 && !wantScan && !wantJoin && !wantReset) { delay(50); w -= 50; }
  }
}

// ---- prikazy ---------------------------------------------------------------------------------------
static void cmdTask(void *) {
  Cmd m; char g[200];
  for (;;) {
    xQueueReceive(q, &m, portMAX_DELAY);
    if (m.a == ACT_SET_NOZ || m.a == ACT_SET_BED || m.a == ACT_SPEED || m.a == ACT_FLOW || m.a == ACT_FAN) { static Cmd nx; while (xQueuePeek(q, &nx, 0) && nx.a == m.a) xQueueReceive(q, &m, 0); }   // rychle klepani: staci poslat posledni hodnotu
    g[0] = 0; String path; const char *ok = nullptr;
    LOCK; bool act = st.ps == PS_PRINTING || st.ps == PS_PAUSED; UNLOCK;
    static const char *J = "SAVE_GCODE_STATE NAME=_displej\nG91\nG1 %c%.2f F%d\nRESTORE_GCODE_STATE NAME=_displej";
    switch (m.a) {
      case ACT_PAUSE: path = "/printer/print/pause"; ok = L("Pozastavuji tisk", "Pausing"); break;
      case ACT_RESUME: path = "/printer/print/resume"; ok = L("Pokračuji v tisku", "Resuming"); break;
      case ACT_CANCEL: path = "/printer/print/cancel"; ok = L("Tisk zrušen", "Print cancelled"); break;
      case ACT_START: if (!act) path = "/printer/print/start?filename=" + enc(m.s); ok = L("Tisk spuštěn", "Print started"); break;
      case ACT_RESTART: path = "/printer/firmware_restart"; ok = L("Restartuji Klipper", "Restarting Klipper"); break;
      case ACT_SET_NOZ: snprintf(g, sizeof g, "SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d", (int)m.v); break;
      case ACT_SET_BED: snprintf(g, sizeof g, "SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=%d", (int)m.v); break;
      case ACT_PREHEAT_PLA: case ACT_PREHEAT_PETG: if (!act) { bool pla = m.a == ACT_PREHEAT_PLA; snprintf(g, sizeof g, "SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\nSET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=%d", pla ? 220 : 240, pla ? 60 : 70); ok = pla ? L("Nahřívám na PLA", "Heating for PLA") : L("Nahřívám na PETG", "Heating for PETG"); } break;
      case ACT_COOLDOWN: if (!act) { strcpy(g, "TURN_OFF_HEATERS"); ok = L("Ohřev vypnutý", "Heaters off"); } break;
      case ACT_JOG_X: case ACT_JOG_Y: if (!act) snprintf(g, sizeof g, J, m.a == ACT_JOG_X ? 'X' : 'Y', m.v, 6000); break;
      case ACT_JOG_Z: if (!act) snprintf(g, sizeof g, J, 'Z', m.v, 600); break;
      case ACT_HOME: if (!act) strcpy(g, "G28"); break;
      case ACT_EXTRUDE: if (!act) snprintf(g, sizeof g, "SAVE_GCODE_STATE NAME=_displej\nM83\nG1 E%.1f F300\nRESTORE_GCODE_STATE NAME=_displej", m.v); break;
      case ACT_FAN: snprintf(g, sizeof g, "M106 S%d", (int)lroundf(m.v * 2.55f)); break;
      case ACT_SPEED: snprintf(g, sizeof g, "M220 S%d", (int)m.v); break;
      case ACT_ZOFS: snprintf(g, sizeof g, "SET_GCODE_OFFSET Z_ADJUST=%.3f MOVE=1", m.v); break;
      case ACT_FLOW: snprintf(g, sizeof g, "M221 S%d", (int)m.v); break;
      case ACT_MACRO: strlcpy(g, m.s, sizeof g); ok = L("Makro doběhlo", "Macro finished"); break;
      default: break;
    }
    if (g[0]) path = "/printer/gcode/script?script=" + enc(g);
    if (!path.length()) { if (act) say(L("Teď to nejde, tiskne se", "Not while printing"), true); continue; }
    if (!cfg.usb && WiFi.status() != WL_CONNECTED) { say(L("Bez spojení", "No connection"), true); continue; }
    cmdBusy = true;
    { Http h(1); uint32_t t0 = millis(); int r = h.open(path, true, m.a == ACT_MACRO ? 600000 : 60000);
      if (r == 200) { if (ok) say(ok, false); }
      else if (r > 0) { JsonDocument d; deserializeJson(d, h.body()); String e = d["error"]["message"] | L("Klipper příkaz odmítl", "Klipper rejected the command"); int a = e.indexOf("'message': '"); if (a >= 0) { e = e.substring(a + 12); int z = e.indexOf('\''); if (z > 0) e = e.substring(0, z); } say(e.c_str(), true); }
      else if (millis() - t0 > 50000) say(L("Příkaz stále běží", "Still running"), false);
      else say(L("Tiskárna neodpověděla", "The printer did not answer"), true);
      h.drop(); }
    cmdBusy = false;
  }
}
static void stopTask(void *) {                    // mimo frontu: ta muze minuty cekat na dobehnuti prikazu
  { Http h(2); int r = -1; for (int i = 0; i < 3 && r != 200; i++) { r = h.open("/printer/emergency_stop", true, 3000); h.drop(); } say(r == 200 ? L("Nouzově zastaveno", "Emergency stop done") : L("Zastavení se nepovedlo!", "Emergency stop failed!"), true); }
  vTaskDelete(nullptr);
}
void app_action(Act a, float v, const char *s) {
  if (a == ACT_ESTOP) { ui_trim(); if (xTaskCreatePinnedToCore(stopTask, "stop", 5000, nullptr, 3, nullptr, 0) != pdPASS) say(L("Zastavení se nepovedlo!", "Emergency stop failed!"), true); return; }
  if (a == ACT_REFRESH_MACROS) { wantMac = true; return; }
  if (a == ACT_REFRESH_FILES) { wantFiles = true; return; }
  Cmd m; m.a = a; m.v = v; strlcpy(m.s, s ? s : "", sizeof m.s); if (xQueueSend(q, &m, 0) != pdTRUE) say(L("Počkej na dokončení", "Wait for the last command"), true);
}
void net_tz() { setenv("TZ", TZS[prefs.tz].rule, 1); tzset(); }
void net_start() {
  thumbInit();
  mx = xSemaphoreCreateMutex(); q = xQueueCreate(6, sizeof(Cmd));
  usb_init(); strlcpy(st.ssid, cfg.ssid, sizeof st.ssid);
  if (cfg.usb) { WiFi.mode(WIFI_OFF); st.link = LINK_MOONRAKER; }
  else { WiFi.persistent(false); WiFi.setHostname("kliptile"); WiFi.mode(WIFI_STA); WiFi.setSleep(false); WiFi.setAutoReconnect(false); configTzTime(TZS[prefs.tz].rule, "pool.ntp.org", "time.google.com"); }
  net_tz();
  xTaskCreatePinnedToCore(pollTask, "poll", 9000, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(cmdTask, "cmd", 6000, nullptr, 1, nullptr, 0);
}

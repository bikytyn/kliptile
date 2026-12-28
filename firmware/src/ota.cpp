// Firmware update from a browser. The server runs only while the update screen is open and the address contains a one-time code.
// Written by hand instead of WebServer.h, whose upload parser waits for ever when the sender disappears.
#include "net.h"
#include <Arduino.h>
#include <WiFi.h>
#include <Update.h>

volatile bool netPause = false;
static WiFiServer *srv; static WiFiClient cl; static uint8_t state = 0; static uint16_t code = 0; static int bad = 0; static bool wantOff = false;
static uint32_t size = 0, got = 0, last = 0, bye = 0; static char hd[80]; static int hn = 0; static uint8_t *buf; static constexpr size_t BUF = 1436;
static bool first = true, ours = false, post = false, busy = false, conn = false; static uint32_t len = 0;
static const char HTML[] PROGMEM = R"(<!doctype html><meta charset=utf-8><meta name=viewport content="width=device-width"><title>KlipTile</title>
<style>body{background:#0d1012;color:#f2f5f4;font:16px system-ui;max-width:420px;margin:12vh auto;padding:0 20px}input,button{display:block;width:100%;box-sizing:border-box;padding:14px;margin:14px 0;border:0;border-radius:12px;background:#181d20;color:inherit;font:inherit}button{background:#34d399;color:#06281d;font-weight:600}</style>
<h2>KlipTile )" KT_VERSION R"(</h2><form id=u><input type=file id=f accept=.bin required><button>Upload</button></form><p id=s></p>
<script>u.onsubmit=async e=>{e.preventDefault();s.textContent='Uploading, watch the display...';try{s.textContent=await(await fetch(location.pathname,{method:'POST',body:f.files[0]})).text()}catch(x){s.textContent='Connection lost: '+x}}</script>)";

static void reply(int c, const char *type, const char *body) {
  cl.printf("HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nConnection: close\r\n\r\n", c, c == 200 ? "OK" : "Error", type, (unsigned)strlen_P(body)); cl.write_P(body, strlen_P(body));
}
static void done() { cl.stop(); hn = 0; first = true; busy = conn = false; }
static void finish(bool ok) {
  free(buf); buf = nullptr; netPause = false; if (!ok) Update.abort(); state = ok ? 3 : 4; Serial.printf("ota %s, %u of %u B, error %u\n", ok ? "ok" : "failed", got, size, Update.getError());
  reply(ok ? 200 : 500, "text/plain", ok ? "Done, the display is restarting." : "Update failed, the old firmware stays."); done(); if (ok) bye = millis();
}
static void begin(bool expect) {
  static State s; net_get(s); bool act = s.ps == PS_PRINTING || s.ps == PS_PAUSED;
  if (act || len < 100000 || state == 3) { reply(act ? 409 : 400, "text/plain", act ? "Not while printing." : "This is not a firmware file."); done(); return; }
  size = len; got = 0; netPause = true; ui_trim(); buf = (uint8_t *)malloc(BUF); state = 2; busy = true; if (!buf || !Update.begin(size)) { finish(false); return; }
  if (expect) cl.print("HTTP/1.1 100 Continue\r\n\r\n");
}
static void head() {                       // request line and headers, whatever has arrived so far
  static bool expect = false;
  while (cl.available()) {
    char c = cl.read(); if (c == '\r') continue; if (c != '\n') { if (hn < (int)sizeof hd - 1) hd[hn++] = c; continue; } hd[hn] = 0; int n = hn; hn = 0;
    if (first) { first = false; len = 0; expect = false; char w[24]; post = !strncmp(hd, "POST ", 5); snprintf(w, sizeof w, "%s /%04d ", post ? "POST" : "GET", code); ours = !strncmp(hd, w, strlen(w)); if (!ours && !strstr(hd, "favicon") && ++bad > 20) wantOff = true; }
    else if (!strncasecmp(hd, "Content-Length:", 15)) len = strtoul(hd + 15, nullptr, 10);
    else if (!strncasecmp(hd, "Expect:", 7)) expect = true;
    else if (!n) { if (!ours) { reply(404, "text/plain", "404"); done(); } else if (post) begin(expect); else { reply(200, "text/html", HTML); done(); } return; }
  }
}
void app_ota(bool on) {
  if (!on) { wantOff = srv && state != 3; return; }
  wantOff = false; if (srv || cfg.usb) return; code = esp_random() % 10000; bad = 0; state = 1; got = 0; size = 0; srv = new WiFiServer(80); srv->begin();
}
void ota_tick() {
  if (bye && millis() - bye > 1200) ESP.restart(); if (!srv) return;
  if (wantOff) { if (busy) finish(false); done(); srv->end(); delete srv; srv = nullptr; state = 0; wantOff = false; return; }
  if (!conn) { cl = srv->available(); if (!cl) return; conn = true; last = millis(); hn = 0; first = true; }
  if (!busy) { if (cl.available()) { last = millis(); head(); } else if (millis() - last > 3000 || !cl.connected()) done(); return; }
  uint32_t t = millis();
  while (cl.available() && got < size && millis() - t < 40) {
    int k = cl.read(buf, min<uint32_t>(BUF, size - got)); if (k <= 0) break; last = millis(); if (Update.write(buf, k) != (size_t)k) { finish(false); return; } got += k;
  }
  if (got >= size) finish(Update.end()); else if (millis() - last > 10000 || (!cl.connected() && !cl.available())) finish(false);
}
void ota_state(State &s) { s.ota = state; s.otaPct = size ? (uint64_t)got * 100 / size : 0; s.otaCode = code; }

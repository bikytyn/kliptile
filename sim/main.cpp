// Simulator: vykresli stavy UI do surovych RGB565 souboru
#include "ui.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <string>
static uint32_t now = 0; static uint16_t fb[480 * 320]; static bool pr = false; static int px, py;
static std::string out;
static const char *AN[] = {"PAUSE","RESUME","CANCEL","START","SET_NOZ","SET_BED","PLA","PETG","COOLDOWN","JOG_X","JOG_Y","JOG_Z","HOME","EXTRUDE","FAN","SPEED","ZOFS","RESTART","FILES","FLOW","ESTOP","MACRO","MACROS"};
void app_action(Act a, float v, const char *s) { printf("  akce %s %.2f %s\n", AN[a], v, s ? s : ""); }
void app_prefs() { printf("  nastaveni jas %d auto %d rot %d dim %d off %d led %d\n", prefs.bright, prefs.autoBright, prefs.rot, prefs.dim, prefs.off, prefs.led); }
static PrinterCfg prn[NPRN]; static int act = 0; static bool usb = false; static State *cs; static ScanItem nets[] = {{"Workshop", -48, true}, {"Attic", -61, true}, {"Guest", -70, false}, {"Printer AP", -83, true}};
void app_wifi_scan() { puts("  hledani wifi"); }
void app_wifi_set(const char *a, const char *b) { printf("  wifi '%s' heslo '%s'\n", a, b); }
const PrinterCfg &app_printer(int i) { return prn[i]; } int app_printer_cur() { return act; }
void app_printer_set(int i, const PrinterCfg &p) { prn[i] = p; printf("  tiskarna %d '%s' %s:%d klic %d\n", i, p.name, p.host, p.port, (int)strlen(p.key)); }
void app_printer_use(int i) { act = i; printf("  pouzit %d\n", i); }
bool app_host(PrinterCfg &p, const char *t) { snprintf(p.host, sizeof p.host, "%s", t); p.port = 7125; char *c = strchr(p.host, ':'); if (c) { *c = 0; p.port = atoi(c + 1); } return true; }
bool app_usb() { return usb; } void app_usb_set(bool on) { usb = on; } void app_ota(bool on) { printf("  ota %d\n", on); } void app_beep() { puts("  pip"); } bool app_low() { return false; }
static void run(int ms) { for (int i = 0; i < ms; i += 5) { now += 5; lv_timer_handler(); } }
static void tap(int x, int y) { printf("tap %d,%d\n", x, y); px = x; py = y; pr = true; run(80); pr = false; run(80); }
static int nav(int i) { return 5 + i * 52 + 26; }
static void key(int row, float x) { tap(5 + x * 47, 99 + row * 43 + 20); }
static void shot(const char *n) { run(700); FILE *f = fopen((out + "/" + n + ".raw").c_str(), "wb"); fwrite(fb, 1, sizeof fb, f); fclose(f); }
int main(int c, char **v) {
  out = v[1]; lv_init(); lv_tick_set_cb([]() -> uint32_t { return now; });
  lv_display_t *d = lv_display_create(480, 320); lv_display_set_buffers(d, fb, nullptr, sizeof fb, LV_DISPLAY_RENDER_MODE_DIRECT);
  lv_display_set_flush_cb(d, [](lv_display_t *d, const lv_area_t *, uint8_t *) { lv_display_flush_ready(d); });
  lv_indev_t *in = lv_indev_create(); lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(in, [](lv_indev_t *, lv_indev_data_t *d) { d->point.x = px; d->point.y = py; d->state = pr ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED; });
  lv_indev_set_long_press_time(in, 600); prefs.en = c > 3 && !strcmp(v[3], "en"); strcpy(prn[0].name, "Ender-3 V2"); strcpy(prn[0].host, "192.168.1.50"); prn[0].port = 7125;
  ui_init();
  static uint8_t th[THUMB * THUMB * 2]; static lv_image_dsc_t im = {}; FILE *f = fopen(v[2], "rb");
  if (f) { fread(th, 1, sizeof th, f); fclose(f); im.header.magic = LV_IMAGE_HEADER_MAGIC; im.header.cf = LV_COLOR_FORMAT_RGB565; im.header.w = im.header.h = THUMB; im.header.stride = THUMB * 2; im.data = th; im.data_size = sizeof th; }
  State s; ui_update(s); shot("00-wifi");
  s.link = LINK_KLIPPER; strcpy(s.message, "mcu 'mcu': Unable to connect. Once the underlying issue is corrected, use the FIRMWARE_RESTART command."); ui_update(s); shot("01-chyba");
  s.link = LINK_OK; strcpy(s.clock, "23:12"); s.noz = 24.3; s.bed = 22.9; ui_update(s); shot("02-klid");
  strcpy(s.file, "keychain.gcode"); ui_set_thumb(&im); s.ps = PS_COMPLETE; s.elapsed = 1279; s.noz = 183; s.nozT = 220; s.bed = 57; s.bedT = 60; ui_update(s); shot("03-hotovo");
  tap(26, nav(1)); ui_update(s); shot("04-pohyb-nenajeto"); tap(100, 150);
  s.homedXY = s.homedZ = true; s.x = 115; s.y = 115; s.z = 10; s.canExtrude = true; ui_update(s); shot("05-pohyb"); tap(100, 150); tap(150, 90); tap(410, 60); tap(320, 60);
  tap(26, nav(2)); shot("06-teploty"); tap(240, 220); tap(100, 220); tap(300, 285); tap(430, 285);
  const char *n[] = {"camera_bracket_v4.gcode", "keychain.gcode", "temperature_tower.gcode", "pressure_advance.gcode", "first_layer_test.gcode", "a_very_long_file_name_to_check_that_it_is_shortened_0.20mm_PETG.gcode", "hub_holder.gcode"};
  s.nfiles = 7; for (int i = 0; i < 7; i++) strcpy(s.files[i].path, n[i]); s.filesRev = 1; ui_update(s);
  static uint8_t sm[7 * 56 * 56 * 2]; f = fopen("build/small.raw", "rb"); if (f) { fread(sm, 1, sizeof sm, f); fclose(f); }
  for (int i = 0; i < 6; i++) { s.files[i].modified = 1798000000 - i * 200000; s.ft[i] = {i == 4 ? nullptr : sm + i * 6272, 56, 56, 1200 + i * 1500}; } s.filesRev = 2; s.thumbRev = 1; ui_update(s);
  tap(26, nav(3)); shot("07-soubory"); tap(250, 60); shot("08-potvrzeni"); tap(320, 212);
  strcpy(s.file, "camera_bracket_v4.gcode"); s.ps = PS_PRINTING; s.progress = .374; s.elapsed = 2100; s.remaining = 3540; s.layer = 14; s.layers = 133; strcpy(s.eta, "00:11"); s.noz = 205.2; s.nozT = 205; s.bed = 60; s.bedT = 60; s.fan = .8; ui_update(s); shot("09-tisk");
  tap(26, nav(1)); shot("10-ladeni"); tap(440, 60); tap(280, 160); tap(26, nav(0));
  tap(440, 285); shot("11-stop"); tap(140, 212); tap(350, 285);
  s.ps = PS_PAUSED; ui_update(s); ui_toast(L("Tisk pozastaven", "Print paused"), false); shot("12-pauza"); run(3000);
  s.ps = PS_PRINTING; strcpy(s.ip, "192.168.1.60"); s.rssi = -52; s.light = 84; ui_update(s); tap(26, nav(5)); shot("13-nastaveni");
  tap(250, 34 + 140 + 30); shot("14-nastaveni-displej"); tap(440, 34 + 48 + 30); tap(300, 34 + 48 + 100);
  px = 200; py = 280; pr = true; run(40); for (int i = 0; i < 24; i++) { py -= 8; run(16); } pr = false; run(900); shot("15-nastaveni-dole"); tap(26, nav(5));
  ui_trim(); run(50); while (ui_prebuild()) run(20); tap(26, nav(2)); shot("17-po-uvolneni"); tap(26, nav(1)); tap(26, nav(3)); ui_trim(); shot("18-soubory");
  // makra, okna, klavesnice, zvuk, preklad
  static MacroList ml = {7, {"BED_MESH", "FAST_MODE", "LOAD_FILAMENT", "M600", "PARK", "PREHEAT_PLA", "UNLOAD_FILAMENT"}}; s = State(); strcpy(s.clock, "23:12"); s.link = LINK_OK; s.noz = 24; s.bed = 23; s.mac = &ml; s.macRev = 1; strcpy(s.ip, "192.168.1.60"); strcpy(s.ssid, "Workshop"); s.rssi = -52; ui_update(s);
  tap(26, nav(4)); shot("30-makra"); tap(150, 60); shot("31-makro-potvrzeni"); tap(320, 212);
  tap(26, nav(5)); shot("32-nastaveni"); tap(250, 60); shot("33-wifi-hleda"); s.nets = nets; s.nscan = 4; s.scan = 2; ui_update(s); shot("34-wifi-seznam");
  tap(200, 80); key(1, .5f); key(3, .5f); key(1, 2.5f); key(1, 2.5f); shot("35-heslo"); tap(440, 70); shot("36-heslo-oko"); key(4, 1); shot("37-symboly"); key(2, 5); tap(440, 70); key(2, 9.5f); key(4, 9); run(200);
  s.scan = 0; ui_update(s); tap(250, 130); shot("38-tiskarny"); tap(200, 140); shot("39-tiskarna-prazdna"); tap(200, 140); key(0, .5f); key(0, 8.5f); key(4, 9); shot("40-tiskarna-adresa"); tap(30, 22); run(100); shot("41-tiskarny-2"); tap(30, 22);
  tap(250, 270); shot("42-zvuk"); tap(440, 112); tap(300, 180); shot("43-zvuk-zap"); tap(250, 54); run(100);
  px = 200; py = 280; pr = true; run(40); for (int i = 0; i < 24; i++) { py -= 8; run(16); } pr = false; run(900); tap(250, 280); shot("44-system"); s.ota = 1; s.otaCode = 731;
  px = 200; py = 280; pr = true; run(40); for (int i = 0; i < 24; i++) { py -= 8; run(16); } pr = false; run(900); tap(250, 280); ui_update(s); shot("45-ota"); s.ota = 2; s.otaPct = 42; ui_update(s); shot("46-ota-bezi"); s.ota = 0; tap(30, 22);
  px = 300; py = 16; ui_show(0); ui_update(s); shot("47-doma"); for (int x = 200; x < 440; x += 20) { px = x; }
  tap(385, 16); shot("48-stop-hlaska"); pr = true; run(900); pr = false; run(100);
  s.link = LINK_NOCONF; ui_update(s); shot("50-vitej"); s.link = LINK_NOHOST; ui_update(s); shot("51-adresa"); s.link = LINK_MOONRAKER; ui_update(s); shot("52-hledam");
  s.link = LINK_NOCONF; ui_update(s); tap(340, 268); run(300); ui_update(s); shot("53-prepnuty-jazyk"); s.link = LINK_OK; for (int i = 0; i < 6; i++) { ui_show(i); ui_update(s); char n[20]; snprintf(n, 20, "54-jazyk-%d", i); shot(n); }
}

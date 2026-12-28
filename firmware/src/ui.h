#pragma once
#include <stdint.h>
#include "lvgl.h"

enum PrintState : uint8_t { PS_IDLE, PS_PRINTING, PS_PAUSED, PS_COMPLETE, PS_CANCELLED, PS_ERROR };
enum Link : uint8_t { LINK_NOCONF, LINK_NOHOST, LINK_WIFI, LINK_MOONRAKER, LINK_KLIPPER, LINK_OK };

struct FileItem { char path[96]; uint32_t modified; };
constexpr int MAX_FILES = 20;
constexpr int STHUMB = 56;      // strana maleho nahledu v seznamu
struct FileThumb { const uint8_t *px; uint8_t w, h; int32_t est; };   // px = nullptr: nahled neni; est = odhad tisku v s

struct ScanItem { char ssid[33]; int8_t rssi; bool lock; };
constexpr int MAX_SCAN = 10, MAX_MACROS = 40, NPRN = 3;
struct MacroList { int n; char name[MAX_MACROS][28]; };
struct PrinterCfg { char name[20], host[65], key[65]; uint16_t port; };

// Vse, co UI potrebuje vedet. Plni sitova vrstva (nebo simulator).
struct State {
  Link link = LINK_WIFI;
  char message[120] = "";       // hlaska Klipperu pri chybe
  PrintState ps = PS_IDLE;
  char file[96] = "";
  float progress = 0;           // 0..1
  int32_t elapsed = 0;          // s
  int32_t remaining = -1;       // s, -1 = nevim
  int16_t layer = 0, layers = 0;
  float noz = 0, nozT = 0, bed = 0, bedT = 0, fan = 0;
  float x = 0, y = 0, z = 0, zofs = 0;
  bool homedXY = false, homedZ = false, canExtrude = false;
  int16_t speed = 100, flow = 100;
  char clock[6] = "";           // HH:MM
  char eta[6] = "";
  int nfiles = 0;
  FileItem files[MAX_FILES];
  uint32_t filesRev = 0, thumbRev = 0;
  FileThumb ft[MAX_FILES] = {};
  char ip[16] = ""; int8_t rssi = 0;
  int16_t light = -1;           // okolni svetlo 0..100 %, -1 = nemereno
  bool busy = false;            // ceka se na dokonceni prikazu
  char ssid[33] = "";
  uint8_t scan = 0; int nscan = 0; const ScanItem *nets = nullptr;          // hledani Wi-Fi: 0 nic, 1 hleda, 2 hotovo
  const MacroList *mac = nullptr; uint32_t macRev = 0;
  uint8_t ota = 0, otaPct = 0; uint16_t otaCode = 0;                         // 0 vyp., 1 ceka, 2 nahrava, 3 hotovo, 4 chyba
};

enum Act : uint8_t {
  ACT_PAUSE, ACT_RESUME, ACT_CANCEL, ACT_START, ACT_SET_NOZ, ACT_SET_BED, ACT_PREHEAT_PLA, ACT_PREHEAT_PETG,
  ACT_COOLDOWN, ACT_JOG_X, ACT_JOG_Y, ACT_JOG_Z, ACT_HOME, ACT_EXTRUDE, ACT_FAN, ACT_SPEED, ACT_ZOFS,
  ACT_RESTART, ACT_REFRESH_FILES, ACT_FLOW, ACT_ESTOP, ACT_MACRO, ACT_REFRESH_MACROS
};

// Nastaveni displeje, meni ho UI, uklada firmware
struct Prefs {
  uint8_t bright = 100;         // jas %, 10..100
  uint8_t led = 40;             // stavova LED %, 0 = vypnuta
  uint8_t dim = 2;              // index do DIM_MIN
  uint8_t off = 3;              // index do OFF_MIN
  bool autoBright = false, rot = false;
  bool en = true;               // anglictina, jinak cestina
  uint8_t snd = 0;              // zvuk: 0 vypnuty, 1 tise, 2 stredne, 3 nahlas
  bool click = false, night = true;   // cvaknuti pri dotyku; nocni klid 22-7 (jen chyby)
  uint8_t tz = 0;               // index do TZS
};
constexpr uint8_t DIM_MIN[] = {1, 5, 10, 30, 0};   // minuty klidu do ztlumeni, 0 = nikdy
constexpr uint8_t OFF_MIN[] = {1, 5, 10, 30, 60, 0};   // minuty klidu do zhasnuti, 0 = nikdy
struct Tz { const char *name, *rule; };
constexpr Tz TZS[] = {{"Praha, Berlin", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"UTC", "UTC0"}, {"London", "GMT0BST,M3.5.0/1,M10.5.0"}, {"Helsinki", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
  {"New York", "EST5EDT,M3.2.0,M11.1.0"}, {"Chicago", "CST6CDT,M3.2.0,M11.1.0"}, {"Denver", "MST7MDT,M3.2.0,M11.1.0"}, {"Los Angeles", "PST8PDT,M3.2.0,M11.1.0"},
  {"Tokyo", "JST-9"}, {"Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"}};
constexpr int NTZ = sizeof TZS / sizeof *TZS;
extern Prefs prefs;
#define L(cs, en_) (prefs.en ? en_ : cs)
#define KT_VERSION "1.0.0"
void app_prefs();               // UI zmenilo prefs

constexpr int THUMB = 182;      // strana policka pro nahled
void ui_init();
void ui_update(const State &s);
void ui_set_thumb(const lv_image_dsc_t *img);   // nullptr = zadny nahled
void ui_show(int page);
void ui_trim();                 // uvolni pamet skrytych zalozek
bool ui_prebuild();             // pripravi dopredu jednu zalozku, false = vse hotovo
void ui_toast(const char *text, bool err);
// Implementuje firmware (fronta na Moonraker) nebo simulator.
void app_action(Act a, float v = 0, const char *s = nullptr);
void app_wifi_scan();
void app_wifi_set(const char *ssid, const char *pass);
const PrinterCfg &app_printer(int i); int app_printer_cur();
void app_printer_set(int i, const PrinterCfg &p);      // ulozi, u aktivni tiskarny se hned prepoji
void app_printer_use(int i);
bool app_host(PrinterCfg &p, const char *t);            // rozebere "adresa[:port]"
bool app_usb(); void app_usb_set(bool on);             // Klipper pres USB misto Wi-Fi
void app_ota(bool on);
bool app_low();                                        // malo pameti na dalsi stranku
void app_beep();                                       // ukazka zvuku

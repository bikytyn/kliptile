#include "ui.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <initializer_list>
#include <time.h>

LV_FONT_DECLARE(f12) LV_FONT_DECLARE(f14) LV_FONT_DECLARE(f16) LV_FONT_DECLARE(f22) LV_FONT_DECLARE(f48)
LV_FONT_DECLARE(ic18) LV_FONT_DECLARE(ic26)

// ---- vzhled ---------------------------------------------------------------
#define C(h) lv_color_hex(h)
static const uint32_t BG = 0x0D1012, CARD = 0x181D20, CARD2 = 0x242B2F, PRESS = 0x323B40, LINE = 0x242B2F,
                      TXT = 0xF2F5F4, MUT = 0x8D999D, ACC = 0x34D399, ACCD = 0x12382C, HOT = 0xF59E0B, RED = 0xF05252, REDD = 0x3A1C1E;
static const int W = 480, H = 320, NAV = 60, TOP = 34, PAD = 10, GAP = 8, R = 12;
static const int CW = W - NAV - PAD;            // sirka obsahu
static const int CH = H - TOP - PAD;            // vyska obsahu

#define I_HOME "\xF3\xB0\x8B\x9E"
#define I_MOVE "\xF3\xB0\x81\x81"
#define I_NOZ "\xF3\xB0\xB9\x9B"
#define I_BED "\xF3\xB0\x90\xB8"
#define I_FOLDER "\xF3\xB0\x89\x8B"
#define I_TEMP "\xF3\xB0\x94\x8F"
#define I_PAUSE "\xF3\xB0\x8F\xA4"
#define I_PLAY "\xF3\xB0\x90\x8A"
#define I_STOP "\xF3\xB0\x93\x9B"
#define I_FAN "\xF3\xB0\x88\x90"
#define I_WIFI "\xF3\xB0\x96\xA9"
#define I_NOWIFI "\xF3\xB0\x96\xAA"
#define I_UP "\xF3\xB0\x85\x83"
#define I_DOWN "\xF3\xB0\x85\x80"
#define I_LEFT "\xF3\xB0\x85\x81"
#define I_RIGHT "\xF3\xB0\x85\x82"
#define I_ALERT "\xF3\xB0\x97\x96"
#define I_TUNE "\xF3\xB1\x95\x82"
#define I_FIRE "\xF3\xB0\x88\xB8"
#define I_COLD "\xF3\xB0\x9C\x97"
#define I_FILE "\xF3\xB0\x88\xA4"
#define I_REFRESH "\xF3\xB0\x91\x90"
#define I_CUBE "\xF3\xB0\x86\xA7"
#define I_PLUS "\xF3\xB0\x90\x95"
#define I_MINUS "\xF3\xB0\x8D\xB4"
#define I_HOMEAX "\xF3\xB0\x8B\x9C"
#define I_LOAD "\xF3\xB0\x84\xA0"
#define I_UNLOAD "\xF3\xB0\x84\x9D"
#define I_COG "\xF3\xB0\x92\x93"
#define I_BRIGHT "\xF3\xB0\x83\x9F"
#define I_AUTO "\xF3\xB0\x94\x8E"
#define I_ROT "\xF3\xB0\x91\xB5"
#define I_LED "\xF3\xB0\x8C\xAC"
#define I_OFF "\xF3\xB0\x90\xA5"
#define I_SLEEP "\xF3\xB0\x92\xB2"

#define I_SND "\xF3\xB0\x95\xBE"
#define I_LANG "\xF3\xB0\x97\x8A"
#define I_LOCK "\xF3\xB0\x8C\xBE"
#define I_USB "\xF3\xB0\x95\x93"
#define I_MACRO "\xF3\xB0\xAF\x82"
#define I_UPD "\xF3\xB0\x9A\xB0"
#define I_EDIT "\xF3\xB0\x8F\xAB"
#define I_ESTOP "\xF3\xB0\x80\xA9"
#define I_NIGHT "\xF3\xB0\x96\x94"
#define I_TAP "\xF3\xB0\x9D\x81"
#define I_BKSP "\xF3\xB0\x81\xAE"
#define I_SHIFT "\xF3\xB0\x98\xB6"
#define I_EYE "\xF3\xB0\x88\x88"
#define I_EYEOFF "\xF3\xB0\x88\x89"
#define I_CLOCK "\xF3\xB0\xA5\x94"
#define I_MON "\xF3\xB0\x8D\xB9"
#define I_PRN "\xF3\xB0\x90\xAB"
#define I_OK "\xF3\xB0\x84\xAC"
#define I_X "\xF3\xB0\x85\x96"

static State S;
Prefs prefs;
static const int NP = 6, NSTEP = 52, NSEL = 44;   // zalozky
static bool first = true;

// ---- okamzita odezva --------------------------------------------------------
// Nastavena hodnota se ukaze hned po klepnuti; dokud ji tiskarna nepotvrdi (nejdele 4 s), stare hodnoty ze site ji neprepisou.
static struct { float v; uint32_t t; bool on; } hold[6]; static void holdShow();
static float hGet(const State &s, int i) { return i == 0 ? s.nozT : i == 1 ? s.bedT : i == 2 ? s.speed : i == 3 ? s.flow : i == 4 ? s.fan * 100 : s.zofs; }
static void hPut(int i, float v) { if (i == 0) S.nozT = v; else if (i == 1) S.bedT = v; else if (i == 2) S.speed = lroundf(v); else if (i == 3) S.flow = lroundf(v); else if (i == 4) S.fan = v / 100; else S.zofs = v; }
static void hSet(int i, float v) { hold[i] = {v, lv_tick_get(), true}; hPut(i, v); }
static void holdApply(const State &s) {
  for (int i = 0; i < 6; i++) if (hold[i].on) {
    uint32_t age = lv_tick_elaps(hold[i].t); bool ok = fabsf(hGet(s, i) - hold[i].v) < (i == 5 ? .002f : .6f);
    if (s.link != LINK_OK || age > 4000 || (ok && age > 1000)) hold[i].on = false; else hPut(i, hold[i].v);
  }
}
static void act(Act a, float v = 0) {
  bool pr = S.ps == PS_PRINTING || S.ps == PS_PAUSED;
  if (S.link == LINK_OK) {
    if (a == ACT_SET_NOZ) hSet(0, v); else if (a == ACT_SET_BED) hSet(1, v); else if (a == ACT_SPEED) hSet(2, v); else if (a == ACT_FLOW) hSet(3, v); else if (a == ACT_FAN) hSet(4, v);
    else if (a == ACT_ZOFS) hSet(5, S.zofs + v);
    else if (!pr && a == ACT_COOLDOWN) { hSet(0, 0); hSet(1, 0); }
    else if (!pr && (a == ACT_PREHEAT_PLA || a == ACT_PREHEAT_PETG)) { hSet(0, a == ACT_PREHEAT_PLA ? 220 : 240); hSet(1, a == ACT_PREHEAT_PLA ? 60 : 70); }
  }
  app_action(a, v); holdShow();
}

// ---- stavebni prvky ---------------------------------------------------------
// Styly jsou sdilene: kazdy prvek s vlastni kopii stal na desce desitky kB RAM.
static const char KP = 0, KG = 0; struct Sty { uint32_t key; const void *f; lv_style_t st; Sty *next; };
static lv_style_t *shared(uint32_t key, const void *f, bool &fresh) {
  static Sty *head = nullptr; for (Sty *s = head; s; s = s->next) if (s->key == key && s->f == f) { fresh = false; return &s->st; }
  Sty *s = new Sty; s->key = key; s->f = f; lv_style_init(&s->st); s->next = head; head = s; fresh = true; return &s->st;
}
static lv_style_t *boxStyle(uint32_t col, int r) {
  bool n; lv_style_t *s = shared(col | r << 24, nullptr, n);
  if (n) { lv_style_set_bg_color(s, C(col)); lv_style_set_bg_opa(s, LV_OPA_COVER); lv_style_set_radius(s, r); } return s;
}
static lv_style_t *pressStyle(uint32_t col) {
  bool n; lv_style_t *s = shared(col, &KP, n); if (n) lv_style_set_bg_color(s, lv_color_mix(lv_color_white(), C(col), 36)); return s;
}
static lv_style_t *offStyle() { bool n; lv_style_t *s = shared(1, &KP, n); if (n) lv_style_set_opa(s, LV_OPA_40); return s; }
static lv_style_t *rowStyle() {
  bool n; lv_style_t *s = shared(2, &KP, n);
  if (n) { lv_style_set_layout(s, LV_LAYOUT_FLEX); lv_style_set_flex_flow(s, LV_FLEX_FLOW_ROW); lv_style_set_flex_main_place(s, LV_FLEX_ALIGN_CENTER); lv_style_set_flex_cross_place(s, LV_FLEX_ALIGN_CENTER); lv_style_set_flex_track_place(s, LV_FLEX_ALIGN_CENTER); lv_style_set_pad_column(s, 6); }
  return s;
}
static lv_style_t *textStyle(const lv_font_t *f, uint32_t col) {
  bool n; lv_style_t *s = shared(col, f, n); if (n) { lv_style_set_text_font(s, f); lv_style_set_text_color(s, C(col)); } return s;
}
static lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h, uint32_t col, int r = R) {
  lv_obj_t *o = lv_obj_create(p);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y); lv_obj_set_size(o, w, h);
  lv_obj_add_style(o, boxStyle(col, r), 0);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE); lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  return o;
}
static lv_obj_t *group(lv_obj_t *p, int x, int y, int w, int h) {
  lv_obj_t *o = box(p, x, y, w, h, BG, 0); lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0); return o;
}
static lv_obj_t *label(lv_obj_t *p, const lv_font_t *f, uint32_t col, const char *t = "") {
  lv_obj_t *l = lv_label_create(p);
  lv_obj_remove_style_all(l); lv_obj_add_style(l, textStyle(f, col), 0);
  lv_label_set_text(l, t); return l;
}
static lv_obj_t *button(lv_obj_t *p, int x, int y, int w, int h, uint32_t col, lv_event_cb_t cb, intptr_t ud = 0) {
  lv_obj_t *b = box(p, x, y, w, h, col);
  lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_style(b, pressStyle(col), LV_STATE_PRESSED); lv_obj_add_style(b, offStyle(), LV_STATE_DISABLED);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)ud);
  return b;
}
// Tlacitko s ikonou a textem na stredu
struct Btn { lv_obj_t *o, *ic, *tx; };
static Btn ibtn(lv_obj_t *p, int x, int y, int w, int h, uint32_t col, uint32_t fg, const char *ic, const char *t, lv_event_cb_t cb, intptr_t ud = 0) {
  Btn b; b.o = button(p, x, y, w, h, col, cb, ud);
  lv_obj_add_style(b.o, rowStyle(), 0);
  b.ic = ic ? label(b.o, t ? &ic18 : &ic26, fg, ic) : nullptr;
  b.tx = t ? label(b.o, &f14, fg, t) : nullptr;
  return b;
}
static void setText(lv_obj_t *l, const char *t) { if (strcmp(lv_label_get_text(l), t)) lv_label_set_text(l, t); }
static void show(lv_obj_t *o, bool v) {
  if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) == v) { if (v) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
}
static void enable(lv_obj_t *o, bool v) {
  if (lv_obj_has_state(o, LV_STATE_DISABLED) == v) { if (v) lv_obj_remove_state(o, LV_STATE_DISABLED); else lv_obj_add_state(o, LV_STATE_DISABLED); }
}
static void bg(lv_obj_t *o, uint32_t c) {
  if (!lv_color_eq(lv_obj_get_style_bg_color(o, LV_PART_MAIN), C(c))) lv_obj_set_style_bg_color(o, C(c), 0);
}
static void fg(lv_obj_t *o, uint32_t c) {
  if (!lv_color_eq(lv_obj_get_style_text_color(o, LV_PART_MAIN), C(c))) lv_obj_set_style_text_color(o, C(c), 0);
}
static void dur(char *b, size_t n, int32_t s) {
  if (s < 0) snprintf(b, n, "–");
  else if (s < 60) snprintf(b, n, "< 1 min");
  else if (s < 3600) snprintf(b, n, "%d min", (int)(s / 60));
  else snprintf(b, n, "%d h %02d min", (int)(s / 3600), (int)(s / 60 % 60));
}
// Nazev souboru bez slozky, pripony a podtrzitek
static void pretty(char *b, size_t n, const char *path) {
  const char *p = strrchr(path, '/'); p = p ? p + 1 : path;
  snprintf(b, n, "%s", p);
  size_t l = strlen(b);
  if (l > 6 && !strcmp(b + l - 6, ".gcode")) b[l - 6] = 0;
  for (char *c = b; *c; c++) if (*c == '_') *c = ' ';
}
static bool active() { return S.ps == PS_PRINTING || S.ps == PS_PAUSED; }

// ---- potvrzovaci okno a hlasky ---------------------------------------------
static lv_obj_t *modal, *mTitle, *mText, *mYesTx, *mYes, *mImg;
static Act mAct; static char mArg[96];
static void modalClose(lv_event_t *) { lv_obj_add_flag(modal, LV_OBJ_FLAG_HIDDEN); }
static void modalYes(lv_event_t *) { lv_obj_add_flag(modal, LV_OBJ_FLAG_HIDDEN); app_action(mAct, 0, mArg); if (mAct == ACT_START) ui_show(0); }
static void confirm(const char *title, const char *text, const char *yes, bool danger, Act a, const char *arg = "") {
  show(mImg, false); lv_obj_set_width(mText, 320); mAct = a; snprintf(mArg, sizeof mArg, "%s", arg);
  lv_label_set_text(mTitle, title); lv_label_set_text(mText, text); lv_label_set_text(mYesTx, yes);
  bg(mYes, danger ? RED : ACC); fg(mYesTx, danger ? 0xFFFFFF : 0x06281D);
  lv_obj_set_style_bg_color(mYes, lv_color_mix(lv_color_white(), C(danger ? RED : ACC), 40), LV_STATE_PRESSED);
  lv_obj_remove_flag(modal, LV_OBJ_FLAG_HIDDEN); lv_obj_move_foreground(modal);
}
static void buildModal(lv_obj_t *scr) {
  modal = box(scr, 0, 0, W, H, 0x000000, 0);
  lv_obj_set_style_bg_opa(modal, LV_OPA_70, 0); lv_obj_add_flag(modal, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *c = box(modal, 60, 70, 360, 180, CARD, 16);
  mTitle = label(c, &f22, TXT); lv_obj_set_pos(mTitle, 20, 18);
  mText = label(c, &f14, MUT); lv_obj_set_pos(mText, 20, 54); lv_obj_set_width(mText, 320); lv_label_set_long_mode(mText, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_max_height(mText, 54, 0);
  mImg = lv_image_create(c); lv_obj_remove_style_all(mImg); lv_obj_align(mImg, LV_ALIGN_TOP_RIGHT, -20, 20); lv_obj_add_flag(mImg, LV_OBJ_FLAG_HIDDEN);
  ibtn(c, 20, 118, 154, 46, CARD2, TXT, nullptr, L("Zpět", "Back"), modalClose);
  Btn y = ibtn(c, 186, 118, 154, 46, ACC, 0x06281D, nullptr, L("Ano", "Yes"), modalYes); mYes = y.o; mYesTx = y.tx;
  lv_obj_add_flag(modal, LV_OBJ_FLAG_HIDDEN);
}
static lv_obj_t *toast, *toastTx; static uint32_t toastAt;
void ui_toast(const char *t, bool err) {
  lv_label_set_text(toastTx, t); bg(toast, err ? REDD : ACCD); fg(toastTx, err ? 0xFFB4B4 : ACC);
  lv_obj_remove_flag(toast, LV_OBJ_FLAG_HIDDEN); lv_obj_move_foreground(toast); toastAt = lv_tick_get();
}

// ---- navigace -----------------------------------------------------------------
static lv_obj_t *pages[NP], *navIc[NP], *navSel; static int cur = 0; static bool moved = false;
static void pageBuild(int p); static void pageUpd(int p); static void setHome(); static bool built[NP];
static void navCb(lv_event_t *e) { int p = (int)(intptr_t)lv_event_get_user_data(e); if (p == 5 && cur == 5) setHome(); ui_show(p); }
void ui_show(int p) {
  if (p != cur) {
    cur = p; if (!built[p]) { if (app_low()) ui_trim(); pageBuild(p); } else pageUpd(p); if (p == 3) app_action(ACT_REFRESH_FILES); if (p == 4) app_action(ACT_REFRESH_MACROS);  moved = true;
  }
  for (int i = 0; i < NP; i++) { show(pages[i], i == p); fg(navIc[i], i == p ? ACC : MUT); }
  if (moved) {
    moved = false; lv_anim_t a; lv_anim_init(&a); lv_anim_set_var(&a, navSel);
    lv_anim_set_values(&a, lv_obj_get_y(navSel), 5 + (NSTEP - NSEL) / 2 + p * NSTEP); lv_anim_set_duration(&a, 160);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, [](void *o, int32_t v) { lv_obj_set_y((lv_obj_t *)o, v); });
    lv_anim_start(&a);
  }
}
static Btn hStop;
static void estopCb(lv_event_t *e) {                // nouzove zastaveni az po podrzeni, at ho nespusti nahodny dotyk
  if (lv_event_get_user_data(e)) app_action(ACT_ESTOP); else ui_toast(L("Nouzové zastavení: podrž tlačítko", "Emergency stop: press and hold"), true);
}
static lv_obj_t *hTitle, *hPill, *hPillTx, *hClock, *hWifi;
static void buildFrame(lv_obj_t *scr) {
  lv_obj_t *n = box(scr, 0, 0, NAV - 8, H, CARD, 0);
  navSel = box(n, (NAV - 8 - NSEL) / 2, 5 + (NSTEP - NSEL) / 2, NSEL, NSEL, ACCD);
  const char *ic[] = {I_HOME, I_MOVE, I_TEMP, I_FOLDER, I_MACRO, I_COG};
  for (int i = 0; i < NP; i++) {
    lv_obj_t *b = group(n, 0, 5 + i * NSTEP, NAV - 8, NSTEP);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(b, navCb, LV_EVENT_PRESSED, (void *)(intptr_t)i);
    navIc[i] = label(b, &ic26, i ? MUT : ACC, ic[i]); lv_obj_center(navIc[i]);
  }
  hTitle = label(scr, &f16, TXT, ""); lv_obj_set_pos(hTitle, NAV + 2, 8); lv_obj_set_height(hTitle, 20); lv_obj_set_style_max_width(hTitle, 118, 0); lv_label_set_long_mode(hTitle, LV_LABEL_LONG_DOT);
  hPill = box(scr, NAV + 100, 6, LV_SIZE_CONTENT, 22, CARD2, 11);
  lv_obj_set_style_pad_hor(hPill, 10, 0); hPillTx = label(hPill, &f12, MUT, "…"); lv_obj_align(hPillTx, LV_ALIGN_LEFT_MID, 0, 0);
  hClock = label(scr, &f14, MUT, ""); lv_obj_align(hClock, LV_ALIGN_TOP_RIGHT, -PAD, 9);
  hWifi = label(scr, &ic18, MUT, I_WIFI); lv_obj_align(hWifi, LV_ALIGN_TOP_RIGHT, -PAD - 46, 8);
  hStop = ibtn(scr, W - PAD - 126, 3, 48, 27, REDD, 0xFF8A8A, I_ESTOP, "", nullptr); lv_obj_delete(hStop.tx); lv_obj_set_style_radius(hStop.o, 9, 0); lv_obj_set_ext_click_area(hStop.o, 4);
  lv_obj_add_event_cb(hStop.o, estopCb, LV_EVENT_SHORT_CLICKED, nullptr); lv_obj_add_event_cb(hStop.o, estopCb, LV_EVENT_LONG_PRESSED, (void *)1);
}

static const int HX = 12 + THUMB + 14;       // levy okraj textu vedle nahledu
// ---- domu ------------------------------------------------------------------------
static struct {
  lv_obj_t *name, *pct, *pctSm, *sub, *bar, *l1, *v1, *l2, *v2, *l3, *v3, *img, *noimg, *th;
  lv_obj_t *noz, *nozT, *bed, *bedT, *nozIc, *bedIc; Btn a, b, again;
} D;
static void homeA(lv_event_t *) {
  if (S.ps == PS_PRINTING) app_action(ACT_PAUSE);
  else if (S.ps == PS_PAUSED) app_action(ACT_RESUME);
  else act(ACT_PREHEAT_PLA);
}
static void homeB(lv_event_t *) {
  if (active()) confirm(L("Zrušit tisk?", "Cancel print?"), L("Tisk se zastaví a nepůjde v něm pokračovat.", "The print will stop and cannot be resumed."), L("Zrušit tisk", "Cancel print"), true, ACT_CANCEL);
  else if (S.nozT > 0 || S.bedT > 0) act(ACT_COOLDOWN);
  else act(ACT_PREHEAT_PETG);
}
static void againCb(lv_event_t *) {
  char b[100], m[200]; pretty(b, sizeof b, S.file); snprintf(m, sizeof m, L("%s\nJe podložka prázdná a čistá?", "%s\nIs the bed empty and clean?"), b);
  confirm(L("Spustit tisk?", "Start print?"), m, L("Tisknout", "Print"), false, ACT_START, S.file);
}
static void tempTile(lv_obj_t *p, int x, int w, const char *ic, lv_obj_t *&i, lv_obj_t *&v, lv_obj_t *&t) {
  lv_obj_t *c = button(p, x, CH - 62, w, 62, CARD, navCb, 2);
  i = label(c, &ic26, MUT, ic); lv_obj_align(i, LV_ALIGN_LEFT_MID, 8, 0);
  v = label(c, &f22, TXT, "–"); lv_obj_set_pos(v, 41, 8);
  t = label(c, &f12, MUT, ""); lv_obj_set_pos(t, 41, 37);
}
static void buildHome(lv_obj_t *p) {
  int ch = CH - 62 - GAP;
  lv_obj_t *c = box(p, 0, 0, CW, ch, CARD, 14);
  lv_obj_t *th = D.th = box(c, 12, 12, THUMB, THUMB, 0x101416, 10);
  D.noimg = label(th, &ic26, 0x3A4449, I_CUBE); lv_obj_center(D.noimg);
  D.img = lv_image_create(th); lv_obj_center(D.img); lv_obj_add_flag(D.img, LV_OBJ_FLAG_HIDDEN);
  int x = HX, w = CW - x - 14;
  D.name = label(c, &f16, TXT); lv_obj_set_pos(D.name, x, 12); lv_obj_set_width(D.name, w); lv_label_set_long_mode(D.name, LV_LABEL_LONG_DOT);
  lv_obj_set_height(D.name, 20);
  D.pct = label(c, &f48, TXT); lv_obj_set_pos(D.pct, x - 2, 37);
  D.pctSm = label(c, &f22, MUT, "%");
  D.sub = label(c, &f22, ACC); lv_obj_set_pos(D.sub, x, 42);
  D.bar = lv_bar_create(c); lv_obj_remove_style_all(D.bar); lv_obj_set_pos(D.bar, x, 100); lv_obj_set_size(D.bar, w, 8);
  lv_bar_set_range(D.bar, 0, 1000);
  lv_obj_set_style_radius(D.bar, 4, 0); lv_obj_set_style_bg_color(D.bar, C(CARD2), 0); lv_obj_set_style_bg_opa(D.bar, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(D.bar, 4, LV_PART_INDICATOR); lv_obj_set_style_bg_color(D.bar, C(ACC), LV_PART_INDICATOR); lv_obj_set_style_bg_opa(D.bar, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_anim_duration(D.bar, 400, 0);
  lv_obj_t **L[] = {&D.l1, &D.l2, &D.l3}, **V[] = {&D.v1, &D.v2, &D.v3};
  for (int i = 0; i < 3; i++) {
    *L[i] = label(c, &f14, MUT); lv_obj_set_pos(*L[i], x, 121 + i * 24);
    *V[i] = label(c, &f14, TXT); lv_obj_align(*V[i], LV_ALIGN_TOP_RIGHT, -14, 121 + i * 24);
  }
  D.again = ibtn(c, x, ch - 58, w, 46, CARD2, TXT, I_REFRESH, L("Vytisknout znovu", "Print again"), againCb);
  tempTile(p, 0, 108, I_NOZ, D.nozIc, D.noz, D.nozT);
  tempTile(p, 108 + GAP, 108, I_BED, D.bedIc, D.bed, D.bedT);
  int bx = 2 * (108 + GAP), bw = (CW - bx - GAP) / 2;
  D.a = ibtn(p, bx, CH - 62, bw, 62, CARD2, TXT, I_PAUSE, "", homeA);
  D.b = ibtn(p, bx + bw + GAP, CH - 62, bw, 62, CARD2, TXT, I_STOP, "", homeB);
}
static void tempTxt(lv_obj_t *ic, lv_obj_t *v, lv_obj_t *t, float cur, float tgt) {
  char b[24]; snprintf(b, sizeof b, "%d°", (int)lroundf(cur)); setText(v, b);
  if (tgt > 0) snprintf(b, sizeof b, L("cíl %d°", "to %d°"), (int)lroundf(tgt)); else snprintf(b, sizeof b, L("vypnuto", "off"));
  setText(t, b); fg(ic, tgt > 0 ? (cur < tgt - 2 ? HOT : ACC) : (cur > 45 ? HOT : MUT));
}
static void setBtn(Btn &b, uint32_t col, uint32_t f, const char *ic, const char *t) {
  setText(b.ic, ic); setText(b.tx, t); fg(b.ic, f); fg(b.tx, f);
  if (!lv_color_eq(lv_obj_get_style_bg_color(b.o, LV_PART_MAIN), C(col)) && !lv_obj_has_state(b.o, LV_STATE_PRESSED)) {
    lv_obj_set_style_bg_color(b.o, C(col), 0);
    lv_obj_set_style_bg_color(b.o, lv_color_mix(lv_color_white(), C(col), 36), LV_STATE_PRESSED);
  }
}
static void updHome() {
  char b[100]; bool act = active();
  if (S.file[0]) pretty(b, sizeof b, S.file); else snprintf(b, sizeof b, L("Zatím žádný tisk", "No print yet"));
  setText(D.name, b);
  show(D.pct, act); show(D.pctSm, act); show(D.sub, !act);
  int pm = (int)(S.progress * 1000 + .5f); if (!act && S.ps != PS_COMPLETE) pm = 0; if (S.ps == PS_COMPLETE) pm = 1000;
  if (act) {
    snprintf(b, sizeof b, "%d", (int)(S.progress * 100)); setText(D.pct, b);
    lv_obj_update_layout(D.pct); lv_obj_set_pos(D.pctSm, HX + lv_obj_get_width(D.pct) + 2, 58);
  } else {
    const char *t = S.ps == PS_COMPLETE ? L("Vytištěno", "Finished") : S.ps == PS_CANCELLED ? L("Zrušeno", "Cancelled") : S.ps == PS_ERROR ? L("Chyba tisku", "Print error") : L("Připraveno", "Ready");
    setText(D.sub, t); fg(D.sub, S.ps == PS_ERROR ? RED : S.ps == PS_CANCELLED ? MUT : ACC);
  }
  if (lv_bar_get_value(D.bar) != pm) lv_bar_set_value(D.bar, pm, first ? LV_ANIM_OFF : LV_ANIM_ON);
  lv_color_t bc = C(S.ps == PS_PAUSED ? HOT : ACC);
  if (!lv_color_eq(lv_obj_get_style_bg_color(D.bar, LV_PART_INDICATOR), bc)) lv_obj_set_style_bg_color(D.bar, bc, LV_PART_INDICATOR);
  if (act) {
    show(D.bar, true); show(D.again.o, false); lv_obj_set_y(D.l1, 121); lv_obj_set_y(D.v1, 121);
    setText(D.l1, L("Zbývá", "Remaining")); dur(b, sizeof b, S.remaining); setText(D.v1, b);
    setText(D.l2, L("Hotovo v", "Done at")); setText(D.v2, S.eta[0] && S.ps == PS_PRINTING ? S.eta : "–");
    setText(D.l3, L("Vrstva", "Layer")); if (S.layers) snprintf(b, sizeof b, "%d / %d", S.layer, S.layers); else snprintf(b, sizeof b, "–"); setText(D.v3, b);
  } else {
    bool had = S.file[0] && S.ps != PS_IDLE; show(D.bar, false); show(D.again.o, had);
    lv_obj_set_y(D.l1, 76); lv_obj_set_y(D.v1, 76);
    setText(D.l1, had ? L("Doba tisku", "Print time") : ""); dur(b, sizeof b, S.elapsed); setText(D.v1, had ? b : "");
    setText(D.l2, ""); setText(D.v2, ""); setText(D.l3, ""); setText(D.v3, "");
  }
  tempTxt(D.nozIc, D.noz, D.nozT, S.noz, S.nozT); tempTxt(D.bedIc, D.bed, D.bedT, S.bed, S.bedT);
  if (S.ps == PS_PRINTING) { setBtn(D.a, CARD2, TXT, I_PAUSE, L("Pauza", "Pause")); setBtn(D.b, REDD, 0xFF8A8A, I_STOP, "Stop"); }
  else if (S.ps == PS_PAUSED) { setBtn(D.a, ACC, 0x06281D, I_PLAY, L("Dál", "Resume")); setBtn(D.b, REDD, 0xFF8A8A, I_STOP, "Stop"); }
  else {
    setBtn(D.a, CARD2, TXT, I_FIRE, "PLA");
    if (S.nozT > 0 || S.bedT > 0) setBtn(D.b, CARD2, TXT, I_COLD, L("Vyp.", "Off")); else setBtn(D.b, CARD2, TXT, I_FIRE, "PETG");
  }
}
static const lv_image_dsc_t *curThumb;
void ui_set_thumb(const lv_image_dsc_t *img) {
  curThumb = img;
  if (img) { lv_image_set_src(D.img, img); lv_obj_invalidate(D.img); lv_obj_center(D.img); }
  uint16_t c = img ? ((const uint16_t *)img->data)[0] : 0;   // dlazdice splyne s pozadim nahledu
  lv_obj_set_style_bg_color(D.th, img ? lv_color_make((c >> 11) << 3, (c >> 5 & 63) << 2, (c & 31) << 3) : C(0x101416), 0);
  show(D.img, img != nullptr); show(D.noimg, img == nullptr);
}

// ---- pohyb / ladeni za tisku --------------------------------------------------------
static struct { lv_obj_t *idle, *tune, *pos, *step[3], *stepTx[3], *jog[6], *home, *ext[2], *zofs, *spd, *flow, *fan; } M;
static const float STEPS[] = {1, 10, 50}; static int stepI = 1;
static void stepCb(lv_event_t *e) {
  stepI = (int)(intptr_t)lv_event_get_user_data(e);
  for (int i = 0; i < 3; i++) { bg(M.step[i], i == stepI ? ACCD : CARD2); fg(M.stepTx[i], i == stepI ? ACC : MUT); }
}
static void jogCb(lv_event_t *e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e); float s = STEPS[stepI], sz = stepI == 2 ? 25 : s;
  static const Act A[] = {ACT_JOG_X, ACT_JOG_X, ACT_JOG_Y, ACT_JOG_Y, ACT_JOG_Z, ACT_JOG_Z};
  app_action(A[d], (d & 1 ? 1 : -1) * (d < 4 ? s : sz));
}
static void homeAxCb(lv_event_t *) { app_action(ACT_HOME); }
static void extCb(lv_event_t *e) { app_action(ACT_EXTRUDE, (float)(intptr_t)lv_event_get_user_data(e)); }
static void zofsCb(lv_event_t *e) { act(ACT_ZOFS, (intptr_t)lv_event_get_user_data(e) * 0.02f); }
static void spdCb(lv_event_t *e) { int v = S.speed + 10 * (int)(intptr_t)lv_event_get_user_data(e); act(ACT_SPEED, LV_CLAMP(50, v, 150)); }
static void flowCb(lv_event_t *e) { int v = S.flow + (int)(intptr_t)lv_event_get_user_data(e); act(ACT_FLOW, LV_CLAMP(75, v, 125)); }
static void fanCb(lv_event_t *e) { int v = (int)lroundf(S.fan * 100) + 10 * (int)(intptr_t)lv_event_get_user_data(e); act(ACT_FAN, LV_CLAMP(0, v, 100)); }
static lv_obj_t *tuneRow(lv_obj_t *p, int i, const char *t, const char *hint, lv_event_cb_t cb) {
  int h = (CH - 3 * GAP) / 4; lv_obj_t *c = box(p, 0, i * (h + GAP), CW, h, CARD, 14);
  lv_obj_t *l = label(c, &f16, TXT, t); lv_obj_set_pos(l, 16, h / 2 - 20);
  l = label(c, &f12, MUT, hint); lv_obj_set_pos(l, 16, h / 2 + 4);
  ibtn(c, CW - 236, 8, 68, h - 16, CARD2, TXT, I_MINUS, nullptr, cb, -1);
  ibtn(c, CW - 76, 8, 68, h - 16, CARD2, TXT, I_PLUS, nullptr, cb, 1);
  lv_obj_t *v = label(c, &f22, TXT); lv_obj_set_width(v, 94); lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(v, CW - 172, h / 2 - 13); return v;
}
static void buildMove(lv_obj_t *p) {
  lv_obj_t *g = M.idle = group(p, 0, 0, CW, CH);
  lv_obj_t *c = box(g, 0, 0, 216, CH, CARD, 14);          // XY
  const int B = 62, g0 = 7, ox = (216 - 3 * B - 2 * g0) / 2, oy = ox;
  M.jog[3] = ibtn(c, ox + B + g0, oy, B, B, CARD2, TXT, I_UP, nullptr, jogCb, 3).o;
  M.jog[0] = ibtn(c, ox, oy + B + g0, B, B, CARD2, TXT, I_LEFT, nullptr, jogCb, 0).o;
  M.jog[1] = ibtn(c, ox + 2 * (B + g0), oy + B + g0, B, B, CARD2, TXT, I_RIGHT, nullptr, jogCb, 1).o;
  M.jog[2] = ibtn(c, ox + B + g0, oy + 2 * (B + g0), B, B, CARD2, TXT, I_DOWN, nullptr, jogCb, 2).o;
  M.home = ibtn(c, ox + B + g0, oy + B + g0, B, B, ACCD, ACC, I_HOMEAX, nullptr, homeAxCb).o;
  M.pos = label(c, &f12, MUT); lv_obj_align(M.pos, LV_ALIGN_BOTTOM_MID, 0, -14);
  int zx = 216 + GAP; c = box(g, zx, 0, 78, CH, CARD, 14);  // Z
  M.jog[5] = ibtn(c, 8, 8, 62, 90, CARD2, TXT, I_UP, nullptr, jogCb, 5).o;
  lv_obj_t *z = label(c, &f22, TXT, "Z"); lv_obj_align(z, LV_ALIGN_CENTER, 0, 0);
  M.jog[4] = ibtn(c, 8, CH - 98, 62, 90, CARD2, TXT, I_DOWN, nullptr, jogCb, 4).o;
  int rx = zx + 78 + GAP, rw = CW - rx; c = box(g, rx, 0, rw, 134, CARD, 14);
  static const char *st[] = {"1 mm", "10 mm", "50 mm"};
  for (int i = 0; i < 3; i++) {
    Btn b = ibtn(c, 8, 8 + i * 41, rw - 16, 36, CARD2, MUT, nullptr, st[i], stepCb, i); M.step[i] = b.o; M.stepTx[i] = b.tx;
  }
  bg(M.step[stepI], ACCD); fg(M.stepTx[stepI], ACC);
  c = box(g, rx, 134 + GAP, rw, CH - 134 - GAP, CARD, 14);
  int eh = (CH - 134 - GAP - 24) / 2;
  M.ext[0] = ibtn(c, 8, 8, rw - 16, eh, CARD2, TXT, I_LOAD, "+10", extCb, 10).o;
  M.ext[1] = ibtn(c, 8, 16 + eh, rw - 16, eh, CARD2, TXT, I_UNLOAD, "–10", extCb, -10).o;
  g = M.tune = group(p, 0, 0, CW, CH);
  M.zofs = tuneRow(g, 0, L("Výška trysky", "Z offset"), L("jemný posun po 0,02 mm", "0.02 mm steps"), zofsCb);
  M.spd = tuneRow(g, 1, L("Rychlost tisku", "Speed"), L("po 10 %", "10 % steps"), spdCb);
  M.flow = tuneRow(g, 2, L("Průtok", "Flow"), L("po 1 %", "1 % steps"), flowCb);
  M.fan = tuneRow(g, 3, L("Ofuk", "Fan"), L("po 10 %", "10 % steps"), fanCb);
}
static void updMove() {
  bool act = active(); show(M.idle, !act); show(M.tune, act); char b[60];
  if (act) {
    snprintf(b, sizeof b, "%+.2f", S.zofs + 0.0f); for (char *c = b; *c; c++) if (*c == '.' && !prefs.en) *c = ','; setText(M.zofs, b);
    snprintf(b, sizeof b, "%d %%", S.speed); setText(M.spd, b); snprintf(b, sizeof b, "%d %%", S.flow); setText(M.flow, b);
    snprintf(b, sizeof b, "%d %%", (int)lroundf(S.fan * 100)); setText(M.fan, b);
  } else {
    if (S.homedXY && S.homedZ) { snprintf(b, sizeof b, "X %.0f    Y %.0f    Z %.1f", S.x, S.y, S.z); for (char *c = b; *c; c++) if (*c == '.' && !prefs.en) *c = ','; }
    else snprintf(b, sizeof b, L("Nejdřív najeď domů", "Home the axes first"));
    setText(M.pos, b);
    for (int i = 0; i < 6; i++) enable(M.jog[i], !S.busy && (i < 4 ? S.homedXY : S.homedZ));
    enable(M.home, !S.busy); enable(M.ext[0], S.canExtrude && !S.busy); enable(M.ext[1], S.canExtrude && !S.busy);
  }
}

// ---- teploty ------------------------------------------------------------------------------
static struct { lv_obj_t *v[2], *t[2], *ic[2]; } T;
static void tStep(lv_event_t *e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e); bool bed = d & 1; int s = d & 2 ? 5 : -5;
  int v = (int)lroundf(bed ? S.bedT : S.nozT) + s; if (v == 5) v = bed ? 50 : 200; if (v < (bed ? 30 : 150) && s < 0) v = 0;
  if (active() && !bed && v < 170) { ui_toast(L("Za tisku nejde trysku vypnout", "Can't turn the nozzle off while printing"), true); return; }
  act(bed ? ACT_SET_BED : ACT_SET_NOZ, LV_CLAMP(0, v, bed ? 100 : 250));
}
static void preset(lv_event_t *e) { act((Act)(intptr_t)lv_event_get_user_data(e)); }
static void buildTemps(lv_obj_t *p) {
  int w = (CW - GAP) / 2, h = CH - 62 - GAP;
  for (int i = 0; i < 2; i++) {
    lv_obj_t *c = box(p, i * (w + GAP), 0, w, h, CARD, 14);
    T.ic[i] = label(c, &ic26, MUT, i ? I_BED : I_NOZ); lv_obj_set_pos(T.ic[i], 14, 12);
    lv_obj_t *l = label(c, &f16, TXT, i ? L("Podložka", "Bed") : L("Tryska", "Nozzle")); lv_obj_set_pos(l, 48, 16);
    T.v[i] = label(c, &f48, TXT); lv_obj_align(T.v[i], LV_ALIGN_TOP_MID, 0, 46);
    lv_obj_t *deg = label(c, &f14, MUT, "°C"); lv_obj_align(deg, LV_ALIGN_TOP_RIGHT, -14, 17);
    ibtn(c, 12, h - 62, 56, 50, CARD2, TXT, I_MINUS, nullptr, tStep, i);
    ibtn(c, w - 68, h - 62, 56, 50, CARD2, TXT, I_PLUS, nullptr, tStep, i | 2);
    T.t[i] = label(c, &f16, MUT); lv_obj_align(T.t[i], LV_ALIGN_BOTTOM_MID, 0, -27);
  }
  int bw = (CW - 2 * GAP) / 3, y = CH - 62;
  ibtn(p, 0, y, bw, 62, CARD2, TXT, I_FIRE, "PLA 220/60", preset, ACT_PREHEAT_PLA);
  ibtn(p, bw + GAP, y, bw, 62, CARD2, TXT, I_FIRE, "PETG 240/70", preset, ACT_PREHEAT_PETG);
  ibtn(p, 2 * (bw + GAP), y, bw, 62, CARD2, TXT, I_COLD, L("Vypnout", "Turn off"), preset, ACT_COOLDOWN);
}
static void updTemps() {
  char b[16]; float v[] = {S.noz, S.bed}, t[] = {S.nozT, S.bedT};
  for (int i = 0; i < 2; i++) {
    snprintf(b, sizeof b, "%d", (int)lroundf(v[i])); setText(T.v[i], b);
    if (t[i] > 0) snprintf(b, sizeof b, "%d°", (int)lroundf(t[i])); else snprintf(b, sizeof b, L("vyp.", "off"));
    setText(T.t[i], b); fg(T.ic[i], t[i] > 0 ? (v[i] < t[i] - 2 ? HOT : ACC) : (v[i] > 45 ? HOT : MUT));
  }
}

// ---- soubory ---------------------------------------------------------------------------------
static lv_obj_t *fList; static uint32_t fRev = ~0u;
static lv_image_dsc_t fDsc[MAX_FILES];
static void fileCb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e); if (i >= S.nfiles) return;
  if (active()) { ui_toast(L("Tiskárna právě tiskne", "The printer is printing"), true); return; }
  char b[100], m[200]; pretty(b, sizeof b, S.files[i].path);
  snprintf(m, sizeof m, L("%s\nJe podložka prázdná a čistá?", "%s\nIs the bed empty and clean?"), b);
  confirm(L("Spustit tisk?", "Start print?"), m, L("Tisknout", "Print"), false, ACT_START, S.files[i].path);
  if (S.ft[i].px) { static lv_image_dsc_t d; d = fDsc[i]; lv_image_set_src(mImg, &d); show(mImg, true); lv_obj_set_width(mText, 250); }
}
static void buildFiles(lv_obj_t *p) {
  fList = box(p, 0, 0, CW, CH, BG, 0);
  lv_obj_add_flag(fList, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(fList, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_scroll_dir(fList, LV_DIR_VER); lv_obj_set_scrollbar_mode(fList, LV_SCROLLBAR_MODE_ACTIVE);
}
static lv_obj_t *fIc[MAX_FILES], *fSub[MAX_FILES]; static uint32_t tRev = ~0u;
static bool thumbDsc(int i) {
  const FileThumb &t = S.ft[i]; if (!t.px) return false; lv_image_dsc_t &d = fDsc[i]; d = {};
  d.header.magic = LV_IMAGE_HEADER_MAGIC; d.header.cf = LV_COLOR_FORMAT_RGB565; d.header.w = t.w; d.header.h = t.h; d.header.stride = t.w * 2; d.data = t.px; d.data_size = t.w * t.h * 2; return true;
}
static void fileExtras(int i) {                 // nahled nebo ikona + datum a delka tisku
  lv_obj_t *r = lv_obj_get_child(fList, i); if (fIc[i]) lv_obj_delete(fIc[i]);
  if (thumbDsc(i)) { fIc[i] = lv_image_create(r); lv_obj_remove_style_all(fIc[i]); lv_image_set_src(fIc[i], &fDsc[i]); lv_obj_set_pos(fIc[i], 4 + (STHUMB - S.ft[i].w) / 2, 4 + (STHUMB - S.ft[i].h) / 2); }
  else { fIc[i] = label(r, &ic26, MUT, I_CUBE); lv_obj_set_pos(fIc[i], 19, 19); }
  char b[48], d[20]; time_t m = S.files[i].modified; struct tm *t = localtime(&m); int n = !m ? 0 : prefs.en ? snprintf(b, sizeof b, "%d %.3s", t->tm_mday, "JanFebMarAprMayJunJulAugSepOctNovDec" + t->tm_mon * 3) : snprintf(b, sizeof b, "%d. %d.", t->tm_mday, t->tm_mon + 1); b[n] = 0;
  if (S.ft[i].est > 0) { dur(d, sizeof d, S.ft[i].est); snprintf(b + n, sizeof b - n, "%s%s", n ? "  ·  " : "", d); }
  setText(fSub[i], b);
}
static void updFiles() {
  if (fRev != S.filesRev) {
    fRev = S.filesRev; tRev = S.thumbRev; lv_obj_clean(fList); char b[100];
    if (!S.nfiles) { lv_obj_t *l = label(fList, &f14, MUT, L("Žádné soubory", "No files")); lv_obj_center(l); }
    for (int i = 0; i < S.nfiles; i++) {
      lv_obj_t *r = button(fList, 0, i * 70, CW, 64, CARD, fileCb, i); pretty(b, sizeof b, S.files[i].path);
      lv_obj_t *l = label(r, &f16, TXT, b); lv_obj_set_pos(l, 74, 11); lv_obj_set_size(l, CW - 88, 20); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
      fSub[i] = label(r, &f12, MUT); lv_obj_set_pos(fSub[i], 74, 36); fIc[i] = nullptr; fileExtras(i);
    }
  } else if (tRev != S.thumbRev) { tRev = S.thumbRev; for (int i = 0; i < S.nfiles; i++) if (S.ft[i].px != (lv_obj_check_type(fIc[i], &lv_image_class) ? fDsc[i].data : nullptr) || S.ft[i].est) fileExtras(i); }
}

// ---- makra ------------------------------------------------------------------------------------
static lv_obj_t *mList; static uint32_t mRev = ~0u;
static const char *mMap[(MAX_MACROS + 1) / 2][3]; static char mNames[MAX_MACROS][28];
static void bmStyle(lv_obj_t *m, const lv_font_t *f, int gap, uint32_t col, int r) {
  bool n; lv_obj_remove_style_all(m); lv_style_t *s = shared(gap, &KG, n); if (n) lv_style_set_pad_gap(s, gap); lv_obj_add_style(m, s, 0);
  lv_obj_add_style(m, boxStyle(col, r), LV_PART_ITEMS); lv_obj_add_style(m, textStyle(f, TXT), LV_PART_ITEMS);
  for (auto st : {LV_STATE_PRESSED, LV_STATE_CHECKED}) {
    uint32_t c = st == LV_STATE_PRESSED ? ACCD : ACC, t = st == LV_STATE_PRESSED ? ACC : 0x06281D; s = shared(3 + (st == LV_STATE_PRESSED), &KP, n);
    if (n) { lv_style_set_bg_color(s, C(c)); lv_style_set_text_color(s, C(t)); } lv_obj_add_style(m, s, LV_PART_ITEMS | st);
  }
}
static void macroCb(lv_event_t *e) {
  if (lv_indev_get_scroll_obj(lv_indev_active())) return;      // pusteni prstu po posouvani neni stisk (radek jede pod prstem s nim)
  lv_obj_t *m = lv_event_get_target_obj(e); uint32_t i = lv_buttonmatrix_get_selected_button(m); if (i == LV_BUTTONMATRIX_BUTTON_NONE) return;
  const char *n = lv_buttonmatrix_get_button_text(m, i); if (!n || !*n || *n == ' ') return;
  char t[140]; snprintf(t, sizeof t, "%s\n%s", n, active() ? L("Pozor, právě se tiskne!", "Careful, a print is running!") : L("Makro může pohnout tiskárnou.", "The macro may move the printer."));
  confirm(L("Spustit makro?", "Run macro?"), t, L("Spustit", "Run"), active(), ACT_MACRO, n);
}
static void buildMacros(lv_obj_t *p) {
  mList = box(p, 0, 0, CW, CH, BG, 0);
  lv_obj_add_flag(mList, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(mList, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_scroll_dir(mList, LV_DIR_VER); lv_obj_set_scrollbar_mode(mList, LV_SCROLLBAR_MODE_ACTIVE);
}
static void updMacros() {                       // jeden prvek na radek: cela mrizka v jednom prvku se pri posouvani pocita cela a sekala se
  if (mRev == S.macRev) return; mRev = S.macRev; lv_obj_clean(mList); int n = S.mac ? S.mac->n : 0;
  if (!n) { lv_obj_t *l = label(mList, &f14, MUT, L("Žádná makra", "No macros")); lv_obj_center(l); return; }
  for (int i = 0; i < n; i += 2) {
    const char **q = mMap[i / 2]; int k = 0; for (int j = i; j < n && j < i + 2; j++) { snprintf(mNames[j], sizeof mNames[j], "%s", S.mac->name[j]); q[k++] = mNames[j]; } q[k] = "";
    lv_obj_t *m = lv_buttonmatrix_create(mList); bmStyle(m, &f14, GAP, CARD, R); lv_obj_set_pos(m, 0, i / 2 * 56); lv_obj_set_size(m, k == 2 ? CW : (CW - GAP) / 2, 56 - GAP); lv_buttonmatrix_set_map(m, q);
    lv_buttonmatrix_set_button_ctrl_all(m, (lv_buttonmatrix_ctrl_t)(LV_BUTTONMATRIX_CTRL_CLICK_TRIG | LV_BUTTONMATRIX_CTRL_NO_REPEAT)); lv_obj_add_event_cb(m, macroCb, LV_EVENT_VALUE_CHANGED, nullptr);
  }
}

// ---- klavesnice --------------------------------------------------------------------------------
typedef void (*KbDone)(const char *);
static lv_obj_t *kbo, *kbTx, *kbM; static KbDone kbDone; static char kbBuf[66]; static int kbMax, kbPage; static bool kbHide, kbPass, kbPeek; static Btn kbEye;
static const char *const KB0[] = {"1","2","3","4","5","6","7","8","9","0","\n","q","w","e","r","t","y","u","i","o","p","\n","a","s","d","f","g","h","j","k","l",I_BKSP,"\n",I_SHIFT,"z","x","c","v","b","n","m",".","-","\n","#+=","@"," ","_",I_OK,""};
static const char *const KB1[] = {"1","2","3","4","5","6","7","8","9","0","\n","Q","W","E","R","T","Y","U","I","O","P","\n","A","S","D","F","G","H","J","K","L",I_BKSP,"\n",I_SHIFT,"Z","X","C","V","B","N","M",".","-","\n","#+=","@"," ","_",I_OK,""};
static const char *const KB2[] = {"1","2","3","4","5","6","7","8","9","0","\n","!","@","#","$","%","^","&","*","(",")","\n","+","=","[","]","{","}","/","\\","|",I_BKSP,"\n",":",";","\"","'","<",">","?",",","~","`","\n","abc","-"," ","_",I_OK,""};
static void kbShow() {
  char b[80]; int n = strlen(kbBuf);
  if (kbHide) { for (int i = 0; i < n; i++) b[i] = '*'; if (kbPeek && n) b[n - 1] = kbBuf[n - 1]; b[n] = 0; } else memcpy(b, kbBuf, n + 1);
  strcat(b, "|"); const char *s = b;             // dlouhy text: ukaz konec
  while (*s) { lv_point_t z; lv_text_get_size(&z, s, &f16, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE); if (z.x <= (kbPass ? 380 : 432)) break; s++; while ((*s & 0xC0) == 0x80) s++; }
  lv_label_set_text(kbTx, s);
}
static void kbMap() {
  lv_buttonmatrix_set_map(kbM, kbPage == 2 ? KB2 : kbPage ? KB1 : KB0);
  lv_buttonmatrix_set_button_ctrl_all(kbM, LV_BUTTONMATRIX_CTRL_NO_REPEAT); lv_buttonmatrix_clear_button_ctrl(kbM, 29, LV_BUTTONMATRIX_CTRL_NO_REPEAT);
  static const uint8_t WD[] = {3, 2, 8, 2, 4}; for (int i = 0; i < 5; i++) lv_buttonmatrix_set_button_width(kbM, 40 + i, WD[i]); lv_buttonmatrix_set_button_ctrl(kbM, 44, LV_BUTTONMATRIX_CTRL_CHECKED);
}
static void kbClose() { if (kbo) { lv_obj_delete_async(kbo); kbo = nullptr; } }
static void kbCb(lv_event_t *) {
  uint32_t i = lv_buttonmatrix_get_selected_button(kbM); if (i == LV_BUTTONMATRIX_BUTTON_NONE) return;
  const char *t = lv_buttonmatrix_get_button_text(kbM, i); int n = strlen(kbBuf); kbPeek = false;
  if (!strcmp(t, I_BKSP)) { while (n && (kbBuf[n - 1] & 0xC0) == 0x80) n--; if (n) kbBuf[n - 1] = 0; }
  else if (!strcmp(t, I_SHIFT)) { kbPage = !kbPage; kbMap(); return; }
  else if (i == 40) { kbPage = kbPage == 2 ? 0 : 2; kbMap(); return; }
  else if (i == 44) { KbDone d = kbDone; kbClose(); if (d) d(kbBuf); return; }
  else if (n + (int)strlen(t) <= kbMax) { strcat(kbBuf, t); kbPeek = true; if (kbPage == 1) { kbPage = 0; kbMap(); } }
  kbShow();
}
static void kbOpen(const char *title, const char *init, int mx, bool pass, KbDone done) {
  if (kbo) return; kbDone = done; kbMax = mx; kbPage = 0; kbHide = kbPass = pass; kbPeek = false; snprintf(kbBuf, sizeof kbBuf, "%s", init);
  kbo = box(lv_screen_active(), 0, 0, W, H, BG, 0); lv_obj_add_flag(kbo, LV_OBJ_FLAG_CLICKABLE);
  ibtn(kbo, 4, 3, 52, 40, BG, TXT, I_X, nullptr, [](lv_event_t *) { kbClose(); });
  lv_obj_t *l = label(kbo, &f16, TXT, title); lv_obj_set_pos(l, 64, 13); lv_obj_set_size(l, W - 76, 20); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
  lv_obj_t *f = box(kbo, 10, 48, W - 20, 44, CARD, 10); kbTx = label(f, &f16, TXT); lv_obj_set_pos(kbTx, 14, 12);
  if (pass) kbEye = ibtn(f, W - 76, 0, 56, 44, CARD, MUT, I_EYE, nullptr, [](lv_event_t *) { kbHide = !kbHide; setText(kbEye.ic, kbHide ? I_EYE : I_EYEOFF); kbShow(); });
  static lv_font_t kf; kf = f16; kf.fallback = &ic18;
  kbM = lv_buttonmatrix_create(kbo); bmStyle(kbM, &kf, 5, CARD2, 9); lv_obj_set_pos(kbM, 5, 99); lv_obj_set_size(kbM, W - 10, H - 104); kbMap();
  lv_obj_add_event_cb(kbM, kbCb, LV_EVENT_VALUE_CHANGED, nullptr); kbShow();
}

// ---- celoobrazovkova okna: Wi-Fi, tiskarny, aktualizace -----------------------------------------
enum { OV_WIFI = 1, OV_PRN, OV_PEDIT, OV_OTA };
static lv_obj_t *ov, *ovB; static int ovK = 0, ovRev = -1; static char pickSsid[33]; static int pEdit = 0; static lv_obj_t *oT, *oM, *oBar;
static void ovOpen(int k);
static void ovClose() { if (!ov) return; if (ovK == OV_OTA) app_ota(false); lv_obj_delete_async(ov); ov = nullptr; ovK = 0; }
static void ovBack(lv_event_t *) { if (ovK == OV_PEDIT) ovOpen(OV_PRN); else ovClose(); }
static lv_obj_t *ovRow(int i, const char *ic, const char *t, const char *sub, lv_event_cb_t cb, uint32_t col = MUT) {
  lv_obj_t *c = button(ovB, 0, i * 62, W - 20, 54, CARD, cb, i);
  lv_obj_t *l = label(c, &ic26, col, ic); lv_obj_align(l, LV_ALIGN_LEFT_MID, 14, 0);
  l = label(c, &f16, TXT, t); lv_obj_set_pos(l, 54, sub ? 8 : 17); lv_obj_set_size(l, W - 160, 20); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
  if (sub) { l = label(c, &f12, MUT, sub); lv_obj_set_pos(l, 54, 31); lv_obj_set_size(l, W - 160, 16); lv_label_set_long_mode(l, LV_LABEL_LONG_DOT); }
  return c;
}
static void passDone(const char *p) { app_wifi_set(pickSsid, p); ovClose(); }
static void ssidDone(const char *p) { if (!*p) return; snprintf(pickSsid, sizeof pickSsid, "%s", p); kbOpen(pickSsid, "", 64, true, passDone); }
static void netCb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e); if (S.scan != 2 || i >= S.nscan) return; snprintf(pickSsid, sizeof pickSsid, "%s", S.nets[i].ssid);
  if (S.nets[i].lock) kbOpen(pickSsid, "", 64, true, passDone); else passDone("");
}
static void wifiList() {
  lv_obj_clean(ovB);
  if (S.scan != 2) { lv_obj_t *l = label(ovB, &f16, MUT, L("Hledám sítě…", "Looking for networks…")); lv_obj_center(l); return; }
  for (int i = 0; i < S.nscan; i++) {
    const ScanItem &n = S.nets[i]; lv_obj_t *c = ovRow(i, I_WIFI, n.ssid, nullptr, netCb, !strcmp(n.ssid, S.ssid) ? ACC : MUT);
    char b[12]; snprintf(b, sizeof b, "%d %%", LV_CLAMP(0, 2 * (n.rssi + 100), 100)); lv_obj_t *l = label(c, &f12, MUT, b); lv_obj_align(l, LV_ALIGN_RIGHT_MID, -44, 0);
    if (n.lock) { l = label(c, &ic18, MUT, I_LOCK); lv_obj_align(l, LV_ALIGN_RIGHT_MID, -14, 0); }
  }
  ovRow(S.nscan, I_EDIT, L("Skrytá síť…", "Hidden network…"), nullptr, [](lv_event_t *) { kbOpen(L("Název sítě", "Network name"), "", 32, false, ssidDone); });
}
static void prnCb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e); pEdit = i;
  if (i == app_printer_cur() || !app_printer(i).host[0]) ovOpen(OV_PEDIT);
  else if (active()) ui_toast(L("Teď to nejde, tiskne se", "Not while printing"), true); else app_printer_use(i);
}
static void prnEditCb(lv_event_t *e) { pEdit = (int)(intptr_t)lv_event_get_user_data(e); ovOpen(OV_PEDIT); }
static void prnSave(int k, const char *t) {
  PrinterCfg p = app_printer(pEdit);
  if (k == 0) snprintf(p.name, sizeof p.name, "%s", t); else if (k == 2) snprintf(p.key, sizeof p.key, "%s", t);
  else app_host(p, t);
  app_printer_set(pEdit, p); if (ov) ovOpen(OV_PEDIT);
}
static void peCb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e); const PrinterCfg &p = app_printer(pEdit);
  if (k == 0) kbOpen(L("Název tiskárny", "Printer name"), p.name, 19, false, [](const char *t) { prnSave(0, t); });
  else if (k == 1) { char b[72]; if (p.host[0] && p.port != 7125) snprintf(b, sizeof b, "%s:%d", p.host, p.port); else snprintf(b, sizeof b, "%s", p.host); kbOpen(L("Adresa Moonrakeru (IP nebo jméno)", "Moonraker address (IP or hostname)"), b, 64, false, [](const char *t) { prnSave(1, t); }); }
  else if (k == 2) kbOpen(L("API klíč (většinou netřeba)", "API key (usually not needed)"), "", 64, true, [](const char *t) { prnSave(2, t); });
}
static void ovOpen(int k) {
  if (!ov) {
    ui_trim(); ov = box(lv_screen_active(), 0, 0, W, H, BG, 0); lv_obj_add_flag(ov, LV_OBJ_FLAG_CLICKABLE);
    ibtn(ov, 4, 3, 52, 40, BG, TXT, I_LEFT, nullptr, ovBack); oT = label(ov, &f16, TXT); lv_obj_set_pos(oT, 64, 13);
    ovB = box(ov, 10, 50, W - 20, H - 58, BG, 0); lv_obj_add_flag(ovB, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(ovB, LV_OBJ_FLAG_CLICKABLE); lv_obj_set_scroll_dir(ovB, LV_DIR_VER); lv_obj_set_scrollbar_mode(ovB, LV_SCROLLBAR_MODE_ACTIVE);
  }
  ovK = k; ovRev = -1; lv_async_call([](void *) {     // az po dobehnuti udalosti tlacitka, ktere se tu maze
    if (!ov) return; lv_obj_clean(ovB); lv_obj_scroll_to_y(ovB, 0, LV_ANIM_OFF); char b[90];
    if (ovK == OV_WIFI) { lv_label_set_text(oT, L("Vyber Wi-Fi", "Choose Wi-Fi")); S.scan = 1; app_wifi_scan(); wifiList(); }
    else if (ovK == OV_PRN) {
      lv_label_set_text(oT, L("Tiskárny", "Printers"));
      for (int i = 0; i < NPRN; i++) {
        const PrinterCfg &p = app_printer(i); bool on = i == app_printer_cur(); snprintf(b, sizeof b, "%s%s", on ? L("aktivní  ·  ", "active  ·  ") : "", p.host);
        lv_obj_t *c = ovRow(i, I_PRN, p.host[0] ? (p.name[0] ? p.name : L("Tiskárna", "Printer")) : L("Přidat tiskárnu", "Add printer"), p.host[0] ? b : nullptr, prnCb, on ? ACC : MUT);
        if (p.host[0]) ibtn(c, W - 78, 5, 52, 44, CARD2, TXT, I_EDIT, nullptr, prnEditCb, i);
      }
    } else if (ovK == OV_PEDIT) {
      const PrinterCfg &p = app_printer(pEdit); snprintf(b, sizeof b, "%s:%d", p.host, p.port); lv_label_set_text(oT, L("Nastavení tiskárny", "Printer settings"));
      ovRow(0, I_PRN, L("Název", "Name"), p.name[0] ? p.name : L("nevyplněno", "not set"), peCb); ovRow(1, I_MON, L("Adresa", "Address"), p.host[0] ? b : L("nevyplněno", "not set"), peCb); ovRow(2, I_LOCK, L("API klíč", "API key"), p.key[0] ? L("nastaven", "set") : L("bez klíče", "no key"), peCb);
    } else if (ovK == OV_OTA) {
      lv_label_set_text(oT, L("Aktualizace firmwaru", "Firmware update")); app_ota(true);
      oM = label(ovB, &f16, TXT); lv_obj_set_width(oM, W - 60); lv_label_set_long_mode(oM, LV_LABEL_LONG_WRAP); lv_obj_set_style_text_align(oM, LV_TEXT_ALIGN_CENTER, 0); lv_obj_align(oM, LV_ALIGN_TOP_MID, 0, 50);
      oBar = lv_bar_create(ovB); lv_obj_remove_style_all(oBar); lv_obj_set_size(oBar, 360, 10); lv_obj_align(oBar, LV_ALIGN_TOP_MID, 0, 190); lv_bar_set_range(oBar, 0, 100);
      for (auto q : {LV_PART_MAIN, LV_PART_INDICATOR}) { lv_obj_set_style_radius(oBar, 5, q); lv_obj_set_style_bg_color(oBar, C(q == LV_PART_MAIN ? CARD2 : ACC), q); lv_obj_set_style_bg_opa(oBar, LV_OPA_COVER, q); }
    }
    ovRev = 0;
  }, nullptr);
}
static void ovUpd() {
  if (!ov || ovRev < 0) return;
  if (ovK == OV_WIFI && S.scan == 2 && ovRev == 0) { ovRev = 1; wifiList(); }
  if (ovK == OV_OTA && oM) {
    char b[160];
    if (S.ota == 2) snprintf(b, sizeof b, L("Nahrávám %d %%\nNevypínej displej.", "Uploading %d %%\nDo not unplug the display."), S.otaPct); else if (S.ota == 3) snprintf(b, sizeof b, L("Hotovo, restartuji…", "Done, restarting…")); else if (S.ota == 4) snprintf(b, sizeof b, L("Nahrání se nepovedlo, zůstává původní verze.", "Update failed, the old version stays."));
    else if (!S.ip[0]) snprintf(b, sizeof b, L("Aktualizace potřebuje Wi-Fi.", "Updating needs Wi-Fi.")); else snprintf(b, sizeof b, L("Na počítači ve stejné síti otevři\n\nhttp://%s/%04d\n\na vyber soubor firmware.bin", "On a computer in the same network open\n\nhttp://%s/%04d\n\nand choose firmware.bin"), S.ip, S.otaCode);
    setText(oM, b); lv_bar_set_value(oBar, S.otaPct, LV_ANIM_OFF); show(oBar, S.ota == 2 || S.ota == 3);
  }
}

// ---- nastaveni -------------------------------------------------------------------------------
static struct { lv_obj_t *bri, *dim, *off, *led, *lux, *net, *prn, *snd, *lang, *tz, *usb, *sw[5], *knob[5]; } N;
static int setSub = -1;                          // -1 = rozcestnik; skupiny setri RAM
static lv_obj_t *setRow(lv_obj_t *p, int i, const char *ic, const char *t, const char *hint, lv_obj_t **h = nullptr) {
  lv_obj_t *c = box(p, 0, i * 70, CW, 62, CARD, 14);
  lv_obj_t *l = label(c, &ic26, MUT, ic); lv_obj_align(l, LV_ALIGN_LEFT_MID, 14, 0);
  l = label(c, &f16, TXT, t); lv_obj_set_pos(l, 54, 11);
  l = label(c, &f12, MUT, hint); lv_obj_set_pos(l, 54, 35); if (h) *h = l; return c;
}
static lv_obj_t *setPM(lv_obj_t *c, lv_event_cb_t cb, int vw = 76) {
  ibtn(c, CW - 108 - vw, 8, 50, 46, CARD2, TXT, I_MINUS, nullptr, cb, -1); ibtn(c, CW - 58, 8, 50, 46, CARD2, TXT, I_PLUS, nullptr, cb, 1);
  lv_obj_t *v = label(c, &f16, TXT); lv_obj_set_width(v, vw); lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_CENTER, 0); lv_obj_set_pos(v, CW - 58 - vw, 21); return v;
}
static void setGo(lv_obj_t *c, lv_event_cb_t cb, intptr_t ud = 0) {         // cely radek je tlacitko se sipkou
  lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(c, cb, LV_EVENT_CLICKED, (void *)ud); lv_obj_set_style_bg_color(c, C(CARD2), LV_STATE_PRESSED);
  lv_obj_t *l = label(c, &ic26, MUT, I_RIGHT); lv_obj_align(l, LV_ALIGN_RIGHT_MID, -12, 0);
}
static void opt(lv_obj_t *l, const char *t) { if (l) setText(l, t); }
static void updSettings() {
  char b[80];
  if (N.bri) { snprintf(b, sizeof b, "%d %%", prefs.bright); setText(N.bri, b); }
  if (N.dim) { if (DIM_MIN[prefs.dim]) snprintf(b, sizeof b, "%d min", DIM_MIN[prefs.dim]); else snprintf(b, sizeof b, L("nikdy", "never")); setText(N.dim, b); }
  if (N.off) { if (OFF_MIN[prefs.off]) snprintf(b, sizeof b, "%d min", OFF_MIN[prefs.off]); else snprintf(b, sizeof b, L("nikdy", "never")); setText(N.off, b); }
  if (N.led) { if (prefs.led) snprintf(b, sizeof b, "%d %%", prefs.led); else snprintf(b, sizeof b, L("vyp.", "off")); setText(N.led, b); }
  if (N.lux) { if (S.light >= 0) snprintf(b, sizeof b, L("podle světla v místnosti, teď %d %%", "follows room light, now %d %%"), S.light); else snprintf(b, sizeof b, L("podle světla v místnosti", "follows room light")); setText(N.lux, b); }
  if (N.net) { if (app_usb()) snprintf(b, sizeof b, L("vypnutá, spojení jde přes USB", "off, connected over USB")); else if (S.ip[0]) snprintf(b, sizeof b, "%.20s  ·  %s  ·  %s", S.ssid, S.ip, S.rssi > -60 ? L("výborný signál", "excellent signal") : S.rssi > -70 ? L("dobrý signál", "good signal") : S.rssi > -80 ? L("slabý signál", "weak signal") : L("velmi slabý signál", "very weak signal")); else snprintf(b, sizeof b, L("nepřipojeno", "not connected")); setText(N.net, b); }
  const PrinterCfg &p = app_printer(app_printer_cur()); opt(N.prn, p.host[0] ? p.host : L("nevyplněno", "not set"));
  const char *sn[] = {L("vyp.", "off"), L("tiše", "quiet"), L("středně", "medium"), L("nahlas", "loud")}; opt(N.snd, sn[prefs.snd & 3]);
  opt(N.lang, prefs.en ? "English" : "Čeština"); opt(N.tz, prefs.tz ? TZS[prefs.tz].name : L("Praha, Berlin", "Prague, Berlin"));
  bool on[] = {prefs.autoBright, prefs.rot, prefs.click, prefs.night, app_usb()};
  for (int i = 0; i < 5; i++) if (N.sw[i]) { bg(N.sw[i], on[i] ? ACC : PRESS); bg(N.knob[i], on[i] ? 0xFFFFFF : MUT); int x = on[i] ? 25 : 3; if (lv_obj_get_style_x(N.knob[i], LV_PART_MAIN) != x) lv_obj_set_x(N.knob[i], x); }
}
static void setChanged() { updSettings(); app_prefs(); }
#define DIR ((int)(intptr_t)lv_event_get_user_data(e))
static void briCb(lv_event_t *e) { int v = prefs.bright + 10 * DIR; prefs.bright = LV_CLAMP(10, v, 100); setChanged(); }
static void ledCb(lv_event_t *e) { int v = prefs.led + 10 * DIR; prefs.led = LV_CLAMP(0, v, 100); setChanged(); }
static void dimCb(lv_event_t *e) { int v = prefs.dim + DIR; prefs.dim = LV_CLAMP(0, v, (int)sizeof DIM_MIN - 1); setChanged(); }
static void offCb(lv_event_t *e) { int v = prefs.off + DIR; prefs.off = LV_CLAMP(0, v, (int)sizeof OFF_MIN - 1); setChanged(); }
static void sndCb(lv_event_t *e) { int v = prefs.snd + DIR; prefs.snd = LV_CLAMP(0, v, 3); setChanged(); app_beep(); }
static void tzCb(lv_event_t *e) { prefs.tz = (prefs.tz + NTZ + DIR) % NTZ; setChanged(); }
static void swCb(lv_event_t *e) {
  int i = DIR; bool *v[] = {&prefs.autoBright, &prefs.rot, &prefs.click, &prefs.night};
  if (i == 4) { if (active()) ui_toast(L("Teď to nejde, tiskne se", "Not while printing"), true); else app_usb_set(!app_usb()); return; }
  *v[i] = !*v[i]; setChanged();
}
static void setSwitch(lv_obj_t *c, int i) {      // prepina cely radek
  lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(c, swCb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  lv_obj_set_style_bg_color(c, C(CARD2), LV_STATE_PRESSED);
  N.sw[i] = box(c, CW - 64, 17, 50, 28, PRESS, 14); N.knob[i] = box(N.sw[i], 3, 3, 22, 22, MUT, 11);
}
static void subCb(lv_event_t *e);
static void uiRebuild(void *);
static void langCb(lv_event_t *) { prefs.en = !prefs.en; app_prefs(); lv_async_call(uiRebuild, nullptr); }
static void buildSettings(lv_obj_t *p) {
  memset(&N, 0, sizeof N);
  lv_obj_t *g = box(p, 0, 0, CW, CH, BG, 0);
  lv_obj_add_flag(g, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(g, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_scroll_dir(g, LV_DIR_VER); lv_obj_set_scrollbar_mode(g, LV_SCROLLBAR_MODE_ACTIVE);
  if (setSub < 0) {
    setGo(setRow(g, 0, I_WIFI, "Wi-Fi", "", &N.net), [](lv_event_t *) { if (app_usb()) ui_toast(L("Nejdřív vypni spojení přes USB", "Turn off the USB connection first"), true); else ovOpen(OV_WIFI); });
    setGo(setRow(g, 1, I_PRN, L("Tiskárna", "Printer"), "", &N.prn), [](lv_event_t *) { ovOpen(OV_PRN); });
    setGo(setRow(g, 2, I_BRIGHT, L("Displej", "Display"), L("jas, zhasínání, otočení, LED", "brightness, sleep, rotation, LED")), subCb, 0);
    setGo(setRow(g, 3, I_SND, L("Zvuk", "Sound"), L("vyžaduje připojený reproduktor", "needs a speaker connected")), subCb, 1);
    setGo(setRow(g, 4, I_COG, L("Systém", "System"), L("jazyk, čas, USB, verze " KT_VERSION, "language, time, USB, version " KT_VERSION)), subCb, 2);
    return;
  }
  const char *tt[] = {L("Displej", "Display"), L("Zvuk", "Sound"), L("Systém", "System")};
  lv_obj_t *h = button(g, 0, 0, CW, 40, CARD, subCb, -1); lv_obj_t *l = label(h, &ic26, ACC, I_LEFT); lv_obj_align(l, LV_ALIGN_LEFT_MID, 12, 0); l = label(h, &f16, TXT, tt[setSub]); lv_obj_align(l, LV_ALIGN_LEFT_MID, 54, 0);
  lv_obj_t *q = group(g, 0, 48, CW, LV_SIZE_CONTENT);
  if (setSub == 0) {
    N.bri = setPM(setRow(q, 0, I_BRIGHT, L("Jas displeje", "Brightness"), L("po 10 %", "10 % steps")), briCb);
    setSwitch(setRow(q, 1, I_AUTO, L("Automatický jas", "Auto brightness"), "", &N.lux), 0);
    setSwitch(setRow(q, 2, I_ROT, L("Otočit obraz", "Rotate screen"), L("o 180 stupňů", "by 180 degrees")), 1);
    N.dim = setPM(setRow(q, 3, I_SLEEP, L("Ztlumit v klidu", "Dim when idle"), L("když se netiskne", "when not printing")), dimCb);
    N.off = setPM(setRow(q, 4, I_OFF, L("Zhasnout displej", "Turn screen off"), L("když se netiskne", "when not printing")), offCb);
    N.led = setPM(setRow(q, 5, I_LED, L("Stavová LED", "Status LED"), L("barva podle tisku", "colour shows print state")), ledCb);
  } else if (setSub == 1) {
    N.snd = setPM(setRow(q, 0, I_SND, L("Hlasitost", "Volume"), L("hotovo, chyba, pauza", "done, error, pause")), sndCb);
    setSwitch(setRow(q, 1, I_TAP, L("Cvaknutí při dotyku", "Touch click"), L("krátký tichý zvuk", "short quiet sound")), 2);
    setSwitch(setRow(q, 2, I_NIGHT, L("Noční klid", "Quiet hours"), L("od 22 do 7 h jen chyby", "10 pm to 7 am, errors only")), 3);
  } else {
    lv_obj_t *c = setRow(q, 0, I_LANG, L("Jazyk", "Language"), "", &N.lang); setGo(c, langCb);
    N.tz = setPM(setRow(q, 1, I_CLOCK, L("Časové pásmo", "Time zone"), L("kvůli hodinám", "for the clock")), tzCb, 130);
    setSwitch(setRow(q, 2, I_USB, L("Klipper přes USB", "Klipper over USB"), L("místo Wi-Fi, potřebuje program v Raspberry", "instead of Wi-Fi, needs a script on the Pi")), 4);
    setGo(setRow(q, 3, I_UPD, L("Aktualizace firmwaru", "Firmware update"), L("nahrání přes prohlížeč, teď " KT_VERSION, "upload from a browser, now " KT_VERSION)), [](lv_event_t *) { if (active()) ui_toast(L("Teď to nejde, tiskne se", "Not while printing"), true); else ovOpen(OV_OTA); });
  }
}
static void setShow(int k) {
  if (setSub == k) return; setSub = k; lv_async_call([](void *) { if (!built[5]) return; lv_obj_clean(pages[5]); buildSettings(pages[5]); updSettings(); }, nullptr);
}

static void subCb(lv_event_t *e) { setShow(DIR); }
static void setHome() { setShow(-1); }

// ---- bez spojeni ----------------------------------------------------------------------------------
static struct { lv_obj_t *o, *ic, *t, *m; Btn b, c; } X;
static void restartCb(lv_event_t *) {
  if (S.link == LINK_KLIPPER) app_action(ACT_RESTART);
  else if (S.link == LINK_NOHOST || S.link == LINK_MOONRAKER) { pEdit = app_printer_cur(); ovOpen(OV_PRN); }
  else ovOpen(OV_WIFI);
}
static void offCCb(lv_event_t *) { if (S.link == LINK_KLIPPER) ovOpen(OV_PRN); else if (app_usb()) app_usb_set(false); else if (S.link == LINK_MOONRAKER || S.link == LINK_NOHOST) ovOpen(OV_WIFI); else if (S.link == LINK_NOCONF) langCb(nullptr); else ovOpen(OV_PRN); }
static void buildOffline(lv_obj_t *scr) {
  X.o = box(scr, 0, 0, W, H, BG, 0); lv_obj_add_flag(X.o, LV_OBJ_FLAG_CLICKABLE);
  X.ic = label(X.o, &ic26, MUT, I_WIFI); lv_obj_align(X.ic, LV_ALIGN_CENTER, 0, -98);
  X.t = label(X.o, &f22, TXT); lv_obj_align(X.t, LV_ALIGN_CENTER, 0, -56);
  X.m = label(X.o, &f14, MUT); lv_obj_set_width(X.m, 400); lv_obj_set_style_max_height(X.m, 88, 0); lv_label_set_long_mode(X.m, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(X.m, LV_TEXT_ALIGN_CENTER, 0); lv_obj_align(X.m, LV_ALIGN_TOP_MID, 0, 128);
  X.b = ibtn(X.o, 34, 244, 200, 50, ACC, 0x06281D, I_REFRESH, L("Restartovat Klipper", "Restart Klipper"), restartCb);
  X.c = ibtn(X.o, 246, 244, 200, 50, CARD2, TXT, I_PRN, L("Tiskárny", "Printers"), offCCb);
}
static void updOffline() {
  show(X.o, S.link != LINK_OK); if (S.link == LINK_OK) return;
  const char *t = "", *m = "", *i = I_WIFI, *bi = I_WIFI, *bt = L("Vybrat Wi-Fi", "Choose Wi-Fi"), *ci = I_PRN, *ct = L("Tiskárny", "Printers");
  switch (S.link) {
    case LINK_NOCONF: t = L("Vítej", "Welcome"); m = L("Nejdřív displej připoj k Wi-Fi.", "Connect the display to Wi-Fi first."); i = I_WIFI; ci = I_LANG; ct = prefs.en ? "Čeština" : "English"; break;
    case LINK_NOHOST: t = L("Kde je tiskárna?", "Where is your printer?"); m = L("Zadej adresu počítače s Moonrakerem, třeba 192.168.1.50.", "Enter the Moonraker address, e.g. 192.168.1.50"); i = I_PRN; bi = I_PRN; bt = L("Zadat adresu", "Enter address"); ci = I_WIFI; ct = L("Vybrat Wi-Fi", "Choose Wi-Fi"); break;
    case LINK_WIFI: t = L("Připojuji se k Wi-Fi", "Connecting to Wi-Fi"); m = S.ssid[0] ? S.ssid : L("Chvilku strpení…", "Just a moment…"); break;
    case LINK_MOONRAKER: t = L("Hledám tiskárnu", "Looking for the printer"); m = app_usb() ? L("Raspberry Pi přes USB zatím neodpovídá.", "No answer over USB yet.") : L("Raspberry Pi zatím neodpovídá.", "Moonraker is not answering yet."); i = app_usb() ? I_USB : I_REFRESH; bi = I_PRN; bt = L("Zadat adresu", "Enter address"); ci = I_WIFI; ct = app_usb() ? L("Použít Wi-Fi", "Use Wi-Fi") : L("Vybrat Wi-Fi", "Choose Wi-Fi"); break;
    default: t = L("Klipper není připravený", "Klipper is not ready"); m = S.message[0] ? S.message : L("Je tiskárna zapnutá?", "Is the printer switched on?"); i = I_ALERT; bi = I_REFRESH; bt = L("Restartovat Klipper", "Restart Klipper");
  }
  setText(X.b.ic, bi); setText(X.b.tx, bt); setText(X.c.ic, ci); setText(X.c.tx, ct);
  setText(X.ic, i); setText(X.t, t); setText(X.m, m); fg(X.ic, S.link == LINK_KLIPPER ? HOT : ACC);
}

static void pageUpd(int p) { if (p == 1) updMove(); else if (p == 2) updTemps(); else if (p == 3) updFiles(); else if (p == 4) updMacros(); else if (p == 5) updSettings(); }
static void pageBuild(int p) {
  if (p == 1) buildMove(pages[1]); else if (p == 2) buildTemps(pages[2]); else if (p == 3) { buildFiles(pages[3]); fRev = ~0u; } else if (p == 4) { buildMacros(pages[4]); mRev = ~0u; } else if (p == 5) buildSettings(pages[5]);
  built[p] = true; pageUpd(p);
}
void ui_trim() { for (int i = 1; i < NP; i++) if (i != cur && built[i]) { built[i] = false; if (i == 5) setSub = -1; lv_obj_clean(pages[i]); } }
bool ui_prebuild() { if (ov) return false; for (int i = 1; i < NP; i++) if (!built[i]) { pageBuild(i); return true; } return false; }

static void holdShow() { updHome(); pageUpd(cur); }

// ---- verejne ------------------------------------------------------------------------------------------
void ui_init() {
  lv_obj_t *scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, C(BG), 0); lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0); lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  buildFrame(scr);
  for (int i = 0; i < NP; i++) { pages[i] = group(scr, NAV, TOP, CW, CH); if (i) lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN); }
  buildHome(pages[0]);
  toast = box(scr, 0, 0, LV_SIZE_CONTENT, 34, ACCD, 17); lv_obj_set_style_pad_hor(toast, 18, 0);
  toastTx = label(toast, &f14, ACC); lv_obj_align(toastTx, LV_ALIGN_LEFT_MID, 0, 0); lv_obj_align(toast, LV_ALIGN_TOP_MID, NAV / 2, 6);
  lv_obj_add_flag(toast, LV_OBJ_FLAG_HIDDEN);
  buildOffline(scr); buildModal(scr);
}
static void uiRebuild(void *) {                 // zmena jazyka: cele UI znovu
  int p = cur; lv_obj_clean(lv_screen_active()); memset(built, 0, sizeof built); ov = kbo = nullptr; ovK = 0; toastAt = 0; cur = 0; first = true;
  ui_init(); if (curThumb) ui_set_thumb(curThumb); ui_update(S); if (p) ui_show(p);
}
void ui_update(const State &s) {
  bool wasAct = active(); S = s; holdApply(s);
  if (!lv_obj_has_flag(modal, LV_OBJ_FLAG_HIDDEN)) {      // okno uz nedava smysl
    if (S.link != LINK_OK || (mAct == ACT_CANCEL && !active()) || (mAct == ACT_START && active())) lv_obj_add_flag(modal, LV_OBJ_FLAG_HIDDEN);
  }
  if (!wasAct && active() && !first) ui_show(0);
  const char *t = S.busy && !active() ? L("Pracuji…", "Working…") : S.ps == PS_PRINTING ? L("Tiskne", "Printing") : S.ps == PS_PAUSED ? L("Pozastaveno", "Paused") : (S.nozT > 0 || S.bedT > 0) ? ((S.nozT > 0 && S.noz < S.nozT - 3) || (S.bedT > 0 && S.bed < S.bedT - 2) ? L("Nahřívá", "Heating") : L("Nahřáto", "Heated")) : L("V klidu", "Idle");
  bool on = S.ps == PS_PRINTING, warm = S.ps == PS_PAUSED || (!on && (S.nozT > 0 || S.bedT > 0));
  setText(hPillTx, t); fg(hPillTx, on ? ACC : warm ? HOT : MUT); bg(hPill, on ? ACCD : warm ? 0x3A2A0C : CARD2);
  setText(hClock, S.clock); setText(hWifi, app_usb() ? I_USB : I_WIFI);
  const char *nm = app_printer(app_printer_cur()).name; setText(hTitle, nm[0] ? nm : L("Tiskárna", "Printer"));
  lv_obj_update_layout(hTitle); lv_obj_set_x(hPill, NAV + 12 + lv_obj_get_width(hTitle));
  show(hStop.o, S.link == LINK_OK);
  setText(navIc[1], active() ? I_TUNE : I_MOVE); updHome(); pageUpd(cur); updOffline(); ovUpd();
  if (toastAt && lv_tick_elaps(toastAt) > 2500) { toastAt = 0; lv_obj_add_flag(toast, LV_OBJ_FLAG_HIDDEN); }
  first = false;
}

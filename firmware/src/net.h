#pragma once
#include "ui.h"
struct Cfg { char ssid[33] = "", pass[65] = ""; PrinterCfg prn[NPRN] = {}; uint8_t act = 0; bool inv = false, usb = false; };
extern Cfg cfg;
void cfg_load(); void cfg_save(); void cfg_active(PrinterCfg &p);
void net_start(); void net_tz();
extern uint8_t *bigBuf;            // 32 kB kreslici buffer, pri wantMem == 2 patri dekoderu
extern volatile bool reThumb;      // znovu stahnout a dekodovat nahled (diagnostika)
extern volatile uint8_t wantMem;   // 1 = sit prosi UI o pamet, 2 = uvolneno, 0 = hotovo
extern volatile bool netPause;     // behem nahravani firmwaru se tiskarna neobtezuje
void net_get(State &out);
extern volatile uint8_t thumbState;          // 0 neni, 1 nacita se (UI ma skryt), 2 schovano, 3 hotovo
extern lv_image_dsc_t thumbImg;
bool net_toast(char *txt, size_t n, bool &err);
void ota_tick(); void ota_state(State &s);

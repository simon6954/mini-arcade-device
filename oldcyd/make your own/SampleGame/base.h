// shared by the SD card games: screen, capacitive touch, buttons, the pause menu, sleep, and the way back to the arcade
#include <LovyanGFX.hpp>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "board.h"
#include "power.h"
#include "touchmap.h"
Preferences pr;
LGFX_Sprite view(&lcd);
bool rot180 = false; TouchMap tmap; Snap snap; bool snapOn = true;
int tx = 0, ty = 0; bool held = false, tap = false;
void (*onQuit)() = 0;                                 // saves the game: called before leaving and before sleeping
void (*radioOff)() = 0;                               // only the games that use WiFi set this
void (*menuTick)() = 0;                               // runs while the pause menu is open
void nap() { if (onQuit) onQuit(); if (radioOff) radioOff(); coldOff(); }
int tapN = 0;                                         // how many taps since the last look (more than one if the game was busy)
void readTouch() {
  if (holdFired) nap();
  static uint32_t lastOn = 0; int rx = 0, ry = 0; bool was = held, on = fingerLive(rx, ry) == 1; uint32_t now = millis();
  if (on) lastOn = now;
  else if (was && now - lastOn < 25) { tap = false; tapN = 0; return; }      // one missed reading is not a lift
  tapN = tapsIn.feed(latch, on, now);
  if (!on && tapN) { rx = latch.x; ry = latch.y; on = true; }           // a quick tap that was over before this frame was done
  held = on; tap = held && tapN > 0;
  if (!held) return;
  tmap.map(rx, ry, rot180, tx, ty);
  if (tap && snapOn) snap.fix(tx, ty, 12);
}
bool in(int x, int y, int w, int h) { return tx >= x && tx < x + w && ty >= y && ty < y + h; }
void cls() { lcd.fillScreen(0); snap.clear(); }
void button(int x, int y, int w, int h, const char* s, uint16_t c) {
  snap.add(x, y, w, h, true);
  lcd.fillRoundRect(x, y, w, h, 5, c); lcd.setTextSize(1); lcd.setTextColor(0xFFFF, c); lcd.setTextDatum(middle_center); lcd.drawString(s, x + w/2, y + h/2);
}
void text(const String& s, int x, int y, uint16_t c = 0xFFFF, int size = 1, uint16_t bg = 0) {
  lcd.setTextSize(size); lcd.setTextColor(c, bg); lcd.setTextDatum(middle_center); lcd.drawString(s, x, y); lcd.setTextSize(1);
}
void leave() { if (onQuit) onQuit(); lcd.setBrightness(0); ESP.restart(); }
float frameDt() { static uint32_t last = millis(); float d = min(.1f, (millis() - last) / 1000.f); last = millis(); return d; }
// ---- the MENU button sits at the top middle, away from the corners, and opens big buttons in the middle of the screen
const int MBX = 88, MBW = 64;
void menuButton() { button(MBX, 1, MBW, 22, "MENU", 0x2B4B); }
bool menuTapped() { return tap && ty < 38 && tx >= MBX - 12 && tx < MBX + MBW + 12; }
void liftWait() { do { readTouch(); delay(8); } while (held); tap = false; tapsIn.skip(latch); }
int gameMenu(const char* a = 0, const char* b = 0) {   // 0 keep playing, 1 or 2 the game's own choices. Leaving and turning off happen in here
  const char* L[5] = {"KEEP PLAYING", a, b, "TURN OFF", "EXIT TO ARCADE"}; const uint16_t C[5] = {0x0400, 0x2B4B, 0x2B4B, 0x6180, 0x8000};
  bool so = snapOn; snapOn = true; int n = 3 + (a != 0) + (b != 0), h = n == 5 ? 42 : 46, gap = 10, res = -1;
  cls(); int y0 = 170 - (n * h + (n - 1) * gap) / 2; text("PAUSED", 120, y0 - 22, 0xFFE0, 2);
  for (int i = 0, y = y0; i < 5; i++) if (L[i]) { button(30, y, 180, h, L[i], C[i]); y += h + gap; }
  liftWait();
  while (res < 0) {
    readTouch(); delay(10); if (menuTick) menuTick(); if (!tap) continue;
    for (int i = 0, y = y0; i < 5; i++) if (L[i]) { if (in(30, y, 180, h)) res = i; y += h + gap; }
    if (res == 4) leave();
    if (res == 3) { liftWait(); nap(); res = -1; }
  }
  liftWait(); cls(); snapOn = so; return res;
}
void loadTouch() {
  tmap.plain();
  TouchMap t; if (pr.getBytesLength("cal4") == sizeof t && pr.getBytes("cal4", &t, sizeof t) == sizeof t && t.ok()) tmap = t;
  else if (pr.getBool("cal3", false)) { t.from4(pr.getBool("sw", false), pr.getFloat("aL", 25), pr.getFloat("aR", 214), pr.getFloat("bT", 25), pr.getFloat("bB", 294)); if (t.ok()) tmap = t; }
}
void base() {
  const esp_partition_t* f = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
  if (f) esp_ota_set_boot_partition(f);                 // any restart from here goes back to the arcade
  pr.begin("arcade", false);
  loadTouch(); rot180 = pr.getBool("r180", false);
  lcd.init(); lcd.setRotation(rot180 ? 2 : 0); lcd.setBrightness(200);
  delay(120);
  xptInit();
  lcd.fillScreen(0); holdBegin();
}

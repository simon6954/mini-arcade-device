// power.h - the 30 second hold and the sleep mode, shared by the arcade and every card game.
// The watcher runs by itself on the other processor core and reads the touch chip directly, so it still works when a game is stuck.
#pragma once
#include "hold.h"
#include <esp_system.h>
#include <nvs.h>
#include "driver/i2c.h"
volatile bool holdFired = false, napping = false;
volatile uint32_t holdFiredAt = 0;
volatile uint8_t brKeep = 200;                       // screen brightness to go back to
HoldDetect holdD; TapLatch latch; TapReader tapsIn;
const int NAP_LED = 4;                               // its own light channel, so the red light never disturbs the screen light
#if BOARD_NICEMCU
int fingerRead(int& x, int& y) {                     // 1 finger, 0 none, -1 no answer
  uint8_t reg = 1, b[6];
  if (i2c_master_write_read_device(I2C_NUM_0, T_ADDR, &reg, 1, b, 6, pdMS_TO_TICKS(20)) != ESP_OK) return -1;
  if (!(b[1] & 15)) return 0;
  x = ((b[2] & 15) << 8) | b[3]; y = ((b[4] & 15) << 8) | b[5]; return 1;
}
// Out of the box this chip restarts itself after 5 to 10 seconds of a steady touch, which would hide a 30 second hold. Zero turns that off.
void chipKeepHold() {
  uint8_t a[2] = {0xFB, 0}, b[2] = {0xFC, 0};
  i2c_master_write_to_device(I2C_NUM_0, T_ADDR, a, 2, pdMS_TO_TICKS(20)); i2c_master_write_to_device(I2C_NUM_0, T_ADDR, b, 2, pdMS_TO_TICKS(20));
}
int fingerLive(int& x, int& y) { return fingerRead(x, y); }
#else
// Old yellow board: the XPT2046 resistive chip is read by hand on its own pins. Both processor cores read it (the main loop and the
// hold watcher), so one lock keeps their clock pulses apart. Pen down = the IRQ pin is pulled low.
#if OLD_STD
portMUX_TYPE xptLock = portMUX_INITIALIZER_UNLOCKED;
bool xptReady = false;
void xptInit() {
  pinMode(T_CS, OUTPUT); digitalWrite(T_CS, HIGH); pinMode(T_CLK, OUTPUT); digitalWrite(T_CLK, LOW);
  pinMode(T_MOSI, OUTPUT); pinMode(T_MISO, INPUT); pinMode(T_IRQ, INPUT); xptReady = true;
}
uint16_t xptRead(uint8_t cmd) {
  uint16_t v = 0;
  portENTER_CRITICAL(&xptLock);
  digitalWrite(T_CS, LOW);
  for (int i = 7; i >= 0; i--) { digitalWrite(T_MOSI, (cmd >> i) & 1); digitalWrite(T_CLK, HIGH); digitalWrite(T_CLK, LOW); }
  for (int i = 0; i < 16; i++) { digitalWrite(T_CLK, HIGH); digitalWrite(T_CLK, LOW); v = (v << 1) | (digitalRead(T_MISO) ? 1 : 0); }
  digitalWrite(T_CS, HIGH);
  portEXIT_CRITICAL(&xptLock);
  return (v >> 3) & 0x0FFF;
}
bool xptRaw(uint16_t& rx, uint16_t& ry) {            // raw 0..4095 readings, false = nobody touching
  if (!xptReady || digitalRead(T_IRQ)) return false;
  rx = xptRead(0xD0); ry = xptRead(0x90);
  if (digitalRead(T_IRQ) || rx == 0 || rx >= 4095 || ry == 0 || ry >= 4095) return false;
  rx = ((uint32_t)rx * 240) >> 12; ry = ((uint32_t)ry * 320) >> 12;      // the touch setup and the rest of the program expect numbers about the size of the screen
  return true;
}
#else
uint16_t xptRead(uint8_t cmd) {                       // by hand, only used right before deep sleep so the chip keeps its pen interrupt on
  uint16_t v = 0;
  digitalWrite(T_CS, LOW);
  for (int i = 7; i >= 0; i--) { digitalWrite(T_MOSI, (cmd >> i) & 1); digitalWrite(T_CLK, HIGH); digitalWrite(T_CLK, LOW); }
  for (int i = 0; i < 16; i++) { digitalWrite(T_CLK, HIGH); digitalWrite(T_CLK, LOW); v = (v << 1) | (digitalRead(T_MISO) ? 1 : 0); }
  digitalWrite(T_CS, HIGH);
  return (v >> 3) & 0x0FFF;
}
void xptInit() { pinMode(T_IRQ, INPUT); }            // the screen driver already runs the touch chip
// The touch chip shares the screen's wires, so only the main program may talk to it. Every reading it takes is posted here,
// and the 30 second watcher on the other core reads the posted note instead of touching the wires itself.
volatile bool pubOn = false; volatile uint16_t pubX = 0, pubY = 0; volatile uint32_t pubAt = 0;
bool xptRaw(uint16_t& rx, uint16_t& ry) {            // raw 0..4095 readings, false = nobody touching
  bool ok = lcd.getTouchRaw(&rx, &ry) && rx > 0 && rx < 4095 && ry > 0 && ry < 4095;     // 0 and 4095 are bad reads
  if (ok) { rx = ((uint32_t)rx * 240) >> 12; ry = ((uint32_t)ry * 320) >> 12; pubX = rx; pubY = ry; }     // numbers about the size of the screen, which the touch setup expects
  pubOn = ok; pubAt = millis();
  return ok;
}
#endif
#if OLD_STD
int fingerRead(int& x, int& y) {                     // 1 finger, 0 none. x and y are raw chip units
  uint16_t rx, ry; if (!xptRaw(rx, ry)) return 0;
  x = rx; y = ry; return 1;                          // raw chip units 0..4095, the same units the touch calibration uses
}
int fingerLive(int& x, int& y) { return fingerRead(x, y); }
#else
int fingerRead(int& x, int& y) {                     // the posted note from the main program: 1 finger, 0 none
  if (!pubOn || millis() - pubAt > 40000) return 0;
  x = pubX; y = pubY; return 1;
}
int fingerLive(int& x, int& y) {                     // main program only: ask the chip now
  uint16_t rx, ry; if (!xptRaw(rx, ry)) return 0;
  x = rx; y = ry; return 1;
}
#endif
void chipKeepHold() {}
#endif
void napLight(bool on) {                             // faint red. The light is wired so that a high pin is off
  pinMode(PIN_LG, OUTPUT); digitalWrite(PIN_LG, HIGH); pinMode(PIN_LB, OUTPUT); digitalWrite(PIN_LB, HIGH);
  if (on) { ledcSetup(NAP_LED, 2000, 8); ledcAttachPin(PIN_LR, NAP_LED); ledcWrite(NAP_LED, 238); }
  else { ledcDetachPin(PIN_LR); pinMode(PIN_LR, OUTPUT); digitalWrite(PIN_LR, HIGH); }
}
void napForce() {                                    // the program never answered: restart straight into sleep
  nvs_handle_t h;
  if (nvs_open("arcade", NVS_READWRITE, &h) == ESP_OK) { nvs_set_u8(h, "slp", 1); nvs_commit(h); nvs_close(h); }
  esp_restart();
}

#if !BOARD_NICEMCU
// The 30 second hold on the old board: everything goes off for real. Deep sleep stops both processors, the radio and the memory (the
// program is gone), only the touch chip and the clock keep listening. Saved settings and the SD card are untouched. Touching the
// screen starts the arcade from the very beginning, and "redo" tells it to offer touch and WiFi setup again.
void coldOff() {
  static volatile bool going = false;
  if (going) { for (;;) delay(100); }
  going = true; napping = true;
  nvs_handle_t h;
  if (nvs_open("arcade", NVS_READWRITE, &h) == ESP_OK) { nvs_set_u8(h, "redo", 1); nvs_commit(h); nvs_close(h); }
  lcd.setBrightness(0);
  int x = 0, y = 0; uint32_t q = millis(), t0 = q;
  while (millis() - q < 400 && millis() - t0 < 20000) { if (digitalRead(T_IRQ) == 0) q = millis(); delay(15); }      // the finger has to lift first or it wakes straight away
#if !OLD_STD
  pinMode(15, OUTPUT); digitalWrite(15, HIGH);                                                                           // the screen must not hear the touch chip's wires
  pinMode(T_CS, OUTPUT); digitalWrite(T_CS, HIGH); pinMode(T_CLK, OUTPUT); digitalWrite(T_CLK, LOW); pinMode(T_MOSI, OUTPUT); pinMode(T_MISO, INPUT);
  xptRead(0xD0); xptRead(0x90);                                                                                         // leaves the touch chip's pen interrupt on
#endif
  digitalWrite(PIN_BL, LOW); pinMode(PIN_BL, OUTPUT);
  pinMode(PIN_LR, OUTPUT); pinMode(PIN_LG, OUTPUT); pinMode(PIN_LB, OUTPUT); digitalWrite(PIN_LR, HIGH); digitalWrite(PIN_LG, HIGH); digitalWrite(PIN_LB, HIGH);   // light is wired so a high pin is off
  digitalWrite(T_CS, HIGH); digitalWrite(T_CLK, LOW); digitalWrite(T_MOSI, LOW);
  const int hp[] = {PIN_BL, PIN_LR, PIN_LG, PIN_LB, T_CS, T_CLK, T_MOSI};
  for (int p : hp) gpio_hold_en((gpio_num_t)p);
  gpio_deep_sleep_hold_en();
  esp_sleep_enable_ext0_wakeup((gpio_num_t)T_IRQ, 0);                                                                // the touch chip pulls this pin low when touched
  esp_deep_sleep_start();
}
#endif
void holdTask(void*) {
  bool warn = false; uint32_t setAt = 0;
  for (;;) {
    if (napping) { holdD.reset(); warn = false; vTaskDelay(pdMS_TO_TICKS(60)); continue; }
    int x = 0, y = 0, r = fingerRead(x, y); uint32_t now = millis();
    if (r == 1 && (!holdD.on || now - setAt > 1000)) { chipKeepHold(); setAt = now; }
    latch.feed(r, x, y, now); int s = holdD.feed(r, x, y, now);
    if (!holdFired) {
      if (s == 1 && !warn) { warn = true; brKeep = lcd.getBrightness(); lcd.setBrightness(brKeep / 8 + 3); }   // goes dim 5 seconds before: let go to stay on
      if (s == 0 && warn) { warn = false; lcd.setBrightness(brKeep); }
      if (s == 2) { if (!warn) brKeep = lcd.getBrightness(); warn = false; holdFiredAt = now; holdFired = true; lcd.setBrightness(0); napLight(true); }
    } else if (now - holdFiredAt > 2500) {
#if BOARD_NICEMCU
      napForce();
#else
      coldOff();                                       // the program did not answer in time: switch off anyway
#endif
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
void holdBegin() { xTaskCreatePinnedToCore(holdTask, "hold", 3584, 0, 4, 0, 0); }
// Everything stops here: screen and WiFi off, processor slowed down, only the clock and the touch check left. Returns when someone touches
// the screen, or when also() says so (an alarm). The program carries on where it was.
void sleepHere(bool (*also)()) {
  if (!holdFired) brKeep = lcd.getBrightness();
  napping = true; holdFired = false;
  lcd.setBrightness(0); lcd.sleep(); napLight(true);
  setCpuFrequencyMhz(80);
  int x = 0, y = 0, sx = -1, sy = -1, seen = 0, r; uint32_t quiet = millis(), t0 = quiet; bool woke = false;
  while (millis() - quiet < 350 && millis() - t0 < 60000) {               // the finger that turned it off has to lift first
    r = fingerLive(x, y); if (r == 1) { quiet = millis(); sx = x; sy = y; } delay(15);
  }
  bool stuck = millis() - quiet < 350;                                    // something is resting on the glass: wait for a touch somewhere else
  while (!woke) {
    if (also && also()) break;
    r = fingerLive(x, y);
    if (r == 1 && !(stuck && abs(x - sx) < 40 && abs(y - sy) < 40)) { woke = ++seen >= 2; delay(10); }
    else { if (r == 0) { seen = 0; stuck = false; } delay(40); }
  }
  setCpuFrequencyMhz(240);
  lcd.wakeup(); napLight(false); lcd.setBrightness(brKeep < 12 ? 200 : brKeep);
  quiet = t0 = millis();
  while (millis() - quiet < 200 && millis() - t0 < 3000) { if (fingerLive(x, y) == 1) quiet = millis(); delay(10); }   // the touch that wakes it presses nothing
  holdFired = false; napping = false; tapsIn.skip(latch);
}

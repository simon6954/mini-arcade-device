// Sample Game for the old CYD: tap the circle before it moves. Copy this folder, rename it, and change the game.
// The five files next to this one (board.h base.h power.h hold.h touchmap.h) are shared. Leave them as they are.
#include <LovyanGFX.hpp>
#include "base.h"
// The screen is 240 wide and 320 tall. Pixel (0,0) is the top left corner.
int score = 0, best = 0;            // best is saved in the board's memory
int cx = 120, cy = 160;             // where the circle is
uint32_t moveAt = 0;                // when the circle should jump
void drawScore() {                  // text(string, x, y, color, size, backgroundColor) draws centered text
  text("Score " + String(score) + "   Best " + String(best), 120, 14, 0xFFFF, 1, 0);
}
void jump() {                       // erase the old circle (color 0 is black) and draw a new one
  lcd.fillCircle(cx, cy, 24, 0);
  cx = random(30, 210); cy = random(60, 290);
  lcd.fillCircle(cx, cy, 24, lcd.color565(80, 200, 120));
  moveAt = millis() + max(400, 1500 - score * 40);      // it gets faster
}
void saveBest() { pr.putInt("sbest", best); }
void setup() {
  base();                           // starts the screen, touch, sleep and the 30 second hold. Always the first line.
  onQuit = saveBest;                // called before the game leaves or the board sleeps
  best = pr.getInt("sbest", 0);     // pr is the saved memory (Preferences)
  cls(); menuButton(); drawScore(); jump();
}
void loop() {
  readTouch();                      // updates tap, held, tx, ty. Call once every loop
  if (menuTapped()) {               // the MENU button in the corner: pause menu with a way back to the arcade
    gameMenu(); cls(); menuButton(); drawScore(); jump(); return;
  }
  if (tap) {                        // tap is true for one loop when a finger lands
    if ((tx - cx) * (tx - cx) + (ty - cy) * (ty - cy) < 28 * 28) {
      score++; if (score > best) { best = score; saveBest(); }
      drawScore(); jump();
    }
  }
  if (millis() > moveAt) { score = 0; drawScore(); jump(); }      // too slow: start over
  delay(10);
}

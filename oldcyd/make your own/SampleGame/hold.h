// hold.h - "one finger has stayed on the glass for 30 seconds". Uses only whether the glass is touched, never where the
// arcade thinks the finger is, so it works with bad or no touch calibration. Lifting starts it over, so fast tapping never adds up.
#pragma once
#include <stdint.h>
#ifndef HOLD_MOVE
#define HOLD_MOVE 45
#endif
#include <stdlib.h>
struct HoldDetect {
  static const uint32_t WARN_MS = 25000, FIRE_MS = 30000;
  static const int MOVE = HOLD_MOVE;                        // sliding this far is playing or drawing, not holding still
  bool on = false; uint32_t t0 = 0, zero = 0, seen = 0; int ax = 0, ay = 0, blips = 0, nz = 0;
  void reset() { on = false; zero = 0; blips = 0; nz = 0; }
  // rd: 1 finger, 0 no finger, -1 the touch chip did not answer. Returns 0 nothing, 1 nearly there (warn), 2 thirty seconds reached
  int feed(int rd, int x, int y, uint32_t ms) {
    if (rd == 1) {
      if (!on) { on = true; t0 = ms; ax = x; ay = y; blips = 0; }
      else if (zero && ++blips > 20) { t0 = ms; ax = x; ay = y; blips = 0; }     // it keeps coming and going: that is tapping
      zero = 0; nz = 0; seen = ms;
      if (abs(x - ax) > MOVE || abs(y - ay) > MOVE) { t0 = ms; ax = x; ay = y; blips = 0; }
    } else if (on) {
      if (rd == 0) { nz++; if (!zero) zero = ms ? ms : 1; }
      if ((nz >= 3 && ms - zero >= 24) || (zero && ms - zero > 300) || ms - seen > 3000) reset();     // lifted (one odd reading is forgiven)
    }
    if (!on) return 0;
    uint32_t h = ms - t0;
    return h >= FIRE_MS ? 2 : h >= WARN_MS ? 1 : 0;
  }
};

// Remembers taps that begin and end while a slow frame is being drawn, so no quick tap is lost.
struct TapLatch {
  volatile uint32_t downs = 0, at = 0; volatile int x = 0, y = 0; bool on = false; int nz = 0;
  void feed(int rd, int px, int py, uint32_t ms) {
    if (rd == 1) { x = px; y = py; nz = 0; if (!on) { on = true; at = ms; downs = downs + 1; } }
    else if (rd == 0 && on && ++nz >= 2) on = false;
  }
};
struct TapReader {                                     // the program's side of it
  uint32_t seen = 0, mine = 0; bool was = false;
  void skip(const TapLatch& l) { seen = l.downs; }
  // on: a finger is there right now. Returns how many new presses there are since the last call
  int feed(const TapLatch& l, bool on, uint32_t ms) {
    uint32_t d = l.downs; int n = (int)(d - seen); seen = d;
    if (on && !was) { mine = ms; if (n < 1) { n = 1; early = true; } else early = false; }        // seen here first: the watcher will report the same press in a moment
    else if (n > 0 && early) { n--; early = false; }
    was = on;
    if (!on && n > 0 && ms - l.at > 400) n = 0;                                                    // an old tap from a busy moment
    return n;
  }
  bool early = false;
};

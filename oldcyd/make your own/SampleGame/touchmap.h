// touchmap.h - turns what the touch chip reports into a place on the screen, and works out that map from a set of finger presses.
#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <initializer_list>
struct TouchMap {                                   // screen x = ax*rawx + bx*rawy + cx, the same for y (screen the normal way up)
  static const uint32_t MAGIC = 0x54434C34;
  uint32_t magic; float ax, bx, cx, ay, by, cy;
  #if defined(BOARD_NICEMCU) && !BOARD_NICEMCU
  void plain() { magic = 0; ax = 1; bx = 0; cx = 0; ay = 0; by = 1; cy = 0; }
#else
  void plain() { magic = 0; ax = 1; bx = 0; cx = 0; ay = 0; by = 1; cy = 0; }
#endif   // this chip already reports screen positions, so this is close
  void from4(bool sw, float aL, float aR, float bT, float bB) {                 // the older 4 corner calibration
    float kx = 189 / (aR - aL), ky = 269 / (bB - bT);
    ax = sw ? 0 : kx; bx = sw ? kx : 0; cx = 25 - aL * kx; ay = sw ? ky : 0; by = sw ? 0 : ky; cy = 25 - bT * ky; magic = MAGIC;
  }
  bool sane() const {
    for (float v : {ax, bx, cx, ay, by, cy}) if (!(fabsf(v) < 2000)) return false;
    float sx = hypotf(ax, bx), sy = hypotf(ay, by), det = ax * by - bx * ay;
    return sx > .6f && sx < 1.7f && sy > .6f && sy < 1.7f && fabsf(det) > .75f * sx * sy;
  }
  bool ok() const { return magic == MAGIC && sane(); }
  void at(float rx, float ry, float& x, float& y) const { x = ax * rx + bx * ry + cx; y = ay * rx + by * ry + cy; }
  void map(int rx, int ry, bool flip, int& x, int& y) const {
    float fx, fy; at(rx, ry, fx, fy);
    x = fx < 0 ? 0 : fx > 239 ? 239 : (int)(fx + .5f); y = fy < 0 ? 0 : fy > 319 ? 319 : (int)(fy + .5f);
    if (flip) { x = 239 - x; y = 319 - y; }
  }
};
// Least squares over many presses. A finger is wide, so no single press is trusted: the odd one out is dropped and the rest are averaged.
struct TouchFit {
  struct P { float rx, ry, tx, ty, wx, wy; };
  static const int MAX = 40; P p[MAX]; int n = 0; float miss = 0; int dropped = 0;
  void clear() { n = 0; miss = 0; dropped = 0; }
  void point(float rx, float ry, float tx, float ty) { if (n < MAX) p[n++] = {rx, ry, tx, ty, 1, 1}; }
  void onRow(float rx, float ry, float ty) { if (n < MAX) p[n++] = {rx, ry, 0, ty, 0, .35f}; }    // slid along a level line: only the height is known
  void onCol(float rx, float ry, float tx) { if (n < MAX) p[n++] = {rx, ry, tx, 0, .35f, 0}; }
  static bool solve(double m[3][4], float* o) {
    for (int c = 0; c < 3; c++) {
      int b = c; for (int r = c + 1; r < 3; r++) if (fabs(m[r][c]) > fabs(m[b][c])) b = r;
      if (fabs(m[b][c]) < 1e-6) return false;
      if (b != c) for (int k = 0; k < 4; k++) { double t = m[b][k]; m[b][k] = m[c][k]; m[c][k] = t; }
      for (int r = 0; r < 3; r++) if (r != c) { double f = m[r][c] / m[c][c]; for (int k = c; k < 4; k++) m[r][k] -= f * m[c][k]; }
    }
    for (int i = 0; i < 3; i++) o[i] = (float)(m[i][3] / m[i][i]);
    return true;
  }
  bool axis(bool isX, float* o) const {
    double m[3][4] = {};
    for (int i = 0; i < n; i++) {
      double w = isX ? p[i].wx : p[i].wy; if (w <= 0) continue;
      double v[3] = {p[i].rx - 120.0, p[i].ry - 160.0, 1}, t = isX ? p[i].tx : p[i].ty;     // centred, which keeps the sums well behaved
      for (int a = 0; a < 3; a++) { for (int b = 0; b < 3; b++) m[a][b] += w * v[a] * v[b]; m[a][3] += w * v[a] * t; }
    }
    if (!solve(m, o)) return false;
    o[2] -= o[0] * 120 + o[1] * 160; return true;
  }
  bool once(TouchMap& t) const { float a[3], b[3]; if (!axis(true, a) || !axis(false, b)) return false; t.ax = a[0]; t.bx = a[1]; t.cx = a[2]; t.ay = b[0]; t.by = b[1]; t.cy = b[2]; t.magic = TouchMap::MAGIC; return true; }
  float err(const TouchMap& t, int i) const { float x, y; t.at(p[i].rx, p[i].ry, x, y); return hypotf(p[i].wx >= 1 ? x - p[i].tx : 0, p[i].wy >= 1 ? y - p[i].ty : 0); }
  bool run(TouchMap& t) {                             // false = the presses did not line up with the targets
    dropped = 0;
    while (true) {
      if (!once(t)) return false;
      int full = 0, bad = -1; float worst = 0, sum = 0;
      for (int i = 0; i < n; i++) if (p[i].wx >= 1 && p[i].wy >= 1) { float e = err(t, i); full++; sum += e; if (e > worst) { worst = e; bad = i; } }
      if (full < 5) return false;
      miss = sum / full; float rest = (sum - worst) / (full - 1);
      if (dropped < 2 && full > 7 && worst > 12 && worst > 2.2f * rest) { p[bad] = p[--n]; dropped++; continue; }
      return t.sane() && miss <= 14;
    }
  }
};
// Is the finger still going the right way along a line? Used by the slide test.
struct SlideTest {
  float lo = 1e9f, hi = -1e9f, last = 0; uint32_t seen = 0, start = 0; int lifts = 0, jumps = 0, got = 0;
  void clear() { *this = SlideTest(); }
  void feed(bool on, float along, uint32_t ms) {
    if (!on) { if (got && seen && ms - seen > 120) { lifts++; seen = 0; } return; }
    if (!got) start = ms;
    if (got && seen && fabsf(along - last) > 60) jumps++;
    seen = ms; last = along; got++; if (along < lo) lo = along; if (along > hi) hi = along;
  }
  bool done(float from, float to) const { return got >= 8 && lo <= from && hi >= to; }
};
// Picks the button a near miss was meant for. Only reaches a little way, and never takes a tap from something else on the screen.
struct Snap {
  struct B { int16_t x, y, w, h; bool target; }; static const int MAX = 72; B b[MAX]; int n = 0;
  void clear() { n = 0; }
  void add(int x, int y, int w, int h, bool target) {
    for (int i = 0; i < n; i++) if (b[i].x == x && b[i].y == y && b[i].w == w && b[i].h == h) { b[i].target |= target; return; }
    if (target) for (int i = 0; i < n; ) { if (b[i].target && x < b[i].x + b[i].w && b[i].x < x + w && y < b[i].y + b[i].h && b[i].y < y + h) b[i] = b[--n]; else i++; }   // drawn over an old one
    if (n < MAX) b[n++] = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, target};
  }
  bool fix(int& x, int& y, int reach) const {
    int best = reach * reach + 1, bi = -1;
    for (int i = 0; i < n; i++) {
      const B& r = b[i]; int dx = x < r.x ? r.x - x : x >= r.x + r.w ? x - (r.x + r.w - 1) : 0, dy = y < r.y ? r.y - y : y >= r.y + r.h ? y - (r.y + r.h - 1) : 0;
      if (!dx && !dy) return false;
      if (r.target && dx * dx + dy * dy < best) { best = dx * dx + dy * dy; bi = i; }
    }
    if (bi < 0) return false;
    const B& r = b[bi]; int ix = r.w > 8 ? 3 : 0, iy = r.h > 8 ? 3 : 0;
    x = x < r.x + ix ? r.x + ix : x > r.x + r.w - 1 - ix ? r.x + r.w - 1 - ix : x; y = y < r.y + iy ? r.y + iy : y > r.y + r.h - 1 - iy ? r.y + r.h - 1 - iy : y;
    return true;
  }
};

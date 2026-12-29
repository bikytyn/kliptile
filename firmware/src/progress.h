#pragma once
// Remaining time and percent from the slicer estimate. Keeps the slicer seconds already done, so a speed change in the middle of a print counts.
#include <math.h>
#include <stdint.h>
struct Progress {
  float done = 0, el0 = -1, p0 = -1, base = 0; bool m73 = false;   // done, base = slicer seconds
  int32_t remaining = -1; float pct = 0;
  void reset() { *this = Progress(); }
  // el: print time so far, est: slicer estimate (0 = unknown), sf: speed factor, bytes: share of the G-code read,
  // sd / disp: progress of virtual_sdcard / display_status (they differ only when the file has M73)
  void update(float el, float est, float sf, float bytes, float sd, float disp) {
    if (sf < .1f) sf = .1f;
    if (el0 < 0 || el < el0 - 1) { reset(); done = el; el0 = el; }   // new print, or display started during one
    float add = (el - el0) * sf; el0 = el; done += add;
    if (fabsf(disp - sd) > .003f) m73 = true;
    if (m73 && est > 0) {                                            // M73 P: whole percents of slicer time, count inside a percent
      if (disp != p0) { p0 = disp; base = disp * est; }
      if (done < base) done = base;
      if (done > base + est * .01f) done = base + est * .01f;
    }
    float rs = est > 0 ? est - done : -1, rf = bytes > .02f ? el / bytes - el : -1;
    // the slicer estimate is better than the share of bytes; bytes only when it runs out
    float r = rs > 60 || (m73 && est > 0) ? (rs > 0 ? rs : 0) / sf : rf > 0 ? (est > 0 ? fminf(rf, 600) : rf) : -1;
    remaining = (int32_t)r; pct = bytes;
    if (est > 0 && r >= 0 && el > 0 && done > 0) pct = fminf(.99f, done / (done + r * sf));
  }
};

#ifndef NFW_CLOCK_SYNC_H
#define NFW_CLOCK_SYNC_H
#include <stdint.h>

struct GpsClockFilter {
  static const int32_t DAY = 86400000L;
  static const uint32_t GAP_RESET_MS = 20000UL;

  int32_t  cur = 0, prev = 0;
  bool     hasCur = false, hasPrev = false;
  uint32_t winStart = 0, lastParse = 0;

  static int32_t wrapDay(int32_t v) {
    while (v < 0)    v += DAY;
    while (v >= DAY) v -= DAY;
    return v;
  }
  static int32_t diffDay(int32_t a, int32_t b) {
    int32_t d = a - b;
    if (d >  DAY / 2) d -= DAY;
    if (d < -DAY / 2) d += DAY;
    return d;
  }
  static int32_t modDay(uint32_t ms) { return (int32_t)(ms % (uint32_t)DAY); }

  void reset() { hasCur = hasPrev = false; }
  bool valid() const { return hasCur; }

  void add(int32_t epochTodMs, int32_t latencyMs, uint32_t parseMs, uint32_t windowMs = 16000UL) {
    if (hasCur && (parseMs < lastParse || (parseMs - lastParse) > GAP_RESET_MS)) reset();
    lastParse = parseMs;
    const int32_t c = wrapDay(epochTodMs + latencyMs - modDay(parseMs));
    if (!hasCur) { cur = c; hasCur = true; hasPrev = false; winStart = parseMs; return; }
    const int32_t d = diffDay(c, cur);
    if (d > 500) { cur = c; hasPrev = false; winStart = parseMs; return; }
    if (d > 0) cur = c;
    if (parseMs - winStart >= windowMs) { prev = cur; hasPrev = true; cur = c; winStart = parseMs; }
  }

  int32_t offset() const {
    int32_t best = cur;
    if (hasPrev && diffDay(prev, best) > 0) best = prev;
    return best;
  }
  int32_t todAt(uint32_t nowMs) const { return wrapDay(modDay(nowMs) + offset()); }
};

#endif

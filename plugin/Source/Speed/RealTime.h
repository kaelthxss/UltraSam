/* UltraSam - real seconds as a span from the plugin's start. The engine's timer counts from the PC's start (rdtsc: about
 * 600000 s for a week up), and its GetSeconds says "use for time spans only!": Sam keeps his FPU at 24-bit precision in
 * his ticks and his rendering, and there a double that big holds 1/16 s steps - a 0.05 s time stop lasted 0.037 or
 * 0.074 and the world caught up after it (2026-10-27, the owner's PC up 9 days). The span is the timer's own ticks
 * subtracted whole, then seconds: a quarter of a millisecond after an hour's play, 4 ms after a day's. */
#ifndef ULTRASAM_REALTIME_H
#define ULTRASAM_REALTIME_H

#include "StdH.h"

namespace realtime {

// Real s since its first ask (the plugin's first frames).
inline DOUBLE Now(void) {
  static CTimerValue tvBase((__int64)-1);
  const CTimerValue tv = _pTimer->GetHighPrecisionTimer();
  if (tvBase.tv_llValue < 0) tvBase = tv;
  return CTimerValue(tv - tvBase).GetSeconds();
};

}; // namespace

#endif

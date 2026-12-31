/* UltraSam - our waits and spans of Sam's game time counted as early in a game, at any hour of it.
 *
 * His game time is a float a tick adds 0.05 to (his server's srv_tmLastProcessedTick += TickQuantum), and the float's
 * step grows with it: from 4096 s (68 min of one game - a level's end doesn't reset it, a saved game keeps it) a tick
 * adds 0.0498, from 16384 s 0.0508 - while the ticks come 20 a real second all the same. So a wait counted in its
 * seconds came a tick late there and a span read in them came out short: our revolver at game time 10750 s fired every
 * 11 ticks, not 10 (4 shots in 2 s held, not 5) - as Sam's laser slows after an hour (the owner, 2026-11-15).
 *
 * Ours: a wait set as its seconds in his at that size (After), a span read back the same way (Since) - its ticks as early
 * in a game, at every hour of it (float32 arithmetic checked from 20 s to 40000 s, 2026-11-15). Up to 4096 s his step
 * is 0.05 within 0.1 %, yet a wait right on a tick's edge, checked with no slack, came a tick late by the hour even
 * there: the rocket launcher's 1 s was 21 ticks at game time 16-64, 256-1024 and 4096-16384 s (20 elsewhere), a 0.25 s
 * wait 6 ticks - 20 and 5 now at any time. Our logic only: Sam's own waits stay his (Classics Patch's FixTimers
 * shortens those - not this).
 * A span across his float's step change (4096 s, 16384 s) is off by under a tick - once in a game. */
#ifndef ULTRASAM_GAMETIME_H
#define ULTRASAM_GAMETIME_H

namespace gametime {

// Sam's tick (his CTimer::TickQuantum, the float 0.05)
static const FLOAT TICK = 0.05f;

// What one tick adds to his game time at tm's size.
inline FLOAT Step(FLOAT tm) {
  volatile FLOAT tmNext = tm + TICK;
  const FLOAT tmStep = tmNext - tm;
  return tmStep > 0.0f ? tmStep : TICK;
};

// fSeconds (as early in a game) in his game time's seconds at tm's size.
inline FLOAT Span(FLOAT tm, FLOAT fSeconds) { return fSeconds * (Step(tm) / TICK); };

// The time a wait of fSeconds set at tm is over.
inline FLOAT After(FLOAT tm, FLOAT fSeconds) { return tm + Span(tm, fSeconds); };

// The seconds from tmThen to tmNow (as early in a game).
inline FLOAT Since(FLOAT tmNow, FLOAT tmThen) { return (tmNow - tmThen) * (TICK / Step(tmNow)); };

// The game time as drawn - Sam's lerped tick (CTimer::GetLerpedCurrentTick: the tick, plus the lerp factor's part of
// one) - in double. His adds them in a float: from 8192 s of one game (2 h 16 min) it moves in ~1 ms steps, and our gun,
// its clips and bob, our effects, blood and HUD drawn by it moved by those steps a frame - against a camera smooth since
// D-056 (the owner, 2026-11-20: "it lagged again, late in a long session"). Here the part's added in double over the
// tick's own step (to the next tick exactly): smooth at any hour. A stamp taken from it may stay a FLOAT (an offset under
// a ms, the same every frame - no jitter); a span is taken in double - Drawn() - stamp - then is a small FLOAT (Age).
inline DOUBLE Drawn(void) {
  const FLOAT tm = _pTimer->CurrentTick();
  return (DOUBLE)tm + (DOUBLE)_pTimer->GetLerpFactor() * (DOUBLE)Step(tm);
};

// The seconds drawn since a stamp (a FLOAT one or a DOUBLE).
inline FLOAT Age(DOUBLE tmStamp) { return (FLOAT)(Drawn() - tmStamp); };

// An angle turning fDegPerSecond as drawn now, 0..360 (a spin by the game's whole time - its float at 10000 s was
// 14 million degrees: a degree a step).
inline FLOAT Spin(FLOAT fDegPerSecond) {
  const DOUBLE d = Drawn() * (DOUBLE)fDegPerSecond;
  return (FLOAT)(d - floor(d / 360.0) * 360.0);
};

}; // namespace

#endif

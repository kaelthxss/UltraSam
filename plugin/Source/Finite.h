/* UltraSam - numbers that are numbers.

   A tester's fling in the Sacred Yards' water (2026-11-28 his clock): for a moment his velocity wasn't a number, and
   everything of ours that follows it over frames took the "not a number" in for good - our HUD's sway (its canvases drawn
   nowhere) and the gun's lag (the gun drawn nowhere): both gone till the game was restarted, the crosshair (not swayed)
   left. A follower keeps nothing that isn't a number: it goes back to rest, and catches up from there the moment its
   input is one again. */
#pragma once
#include <float.h>

namespace finite {

inline BOOL Is(FLOAT f) { return _finite(f) != 0; };
inline BOOL Is(const FLOAT3D &v) { return _finite(v(1)) && _finite(v(2)) && _finite(v(3)); };

// (a follower's own state: back to its rest if it isn't a number; TRUE if it wasn't)
inline BOOL Fix(FLOAT &f, FLOAT fRest = 0.0f) {
  if (_finite(f)) return FALSE;
  f = fRest;
  return TRUE;
};
inline BOOL Fix(FLOAT3D &v, const FLOAT3D &vRest = FLOAT3D(0, 0, 0)) {
  if (Is(v)) return FALSE;
  v = vRest;
  return TRUE;
};

// (tests: one, as 0/0 makes it - us_TestNotNumber)
inline FLOAT NotANumber(void) {
  volatile FLOAT f0 = 0.0f;
  return f0 / f0;
};

}; // namespace

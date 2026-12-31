/* UltraSam - ULTRAKILL's stops of time (its TimeController): the whole game still for a moment of real time, the picture
 * held - a parry's TrueStop (0.25 s), a punch's HitStop on an enemy (0.1 s). A longer stop asked during one replaces it;
 * a shorter one is ignored, as there.
 *
 * Sam's way to still it: the network library's game time accelerator (ga_fGameRealTimeFactor) - no tick runs while it is
 * near 0, the rendering goes on. Given back by real time, every frame (the ticks don't run to do it). A TrueStop stills
 * the sounds too (ULTRAKILL's pitch of all its mixers 0, the music's too): every game sound playing paused, and those
 * still there played on after. Only the view, the ears and the time: nothing here moves anyone (D-005). */
#ifndef ULTRASAM_TIMESTOP_H
#define ULTRASAM_TIMESTOP_H

#include "StdH.h"

namespace timestop {

extern INDEX us_bTimeStop;   // 1: the stops happen
extern INDEX us_bTimeStopLerp;  // 1: Sam's lerp between the ticks held smooth through a stop (0: his own - a leap after it)
extern INDEX us_iTimeStopSeries;  // tests: stops still to come, one a tick (0.05 s each) - a piercing beam's hits
extern INDEX us_iTimeStopLog;     // tests: frames still to log - the view drawn, the time, the lerp

// Sam's CTimer::SetLerp patched (the lerp held smooth through a stop).
void Init(void);
// ULTRAKILL's TrueStop: the game still for fSeconds of real time (a parry: 0.25)
void TrueStop(FLOAT fSeconds);
// ULTRAKILL's HitStop: the same, for a hit (a punch on an enemy: 0.1)
void HitStop(FLOAT fSeconds);
// The game held still till let go (the level's end window: its world frozen behind it - EndWindow.h): a stop with no
// end of its own, us_bTimeStop or not, its sounds paused; a stop going on is taken into it, none starts while held.
void Hold(BOOL bHold);
BOOL Held(void);
// Sam's lerp between the ticks ours now (a stop since the last tick): not the one he gave
BOOL LerpHeld(void);
// Every frame: the time given back once the stop is over.
void OnFrame(void);
// Every tick (the player's step): a test series' next stop.
void OnStep(void);
// The world's view drawn: a test's frame logged.
void OnRenderView(CAnyProjection3D &apr);
// The time given back now (a world loaded, the game stopped).
void Reset(void);
BOOL Stopped(void);
CTString Status(void);

}; // namespace

#endif

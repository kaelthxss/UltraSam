/* UltraSam - ULTRAKILL's Whiplash (its HookArm, by its code - D-024): R throws the hook along the view at 250 u/s; held,
 * it flies on to 300 u of line, let go (after 0.4 s) it comes back. It stops at a wall (sparks); it catches the first
 * enemy its sphere (the line's length / 15, at most 5 u) meets with nothing between - 0.2 of damage (the hook's). Caught,
 * the key let go pulls: a light enemy (ours: human-sized or less - Sam's have no weights) flies to the player at 60 u/s,
 * the player to a heavy one at 60 u/s (off the ground, no slide, a slam begun meanwhile stored), his hard damage 66 a
 * second up to 50 while he's pulled at an enemy. There - the pull over, up at 15 u/s (and how much the hook was over him)
 * if he's in the air; jump while pulled - off it: 1 u/s up at least, no faster than 30, 15 more up off the ground. Out
 * of sight or dead - over. Back to the hand at 100 + half its line (at least 25) u/s. Its cooldown 0.5 s; a punch takes
 * it back at once, a throw makes the fist ready within 0.1 s. MECHANICS 2.4. */
#ifndef ULTRASAM_HOOK_H
#define ULTRASAM_HOOK_H

#include "StdH.h"

namespace hook {

extern INDEX us_bWhiplash;     // 1: the Whiplash had (R throws it)
extern INDEX us_iKeyHook;      // its key (ULTRAKILL's Hook; R)
extern INDEX us_iTestHook;     // tests: its key held this many ticks
extern INDEX us_iTestHookJump; // tests: the jump pressed while pulled

// Every tick: its key, its flight, its catch, its pull.
void OnStep(CEntity *penPlayer);
// Every frame: a press between two ticks kept.
void OnFrame(void);
// Its line and its hook in the world, from the hand.
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// A punch: the hook taken back at once (Punch.PunchStart's HookArm.Cancel).
void Cancel(void);
// Pulling the player now (HookArm.beingPulled).
BOOL Pulling(void);
// Out (thrown, caught, pulling or coming back).
BOOL Out(void);
void Reset(void);
CTString Status(void);

}; // namespace

#endif

/* UltraSam - what our parts cost a frame and a tick (the owner: "optimize - the engine's all in your hands"): each hook's
 * time by the CPU's high-resolution counter, the frame's whole (from one OnFrame to the next), the screen reads that stall
 * the graphics card (vmdraw::ReadRGBA), and what's in the world - so a change is measured, not guessed.
 *   us_PerfReset() - from now; us_Status() - its line ("perf: ..."). */
#ifndef ULTRASAM_PERF_H
#define ULTRASAM_PERF_H

#include "StdH.h"

namespace perf {

enum Part {
  // a frame's drawing (OnRenderView), in its order
  RV_DOLL = 0, RV_COINS, RV_PARTICLES, RV_CANNON, RV_CRIT, RV_VIEWMODEL, RV_FIST, RV_BLOOD, RV_HUD, RV_V1BODY,
  FRAME_HOOK,    // OnFrame
  STEP_HOOK,     // OnStep (a tick)
  ACTION_HOOK,   // the player's action
  MOVE_HOOK,     // our movement rules (a tick, inside Sam's physics - his PreMoving: not in the tick hook)
  // the effects' own (inside their part above, not counted again): worked out, quads built, their GL draws
  EFX_SIM, EFX_BUILD, EFX_GL,
  EFX_TRAILS,    // (of the built: the trails' ribbons)
  EFX_HELPER,    // the effects built on the helper thread (not Sam's thread's time: beside his world drawn - Helper.h)
  EFX_WAIT,      // (of the effects' part: the main thread waiting for the helper's)
  VM_HELPER,     // the gun skinned on the helper thread (beside Sam's world: not his thread's time - Viewmodel.h)
  PART_COUNT
};

// The counter now (s).
double Now(void);
// A part's time added (s).
void Add(Part p, double dSeconds);
// A frame begins (OnFrame): the last one's whole time kept.
void FrameBegins(void);
// The frames a second now (eased over about half a second).
FLOAT Fps(void);
// The frames so far (never reset: a frame's number).
ULONG Frame(void);
// Sam's own frame, cut by the Classics Patch's events (its loop: the ticks, the draw - OnPreDraw, the world, OnRenderView,
// the rest, OnPostDraw - OnFrame, the frame shown): when each came this frame.
enum Mark { MARK_PREDRAW = 0, MARK_VIEW_IN, MARK_VIEW_OUT, MARK_POSTDRAW, MARK_COUNT };
void Marked(Mark m);
// Ours inside Sam's world's span (from OnPreDraw to the view's: the effects' start before he draws) - taken off his.
void InWorldSpan(double dSeconds);
// The frame just ended (s, as FrameBegins took it): its whole, ours on Sam's thread, the helper's build, and Sam's - his
// ticks and the frame shown, his world drawn, his rest (bSam FALSE: not all his marks came - a frame without a view).
// (and ours in his ticks - the tick hook, our movement rules, the action hook: not in ours above - and the ticks it had)
struct LastParts { double dFrame, dOurs, dHelper, dTicks, dWorld, dRest; BOOL bSam; double dTickHook; ULONG ctTicks; };
const LastParts &Last(void);
// From now.
void Reset(void);
CTString Status(void);
// A line a minute in the log: the minute's frames in a level, ours and Sam's parts, the game's memory, his shadow cache,
// the world's entities, the game's clock (the owner's stream, 2026-11-15) - 1 (default): on
extern INDEX us_bSessionLog;
// Each frame as Sam draws it: his lerped game time's step against the real one's (ClockStatus).
void GameClock(void);
CTString ClockStatus(void);

// The effects' own modules (inside "effects", not counted again): each one's time - what costs a frame when nothing's
// drawn (the owner, 2026-10-26: "all we've added piled up")
enum Sub { SUB_PARTICLES, SUB_CHUNKS, SUB_SHOTGUN, SUB_ROCKETS, SUB_PICKUPS, SUB_FIRSTROOM, SUB_NAILGUN, SUB_RAIL, SUB_DRILL, SUB_SHOP, SUB_SAW, SUB_GASOLINE, SUB_CHECKPOINTS,
  SUB_ENEMYSHOTS,
  SUB_PICKUPS_LOOK, SUB_PICKUPS_RESOLVE, SUB_PICKUPS_HOLDER, SUB_PICKUPS_LIGHT, SUB_PICKUPS_DRAW, SUB_PICKUPS_RAYS,   // (inside pickups)
  SUB_VM_SKIN, SUB_VM_LIGHT, SUB_VM_GL, SUB_HUD_GL,   // (not the effects': inside the viewmodel's part and the HUD's)
  SUB_COUNT };
void AddSub(Sub s, double dSeconds);
// Our GL draws a frame (vmdraw's Draw and DrawWorld), whose: the gun's and the arm's, the HUD's, all of ours
enum Draws { DRAWS_VM, DRAWS_HUD, DRAWS_ALL, DRAWS_COUNT };
void AddDraws(Draws d, unsigned long ct);
// The tick hook's own modules (inside it, not counted again): each one's time a tick
enum TickSub { TS_TESTS, TS_FEEL, TS_DEATH, TS_DOLL, TS_COINS, TS_SHOTGUN, TS_ROCKETS, TS_CHUNKS, TS_GASOLINE, TS_FIRSTROOM, TS_NAILGUN, TS_RAIL, TS_DRILL, TS_LEVELNAME, TS_HAMMER, TS_SHOP, TS_SHARP, TS_HITS, TS_TIMESTOP, TS_SAW, TS_BLAST, TS_CANNON, TS_ITEMS, TS_DUALWIELD, TS_FIST, TS_HOOK, TS_KNOCKBACK, TS_DAMAGE, TS_BLOOD, TS_STYLE, TS_LEVELSTATS, TS_OOB,
  TS_ENEMYSHOTS,
  TS_SWEEP_WORLD, TS_SWEEP_MODELS,   // (sweep::Sphere's two rays, anyone's)
  TS_MOVE,   // (our movement rules - MOVE_HOOK's: not inside the tick hook, listed with its modules for the guard)
  TS_COUNT };
void AddTickSub(TickSub s, double dSeconds);
// The tick hook's modules' time since the plugin's start (s, never reset: the guard's seconds), a module's name
const double *TickSubsAll(void);
const char *TickSubName(INDEX i);
struct TickScope {
  TickSub s;
  double dFrom;
  TickScope(TickSub sSub) : s(sSub), dFrom(Now()) {}
  ~TickScope() { AddTickSub(s, Now() - dFrom); }
};
struct SubScope {
  Sub s;
  double dFrom;
  SubScope(Sub sSub) : s(sSub), dFrom(Now()) {}
  ~SubScope() { AddSub(s, Now() - dFrom); }
};

// a part timed for as long as it lives
struct Scope {
  Part p;
  double dFrom;
  Scope(Part pPart) : p(pPart), dFrom(Now()) {}
  ~Scope() { Add(p, Now() - dFrom); }
};

}; // namespace

#endif

/* UltraSam - V1's movement rules as one pure step: a tick's input to its output, nothing else read or written
 * (the game side, UsMove.cpp, fills the input from Sam's player and applies the output). Same shape as SeriousHL's
 * Rules.h (D-009: its frame, not Half-Life's rules).
 *
 * Numbers are ULTRAKILL's in its units (u, u/s): the wiki's Movement and Stamina pages, and ULTRAKILL's saved data
 * read-only (D-012) - docs/MECHANICS.md §1. fUnit turns them into Sam's metres. What neither gives is marked [check]:
 * provisional until measured. M1 slices: 1 walking and jumping; 2 the dash and stamina; 3 the slide and slide jump;
 * 4 the ground slam and slam bounce; 5 the wall jump and wall cling. */
#ifndef ULTRASAM_USRULES_H
#define ULTRASAM_USRULES_H

#include "StdH.h"

namespace rules {

struct Settings {
  FLOAT fUnit;          // metres in an ULTRAKILL unit: Sam's eyes (1.9 m) over V1's (2.9 u over the feet, saved data)
  FLOAT fWalkSpeed;     // u/s on the ground (wiki: 16.5)
  FLOAT fGroundAccel;   // u/s² towards the wanted speed on the ground; 0: at once [check]
  FLOAT fWalkable;      // the steepest ground V1 stands on: its normal's up part (0.7: ~45°) [check]; steeper is air
  FLOAT fAirAccel;      // u/s² of steering in the air, up to the walking speed [check]
  FLOAT fJumpHeight;    // u from a standing jump [check: Sam's own jump, 2.30 m, until measured]
  FLOAT fGravity;       // u/s² (saved data: the project's gravity, 40; 0: the level's, as Sam falls)
  FLOAT fMaxFall;       // u/s (wiki: the maximum fall velocity, 100)
  FLOAT fDashSpeed;     // u/s (wiki: 49.5)
  FLOAT fDashTime;      // s a dash lasts [check: a placeholder, not ULTRAKILL's]
  FLOAT fStaminaMax;    // bars (wiki: 3)
  FLOAT fDashCost;      // bars (wiki: 1)
  FLOAT fStaminaRegen;  // bars a second (wiki: 0.7 on Standard and higher; 1.05 Lenient, 1.4 Harmless)
  FLOAT fSlideSpeed;    // u/s, reached at once (wiki: 24)
  FLOAT fSlideSide;     // u/s the side key adds across the view - "slideways" (wiki: 5, up to 29)
  FLOAT fSlideMax;      // u/s a slide starts with at most (wiki: 72)
  FLOAT fSlideFriction; // u/s² a faster slide loses down to fSlideSpeed [check: a placeholder, not ULTRAKILL's]
  FLOAT fSlamSpeed;     // u/s straight down (wiki: 100)
  FLOAT fSlamAir;       // u/s of steering while slamming (wiki: "only 0.48 u/s")
  FLOAT fBounceWindow;  // s after a slam's landing a jump is a slam bounce [check: a placeholder, not ULTRAKILL's]
  FLOAT fBounceMax;     // u a slam bounce reaches at most (wiki: "about the height of 6 strays (30 units)")
  FLOAT fBounceGain;    // u a slam bounce goes over the slam's fall (wiki: "slightly higher than where the slam began" -
                        // slams in place climb; the owner, 2026-10-19) [check]
  INDEX iSubsteps;      // the rules' steps in each of Sam's ticks (D-017: 6 -> 120 Hz, near ULTRAKILL's 125 Hz physics)
  INDEX bBounceHeld;    // 1: the jump key held as a slam lands is a slam bounce too [check: wiki - "timed or held" on enemies;
                        // the owner found pressing it in the window hard, 2026-10-17]
  FLOAT fWallReach;     // u past V1's collision radius a wall still counts as touched (saved data: WallCheck sphere 0.5 u =
                        // the capsule's radius - touching; a hair for the rays) [check]
  INDEX iWallJumps;     // per airtime (wiki: 3; the ground or an Enemy Step gives them back)
  FLOAT fWallJumpUp;    // u/s up [check: a placeholder - a jump's speed; saved data has wallJumpPower 150 (jumpPower 90), no formula]
  FLOAT fWallJumpOut;   // u/s away from the wall [check: a placeholder - the walking speed]
  FLOAT fClingStart;    // u/s the fall is held to as a wall cling starts [check: a placeholder]
  FLOAT fClingGrow;     // u/s² the cling's "weight" adds to that, up to fMaxFall (wiki: grows over time to 100 u/s) [check: a placeholder]
  FLOAT fGroundReach;   // u under the feet a walkable floor still counts as the ground though Sam's engine has him in the air
                        // (saved data: the GroundCheck capsule's bottom is 0.276 u under the player's collider's)
  FLOAT fDashStorage;   // s a dash's invulnerability goes on in the slide it turns into (wiki "Dash Storage": ~1 s)
  FLOAT fSsjStep;       // s of one of ULTRAKILL's physics steps (saved data: Fixed Timestep 0.008) - Super Slide Jump's
                        // "frames" are these (the owner: its result doesn't change with the FPS, 2026-10-19)
  FLOAT fSlamLockout;   // s after a jump off the ground the slide key isn't a slam - a dive (wiki: "a short period
                        // immediately after a grounded jump where a slam input is not accepted") [check: how long]
  FLOAT fDiveBoost;     // u/s a dive adds - a slide jump soon after the slide began on the ground; one after another they
                        // keep adding (the owner's P4: "more than +2"; not in the wiki or the data) [check]
  FLOAT fDiveFirst;     // u/s over a slide's speed a dive gives at least (the owner: the first from a slide 24 -> 32) [check]
  FLOAT fDiveWindow;    // s after a slide begins on the ground by a fresh press of the slide key (pressed there, or just
                        // before the landing) a jump is a dive; no friction meanwhile (the owner tried 0.1) [check]
  FLOAT fSlamMinHeight; // u over the floor below which the slide key in the air isn't a slam but a slide waiting for the
                        // ground (P4: pressed just before a landing; ULTRAKILL's is in its code, not its data) [check]
  FLOAT fSlideGrace;    // s after a landing a slide begun on the ground still takes the speed he landed with (the slide key
                        // a moment late; ULTRAKILL's player keeps a "preSlideSpeed" with a "preSlideDelay" - saved data,
                        // no numbers in it) [check]
  INDEX bSlamExitFull;  // 1: a stored slam let out along the ground (the slide key as it lands) gives the slide's limit at
                        // once (P5: so in ULTRAKILL); 0: as fast as the stored fall (P3). A plain slam's: the speed it
                        // started with, no less than a slide's (the owner)
  FLOAT fSsjBonus;      // u/s a jump in the first step after a slide ends adds; half in the second, a quarter in the
                        // third (wiki: 24.75 / 12.375 / 6.1875)
};
// The starting values (see the fields)
extern const Settings V1;

// One tick: what Sam's world says (seriousbridge core/sam/Movement.h State) and the plugin's own keys.
struct Input {
  FLOAT tmTick;
  FLOAT3D vVelocity;     // m/s
  FLOAT3D vUp;
  FLOAT fLevelGravity;   // m/s²
  INDEX bGround;
  FLOAT3D vNormal;       // the ground's plane (up from it)
  FLOAT3D vWish;         // the keys as a horizontal direction, of unit length or 0
  FLOAT3D vForward;      // the view's heading, horizontal, unit length
  FLOAT3D vRight;        // ...its right, horizontal, unit length
  FLOAT fSide;           // the side keys, -1..1 (right positive)
  FLOAT fFloorBelow;     // m from the feet down to the floor (a big number: none near)
  INDEX bJump;           // the jump key held
  INDEX bDash;           // the dash key held
  INDEX bSlide;          // the slide key held (on the ground: the slide; pressed in the air: the slam)
  INDEX bWall;           // a wall touched (the game side's rays; walls only - near upright brush polygons)
  FLOAT3D vWallNormal;   // ...out of it, horizontal, unit length
  // (the uk rules' alone - UkRules.h; these rules leave them be)
  INDEX bWallAhead;      // the wall within reach along the keys (ULTRAKILL's cling looks that way)
  INDEX bStand;          // standing on the floor itself, not just within the ground's reach under the feet
  INDEX bEnemyNear;      // an enemy within ULTRAKILL's reach for a jump off it in the air (Enemy Step)
  INDEX bSlamEnemy;      // the slam hit an enemy that's still alive (uk: a bounce off it - the jump held, or within 0.15 s)
  INDEX bDucked;         // Sam crouches (his low box: a slide's, or under something he can't stand up in)
  FLOAT fStaminaMul;     // uk: the stamina comes back this many times faster (its easier difficulties: 2, 1.5; else 1)
  INDEX bFrictionless;   // uk: the floor under the feet has no friction (gasoline on it)
  INDEX bWaterUnder;     // uk: the feet in water, the head out of it (a slide falling onto it skims off)
  INDEX bPulled;         // uk: the Whiplash pulling him (HookArm.beingPulled): no slide; a slam begun now is stored
  INDEX bInWater;        // uk: his feet in water (Water.ApplyWaterForces: a quarter of the gravity, falling no faster
                         // than 8 u/s)
};

// What the rules keep from tick to tick (zeroed: a new player - full stamina comes on the first step).
struct Memory {
  INDEX bStarted;
  INDEX bOldJump, bOldDash;
  FLOAT fStamina;        // bars
  FLOAT fDashLeft;       // s of the dash left (0: not dashing)
  FLOAT3D vDashDir;      // horizontal, unit length
  INDEX bSliding;
  FLOAT3D vSlideDir;     // horizontal, unit length, set as the slide starts
  FLOAT fSlideSpeed;     // u/s along it now (down to fSlideSpeed by the friction)
  INDEX bOldSlide;
  INDEX bSlamming;
  FLOAT fSlamFall;       // u fallen in the slam so far
  INDEX bSlamStored;     // a slam kept through a wall jump (slam storage, D-016): it counts on and lands as a slam
  FLOAT fBounceLeft;     // s left for a slam bounce after the landing
  FLOAT fBounceHeight;   // u that bounce reaches
  INDEX iWallJumpsUsed;  // this airtime
  FLOAT fStorageLeft;    // s of a dash's invulnerability left in the slide it turned into (Dash Storage)
  INDEX bSsjOpen;        // a slide ended on the ground a moment ago: Super Slide Jump's window
  FLOAT fSinceSlide;     // s since then
  FLOAT3D vSlideEndDir;  // its direction and speed (u/s) as it ended
  FLOAT fSlideEndSpeed;
  FLOAT fSinceJump;      // s since the last jump off the ground (the slam's lockout); counted from the start
  INDEX bWasGround;      // on the ground the step before (a landing)
  INDEX bStarted2;       // the memory's later fields set up (fSinceJump counts from far)
  FLOAT fDiveLeft;       // s left for a dive since the slide began on the ground
  INDEX iDives;          // dives one after another
  INDEX bSlideFresh;     // the slide key pressed since the last jump out of a slide - a dive needs a fresh press
  FLOAT fPreSlamSpeed;   // u/s along the ground as the slam started
  INDEX bSlamStoredExit; // the slam that landed last was a stored one (its exits: along at 72, diagonally)
  INDEX bStoredRun;      // a slam stored this airtime - through slams again after it (the slide key in the air) too
  FLOAT fAirSpeed;       // u/s along the ground at the end of the last step in the air
  FLOAT fLandSpeed;      // ...as he landed
  FLOAT fSinceLand;      // s since
  FLOAT fClingTime;      // s clung this airtime (the cling's weight)
};

struct Output {
  FLOAT3D vMove;         // m/s, the average over the tick
  FLOAT3D vEnd;          // m/s at its end
  INDEX bJumped;         // left the ground by a jump
  INDEX bLifted;         // left the ground otherwise (a dash off it)
  INDEX bGround;         // on the ground at the end (by the rules)
  INDEX bDashing;        // a dash under way (V1 can't be hurt)
  INDEX bDashStarted;    // this tick
  INDEX bDashRefused;    // the key pressed with too little stamina
  INDEX bSliding;        // a slide under way at the end
  INDEX bSlideJumped;    // this tick's jump came out of a slide (its speed kept)
  INDEX bSlamming;       // a slam under way at the end
  INDEX bSlamStored;     // a slam stored at the end (slam storage)
  INDEX bSlamStoredNow;  // this tick a wall jump stored the slam
  INDEX bSlamLanded;     // this tick a slam (or a stored one) hit the ground
  INDEX bSlamBounced;    // this tick's jump was a slam bounce
  FLOAT fSlamFall;       // u the last slam fell
  INDEX bDashJumped;     // this tick's jump was out of a dash on the ground (its speed kept, a bar more)
  INDEX bDashStored;     // this tick a dash turned into a slide (Dash Storage: still invulnerable)
  INDEX bDashExtended;   // this tick a dash off the ground went on as a slide in the air (Dash Extension)
  INDEX bSuperSlideJumped; // this tick's jump came within 3 physics steps of a slide's end
  FLOAT fSsjBonus;       // u/s it added
  INDEX bInvulnerable;   // dashing, or a slide carrying a dash's invulnerability on
  INDEX bAirSlid;        // this tick the slide key in the air made a slide in the air, not a slam (the lockout after a
                         // jump, or the floor nearer than fSlamMinHeight)
  INDEX bSlamStarted;    // this tick the slide key in the air started a slam
  INDEX bDove;           // this tick's jump was a dive (fDiveBoost added)
  INDEX iDives;          // ...the how manieth in a row
  FLOAT fDiveFrom;       // u/s the slide had before it
  INDEX iSlamExit;       // this tick a slam's landing let out its speed: 1 up (a jump), 2 along (the slide key),
                         // 3 diagonally up and on (both - a dive); 0 none
  INDEX bWallJumped;     // this tick
  INDEX bClinging;       // a wall cling holding the fall at the end
  INDEX iWallJumpsLeft;
  FLOAT fStamina;        // bars at the end
  FLOAT fSpeed;          // u/s, horizontal, at the end
  // (the uk rules' alone - UkRules.h; these rules leave them 0)
  INDEX bShockwave;      // this step the slam's landing let out its shockwave (the slide key held through it)
  FLOAT fWind;           // s of "wind" (a better hold on the air) left; under 0 since it ran out
  INDEX bBoost;          // dashing or sliding
  INDEX iHeadingView;    // ...its heading: 0 ahead, 1 back, 2 aside
  INDEX bWalking;        // walking on the ground (keys, no slide)
  FLOAT fLandFall;       // u/s down this step's landing came at (0: none)
  INDEX bEnemyStepped;   // this step's jump was off an enemy in the air
  INDEX bSkimmed;        // uk: a slide falling onto water bounced off it
  INDEX bSlamEnemyBounced; // this step bounced off an enemy hit by the slam
};

void Step(const Settings &s, const Input &in, Memory &mem, Output &out);

}; // namespace

#endif

/* UltraSam - V1's movement as ULTRAKILL itself moves him: the "uk" preset's rules (D-026).
 *
 * ULTRAKILL's player code was read to learn how and why it moves him; this is our own pure step that behaves the same -
 * its states, timings, numbers and oddities - in our units, with our names. Nothing of its text is here. MECHANICS 1.5d
 * tells it in words, with where each thing comes from.
 *
 * Its physics runs in steps of 0.008 s and its per-frame part every frame; one Step here is both, for one of our
 * sub-steps (D-017: 1/120 s), the per-step amounts scaled to its length. Same input and output as the hand-tuned rules
 * (UsRules.h), so the game side takes either. */
#ifndef ULTRASAM_UKRULES_H
#define ULTRASAM_UKRULES_H

#include "StdH.h"
#include "UsRules.h"

namespace ukrules {

struct Settings {
  FLOAT fUnit;          // metres in an ULTRAKILL unit (D-013)
  FLOAT fStep;          // s of its physics step (0.008)
  FLOAT fWalkSpeed;     // u/s walking (16.5)
  FLOAT fGroundShare;   // of the gap to the wanted velocity closed each physics step on the ground (0.25)
  FLOAT fAirPush;       // u/s the keys add each physics step in the air (0.48)
  FLOAT fAirCap;        // u/s along each of the keys' axes the push stops at (16.5)
  FLOAT fGravity;       // u/s² (40)
  FLOAT fMaxFall;       // u/s (100)
  FLOAT fJumpUnit;      // u/s of one unit of jump (10.8): times 2.6 a jump, 2 out of a slide, 1.5 out of a dash
  FLOAT fJumpMul, fSlideJumpMul, fDashJumpMul;
  FLOAT fBounceBigForce;// a slam bounce's units: 2 + the slam's force, or fBounceBigMul from this force on
  FLOAT fBounceBigMul;
  FLOAT fJumpCooldown;  // s after a jump before the next (0.2); after a wall jump fWallJumpCooldown (0.1)
  FLOAT fWallJumpCooldown;
  FLOAT fJumpingTime;   // s after a jump the ground's walking doesn't take over (0.25)
  FLOAT fCoyote;        // s off the ground a jump still works (its fall timer: 5 a second to 1 - 0.2)
  FLOAT fDashMul;       // the dash: the walking speed x 3 (49.5 u/s)
  FLOAT fDashTime;      // s (0.2)
  FLOAT fDashStorage;   // s a dash turned into a slide keeps its invulnerability (1)
  FLOAT fStaminaMax, fDashCost, fStaminaRegen;   // bars: 3, 1, 0.7 a second (not while sliding)
  FLOAT fSlideSpeed;    // u/s (24) times the speed carried in (1..fSlideMaxMul)
  FLOAT fSlideMaxMul;   // 3 (72 u/s)
  FLOAT fSlideSide;     // u/s the side keys add across (5)
  FLOAT fSlideDecay;    // 1/s the carried speed loses its own size on the ground (1)
  FLOAT fSlideMin;      // u/s under which a slide that went on fSlideSafe ends after fSlideStuck (10; 0.2; 0.1)
  FLOAT fSlideSafe, fSlideStuck;
  FLOAT fSlideWallLift; // of gravity a slide along a wall, falling, is held up by (0.4)
  FLOAT fCarryTime;     // s the fastest speed in a fall is kept for a slide (0.2)
  FLOAT fSlideAirReach; // u under the feet the floor may be for the slide key in the air to slide (0.756)
  FLOAT fSlideLate;     // s after a jump the slide key still slides (0.06; not after leaving the ground - its dead term)
  FLOAT fSlamSpeed;     // u/s straight down (100)
  FLOAT fSlamMinHeight; // u: no floor nearer under the feet for a slam (1.756)
  FLOAT fSlamAfter;     // s off the ground before a slam (0.1)
  FLOAT fSlamForceRate; // the slam's force: 1 as it starts, this more a second (5)
  FLOAT fSuperJumpWindow, fExtraJumpWindow;  // s after a slam lands a jump bounces: 0.1, then 0.306 more
  INDEX iWallJumps;     // per airtime (3)
  FLOAT fWallJumpOut, fWallJumpUp;   // u/s from rest (24, 24)
  FLOAT fSlideWallNudge;// a slide's wall jump: the reflected heading and this much of the wall's way out (0.35)
  FLOAT fSlideWallUp;   // ...and at least this u/s up (15)
  FLOAT fWind;          // s of "wind" a slide's wall jump or a dash let go into the air gives (0.5)
  FLOAT fClingRate, fClingMax;  // the cling's weight: this a second, up to (4, 50); the fall held to 2 x it
  FLOAT fSsjPush;       // u/s of Super Slide Jump's first physics step after the slide's end (24.75); halved each step on
  INDEX iSsjSteps;      // steps it counts to (4: the 1st, 2nd and 3rd)
  FLOAT fSsjCap;        // u/s the result is held to (100)
  FLOAT fWallSsjMul;    // a slide's wall jump's Super Slide Jump: x this of fSsjPush/0.5, losing a quarter a step (0.75)
};
extern const Settings UK;

// What the rules keep from step to step (zeroed: a new player).
struct Memory {
  INDEX bStarted;
  FLOAT tmNow;           // s of the rules' own clock
  INDEX bOldJump, bOldDash, bOldSlide;
  FLOAT fStamina;        // bars
  INDEX bBoost;          // dashing or sliding (both are its "boost")
  FLOAT fBoostLeft;      // s of the dash left
  FLOAT fDashStorage;    // s
  FLOAT3D vHeading;      // the dash's or the slide's, horizontal, unit
  INDEX iHeadingView;    // 0 ahead, 1 back, 2 aside (the view's FOV in a dash or slide)
  INDEX bDashedFromGround;
  INDEX bSliding;
  FLOAT fCarry;          // the speed carried into a slide, in slide speeds (1..3)
  FLOAT fCarryLeft;      // s
  FLOAT fSlideSafe;
  INDEX bSlideEnding;
  INDEX iStepsSinceSlide;
  FLOAT3D vAfterSlide;   // the velocity a slide left (Super Slide Jump's base)
  FLOAT3D vBeforeDash;   // the velocity before the boost (or its last)
  FLOAT tmSlideLetGo;    // the slide key let go in a slide
  FLOAT tmJumpPressed;
  FLOAT fJumpingLeft, fJumpCooldown;
  INDEX bFalling;
  FLOAT fFallTimer;      // 0..1 (5 a second off the ground)
  FLOAT fFallSpeed;      // u/s down, the last one over 2
  INDEX bSlamming;
  FLOAT fSlamForce;
  INDEX bSlamStorage;
  INDEX bStillHolding;   // the slide key held since the slam began
  FLOAT fSuperJump, fExtraJump;
  INDEX iWallJumps;
  FLOAT fClingWeight;
  FLOAT fWind;
  FLOAT fSinceGround, fSinceJump;
  INDEX bWasGround;
  INDEX bGravity;        // gravity on in this physics step (off standing still on a slope)
  INDEX bSlow;           // crouched, not sliding (under something): walking and jumping slower, no dash
  FLOAT fEnemyBounce;    // s left to bounce off an enemy the slam hit (its GroundCheck's bounceChance)
  FLOAT fSlamCooldown;   // s before another slam (its slamCooldown: 0.25 after such a bounce)
};

void Step(const Settings &s, const rules::Input &in, Memory &mem, rules::Output &out);

}; // namespace

#endif

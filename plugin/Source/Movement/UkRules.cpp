/* UltraSam - V1's movement as ULTRAKILL moves him. See UkRules.h (and MECHANICS 1.5d for the why of each part). */
#include "StdH.h"
#include "UkRules.h"

#include <math.h>

namespace ukrules {

const Settings UK = {
  1.9f / 2.9f, // fUnit (D-013)
  0.008f,      // fStep: its fixed timestep
  16.5f,       // fWalkSpeed: 750 x 0.008 x 2.75
  0.25f,       // fGroundShare
  0.48f,       // fAirPush: 6000 / mass 100 x 0.008
  16.5f,       // fAirCap
  40.0f,       // fGravity: its project's
  100.0f,      // fMaxFall
  10.8f,       // fJumpUnit: 90 x 1500 / mass 100 x 0.008
  2.6f, 2.0f, 1.5f, // fJumpMul, fSlideJumpMul, fDashJumpMul
  5.5f, 12.5f, // fBounceBigForce, fBounceBigMul
  0.2f, 0.1f,  // fJumpCooldown, fWallJumpCooldown
  0.25f,       // fJumpingTime
  0.2f,        // fCoyote
  3.0f,        // fDashMul
  0.2f,        // fDashTime: 100 less 4 a step
  1.0f,        // fDashStorage
  3.0f, 1.0f, 0.7f, // fStaminaMax, fDashCost, fStaminaRegen: 300, 100, 70 a second
  24.0f,       // fSlideSpeed: 750 x 0.008 x 4
  3.0f,        // fSlideMaxMul
  5.0f,        // fSlideSide
  1.0f,        // fSlideDecay
  10.0f, 0.2f, 0.1f, // fSlideMin, fSlideSafe (1 at 5 a second), fSlideStuck
  0.4f,        // fSlideWallLift
  0.2f,        // fCarryTime
  0.756f,      // fSlideAirReach: a ray of 2 u from 1 u over the ground check (0.244 u over the feet)
  0.06f,       // fSlideLate
  100.0f,      // fSlamSpeed
  1.756f,      // fSlamMinHeight: a ray of 3 u from the same place
  0.1f,        // fSlamAfter: its fall timer over 0.5
  5.0f,        // fSlamForceRate
  0.1f, 0.306f,// fSuperJumpWindow, fExtraJumpWindow
  3,           // iWallJumps
  24.0f, 24.0f,// fWallJumpOut, fWallJumpUp: 2000 x 150 / 100 x 0.008
  0.35f,       // fSlideWallNudge
  15.0f,       // fSlideWallUp
  0.5f,        // fWind
  4.0f, 50.0f, // fClingRate, fClingMax
  24.75f,      // fSsjPush: 0.5 x 16.5 x 3
  4,           // iSsjSteps
  100.0f,      // fSsjCap
  0.75f,       // fWallSsjMul
};

// the ground V1 can stand on (Sam's engine: steeper is a wall to slide down; as the hand-tuned rules)
static const FLOAT WALKABLE = 0.7f;

static FLOAT3D Flat(const FLOAT3D &v, const FLOAT3D &n) { return v - n * (v % n); };
static FLOAT3D Unit(const FLOAT3D &v) {
  const FLOAT f = v.Length();
  return f > 1e-6f ? v / f : FLOAT3D(0, 0, 0);
};

// One step's state, so the parts below read as ULTRAKILL's do: the keys, the velocity (u/s), what came out.
struct Ctx {
  const Settings &s;
  const rules::Input &in;
  Memory &m;
  rules::Output &out;
  FLOAT dt;       // s
  FLOAT k;        // its physics steps in this step
  FLOAT3D up;
  FLOAT3D v;      // u/s
  BOOL bGround;
  FLOAT3D vWish;
  Ctx(const Settings &s_, const rules::Input &in_, Memory &m_, rules::Output &out_)
    : s(s_), in(in_), m(m_), out(out_) {}
};

// the heading's view for the FOV: ahead, back, aside (exactly ahead or back only - keys straight on, or none)
static INDEX HeadingView(Ctx &c) {
  const FLOAT f = c.m.vHeading % c.in.vForward;
  if (f > 0.9999f) return 0;
  if (f < -0.9999f) return 1;
  return 2;
};

static void StopSlide(Ctx &c) {
  c.m.bSliding = FALSE;
  c.m.bSlideEnding = TRUE;
  c.m.iStepsSinceSlide = 0;
  // (what Super Slide Jump builds on: along the slide, at the speed it had - no less than a slide's)
  c.m.vAfterSlide = c.m.vHeading * Max(c.s.fSlideSpeed, c.m.vBeforeDash.Length());
};

static void StartSlide(Ctx &c) {
  // (pulled by the Whiplash: none - NewMovement.StartSlide)
  if (c.in.bPulled) return;
  c.m.fSlideSafe = c.s.fSlideSafe;
  c.m.bSliding = TRUE;
  c.m.bBoost = TRUE;
  c.m.vHeading = c.vWish.Length() > 0.01f ? c.vWish : c.in.vForward;
  c.m.iHeadingView = HeadingView(c);
};

// Super Slide Jump: a jump (or a slide's wall jump) a physics step or three after the slide key was let go - the slide's
// speed back and a push along the heading, less each step later
static void SuperSlide(Ctx &c, const FLOAT3D &vDir, FLOAT fPush, BOOL bWall) {
  const DOUBLE d = c.m.tmJumpPressed - c.m.tmSlideLetGo;
  if (d <= 0.0) return;
  const INDEX iStep = (INDEX)(d / c.s.fStep);
  if (iStep == 0 || iStep >= c.s.iSsjSteps) return;
  const FLOAT fLoss = bWall ? (FLOAT)(c.s.iSsjSteps - iStep + 1) / c.s.iSsjSteps : 1.0f / (FLOAT)(1 << (iStep - 1));
  const FLOAT fBonus = fLoss * fPush;
  const FLOAT fUp = c.v % c.up;
  c.v = c.m.vAfterSlide + vDir * fBonus;
  c.v = Flat(c.v, c.up) + c.up * fUp;
  const FLOAT fLen = c.v.Length();
  if (fLen > c.s.fSsjCap) c.v *= c.s.fSsjCap / fLen;
  c.out.bSuperSlideJumped = TRUE;
  c.out.fSsjBonus = fBonus;
};

static void Jump(Ctx &c, BOOL bOffEnemy) {
  Memory &m = c.m;
  const Settings &s = c.s;
  m.fFallTimer = 0.0f;
  m.fSinceJump = 0.0f;
  m.fJumpingLeft = s.fJumpingTime;
  m.bFalling = TRUE;
  // all that went up or down is gone; the push comes on top
  c.v = Flat(c.v, c.up);
  FLOAT fUp;
  if (m.bSliding) {
    // (crouched under something: no higher than a unit)
    fUp = s.fJumpUnit * (m.bSlow ? 1.0f : s.fSlideJumpMul);
    StopSlide(c);
    c.out.bSlideJumped = TRUE;
  } else if (m.bBoost && m.tmJumpPressed - m.tmSlideLetGo > s.fStep * s.iSsjSteps) {
    // a jump out of a dash: a bar more, or the walking speed if there's none (off an enemy: free, and the wind)
    if (bOffEnemy) {
      m.fWind = s.fWind;
    } else if (m.fStamina >= s.fDashCost) {
      m.fStamina -= s.fDashCost;
      c.out.bDashJumped = TRUE;
    } else {
      c.v = c.vWish * s.fWalkSpeed;
      c.out.bDashRefused = TRUE;
    }
    fUp = s.fJumpUnit * s.fDashJumpMul * (m.bSlow ? 0.5f : 1.0f);
  } else if (m.bSlow) {
    fUp = s.fJumpUnit * 1.25f;
  } else if (m.fSuperJump > 0.0f || m.fExtraJump > 0.0f) {
    // the slam's bounce: the harder the slam (its force grew as it fell), the higher - and much higher from a long one
    fUp = s.fJumpUnit * (m.fSlamForce < s.fBounceBigForce ? 2.0f + m.fSlamForce : s.fBounceBigMul);
    c.out.bSlamBounced = TRUE;
    // (in the first window: its sound higher - the game side's 1)
    c.out.iSlamExit = m.fSuperJump > 0.0f ? 1 : 0;
  } else {
    fUp = s.fJumpUnit * s.fJumpMul;
  }
  SuperSlide(c, Unit(m.vHeading), s.fSsjPush, FALSE);
  c.v += c.up * fUp;
  m.fJumpCooldown = s.fJumpCooldown;
  m.bBoost = FALSE;
  m.bSlamming = FALSE;
  c.out.bJumped = TRUE;
};

static void WallJump(Ctx &c) {
  Memory &m = c.m;
  const Settings &s = c.s;
  m.fJumpingLeft = s.fJumpingTime;
  m.iWallJumps++;
  // out of a slam: the slam is kept through it (slam storage), its force growing on
  if (m.bSlamming) m.bSlamStorage = TRUE;
  const FLOAT3D vAway = c.in.vWallNormal;
  if (m.bSliding || m.tmNow - m.tmSlideLetGo < s.fStep * s.iSsjSteps) {
    // a slide's wall jump: off the wall like a ball, a little outwards, at the speed it had; at least a little up; wind
    FLOAT3D vDir = m.vHeading - vAway * (2.0f * (m.vHeading % vAway));
    vDir = Unit(Flat(vDir, c.up));
    vDir = Unit(vDir + vAway * s.fSlideWallNudge);
    m.vHeading = vDir;
    c.v = vDir * c.v.Length();
    SuperSlide(c, vDir, s.fSsjPush / 0.5f * s.fWallSsjMul, TRUE);
    const FLOAT fUp = c.v % c.up;
    c.v = Flat(c.v, c.up) + c.up * Max(fUp, s.fSlideWallUp);
    m.fWind = s.fWind;
  } else {
    m.bBoost = FALSE;
    c.v = vAway * s.fWallJumpOut + c.up * s.fWallJumpUp;
  }
  m.fJumpCooldown = s.fWallJumpCooldown;
  c.out.bWallJumped = TRUE;
};

static void TryDash(Ctx &c) {
  Memory &m = c.m;
  // (crouched under something: no dash at all)
  if (m.bSlow) return;
  m.bDashedFromGround = c.bGround;
  if (m.fStamina < c.s.fDashCost) {
    c.out.bDashRefused = TRUE;
    return;
  }
  if (m.bSliding) StopSlide(c);
  m.fBoostLeft = c.s.fDashTime;
  m.fDashStorage = c.s.fDashStorage;
  m.bBoost = TRUE;
  m.vHeading = c.vWish.Length() > 0.01f ? c.vWish : c.in.vForward;
  m.iHeadingView = HeadingView(c);
  m.fStamina -= c.s.fDashCost;
  // a dash ends a slam
  if (m.bSlamming) {
    m.bSlamming = FALSE;
    m.fFallSpeed = 0.0f;
  }
  c.out.bDashStarted = TRUE;
};

// Off an enemy the slam hit (its GroundCheck.Bounce): the slam over, a jump, the wall jumps and the cling anew, no slam
// for 0.25 s
static void EnemyBounce(Ctx &c) {
  Memory &m = c.m;
  m.fEnemyBounce = 0.0f;
  m.bSlamming = FALSE;
  m.bSlamStorage = FALSE;
  m.iWallJumps = 0;
  m.fClingWeight = 0.0f;
  Jump(c, FALSE);
  m.fSlamCooldown = 0.25f;
  c.out.bSlamEnemyBounced = TRUE;
};

static void TryStartSlam(Ctx &c) {
  Memory &m = c.m;
  const Settings &s = c.s;
  // the slide key in a dash off the ground: the dash let go into the air, its speed kept, with wind
  if (m.bDashedFromGround && m.bBoost && !m.bSliding) {
    m.bDashedFromGround = FALSE;
    m.fWind = s.fWind;
    m.bBoost = FALSE;
    c.out.bDashExtended = TRUE;
  }
  if (c.in.fFloorBelow > s.fSlamMinHeight * s.fUnit && m.fFallTimer * s.fCoyote > s.fSlamAfter && !m.bSlamming &&
    m.fSlamCooldown <= 0.0f) {
    if (m.bBoost) {
      m.fBoostLeft = 0.0f;
      m.bBoost = FALSE;
    }
    if (m.bSliding) StopSlide(c);
    m.bFalling = TRUE;
    m.fFallSpeed = s.fSlamSpeed;
    c.v = -c.up * s.fSlamSpeed;
    m.bStillHolding = TRUE;
    m.bSlamming = TRUE;
    m.fSlamForce = 1.0f;
    // (begun while the Whiplash pulls him: stored - its velocity the pull's - TryStartSlam)
    if (c.in.bPulled) m.bSlamStorage = TRUE;
    c.out.bSlamStarted = TRUE;
  }
};

// the dash and the slide (its "boost"), every physics step
static void Boost(Ctx &c) {
  Memory &m = c.m;
  const Settings &s = c.s;
  // (a slide under the Whiplash's pull: over - Dodge)
  if (m.bSliding && c.in.bPulled) StopSlide(c);
  if (m.bSliding) {
    // along its heading at the slide's speed times what it carried in (down to 1 on the ground, its own size a second),
    // falling as it falls; the side keys across
    FLOAT fMul = 1.0f;
    if (m.fCarry > 1.0f) {
      m.fCarry = Min(m.fCarry, s.fSlideMaxMul);
      fMul = m.fCarry;
      // (on gasoline nothing slows it)
      if (c.bGround && !c.in.bFrictionless) m.fCarry -= c.dt * m.fCarry * s.fSlideDecay;
      m.fCarryLeft = 0.0f;
    }
    const FLOAT fUp = c.v % c.up;
    // (a dash turned into this slide: its invulnerability lasts the storage's time)
    if (m.fBoostLeft > 0.0f) {
      m.fDashStorage -= c.dt;
      if (m.fDashStorage <= 0.0f) m.fBoostLeft = 0.0f;
    }
    c.v = Flat(m.vHeading, c.up) * (s.fSlideSpeed * fMul) + c.up * fUp
      + c.in.vRight * (Clamp(c.in.fSide, -1.0f, 1.0f) * s.fSlideSide);
    return;
  }
  // (the first steps after a slide: the slide's velocity goes on - Super Slide Jump's window)
  if (m.iStepsSinceSlide <= 3) return;
  const FLOAT fUp = m.bSlideEnding ? c.v % c.up : 0.0f;
  if (c.bGround) m.bDashedFromGround = TRUE;
  const FLOAT3D vWalk = m.vHeading * s.fWalkSpeed + c.up * fUp;
  if (m.bSlideEnding) {
    m.bSlideEnding = FALSE;
    // a slide let go in the air (or on gasoline): its speed kept
    if (!c.bGround || c.in.bFrictionless) {
      m.bBoost = FALSE;
      return;
    }
  }
  if (m.fBoostLeft > 0.0f) {
    // dashing: level, at three times the walking speed
    c.v = vWalk * s.fDashMul;
    m.fBoostLeft -= c.dt;
    return;
  }
  // over: the walking speed along it (on gasoline the dash's speed goes on)
  if (!c.bGround || !c.in.bFrictionless) c.v = vWalk;
  m.bBoost = FALSE;
};

// walking and the air, every physics step
static void Walk(Ctx &c) {
  Memory &m = c.m;
  const Settings &s = c.s;
  m.bSlideEnding = FALSE;
  if (c.bGround && m.fJumpingLeft <= 0.0f) m.iWallJumps = 0;
  // (on gasoline the ground doesn't hold him: the air's steering)
  if (c.bGround && m.fJumpingLeft <= 0.0f && !c.in.bFrictionless) {
    // a share of the way to the keys' velocity each step; up or down as it was - none standing still on a slope
    FLOAT fDown = -(c.v % c.up);
    m.bGravity = TRUE;
    if (c.in.bStand && c.vWish.Length() < 0.01f) {
      fDown = 0.0f;
      m.bGravity = FALSE;
    }
    // (crouched under something: 1.25 of its 2.75 - 7.5 u/s)
    const FLOAT3D vWant = c.vWish * (s.fWalkSpeed * (m.bSlow ? 1.25f / 2.75f : 1.0f)) - c.up * fDown;
    const FLOAT fShare = 1.0f - (FLOAT)pow(1.0 - s.fGroundShare, (double)c.k);
    c.v += (vWant - c.v) * fShare;
    return;
  }
  m.bGravity = TRUE;
  if (c.vWish.Length() < 0.01f) return;
  // the air. The wind (fWind > 0; and the quarter second after it) pushes four times as hard and turns twice as well
  FLOAT fWind = 0.0f;
  if (m.fWind > 0.0f) fWind = 1.0f;
  else if (m.fWind > -0.25f) fWind = m.fWind / -0.25f;
  const FLOAT3D vH = Flat(c.v, c.up);
  const FLOAT fPush = s.fAirPush * Lerp(1.0f, 4.0f, fWind) * c.k;
  // the keys' push across the view and along it, each only up to the walking speed that way
  const FLOAT3D vKeysSide = c.in.vRight * (c.vWish % c.in.vRight);
  const FLOAT3D vKeysAhead = c.in.vForward * (c.vWish % c.in.vForward);
  const FLOAT fNowSide = vH % Unit(vKeysSide);
  const FLOAT fNowAhead = vH % Unit(vKeysAhead);
  FLOAT fPushSide = fPush, fPushAhead = fPush;
  if (fNowSide + fPushSide > s.fAirCap) fPushSide = Max(s.fAirCap - fNowSide, 0.0f);
  if (fNowAhead + fPushAhead > s.fAirCap) fPushAhead = Max(s.fAirCap - fNowAhead, 0.0f);
  const FLOAT3D vPush = vKeysSide * fPushSide + vKeysAhead * fPushAhead;
  // ...of it, what goes along the way he flies speeds him up less while he's faster than walking
  const FLOAT3D vWay = vH.Length() > 0.001f ? Unit(vH) : c.vWish;
  const FLOAT3D vAlong = vWay * (vPush % vWay);
  const FLOAT3D vAcross = vPush - vAlong;
  const BOOL bOn = (vAlong % vWay) > 0.0f && vH.Length() > s.fAirCap;
  FLOAT3D vAir = vAcross + vAlong * (bOn ? Lerp(0.1f, 0.4f, 1.0f - fWind) : 1.0f);
  // and with what the push left unused, the flight turns towards the keys at its speed (slowing down less in the wind)
  FLOAT fLeft = Max(1.0f - vAir.Length() / (fPush + 0.0001f), 0.0f);
  fLeft = fLeft * fLeft * fLeft;
  const FLOAT fTurnMax = s.fAirPush * c.k * Lerp(1.0f, 2.0f, fWind) * fLeft;
  FLOAT3D vTurn = c.vWish * vH.Length() - vH;
  const FLOAT3D vTurnAlong = vWay * (vTurn % vWay);
  vTurn -= vTurnAlong;
  vTurn += (vTurnAlong % vH) < 0.0f ? vTurnAlong * Lerp(0.4f, 1.0f, 1.0f - fWind) : vTurnAlong;
  const FLOAT fTurn = vTurn.Length();
  if (fTurn > fTurnMax) vTurn *= fTurnMax / fTurn;
  vAir += vTurn;
  c.v += vAir;
};

void Step(const Settings &s, const rules::Input &in, Memory &m, rules::Output &out) {
  Ctx c(s, in, m, out);
  c.dt = in.tmTick;
  c.k = c.dt / s.fStep;
  c.up = in.vUp;
  c.v = in.vVelocity / s.fUnit;
  c.vWish = in.vWish;
  if (!m.bStarted) {
    memset(&m, 0, sizeof(m));
    m.bStarted = TRUE;
    m.fStamina = s.fStaminaMax;
    m.tmSlideLetGo = m.tmJumpPressed = -1000.0;
    m.fWind = -1000.0f;
    m.fSinceGround = m.fSinceJump = 1000.0f;
    m.iStepsSinceSlide = 1000;
    m.bGravity = TRUE;
    m.vHeading = in.vForward;
  }
  m.tmNow += c.dt;
  const BOOL bJumpPress = in.bJump && !m.bOldJump;
  const BOOL bDashPress = in.bDash && !m.bOldDash;
  const BOOL bSlidePress = in.bSlide && !m.bOldSlide;
  const BOOL bSlideLetGo = !in.bSlide && m.bOldSlide;
  m.bOldJump = in.bJump;
  m.bOldDash = in.bDash;
  m.bOldSlide = in.bSlide;
  // (every output this step sets, from nothing)
  memset(&out, 0, sizeof(out));
  c.bGround = in.bGround && (in.vNormal % c.up) >= WALKABLE;
  // crouched and not sliding: under something he can't stand up in (a slide ended there), or Sam's own crouch key -
  // slow (a slide begun from it keeps it)
  if (!m.bSliding) m.bSlow = in.bDucked;

  // --- what it does every frame
  if (bSlideLetGo && m.bSliding) m.tmSlideLetGo = m.tmNow;
  if (bJumpPress) m.tmJumpPressed = m.tmNow;
  if (c.bGround) {
    m.fFallTimer = 0.0f;
    m.fClingWeight = 0.0f;
    m.fSinceGround = 0.0f;
  } else {
    // off the ground: falling (no jump of its own) after the coyote time; no faster than the maximum
    if (m.fFallTimer < 1.0f) m.fFallTimer += c.dt / s.fCoyote;
    else m.bFalling = TRUE;
    const FLOAT fUp = c.v % c.up;
    if (fUp < -2.0f) m.fFallSpeed = -fUp;
    if (fUp < -s.fMaxFall) c.v = Flat(c.v, c.up) - c.up * s.fMaxFall;
  }
  // a landing out of a fall (a step down isn't one)
  if (m.bFalling && c.bGround) {
    if (!m.bWasGround) out.fLandFall = Max(m.fFallSpeed, 0.01f);
    if (m.fJumpCooldown <= 0.0f) m.bFalling = FALSE;
    m.fFallSpeed = 0.0f;
    m.bSlamStorage = FALSE;
    if (m.bSlamming) {
      m.bSlamming = FALSE;
      out.bSlamLanded = TRUE;
      m.fSuperJump = s.fSuperJumpWindow;
    }
  }
  // the slam's windows: a bounce in the first; then, the slide key held all along, its shockwave; then the second
  if (m.fSuperJump > 0.0f) {
    m.fSuperJump -= c.dt;
    if (m.fSuperJump <= 0.0f) {
      m.fSuperJump = 0.0f;
      if (m.bStillHolding) out.bShockwave = TRUE;
      m.fExtraJump = s.fExtraJumpWindow;
      m.bStillHolding = FALSE;
    }
  }
  if (m.fExtraJump > 0.0f) {
    m.fExtraJump -= c.dt;
    if (m.fExtraJump <= 0.0f && m.fSuperJump <= 0.0f) {
      m.fExtraJump = 0.0f;
      m.fSlamForce = 0.0f;
    }
  }
  // an enemy the slam hit, still alive: a bounce off it - the jump held now, or held within 0.15 s
  if (m.fSlamCooldown > 0.0f) m.fSlamCooldown = Max(m.fSlamCooldown - c.dt, 0.0f);
  // (its cast reaches ahead every 8 ms: here the hit, found as the tick began in the slam, may come as it lands)
  if (in.bSlamEnemy) m.fEnemyBounce = 0.15f;
  if (m.fEnemyBounce > 0.0f) {
    if (in.bJump) EnemyBounce(c);   // (its bounceChance runs on whether the slam is over or not)
    else m.fEnemyBounce = Max(m.fEnemyBounce - c.dt, 0.0f);
  }
  // the keys: the jump (on the ground or in the coyote time; in the air off an enemy), the slide (on the ground, just
  // off it, or with the floor near), the dash; in the air the wall jump and the slam
  if (bJumpPress && m.fJumpCooldown <= 0.0f) {
    if (!c.bGround && in.bEnemyNear) {
      m.iWallJumps = 0;
      m.fClingWeight = 0.0f;
      if (m.bSliding || m.tmNow - m.tmSlideLetGo < 0.1) m.fWind = s.fWind;
      Jump(c, TRUE);
      out.bEnemyStepped = TRUE;
    } else if (!m.bFalling) {
      Jump(c, FALSE);
    }
  }
  if (bSlidePress && !m.bSliding) {
    const BOOL bNear = in.fFloorBelow <= s.fSlideAirReach * s.fUnit;
    // (its "0.06 s since the ground" never holds: GroundCheckGroup.sinceLastGrounded gives the moment he was last on the
    // ground (TimeSince.time), not the time since - NewMovement's slide start compares a moment of the game's clock to
    // 0.06; carried as it is, D-016. Only its jump's - lastJump a true TimeSince. The audit, 2026-12-01)
    if (c.bGround || m.fSinceJump < s.fSlideLate || bNear) {
      StartSlide(c);
      if (!c.bGround) out.bAirSlid = TRUE;
    }
  }
  if (bDashPress) TryDash(c);
  if (!c.bGround) {
    if (bJumpPress && m.iWallJumps < s.iWallJumps && m.fJumpCooldown <= 0.0f && in.bWall) WallJump(c);
    if (bSlidePress) TryStartSlam(c);
  }
  // the wall cling: falling against a wall, the keys into it - held still but for a drift, then heavier and heavier
  if (!c.bGround && in.bWall) {
    if (!m.bSliding && in.bWallAhead && !m.bSlamming && (c.v % c.up) < -1.0f) {
      c.v = (in.vRight + in.vForward) - c.up * (2.0f * m.fClingWeight);
      m.fClingWeight = Min(m.fClingWeight + s.fClingRate * c.dt, s.fClingMax);
      out.bClinging = TRUE;
    }
  }
  // the slam: straight down at its speed (not stored), its force growing
  if (m.bSlamming) {
    if (!m.bSlamStorage) c.v = -c.up * s.fSlamSpeed;
    m.fSlamForce += s.fSlamForceRate * c.dt;
  }
  if (m.bStillHolding && bSlideLetGo) m.bStillHolding = FALSE;
  if (m.bSliding) {
    if (bSlideLetGo) StopSlide(c);
    if (m.fSlideSafe > 0.0f) m.fSlideSafe -= c.dt;
  }
  if (!m.bSliding && !m.bSlow) {
    m.fStamina = Min(m.fStamina + s.fStaminaRegen * Max(in.fStaminaMul, 1.0f) * c.dt, s.fStaminaMax);
  }

  // --- what it does every physics step
  if (m.bSliding) {
    // a slide stuck (against something) ends
    if (m.fSlideSafe <= 0.0f) {
      if (Flat(c.v, c.up).Length() < s.fSlideMin) {
        m.fSlideSafe = Max(m.fSlideSafe - c.dt, -s.fSlideStuck);
        if (m.fSlideSafe <= -s.fSlideStuck) StopSlide(c);
      } else {
        m.fSlideSafe = 0.0f;
      }
    }
    // along a wall, falling: gravity held back a little
    if (in.bWall && (c.v % c.up) < 0.0f) c.v += c.up * (s.fSlideWallLift * s.fGravity * c.dt);
    // falling onto water: skims off it - the fall gone, 10 u/s up (its GroundCheck's BounceOnWater)
    if (in.bWaterUnder && !in.bStand && (c.v % c.up) < 0.0f) {
      c.v = Flat(c.v, c.up) + c.up * 10.0f;
      out.bSkimmed = TRUE;
    }
  }
  if (!m.bSliding) {
    // (a step of ours is about one of its physics steps: 1/120 s against 1/125)
    if (m.iStepsSinceSlide < 1000) m.iStepsSinceSlide++;
    // the speed a slide would carry in (in slide speeds): a slam's force; the fastest of a fall; else what he has, now
    // and then
    const FLOAT fNow = c.v.Length() / s.fSlideSpeed;
    if (m.bSlamming) {
      m.fCarryLeft = s.fCarryTime;
      m.fCarry = m.fSlamForce;
    } else if (!m.bBoost && m.bFalling && fNow > m.fCarry) {
      m.fCarry = fNow;
      m.fCarryLeft = s.fCarryTime;
    } else {
      m.fCarryLeft -= c.dt;
      if (m.fCarryLeft <= 0.0f) {
        m.fCarryLeft = s.fCarryTime;
        m.fCarry = fNow;
      }
    }
  }
  m.fWind -= c.dt;
  m.bGravity = TRUE;
  if (m.bBoost) Boost(c);
  else Walk(c);
  if (!m.bBoost || m.fBoostLeft <= 0.0f) m.vBeforeDash = c.v;
  const FLOAT3D vBefore = c.v;
  // (in water - its Water.ApplyWaterForces every physics step: falling faster than a fifth of the gravity's pull (8 u/s)
  // - drawn back to it, 10 x (how much faster + 0.5) a second; else three quarters of the gravity taken off)
  if (m.bGravity && in.bInWater) {
    const FLOAT fUp = c.v % c.up, fSink = -0.2f * s.fGravity;
    if (fUp < fSink) {
      const FLOAT fTo = Min(fUp + c.dt * 10.0f * Abs(fUp - fSink + 0.5f), fSink);
      c.v += c.up * (fTo - fUp);
      c.v -= c.up * (s.fGravity * c.dt);
    } else {
      c.v -= c.up * (0.25f * s.fGravity * c.dt);
    }
  } else if (m.bGravity) {
    c.v -= c.up * (s.fGravity * c.dt);
  }

  // the clocks
  if (m.fJumpCooldown > 0.0f) m.fJumpCooldown -= c.dt;
  if (m.fJumpingLeft > 0.0f) m.fJumpingLeft -= c.dt;
  m.fSinceGround = Min(m.fSinceGround + c.dt, 1000.0f);
  m.fSinceJump = Min(m.fSinceJump + c.dt, 1000.0f);

  // --- out: on the floor along it (up a slope as fast as on the flat, down it without flying off - Sam's engine collides
  // only at the tick), else as it flies
  const FLOAT u = s.fUnit;
  out.bGround = c.bGround && !out.bJumped && !out.bWallJumped;
  if (out.bGround && !m.bSlamming) {
    const FLOAT3D vH = Flat(c.v, c.up);
    const FLOAT fUpN = in.vNormal % c.up;
    out.vMove = (vH - c.up * ((in.vNormal % vH) / fUpN)) * u;
    out.vEnd = vH * u;
  } else {
    out.vMove = (vBefore + c.v) * (0.5f * u);
    out.vEnd = c.v * u;
  }
  m.bWasGround = out.bGround;
  out.bDashing = m.bBoost && !m.bSliding;
  out.bSliding = m.bSliding;
  out.bSlamming = m.bSlamming && !m.bSlamStorage;
  out.bSlamStored = m.bSlamming && m.bSlamStorage;
  out.bSlamStoredNow = out.bWallJumped && m.bSlamStorage;
  // (the slam's force as the fall it would be in the hand-tuned rules: 1 at the start, 5 more each 100 u)
  out.fSlamFall = m.fSlamForce > 0.0f ? (m.fSlamForce - 1.0f) / s.fSlamForceRate * s.fSlamSpeed : 0.0f;
  out.iWallJumpsLeft = s.iWallJumps - m.iWallJumps;
  out.fStamina = m.fStamina;
  out.fSpeed = Flat(c.v, c.up).Length();
  out.bInvulnerable = m.bBoost && m.fBoostLeft > 0.0f;
  out.fWind = m.fWind;
  out.bBoost = m.bBoost;
  out.iHeadingView = m.iHeadingView;
  out.bWalking = c.vWish.Length() > 0.01f && !m.bSliding && c.bGround;
};

}; // namespace

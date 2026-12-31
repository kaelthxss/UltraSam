/* UltraSam - V1's movement rules. See UsRules.h. */
#include "StdH.h"
#include "UsRules.h"

namespace rules {

const Settings V1 = {
  1.9f / 2.9f, // fUnit: eyes to eyes (D-013)
  16.5f,   // fWalkSpeed (wiki)
  0.0f,    // fGroundAccel: at once [check]
  0.7f,    // fWalkable: ~45° [check]
  60.0f,   // fAirAccel [check]
  3.5f,    // fJumpHeight [check: Sam's own standing jump, 2.30 m - tools/test_movement.py "sam" - in units; ULTRAKILL's to be measured]
  40.0f,   // fGravity (saved data: PhysicsManager m_Gravity)
  100.0f,  // fMaxFall (wiki)
  49.5f,   // fDashSpeed (wiki)
  0.25f,   // fDashTime [check: a placeholder, not ULTRAKILL's]
  3.0f,    // fStaminaMax (wiki)
  1.0f,    // fDashCost (wiki)
  0.7f,    // fStaminaRegen (wiki: Standard)
  24.0f,   // fSlideSpeed (wiki)
  5.0f,    // fSlideSide (wiki)
  72.0f,   // fSlideMax (wiki)
  30.0f,   // fSlideFriction [check: a placeholder, not ULTRAKILL's]
  100.0f,  // fSlamSpeed (wiki)
  0.48f,   // fSlamAir (wiki)
  0.15f,   // fBounceWindow [check: a placeholder, not ULTRAKILL's]
  30.0f,   // fBounceMax (wiki: ~30 u by default)
  1.0f,    // fBounceGain [check]
  6,       // iSubsteps (D-017)
  1,       // bBounceHeld [check]
  0.15f,   // fWallReach [check]
  3,       // iWallJumps (wiki)
  16.7f,   // fWallJumpUp [check: placeholder = a jump's speed, sqrt(2 x 40 x 3.5)]
  16.5f,   // fWallJumpOut [check: placeholder = walking]
  5.0f,    // fClingStart [check: placeholder]
  25.0f,   // fClingGrow [check: placeholder]
  0.276f,  // fGroundReach (saved data: GroundCheck at -1.256 scaled 0.8, height 1.3 -> its bottom -1.776; the collider's -1.5)
  1.0f,    // fDashStorage (wiki: "about a second") [check]
  0.008f,  // fSsjStep (saved data: Fixed Timestep)
  0.2f,    // fSlamLockout [check: the wiki gives no length]
  4.0f,    // fDiveBoost [check: the owner measures it in ULTRAKILL]
  8.0f,    // fDiveFirst (the owner: the first dive 24 -> 32) [check]
  0.1f,    // fDiveWindow (the owner, by hand: 0.4 too wide, 0.1 right) [check]
  1.5f,    // fSlamMinHeight (the owner: 2 u let him slam only near a jump's top) [check: ~0.1 s of the fall after a jump]
  0.15f,   // fSlideGrace [check]
  1,       // bSlamExitFull (P5)
  24.75f,  // fSsjBonus (wiki)
};

// v without its part along n (n of unit length)
static FLOAT3D Flat(const FLOAT3D &v, const FLOAT3D &n) { return v - n * (v % n); };

// Move a vector towards a target by at most fStep (0: all the way).
static FLOAT3D Towards(const FLOAT3D &v, const FLOAT3D &vTarget, FLOAT fStep) {
  const FLOAT3D vDelta = vTarget - v;
  const FLOAT fDelta = vDelta.Length();
  if (fStep <= 0.0f || fDelta <= fStep) return vTarget;
  return v + vDelta * (fStep / fDelta);
};

void Step(const Settings &s, const Input &in, Memory &mem, Output &out) {
  const FLOAT dt = in.tmTick;
  const FLOAT u = s.fUnit;
  const FLOAT3D &vUp = in.vUp;
  const FLOAT fGravity = s.fGravity > 0.0f ? s.fGravity * u : in.fLevelGravity;
  if (!mem.bStarted) {
    mem.bStarted = TRUE;
    mem.fStamina = s.fStaminaMax;
  }
  const BOOL bJumpPress = in.bJump && !mem.bOldJump;
  const BOOL bDashPress = in.bDash && !mem.bOldDash;
  const BOOL bSlidePress = in.bSlide && !mem.bOldSlide;
  mem.bOldJump = in.bJump;
  mem.bOldDash = in.bDash;
  mem.bOldSlide = in.bSlide;
  if (bSlidePress) mem.bSlideFresh = TRUE;

  FLOAT3D v = in.vVelocity;
  FLOAT3D vEnd;
  out.bJumped = FALSE;
  out.bLifted = FALSE;
  out.bDashStarted = FALSE;
  out.bDashRefused = FALSE;
  out.bSlideJumped = FALSE;
  out.bSlamLanded = FALSE;
  out.bSlamBounced = FALSE;
  out.bSlamStoredNow = FALSE;
  out.bDashJumped = FALSE;
  out.bDashStored = FALSE;
  out.bDashExtended = FALSE;
  out.bSuperSlideJumped = FALSE;
  out.fSsjBonus = 0.0f;
  out.bAirSlid = FALSE;
  out.bSlamStarted = FALSE;
  out.bDove = FALSE;
  out.iDives = mem.iDives;
  out.fDiveFrom = 0.0f;
  out.iSlamExit = 0;
  if (!mem.bStarted2) {
    mem.bStarted2 = TRUE;
    mem.fSinceJump = 1000.0f;
  }
  out.bWallJumped = FALSE;
  out.bClinging = FALSE;
  out.iWallJumpsLeft = s.iWallJumps - mem.iWallJumpsUsed;

  // ground only where V1 can stand: what the engine stands him on may be a wall's foot, a corner's edge, a bush's box -
  // steeper than that is the air (he slides down it)
  // (bug 2026-10-17: walking into a corner or a knee-high ledge launched V1 sky-high - the wish was tilted up such a
  // plane, dividing by its tiny up part, and the climb was kept in the velocity)
  const BOOL bGround = in.bGround && (in.vNormal % vUp) >= s.fWalkable;

  // (stamina comes back at the step's end - once this tick's slide is known)

  // a dash: a bar of stamina; along the keys, or ahead; all momentum reset to the dash's (a slide ends)
  if (bDashPress && mem.fDashLeft <= 0.0f) {
    if (mem.fStamina >= s.fDashCost) {
      mem.fStamina -= s.fDashCost;
      mem.fDashLeft = s.fDashTime;
      mem.vDashDir = in.vWish.Length() > 0.01f ? in.vWish : in.vForward;
      mem.bSliding = FALSE;
      mem.bSlamming = FALSE;
      mem.bSlamStored = FALSE;
      mem.bStoredRun = FALSE;
      out.bDashStarted = TRUE;
    } else {
      out.bDashRefused = TRUE;
    }
  }
  // the slide key during a dash on the ground: the dash goes on as a slide at its speed (wiki: a slide keeps the speed
  // it starts with, up to 72 u/s)
  if (mem.fDashLeft > 0.0f && in.bSlide && bGround) {
    mem.fDashLeft = 0.0f;
    mem.bSliding = TRUE;
    mem.vSlideDir = mem.vDashDir;
    mem.fSlideSpeed = Min(s.fDashSpeed, s.fSlideMax);
    // Dash Storage (wiki): the dash's invulnerability goes on in the slide for a while
    mem.fStorageLeft = s.fDashStorage;
    out.bDashStored = TRUE;
  }
  // Dash Extension (wiki): the slide key pressed in a dash off the ground (off an edge) - its speed carries on in the
  // air, as a slide that goes on where he lands [check: its Wind State, 0.5 s of better air control - not yet]
  BOOL bExtended = FALSE;
  if (mem.fDashLeft > 0.0f && bSlidePress && !bGround) {
    mem.fDashLeft = 0.0f;
    mem.bSliding = TRUE;
    mem.vSlideDir = mem.vDashDir;
    mem.fSlideSpeed = Min(s.fDashSpeed, s.fSlideMax);
    v = mem.vDashDir * (s.fDashSpeed * u);
    bExtended = TRUE;
    out.bDashExtended = TRUE;
  }
  // the dash jump (wiki): a jump in a dash on the ground - the dash's speed kept into the air, a bar more of stamina
  // (2 in all); with less than a bar, a plain jump out of it [check: its height - a jump's]
  if (mem.fDashLeft > 0.0f && bJumpPress && bGround) {
    mem.fDashLeft = 0.0f;
    const BOOL bPaid = mem.fStamina >= s.fDashCost;
    if (bPaid) mem.fStamina -= s.fDashCost;
    else out.bDashRefused = TRUE;
    const FLOAT fJump = Sqrt(2.0f * fGravity * s.fJumpHeight * u);
    vEnd = mem.vDashDir * ((bPaid ? s.fDashSpeed : s.fWalkSpeed) * u) + vUp * fJump;
    out.bJumped = TRUE;
    out.bDashJumped = bPaid;
    mem.fSinceJump = 0.0f;
    mem.bWasGround = FALSE;
    out.vMove = vEnd - vUp * (fGravity * dt * 0.5f);
    out.vEnd = vEnd - vUp * (fGravity * dt);
    out.bGround = FALSE;
    out.bDashing = FALSE;
    out.bInvulnerable = FALSE;
    out.bSliding = mem.bSliding = FALSE;
    out.bSlamming = FALSE;
    out.bSlamStored = FALSE;
    out.fSlamFall = mem.fSlamFall;
    out.iWallJumpsLeft = s.iWallJumps - mem.iWallJumpsUsed;
    mem.fBounceLeft = 0.0f;
    mem.fStamina = Min(mem.fStamina + s.fStaminaRegen * dt, s.fStaminaMax);
    out.fStamina = mem.fStamina;
    out.fSpeed = Flat(out.vEnd, vUp).Length() / u;
    return;
  }
  if (mem.fDashLeft > 0.0f) {
    // straight and level, at the dash's speed [check: no gravity while dashing]; a jump waits for the dash jump (M1.7)
    vEnd = mem.vDashDir * (s.fDashSpeed * u);
    mem.fDashLeft -= dt;
    // (0.25 - 5 x 0.05 comes out a hair over 0 in floats: a sixth tick)
    if (mem.fDashLeft <= dt * 0.01f) {
      // the dash ends: back down to the walking speed along it [check]
      mem.fDashLeft = 0.0f;
      vEnd = mem.vDashDir * (s.fWalkSpeed * u);
    }
    out.vMove = mem.vDashDir * (s.fDashSpeed * u);
    // on the ground the dash keeps to it - down a slope too, as walking does (only the move tilted, not the velocity):
    // level, it left the ground on the gentlest slope down, and a dash into a slide there failed (the owner,
    // 2026-10-18) [check: ULTRAKILL's dash on slopes]
    if (bGround) {
      const FLOAT fUpN = in.vNormal % vUp;
      out.vMove -= vUp * ((in.vNormal % out.vMove) / fUpN);
    }
    out.vEnd = vEnd;
    out.bGround = bGround;
    out.bDashing = TRUE;
    out.bInvulnerable = TRUE;
    mem.fSinceJump = Min(mem.fSinceJump + dt, 1000.0f);
    mem.bWasGround = bGround;
    out.bSliding = FALSE;
    out.bSlamming = FALSE;
    out.bSlamStored = FALSE;
    out.fSlamFall = mem.fSlamFall;
    mem.fBounceLeft = 0.0f;
    mem.fStamina = Min(mem.fStamina + s.fStaminaRegen * dt, s.fStaminaMax);
    out.fStamina = mem.fStamina;
    out.fSpeed = Flat(out.vEnd, vUp).Length() / u;
    return;
  }
  out.bDashing = FALSE;

  if (bGround) {
    // the ground gives the wall jumps and the cling's weight back (wiki)
    mem.iWallJumpsUsed = 0;
    mem.fClingTime = 0.0f;
    // a slam hits the ground: a jump now (within fBounceWindow) is a slam bounce, as high as the slam fell - no lower
    // than a jump, no higher than fBounceMax [check: the wiki gives the limit, not the formula]. A stored slam lands
    // the same way, with all it counted in the air
    if (mem.bSlamming || mem.bSlamStored) {
      // (stored: kept through a wall jump - and slams again after it in the air: it counted on)
      const BOOL bWasStored = mem.bSlamStored || mem.bStoredRun;
      mem.bStoredRun = FALSE;
      mem.bSlamming = FALSE;
      mem.bSlamStored = FALSE;
      out.bSlamLanded = TRUE;
      mem.bSlamStoredExit = bWasStored;
      mem.fBounceLeft = s.fBounceWindow;
      mem.fBounceHeight = Clamp(mem.fSlamFall + s.fBounceGain, s.fJumpHeight, s.fBounceMax);
      // the slide key as it lands: all the slam's speed along the ground, ahead (wiki "Slam Storage": "a slide jump for
      // great horizontal momentum"; the owner's P3) - a slide at that speed, up to the slide's limit; the jump in the
      // window then makes it a dive, diagonally (below)
      if (in.bSlide) {
        const FLOAT fStored = Sqrt(2.0f * fGravity * mem.fBounceHeight * u) / u;
        mem.bSliding = TRUE;
        mem.vSlideDir = in.vWish.Length() > 0.01f ? in.vWish : in.vForward;
        // (a stored slam: the slide's limit at once, P5 - or as stored; a plain one: the speed it started with, no less
        // than a slide's - the owner, 2026-10-19)
        mem.fSlideSpeed = !bWasStored ? Clamp(mem.fPreSlamSpeed, s.fSlideSpeed, s.fSlideMax)
          : s.bSlamExitFull ? s.fSlideMax : Clamp(fStored, s.fSlideSpeed, s.fSlideMax);
        out.iSlamExit = 2;
      }
    }
    // a landing: the speed he came with, for a slide begun a moment late (fSlideGrace)
    if (!mem.bWasGround) {
      mem.fLandSpeed = mem.fAirSpeed;
      mem.fSinceLand = 0.0f;
    }
    // a landing in a slide (one in the air, or the slide key held or pressed just before): the slide begins on the
    // ground now - a jump soon is a dive (P4)
    // (only by a fresh press of the slide key: held all along, no dive - the owner, 2026-10-19)
    if (!mem.bWasGround && (mem.bSliding || in.bSlide) && mem.bSlideFresh) mem.fDiveLeft = s.fDiveWindow;
    // the slide: the key held on the ground; along the keys or ahead, at 24 u/s at once - faster if he came faster
    // (up to 72), losing that to friction back down to 24; the side keys add "slideways" across the view
    if (in.bSlide && !mem.bSliding) {
      mem.bSliding = TRUE;
      mem.vSlideDir = in.vWish.Length() > 0.01f ? in.vWish : in.vForward;
      // (the slide key a moment after the landing: the speed he landed with - he walked meanwhile)
      const FLOAT fLanded = mem.fSinceLand <= s.fSlideGrace ? mem.fLandSpeed : 0.0f;
      mem.fSlideSpeed = Clamp(Max(Flat(v, vUp).Length() / u, fLanded), s.fSlideSpeed, s.fSlideMax);
      mem.fDiveLeft = mem.bSlideFresh ? s.fDiveWindow : 0.0f;
    }
    if (mem.bSliding && !in.bSlide) {
      mem.bSliding = FALSE;
      // (Super Slide Jump's window opens: a jump within 3 of ULTRAKILL's physics steps)
      mem.bSsjOpen = TRUE;
      mem.fSinceSlide = 0.0f;
      mem.vSlideEndDir = mem.vSlideDir;
      mem.fSlideEndSpeed = mem.fSlideSpeed;
    }
    if (mem.bSliding) {
      // (no friction in the dive's window: its speed is kept into the next dive - the owner's P4)
      if (mem.fDiveLeft <= 0.0f) mem.fSlideSpeed = Max(s.fSlideSpeed, mem.fSlideSpeed - s.fSlideFriction * dt);
      vEnd = mem.vSlideDir * (mem.fSlideSpeed * u) + in.vRight * (in.fSide * s.fSlideSide * u);
    } else {
      // walking: the wanted velocity horizontal, at the walking speed; the velocity kept tick to tick stays horizontal
      const FLOAT3D vWant = in.vWish * (s.fWalkSpeed * u);
      vEnd = Towards(Flat(v, vUp), vWant, s.fGroundAccel * u * dt);
    }
    // (the jump key held as the slam lands bounces too - bBounceHeld)
    if (bJumpPress || (out.bSlamLanded && in.bJump && s.bBounceHeld)) {
      // a jump: straight up at the speed that reaches the jump's height; out of a slide its speed goes along (the air
      // keeps momentum faster than walking)
      // Super Slide Jump (wiki): the jump within 3 physics steps of a slide's end - the slide's speed kept, and 24.75 u/s
      // more in the first step, half that in the second, a quarter in the third (D-017: ULTRAKILL's 125 Hz steps)
      if (!mem.bSliding && mem.bSsjOpen && mem.fSinceSlide < 3.0f * s.fSsjStep - 0.0001f) {
        const INDEX iStep = Clamp((INDEX)(mem.fSinceSlide / s.fSsjStep), (INDEX)0, (INDEX)2);
        out.fSsjBonus = s.fSsjBonus / (FLOAT)(1 << iStep);
        out.bSuperSlideJumped = TRUE;
        vEnd = mem.vSlideEndDir * ((mem.fSlideEndSpeed + out.fSsjBonus) * u);
        mem.bSsjOpen = FALSE;
      }
      const BOOL bBounce = mem.fBounceLeft > 0.0f;
      const FLOAT fHeight = bBounce ? mem.fBounceHeight : s.fJumpHeight;
      FLOAT fJump = Sqrt(2.0f * fGravity * fHeight * u);
      out.bSlamBounced = bBounce;
      mem.fBounceLeft = 0.0f;
      // a plain slam's bounce goes straight up though the slide key is held as it lands (its slide dropped): slams in
      // place climb bounce by bounce (the owner, 2026-10-19) - the diagonal is slam storage's alone
      if (bBounce && mem.bSliding && !mem.bSlamStoredExit) {
        mem.bSliding = FALSE;
        vEnd = Towards(Flat(v, vUp), in.vWish * (s.fWalkSpeed * u), s.fGroundAccel * u * dt);
      }
      out.bSlideJumped = mem.bSliding;
      if (bBounce && mem.bSliding) {
        // the slam's speed let out by a dive (slide key and jump): diagonally, half up and half on (wiki: "a dive for
        // diagonal upwards momentum"; the owner's P3) [check: the split]; a slide in the air after it (the dive)
        // (P5: the slide's limit along at once, the rise as before)
        const FLOAT fDiag = fJump * 0.7071f;
        const FLOAT fAlong = s.bSlamExitFull ? s.fSlideMax * u : fDiag;
        vEnd = mem.vSlideDir * fAlong;
        fJump = fDiag;
        mem.fSlideSpeed = Min(fAlong / u, s.fSlideMax);
        out.iSlamExit = 3;
      } else {
        if (bBounce) out.iSlamExit = 1;
        // the dive (P4): the slide key, then the jump soon after - the slide's speed and fDiveBoost more, each one in a
        // row adding again (up to the slide's limit); a slide jump later is a plain one, a jump without a slide no dive
        if (mem.bSliding && mem.fDiveLeft > 0.0f && !bBounce) {
          out.fDiveFrom = mem.fSlideSpeed;
          // (no less than a slide's speed and fDiveFirst - the first from a plain slide 24 -> 32, the owner; the floor
          // rather than a first-only bonus, so a plain slide jump between dives gains nothing)
          mem.fSlideSpeed = Min(Max(mem.fSlideSpeed + s.fDiveBoost, s.fSlideSpeed + s.fDiveFirst), s.fSlideMax);
          vEnd = mem.vSlideDir * (mem.fSlideSpeed * u) + in.vRight * (in.fSide * s.fSlideSide * u);
          mem.iDives++;
          out.bDove = TRUE;
          out.iDives = mem.iDives;
        } else {
          mem.iDives = 0;
        }
        mem.bSliding = FALSE;
      }
      mem.fDiveLeft = 0.0f;
      mem.fSinceJump = 0.0f;
      // (a jump out of a slide spends the press: the next dive wants a new one)
      if (out.bSlideJumped) mem.bSlideFresh = FALSE;
      vEnd = vEnd + vUp * fJump;
      out.bJumped = TRUE;
      out.vMove = vEnd - vUp * (fGravity * dt * 0.5f);
      out.vEnd = vEnd - vUp * (fGravity * dt);
    } else {
      // this tick's move along the floor: up a walkable slope as fast as on the flat, down it without flying off
      // (as SeriousHL's frame does; only the move is tilted, not the velocity)
      const FLOAT fUpN = in.vNormal % vUp;
      out.vMove = vEnd - vUp * ((in.vNormal % vEnd) / fUpN);
      out.vEnd = vEnd;
    }
    out.bGround = !out.bJumped;
  } else {
    // off the ground a slide goes on while the key is held - by the air's rules, its speed kept - and carries on as it
    // lands (a bump in the floor mustn't break it: found 2026-10-17, a seam on Ziggurrat's square); let go, it ends.
    // (a press of the key in the air is the slam - a held one isn't)
    if (!in.bSlide) mem.bSliding = FALSE;
    // the ground slam: the key pressed in the air - straight down at 100 u/s, steering only 0.48 u/s (wiki)
    // (a stored slam slams again from where it got to)
    // (in the slam's lockout after a jump off the ground, or with the floor nearer than fSlamMinHeight, the press is a
    // slide in the air, its momentum kept - it goes on as a slide on the ground, ready for a dive: P1, P4)
    const BOOL bNoSlam = mem.fSinceJump < s.fSlamLockout || in.fFloorBelow < s.fSlamMinHeight * u;
    if (bSlidePress && !mem.bSlamming && !bExtended && bNoSlam) {
      FLOAT3D vH = Flat(v, vUp);
      const FLOAT fH = vH.Length();
      mem.bSliding = TRUE;
      mem.vSlideDir = fH > 0.01f ? vH / fH : in.vForward;
      mem.fSlideSpeed = Clamp(fH / u, s.fSlideSpeed, s.fSlideMax);
      out.bAirSlid = TRUE;
    } else if (bSlidePress && !mem.bSlamming && !bExtended) {
      mem.bSlamming = TRUE;
      out.bSlamStarted = TRUE;
      if (!mem.bSlamStored) {
        mem.fPreSlamSpeed = Flat(v, vUp).Length() / u;
        mem.bStoredRun = FALSE;
      }
      mem.bSliding = FALSE;
      if (!mem.bSlamStored) mem.fSlamFall = 0.0f;
      mem.bSlamStored = FALSE;
    }
    const BOOL bWallJump = bJumpPress && in.bWall && mem.iWallJumpsUsed < s.iWallJumps;
    if (mem.bSlamming && !bWallJump) {
      vEnd = in.vWish * (s.fSlamAir * u) - vUp * (s.fSlamSpeed * u);
      mem.fSlamFall += s.fSlamSpeed * dt;
      out.vMove = vEnd;
      out.vEnd = vEnd;
    } else if (bWallJump) {
      // the wall jump: a jump in the air at a wall - a diagonal burst away from it and up (wiki); what ran along the wall
      // goes on, the rest is the burst's [check: the burst's numbers are placeholders]
      FLOAT3D vH = Flat(v, vUp);
      vH -= in.vWallNormal * (vH % in.vWallNormal);
      vEnd = vH + in.vWallNormal * (s.fWallJumpOut * u) + vUp * (s.fWallJumpUp * u);
      mem.iWallJumpsUsed++;
      out.bWallJumped = TRUE;
      // slam storage (D-016; the owner's example, the wiki's "Slam Storage"): a wall jump out of a slam doesn't end it -
      // the slam is kept, counts on through the flight and lands as a slam, so the jump after the landing is a bounce
      // as high as all it counted ("incredible vertical momentum") [check: that it counts on, and the same 30 u cap]
      if (mem.bSlamming) {
        mem.bSlamming = FALSE;
        mem.bSlamStored = TRUE;
        mem.bStoredRun = TRUE;
        out.bSlamStoredNow = TRUE;
      }
      out.vMove = vEnd;
      out.vEnd = vEnd;
    } else {
      // in the air: steering towards the wish at up to the walking speed (faster momentum is kept, only turned less)
      FLOAT3D vH = Flat(v, vUp);
      const FLOAT fV = v % vUp;
      const FLOAT fH = vH.Length();
      const FLOAT fCap = Max(fH, s.fWalkSpeed * u);
      if (in.vWish.Length() > 0.01f) {
        FLOAT3D vH2 = vH + in.vWish * (s.fAirAccel * u * dt);
        const FLOAT fH2 = vH2.Length();
        if (fH2 > fCap) vH2 *= fCap / fH2;
        vH = vH2;
      }
      // gravity, down to the maximum fall speed - or, holding into a wall while falling, the wall cling's: it grows with
      // the time clung this airtime ("weight") up to that maximum (wiki) [check: its numbers are placeholders]
      FLOAT fFallCap = s.fMaxFall * u;
      if (in.bWall && fV <= 0.0f && (in.vWish % in.vWallNormal) < -0.3f) {
        fFallCap = Min(fFallCap, (s.fClingStart + s.fClingGrow * mem.fClingTime) * u);
        mem.fClingTime += dt;
        out.bClinging = TRUE;
      }
      const FLOAT fV2 = Max(fV - fGravity * dt, -fFallCap);
      vEnd = vH + vUp * fV2;
      out.vMove = vH + vUp * ((fV + fV2) * 0.5f);
      out.vEnd = vEnd;
    }
    // (on the wall jump's own step too: the slam's time goes on)
    if (mem.bSlamStored) mem.fSlamFall += s.fSlamSpeed * dt;
    out.bGround = FALSE;
    mem.fAirSpeed = Flat(out.vEnd, vUp).Length() / u;
  }
  // the bounce's window closes (the landing tick, then fBounceWindow; a hair of float slack as for the dash)
  if (!out.bSlamLanded && mem.fBounceLeft > 0.0f) {
    mem.fBounceLeft -= dt;
    if (mem.fBounceLeft <= dt * 0.01f) mem.fBounceLeft = 0.0f;
  }
  out.bSlamming = mem.bSlamming;
  out.bSlamStored = mem.bSlamStored;
  out.fSlamFall = mem.fSlamFall;
  out.iWallJumpsLeft = s.iWallJumps - mem.iWallJumpsUsed;
  out.bSliding = mem.bSliding;
  // the lockout's and the chain's clocks; the ground as this step ends
  mem.fSinceJump = Min(mem.fSinceJump + dt, 1000.0f);
  // (a dive's window gone by unused, or on the ground not sliding past the grace: the dives in a row are over)
  if (mem.fDiveLeft > 0.0f) {
    mem.fDiveLeft = mem.bSliding ? Max(mem.fDiveLeft - dt, 0.0f) : 0.0f;
    if (mem.fDiveLeft <= 0.0f && !out.bDove) mem.iDives = 0;
  }
  mem.fSinceLand = Min(mem.fSinceLand + dt, 1000.0f);
  if (out.bGround && !mem.bSliding && mem.fSinceLand > s.fSlideGrace) mem.iDives = 0;
  mem.bWasGround = out.bGround;
  // Dash Storage runs out, or ends with the slide; Super Slide Jump's window closes
  if (mem.fStorageLeft > 0.0f) mem.fStorageLeft = mem.bSliding ? mem.fStorageLeft - dt : 0.0f;
  out.bInvulnerable = mem.bSliding && mem.fStorageLeft > 0.0f;
  if (mem.bSsjOpen) {
    mem.fSinceSlide += dt;
    if (mem.fSinceSlide >= 3.0f * s.fSsjStep || !out.bGround) mem.bSsjOpen = FALSE;
  }
  // stamina comes back over time, not while sliding (wiki) - nor on the tick a slide starts
  if (!mem.bSliding) mem.fStamina = Min(mem.fStamina + s.fStaminaRegen * dt, s.fStaminaMax);
  out.fStamina = mem.fStamina;
  out.fSpeed = Flat(out.vEnd, vUp).Length() / u;
};

}; // namespace

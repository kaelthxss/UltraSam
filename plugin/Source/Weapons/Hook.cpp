/* UltraSam - ULTRAKILL's Whiplash. See Hook.h. */
#include "StdH.h"
#include "Aim.h"
#include "HitLog.h"
#include "Hook.h"
#include "UsMove.h"
#include "UsWeapons.h"
#include "Fist.h"
#include "Feel.h"
#include "Keys.h"
#include "Player.h"
#include "Physics.h"
#include "Damage.h"
#include "Particles.h"
#include "VmDraw.h"
#include "Shop.h"
#include "Viewmodel.h"
#include "Shotgun.h"
#include "Rockets.h"
#include "Cannon.h"
#include "GameTime.h"
#include "Coins.h"
#include "Blast.h"
#include "Style.h"
#include "Enemies.h"
#include "Knockback.h"
#include "SBridge.h"
#include <vector>

namespace hook {

INDEX us_bWhiplash = TRUE;
INDEX us_iKeyHook = 'R';
INDEX us_iTestHook = 0;
INDEX us_iTestHookJump = 0;

static const FLOAT U = 1.9f / 2.9f;          // m in a unit (D-013)
static const FLOAT THROW_SPEED = 250.0f;     // u/s (its FixedUpdate: 250 x fixedDeltaTime)
static const FLOAT MAX_LINE = 300.0f;        // u of line
static const FLOAT PULL_SPEED = 60.0f;       // u/s
static const FLOAT THERE = 0.25f;            // u between the player and what he's pulled at (or it at him): there
static const FLOAT COOLDOWN = 0.5f;          // s
static const FLOAT HOOK_DAMAGE = 0.2f;       // its catch's (DeliverDamage 0.2)
static const INDEX STEPS = 6;                // its physics steps in a tick of ours (0.05 / 0.008)

enum State { ST_READY = 0, ST_THROWING, ST_CAUGHT, ST_PULLING };
static State _st = ST_READY;
static BOOL _bReturning = FALSE;
static FLOAT3D _vHook(0, 0, 0), _vHookPrev(0, 0, 0), _vDir(0, 0, -1);   // m
static FLOAT _fCooldown = 0.0f, _fReturnDist = 25.0f;
static ULONG _ulCaught = 0;
static FLOAT3D _vCaughtOff(0, 0, 0);
static BOOL _bLight = FALSE;
static BOOL _bKeyOld = FALSE, _bKeyFrame = FALSE, _bPressFrame = FALSE, _bJumpOld = FALSE;
static ULONG _ctThrows = 0, _ctCaught = 0, _ctPulls = 0, _ctLightPulls = 0, _ctThere = 0, _ctJumpOffs = 0, _ctWalls = 0;
static CTString _strLast = "none";
// its arm shown: from the throw till its Catch's CatchOver (0.8 s into it, the hook back)
static FLOAT _tmCatch = -1000.0f;
// what it carries (its caughtGrenade): a core or a rocket of his, held where the hook is; blown up where the hook
// stops; back in the hand - a rocket blown up at him (its fup), a core let go at his velocity
static ULONG _ulCore = 0, _ulRocket = 0, _ulBall = 0;
// its line's throw warp (HookArm.throwWarp): 1 as it's thrown, to 0 at 6.5 a second by the frames, 0 as it comes back;
// its line's inner points off the straight by it (OnRenderView) - its zigzag whipping out (the tester, 2026-11-21: "the
// whiplash's line in ULTRAKILL is smoother and follows the look, ours a straight line")
static FLOAT _fThrowWarp = 0.0f;
static DOUBLE _tmWarpWas = -1.0;
static ULONG _ctBallsCarried = 0, _ctCoinsBounced = 0;
static ULONG _ctCarried = 0, _ctCarriedBlown = 0;

static void HoldCarried(void) {
  if (_ulCore != 0 && !shotgun::HoldCore(_ulCore, _vHook)) _ulCore = 0;
  if (_ulRocket != 0 && !rockets::HoldRocket(_ulRocket, _vHook)) _ulRocket = 0;
  if (_ulBall != 0 && !cannon::HoldBall(player::Local(), _ulBall, _vHook, _vDir)) _ulBall = 0;
};

// the hook stopped on something: what it carries blown up there
static void BlowCarried(void) {
  if (_ulCore != 0) { shotgun::ExplodeCoreId(_ulCore); _ctCarriedBlown++; }
  if (_ulRocket != 0) { rockets::ExplodeRocketId(_ulRocket, blast::F_NONE); _ctCarriedBlown++; }
  // (a cannonball: let go where it is - its caughtObjects.RemoveAt)
  if (_ulBall != 0) cannon::ReleaseBall(_ulBall, FLOAT3D(0, 0, 0));
  _ulCore = _ulRocket = _ulBall = 0;
};

static FLOAT Now(void) { return _pTimer->CurrentTick(); };

static void View(CEntity *pen, FLOAT3D &vEyes, FLOATmatrix3D &m) {
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  vEyes = plView.pl_PositionVector;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
};

// the hand its line starts from: the left one (the Whiplash is V1's left arm), under the eyes, ahead
static FLOAT3D HandAt(const FLOAT3D &vEyes, const FLOATmatrix3D &m) {
  return vEyes + (FLOAT3D(-0.5f, -0.45f, -1.2f) * U) * m;
};

// His head in water (ULTRAKILL's UnderwaterController.inWater: the camera's trigger in a Water; Sam's engine: the content
// at his head swimmable).
static BOOL HeadInWater(CEntity *pen) {
  if (!(pen->GetPhysicsFlags() & EPF_MOVABLE) || pen->GetWorld() == NULL) return FALSE;
  const CMovableEntity *pm = (const CMovableEntity *)pen;
  const CStaticArray<CContentType> &act = pen->GetWorld()->wo_actContentTypes;
  const INDEX iUp = pm->en_iUpContent;
  return iUp >= 0 && iUp < act.Count() && (act[iUp].ct_ulFlags & CTF_SWIMABLE);
};

// The world between a and b (brushes): where it is.
static BOOL Wall(CEntity *pen, const FLOAT3D &a, const FLOAT3D &b, FLOAT3D &vHit) {
  if ((b - a).Length() < 0.001f) return FALSE;
  CCastRay cr(pen, a, b);
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
  cr.cr_bPhysical = TRUE;
  pen->GetWorld()->CastRay(cr);
  if (cr.cr_penHit == NULL) return FALSE;
  vHit = cr.cr_vHit;
  return TRUE;
};

// ULTRAKILL's light enemies (its lightEnemies: Filth, Stray, Schism, Soldier, Drone, Streetcleaner - the human-sized):
// Sam's by D-039's table (Enemies.h)
static BOOL IsLight(CEntity *penE) {
  return enemies::WeightOf(penE) == enemies::W_LIGHT;
};

static CEntity *Caught(void) {
  if (_ulCaught == 0) return NULL;
  CEntity *penE = physics::FindEntity(_ulCaught);
  if (penE == NULL || !(penE->GetFlags() & ENF_ALIVE)) return NULL;
  return penE;
};

// two boxes apart (m; 0 touching)
static FLOAT Gap(const FLOATaabbox3D &a, const FLOATaabbox3D &b) {
  FLOAT3D d(0, 0, 0);
  for (INDEX k = 1; k <= 3; k++) {
    if (a.Max()(k) < b.Min()(k)) d(k) = b.Min()(k) - a.Max()(k);
    else if (b.Max()(k) < a.Min()(k)) d(k) = a.Min()(k) - b.Max()(k);
  }
  return d.Length();
};

// Its StopThrow: back to the hand from where it is, 100 + half its line (25 at least) a second.
static void StopThrow(const FLOAT3D &vEyes, const char *strWhy, BOOL bDone = FALSE) {
  // (its sound: let go - the pull's and its loop on the way back; the pull done - PullDone)
  feel::Loop(feel::SND_HOOKTHROWLOOP, FALSE);
  // (its arm: Pull from its start, or its end - the pull over)
  viewmodel::PlayHook("Pull", bDone ? 1.0f : 0.0f);
  if (bDone) {
    feel::Play(feel::SND_HOOKPULLDONE);
  } else {
    feel::Play(feel::SND_HOOKPULL);
    feel::Loop(feel::SND_HOOKPULLLOOP, TRUE);
  }
  _st = ST_READY;
  _bReturning = TRUE;
  _fThrowWarp = 0.0f;
  _fReturnDist = Max((_vHook - vEyes).Length() / U, 25.0f);
  _ulCaught = 0;
  _bLight = FALSE;
  _strLast = strWhy;
};

void Cancel(void) {
  // (what it carried: let go, flung at him - its Cancel)
  if (_ulCore != 0) shotgun::ReleaseCore(_ulCore, FLOAT3D(0, 0, 0));
  if (_ulRocket != 0) rockets::ExplodeRocketId(_ulRocket, blast::F_NONE);
  // (a cannonball: flung at him - its Cancel: 100 u/s and half the way back)
  CEntity *penMe = player::Local();
  if (_ulBall != 0 && penMe != NULL) {
    FLOAT3D vTo = penMe->GetPlacement().pl_PositionVector - _vHook;
    const FLOAT fTo = vTo.Length();
    vTo.SafeNormalize();
    cannon::ReleaseBall(_ulBall, vTo * ((100.0f + fTo / U / 2.0f) * U));
  }
  _ulCore = _ulRocket = _ulBall = 0;
  _tmCatch = -1000.0f;
  viewmodel::SetHook(FALSE, FALSE);
  if (Out()) {
    feel::Loop(feel::SND_HOOKTHROWLOOP, FALSE);
    feel::Loop(feel::SND_HOOKPULLLOOP, FALSE);
  }
  _st = ST_READY;
  _bReturning = FALSE;
  _fThrowWarp = 0.0f;
  _ulCaught = 0;
  _bLight = FALSE;
};

BOOL Pulling(void) { return _st == ST_PULLING && !_bLight; };
BOOL Out(void) { return _st != ST_READY || _bReturning; };

void OnStep(CEntity *pen) {
  const FLOAT dt = _pTimer->TickQuantum;
  if (_fCooldown > 0.0f) _fCooldown = Max(_fCooldown - dt, 0.0f);
  if (!us_bWhiplash || pen == NULL || !(pen->GetFlags() & ENF_ALIVE)) {
    if (Out()) Cancel();
    _bKeyOld = _bPressFrame = FALSE;
    return;
  }
  // (the shop: put away - its FistControl.shopping)
  const BOOL bShop = shop::InZone();
  if (bShop && Out()) Cancel();
  const BOOL bKey = !bShop && (us_iTestHook > 0 || keys::Down(us_iKeyHook));
  if (us_iTestHook > 0) us_iTestHook--;
  const BOOL bPress = (bKey && !_bKeyOld) || (_bPressFrame && !bShop);
  _bKeyOld = bKey;
  _bPressFrame = FALSE;
  const BOOL bJumpKey = us_iTestHookJump > 0 || keys::Down(keys::us_iKeyJump);
  if (us_iTestHookJump > 0) us_iTestHookJump--;
  const BOOL bJump = bJumpKey && !_bJumpOld;
  _bJumpOld = bJumpKey;
  FLOAT3D vEyes;
  FLOATmatrix3D m;
  View(pen, vEyes, m);
  const FLOAT3D vAhead = FLOAT3D(0, 0, -1) * m;
  const FLOAT3D vUp = -((CMovableEntity *)pen)->en_vGravityDir;
  const FLOAT3D vHand = HandAt(vEyes, m);
  _vHookPrev = _vHook;

  // the key: pulling - let go of it; else thrown, its cooldown over (a punch's cooldown down to 0.1)
  if (bPress) {
    if (_st == ST_PULLING) {
      StopThrow(vEyes, "let go");
    } else if (_fCooldown <= 0.0f && _st == ST_READY) {
      _fCooldown = COOLDOWN;
      fist::OnHookThrown();
      // (from the view itself - its HookArm hangs on the camera; the hand only draws its line)
      _vHook = _vHookPrev = vEyes;
      _vDir = vAhead;
      _bReturning = FALSE;
      _fThrowWarp = 1.0f;
      _st = ST_THROWING;
      _ulCaught = 0;
      _bLight = FALSE;
      _ctThrows++;
      _strLast = "thrown";
      feel::Play(feel::SND_HOOKTHROW);
      viewmodel::PlayHook("Throw", 0.0f);
      feel::Loop(feel::SND_HOOKPULLLOOP, FALSE);
      feel::Loop(feel::SND_HOOKTHROWLOOP, TRUE);
    }
  }
  // coming back: to the hand 1.5 u before the eyes
  if (_st == ST_READY && _bReturning) {
    const FLOAT3D vTo = vEyes + vAhead * (1.5f * U);
    const FLOAT fStep = (100.0f + _fReturnDist / 2.0f) * U * dt;
    const FLOAT3D vD = vTo - _vHook;
    if (vD.Length() <= fStep) {
      const FLOAT3D vHookWas = _vHook;
      _vHook = vTo;
      _bReturning = FALSE;
      // (what it brought: a rocket blown up at him - its fup, a launch of 60 u/s; a core let go at his velocity, its fall
      // taken off)
      if (_ulRocket != 0) {
        // (ridden: it came up to him from below - he looks down - or he holds the jump; else blown up at him)
        FLOATaabbox3D boxMe;
        pen->GetBoundingBox(boxMe);
        FLOAT3D vFrom = vHookWas - boxMe.Center();
        BOOL bBelow = FALSE;
        if (vFrom.Length() > 0.001f) {
          vFrom.SafeNormalize();
          bBelow = (vFrom % -vUp) > CosFast(45.0f);
        }
        if (!((bBelow || bJumpKey) && rockets::RideStart(_ulRocket, pen->GetPlacement().pl_PositionVector))) {
          // (blown up at his middle - HookArm puts the rocket at his position, the body's centre; its explosion meets
          // him in the next step, he moved on: thrown at 60 u/s the way he goes - straight up only standing. Ours was
          // at his feet and half a rocket ahead along its flight: mostly up, his run cut - the tester, 2026-11-21: "the
          // pulled rocket doesn't boost forward, it explodes and slows you down"). His position: where its explosions
          // measure V1 from (blast::Middle) - its tail there, the point it blows up at (Rockets.h)
          rockets::HoldRocketTail(_ulRocket, blast::Middle(pen));
          // (HookArm: its super explosion while he's off the ground, the plain one on it - the tester, 2026-11-20: "a
          // rocket hooked in the air - a red explosion, not a yellow one"; ours was the plain one always)
          rockets::ExplodeRocketId(_ulRocket, blast::F_FUP, !usmove::Ground());
        }
        _ulRocket = 0;
      }
      if (_ulCore != 0 || _ulBall != 0) {
        FLOAT3D vV = usmove::Velocity();
        if ((vV % vUp) < 0.0f) vV -= vUp * (vV % vUp);
        if (_ulCore != 0) shotgun::ReleaseCore(_ulCore, vV);
        if (_ulBall != 0) cannon::ReleaseBall(_ulBall, vV);
        _ulCore = _ulBall = 0;
      }
      // (back in the hand: its Catch)
      feel::Loop(feel::SND_HOOKPULLLOOP, FALSE);
      feel::Play(feel::SND_HOOKCATCH);
      viewmodel::PlayHook("Catch", 0.0f);
      _tmCatch = Now();
    } else {
      _vHook += vD / vD.Length() * fStep;
      HoldCarried();
    }
  }
  // flying: let go once it's been out 0.4 s - back; else on, its physics steps one by one
  if (_st == ST_THROWING) {
    // (carrying something: back as soon as it's let go)
    if (!bKey && (_fCooldown <= 0.1f || _ulCore != 0 || _ulRocket != 0 || _ulBall != 0)) {
      StopThrow(vEyes, "let go in flight");
    } else {
      for (INDEX k = 0; k < STEPS && _st == ST_THROWING; k++) {
        const FLOAT fStep = THROW_SPEED * U * dt / STEPS;
        FLOAT3D vWallAt;
        const BOOL bWall = Wall(pen, _vHook, _vHook + _vDir * fStep, vWallAt);
        const FLOAT fLen = bWall ? (vWallAt - _vHook).Length() : fStep;
        // its sphere along the way: the line's length / 15, at most 5 u; the first enemy in it with nothing between
        const FLOAT r = Min((_vHook - vEyes).Length() / U / 15.0f, 5.0f) * U;
        CEntity *penBest = NULL;
        FLOAT fBest = 1e9f;
        FLOAT3D vBest(0, 0, 0);
        FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
          CEntity *penE = iten;
          if (penE == pen || !(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE)) continue;
          FLOATaabbox3D box;
          penE->GetBoundingBox(box);
          const FLOAT3D vC = box.Center();
          if ((vC - _vHook).Length() > fLen + r + box.Size().Length()) continue;
          const FLOAT fAlong = Clamp((vC - _vHook) % _vDir, 0.0f, fLen);
          const FLOAT3D vOn = _vHook + _vDir * fAlong;
          FLOAT3D vNear;
          for (INDEX c = 1; c <= 3; c++) vNear(c) = Clamp(vOn(c), box.Min()(c), box.Max()(c));
          if ((vNear - vOn).Length() > r || fAlong >= fBest) continue;
          FLOAT3D vW;
          if (Wall(pen, _vHook, vC, vW)) continue;
          penBest = penE;
          fBest = fAlong;
          vBest = vC;
        }
        // (one its cannonball hit already: not caught - back)
        if (penBest != NULL && _ulBall != 0 && cannon::BallHit(_ulBall, penBest->en_ulID)) {
          StopThrow(vEyes, "its cannonball hit it");
          break;
        }
        if (penBest != NULL) {
          // caught: the hook's 0.2; killed by it - on it flies (its dead not caught)
          const ULONG ulID = penBest->en_ulID;
          // (its hitter "hook": no style - its StyleCalculator has none for it)
          style::SetHitter(18);
          hitlog::From from("whiplash");
          knockback::Next kb(0.0f);
          pen->InflictDirectDamage(penBest, pen, DMT_CLOSERANGE, HOOK_DAMAGE * weapons::us_fDamageScale, vBest, _vDir);
          style::SetHitter(0);
          CEntity *penAfter = physics::FindEntity(ulID);
          if (penAfter != NULL && (penAfter->GetFlags() & ENF_ALIVE)) {
            // (a knockback it was in: over - the pull is its velocity now)
            knockback::Forget(ulID);
            _ulCaught = ulID;
            _vCaughtOff = vBest - penAfter->GetPlacement().pl_PositionVector;
            _vHook = vBest;
            _bLight = IsLight(penAfter);
            _st = ST_CAUGHT;
            _ctCaught++;
            HoldCarried();
            BlowCarried();
            _strLast.PrintF("caught %s (%u), %s, %.1f u off", penAfter->GetClass()->ec_pdecDLLClass->dec_strName, ulID,
              _bLight ? "light" : "heavy", (vBest - vEyes).Length() / U);
            US_LOG(SB_TAG " hook: %s\n", _strLast.str_String);
            feel::Loop(feel::SND_HOOKTHROWLOOP, FALSE);
            feel::Play(feel::SND_HOOKHIT);
            break;
          }
        }
        // (a core or a rocket of his in its sphere: carried - one at a time)
        if (_st == ST_THROWING && _ulCore == 0 && _ulRocket == 0 && _ulBall == 0) {
          _ulCore = shotgun::HookCore(_vHook, _vHook + _vDir * fLen, Max(r, 0.5f * U));
          if (_ulCore == 0) _ulRocket = rockets::HookRocket(_vHook, _vHook + _vDir * fLen, Max(r, 0.5f * U));
          if (_ulCore == 0 && _ulRocket == 0) _ulBall = cannon::HookBall(_vHook, _vHook + _vDir * fLen, Max(r, 0.5f * U));
          if (_ulCore != 0 || _ulRocket != 0 || _ulBall != 0) {
            _ctCarried++;
            if (_ulBall != 0) _ctBallsCarried++;
            US_LOG(SB_TAG " hook: caught %s\n", _ulCore != 0 ? "a core" : _ulRocket != 0 ? "a rocket" : "a cannonball");
          }
        }
        // (a coin in its way: put on its line and bounced - a new coin there, 25 u/s up)
        if (_st == ST_THROWING) _ctCoinsBounced += coins::HookBounce(_vHook, _vDir, fLen, Max(r, 0.5f * U), _ctThrows);
        if (bWall) {
          _vHook = vWallAt;
          _ctWalls++;
          HoldCarried();
          BlowCarried();
          particles::Spawn("BulletSpark", vWallAt, -_vDir, vUp);
          StopThrow(vEyes, "hit the wall");
        } else if ((_vHook - vHand).Length() / U > MAX_LINE) {
          StopThrow(vEyes, "out of line");
        } else {
          _vHook += _vDir * fStep;
          HoldCarried();
        }
      }
    }
  }
  // caught: on it; out of sight - over; the key let go - the pull
  if (_st == ST_CAUGHT) {
    CEntity *penE = Caught();
    FLOAT3D vW;
    if (penE == NULL) {
      StopThrow(vEyes, "its catch gone");
    } else {
      _vHook = penE->GetPlacement().pl_PositionVector + _vCaughtOff;
      if (Wall(pen, vHand, _vHook, vW)) {
        StopThrow(vEyes, "out of sight");
      } else if (!bKey) {
        _st = ST_PULLING;
        _ctPulls++;
        viewmodel::PlayHook("Pull", 0.0f);
        feel::Play(feel::SND_HOOKWOOSH);
        feel::Play(feel::SND_HOOKPULL);
        feel::Loop(feel::SND_HOOKPULLLOOP, TRUE);
        // (a light one: up at 15 u/s if he's in the air - its own off its ground)
        if (_bLight) {
          _ctLightPulls++;
          if (!usmove::Ground()) usmove::SetVelocity(vUp * (15.0f * U), FALSE);
        }
        // (pulled himself: off a rocket he rides - its ForceGroundCheck)
        if (!_bLight) rockets::EndRide();
        _strLast = _bLight ? "pulling it in" : "pulling him to it";
      }
    }
  }
  // pulling
  if (_st == ST_PULLING) {
    CEntity *penE = Caught();
    FLOATaabbox3D boxP, boxE;
    pen->GetBoundingBox(boxP);
    const FLOAT3D vMid = boxP.Center();
    FLOAT3D vW;
    if (penE == NULL) {
      StopThrow(vEyes, "its catch gone");
    } else {
      penE->GetBoundingBox(boxE);
      _vHook = penE->GetPlacement().pl_PositionVector + _vCaughtOff;
      if (Wall(pen, vMid, boxE.Center(), vW)) {
        StopThrow(vEyes, "out of sight");
      } else {
        // (his hard damage while he pulls on an enemy: 66 a second, to 50 - its HookArm: not with his head in water)
        if (!HeadInWater(pen)) damage::AddHardDamage(pen, 66.0f * dt, 50.0f);
        const FLOAT fGap = Gap(boxP, boxE);
        // there (pulled himself: or there within this tick at his speed)
        const BOOL bThere = fGap < THERE * U || (!_bLight && fGap < PULL_SPEED * U * dt);
        if (bThere) {
          _ctThere++;
          // (a light one: still on the ground; off it - popped up at 15 u/s, HookArm's arrival by its
          // GroundCheckEnemy.touchingGround: the juggle at the pull's end. Ours stopped it dead always)
          if (_bLight && (penE->GetPhysicsFlags() & EPF_MOVABLE)) {
            CMovableEntity *pm = (CMovableEntity *)penE;
            const FLOAT3D vWant = pm->en_penReference != NULL ? FLOAT3D(0, 0, 0) : vUp * (15.0f * U);
            pm->GiveImpulseTranslationAbsolute(vWant - pm->en_vCurrentTranslationAbsolute);
          }
          StopThrow(vEyes, "there", TRUE);
          // in the air: up at 15 u/s and as much as the hook was over him
          if (!usmove::Ground()) {
            const FLOAT fOver = ((_vHook - vMid) % vUp) / U;
            usmove::SetVelocity(vUp * ((15.0f + Max(fOver, 0.0f)) * U), FALSE);
          }
        } else if (_bLight) {
          // it flies at him at 60 u/s
          if (penE->GetPhysicsFlags() & EPF_MOVABLE) {
            CMovableEntity *pm = (CMovableEntity *)penE;
            FLOAT3D vWant = vMid - _vHook;
            vWant.SafeNormalize();
            vWant *= PULL_SPEED * U;
            pm->GiveImpulseTranslationAbsolute(vWant - pm->en_vCurrentTranslationAbsolute);
          }
        } else if (bJump) {
          // off it by a jump: 1 u/s up at least, no faster than 30, 15 more up off the ground (on it - a jump)
          FLOAT3D v = usmove::Velocity() / U;
          const FLOAT fUpNow = v % vUp;
          if (fUpNow < 1.0f) v += vUp * (1.0f - fUpNow);
          if (v.Length() > 30.0f) v *= 30.0f / v.Length();
          FLOAT3D vFloor;
          const FLOAT3D vFeet = pen->GetPlacement().pl_PositionVector;
          const BOOL bFloorNear = Wall(pen, vFeet + vUp * 0.05f, vFeet - vUp * (1.5f * U), vFloor);
          v += vUp * (bFloorNear ? 10.8f * 2.6f : 15.0f);
          usmove::SetVelocity(v * U, FALSE);
          _ctJumpOffs++;
          StopThrow(vEyes, "jumped off", TRUE);
        } else {
          // him to it at 60 u/s (its beingPulled)
          FLOAT3D vTo = _vHook - vMid;
          vTo.SafeNormalize();
          usmove::SetVelocity(vTo * (PULL_SPEED * U), TRUE);
        }
      }
    }
  }
  // (its arm: out, or back in the hand till its Catch is over)
  const FLOAT tmNow = Now();
  viewmodel::SetHook(Out() || (tmNow >= _tmCatch && tmNow - _tmCatch < 0.8f), Out());
};

void OnFrame(void) {
  const BOOL bKey = us_bWhiplash && keys::Down(us_iKeyHook);
  if (bKey && !_bKeyFrame && !_bKeyOld) _bPressFrame = TRUE;
  _bKeyFrame = bKey;
};

// its line (0.1 u, its wire's texture along it from fU0 to fU1) from the hand to the hook, and the hook (a little
// brighter, 0.4 u along its way)
static void Ribbon(CAnyProjection3D &apr, const FLOAT3D &a, const FLOAT3D &b, FLOAT fW, const UBYTE *aub, FLOAT fU0,
  FLOAT fU1, std::vector<float> &afPos, std::vector<float> &afUV, std::vector<UBYTE> &aubCol,
  std::vector<unsigned int> &auIdx) {
  FLOAT3D v0, v1;
  apr->PreClip(a, v0);
  apr->PreClip(b, v1);
  if (v0(3) > -0.05f && v1(3) > -0.05f) return;
  FLOAT3D vSide = (v1 - v0) * v0;
  if (vSide.Length() < 1e-6f) return;
  vSide.SafeNormalize();
  const unsigned int n = (unsigned int)(afPos.size() / 3);
  const FLOAT3D av[4] = { v0 - vSide * (fW * 0.5f), v0 + vSide * (fW * 0.5f), v1 - vSide * (fW * 0.5f),
    v1 + vSide * (fW * 0.5f) };
  const float afQUV[8] = { fU0, 0, fU0, 1, fU1, 0, fU1, 1 };
  for (INDEX k = 0; k < 4; k++) {
    afPos.push_back(av[k](1)); afPos.push_back(av[k](2)); afPos.push_back(av[k](3));
    afUV.push_back(afQUV[k * 2]); afUV.push_back(afQUV[k * 2 + 1]);
    for (INDEX c = 0; c < 4; c++) aubCol.push_back(aub[c]);
  }
  auIdx.push_back(n); auIdx.push_back(n + 2); auIdx.push_back(n + 1);
  auIdx.push_back(n + 1); auIdx.push_back(n + 2); auIdx.push_back(n + 3);
};

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (!Out() || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL ||
    !apr.IsPerspective()) return;
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT fLerp = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  const CPlacement3D &plV = apr->pr_ViewerPlacement;
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plV.pl_OrientationAngle);
  // (its start: where the arm's hand is on the screen now - HookArm.hand, the Wire Start on its hand's bone, through the
  // arm's own projection - that far ahead, through the view's: out of the hand all through the arm's clips. The owner,
  // 2026-11-21: "the rope comes out of the hand all through the animation, not out of the middle of the screen" - it was
  // a point fixed under the eyes, still the one if the arm isn't loaded)
  FLOAT3D vHand = HandAt(plV.pl_PositionVector, m);
  {
    const FLOAT fAspect = pdp->GetHeight() > 0 ? (FLOAT)pdp->GetWidth() / pdp->GetHeight() : 1.0f;
    FLOAT fX, fY, fAhead;
    if (afProj[0] != 0.0f && afProj[5] != 0.0f && viewmodel::WireStart(fAspect, fX, fY, fAhead)) {
      const FLOAT d = fAhead * U;
      const FLOAT3D vView((fX + afProj[8]) * d / afProj[0], (fY + afProj[9]) * d / afProj[5], -d);
      vHand = plV.pl_PositionVector + vView * m;
    }
  }
  const FLOAT3D vHook = Lerp(_vHookPrev, _vHook, fLerp);
  std::vector<float> afPos, afUV, afPosH, afUVH;
  std::vector<UBYTE> aubCol, aubColH;
  std::vector<unsigned int> auIdx, auIdxH;
  // (WhiplashWire: opaque, white - in the light of Sam's picture where the guns hang, as they are, D-025)
  FLOAT afLight[3];
  viewmodel::Light(afLight);
  UBYTE aubLine[4] = { 255, 255, 255, 255 };
  for (INDEX k = 0; k < 3; k++) aubLine[k] = (UBYTE)Clamp(afLight[k] * 255.0f, 0.0f, 255.0f);
  static const UBYTE aubHook[4] = { 170, 170, 180, 255 };
  // (its LineRenderer's 9 points: the hand, the hook, the 7 between at i / 9 of the way - its UpdateLineRendererPositions -
  // off it by 1/i x 3 x the throw's warp along the arm's up (the view's: it hangs on the camera), the even ones the other
  // way; the warp down by the frames' game time - none in a time stop, as its deltaTime)
  const DOUBLE tmNow = gametime::Drawn();
  if (_tmWarpWas >= 0.0 && tmNow > _tmWarpWas) _fThrowWarp = Max(_fThrowWarp - (FLOAT)(tmNow - _tmWarpWas) * 6.5f, 0.0f);
  _tmWarpWas = tmNow;
  const FLOAT3D vUp = FLOAT3D(0, 1, 0) * m;
  FLOAT3D avLine[9];
  avLine[0] = vHand;
  avLine[8] = vHook;
  for (INDEX i = 1; i < 8; i++) {
    avLine[i] = Lerp(vHand, vHook, i / 9.0f) + vUp * ((i % 2 == 0 ? -3.0f : 3.0f) / i * _fThrowWarp * U);
  }
  // (its LineRenderer: 0.1 u wide, facing the view; its texture tiled along it - a texture a unit (Tile), its
  // textureScale 1 + its length / 300 and its offset back by 10 x that - UpdateLineRendererPositions)
  FLOAT afAlong[9];
  afAlong[0] = 0.0f;
  for (INDEX i = 1; i < 9; i++) afAlong[i] = afAlong[i - 1] + (avLine[i] - avLine[i - 1]).Length() / U;
  const FLOAT fNum = afAlong[8] / 300.0f;
  for (INDEX i = 0; i < 8; i++) {
    Ribbon(aprC, avLine[i], avLine[i + 1], 0.1f * U, aubLine, afAlong[i] * (1.0f + fNum) - fNum * 10.0f,
      afAlong[i + 1] * (1.0f + fNum) - fNum * 10.0f, afPos, afUV, aubCol, auIdx);
  }
  FLOAT3D vWay = vHook - vHand;
  if (vWay.Length() > 0.01f) {
    vWay.SafeNormalize();
    Ribbon(aprC, vHook - vWay * (0.5f * U), vHook, 0.2f * U, aubHook, 0.0f, 1.0f, afPosH, afUVH, aubColH, auIdxH);
  }
  if (auIdx.empty() && auIdxH.empty()) return;
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  if (!auIdx.empty()) {
    vmdraw::DrawWorld(afProj, afRange, viewmodel::WireTexture(), &afPos[0], &afUV[0], &aubCol[0],
      (int)afPos.size() / 3, &auIdx[0], (int)auIdx.size(), 0);
  }
  if (!auIdxH.empty()) {
    vmdraw::DrawWorld(afProj, afRange, 0, &afPosH[0], &afUVH[0], &aubColH[0], (int)afPosH.size() / 3, &auIdxH[0],
      (int)auIdxH.size(), 0);
  }
  vmdraw::End();
};

void Reset(void) {
  Cancel();
  _fCooldown = 0.0f;
  _bKeyOld = _bKeyFrame = _bPressFrame = _bJumpOld = FALSE;
};

CTString Status(void) {
  static const char *const astrState[4] = { "ready", "thrown", "caught", "pulling" };
  return CTString(0, "hook %s: %s%s, cooldown %.2f; %u throws, %u caught, %u pulls (%u light), %u there, %u jumped off, "
    "%u walls, %u carried (%u blown up), %u cannonballs, %u coins bounced; last: %s", us_bWhiplash ? "on" : "off", astrState[_st],
    _bReturning ? " (coming back)" : "", _fCooldown,
    _ctThrows, _ctCaught, _ctPulls, _ctLightPulls, _ctThere, _ctJumpOffs, _ctWalls, _ctCarried, _ctCarriedBlown,
    _ctBallsCarried, _ctCoinsBounced, _strLast.str_String);
};

}; // namespace

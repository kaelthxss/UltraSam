/* UltraSam - the Sharpshooter. See Sharp.h; MECHANICS 3.1c tells the why of each part. */
#include "StdH.h"
#include "Sweep.h"
#include "Aim.h"
#include "HitLog.h"
#include "Sharp.h"
#include "DualWield.h"
#include "UsWeapons.h"
#include "GunRules.h"
#include "Viewmodel.h"
#include "Beams.h"
#include "Feel.h"
#include "TimeStop.h"
#include "Style.h"
#include "Crit.h"
#include "Coins.h"
#include "Cannon.h"
#include "Rockets.h"
#include "Shotgun.h"
#include "Fist.h"
#include "Blast.h"
#include "UsMove.h"
#include "Movement.h"
#include "SBridge.h"
#include "Physics.h"
#include "Particles.h"
#include "SBridge.h"

#include <vector>

namespace sharp {

INDEX us_bSharp = TRUE;

static const FLOAT U = 1.9f / 2.9f;       // m in a unit (D-013)
static const FLOAT RANGE = 1000.0f * U;   // m: as the revolver's beam (RevolverBeam's 1000 u)
static const FLOAT BEAM_R = 0.6f;          // u: its sphere - a piercing beam's (RevolverBeam.Shoot; D-074)
// (code: WeaponCharges.rev2charge - its most 300, a shot 100, back 15 a second; the alternative's back 35 a second -
// its rev2alt, set by the Sharpshooter drawn last, Revolver.OnEnable)
static const FLOAT RESERVE_MAX = 300.0f, RESERVE_SHOT = 100.0f, RESERVE_BACK = 15.0f, RESERVE_BACK_ALT = 35.0f;
static const FLOAT CHARGE_RATE = 75.0f;   // a second: its pierceShotCharge up (held) and down (let go) - Revolver, variant 2
static const FLOAT CHARGE_SHOOTS = 25.0f; // a charge it fires at (and each 25 a ricochet, 3 at most)
static const FLOAT RICOCHET_DELAY = 0.1f; // s: a ricochet's beam after its wall (RevolverBeam's)
static const FLOAT AIM_RADIUS = 5.0f;     // u: the sphere a ricochet looks for an enemy along its way with

// The alternative one (Alternative Revolver Twirl - Revolver: its charge up 750 a second, a shot of all 300 its reserve
// and only with all of it; its beam Revolver Beam Sharp Alternative - 1.25 a hit, strongAlt: no crit bonus)
static BOOL _bAlt = FALSE;
void SetAlt(BOOL bAlt) { _bAlt = bAlt; };
static FLOAT ChargeRate(void) { return _bAlt ? 750.0f : CHARGE_RATE; };
static FLOAT ShotCost(void) { return _bAlt ? RESERVE_MAX : RESERVE_SHOT; };

static FLOAT _fReserve = RESERVE_MAX;
static FLOAT _fCharge = 0.0f;
static FLOAT _fLifted = 0.0f;   // u/s the Dual Wield copies' twirl has lifted him by, all told
static BOOL _bSpinning = FALSE, _bRecovery = FALSE, _bAltWas = FALSE;
static FLOAT _fLevel = 0.0f, _fAngle = 0.0f;
static BOOL _bClipOn = FALSE;          // its Twirl clip on the gun
static FLOAT _tmLast = -1.0f;

// a ricochet to come: from where the beam met a wall, its new way, the ricochets after it, its hits on one enemy, the
// alternative's or not
struct Pending { FLOAT tmAt; FLOAT3D vFrom, vDir; INDEX ctLeft, iPerTarget; BOOL bAlt; };
static std::vector<Pending> _apnd;

static ULONG _ctShots = 0, _ctRicochets = 0, _ctHits = 0, _ctAimed = 0;
static CTString _strLast = "none";

static FLOAT Now(void) { return _pTimer->CurrentTick(); };

static BOOL IsMonster(CEntity *pen) {
  return pen != NULL && (pen->GetFlags() & ENF_ALIVE) && UsBody(pen)
    && UsEnemy(pen);
};

static BOOL Clear(CWorld *pwo, const FLOAT3D &v0, const FLOAT3D &v1) {
  CCastRay cr(sweep::CastFrom(v0), v0, v1);   // (from the sectors it starts in, not the player's - Sweep.h)
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
  cr.cr_bPhysical = TRUE;
  pwo->CastRay(cr);
  return cr.cr_penHit == NULL;
};

// One stretch of the sharp beam: from vFrom along vDir (penFrom: where it starts - the player, or none away from him)
// to the first wall (or fReach, m, if asked) - every monster on the way hit iPerTarget times while it lives (its
// maxHitsPerTarget); a coin (unless bCoins is FALSE) or a projectile first ends it there (that one's reaction, as the
// revolver's beam). The wall it ended on: a ricochet to come, if any are left. vEnd: where it ended.
static void Stretch(CEntity *pen, CEntity *penFrom, const FLOAT3D &vFrom, const FLOAT3D &vDir, INDEX ctLeft, INDEX iPerTarget,
  BOOL bAlt, FLOAT fReach, BOOL bCoins, FLOAT3D &vEnd, CTString &strLog) {
  strLog = "";
  CWorld *pwo = pen->GetWorld();
  const FLOAT fRange = fReach > 0.0f ? fReach : RANGE;
  // the wall: the world alone
  CCastRay crW(penFrom, vFrom, vFrom + vDir * fRange);
  crW.cr_ttHitModels = CCastRay::TT_NONE;
  crW.cr_bHitTranslucentPortals = FALSE;
  pwo->CastRay(crW);
  FLOAT fWall = crW.cr_penHit != NULL ? (crW.cr_vHit - vFrom) % vDir : fRange;
  // its end: a coin before the wall (its piercing beam's 0.6 u - Coins' HitTest) takes it on
  FLOAT fLimit = fWall;
  INDEX iCoin = -1;
  {
    FLOAT f;
    const INDEX i = bCoins ? coins::HitTest(vFrom, vDir, fLimit, f, 0.6f) : -1;
    if (i >= 0 && f < fLimit) { fLimit = f; iCoin = i; }
  }
  // (the explosives before it - a cannonball, a rocket, a core, nearest first: each blown up as a beam does it - its
  // flash, the core's super, the rocket's big - and on through: its hitAmount 999 never spent, PiercingShotCheck on
  // their spheres tagged Breakable; ours ended at the first)
  INDEX ctBlown = 0;
  for (INDEX k = 0; k < 8; k++) {
    FLOAT fNear = fLimit, f;
    INDEX iKind = 0, iWhich = -1;
    INDEX i = cannon::BeamHit(vFrom, vDir, fNear, f, 0.6f);
    if (i >= 0 && f < fNear) { fNear = f; iKind = 1; iWhich = i; }
    i = rockets::BeamHit(vFrom, vDir, fNear, f, BEAM_R);
    if (i >= 0 && f < fNear) { fNear = f; iKind = 2; iWhich = i; }
    i = shotgun::CoreBeamHit(vFrom, vDir, fNear, f, 0.6f);
    if (i >= 0 && f < fNear) { fNear = f; iKind = 3; iWhich = i; }
    if (iKind == 0) break;
    if (iKind == 1) cannon::Explode(pen, iWhich);
    else if (iKind == 2) rockets::ShotByBeam(iWhich);
    else shotgun::ExplodeCore(iWhich, TRUE);
    ctBlown++;
  }
  // (its canHitProjectiles - the Sharpshooter's beams alone: what's thrown on its way is destroyed - the first its super
  // explosion there and the parry's flash, each after its 0.05 s stop; ours went through them)
  INDEX ctThrown = 0;
  {
    const ULONG ulMe = pen->en_ulID;
    FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
      CEntity *penP = iten;
      if (!fist::IsThrown(penP) || fist::Launcher(penP->en_ulID) == ulMe) continue;
      FLOATaabbox3D box;
      penP->GetBoundingBox(box);
      const FLOAT3D vC = box.Center();
      const FLOAT fAlong = (vC - vFrom) % vDir;
      if (fAlong < 0.0f || fAlong > fLimit) continue;
      if ((vC - (vFrom + vDir * fAlong)).Length() > 0.6f * U + box.Size().Length() * 0.5f) continue;
      if (ctThrown == 0) {
        fist::ParryFlash(FALSE);
        blast::Start(vC, blast::SUPER);
      } else {
        timestop::HitStop(0.05f);
        particles::Spawn("SuperLaserHitParticle", vC, vDir, FLOAT3D(0, 1, 0));
      }
      penP->Destroy();
      ctThrown++;
    }
  }
  // the monsters before that: each once (its head - a head collider sticking out of its box, or its box through its crit
  // point - x2 as the revolver's)
  ULONG aulHit[32];
  INDEX iBeam = -1;   // its hits' queue (weapons' NewBeam), made at its first live one
  INDEX ct = 0, ctLive = 0, ctDead = 0;
  FLOAT3D vCur = vFrom;
  CEntity *penCur = penFrom;
  while (ct < 32) {
    CCastRay cr(penCur, vCur, vFrom + vDir * fLimit);
    cr.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
    cr.cr_bHitTranslucentPortals = FALSE;
    sweep::Cast(pwo, cr);
    const FLOAT fCur = (vCur - vFrom) % vDir;
    // (its thickness, 0.6 u - an enemy or a corpse within it of the line before what the thin line met: D-074)
    CEntity *penRay = cr.cr_penHit;
    FLOAT3D vRay = cr.cr_vHit;
    {
      FLOAT3D vT;
      FLOAT fT;
      CEntity *penThick = weapons::BeamThick(pwo, penCur, vCur, vDir, cr.cr_penHit != NULL ? cr.cr_fHitDistance :
        fLimit - fCur, BEAM_R * U, vT, fT);
      if (penThick != NULL) {
        penRay = penThick;
        vRay = vT;
      }
    }
    FLOAT fTo = penRay != NULL ? (vRay - vFrom) % vDir : fLimit;
    FLOAT fHead;
    FLOAT3D vHead;
    CEntity *penT = crit::HeadAlong(pwo, vCur, vDir, fTo - fCur, aulHit, ct, fHead, vHead, BEAM_R * U);
    BOOL bHead = penT != NULL;
    FLOAT3D vHit = vHead;
    if (penT == NULL) {
      // (a dead one: gone through - its PiercingShotCheck on one already dead spends nothing; ours stopped at it)
      if (penRay != NULL && fTo < fLimit && !(penRay->GetFlags() & ENF_ALIVE) &&
        penRay->GetRenderType() == CEntity::RT_MODEL && IsDerivedFromClass(penRay, "Enemy Base") && ++ctDead < 32) {
        penCur = penRay;
        vCur = vRay + vDir * 0.01f;
        continue;
      }
      if (penRay == NULL || !IsMonster(penRay) || fTo >= fLimit) break;
      penT = penRay;
      vHit = vRay;
      FLOATaabbox3D box;
      penT->GetBoundingBox(box);
      FLOAT3D vCrit;
      FLOAT fRadius;
      crit::Point(penT, vCrit, fRadius);
      bHead = gunrules::Through(vFrom, vDir, fTo + box.Size().Length(), vCrit, fRadius + BEAM_R * U);
    }
    BOOL bSeen = FALSE;
    for (INDEX k = 0; k < ct; k++) bSeen = bSeen || aulHit[k] == penT->en_ulID;
    aulHit[ct++] = penT->en_ulID;
    if (!bSeen) {
      const BOOL bLive = (penT->GetFlags() & ENF_ALIVE) != 0;
      const gunrules::Fire &fi = bAlt ? gunrules::REVOLVER_ALT : gunrules::REVOLVER;
      particles::Spawn("SuperLaserHitParticle", vHit, vDir, FLOAT3D(0, 1, 0));
      const FLOAT fBefore = bLive ? ((CLiveEntity *)penT)->en_fHealth : 0.0f;
      // (him again while he lives, its maxHitsPerTarget times - one a tick with its stop, as ULTRAKILL's PiercingShotCheck:
      // weapons' FlushHits; each hit the revolver's headshot combo - no RICOSHOT off a wall: only a coin gives that, its
      // RicoshotPointsCheck; ours gave a ricochet's hits 50 each)
      if (bLive) {
        if (iBeam < 0) iBeam = weapons::NewBeam();
        // (its knockback: a charged beam's 10000 - the Sharpshooter's own prefab not read: taken as the Piercer's)
        hitlog::From from(hitlog::Current("sharpshooter beam"));
        weapons::QueueHits(iBeam, penT, Max(iPerTarget, (INDEX)1), fi.fDamage * (bHead ? fi.fHeadMul : 1.0f), vHit, vDir,
          bHead, FALSE, weapons::InHand(), 10000.0f);
        ctLive++;
      }
      strLog += CTString(0, "%s%s (%u) %s x%d, health %.2f", strLog == "" ? "" : "; ",
        penT->GetClass()->ec_pdecDLLClass->dec_strName, penT->en_ulID, bHead ? "HEAD" : "body", Max(iPerTarget, (INDEX)1),
        fBefore);
      _ctHits += Max(iPerTarget, (INDEX)1);
    }
    // on through it
    penCur = penT;
    vCur = vHit + vDir * 0.01f;
  }
  if (ctBlown > 0) strLog += CTString(0, "%s%d explosives blown up", strLog == "" ? "" : "; ", ctBlown);
  if (ctThrown > 0) strLog += CTString(0, "%s%d thrown things destroyed", strLog == "" ? "" : "; ", ctThrown);
  vEnd = vFrom + vDir * fLimit;
  if (iCoin >= 0) {
    // (its hits first, then the coin: a copy of the beam on from it - its ricochets left, its hits on one: RevolverBeam's
    // coin, Coin.ReflectRevolver's altBeam; ours had the coin's own plain shot)
    if (ctLive > 0) weapons::FlushHits(pen);
    if (bAlt) weapons::CoinInsta(iCoin);
    coins::ShootSharp(iCoin, vEnd, ctLeft, iPerTarget, bAlt);
    return;
  }
  // (the world met - its hits never spent: its ExecuteHits there, the headshot combo over after its hits)
  if (crW.cr_penHit != NULL) {
    if (iBeam < 0) iBeam = weapons::NewBeam();
    weapons::QueueComboOver(iBeam, weapons::InHand());
  }
  // (its hits: the first now, the rest a tick each - their sounds and stops there)
  if (iBeam >= 0) weapons::FlushHits(pen);
  if (crW.cr_penHit == NULL) return;
  // the wall: its hit, and off it by its normal (a ricochet left)
  FLOAT3D vN = -vDir;
  if (crW.cr_pbpoBrushPolygon != NULL) {
    vN = FLOAT3D(crW.cr_pbpoBrushPolygon->bpo_pbplPlane->bpl_plAbsolute);
    vN.SafeNormalize();
    if ((vN % vDir) > 0.0f) vN = -vN;
  }
  particles::Spawn("SuperLaserHitParticle", vEnd, vN, FLOAT3D(0, 1, 0));
  if (ctLeft <= 0) return;
  Pending pn;
  pn.tmAt = Now() + RICOCHET_DELAY;
  pn.vFrom = vEnd + vN * 0.05f;
  pn.vDir = vDir - vN * (2.0f * (vDir % vN));
  pn.vDir.SafeNormalize();
  pn.ctLeft = ctLeft - 1;
  // (an intentional ricochet: one more hit on one enemy, to 3 - the alternative's 4)
  pn.iPerTarget = iPerTarget < (bAlt ? 4 : 3) ? iPerTarget + 1 : iPerTarget;
  pn.bAlt = bAlt;
  _apnd.push_back(pn);
  feel::PlayAt(feel::SND_COINHIT, 1.0f, 1.0f / 0.65f);   // (its ricochet's sound: Ricochet [check by ear])
};

// The sharp beam along the view: the charge's ricochets.
// (its beam with the charge it was let go at - a Dual Wield copy's too: its sound, no charge spent, nothing of the gun's)
static BOOL _bHeld = FALSE;   // (in hand: its OnHold ticks - Away)

static void ShootCharged(CEntity *pen, FLOAT fCharge) {
  const BOOL bCopy = dualwield::CopyNow() >= 0;
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  FLOAT3D vDir;
  AnglesToDirectionVector(plView.pl_OrientationAngle, vDir);
  const INDEX ctRicochets = Min((INDEX)3, (INDEX)floorf(fCharge / CHARGE_SHOOTS));
  FLOAT3D vEnd;
  CTString strHits;
  // (its maxHitsPerTarget: 1, the alternative's 2 - its beam strongAlt: the camera shaken 0.25 as it's shot)
  if (_bAlt) feel::ShakeUk(0.25f);
  Stretch(pen, pen, plView.pl_PositionVector, vDir, ctRicochets, _bAlt ? 2 : 1, _bAlt, 0.0f, TRUE, vEnd, strHits);
  beams::Fire(pen, vEnd, beams::BEAM_SHARP);
  if (!bCopy) _fReserve = Max(_fReserve - ShotCost(), 0.0f);
  // (its superGunSound - the alternative's its own - and its twirlShotSound - 0.75, pitch 0.9..1.1; the view widened
  // by a 20th)
  feel::Play(weapons::InHandAlt() ? feel::SND_ALTREVSUPER : feel::SND_REVOLVERSUPER);
  feel::PlayAt(feel::SND_TWIRLSHOT, 1.0f, 0.9f + (rand() % 1000) * 0.0002f);
  if (!bCopy) {
    if (weapons::InHandAlt()) weapons::AltShot(2);
    feel::KickFov(1.0f / 20.0f);
    // (its Shoot(2): the ChargeShoot trigger - its controller's AnyState into Shoot3, not the plain shot's random one; its
    // cylinder turned as by any shot of the plain one)
    if (!viewmodel::PlayChargedShot()) viewmodel::PlayShot();
    _bClipOn = FALSE;
  }
  _ctShots++;
  _strLast.PrintF("sharp beam, charge %.0f, %d ricochets, to %.2f m: %s", fCharge, ctRicochets,
    (vEnd - plView.pl_PositionVector).Length(), strHits == "" ? "no monster" : strHits.str_String);
  US_LOG(SB_TAG " shot: %s\n", _strLast.str_String);
  if (!bCopy) _fCharge = 0.0f;
};

// (Dual Wield's copies' sharp beams - DualWield.h: the gun's again, at the charge it was let go at, while it's in hand)
static void EchoSharp(CEntity *pen, INDEX iCharge, INDEX iUnused) {
  if (_bHeld) ShootCharged(pen, iCharge / 100.0f);
};

static void Shoot(CEntity *pen) {
  const FLOAT fCharge = _fCharge;
  ShootCharged(pen, fCharge);
  dualwield::Echo(EchoSharp, (INDEX)(fCharge * 100.0f));
};

// The twirl's look and sound this tick (Revolver's, variant 2: its level, its spin, its loop's pitch).
// Its animator's states (Revolver Heavy - ULTRAKILL's controller, animations.bundle; the alternative's overrides its clips):
// Spinning on - from Idle into SpinPose1 (our Twirl) 0.079 s over, from its charged shot (Shoot3) at 62.5 % of it 0.047 s
// over; Spinning off - from SpinPose1 back to Idle 0.049 s over. Looked at every tick, as its animator does: ours played
// the Twirl once and held it as on - a clip over it (its shot's, a pickup's) left the arm straight, the gun spinning on
// (the owner, 2026-11-28; ULTRAKILL's own came back into the twirl at once)
static const FLOAT TWIRL_IN_IDLE = 0.0792685f, TWIRL_IN_SHOT = 0.0474254f, TWIRL_OUT = 0.0485943f, SHOT3_EXIT = 0.625f;

static void Twirl(FLOAT dt) {
  if (!_bSpinning && !_bRecovery) {
    if (viewmodel::GunClip() == "Twirl") viewmodel::Play("Idle", 0.0f, 1.0f, TWIRL_OUT);
    _bClipOn = FALSE;
    feel::Loop(feel::SND_TWIRLING, FALSE);
    viewmodel::SetTwirl(0.0f, 0.0f, FALSE);
    viewmodel::SetTwirlSprite(0.0f);
    viewmodel::SetCharge(-1.0f, 0);
    return;
  }
  const BOOL bWasBelow = _fAngle < 0.0f;
  if (_bSpinning) _fLevel = Min(3.0f, floorf(_fCharge / CHARGE_SHOOTS)) + 1.0f;
  else _fLevel = Max(_fLevel - dt * 100.0f * _fLevel, 0.1f);
  const FLOAT fRate = 1200.0f * (_fLevel / 3.0f + 0.5f);
  _fAngle += fRate * dt;
  feel::Loop(feel::SND_TWIRLING, TRUE);
  // (its animator's Spinning state - the Twirl at its TwirlSpeed, level / 3)
  const FLOAT fTwirlSpeed = Max(_fLevel / 3.0f, 0.05f);
  const CTString strClip = viewmodel::GunClip();
  if (strClip == "Idle") {
    viewmodel::Play("Twirl", 0.0f, fTwirlSpeed, TWIRL_IN_IDLE);
  } else if (strClip == "Shoot3" && viewmodel::GunClipShare() >= SHOT3_EXIT) {
    viewmodel::Play("Twirl", 0.0f, fTwirlSpeed, TWIRL_IN_SHOT);
  }
  _bClipOn = viewmodel::GunClip() == "Twirl";
  if (_bClipOn) viewmodel::SetClipSpeed(fTwirlSpeed);
  // (its ChargeEffect - Twirling, not the Piercer's loop: 0.25 + charge x 0.005, pitch 0.5 + level / 2 - over its own 0.25, 1)
  feel::Tune(feel::SND_TWIRLING, (0.25f + _fCharge * 0.005f) / 0.25f, 0.5f + _fLevel / 2.0f);
  // (its ChargeEffect's glow not grown: its Update scales it by the charge for the Piercer alone (gunVariation 0) - the
  // Sharpshooter's twirl shows its sprite and plays its sound, no blue glow at the muzzle (the owner, 2026-11-28))
  viewmodel::SetCharge(-1.0f, 0);
  // (its twirl sprite brighter with the charge: min(2, charge / 25 floored) / 3)
  viewmodel::SetTwirlSprite(Min(2.0f, floorf(_fCharge / CHARGE_SHOOTS)) / 3.0f);
  if (_bRecovery && bWasBelow && _fAngle >= 0.0f) {
    // (round once more to where it was: the twirl over)
    _fAngle = 0.0f;
    _bRecovery = FALSE;
    viewmodel::SetTwirl(0.0f, 0.0f, FALSE);
    viewmodel::SetTwirlSprite(0.0f);
    return;
  }
  while (_fAngle > 180.0f) _fAngle -= 360.0f;
  viewmodel::SetTwirl(_fAngle, _bSpinning || _bRecovery ? fRate : 0.0f, _bRecovery);
};

BOOL OnHold(CEntity *pen, CEntity *pw, BOOL bFire, BOOL bAlt, BOOL bGunReady, BOOL bReady, BOOL *pbShot) {
  *pbShot = FALSE;
  const FLOAT dt = _pTimer->TickQuantum;
  const BOOL bLetGo = _bAltWas && !bAlt;
  _bAltWas = bAlt;
  BOOL bTook = FALSE;
  _bHeld = TRUE;
  if (!us_bSharp) return FALSE;
  // (Revolver.Update: all of it under gunReady - its draw's PickUp, a shot's clip: the twirl neither starts nor winds
  // down till then, a let-go in it lost. Ours twirled from the draw's tick - D-074, "all pauses as ULTRAKILL")
  if (!bGunReady) {
    Twirl(dt);
    return bFire;
  }
  if ((bLetGo || bFire) && bReady && _fCharge >= CHARGE_SHOOTS) {
    Shoot(pen);
    *pbShot = TRUE;
    bTook = TRUE;
  } else if (bFire && bReady && !_bSpinning) {
    // (the plain shot: the caller's)
  } else if (bAlt && _fReserve >= ShotCost() - 0.001f) {
    if (!_bSpinning && !_bRecovery) _fAngle = 0.0f;
    _bSpinning = TRUE;
    _fCharge = Min(_fCharge + ChargeRate() * dt, 100.0f);
    bTook = bFire;   // (spinning: the left button waits for a charge of 25)
  } else {
    if (_bSpinning) _bRecovery = TRUE;
    _bSpinning = FALSE;
    _fCharge = Max(_fCharge - ChargeRate() * dt, 0.0f);
  }
  // (Dual Wield: each copy twirling in the air lifts him along the view's up - Revolver.LateUpdate's AddForce of 400 x
  // its twirlLevel x the frame's time as an acceleration, a physics step's 0.008 of it: 3.2 x twirlLevel u/s a second
  // a copy; three at the full level of 4 near enough hold him against the gravity's 40)
  const INDEX ctCopies = dualwield::Copies();
  if (_bSpinning && ctCopies > 0 && movement::Active() && !usmove::Ground()) {
    const FLOAT fLevel = Min(3.0f, floorf(_fCharge / 25.0f)) + 1.0f;
    const CPlacement3D plView = aim::Seen(pen, FALSE);
    FLOATmatrix3D m;
    MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
    const FLOAT3D vUp(m(1, 2), m(2, 2), m(3, 2));
    usmove::Push(vUp * (3.2f * fLevel * ctCopies * dt * U));
    _fLifted += 3.2f * fLevel * ctCopies * dt;
  }
  Twirl(dt);
  return bTook;
};

void Away(void) {
  _bHeld = FALSE;
  if (_bSpinning || _bRecovery || _bClipOn) feel::Loop(feel::SND_TWIRLING, FALSE);
  _bSpinning = _bRecovery = _bClipOn = _bAltWas = FALSE;
  _fCharge = 0.0f;
  _fAngle = 0.0f;
  viewmodel::SetTwirl(0.0f, 0.0f, FALSE);
  viewmodel::SetTwirlSprite(0.0f);
};

// A ricochet due: its RicochetAimAssist - a 5 u sphere swept along its new way: a coin not yet shot in it first, before
// any enemy (the speedrunners' ricochet into a coin; ours looked for enemies alone); else the nearest live enemy in sight
// - his head, a deliberate ricochet's off the world with the beam's crit counting, the alternative's (strongAlt) his body
// (where its sphere met him; ours took his head for both) - then its stretch.
static void Ricochet(CEntity *pen, const Pending &pn) {
  CWorld *pwo = pen->GetWorld();
  FLOAT3D vDir = pn.vDir;
  CEntity *penBest = NULL;
  FLOAT fBest = 1e9f;
  FLOAT3D vBest(0, 0, 0);
  FLOAT3D vCoin;
  const BOOL bCoin = coins::AimAssist(pen, pn.vFrom, pn.vDir, AIM_RADIUS * U, vCoin);
  if (!bCoin) {
    FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
      CEntity *penE = iten;
      if (!IsMonster(penE)) continue;
      FLOATaabbox3D box;
      penE->GetBoundingBox(box);
      FLOAT3D vCrit;
      FLOAT fRadius;
      crit::Point(penE, vCrit, fRadius);
      const FLOAT3D vAim = pn.bAlt ? box.Center() : vCrit;
      const FLOAT fAlong = (vAim - pn.vFrom) % pn.vDir;
      if (fAlong <= 0.0f || fAlong >= fBest || fAlong > RANGE) continue;
      const FLOAT fOff = (box.Center() - (pn.vFrom + pn.vDir * ((box.Center() - pn.vFrom) % pn.vDir))).Length();
      if (fOff > AIM_RADIUS * U + box.Size().Length() * 0.5f || !Clear(pwo, pn.vFrom, vAim)) continue;
      fBest = fAlong;
      penBest = penE;
      vBest = vAim;
    }
  }
  if (bCoin) {
    vDir = (vCoin - pn.vFrom).SafeNormalize();
    _ctAimed++;
  } else if (penBest != NULL) {
    vDir = (vBest - pn.vFrom).SafeNormalize();
    _ctAimed++;
  }
  FLOAT3D vEnd;
  CTString strHits;
  Stretch(pen, NULL, pn.vFrom, vDir, pn.ctLeft, pn.iPerTarget, pn.bAlt, 0.0f, TRUE, vEnd, strHits);
  beams::FireFrom(pn.vFrom, vEnd, beams::BEAM_SHARP);
  _ctRicochets++;
  _strLast.PrintF("sharp ricochet %s, to %.2f m, %d left: %s", bCoin ? "turned to a coin" : penBest != NULL ?
    CTString(0, "turned to %s (%u)", penBest->GetClass()->ec_pdecDLLClass->dec_strName, penBest->en_ulID).str_String :
    "off the wall", (vEnd - pn.vFrom).Length(), pn.ctLeft, strHits == "" ? "no monster" : strHits.str_String);
  US_LOG(SB_TAG " %s\n", _strLast.str_String);
};

void OnStep(CEntity *pen) {
  const FLOAT tmNow = Now();
  // (the time gone back - a save loaded: the ricochets from before it gone)
  if (_tmLast > tmNow + 0.001f) _apnd.clear();
  const FLOAT dt = _tmLast < 0.0f ? 0.0f : Clamp(tmNow - _tmLast, 0.0f, 0.5f);
  _tmLast = tmNow;
  _fReserve = Min(_fReserve + (_bAlt ? RESERVE_BACK_ALT : RESERVE_BACK) * dt, RESERVE_MAX);
  if (pen == NULL) return;
  for (size_t i = 0; i < _apnd.size();) {
    if (tmNow + 0.001f < _apnd[i].tmAt) {
      i++;
      continue;
    }
    const Pending pn = _apnd[i];
    _apnd.erase(_apnd.begin() + i);
    Ricochet(pen, pn);
  }
};

void BeamFrom(CEntity *pen, const FLOAT3D &vFrom, const FLOAT3D &vDir, INDEX ctLeft, INDEX iPerTarget, BOOL bAlt) {
  FLOAT3D vEnd;
  CTString strHits;
  Stretch(pen, NULL, vFrom, vDir, ctLeft, iPerTarget, bAlt, 0.0f, TRUE, vEnd, strHits);
  beams::FireFrom(vFrom, vEnd, beams::BEAM_SHARP);
  _strLast.PrintF("sharp beam on from a coin, %d on one, %d ricochets left, to %.2f m: %s", iPerTarget, ctLeft,
    (vEnd - vFrom).Length(), strHits == "" ? "no monster" : strHits.str_String);
  US_LOG(SB_TAG " %s\n", _strLast.str_String);
};

void Along(CEntity *pen, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fReach, INDEX iPerTarget, BOOL bAlt) {
  FLOAT3D vEnd;
  CTString strHits;
  Stretch(pen, NULL, vFrom, vDir, 0, iPerTarget, bAlt, fReach, FALSE, vEnd, strHits);
  if (strHits != "") US_LOG(SB_TAG " sharp beam coin to coin through: %s\n", strHits.str_String);
};

FLOAT Reserve(void) { return _fReserve; };
BOOL Twirling(void) { return _bSpinning; };

void Reset(void) {
  Away();
  _apnd.clear();
  _fReserve = RESERVE_MAX;
  _tmLast = -1.0f;
};

CTString Status(void) {
  return CTString(0, "sharpshooter %s: reserve %.0f, charge %.0f, %s; %u beams, %u ricochets (%u aimed), %u hits; last: %s; "
    "Dual Wield's copies twirling lifted him %.1f u/s all told",
    us_bSharp ? "on" : "off", _fReserve, _fCharge, _bSpinning ? "twirling" : _bRecovery ? "slowing" : "still",
    _ctShots, _ctRicochets, _ctAimed, _ctHits, _strLast.str_String, _fLifted);
};

}; // namespace

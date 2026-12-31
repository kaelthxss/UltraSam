/* UltraSam - ULTRAKILL's Jackhammer. See Hammer.h. */
#include "StdH.h"
#include "Aim.h"
#include "HitLog.h"
#include "Knockback.h"
#include "Hammer.h"
#include "UsWeapons.h"
#include "UsMove.h"
#include "Movement.h"
#include "Viewmodel.h"
#include "Feel.h"
#include "TimeStop.h"
#include "Style.h"
#include "Damage.h"
#include "Blast.h"
#include "Blood.h"
#include "Hook.h"
#include "Breakables.h"
#include "Shotgun.h"
#include "Saw.h"
#include "Fist.h"
#include "Rockets.h"
#include "Cannon.h"
#include "Coins.h"
#include "Particles.h"
#include "Sweep.h"
#include "SBridge.h"
#include "DualWield.h"

namespace hammer {

static const FLOAT U = 1.9f / 2.9f;   // m in a unit (D-013)
// its NewMovement.Launch: an impulse - x8 over the player's mass 100 (as Blast.cpp's); without it a red hammer jump
// threw him 500 u/s up, 1.2 km (the owner, 2026-10-21)
static const FLOAT LAUNCH = 8.0f / 100.0f;

static FLOAT _fSwing = 0.0f, _fCool = 0.0f, _fSpeed = 0.0f, _fStored = 0.0f, _fStoredAge = 0.0f, _fPulled = 0.0f;
static FLOAT _fTierDown = 0.0f, _fNade = 1.0f, _fYellowsLeft = 0.0f, _fBeep = 0.0f;
static FLOAT _afOverheat[3] = { 0, 0, 0 };
static INDEX _iTier = 0, _iVariant = 0, _iPumps = 0, _ctYellows = 0, _ctJumps = 0;
static BOOL _bCharging = FALSE, _bInHand = FALSE, _bTicked = FALSE, _bAltWas = FALSE, _bFireOnDraw = FALSE;
static ULONG _ctImpacts = 0, _ctHits = 0, _ctJumpsDone = 0, _ctNades = 0, _ctSaws = 0;
INDEX us_bTestHammerSaw = FALSE;
static CTString _strLast = "none";

static BOOL IsMonster(CEntity *pen) {
  return pen != NULL && UsBody(pen) && UsEnemy(pen);
};

// (its enemy: one along the view in 8 u - else the nearest within 2.5 u of the point 2.5 u ahead, in sight)
static CEntity *Target(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir, FLOAT3D &vHit, BOOL &bWorld,
  CEntity **ppenWorld = NULL) {
  bWorld = FALSE;
  const sweep::Hit h = sweep::Sphere(pen, vEyes, vEyes + vDir * (8.0f * U), 0.1f * U);
  if (h.pen != NULL && IsMonster(h.pen) && (h.pen->GetFlags() & ENF_ALIVE)) {
    vHit = h.vHit;
    return h.pen;
  }
  if (h.pen != NULL && sweep::IsWorld(h.pen)) {
    bWorld = TRUE;
    vHit = h.vHit;
    if (ppenWorld != NULL) *ppenWorld = h.pen;
  }
  const FLOAT3D vC = vEyes + vDir * (2.5f * U);
  CEntity *penBest = NULL;
  FLOAT fBest = 2.5f * U;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = &*iten;
    if (!IsMonster(penE) || !(penE->GetFlags() & ENF_ALIVE)) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    // (the box's nearest point to it)
    FLOAT3D vNear;
    for (INDEX a = 1; a <= 3; a++) vNear(a) = Clamp(vC(a), box.Min()(a), box.Max()(a));
    const FLOAT f = (vNear - vC).Length();
    if (f > fBest) continue;
    CCastRay cr(sweep::CastFrom(vEyes), vEyes, vNear);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitTranslucentPortals = FALSE;
    pen->GetWorld()->CastRay(cr);
    if (cr.cr_penHit != NULL) continue;
    fBest = f;
    penBest = penE;
    vHit = vNear;
  }
  if (penBest != NULL) bWorld = FALSE;
  return penBest;
};

// The cores and rockets an impact met (a core in its reach along the view - its HitNade: the core's beam to where the view
// meets something (1000 u on, nothing), its explosion there; no hammer jump with it. A rocket of ours the same -
// ULTRAKILL's rocket a Grenade: its GrenadeBeam). Every one in reach, nearest first, one after another as its
// ImpactRoutine goes: its hitSound, the game still 0.25 s, then its beam; then the next - the owner, 2026-10-21 "in
// ULTRAKILL you can hit them at once, ours just one"; 2026-10-23: three frozen rockets - ULTRAKILL's "ding ding ding",
// ours one sound for all and a silent film. After the last its ImpactEffects: its tier's swing and impact.
struct Nade {
  BOOL bCore;
  ULONG ulId;
  FLOAT fAlong;
};
static std::vector<Nade> _anNades;
static INDEX _iNadeAt = 0, _ctNadeCores = 0, _ctNadeRockets = 0;

static BOOL NadeThere(const Nade &n) { return n.bCore ? shotgun::CoreThere(n.ulId) : rockets::There(n.ulId); };

// (the next one still there hit: its hitSound - heard through the stop, the player's own (Feel.h) - the game still)
static BOOL NadeHit(void) {
  while (_iNadeAt < (INDEX)_anNades.size() && !NadeThere(_anNades[_iNadeAt])) _iNadeAt++;
  if (_iNadeAt >= (INDEX)_anNades.size()) return FALSE;
  feel::Play(feel::SND_HAMMERIMPACT);
  viewmodel::Play("Fire");
  timestop::TrueStop(0.25f);
  return TRUE;
};

// Its ImpactEffects' hitImpactParticle by tier - HammerHitLight, Medium, Heavy: rings growing and fading (the heavier,
// a flash of light too) at the hit, a unit back from it (none: 2.5 u ahead), turned as the camera is; ours had none (the
// owner, 2026-10-26: "on a hit there's a rings effect")
static void ImpactRings(INDEX iTier, const FLOAT3D &vAt, const FLOAT3D &vDir) {
  static const char *astr[3] = { "HammerHitLight", "HammerHitMedium", "HammerHitHeavy" };
  FLOAT3D vUp = (vDir * FLOAT3D(0, 1, 0)) * vDir;
  if (vUp.Length() < 0.01f) vUp = FLOAT3D(0, 0, -1);
  vUp.SafeNormalize();
  particles::Spawn(astr[Clamp(iTier, 0L, 2L)], vAt, vDir, vUp);
};

// The first core, rocket or cannonball on a hammered one's beam on its way (not the one it comes from). Its GrenadeBeam is
// a RevolverBeam (0.4 u, one hit): its SphereCast meets them (layer 10) before the world, and its ExecuteHits blows them
// up as any beam does - ParryFlash, a Grenade's Explode (a rocket's big, a core's super), a Cannonball's Explode - its own
// hitParticle (its explosion) there after them (HitSomething). Ours went past them to where the view met something (the
// owner, 2026-11-28: "a core shot into the sky, a frozen rocket hammered - its beam must set off the core: whatever a
// shot sets off"). iKind 0 none, 1 a cannonball (its index), 2 a rocket, 3 a core (their ids)
struct BeamMeet {
  INDEX iKind;
  ULONG ulWhich;
  FLOAT fAt;
};
static BeamMeet BeamFirst(const FLOAT3D &vFrom, const FLOAT3D &vWay, FLOAT fMax, ULONG ulSelfRocket, ULONG ulSelfCore) {
  BeamMeet m = { 0, 0, fMax };
  FLOAT fBall;
  const INDEX iBall = cannon::BeamHit(vFrom, vWay, m.fAt, fBall, -1.0f);   // (the swing's line: the ball's own sphere)
  if (iBall >= 0 && fBall < m.fAt) {
    m.iKind = 1;
    m.ulWhich = (ULONG)iBall;
    m.fAt = fBall;
  }
  std::vector<ULONG> aul;
  std::vector<FLOAT> af;
  rockets::BeamHits(vFrom, vWay, m.fAt, aul, af);
  for (size_t k = 0; k < aul.size(); k++) {
    if (aul[k] == ulSelfRocket || af[k] >= m.fAt) continue;
    m.iKind = 2;
    m.ulWhich = aul[k];
    m.fAt = af[k];
  }
  aul.clear();
  af.clear();
  shotgun::CoreBeamHits(vFrom, vWay, m.fAt, aul, af);
  for (size_t k = 0; k < aul.size(); k++) {
    if (aul[k] == ulSelfCore || af[k] >= m.fAt) continue;
    m.iKind = 3;
    m.ulWhich = aul[k];
    m.fAt = af[k];
  }
  return m;
};
static void BlowUp(CEntity *pen, const BeamMeet &m) {
  static const char *astr[4] = { "nothing", "a cannonball", "a rocket", "a core" };
  if (m.iKind == 1) cannon::Explode(pen, (INDEX)m.ulWhich, TRUE);
  else if (m.iKind == 2) rockets::ShotByBeamId(m.ulWhich, TRUE);
  else if (m.iKind == 3) shotgun::CoreShotByBeam(m.ulWhich);
  US_LOG(SB_TAG " hammer: its beam met %s %.1f m on - blown up as a beam blows it\n", astr[Clamp(m.iKind, 0L, 3L)], m.fAt);
};

// The one hit: its beam (to where the view meets something now - its HitNade)
static void NadeBeam(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir) {
  // (its Raycast's reach is endless - ours was 1000 u: on Sam's fields a far enemy wasn't met, its explosion went off in
  // the air - the owner, 2026-10-21; 20000 u)
  static const FLOAT BEAM_REACH = 20000.0f;
  const sweep::Hit h = sweep::Sphere(pen, vEyes, vEyes + vDir * (BEAM_REACH * U), 0.05f * U);
  const FLOAT3D vTo = h.pen != NULL ? h.vHit : vEyes + vDir * (1000.0f * U);
  const Nade &n = _anNades[_iNadeAt];
  // (what its beam meets first on its way there - a core, a rocket, a cannonball: blown up, its beam's own explosion at it;
  // a coin before them takes the beam its own way, as before)
  FLOAT3D vEnd = vTo;
  BeamMeet m = { 0, 0, 0.0f };
  FLOAT3D vFrom;
  // (the enemy it hits: its Grenade Beam's - from the core or the rocket towards that point, a single beam's sphere of
  // 0.4 u (RevolverBeam, Railgun, hitAmount 1 - D-074: "beams as ULTRAKILL"); ours took what the view met, from the eyes)
  CEntity *penTarget = h.pen;
  FLOAT3D vTarget = vTo;
  if (n.bCore ? shotgun::CoreAt(n.ulId, vFrom) : rockets::NoseOf(n.ulId, vFrom)) {
    const FLOAT fLen = (vTo - vFrom).Length();
    if (fLen > 0.01f) {
      const FLOAT3D vWay = (vTo - vFrom) / fLen;
      m = BeamFirst(vFrom, vWay, fLen, n.bCore ? 0UL : n.ulId, n.bCore ? n.ulId : 0UL);
      FLOAT fCoin;
      if (m.iKind != 0 && coins::HitTest(vFrom, vWay, m.fAt, fCoin, 0.4f) >= 0) m.iKind = 0;
      if (m.iKind != 0) vEnd = vFrom + vWay * m.fAt;
      // its thin line from there, then its sphere up to what that met
      CCastRay crG(sweep::CastFrom(vFrom), vFrom, vTo + vWay * (0.1f * U));
      crG.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
      crG.cr_bHitTranslucentPortals = FALSE;
      sweep::Cast(pen->GetWorld(), crG);
      penTarget = crG.cr_penHit;
      vTarget = crG.cr_vHit;
      FLOAT3D vT;
      FLOAT fT;
      CEntity *penThick = weapons::BeamThick(pen->GetWorld(), NULL, vFrom, vWay, crG.cr_penHit != NULL ?
        crG.cr_fHitDistance : fLen + 0.1f * U, 0.4f * U, vT, fT);
      if (penThick != NULL) {
        penTarget = penThick;
        vTarget = vT;
      }
    }
  }
  if (m.iKind != 0) BlowUp(pen, m);
  BOOL bCoin = FALSE;
  if (n.bCore ? shotgun::BeamCore(n.ulId, vEnd, &bCoin) : rockets::Hammered(n.ulId, vEnd, &bCoin)) {
    (n.bCore ? _ctNadeCores : _ctNadeRockets)++;
    _ctNades++;
    // (its grenadeBeam a hitscan too: 2 on the enemy it meets, before its explosion - unless a coin on its way took it,
    // or a core, a rocket, a cannonball before him)
    if (!bCoin && m.iKind == 0 && penTarget != NULL && IsMonster(penTarget) && (penTarget->GetFlags() & ENF_ALIVE)) {
      hitlog::From from("hammer on a core or rocket");
      pen->InflictDirectDamage(penTarget, pen, DMT_BULLET, 2.0f * weapons::us_fDamageScale, vTarget, vDir);
    }
  }
};

// The first tick after its stop: the one hit, its beam; the next one hit, or - none left - the impact's end.
static void NadeStep(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir) {
  NadeBeam(pen, vEyes, vDir);
  _iNadeAt++;
  if (NadeHit()) return;
  _anNades.clear();
  _strLast.PrintF("%d cores, %d rockets hit: their beams, one after another", _ctNadeCores, _ctNadeRockets);
  viewmodel::Play(_iTier == 2 ? "FireStrongest" : _iTier == 1 ? "FireStrong" : "Fire");
  feel::Play(_iTier == 2 ? feel::SND_HAMMERHIT3 : _iTier == 1 ? feel::SND_HAMMERHIT2 : feel::SND_HAMMERHIT1);
  feel::ShakeUk(0.5f + _iTier * 0.5f);
  ImpactRings(_iTier, vEyes + vDir * (2.5f * U), vDir);
};

// Its hammer jump (its ImpactRoutine's: off the world, or off an enemy dead after its hit) - fewer each one in the air
static void HammerJump(const FLOAT3D &vDir, INDEX iTierNow, const FLOAT3D &vHit) {
  usmove::Launch(-vDir * ((100.0f * iTierNow + 300.0f) / ((_ctJumps + 3) / 3.0f) * LAUNCH * U));
  _ctJumps++;
  // (no explosion launches him for 0.5 s after it - ShotgunHammer.ImpactRoutine's explosionLaunchResistance)
  blast::LaunchResistance(0.5f);
  _ctJumpsDone++;
  particles::Spawn("ImpactDust", vHit, -vDir, FLOAT3D(0, 1, 0));
};

// The strike past the cores and rockets (its ImpactRoutine on): the enemy before it hit by its tier - its damage, its hit
// stop, the player thrown back, its style - else the world (a hammer jump), else a swing at nothing; its Pump's charge's
// explosion; its sound, shake and rings. A Dual Wield copy's (bCopy) too - its own Impact Invoked its delay on, all of it
// but its alternate cooldowns (ULTRAKILL's HitEnemy returns before them for a copy): its overheat not set, the gun's
// clip its own
static void Strike(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir, INDEX iTierNow, INDEX iPumps, BOOL bCopy) {
  FLOAT3D vHit = vEyes + vDir * (2.5f * U);
  BOOL bWorld = FALSE;
  CEntity *penWorld = NULL;
  CEntity *penE = Target(pen, vEyes, vDir, vHit, bWorld, &penWorld);
  BOOL bWeak = TRUE;
  // (its tier's damage and hit stop)
  static const FLOAT afDamage[3] = { 3.0f, 6.0f, 10.0f }, afStop[3] = { 0.05f, 0.25f, 0.5f };
  if (penE != NULL) {
    // (the player thrown back - at no less than his speed before)
    bWeak = FALSE;
    const BOOL bWasDead = !UsAlive(penE);
    feel::Play(feel::SND_HAMMERIMPACT);
    timestop::HitStop(afStop[iTierNow]);
    usmove::Launch(-vDir * ((300.0f * iTierNow + 100.0f) * LAUNCH * U));
    const FLOAT3D vBack = -vDir * (_fStored * U);
    if (((CMovableEntity *)pen)->en_vCurrentTranslationAbsolute.Length() < _fStored * U) usmove::Launch(vBack);
    const BOOL bHead = damage::Zone(penE, vHit, vDir) == damage::HZ_HEAD;
    style::SetHitter(7);
    hitlog::From from(iTierNow == 2 ? "hammer heavy" : iTierNow == 1 ? "hammer medium" : "hammer light");
    knockback::Next kb(50000.0f * iTierNow + 50000.0f);
    // (its "hammerzone" 4 on a body: nothing unless he's in a parryable attack - x1.5 and parried - or it finishes him,
    // ULTRAKILL's GetHurt; ours dealt it every time)
    if (!bHead && !fist::ZoneParry(pen, penE, 4.0f * 1.5f) &&
      ((CLiveEntity *)penE)->en_fHealth - 4.0f * weapons::us_fDamageScale <= 0.0f) {
      hitlog::From fromZone("hammerzone");
      pen->InflictDirectDamage(penE, pen, DMT_CLOSERANGE, 4.0f * weapons::us_fDamageScale, vHit, vDir);
    }
    if (penE->GetFlags() & ENF_ALIVE) {
      // (its hitter "hammer": the head's gore wherever it lands - Enemy.HandleBloodSelection)
      blood::HeadGore hg;
      pen->InflictDirectDamage(penE, pen, DMT_CLOSERANGE, afDamage[iTierNow] * weapons::us_fDamageScale, vHit, vDir);
    }
    style::SetHitter(0);
    _ctHits++;
    // (killed by it - its hitEnemy.dead after it: by his health, Sam's ENF_ALIVE comes off later (UsAlive). Ours read the
    // flag: never a kill - no FULL IMPACT, HEAVY HITTER or BLUNT FORCE, 2026-12-01)
    const BOOL bKilled = !bWasDead && !UsAlive(penE);
    const INDEX iGun = weapons::InHand();
    if (bKilled) {
      if (iTierNow == 2) style::AddPoints(240, "hammerhitred", iGun);
      else if (iTierNow == 1) style::AddPoints(120, "hammerhityellow", iGun);
      else style::AddPoints(80, "hammerhitgreen", iGun);
    } else if (iTierNow == 2) {
      style::AddPoints(120, "hammerhitheavy", iGun);
    } else {
      style::AddPoints(40 * (iTierNow + 1), "hammerhit", iGun);
    }
    // (a red hit overheats it 7 s; a yellow - the third in 3 s; a copy's not: its alternate cooldowns the gun's alone. A
    // kill too - only a hit on one dead before it doesn't: DeliverDamage's dead, taken before its hit)
    if (!bWasDead && !bCopy) {
      if (iTierNow == 2) _afOverheat[_iVariant] = 7.0f;
      else if (iTierNow == 1) {
        if (_ctYellows >= 2) _afOverheat[_iVariant] = 7.0f;
        _fYellowsLeft = 3.0f;
        _ctYellows++;
      }
    }
    _strLast.PrintF("tier %d on %s%s%s", iTierNow, penE->GetClass()->ec_pdecDLLClass->dec_strName, bKilled ? " - killed" : "",
      bCopy ? " (a copy's)" : "");
    // (dead after it - killed by it or before: a hammer jump off him all the same, as off the world - its ImpactRoutine's
    // "hitEnemy.dead")
    if (!UsAlive(penE)) {
      HammerJump(vDir, iTierNow, vHit);
      _strLast += CTString(0, ", a hammer jump off it (%d in the air)", _ctJumps);
    }
  } else if (bWorld) {
    // (the world: its hammer jump)
    HammerJump(vDir, iTierNow, vHit);
    // (a wall of Sam's that breaks: its tier's damage - its Breakable.Break(damage); Breakables.h)
    breakables::Hit(pen, penWorld, vHit, vDir, afDamage[iTierNow], "hammer");
    _strLast.PrintF("a hammer jump (tier %d, %d in the air)%s", iTierNow, _ctJumps, bCopy ? " (a copy's)" : "");
  } else {
    _strLast = "a swing at nothing";
  }
  // its effects: the Pump's charge's explosion (1 a weak one, 2 twice it, 3 the super one); its clip and its sound by tier
  const FLOAT3D vFx = vHit - vDir * (1.0f * U);
  if (iPumps > 0) {
    if (iPumps == 3) blast::Start(vFx, blast::SUPER);
    else blast::Start(vFx, blast::HAMMERWEAK, iPumps == 2 ? 2.0f : 1.0f, blast::F_NOPLAYER);   // (enemies only)
  }
  const INDEX iTier = bWeak ? 0 : iTierNow;
  if (!bCopy) viewmodel::Play(iTier == 2 ? "FireStrongest" : iTier == 1 ? "FireStrong" : "Fire");
  feel::Play(iTier == 2 ? feel::SND_HAMMERHIT3 : iTier == 1 ? feel::SND_HAMMERHIT2 : feel::SND_HAMMERHIT1);
  feel::ShakeUk(0.5f + iTier * 0.5f);
  ImpactRings(iTier, penE != NULL || bWorld ? vHit - vDir * (1.0f * U) : vEyes + vDir * (2.5f * U), vDir);
};

// (a copy's strike: the hammer still in hand, its tier and pumps as the gun's were - each copy pumped with it)
static void EchoStrike(CEntity *pen, INDEX iTierPumps, INDEX iVariant) {
  if (pen == NULL || !_bInHand || iVariant != _iVariant) return;
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  FLOAT3D vDir;
  AnglesToDirectionVector(plView.pl_OrientationAngle, vDir);
  Strike(pen, plView.pl_PositionVector, vDir, iTierPumps & 15, iTierPumps >> 4, TRUE);
};

static void Impact(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir) {
  _fCool = 0.5f;
  _ctImpacts++;
  std::vector<ULONG> aulCores, aulRockets;
  std::vector<FLOAT> afCores, afRockets;
  shotgun::CoreBeamHits(vEyes, vDir, 8.0f * U, aulCores, afCores);
  rockets::BeamHits(vEyes, vDir, 8.0f * U, aulRockets, afRockets);
  _anNades.clear();
  for (size_t i = 0; i < aulCores.size() + aulRockets.size(); i++) {
    const BOOL bCore = i < aulCores.size();
    const size_t j = bCore ? i : i - aulCores.size();
    const Nade n = { bCore, bCore ? aulCores[j] : aulRockets[j], bCore ? afCores[j] : afRockets[j] };
    size_t at = _anNades.size();
    while (at > 0 && _anNades[at - 1].fAlong > n.fAlong) at--;
    _anNades.insert(_anNades.begin() + at, n);
  }
  _iNadeAt = _ctNadeCores = _ctNadeRockets = 0;
  if (NadeHit()) {
    _strLast.PrintF("%d cores and rockets met: hit one after another", (INDEX)_anNades.size());
    return;
  }
  _anNades.clear();
  // (a thrown saw on its ray, 8 u - sent on where he looks, its hit sound; the impact goes on)
  if (saw::Hammer(pen, vEyes, vDir)) {
    feel::Play(feel::SND_HAMMERIMPACT);
    _ctSaws++;
  }
  const INDEX iPumps = _iPumps;
  _iPumps = 0;
  Strike(pen, vEyes, vDir, _iTier, iPumps, FALSE);
  dualwield::Echo(EchoStrike, _iTier | (iPumps << 4), _iVariant);
};

// The Grenade's core lobbed (its ThrowNade): 2 u ahead, 0.5 below the view's up; flying 3 u/s on, 7.5 up, and the
// player's own velocity - the rocket's he rides on one (its ridingRocket ? its rb.velocity : his)
static void Lob(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir) {
  FLOAT3D vUpView = (vDir * FLOAT3D(0, 1, 0)) * vDir;
  if (vUpView.Length() < 0.01f) vUpView = FLOAT3D(0, 1, 0);
  vUpView.SafeNormalize();
  const FLOAT3D vHis = movement::Active() ? usmove::PlayerVelocity(TRUE) :
    ((CMovableEntity *)pen)->en_vCurrentTranslationAbsolute;
  shotgun::LobCore(vEyes + vDir * (2.0f * U) - vUpView * (0.5f * U), (vDir * 3.0f + FLOAT3D(0, 7.5f, 0)) * U + vHis);
  feel::Play(feel::SND_SHOTGUNTHROW);
};

// (a copy's core: its own ThrowNade, its delay on - the Grenade still in hand)
static void EchoLob(CEntity *pen, INDEX iVariant, INDEX iUnused) {
  if (pen == NULL || !_bInHand || iVariant != _iVariant) return;
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  FLOAT3D vDir;
  AnglesToDirectionVector(plView.pl_OrientationAngle, vDir);
  Lob(pen, plView.pl_PositionVector, vDir);
};

void Tick(CEntity *pen, INDEX iVariant, BOOL bFire, BOOL bAlt, const FLOAT3D &vEyes, const FLOAT3D &vDir) {
  const FLOAT dt = _pTimer->TickQuantum;
  if (!_bInHand || iVariant != _iVariant) {
    // (drawn: its pull-out - ready 0.5 s on; fire held as it's drawn waits 0.25 s. What its OnDisable zeroed is gone -
    // primaryCharge, swingCharge, tier, hammerCooldown: a swap skips its 0.5 s after an impact, and one variant's pumps
    // don't blow up on the next's impact - ours carried them (the audit's B-SW2; D-074 "all pauses as ULTRAKILL")
    _fPulled = 0.0f;
    _bFireOnDraw = bFire;
    _bCharging = FALSE;
    _fSwing = 0.0f;
    _fCool = 0.0f;
    _iTier = 0;
    _fTierDown = 0.0f;
    _iPumps = 0;
  }
  _iVariant = Clamp(iVariant, 0L, 2L);
  _bInHand = TRUE;
  _bTicked = TRUE;
  _fPulled += dt;
  const BOOL bReady = _fPulled >= 0.5f;
  const BOOL bHot = _afOverheat[_iVariant] > 0.0f;
  // (an impact's cores and rockets going on - a stop apart)
  if (!_anNades.empty()) NadeStep(pen, vEyes, vDir);
  // its speed's meter (Update): the player's speed / 60 u/s, eased 2 a second; overheated 0. His speed ULTRAKILL's
  // GetPlayerVelocity: a third of it dashing, not sliding; the rocket's he rides (ours had his body's, whole)
  const FLOAT fNow = (movement::Active() ? usmove::PlayerVelocity(FALSE) :
    ((CMovableEntity *)pen)->en_vCurrentTranslationAbsolute).Length() / U;
  _fSpeed = bHot ? 0.0f : (fNow / 60.0f > _fSpeed ? Min(_fSpeed + dt * 2.0f, Min(fNow / 60.0f, 1.0f)) :
    Max(_fSpeed - dt * 2.0f, Min(fNow / 60.0f, 1.0f)));
  // (the Whiplash pulling him: at most half - its Update; and a red tier yellow at once - UpdateMeter)
  const BOOL bPulled = hook::Pulling();
  if (bPulled) _fSpeed = Min(_fSpeed, 0.5f);
  // (its stored speed - FixedUpdate: kept unless it drops 5 u/s, for 0.5 s)
  _fStoredAge += dt;
  if (fNow >= _fStored - 5.0f || _fStoredAge > 0.5f) {
    _fStored = fNow;
    _fStoredAge = 0.0f;
  }
  // its tier (UpdateMeter): down only after 0.5 s under
  INDEX iTier = _fSpeed > 0.66f ? 2 : _fSpeed > 0.33f ? 1 : 0;
  if (bPulled && _iTier == 2) {
    iTier = 1;
  } else if (iTier < _iTier) {
    _fTierDown += dt;
    if (_fTierDown <= 0.5f) iTier = _iTier;
  } else {
    _fTierDown = 0.0f;
  }
  _iTier = iTier;
  // the swing: fire held - charging (2 a second); let go charged - the impact
  if (!_bCharging && _fCool <= 0.0f && !bHot && bFire && (!_bFireOnDraw || _fPulled >= 0.25f)) {
    _bFireOnDraw = FALSE;
    _bCharging = TRUE;
  } else if ((!bFire || (us_bTestHammerSaw && saw::InHammerReach(pen, vEyes, vDir))) && _fSwing >= 1.0f && bReady &&
      _anNades.empty()) {
    us_bTestHammerSaw = FALSE;
    _bCharging = FALSE;
    _fSwing = 0.0f;
    Impact(pen, vEyes, vDir);
  }
  if (_bCharging) _fSwing = Min(_fSwing + dt * 2.0f, 1.0f);
  _fCool = Max(_fCool - dt, 0.0f);
  viewmodel::SetShake(_fSwing / 30.0f);
  // the alternate fire: the Grenade's core, the Pump's pump - held, each as it's ready; the Saw's chainsaw (Saw.h)
  BOOL bSawing = FALSE;
  if (_iVariant == 2) {
    BOOL bThrown = FALSE;
    bSawing = saw::OnHold(pen, bAlt, bReady, &bThrown);
    if (bThrown) viewmodel::Play("SawingShot");
  } else if (bAlt && bReady && (_iVariant == 1 || _fNade >= 1.0f)) {
    if (_iVariant == 0) {
      // (0.3 s of its pull-out on; Dual Wield's copies each their own core, free)
      Lob(pen, vEyes, vDir);
      dualwield::Echo(EchoLob, _iVariant);
      _fNade = 0.0f;
      _fPulled = 0.3f;
      viewmodel::Play("NadeSpawn");
      _strLast = "its core thrown";
    } else {
      if (_iPumps < 3) _iPumps++;
      _fPulled = 0.0f;
      feel::PlayAt(feel::SND_PUMPCHARGE, 1.0f, 1.0f + _iPumps / 5.0f);
      feel::Play(feel::SND_PUMP1);
      viewmodel::Play("Pump");
      _strLast.PrintF("pumped %d", _iPumps);
    }
  }
  _bAltWas = bAlt;
  // its loops: the pull (the swing's charge x 0.6), the motor (the speed / 2, its pitch the speed), the overheat's steam
  feel::Tune(feel::SND_HAMMERPULL, _fSwing, 1.0f + _fSpeed * 0.2f);
  feel::Loop(feel::SND_HAMMERPULL, _fSwing > 0.0f);
  feel::Tune(feel::SND_HAMMERMOTOR, _fSpeed, Max(_fSpeed, 0.05f));
  feel::Loop(feel::SND_HAMMERMOTOR, _fSpeed > 0.01f);
  feel::Loop(feel::SND_HAMMERSTEAM, bHot);
  // its moving parts, as its LateUpdate moves them over its clips: the hammer pulled down by the swing's charge (0.65 u
  // at full), the meter's hand at 170 - 200 x the speed (overheated: its cooldown of 7 s), the motor spun 1500 x the
  // speed degrees a second; its idle by its animator's bools - Cooldown overheated, Sawing (the Saw's) charging
  viewmodel::SetDrive(0, -0.65f * _fSwing);
  viewmodel::SetDrive(1, 170.0f - (bHot ? _afOverheat[_iVariant] / 7.0f : _fSpeed) * 200.0f);
  viewmodel::SetDrive(2, _fSpeed * 1500.0f, TRUE);
  // (Sawing - its charging: the right button held with its saw back, its charge full - the saw away, no sawing clip.
  // Ours sawed in the air on the right button alone - the tester, 2026-11-21: "no saw on the red shotgun, the right
  // button held still plays the saw's use")
  viewmodel::SetIdle(bHot ? "IdleCooldown" : bSawing ? "IdleSawing" : "Idle");
  // its look (UpdateMeter, LateUpdate): its dial's glow by its tier - blinking (on and off each 0.05 s) while the tier
  // drops, dark overheated; its second meter round the dial - the Grenade's core (white charging, its blue full), the
  // Pump's pumps (green, yellow; at 3 red and black in turn with its warning beep, 5 a second), the Saw's (its force
  // while held - its red to (1, 0.25, 0.25); else its charge, white, its red full); its motor's swirl, the speed / 3.
  // (Ours showed the speed on a meter it hasn't, its dial lit green always - the owner, 2026-10-26: "the indicator")
  const BOOL bDialLit = !bHot && !(_fTierDown > 0.0f && fmodf(_fTierDown, 0.1f) < 0.05f);
  FLOAT fFill = 0.0f;
  UBYTE r = 255, g = 255, b = 255;
  if (_iVariant == 0) {
    fFill = _fNade;
    if (_fNade >= 1.0f) { r = 64; g = 231; b = 255; }
  } else if (_iVariant == 1) {
    fFill = _iPumps / 3.0f;
    _fBeep = Max(_fBeep - dt * 5.0f, 0.0f);
    if (_iPumps == 1) { r = 68; g = 255; b = 69; }
    else if (_iPumps == 2) { r = 255; g = 235; b = 4; }
    else if (_iPumps == 3) {
      if (_fBeep <= 0.0f) {
        _fBeep = 1.0f;
        feel::Play(feel::SND_DIAGERROR);
      }
      if (_fBeep < 0.5f) { r = g = b = 0; }
      else { r = 255; g = 0; b = 0; }
    }
  } else if (saw::Force() > 0.0f) {
    fFill = saw::Force() / 60.0f;
    r = 255; g = (UBYTE)(60.0f + 4.0f * fFill); b = g;
  } else {
    fFill = saw::Charge();
    if (fFill >= 1.0f) { r = 255; g = 60; b = 60; }
  }
  viewmodel::SetHammer(_iTier, bDialLit, fFill, r, g, b, _fSpeed / 3.0f);
};

void OnStep(CEntity *pen) {
  const FLOAT dt = _pTimer->TickQuantum;
  for (INDEX i = 0; i < 3; i++) _afOverheat[i] = Max(_afOverheat[i] - dt, 0.0f);
  if (_fNade < 1.0f) {
    _fNade = Min(_fNade + dt * 0.5f, 1.0f);
    if (_fNade >= 1.0f && _bInHand && _iVariant == 0) feel::Play(feel::SND_HAMMERNADEREADY);
  }
  if (_fYellowsLeft > 0.0f) {
    _fYellowsLeft = Max(_fYellowsLeft - dt, 0.0f);
    if (_fYellowsLeft <= 0.0f) _ctYellows = 0;
  }
  // (its hammer jumps counted till the ground)
  if (usmove::Ground()) _ctJumps = 0;
  if (!_bTicked && _bInHand) {
    _bInHand = FALSE;
    _bCharging = FALSE;
    _fSwing = 0.0f;
    _iPumps = 0;
    // (its OnDisable: the cooldown after an impact and the tier gone too)
    _fCool = 0.0f;
    _iTier = 0;
    _fTierDown = 0.0f;
    feel::Loop(feel::SND_HAMMERPULL, FALSE);
    feel::Loop(feel::SND_HAMMERMOTOR, FALSE);
    feel::Loop(feel::SND_HAMMERSTEAM, FALSE);
    viewmodel::SetShake(0.0f);
    if (_iVariant == 2) saw::Away();
    // (put away mid-impact: the one hit - its ding heard - flies all the same, its OnDisable's HitNade: the owner,
    // 2026-10-26, "in ULTRAKILL the ding means the grenade surely flies", ours dropped it; the ones not hit yet stay)
    if (pen != NULL && _iNadeAt < (INDEX)_anNades.size() && NadeThere(_anNades[_iNadeAt])) {
      const CPlacement3D plView = aim::Seen(pen, FALSE);
      FLOAT3D vDir;
      AnglesToDirectionVector(plView.pl_OrientationAngle, vDir);
      NadeBeam(pen, plView.pl_PositionVector, vDir);
      _strLast = "put away mid-impact: the one hit flies all the same";
    }
    _anNades.clear();
  }
  _bTicked = FALSE;
};

void Reset(void) {
  _fSwing = _fCool = _fSpeed = _fStored = _fStoredAge = _fPulled = _fTierDown = _fYellowsLeft = 0.0f;
  _fNade = 1.0f;
  for (INDEX i = 0; i < 3; i++) _afOverheat[i] = 0.0f;
  _iTier = _iPumps = _ctYellows = _ctJumps = 0;
  _bCharging = _bInHand = _bTicked = FALSE;
  _anNades.clear();
  feel::Loop(feel::SND_HAMMERPULL, FALSE);
  feel::Loop(feel::SND_HAMMERMOTOR, FALSE);
  feel::Loop(feel::SND_HAMMERSTEAM, FALSE);
};

ULONG Impacts(void) { return _ctImpacts; };

CTString Status(void) {
  static const char *astr[3] = { "Grenade", "Pump", "Saw" };
  return CTString(0, "hammer %s%s: swing %.2f, tier %d (speed %.2f), overheat %.1f %.1f %.1f, pumps %d, core %.2f; "
    "%u impacts, %u hits, %u hammer jumps, %u cores hit, %u saws hit; last: %s", astr[Clamp(_iVariant, 0L, 2L)], _bInHand ? " in hand" : "",
    _fSwing, _iTier, _fSpeed, _afOverheat[0], _afOverheat[1], _afOverheat[2], _iPumps, _fNade, _ctImpacts, _ctHits,
    _ctJumpsDone, _ctNades, _ctSaws, _strLast.str_String);
};

}; // namespace

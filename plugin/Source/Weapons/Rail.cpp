/* UltraSam - ULTRAKILL's railcannon. See Rail.h. */
#include "StdH.h"
#include "GameTime.h"
#include "Aim.h"
#include "HitLog.h"
#include "DualWield.h"
#include "Knockback.h"
#include "Rail.h"
#include "UsWeapons.h"
#include "Viewmodel.h"
#include "Feel.h"
#include "Style.h"
#include "Particles.h"
#include "Player.h"
#include "Physics.h"
#include "SBridge.h"
#include "Beams.h"
#include "Lights.h"
#include "UsMove.h"
#include "TimeStop.h"
#include "VmDraw.h"
#include "Tga.h"
#include "Sweep.h"
#include "Fist.h"
#include "Blast.h"
#include "Breakables.h"
#include "Rockets.h"
#include "Cannon.h"
#include "Drill.h"
#include "Coins.h"
#include "Nailgun.h"
#include "Water.h"
#include "Shotgun.h"
#include "Damage.h"
#include <vector>
#include <algorithm>
#include <stdlib.h>

namespace rail {

INDEX us_bRail = TRUE;
INDEX us_bTestRailFull = FALSE;
// (its glow's and arcs' widths x this - by eye, 2026-10-24: ULTRAKILL's 10 and 15..20 drew a white wall before the gun;
// to be looked at again beside ULTRAKILL's own)
FLOAT us_fRailLook = 0.25f;

static const FLOAT CHARGE_RATE = 0.25f;       // its charge back a second (WeaponCharges: amount x 0.25)
static const FLOAT REACH = 1000.0f;           // u: RevolverBeam's ray (num2)
static const FLOAT RAIL_RADIUS = 1.2f;        // u: a railgun's piercing sphere
static const INDEX HITS_PER_TARGET = 4;       // Railcannon Beam's maxHitsPerTarget
static const FLOAT DAMAGE = 2.0f;             // ...its damage (x us_fDamageScale)
static const FLOAT HIT_STOP = 0.025f;         // s: each hit's (its 0.05 HitStop and 0.025 s on: 0.075 with the tick's 0.05)
static const FLOAT ZOOM = 0.5f;               // its alternate fire: the FOV to half (CameraController.Zoom(defaultFov / 2))
static const FLOAT ZOOM_RATE = 300.0f;        // degrees a second (its MoveTowards)

static FLOAT _fCharge = 5.0f;                 // its raicharge (one for all three; full at the start)
static BOOL _bReadyPlayed = TRUE;             // its railChargePlayed
static INDEX _iHeld = -1;                     // the variant in hand (-1: none)
static FLOAT _fPitch = 2.0f;                  // the Malicious' full loop's pitch (rising to 2 at 4 a second)
static BOOL _bFireWas = FALSE;
static FLOAT _fZoom = 1.0f;
static INDEX _iPipsLit = 5;                   // its pips' clicks: the levels reached in hand
static ULONG _ctShots = 0, _ctHits = 0, _ctKills = 0;
static CTString _strLast = "none";

// the hits going on: an enemy at a time, nearest first - a hit a tick
// (an enemy on the beam taking its hits - or, pfnAfter set, what's behind them, its turn after theirs: a coin)
struct Target { ULONG ulID; INDEX ctLeft; FLOAT3D vAt; FLOAT fHealth0; FLOAT fDamage; FLOAT3D vDir;
  void (*pfnAfter)(INDEX iArg, const FLOAT3D &vAt); INDEX iArg; };
static std::vector<Target> _atg;
static ULONG _ulPlayer = 0;

static FLOAT U(void) { return usmove::_settings.fUnit; };

// --- its beam's look past its core (Beams): its child lines as ribbons in the world, facing the view
struct Look {
  FLOAT3D vStart, vEnd;
  DOUBLE tmStart, tmNext;   // fired; its arcs' next change (every 0.05 s) - as drawn (gametime::Drawn)
  FLOAT fArcWidth;          // u (15..20)
  INDEX iSlice;             // its arcs' picture (one of T_ElectricArcs' 10)
  FLOAT fC0, fC1;           // its arcs' colours at each end: along the gradient white -> 0, 0.835, 1
  BOOL bMalice;             // the Malicious' (its one child line: Charge2, 3 u, white)
};
static std::vector<Look> _alk;
static ULONG _ctLookDrawn = 0;
enum { T_ARCS0 = 0, T_GLOW = 10, T_CHARGE = 11, T_COUNT = 12 };
struct Pic { BOOL bTried, bOk; INDEX w, h; std::vector<UBYTE> aub; unsigned int uGL; unsigned long ulGen; };
static Pic _apic[T_COUNT];

static unsigned int PicGL(INDEX i) {
  Pic &p = _apic[i];
  if (!p.bTried) {
    p.bTried = TRUE;
    const CTString strName = i == T_GLOW ? CTString("LineGlow16") : i == T_CHARGE ? CTString("Charge2") :
      CTString(0, "Arcs_%02d", i - T_ARCS0);
    p.bOk = tga::Read(_fnmApplicationPath + CTString("Mods\\UltraSam\\Beams\\") + strName + ".tga", p.w, p.h, p.aub);
    p.uGL = 0;
    p.ulGen = 0;
  }
  if (!p.bOk) return 0;
  if (p.uGL == 0 || p.ulGen != vmdraw::Generation()) {
    p.uGL = vmdraw::MakeTexture(p.w, p.h, &p.aub[0], true);   // (its pixels sharp, as ULTRAKILL draws them)
    p.ulGen = vmdraw::Generation();
  }
  return p.uGL;
};

static FLOAT Rnd(void) { return rand() / (FLOAT)RAND_MAX; };

// Where its beam starts: the railcannon's Shootpoint, before the eyes (ULTRAKILL's camera: the probe, 2026-10-21)
static FLOAT3D Muzzle(CEntity *pen) {
  const CPlacement3D plView = aim::Seen(pen, TRUE);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  // (a Dual Wield copy's: its own - DualWield.h)
  return plView.pl_PositionVector + FLOAT3D(dualwield::Right(0.6047f), -0.7293f, -1.7236f) * U() * m;
};

FLOAT Charge(void) { return _fCharge; };

static feel::Sound FullSound(INDEX iVariant) {
  return iVariant == V_SCREW ? feel::SND_RAILFULLHARPOON : iVariant == V_MALICE ? feel::SND_RAILFULLMALICE : feel::SND_RAILFULL;
};

static void LoopsOff(void) {
  feel::Loop(feel::SND_RAILFULL, FALSE);
  feel::Loop(feel::SND_RAILFULLHARPOON, FALSE);
  feel::Loop(feel::SND_RAILFULLMALICE, FALSE);
};

void Away(BOOL bFireHeld) {
  if (_iHeld >= 0) {
    LoopsOff();
    viewmodel::SetShake(0.0f);
  }
  _iHeld = -1;
  // (the fire held through the swap: no press once it's drawn - ours fired a full one at once; the audit, 2026-12-01)
  _bFireWas = bFireHeld;
  if (_fZoom != 1.0f) {
    _fZoom = 1.0f;
    feel::SetZoom(1.0f);
    viewmodel::SetZoom(1.0f);
  }
};

static BOOL IsMonster(CEntity *pen) {
  return pen != NULL && (pen->GetFlags() & ENF_ALIVE) && UsBody(pen) &&
    UsEnemy(pen);
};

static void CheckWater(CEntity *pen, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fEnd);

// The Electric's beam (Railcannon Beam - RevolverBeam's PiercingShotOrder): the first wall along the view, every enemy
// within its sphere on the way, nearest first - their hits queued (a hit a tick, OnStep). A coin on the way: the enemies
// before it hit, the coin sends the beam on (Coins.h) - the beam ends there. bFromCoin: going on from one - from vEyes
// (the coin), its damage + fBonus, no coin of its own.
static void ShotCoinLater(INDEX iCoin, const FLOAT3D &vAt) {
  coins::ShootRail(iCoin, vAt, V_ELECTRIC);
  US_LOG(SB_TAG " rail: into the coin behind them, its turn now (at %.2f)\n", _pTimer->CurrentTick());
};

void QueueAfter(void (*pfn)(INDEX iArg, const FLOAT3D &vAt), INDEX iArg, const FLOAT3D &vAt) {
  Target t = { 0, 1, vAt, 0.0f, 0.0f, FLOAT3D(0, 0, 0), pfn, iArg };
  _atg.push_back(t);
};

// (the enemies on its way queued: how many)
static INDEX ShootElectric(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir, BOOL bFromCoin = FALSE,
  FLOAT fBonus = 0.0f, FLOAT fReach = 0.0f) {
  const FLOAT u = U();
  // the world: on to the first wall (its pierceLayerMask - the level, not the enemies)
  CCastRay cr(bFromCoin ? NULL : pen, vEyes, vEyes + vDir * (REACH * u));
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitTranslucentPortals = FALSE;
  cr.cr_bPhysical = TRUE;
  pen->GetWorld()->CastRay(cr);
  FLOAT fEnd = cr.cr_penHit != NULL ? cr.cr_fHitDistance : REACH * u;
  // (coin to coin: so far only - the next coin's the end, not the wall)
  const BOOL bCut = fReach > 0.0f && fReach < fEnd;
  if (bCut) fEnd = fReach;
  // (a coin on the way: the beam to it - the enemies before it - and it goes on from there)
  FLOAT fCoin = 0.0f;
  const INDEX iCoin = bFromCoin ? -1 : coins::HitTest(vEyes, vDir, fEnd, fCoin, 1.2f);   // (its piercing beam's 1.2 u)
  if (iCoin >= 0) fEnd = fCoin;
  // (the cores, rockets and cannonballs on its way: each blown up - a core's super red explosion, a rocket's half again
  // as big, a cannonball's - and on through them: its hitAmount 999 - the RevolverBeam's Grenade, Cannonball)
  INDEX ctBoom = 0;
  for (INDEX k = 0; k < 16; k++) {
    FLOAT f = 0.0f;
    const INDEX i = shotgun::CoreBeamHit(vEyes, vDir, fEnd, f, 1.2f);   // (its piercing beam's 1.2 u)
    if (i < 0) break;
    shotgun::ExplodeCore(i, TRUE);
    ctBoom++;
  }
  for (INDEX k = 0; k < 16; k++) {
    FLOAT f = 0.0f;
    const INDEX i = rockets::BeamHit(vEyes, vDir, fEnd, f, 1.2f);   // (its piercing beam's 1.2 u)
    if (i < 0) break;
    rockets::ShotByBeam(i);
    ctBoom++;
  }
  for (INDEX k = 0; k < 16; k++) {
    FLOAT f = 0.0f;
    const INDEX i = cannon::BeamHit(vEyes, vDir, fEnd, f, 1.2f);   // (its piercing beam's 1.2 u)
    if (i < 0) break;
    cannon::Explode(pen, i);
    ctBoom++;
  }
  if (ctBoom > 0) US_LOG(SB_TAG " rail: electric beam through %d explosives - blown up\n", ctBoom);
  // its sphere along it: each enemy's box within 1.2 u of the line, how far along
  struct Found { CEntity *pen; FLOAT fAlong; FLOAT3D vAt; };
  std::vector<Found> af;
  const FLOAT fR = RAIL_RADIUS * u;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!IsMonster(penE)) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    // (the line's point nearest the box's middle, the box's point nearest that)
    const FLOAT fAlong = Clamp((box.Center() - vEyes) % vDir, 0.0f, fEnd);
    const FLOAT3D vOn = vEyes + vDir * fAlong;
    FLOAT3D vNear;
    for (INDEX k = 1; k <= 3; k++) vNear(k) = Clamp(vOn(k), box.Min()(k), box.Max()(k));
    if ((vNear - vOn).Length() > fR) continue;
    Found f = { penE, (vNear - vEyes) % vDir, vNear };
    af.push_back(f);
  }
  for (size_t i = 1; i < af.size(); i++) {
    for (size_t j = i; j > 0 && af[j].fAlong < af[j - 1].fAlong; j--) std::swap(af[j], af[j - 1]);
  }
  // (the Larva's wall batteries in its sphere: broken at once, as Sam's walls are - on through them; Breakables.h)
  breakables::BatteriesAlong(pen, vEyes, vDir, fEnd, fR, breakables::OUTRIGHT, TRUE, "electric beam");
  // (queued after any still going - a coin's beam while the shot's own goes on)
  for (size_t i = 0; i < af.size(); i++) {
    Target t = { af[i].pen->en_ulID, HITS_PER_TARGET, af[i].vAt, ((CLiveEntity *)af[i].pen)->en_fHealth, DAMAGE + fBonus,
      vDir, NULL, 0 };
    _atg.push_back(t);
  }
  // (a coin behind them: its turn after their hits - its PiercingShotCheck goes down its hitList in order, an enemy's 4
  // hits 0.025 s apart, each a HitStop of 0.05, before what's behind him. Ours had the coin at once, its ricochet 0.1 s
  // after the shot: the owner's coins thrown on as the beam went through a Werebull came long after it - in ULTRAKILL
  // they're in time, 2026-10-24. None before it: at once)
  if (iCoin >= 0 && af.empty()) {
    coins::ShootRail(iCoin, vEyes + vDir * fCoin, V_ELECTRIC);
  } else if (iCoin >= 0) {
    QueueAfter(&ShotCoinLater, iCoin, vEyes + vDir * fCoin);
  }
  CheckWater(pen, vEyes, vDir, fEnd);
  _ulPlayer = pen->en_ulID;
  // its look: from the gun to the wall; the wall's hit particle (its hitParticle there too)
  const FLOAT3D vEnd = vEyes + vDir * fEnd;
  const FLOAT3D vStart = bFromCoin ? vEyes : Muzzle(pen);
  beams::FireFrom(vStart, vEnd, beams::BEAM_RAIL);
  Look lk = { vStart, vEnd, gametime::Drawn(), -1.0, 20.0f, 0, 0.0f, 1.0f, FALSE };
  if (_alk.size() >= 4) _alk.erase(_alk.begin());
  _alk.push_back(lk);
  if (cr.cr_penHit != NULL && iCoin < 0 && !bCut) {
    FLOAT3D vN = -vDir;
    if (cr.cr_pbpoBrushPolygon != NULL) {
      vN = FLOAT3D(cr.cr_pbpoBrushPolygon->bpo_pbplPlane->bpl_plAbsolute);
      vN.SafeNormalize();
      if ((vN % vDir) > 0.0f) vN = -vN;
    }
    particles::Spawn("SuperLaserHitParticle", vEnd, vN, FLOAT3D(0, 1, 0));
    // (a wall of Sam's that breaks: its Break(damage x hitAmount 999) - at once; Breakables.h)
    breakables::Hit(pen, cr.cr_penHit, vEnd, vDir, breakables::OUTRIGHT, "electric beam");
    lights::Flash(vEnd, 0.67f, 0.97f, 1.0f, 20.0f, 20.0f, lights::F_INTENSITY, 200.0f, 0.5f);
  }
  _strLast.PrintF("electric beam%s to %.2f m, %d enemies in it%s (damage %.2f)", bFromCoin ? " from a coin" : "", fEnd,
    (INDEX)af.size(), iCoin >= 0 ? ", into a coin" : "", DAMAGE + fBonus);
  US_LOG(SB_TAG " rail: %s\n", _strLast.str_String);
  return (INDEX)af.size();
};

// The Electric's beam into water (its CheckWater - Electricity; D-074 "as ULTRAKILL"): its start in water (the camera's
// own, a coin's copy's spot) and each body of water its line goes into before the wall, once a body - from each, the
// zap through that water (EnemyIdentifier.Zap's 2, water-only: nailgun::ZapWater - every enemy in it at any distance, him
// if he's in it). The gun's beam, its Dual Wield copies' and a coin's copy alike. Ours till then: him in any water - the
// zap wherever he aimed; else the first surface of a swimmable sector a few portals on, 25 u about it.
static ULONG _ctWaterZaps = 0, _ctWaterEntries = 0;
static void CheckWater(CEntity *pen, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fEnd) {
  INDEX aiB[8];
  FLOAT afAt[8];
  const INDEX ct = water::Along(vFrom, vDir, fEnd, aiB, afAt, 8);
  for (INDEX i = 0; i < ct; i++) {
    _ctWaterEntries++;
    _ctWaterZaps += nailgun::ZapWater(pen, vFrom + vDir * afAt[i], aiB[i], 2.0f, 0, TRUE);
    US_LOG(SB_TAG " rail: into water (its body %d) at %.2f m - its zap\n", aiB[i], afAt[i]);
  }
};

// the next hit of the beam going on (its PiercingShotCheck): the first enemy left - dead, passed at once
static void HitNext(void) {
  CEntity *pen = physics::FindEntity(_ulPlayer);
  while (!_atg.empty()) {
    Target &t = _atg.front();
    if (t.pfnAfter != NULL) {
      void (*pfn)(INDEX, const FLOAT3D &) = t.pfnAfter;
      const INDEX iArg = t.iArg;
      const FLOAT3D vAt = t.vAt;
      _atg.erase(_atg.begin());
      if (pen != NULL) pfn(iArg, vAt);
      return;
    }
    CEntity *penT = physics::FindEntity(t.ulID);
    if (pen == NULL || penT == NULL || !(penT->GetFlags() & ENF_ALIVE) || ((CLiveEntity *)penT)->en_fHealth <= 0.0f ||
      t.ctLeft <= 0) {
      _atg.erase(_atg.begin());
      continue;
    }
    // (where he is now: the hit point moved with him)
    FLOATaabbox3D box;
    penT->GetBoundingBox(box);
    FLOAT3D vAt;
    for (INDEX k = 1; k <= 3; k++) vAt(k) = Clamp(t.vAt(k), box.Min()(k), box.Max()(k));
    // (its first hit on him: electricity - nails or magnets in him, his aftershock coming: Nailgun.h)
    if (t.ctLeft == HITS_PER_TARGET) nailgun::Electrify(pen, penT);
    style::SetHitter(9);
    hitlog::From from("rail beam");
    knockback::Next kb(50000.0f);
    pen->InflictDirectDamage(penT, pen, DMT_BULLET, t.fDamage * weapons::us_fDamageScale, vAt, t.vDir);
    style::SetHitter(0);
    // (a railcannon's hit: the headshot combo over - RevolverBeam.ExecuteHits, its beamType Railgun)
    style::OnRevolverHit(FALSE, FALSE, weapons::InHand());
    _ctHits++;
    t.ctLeft--;
    particles::Spawn("SuperLaserHitParticle", vAt, -t.vDir, FLOAT3D(0, 1, 0));
    lights::Flash(vAt, 0.67f, 0.97f, 1.0f, 20.0f, 20.0f, lights::F_INTENSITY, 200.0f, 0.5f);
    timestop::HitStop(HIT_STOP);
    CEntity *penAfter = physics::FindEntity(t.ulID);
    const BOOL bDead = penAfter == NULL || !(penAfter->GetFlags() & ENF_ALIVE) ||
      ((CLiveEntity *)penAfter)->en_fHealth <= 0.0f;
    if (bDead || t.ctLeft <= 0) {
      // (done with him: logged - his hits, his health before and after)
      US_LOG(SB_TAG " rail hit: %u, %d hits, health %.2f -> %.2f\n", t.ulID, HITS_PER_TARGET - t.ctLeft, t.fHealth0,
        bDead ? 0.0f : ((CLiveEntity *)penAfter)->en_fHealth);
      if (bDead) _ctKills++;
      _atg.erase(_atg.begin());
    }
    return;
  }
};

// (its sphere's way with the enemies' thrown things passed through: the Malicious' beam and the flying drill meet no
// projectile in ULTRAKILL - only the world and enemies; ours stopped at a Biomech's rocket or a lava ball - the audit,
// 2026-12-01. fDist from vFrom, as sweep::Sphere's)
static sweep::Hit SweepPastShots(CEntity *penOrigin, const FLOAT3D &vFrom, const FLOAT3D &vTo, FLOAT fR) {
  FLOAT3D vDir = vTo - vFrom;
  const FLOAT fLen = vDir.Length();
  if (fLen > 0.0001f) vDir /= fLen;
  CEntity *penFrom = penOrigin;
  FLOAT fDone = 0.0f;
  sweep::Hit h;
  for (INDEX k = 0; k < 8; k++) {
    h = sweep::Sphere(penFrom, vFrom + vDir * fDone, vTo, fR);
    if (h.pen == NULL || h.bWorld || !fist::IsThrown(h.pen)) break;
    fDone += Max(h.fDist, 0.01f);
    penFrom = h.pen;
    if (fDone >= fLen) { h.pen = NULL; return h; }
  }
  if (h.pen != NULL) h.fDist += fDone;
  return h;
};

// The Malicious' beam (Railcannon Beam Malicious - RevolverBeam's single shot: its hitAmount 1): a sphere of 0.4 u to
// the first enemy or wall - an enemy hit (2 x the scale), and its explosion where it met (Explosion Malicious
// Railcannon); into the sky nothing. One of the player's rockets or a cannonball on the way first: blown up (the rocket's
// twice as big; its explosion then the enemies' only - maliciousIgnorePlayer). A coin first: it takes the beam (no
// explosion) and sends it on. bFromCoin: going on from one - its damage + fBonus, its explosion's + round(fBonus x 20).
static void ShootMalice(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir, BOOL bFromCoin = FALSE,
  FLOAT fBonus = 0.0f) {
  const FLOAT u = U();
  const sweep::Hit h = SweepPastShots(pen, vEyes, vEyes + vDir * (REACH * u), 0.4f * u);
  FLOAT fEnd = h.pen != NULL ? h.fDist : REACH * u;
  FLOAT3D vAt = vEyes + vDir * fEnd;
  BOOL bBlast = h.pen != NULL;
  INDEX iFlags = blast::F_NONE;
  CTString strWhat = h.pen == NULL ? "the sky" : IsMonster(h.pen) ? "an enemy" : "the world";
  // (a coin before it: it takes the beam - the nearest of it and the explosives below)
  FLOAT fCoin = 0.0f;
  const INDEX iCoin = bFromCoin ? -1 : coins::HitTest(vEyes, vDir, fEnd, fCoin);
  // (a core, a rocket or a cannonball before it - the nearest)
  FLOAT fRocket = 0.0f, fBall = 0.0f, fCore = 0.0f;
  const INDEX iCore = shotgun::CoreBeamHit(vEyes, vDir, fEnd, fCore);
  const INDEX iRocket = rockets::BeamHit(vEyes, vDir, iCore >= 0 ? fCore : fEnd, fRocket);
  const INDEX iBall = cannon::BeamHit(vEyes, vDir, iRocket >= 0 ? fRocket : iCore >= 0 ? fCore : fEnd, fBall);
  // (the nearest of a coin and those - its beam's hits sorted by distance: ours took a coin first however far; the
  // audit, 2026-12-01)
  FLOAT fBoom = fEnd + 1.0f;
  if (iCore >= 0) fBoom = Min(fBoom, fCore);
  if (iRocket >= 0) fBoom = Min(fBoom, fRocket);
  if (iBall >= 0) fBoom = Min(fBoom, fBall);
  if (iCoin >= 0 && fCoin <= fBoom) {
    fEnd = fCoin;
    vAt = vEyes + vDir * fCoin;
    coins::ShootRail(iCoin, vAt, V_MALICE);
    const FLOAT3D vStart = Muzzle(pen);
    beams::FireFrom(vStart, vAt, beams::BEAM_MALICE);
    Look lk = { vStart, vAt, gametime::Drawn(), -1.0, 3.0f, 0, 0.0f, 0.0f, TRUE };
    if (_alk.size() >= 4) _alk.erase(_alk.begin());
    _alk.push_back(lk);
    _strLast.PrintF("malicious beam to %.2f m into a coin", fEnd);
    US_LOG(SB_TAG " rail: %s\n", _strLast.str_String);
    return;
  }
  if (iCore >= 0 && iRocket < 0 && iBall < 0) {
    // (its Grenade.Explode(super, size 2): a core nuke - the super explosion twice as big; its own over it)
    fEnd = fCore;
    vAt = vEyes + vDir * fCore;
    shotgun::ExplodeCore(iCore, TRUE, 2.0f, blast::F_ULTRABOOST);
    bBlast = TRUE;
    iFlags = blast::F_NOPLAYER;
    strWhat = "a core - its nuke";
  } else if (iBall >= 0) {
    fEnd = fBall;
    vAt = vEyes + vDir * fBall;
    cannon::Explode(pen, iBall);
    bBlast = TRUE;
    strWhat = "a cannonball";
  } else if (iRocket >= 0) {
    rockets::ShotByRail(iRocket, vAt);
    fEnd = (vAt - vEyes) % vDir;
    bBlast = TRUE;
    iFlags = blast::F_NOPLAYER;
    strWhat = "a rocket";
  } else if (h.pen != NULL && IsMonster(h.pen)) {
    CEntity *penT = h.pen;
    const FLOAT fBefore = ((CLiveEntity *)penT)->en_fHealth;
    style::SetHitter(9);
    hitlog::From from(hitlog::Current("malicious beam"));
    knockback::Next kb(50000.0f);
    pen->InflictDirectDamage(penT, pen, DMT_BULLET, (DAMAGE + fBonus) * weapons::us_fDamageScale, vAt, vDir);
    style::SetHitter(0);
    // (a railcannon's hit: the headshot combo over - RevolverBeam.ExecuteHits, its beamType Railgun)
    style::OnRevolverHit(FALSE, FALSE, weapons::InHand());
    _ctHits++;
    US_LOG(SB_TAG " rail hit: %u, 1 hits, health %.2f -> %.2f\n", penT->en_ulID, fBefore,
      (penT->GetFlags() & ENF_ALIVE) ? ((CLiveEntity *)penT)->en_fHealth : 0.0f);
  }
  // (its addedDamage on its explosion: + round(x 20), its enemyDamageMultiplier 1.25 - ULTRAKILL's damage / 10)
  if (bBlast) blast::Start(vAt, blast::MALICE, 1.0f, iFlags, floorf(fBonus * 20.0f + 0.5f) / 10.0f * 1.25f);
  const FLOAT3D vStart = bFromCoin ? vEyes : Muzzle(pen);
  beams::FireFrom(vStart, vAt, beams::BEAM_MALICE);
  Look lk = { vStart, vAt, gametime::Drawn(), -1.0, 3.0f, 0, 0.0f, 0.0f, TRUE };
  if (_alk.size() >= 4) _alk.erase(_alk.begin());
  _alk.push_back(lk);
  _strLast.PrintF("malicious beam%s to %.2f m into %s%s (damage %.2f)", bFromCoin ? " from a coin" : "", fEnd,
    strWhat.str_String, bBlast ? ", its explosion" : "", DAMAGE + fBonus);
  US_LOG(SB_TAG " rail: %s\n", _strLast.str_String);
};

INDEX BeamTo(CEntity *pen, const FLOAT3D &vFrom, const FLOAT3D &vTo, FLOAT fBonus) {
  if (pen == NULL) return 0;
  _ulPlayer = pen->en_ulID;
  FLOAT3D vDir = vTo - vFrom;
  const FLOAT fLen = vDir.Length();
  if (fLen < 0.01f) return 0;
  return ShootElectric(pen, vFrom, vDir / fLen, TRUE, fBonus, fLen);
};

void BeamFrom(CEntity *pen, INDEX iVariant, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fBonus) {
  if (pen == NULL) return;
  _ulPlayer = pen->en_ulID;
  if (iVariant == V_MALICE) ShootMalice(pen, vFrom, vDir, TRUE, fBonus);
  else ShootElectric(pen, vFrom, vDir, TRUE, fBonus);
};

static void Shoot(CEntity *pen, INDEX iVariant, const FLOAT3D &vEyes, const FLOAT3D &vDir) {
  // (the Screwdriver's: its drill - Drill.h - shot from the view)
  if (iVariant == V_SCREW) {
    drill::Fire(pen, vEyes, vDir);
    feel::Play(feel::SND_RAILFIRE);
  } else if (iVariant == V_MALICE) {
    ShootMalice(pen, vEyes, vDir);
    // (its fireSound, RailcannonMaliciousFire: the shutdown at pitch 3, Explosion 1 with it at 2)
    feel::Play(feel::SND_RAILMALICEFIRE);
    feel::PlayAt(feel::SND_EXPLOSION, 1.0f, 1.0f);
    feel::PlayAt(feel::SND_EXPLOSION, 1.0f, 2.0f);
  } else {
    ShootElectric(pen, vEyes, vDir);
    feel::Play(feel::SND_RAILFIRE);
  }
  // (the gun's own - not a Dual Wield copy's: its clip, the shake)
  if (dualwield::CopyNow() < 0) {
    viewmodel::Play("Fire");
    feel::ShakeUk(2.0f);
  }
  _ctShots++;
};

// (Dual Wield's copies' shots - DualWield.h: the gun's again from the view now, the same variant still in hand)
static void EchoRail(CEntity *pen, INDEX iVariant, INDEX iUnused) {
  if (_iHeld != iVariant) return;
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  FLOAT3D vDir;
  AnglesToDirectionVector(plView.pl_OrientationAngle, vDir);
  Shoot(pen, iVariant, plView.pl_PositionVector, vDir);
};

void Tick(CEntity *penPlayer, INDEX iVariant, BOOL bFire, BOOL bAlt, const FLOAT3D &vEyes, const FLOAT3D &vDir) {
  iVariant = Clamp(iVariant, (INDEX)V_ELECTRIC, (INDEX)V_MALICE);
  if (us_bTestRailFull) {
    us_bTestRailFull = FALSE;
    _fCharge = 5.0f;
  }
  // (drawn: its pips' clicks only from here on; another variant - its own full loop)
  if (_iHeld != iVariant) {
    LoopsOff();
    _iPipsLit = (INDEX)floorf(_fCharge);
    // (its OnEnable full: the Malicious' loop from pitch 0)
    _fPitch = iVariant == V_MALICE ? 0.0f : 1.0f;
  }
  _iHeld = iVariant;
  const BOOL bFull = _fCharge >= 5.0f;
  // its pips: each one's click as its level's reached (RailCannonPip: chargeLevel 1..4, pitch 1, 1.5, 2, 2.5)
  const INDEX iLit = Min((INDEX)floorf(_fCharge), (INDEX)4);
  if (iLit > _iPipsLit && iLit >= 1) feel::PlayAt(feel::SND_RAILPIPCLICK, 1.0f, 1.0f + (iLit - 1) * 0.5f);
  _iPipsLit = bFull ? 5 : iLit;
  viewmodel::SetRailCharge(_fCharge);
  if (bFull) {
    feel::Loop(FullSound(iVariant), TRUE);
    if (iVariant == V_MALICE) {
      _fPitch = Min(_fPitch + 4.0f * _pTimer->TickQuantum, 2.0f);
      feel::Tune(feel::SND_RAILFULLMALICE, 1.0f, Max(_fPitch, 0.01f) / 2.0f);
    }
    viewmodel::SetShake(0.005f);
  } else {
    LoopsOff();
    viewmodel::SetShake(0.0f);
  }
  // fire: a press, full only
  const BOOL bPress = bFire && !_bFireWas;
  _bFireWas = bFire;
  if (bPress && bFull) {
    _fCharge = 0.0f;
    _bReadyPlayed = FALSE;
    _iPipsLit = 0;
    LoopsOff();
    viewmodel::SetShake(0.0f);
    viewmodel::SetRailCharge(0.0f);
    Shoot(penPlayer, iVariant, vEyes, vDir);
    dualwield::Echo(EchoRail, iVariant);
  }
  // its alternate fire held: zoomed (the view's FOV and its gun camera's to half, at 300 degrees a second)
  const FLOAT fBase = 90.0f;
  const FLOAT fStep = ZOOM_RATE * _pTimer->TickQuantum / fBase;
  const FLOAT fTo = bAlt ? ZOOM : 1.0f;
  _fZoom = _fZoom < fTo ? Min(_fZoom + fStep, fTo) : Max(_fZoom - fStep, fTo);
  feel::SetZoom(_fZoom);
  viewmodel::SetZoom(_fZoom);
};

void OnStep(CEntity *penPlayer) {
  // its charge back, in hand or not (WeaponCharges.Charge): full the moment it's 4 - its sound
  if (_fCharge < 5.0f) {
    _fCharge = Min(_fCharge + CHARGE_RATE * _pTimer->TickQuantum, 5.0f);
    if (_fCharge >= 4.0f) {
      _fCharge = 5.0f;
      if (!_bReadyPlayed) {
        _bReadyPlayed = TRUE;
        feel::Play(feel::SND_RAILREADY);
      }
    }
  }
  if (!_atg.empty()) HitNext();
};

// a ribbon from v0 to v1 (the view's space), w0/w1 wide (m), facing the view; its u along it (0..fU), v across
static void Ribbon(std::vector<float> &afV, std::vector<float> &afUV, std::vector<UBYTE> &aubC,
  std::vector<unsigned int> &auI, const FLOAT3D &v0, const FLOAT3D &v1, FLOAT w0, FLOAT w1, FLOAT fU,
  const UBYTE *aub0, const UBYTE *aub1) {
  FLOAT3D vAlong = v1 - v0;
  if (vAlong.Length() < 1e-4f) return;
  FLOAT3D vS0 = vAlong * v0, vS1 = vAlong * v1;
  if (vS0.Length() < 1e-6f || vS1.Length() < 1e-6f) return;
  vS0.SafeNormalize();
  vS1.SafeNormalize();
  const unsigned int n = (unsigned int)(afV.size() / 3);
  const FLOAT3D av[4] = { v0 + vS0 * (w0 * 0.5f), v0 - vS0 * (w0 * 0.5f), v1 + vS1 * (w1 * 0.5f), v1 - vS1 * (w1 * 0.5f) };
  const FLOAT au[4] = { 0, 0, fU, fU }, avv[4] = { 0, 1, 0, 1 };
  for (INDEX k = 0; k < 4; k++) {
    afV.push_back(av[k](1)); afV.push_back(av[k](2)); afV.push_back(av[k](3));
    afUV.push_back(au[k]); afUV.push_back(avv[k]);
    const UBYTE *aub = k < 2 ? aub0 : aub1;
    for (INDEX c = 0; c < 4; c++) aubC.push_back(aub[c]);
  }
  auI.push_back(n); auI.push_back(n + 1); auI.push_back(n + 2);
  auI.push_back(n + 2); auI.push_back(n + 1); auI.push_back(n + 3);
};

static void GradientAt(FLOAT f, UBYTE *aub) {
  aub[0] = (UBYTE)(255.0f * (1.0f - f));
  aub[1] = (UBYTE)(255.0f * (1.0f - f) + 213.0f * f);
  aub[2] = 255;
  aub[3] = 255;
};

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (_alk.empty() || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL ||
    !apr.IsPerspective()) return;
  const DOUBLE tmNow = gametime::Drawn();
  // (there as long as its core: its width 1 thinned at us_fBeamThin a second)
  const FLOAT fLife = 1.0f / Max(beams::us_fBeamThin, 0.01f);
  for (INDEX i = (INDEX)_alk.size() - 1; i >= 0; i--) {
    if (tmNow - _alk[i].tmStart >= fLife || tmNow < _alk[i].tmStart - 1.0) _alk.erase(_alk.begin() + i);
  }
  if (_alk.empty()) return;
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT u = U();
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  for (size_t i = 0; i < _alk.size(); i++) {
    Look &lk = _alk[i];
    // (its ElectricityLine: every 0.05 s another picture, width, colours)
    if (tmNow >= lk.tmNext) {
      lk.tmNext = tmNow + 0.05;
      lk.iSlice = rand() % 10;
      lk.fArcWidth = 15.0f + Rnd() * 5.0f;
      lk.fC0 = Rnd();
      lk.fC1 = Rnd();
    }
    FLOAT3D v0, v1;
    aprC->PreClip(lk.vStart, v0);
    aprC->PreClip(lk.vEnd, v1);
    // (its far end pulled in front of the near plane - none of it behind the view)
    const FLOAT fNear = -0.05f;
    if (v0(3) > fNear && v1(3) > fNear) continue;
    if (v0(3) > fNear) v0 = v1 + (v0 - v1) * ((fNear - v1(3)) / (v0(3) - v1(3)));
    if (v1(3) > fNear) v1 = v0 + (v1 - v0) * ((fNear - v0(3)) / (v1(3) - v0(3)));
    const FLOAT fLen = (lk.vEnd - lk.vStart).Length() / u;
    // (the Malicious': its one child line - Charge2, 3 u, stretched, white)
    if (lk.bMalice) {
      std::vector<float> afV, afUV;
      std::vector<UBYTE> aubC;
      std::vector<unsigned int> auI;
      const UBYTE aubW[4] = { 255, 255, 255, 255 };
      Ribbon(afV, afUV, aubC, auI, v0, v1, 3.0f * u, 3.0f * u, 1.0f, aubW, aubW);
      if (!auI.empty()) vmdraw::DrawWorld(afProj, afRange, PicGL(T_CHARGE), &afV[0], &afUV[0], &aubC[0],
        (int)afV.size() / 3, &auI[0], (int)auI.size(), 2);
      _ctLookDrawn++;
      continue;
    }
    // its glow line: 10 u, stretched along it, white to cyan
    {
      std::vector<float> afV, afUV;
      std::vector<UBYTE> aubC;
      std::vector<unsigned int> auI;
      UBYTE aub0[4], aub1[4];
      GradientAt(0.0f, aub0);
      GradientAt(1.0f, aub1);
      Ribbon(afV, afUV, aubC, auI, v0, v1, 10.0f * u * us_fRailLook, 10.0f * u * us_fRailLook, 1.0f, aub0, aub1);
      if (!auI.empty()) vmdraw::DrawWorld(afProj, afRange, PicGL(T_GLOW), &afV[0], &afUV[0], &aubC[0],
        (int)afV.size() / 3, &auI[0], (int)auI.size(), 2);
    }
    // its arcs: 15..20 u, their picture tiled once a width along it (its LineRenderer's Tile mode: "repeating at a rate
    // of once per line width", its material's scale 1. Ours had it once a u - each picture squashed 15..20 times along
    // the beam into thin slanting strokes across half the screen: the owner's "fat, not on its PP power", 2026-10-24)
    {
      std::vector<float> afV, afUV;
      std::vector<UBYTE> aubC;
      std::vector<unsigned int> auI;
      UBYTE aub0[4], aub1[4];
      GradientAt(lk.fC0, aub0);
      GradientAt(lk.fC1, aub1);
      Ribbon(afV, afUV, aubC, auI, v0, v1, lk.fArcWidth * u * us_fRailLook, lk.fArcWidth * u * us_fRailLook,
        fLen / Max(lk.fArcWidth * us_fRailLook, 0.1f), aub0, aub1);
      if (!auI.empty()) vmdraw::DrawWorld(afProj, afRange, PicGL(T_ARCS0 + lk.iSlice), &afV[0], &afUV[0], &aubC[0],
        (int)afV.size() / 3, &auI[0], (int)auI.size(), 2);
    }
    _ctLookDrawn++;
  }
  vmdraw::End();
};

void Reset(void) {
  _atg.clear();
  _alk.clear();
  Away();
  // (its charge full again - a level's start, and a checkpoint's respawn or RESTART MISSION, both loads: ULTRAKILL's
  // respawn fills every charge, WeaponCharges.MaxCharges - the tester, 2026-11-04: fired, restarted, still empty)
  _fCharge = 5.0f;
  _bReadyPlayed = TRUE;
  _iPipsLit = 5;
};

ULONG Shots(void) { return _ctShots; };
ULONG Hits(void) { return _ctHits; };

CTString Status(void) {
  // (the mouse's sensitivity now - slowed in the zoom)
  static CSymbolPtr symSens;
  if (!symSens.Exists()) symSens.Find("inp_fMouseSensitivity");
  const FLOAT fSens = symSens.Exists() ? symSens.GetFloat() : -1.0f;
  return CTString(0, "rail: charge %.2f%s, %s; %u shots, %u hits, %u kills, %d targets left; zoom %.2f (mouse %.3f); last: %s",
    _fCharge, _fCharge >= 5.0f ? " (full)" : "", _iHeld < 0 ? "not in hand" : _iHeld == V_ELECTRIC ? "electric in hand" :
    _iHeld == V_SCREW ? "screwdriver in hand" : "malicious in hand", _ctShots, _ctHits, _ctKills, (INDEX)_atg.size(),
    _fZoom, fSens, _strLast.str_String);
};

}; // namespace

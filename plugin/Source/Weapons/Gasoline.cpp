/* UltraSam - ULTRAKILL's gasoline on Sam's flamethrower. See Gasoline.h. */
#include "StdH.h"
#include "GameTime.h"
#include "HitLog.h"
#include "Knockback.h"
#include "Gasoline.h"
#include "UsWeapons.h"
#include "UsMove.h"
#include "Lights.h"
#include "VmDraw.h"
#include "Tga.h"
#include "Sweep.h"
#include "Player.h"
#include "Physics.h"
#include "Feel.h"
#include "Particles.h"
#include "SBridge.h"
#include "DualWield.h"
#include "Blast.h"
#include "Enemies.h"
#include <vector>
#include <map>

namespace gasoline {

INDEX us_bGasoline = TRUE;
INDEX us_iGasDump = 0;
INDEX us_iFireLook = 0;

// its numbers (RocketLauncher's napalm, WeaponCharges, GasolineProjectile, Flammable, BurningVoxel, EnemyIdentifier)
static const FLOAT FUEL_DROP = 0.015f;      // a drop's
static const FLOAT DROP_EVERY = 0.024f;     // s: its napalmProjectileCooldown 0.02 run down by 0.008 s steps - a drop the
                                            // step it's out, every third (ours 0.02: 67 drops in 1.34 s, its ~84 in ~2 s)
static const FLOAT FUEL_BACK = 0.125f;      // a second, spraying or not (WeaponCharges.Charge has no "not while spraying")
static const FLOAT FUEL_START = 0.25f;      // to start a spray
static const FLOAT DROP_SPEED = 150.0f;     // u/s
static const FLOAT DROP_SPREAD = 1.0f;      // degrees each way (its random turn)
static const FLOAT DROP_R = 0.33f;          // u: its SphereCollider, a trigger r 0.66 on a root scaled 0.5 (GasolineProjectile)
static const FLOAT GRAVITY = 40.0f;         // u/s2: V1's world's
static const FLOAT DROP_LIFE = 3.0f;        // s
static const FLOAT FIRST_SEEN = 3.0f;       // u: its first physics step's way (0.02 s x 150) - seen from there on
static const FLOAT ENEMY_FUEL = 0.1f, ENEMY_FUEL_MAX = 5.0f;
static const FLOAT BURN_TIME = 6.0f, OUT_TIME = 2.0f;      // s a stain burns, then dies out
static const FLOAT ZONE_R = 1.375f, ZONE_H = 5.5f;         // u: its fire zone (2.75 x 5.5 x 2.75)
static const FLOAT PLAYER_HURT = 10.0f, PLAYER_EVERY = 0.5f;   // the player in it (its HurtCooldown [check by eye])
static const FLOAT PULSE = 0.5f;            // s between a burning enemy's hurts
static const FLOAT HURT_FUEL = 0.5f, HURT_DRY = 0.2f, FUEL_BURNT = 0.175f;
static const FLOAT STAIN_R = 2.56f;         // u: a stain's half size (its BloodPlane 0.32 x 16; a drop this near: none more)
static const FLOAT SPREAD_R = 2.75f;        // u: a burning stain lights another this near (StainVoxelManager.VoxelSize: the next voxel)
static const INDEX MAX_STAINS = 600;
static const ULONG PRJ_TYPE = (501UL << 8) | 2;   // CProjectile.m_prtType
static const INDEX PRT_FLAME = 2;
// its fires (FireObjectPool's FireSimple on a burning voxel - BurningVoxel; its Fire on a burning enemy - Flammable): the
// sprite fire1_64 - 64 px at 100 a unit (0.64 u square), x 8, 1.25 up in its fire, turned about the up to face the camera
// (AlwaysLookAtCamera, its y kept); its Animator's Fire64 - 60 frames at 12 a second, looping, each fire x 1 +- 0.1 from
// a frame of its own (AnimationSpeedRandomizer); added (ULTRAKILL/Additive: SrcAlpha One, z tested, not written) in its
// colour (1, 0.3125, 0)
static const FLOAT FIRE_QUAD = 0.64f * 8.0f, FIRE_QUAD_UP = 1.25f;   // u in its fire (x its scale)
static const INDEX FIRE_FRAMES = 60, FIRE_COLUMNS = 10, FIRE_ROWS = 6;
static const FLOAT FIRE_FPS = 12.0f, FIRE_SPEED_SPREAD = 0.1f;
static const FLOAT FIRE_RGB[3] = { 1.0f, 0.3125f, 0.0f };
// a voxel's (StainVoxelManager.VoxelSize - the stains in one burn as one): its fire 2.0625 u over its middle, scaled 4 x
// its size - 1 burning, down to 0 over its dying out; no light (FireSimple has none)
static const FLOAT VOXEL = 2.75f, VOXEL_FIRE_UP = 2.0625f, VOXEL_FIRE_SCALE = 4.0f;
// an enemy's: ULTRAKILL's burn on each of its limbs (their colliders' Flammables - the one lit first a Fire, the rest
// FireSimples), each at the limb + (the limb - its collider's middle), scaled by its collider's diagonal (at most 25): its
// Filth's ~1.5 to 1.6 - a third of its whole's. Sam's have one box: its 2 x 3 parts (two along its wider side, three
// up), each a fire at its middle scaled a third of the box's diagonal; the middle row's first the Fire (its Glow, its
// light). Its burning over - x 0.75 a pulse (0.25..0.5 s apart: 3/8 here) till under 0.1. The Glow: a Sprites-Default
// sprite_glow 0.16 u x 50 (x its scale), 0.83 up and 0.42 back from the camera, (1, 0.597, 0.269) at 0.102; its Point
// Light (1, 0.488, 0), 10 u, 5
static const FLOAT ENEMY_FIRE_MAX = 25.0f, ENEMY_FADE = 0.75f, ENEMY_FADE_EVERY = 0.375f, ENEMY_FIRE_GONE = 0.1f;
static const FLOAT ENEMY_PART = 1.0f / 3.0f;
static const FLOAT GLOW_QUAD = 0.16f * 50.0f, GLOW_UP = 0.83333f, GLOW_BACK = 0.41667f;
static const FLOAT GLOW_RGBA[4] = { 1.0f, 0.59709f, 0.26887f, 0.10196f };

// (tmMade: the tick it was made in; vFrom: where; fAhead: s of its way due before that tick - flown, swept, with its first step)
struct Drop { FLOAT3D vPos, vPrev, vVel, vFrom; FLOAT tmBorn, tmMade, fAhead; BOOL bStepped; };
struct Stain {
  FLOAT3D vAt, vN, vA, vB;   // m: where, its surface's normal, its half sides
  INDEX iTile;
  FLOAT tmBurn;              // set burning then (-1 not)
  BOOL bSpread;              // its fire passed on
  BOOL bWet;                 // on a swimmable sector's polygon - under water
  FLOAT tmWetLit;            // lit in water then (-1 not): no fire - gone, its lighting passed on (WetOut)
};
struct Oiled {
  FLOAT fFuel, fHeat, tmNext;
  BOOL bBurning;
  BOOL bFading;
  FLOAT tmOut;           // (its fire dying out since then)
  FLOAT tmWet = -1000.0f;   // in water last then: no fire while in it and 5 s after (Water.ExtinguishFires, its Wet)
};
// (an enemy in water: its fire put out, and no fire on it while it's wet - in the water and 5 s after it's out of it,
// its Wet's wetness 5 drying 1 a second. Ours burned on in Sam's water. The audit, 2026-12-01)
static const FLOAT WET_TIME = 5.0f;
static ULONG _ctPutOut = 0, _ctZoneHurts = 0;
// (an enemy in a burning stain's zone: 1 of damage, once in 0.5 s whatever the stains - FireZone's, its shared
// HurtCooldownCollection; it doesn't set him alight. Ours set him burning - 0.2 or 0.5 a pulse, and on after he left it)
static const FLOAT ZONE_HURT = 1.0f, ZONE_EVERY = 0.5f;
// (a stain's fire dying out - its BurningVoxel's last 2 s: its zone hurts the player its first half, the enemies to
// 0.85 of it, then it's gone. Ours hurt nothing past the 6 s)
static const FLOAT OUT_PLAYER = 0.5f * 2.0f, OUT_ENEMIES = 0.85f * 2.0f;
static std::map<ULONG, FLOAT> _mapZoneHurt;   // an enemy hurt by the fire zones last then

static std::vector<Drop> _adr;
static std::vector<Stain> _ast;
static std::map<ULONG, Oiled> _mapEnemies;
static FLOAT _fFuel = 1.0f;
static BOOL _bSpraying = FALSE;
static FLOAT _fDropDebt = 0.0f;   // drops due (a tick's 0.05 s - 2.5 of them)
static FLOAT _tmPlayerHurt = -1000.0f;
static FLOAT _tmSprayAsked = -1000.0f;   // the last tick it was in hand
static BOOL _bHeldWas = FALSE;

// its muzzle (RocketLauncher's Napalm Muzzle Flash at its Shootpoint, seen by tools/ukprobe 2026-10-20): its drops'
// particles (NapalmMuzzleDrops) going while it sprays, and its star - a sprite 0.32 x 3 (x 1.25, the gun's) = 1.2 u
// across, dark purple, spinning 720 a second (its Spin); scale 3 as it starts, down to none at 9 a second once it stops.
// Where Sam's flamethrower's barrel ends on the screen (seen: its end at about 1170, 720 of 1920 x 1080) - in the view: right, up, ahead
static const FLOAT3D MUZZLE(0.5f, -0.42f, -1.61f);    // u
static const FLOAT STAR_SIZE = 1.2f, STAR_SPIN = 720.0f, STAR_SHRINK = 3.0f;   // u; degrees a second; its scale's 1/3s
static const UBYTE STAR_RGB[3] = { 31, 19, 41 };   // its colour (0.120, 0.075, 0.160)
static INDEX _iDropsFx = 0;
static FLOAT _tmStarStop = -1000.0f;   // when it began shrinking

static FLOAT StarScale(void) {   // 0..1 (its scale / 3)
  if (_bSpraying) return 1.0f;
  return Clamp(1.0f - gametime::Age(_tmStarStop) * STAR_SHRINK, 0.0f, 1.0f);
};

static void StopSpray(void) {
  _bSpraying = FALSE;
  particles::Stop(_iDropsFx);
  _iDropsFx = 0;
  _tmStarStop = _pTimer->CurrentTick();
  feel::Loop(feel::SND_GASLOOP, FALSE);
  feel::PlayAt(feel::SND_GASSTOP, 1.0f, 0.9f + 0.2f * (rand() / (FLOAT)RAND_MAX));
};
static INDEX _iOldest = 0;
static ULONG _ctDrops = 0, _ctStains = 0, _ctOnEnemies = 0, _ctIgnited = 0, _ctEnemyBurns = 0, _ctHurts = 0;
static CTString _strLast = "none";

static FLOAT U(void) { return usmove::_settings.fUnit; };
static FLOAT Now(void) { return _pTimer->CurrentTick(); };
static FLOAT Rnd(FLOAT f0, FLOAT f1) { return f0 + (f1 - f0) * (rand() / (FLOAT)RAND_MAX); };

static BOOL IsMonster(CEntity *pen) {
  return pen != NULL && UsBody(pen) && UsEnemy(pen);
};

FLOAT Fuel(void) { return _fFuel; };

// a stain where a drop met the world (its normal), ULTRAKILL's size, turned at random; a near one there - none more
// (ULTRAKILL's lie over each other, the same black)
static void AddStain(const FLOAT3D &vAt, const FLOAT3D &vN, BOOL bWet = FALSE) {
  const FLOAT u = U();
  for (size_t i = 0; i < _ast.size(); i++) {
    const Stain &s = _ast[i];
    if ((s.vAt - vAt).Length() < STAIN_R * u * 0.7f && (s.vN % vN) > 0.8f) return;
  }
  Stain s;
  s.vAt = vAt + vN * 0.01f;
  s.vN = vN;
  FLOAT3D vA = Abs(vN(2)) < 0.9f ? FLOAT3D(0, 1, 0) * vN : FLOAT3D(1, 0, 0) * vN;
  vA.SafeNormalize();
  const FLOAT3D vB0 = vN * vA;
  const FLOAT fTurn = Rnd(0.0f, 6.2831853f);
  const FLOAT fHalf = STAIN_R * u;
  s.vA = (vA * cosf(fTurn) + vB0 * sinf(fTurn)) * fHalf;
  s.vB = (vB0 * cosf(fTurn) - vA * sinf(fTurn)) * fHalf;
  s.iTile = rand() % 5;
  s.tmBurn = -1.0f;
  s.bSpread = FALSE;
  s.bWet = bWet;
  s.tmWetLit = -1.0f;
  if ((INDEX)_ast.size() >= MAX_STAINS) {
    _iOldest %= (INDEX)_ast.size();
    _ast[_iOldest++] = s;
  } else {
    _ast.push_back(s);
  }
  _ctStains++;
};

// (lit in water - its StainVoxel.TryIgnite: water within 1.375 u, no DryZone - no fire: an explosion, its
// ExplodeAndDestroy - the plain Explosion, lighting no gasoline - unless one's gone off within 2 voxels of it in this
// spread already (ShouldExplodeAt), else just gone; its lighting passed on all the same (ScheduleFirePropagation). The
// tester, 2026-11-21: "gasoline burns calmly under water - in ULTRAKILL it explodes")
struct WetBlast { FLOAT3D vAt; FLOAT tm; };
static std::vector<WetBlast> _awb;
static BOOL _bNoIgnite = FALSE;
static ULONG _ctWetBlasts = 0, _ctWetGone = 0;

static void WetOut(Stain &s) {
  s.tmWetLit = Now();
  s.bSpread = FALSE;
  const FLOAT fNear = 2.0f * VOXEL * U();
  for (size_t i = 0; i < _awb.size(); i++) {
    const FLOAT3D vD = _awb[i].vAt - s.vAt;
    if (Now() - _awb[i].tm < 1.0f && Abs(vD(1)) <= fNear && Abs(vD(2)) <= fNear && Abs(vD(3)) <= fNear) {
      _ctWetGone++;
      return;
    }
  }
  if (_awb.size() >= 32) _awb.erase(_awb.begin());
  const WetBlast wb = { s.vAt, Now() };
  _awb.push_back(wb);
  _bNoIgnite = TRUE;
  blast::Start(s.vAt + s.vN * (0.5f * U()), blast::NORMAL);
  _bNoIgnite = FALSE;
  _ctWetBlasts++;
  US_LOG(SB_TAG " gasoline: lit in water - an explosion at %.1f %.1f %.1f\n", s.vAt(1), s.vAt(2), s.vAt(3));
};

static void Light(Stain &s) {
  if (s.tmBurn >= 0.0f || s.tmWetLit >= 0.0f) return;
  _ctIgnited++;
  if (s.bWet) {
    WetOut(s);
    return;
  }
  s.tmBurn = Now();
  s.bSpread = FALSE;
};

void TestStainAt(const FLOAT3D &vAt, const FLOAT3D &vUp) {
  // (in water as a drop's would be: the floor under it a swimmable sector's)
  BOOL bWet = FALSE;
  CEntity *pen = player::Local();
  CWorld *pwo = pen != NULL ? pen->GetWorld() : NULL;
  if (pwo != NULL) {
    CCastRay cr(pen, vAt + vUp * 0.5f, vAt - vUp * 2.0f);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitPortals = FALSE;
    pwo->CastRay(cr);
    CBrushSector *pbsc = cr.cr_pbpoBrushPolygon != NULL ? cr.cr_pbpoBrushPolygon->bpo_pbscSector : NULL;
    const INDEX iCt = pbsc != NULL ? pbsc->GetContentType() : -1;
    bWet = iCt >= 0 && iCt < pwo->wo_actContentTypes.Count() && (pwo->wo_actContentTypes[iCt].ct_ulFlags & CTF_SWIMABLE) != 0;
  }
  AddStain(vAt, vUp, bWet);
  US_LOG(SB_TAG " gasoline: a stain put at %.1f %.1f %.1f%s\n", vAt(1), vAt(2), vAt(3), bWet ? " (in water)" : "");
};

void TestSoak(ULONG ulID, FLOAT fFuel) {
  CEntity *penE = physics::FindEntity(ulID);
  if (penE == NULL) return;
  Oiled &o = _mapEnemies[penE->en_ulID];
  o.fFuel = Clamp(fFuel, 0.0f, ENEMY_FUEL_MAX);
  US_LOG(SB_TAG " gasoline: %s (%u) soaked, its fuel %.2f%s\n", penE->GetClass()->ec_pdecDLLClass->dec_strName,
    penE->en_ulID, o.fFuel, enemies::TouchingWater(penE) ? " (in water)" : "");
};

BOOL IsBurning(CEntity *penE) {
  if (penE == NULL) return FALSE;
  std::map<ULONG, Oiled>::const_iterator it = _mapEnemies.find(penE->en_ulID);
  return it != _mapEnemies.end() && it->second.bBurning;
};

BOOL Underfoot(const FLOAT3D &vFeet, const FLOAT3D &vUp) {
  const FLOAT u = U(), fHalf = STAIN_R * u;
  for (size_t i = 0; i < _ast.size(); i++) {
    const Stain &s = _ast[i];
    // (a floor's, not burnt out)
    if ((s.vN % vUp) < 0.7f || (s.tmBurn >= 0.0f && Now() > s.tmBurn + BURN_TIME) || s.tmWetLit >= 0.0f) continue;
    const FLOAT3D vD = vFeet - s.vAt;
    if (Abs(vD % vUp) > 1.0f * u) continue;
    if (Abs(vD % s.vA) > fHalf * fHalf || Abs(vD % s.vB) > fHalf * fHalf) continue;
    return TRUE;
  }
  return FALSE;
};

BOOL IgniteAt(const FLOAT3D &vAt, FLOAT fRadius) {
  if (_bNoIgnite) return FALSE;
  BOOL bAny = FALSE;
  for (size_t i = 0; i < _ast.size(); i++) {
    if ((_ast[i].vAt - vAt).Length() <= fRadius) {
      Light(_ast[i]);
      bAny = TRUE;
    }
  }
  return bAny;
};

static void SetBurning(CEntity *penE, FLOAT fHeat) {
  Oiled &o = _mapEnemies[penE->en_ulID];
  // (wet - in water or lately out of it: no fire, its Flammable.Burn returns)
  if (enemies::TouchingWater(penE)) o.tmWet = Now();
  if (gametime::Since(Now(), o.tmWet) < WET_TIME) return;
  if (!o.bBurning) {
    o.bBurning = TRUE;
    // (its first pulse at once: Flammable.Burn on an enemy runs its EnemyIdentifier.Burn - a hurt now, then every 0.5 s;
    // ours waited 0.5 s)
    o.tmNext = Now();
    _ctEnemyBurns++;
  }
  o.bFading = FALSE;
  o.fHeat = Max(o.fHeat, fHeat);
};

void OnEnemyBurnt(CEntity *penE) {
  if (penE == NULL || !(penE->GetFlags() & ENF_ALIVE)) return;
  std::map<ULONG, Oiled>::iterator it = _mapEnemies.find(penE->en_ulID);
  if (it == _mapEnemies.end() || it->second.fFuel <= 0.0f) return;
  SetBurning(penE, 0.1f);
};

void Spray(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir, BOOL bHeld) {
  const FLOAT dt = _pTimer->TickQuantum;
  // (held: on while there's fuel, once started with a quarter of it; let go - its fuel back)
  if (bHeld && !_bSpraying && _fFuel >= FUEL_START) {
    _bSpraying = TRUE;
    _fDropDebt = 0.0f;
    _strLast = "spraying";
    // (its drops at its muzzle: placed each frame by PlaceMuzzle, before the particles are drawn)
    if (_iDropsFx == 0) {
      _iDropsFx = particles::Spawn("NapalmMuzzleDrops", vEyes + vDir * (-MUZZLE(3) * U()), vDir, FLOAT3D(0, 1, 0));
      // (in its own space - on the muzzle: built by the view that places it, not the frame before's)
      particles::FollowsView(_iDropsFx);
    }
    feel::PlayAt(feel::SND_GASSTART, 1.0f, Rnd(0.9f, 1.1f));
    feel::Loop(feel::SND_GASLOOP, TRUE);
  } else if (bHeld && !_bHeldWas && !_bSpraying) {
    feel::Play(feel::SND_GASEMPTY);   // (no fuel to start: its click)
  }
  _bHeldWas = bHeld;
  _tmSprayAsked = Now();
  if (!bHeld || _fFuel <= 0.0f) {
    if (_bSpraying) StopSpray();
  }
  if (!_bSpraying) return;
  _fDropDebt += dt / DROP_EVERY;
  const FLOAT u = U();
  FLOAT3D vRight = vDir * FLOAT3D(0, 1, 0);
  if (vRight.Length() < 0.01f) vRight = FLOAT3D(1, 0, 0);
  vRight.SafeNormalize();
  const FLOAT3D vUp = vRight * vDir;
  while (_fDropDebt >= 1.0f && _fFuel > 0.0f) {
    _fDropDebt -= 1.0f;
    _fFuel = Max(_fFuel - FUEL_DROP, 0.0f);
    const FLOAT fS = Tan(DROP_SPREAD);
    FLOAT3D vWay = vDir + vRight * Rnd(-fS, fS) + vUp * Rnd(-fS, fS);
    vWay.SafeNormalize();
    Drop d;
    // (from a unit before the eyes - its camera's position + forward; from the eyes point-blank: Muzzle; spread along this tick: one due
    // earlier (the debt left over) on its way since - not the tick's few in one spot. Put there at once till 2026-12-31, up to 5 m on: half
    // the drops missed one closer than that)
    const FLOAT fAgo = Clamp(_fDropDebt * DROP_EVERY, 0.0f, _pTimer->TickQuantum);
    d.vVel = vWay * (DROP_SPEED * u);
    d.vFrom = sweep::Muzzle(pen, vEyes, vDir, u, DROP_R * u);
    d.vPos = d.vPrev = d.vFrom;
    d.fAhead = fAgo;
    if (!sweep::us_bPointBlank) {
      d.vPos = d.vPrev = d.vFrom + d.vVel * fAgo;
      d.fAhead = 0.0f;
    }
    d.tmBorn = Now() - fAgo;
    d.tmMade = Now();
    d.bStepped = FALSE;
    if (_adr.size() < 512) _adr.push_back(d);
    _ctDrops++;
    // (the camera shaken 0.15 a drop - its ShootNapalm; 50 a second, more than our ticks: held)
    feel::ShakeHold(0.15f);
    // (Dual Wield's copies: each its own drop too - free, ULTRAKILL's ShootNapalm taking the fuel for the gun alone; from
    // the same place before the eyes, its own spread)
    for (INDEX c = 0; c < dualwield::Copies() && _adr.size() < 512; c++) {
      Drop e = d;
      FLOAT3D vWayCopy = vDir + vRight * Rnd(-fS, fS) + vUp * Rnd(-fS, fS);
      vWayCopy.SafeNormalize();
      e.vVel = vWayCopy * (DROP_SPEED * u);
      if (!sweep::us_bPointBlank) e.vPos = e.vPrev = e.vFrom + e.vVel * fAgo;
      _adr.push_back(e);
      _ctDrops++;
    }
  }
};

static void StepDrops(CEntity *pen) {
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT u = U();
  static const INDEX STEPS = 3;
  const FLOAT h = dt / STEPS;
  for (INDEX i = (INDEX)_adr.size() - 1; i >= 0; i--) {
    Drop &d = _adr[i];
    if (Now() - d.tmBorn > DROP_LIFE || Now() < d.tmBorn - 0.01f) { _adr.erase(_adr.begin() + i); continue; }
    d.vPrev = d.vPos;
    d.bStepped = TRUE;
    BOOL bGone = FALSE;
    // (its first: its way since it was due, straight on; then this tick's)
    for (INDEX s = d.fAhead > 0.0f ? -1 : 0; s < STEPS && !bGone; s++) {
      if (s >= 0) d.vVel -= FLOAT3D(0, GRAVITY * u * h, 0);
      const FLOAT3D vTo = d.vPos + d.vVel * (s >= 0 ? h : d.fAhead);
      CEntity *penFrom = pen;
      FLOAT3D vFrom = d.vPos;
      for (INDEX k = 0; k < 4; k++) {
        const sweep::Hit hit = sweep::Sphere(penFrom, vFrom, vTo, DROP_R * u);
        if (hit.pen == NULL) break;
        if (hit.bWorld) {
          FLOAT3D vN = hit.pbpo != NULL ? FLOAT3D(hit.pbpo->bpo_pbplPlane->bpl_plAbsolute) : -d.vVel;
          vN.SafeNormalize();
          if ((vN % d.vVel) > 0.0f) vN = -vN;
          // (its polygon's sector swimmable: under water)
          CBrushSector *pbsc = hit.pbpo != NULL ? hit.pbpo->bpo_pbscSector : NULL;
          CWorld *pwo = pen->GetWorld();
          const INDEX iCt = pbsc != NULL ? pbsc->GetContentType() : -1;
          const BOOL bWet = pwo != NULL && iCt >= 0 && iCt < pwo->wo_actContentTypes.Count() &&
            (pwo->wo_actContentTypes[iCt].ct_ulFlags & CTF_SWIMABLE) != 0;
          AddStain(hit.vHit, vN, bWet);
          bGone = TRUE;
          break;
        }
        if (IsMonster(hit.pen) && (hit.pen->GetFlags() & ENF_ALIVE)) {
          Oiled &o = _mapEnemies[hit.pen->en_ulID];
          o.fFuel = Min(o.fFuel + ENEMY_FUEL, ENEMY_FUEL_MAX);
          _ctOnEnemies++;
          bGone = TRUE;
          break;
        }
        penFrom = hit.pen;
        vFrom = hit.vHit;
      }
      if (!bGone) d.vPos = vTo;
      if (s < 0) {
        d.vPrev = d.vPos;
        d.fAhead = 0.0f;
      }
    }
    if (bGone) _adr.erase(_adr.begin() + i);
  }
};

// Sam's flames (his flamethrower's projectiles) light what they come near
static void FlamesLight(CEntity *pen) {
  if (_ast.empty()) return;
  const FLOAT u = U();
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penP = iten;
    if (!IsDerivedFromClass(penP, "Projectile")) continue;
    if (player::PropIndex(penP, PRJ_TYPE, -1) != PRT_FLAME) continue;
    IgniteAt(penP->GetPlacement().pl_PositionVector, 1.5f * u);
  }
};

void OnStep(CEntity *pen) {
  // (its fuel back all the time - in hand or not, spraying or not: its WeaponCharges.Charge; ours only when not
  // spraying - the audit, 2026-12-01)
  if (Now() - _tmSprayAsked > _pTimer->TickQuantum * 1.5f && _bSpraying) StopSpray();
  _fFuel = Min(_fFuel + FUEL_BACK * _pTimer->TickQuantum, 1.0f);
  if (pen == NULL) return;
  const FLOAT tmNow = Now();
  const FLOAT u = U();
  // (the time gone back - a save loaded: all of it gone)
  for (size_t i = 0; i < _ast.size(); i++) {
    if (_ast[i].tmBurn > tmNow + 0.1f) { Reset(); return; }
  }
  // (and his last burn ahead of it - a save loaded with none burning, a new game: the next fire hurt him only once the
  // time came back past it - a test on a level started again, 2026-11-28: a fire under him and no hurt for a while)
  if (_tmPlayerHurt > tmNow + 0.1f) _tmPlayerHurt = -1000.0f;
  if (!_adr.empty()) StepDrops(pen);
  for (INDEX i = (INDEX)_ast.size() - 1; i >= 0; i--) {
    Stain &s = _ast[i];
    if (s.tmWetLit < 0.0f) continue;
    const FLOAT fAge = tmNow - s.tmWetLit;
    if (!s.bSpread && fAge > 0.1f) {
      s.bSpread = TRUE;
      IgniteAt(s.vAt, SPREAD_R * u);
    }
    if (fAge > 0.2f || fAge < -0.1f) _ast.erase(_ast.begin() + i);
  }
  FlamesLight(pen);
  // the burning stains: out after their time; passing their fire on; their zones
  const FLOAT3D vMe = pen->GetPlacement().pl_PositionVector;
  BOOL bPlayerIn = FALSE;
  for (INDEX i = (INDEX)_ast.size() - 1; i >= 0; i--) {
    Stain &s = _ast[i];
    if (s.tmBurn < 0.0f) continue;
    const FLOAT fAge = tmNow - s.tmBurn;
    if (fAge > BURN_TIME + OUT_TIME) {
      _ast.erase(_ast.begin() + i);
      continue;
    }
    if (!s.bSpread && fAge > 0.1f) {
      s.bSpread = TRUE;
      IgniteAt(s.vAt, SPREAD_R * u);
    }
    if (fAge > BURN_TIME + OUT_PLAYER) continue;
    // (its zone: 2.75 u across, 5.5 up)
    const FLOAT3D vRel = vMe - s.vAt;
    const FLOAT fUp = vRel(2);
    if (fUp > -0.5f * u && fUp < ZONE_H * u && FLOAT3D(vRel(1), 0, vRel(3)).Length() < ZONE_R * u) bPlayerIn = TRUE;
  }
  {
    FLOAT fNear = 1e9f;
    for (size_t i = 0; i < _ast.size(); i++) {
      if (_ast[i].tmBurn >= 0.0f && gametime::Since(tmNow, _ast[i].tmBurn) <= BURN_TIME) fNear = Min(fNear, (_ast[i].vAt - vMe).Length() / u);
    }
    for (std::map<ULONG, Oiled>::iterator it = _mapEnemies.begin(); it != _mapEnemies.end(); ++it) {
      CEntity *penE = it->second.bBurning ? physics::FindEntity(it->first) : NULL;
      if (penE != NULL) fNear = Min(fNear, (penE->GetPlacement().pl_PositionVector - vMe).Length() / u);
    }
    const FLOAT fVol = Clamp(1.0f - fNear / 100.0f, 0.0f, 1.0f);
    feel::Loop(feel::SND_FIRE, fVol > 0.01f);
    feel::Tune(feel::SND_FIRE, fVol, 1.0f);
  }
  if (bPlayerIn && gametime::Since(tmNow, _tmPlayerHurt) >= PLAYER_EVERY && (pen->GetFlags() & ENF_ALIVE)) {
    _tmPlayerHurt = tmNow;
    pen->InflictDirectDamage(pen, pen, DMT_BURNING, PLAYER_HURT, vMe, FLOAT3D(0, 0, 0));
    _ctHurts++;
  }
  // enemies in a burning zone set burning; the burning ones hurt, their fuel burnt
  BOOL bAnyBurning = FALSE;
  for (size_t i = 0; i < _ast.size() && !bAnyBurning; i++) bAnyBurning = _ast[i].tmBurn >= 0.0f && gametime::Since(tmNow, _ast[i].tmBurn) <= BURN_TIME;
  if (bAnyBurning) {
    FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
      CEntity *penE = iten;
      if (!IsMonster(penE) || !(penE->GetFlags() & ENF_ALIVE)) continue;
      const FLOAT3D vE = penE->GetPlacement().pl_PositionVector;
      for (size_t k = 0; k < _ast.size(); k++) {
        const Stain &s = _ast[k];
        if (s.tmBurn < 0.0f || gametime::Since(tmNow, s.tmBurn) > BURN_TIME + OUT_ENEMIES) continue;
        const FLOAT3D vRel = vE - s.vAt;
        if (vRel(2) > -1.0f * u && vRel(2) < ZONE_H * u && FLOAT3D(vRel(1), 0, vRel(3)).Length() < ZONE_R * u + 0.5f) {
          std::map<ULONG, FLOAT>::iterator itH = _mapZoneHurt.find(penE->en_ulID);
          if (itH == _mapZoneHurt.end() || itH->second > tmNow + 0.1f || gametime::Since(tmNow, itH->second) >= ZONE_EVERY - 0.001f) {
            _mapZoneHurt[penE->en_ulID] = tmNow;
            FLOATaabbox3D boxE;
            penE->GetBoundingBox(boxE);
            hitlog::From from("fire zone");
            knockback::Next kb(0.0f);
            pen->InflictDirectDamage(penE, pen, DMT_BURNING, ZONE_HURT * weapons::us_fDamageScale, boxE.Center(), FLOAT3D(0, 1, 0));
            _ctZoneHurts++;
          }
          break;
        }
      }
    }
  }
  for (std::map<ULONG, Oiled>::iterator it = _mapEnemies.begin(); it != _mapEnemies.end();) {
    Oiled &o = it->second;
    CEntity *penE = physics::FindEntity(it->first);
    if (penE == NULL || !(penE->GetFlags() & ENF_ALIVE)) { _mapEnemies.erase(it++); continue; }
    if (o.tmWet > tmNow + 0.1f) o.tmWet = -1000.0f;   // (the time gone back)
    if (enemies::TouchingWater(penE)) {
      o.tmWet = tmNow;
      if (o.bBurning || o.bFading) {
        o.bBurning = FALSE;
        o.bFading = FALSE;
        _ctPutOut++;
        US_LOG(SB_TAG " gasoline: %s (%u) in water - its fire out\n", penE->GetClass()->ec_pdecDLLClass->dec_strName, penE->en_ulID);
      }
    }
    if (o.bBurning && tmNow >= o.tmNext) {
      o.tmNext = gametime::After(tmNow, PULSE);
      const BOOL bFuel = o.fFuel > 0.0f;
      FLOATaabbox3D box;
      penE->GetBoundingBox(box);
      hitlog::From from(bFuel ? "fire on gasoline" : "fire");
      knockback::Next kb(0.0f);
      pen->InflictDirectDamage(penE, pen, DMT_BURNING, (bFuel ? HURT_FUEL : HURT_DRY) * weapons::us_fDamageScale, box.Center(), FLOAT3D(0, 1, 0));
      if (bFuel) o.fFuel = Max(o.fFuel - FUEL_BURNT, 0.0f);
      else o.fHeat -= 0.25f;
      // (it lights the gasoline it stands in)
      IgniteAt(box.Center() - FLOAT3D(0, box.Size()(2) * 0.5f, 0), 1.5f * u);
      if (!bFuel && o.fHeat <= 0.0f) {
        o.bBurning = FALSE;
        o.bFading = TRUE;
        o.tmOut = tmNow;
      }
    }
    ++it;
  }
};

// --- the picture
struct Tex { unsigned int u; unsigned long ulGen; BOOL bTried; };
static Tex _txStain = { 0, 0, FALSE }, _txFire = { 0, 0, FALSE }, _txGlow = { 0, 0, FALSE }, _txStar = { 0, 0, FALSE };
static Tex _txGlow2 = { 0, 0, FALSE };   // (an enemy's fire's: sprite_glow, sharp as ULTRAKILL's)

// (bShape: its colours white - only its alpha's shape kept: the stains take the blood atlas' shapes, not its red)
static unsigned int TexGL(Tex &t, const char *strFile, bool bSharp, bool bShape = false) {
  if (t.u != 0 && t.ulGen == vmdraw::Generation()) return t.u;
  if (t.bTried && t.u == 0 && t.ulGen == vmdraw::Generation()) return 0;
  t.bTried = TRUE;
  t.ulGen = vmdraw::Generation();
  INDEX w = 0, h = 0;
  std::vector<UBYTE> aub;
  const BOOL bRead = tga::Read(_fnmApplicationPath + "Mods\\UltraSam\\Particles\\" + strFile, w, h, aub);
  if (bRead && bShape) for (size_t i = 0; i + 3 < aub.size(); i += 4) aub[i] = aub[i + 1] = aub[i + 2] = 255;
  t.u = bRead ? vmdraw::MakeTexture(w, h, &aub[0], bSharp) : 0;
  return t.u;
};

struct Batch {
  std::vector<float> afPos, afUV;
  std::vector<UBYTE> aub;
  std::vector<unsigned int> auIdx;
  void Quad(const FLOAT3D *av, const float *afUV4, UBYTE r, UBYTE g, UBYTE b, UBYTE a) {
    const unsigned int n = (unsigned int)(afPos.size() / 3);
    for (INDEX k = 0; k < 4; k++) {
      afPos.push_back(av[k](1)); afPos.push_back(av[k](2)); afPos.push_back(av[k](3));
      afUV.push_back(afUV4[k * 2]); afUV.push_back(afUV4[k * 2 + 1]);
      aub.push_back(r); aub.push_back(g); aub.push_back(b); aub.push_back(a);
    }
    const unsigned int ai[6] = { n, n + 1, n + 2, n + 2, n + 1, n + 3 };
    for (INDEX k = 0; k < 6; k++) auIdx.push_back(ai[k]);
  };
  void Draw(const float *afProj, const float *afRange, unsigned int uTex, int iBlend) {
    if (auIdx.empty() || uTex == 0) return;
    vmdraw::DrawWorld(afProj, afRange, uTex, &afPos[0], &afUV[0], &aub[0], (int)afPos.size() / 3, &auIdx[0], (int)auIdx.size(), iBlend);
  };
};

static INDEX _ctLights = 0;
static INDEX _aiLights[6] = { 0, 0, 0, 0, 0, 0 };
static ULONG _ctFiresDrawn = 0, _ctVoxelsBurning = 0;   // (the last frame's)

static FLOAT Hash01(ULONG ul) {
  ul ^= ul >> 16; ul *= 0x7FEB352DUL; ul ^= ul >> 15; ul *= 0x846CA68BUL; ul ^= ul >> 16;
  return (ul & 0xFFFFFF) / (FLOAT)0xFFFFFF;
};

// a voxel (fVoxel m a side, round 0): its three numbers in one, and back to its middle
static const __int64 VOXEL_BIAS = 1 << 20;
static __int64 VoxelKey(const FLOAT3D &v, FLOAT fVoxel) {
  __int64 iKey = 0;
  for (INDEX k = 1; k <= 3; k++) iKey = (iKey << 21) | ((__int64)floorf(v(k) / fVoxel + 0.5f) + VOXEL_BIAS);
  return iKey;
};
static FLOAT3D VoxelMiddle(__int64 iKey, FLOAT fVoxel) {
  FLOAT3D v;
  for (INDEX k = 3; k >= 1; k--, iKey >>= 21) v(k) = (FLOAT)((iKey & 0x1FFFFF) - VOXEL_BIAS) * fVoxel;
  return v;
};

// a fire: its root, scale (m a unit of it), its own speed and first frame (from its seed); with a glow (an enemy's Fire)
struct Fire { FLOAT3D vRoot; FLOAT fScale; ULONG ulSeed; BOOL bGlow; };

// its sprite (see FIRE_QUAD) turned to face vEye about the up: the frame's whole 64 px (its flame's own crop inside it)
static void FireQuad(Batch &b, CAnyProjection3D &aprC, const Fire &fi, const FLOAT3D &vEye, DOUBLE tmNow, const UBYTE *aub) {   // (aub: r g b a)
  FLOAT3D vBack = vEye - fi.vRoot;   // (to the camera, level)
  vBack(2) = 0.0f;
  if (vBack.Length() < 0.0001f) vBack = FLOAT3D(0, 0, 1);
  vBack.SafeNormalize();
  const FLOAT3D vUp(0, 1, 0);
  const FLOAT3D vRight = vUp * vBack;
  const FLOAT h = FIRE_QUAD * 0.5f * fi.fScale;
  const FLOAT3D vMid = fi.vRoot + vUp * (FIRE_QUAD_UP * fi.fScale);
  const FLOAT fSpeed = 1.0f + (Hash01(fi.ulSeed) * 2.0f - 1.0f) * FIRE_SPEED_SPREAD;
  const FLOAT fFrom = Hash01(fi.ulSeed + 1) * FIRE_FRAMES / FIRE_FPS;
  const INDEX iFrame = ((INDEX)floor((tmNow * fSpeed + fFrom) * FIRE_FPS)) % FIRE_FRAMES;
  const float u0 = (iFrame % FIRE_COLUMNS) / (float)FIRE_COLUMNS, u1 = u0 + 1.0f / FIRE_COLUMNS;
  const float v0 = (iFrame / FIRE_COLUMNS) / (float)FIRE_ROWS, v1 = v0 + 1.0f / FIRE_ROWS;
  const float afUV[8] = { u0, v1, u1, v1, u0, v0, u1, v0 };
  FLOAT3D av[4];
  aprC->PreClip(vMid - vRight * h - vUp * h, av[0]);
  aprC->PreClip(vMid + vRight * h - vUp * h, av[1]);
  aprC->PreClip(vMid - vRight * h + vUp * h, av[2]);
  aprC->PreClip(vMid + vRight * h + vUp * h, av[3]);
  b.Quad(av, afUV, aub[0], aub[1], aub[2], aub[3]);
};

// an enemy's fire's Glow, behind its flame
static void GlowQuad(Batch &b, CAnyProjection3D &aprC, const Fire &fi, const FLOAT3D &vEye, const UBYTE *aub) {
  FLOAT3D vBack = vEye - fi.vRoot;
  vBack(2) = 0.0f;
  if (vBack.Length() < 0.0001f) vBack = FLOAT3D(0, 0, 1);
  vBack.SafeNormalize();
  const FLOAT3D vUp(0, 1, 0);
  const FLOAT3D vRight = vUp * vBack;
  const FLOAT h = GLOW_QUAD * 0.5f * fi.fScale;
  const FLOAT3D vMid = fi.vRoot + vUp * (GLOW_UP * fi.fScale) - vBack * (GLOW_BACK * fi.fScale);
  const float afUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
  FLOAT3D av[4];
  aprC->PreClip(vMid - vRight * h - vUp * h, av[0]);
  aprC->PreClip(vMid + vRight * h - vUp * h, av[1]);
  aprC->PreClip(vMid - vRight * h + vUp * h, av[2]);
  aprC->PreClip(vMid + vRight * h + vUp * h, av[3]);
  b.Quad(av, afUV, aub[0], aub[1], aub[2], 255);
};

static UBYTE ToByte(FLOAT f) { return (UBYTE)Clamp(f * 255.0f + 0.5f, 0.0f, 255.0f); };

void PlaceMuzzle(const CPlacement3D &plView) {
  if (_iDropsFx == 0) return;
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  particles::Move(_iDropsFx, plView.pl_PositionVector + MUZZLE * U() * m, FLOAT3D(0, 0, -1) * m, FLOAT3D(0, 1, 0) * m);
};

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if ((_ast.empty() && _adr.empty() && _mapEnemies.empty() && StarScale() <= 0.0f) || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL ||
    _pGfx->GetCurrentAPI() != GAT_OGL || !apr.IsPerspective()) return;
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT u = U();
  const DOUBLE tmNow = gametime::Drawn();
  const FLOAT fLerp = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  // the stains (ULTRAKILL's, seen by tools/ukprobe 2026-10-20: black, a purple sheen at their edges, the floor not
  // through them): what's there times a dark purple, then the middle (0.85 of it) times near black - Bloodsplatter's
  // shapes; their light the floor's own (D-025). Burnt ones: their sheen gone
  {
    Batch bRim, bCore;
    const FLOAT3D vEye = apr->pr_ViewerPlacement.pl_PositionVector;
    for (size_t i = 0; i < _ast.size(); i++) {
      const Stain &s = _ast[i];
      if ((s.vAt - vEye).Length() > 60.0f) continue;
      const float t0 = s.iTile / 5.0f, t1 = t0 + 0.2f;
      const float afUV[8] = { t0, 1, t1, 1, t0, 0, t1, 0 };
      const BOOL bBurnt = s.tmBurn >= 0.0f;
      FLOAT3D av[4];
      for (INDEX k = 0; k < 2; k++) {
        const FLOAT3D vA = s.vA * (k == 0 ? 1.0f : 0.85f), vB = s.vB * (k == 0 ? 1.0f : 0.85f);
        aprC->PreClip(s.vAt - vA - vB, av[0]);
        aprC->PreClip(s.vAt + vA - vB, av[1]);
        aprC->PreClip(s.vAt - vA + vB, av[2]);
        aprC->PreClip(s.vAt + vA + vB, av[3]);
        if (k == 0) bRim.Quad(av, afUV, bBurnt ? 40 : 55, bBurnt ? 30 : 8, bBurnt ? 30 : 80, 255);
        else bCore.Quad(av, afUV, 12, 4, 16, 255);
      }
    }
    vmdraw::SetCutoff(0.5f);
    const unsigned int uStain = TexGL(_txStain, "Bloodsplatter_Atlas_1.tga", false, true);
    bRim.Draw(afProj, afRange, uStain, 6);
    bCore.Draw(afProj, afRange, uStain, 6);
  }
  // the drops (ULTRAKILL's GasolineProjectile: a sphere 0.335 u across, dark grey with a purple fresnel - seen dark
  // purple, its edge lighter; its trail 0.125 s, 0.66 u wide at it to none, near black): solid discs and ribbons, in
  // the light of Sam's picture where the newest is (D-025 - one read for the spray)
  if (!_adr.empty()) {
    static particles::LightCache lc;
    FLOAT afL[3] = { 1, 1, 1 };
    particles::CachedLight(pdp, apr, _adr.back().vPos, lc, afL);
    #define LIT(c, k) (UBYTE)Clamp((c) * afL[k], 0.0f, 255.0f)
    Batch bRim, bCore, bTrail;
    const unsigned int uGlow = TexGL(_txGlow, "glow.tga", false);
    const FLOAT r = 0.168f * u, rCore = r * 0.75f;
    const float afUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
    const float afMid[8] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    for (size_t i = 0; i < _adr.size(); i++) {
      const Drop &d = _adr[i];
      // (not stepped yet - made after this tick's step: on its way from where it was made, by its speed)
      const FLOAT3D vAt = d.bStepped ? Lerp(d.vPrev, d.vPos, fLerp) :
        d.vPos + d.vVel * (d.fAhead + Clamp((FLOAT)(tmNow - d.tmMade), 0.0f, _pTimer->TickQuantum));
      // (ULTRAKILL's first seen after its first physics step - 0.02 s, 3 u on; not a disc over the view a unit off.
      // By the way it's come: its first tick it may wait for the step)
      const FLOAT fCome = (vAt - d.vFrom).Length() - FIRST_SEEN * u;
      if (fCome < 0.0f) continue;
      FLOAT3D c;
      aprC->PreClip(vAt, c);
      if (c(3) > -0.05f) continue;
      const FLOAT3D avR[4] = { c + FLOAT3D(-r, -r, 0), c + FLOAT3D(r, -r, 0), c + FLOAT3D(-r, r, 0), c + FLOAT3D(r, r, 0) };
      bRim.Quad(avR, afUV, LIT(48, 0), LIT(32, 1), LIT(72, 2), 255);
      const FLOAT3D avC[4] = { c + FLOAT3D(-rCore, -rCore, 0.01f), c + FLOAT3D(rCore, -rCore, 0.01f),
        c + FLOAT3D(-rCore, rCore, 0.01f), c + FLOAT3D(rCore, rCore, 0.01f) };
      bCore.Quad(avC, afUV, LIT(32, 0), LIT(20, 1), LIT(50, 2), 255);
      // (its trail: back along its way as far as it's come, up to 0.125 s of it)
      const FLOAT fSpeed = d.vVel.Length();
      const FLOAT fBack = Min(0.125f * fSpeed, fCome);   // (not behind where it was first seen)
      if (fSpeed < 0.01f || fBack < 0.05f * u) continue;
      FLOAT3D t;
      aprC->PreClip(vAt - d.vVel / fSpeed * fBack, t);
      if (t(3) > -0.05f) continue;
      FLOAT3D vSide(c(2) - t(2), t(1) - c(1), 0);
      if (vSide.Length() < 0.0001f) continue;
      vSide *= 0.33f * u / vSide.Length();
      const FLOAT3D avT[4] = { c - vSide, c + vSide, t, t };
      if (us_iGasDump > 0) US_LOG(SB_TAG " gas dump: drop %d age %.3f stepped %d at %.2f %.2f %.2f tail %.2f %.2f %.2f\n", (int)i,
        tmNow - d.tmBorn, (int)d.bStepped, c(1), c(2), c(3), t(1), t(2), t(3));
      bTrail.Quad(avT, afMid, LIT(20, 0), LIT(14, 1), LIT(28, 2), 255);
    }
    #undef LIT
    if (us_iGasDump > 0) us_iGasDump--;
    vmdraw::SetCutoff(0.5f);
    bTrail.Draw(afProj, afRange, uGlow, 5);
    bRim.Draw(afProj, afRange, uGlow, 5);
    bCore.Draw(afProj, afRange, uGlow, 5);
  }
  // its star at the muzzle (in the view's space - with the gun, not the world), spinning, blended by its picture's
  // alpha; in the light of Sam's picture there (D-025)
  const FLOAT fStar = StarScale();
  if (fStar > 0.0f) {
    static particles::LightCache lcStar;
    FLOATmatrix3D mView;
    MakeRotationMatrixFast(mView, apr->pr_ViewerPlacement.pl_OrientationAngle);
    FLOAT afL[3] = { 1, 1, 1 };
    particles::CachedLight(pdp, apr, apr->pr_ViewerPlacement.pl_PositionVector + MUZZLE * u * mView, lcStar, afL);
    const FLOAT3D c = MUZZLE * u;
    const FLOAT h = STAR_SIZE * 0.5f * u * fStar;
    const FLOAT a = gametime::Spin(STAR_SPIN) * (3.14159265f / 180.0f);
    const FLOAT ca = cosf(a) * h, sa = sinf(a) * h;
    const FLOAT3D av[4] = { c + FLOAT3D(-ca + sa, -sa - ca, 0), c + FLOAT3D(ca + sa, sa - ca, 0),
      c + FLOAT3D(-ca - sa, -sa + ca, 0), c + FLOAT3D(ca - sa, sa + ca, 0) };
    const float afUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
    Batch b;
    b.Quad(av, afUV, (UBYTE)Clamp(STAR_RGB[0] * afL[0], 0.0f, 255.0f), (UBYTE)Clamp(STAR_RGB[1] * afL[1], 0.0f, 255.0f),
      (UBYTE)Clamp(STAR_RGB[2] * afL[2], 0.0f, 255.0f), 255);
    b.Draw(afProj, afRange, TexGL(_txStar, "sprite_muzzleflashwhite.tga", true), 2);
  }
  // the fires (see FIRE_QUAD): a voxel's on its burning stains (the night of 2026-10-26, the owner: "in ULTRAKILL a
  // column" - ours were 2 u crossed sprites at the stains, not its 16 u flames), an enemy's on it; added in linear light
  // over what's behind them (AddedOver - the light where the nearest is); an enemy's Glow, its colour at its alpha as a
  // blend in linear light would put it over that light, added; a light on the nearest few burning enemies (FireSimple
  // has none)
  {
    Batch b, bGlow;
    const FLOAT3D vEye = apr->pr_ViewerPlacement.pl_PositionVector;
    const FLOAT fVoxel = VOXEL * u;
    // (the burning stains by voxel: each voxel's biggest)
    std::map<__int64, FLOAT> mapVoxels;
    for (size_t i = 0; i < _ast.size(); i++) {
      const Stain &s = _ast[i];
      if (s.tmBurn < 0.0f) continue;
      const FLOAT fAge = (FLOAT)(tmNow - s.tmBurn);
      if (fAge < 0.0f || fAge > BURN_TIME + OUT_TIME) continue;
      FLOAT &fSize = mapVoxels[VoxelKey(s.vAt, fVoxel)];
      fSize = Max(fSize, fAge < BURN_TIME ? 1.0f : 1.0f - (fAge - BURN_TIME) / OUT_TIME);
    }
    std::vector<Fire> afi;
    for (std::map<__int64, FLOAT>::const_iterator it = mapVoxels.begin(); it != mapVoxels.end(); ++it) {
      if (it->second <= 0.0f) continue;
      Fire fi;
      fi.vRoot = VoxelMiddle(it->first, fVoxel) + FLOAT3D(0, VOXEL_FIRE_UP * u, 0);
      fi.fScale = VOXEL_FIRE_SCALE * it->second * u;
      fi.ulSeed = (ULONG)(it->first ^ (it->first >> 32));
      fi.bGlow = FALSE;
      afi.push_back(fi);
    }
    _ctVoxelsBurning = (ULONG)afi.size();
    std::vector<FLOAT3D> avLit;
    for (std::map<ULONG, Oiled>::iterator it = _mapEnemies.begin(); it != _mapEnemies.end(); ++it) {
      const Oiled &o = it->second;
      if (!o.bBurning && !o.bFading) continue;
      CEntity *penE = physics::FindEntity(it->first);
      if (penE == NULL) continue;
      FLOATaabbox3D box;
      penE->GetBoundingBox(box);
      const FLOAT3D vSize = box.Size();
      FLOAT fScale = Min(vSize.Length() * ENEMY_PART / u, ENEMY_FIRE_MAX);
      if (!o.bBurning) {
        fScale *= powf(ENEMY_FADE, floorf((FLOAT)((tmNow - o.tmOut) / ENEMY_FADE_EVERY)));
        if (fScale < ENEMY_FIRE_GONE) continue;
      }
      // (its parts, where it's drawn this frame)
      const FLOAT3D vMid = box.Center() + penE->GetLerpedPlacement().pl_PositionVector - penE->GetPlacement().pl_PositionVector;
      const INDEX iWide = vSize(1) >= vSize(3) ? 1 : 3;
      for (INDEX iRow = 0; iRow < 3; iRow++) {
        for (INDEX iSide = 0; iSide < 2; iSide++) {
          Fire fi;
          fi.vRoot = vMid;
          fi.vRoot(2) += (iRow - 1) * vSize(2) / 3.0f;
          fi.vRoot(iWide) += (iSide - 0.5f) * vSize(iWide) / 2.0f;
          fi.fScale = fScale * u;
          fi.ulSeed = it->first * 2654435761UL + iRow * 2 + iSide;
          fi.bGlow = iRow == 1 && iSide == 0;
          afi.push_back(fi);
        }
      }
      if (o.bBurning && avLit.size() < 6) avLit.push_back(box.Center());
    }
    _ctFiresDrawn = (ULONG)afi.size();
    if (!afi.empty()) {
      size_t iNear = 0;
      for (size_t i = 1; i < afi.size(); i++) {
        if ((afi[i].vRoot - vEye).Length() < (afi[iNear].vRoot - vEye).Length()) iNear = i;
      }
      static particles::LightCache lcFire;
      FLOAT afL[3] = { 1, 1, 1 };
      particles::CachedLight(pdp, apr, afi[iNear].vRoot + FLOAT3D(0, FIRE_QUAD_UP * afi[iNear].fScale, 0), lcFire, afL);
      FLOAT afC[4] = { FIRE_RGB[0], FIRE_RGB[1], FIRE_RGB[2], 1.0f };
      particles::AddedOver(afC, afL);
      UBYTE aubFire[4] = { ToByte(afC[0]), ToByte(afC[1]), ToByte(afC[2]), 255 };
      // (us_iFireLook 1: blended over what's behind - its own orange kept over Sam's light skies, where ULTRAKILL's added
      // light turns pink-white; the owner's choice to make)
      if (us_iFireLook == 1) {
        aubFire[0] = 255; aubFire[1] = 115; aubFire[2] = 13; aubFire[3] = 230;
      }
      UBYTE aubGlow[3];
      for (INDEX k = 0; k < 3; k++) {
        const FLOAT fBack = Clamp(afL[k] * 0.4f, 0.0f, 1.0f);
        const FLOAT fLin = particles::ToLinear(fBack) * (1.0f - GLOW_RGBA[3]) + particles::ToLinear(GLOW_RGBA[k]) * GLOW_RGBA[3];
        aubGlow[k] = ToByte(Max(particles::ToScreen(fLin) - fBack, 0.0f));
        // (us_iUkLooks: blended in the screen's values, as ULTRAKILL's)
        if (particles::us_iUkLooks) aubGlow[k] = ToByte(Max((GLOW_RGBA[k] - fBack) * GLOW_RGBA[3], 0.0f));
      }
      for (size_t i = 0; i < afi.size(); i++) {
        FireQuad(b, aprC, afi[i], vEye, tmNow, aubFire);
        if (afi[i].bGlow) GlowQuad(bGlow, aprC, afi[i], vEye, aubGlow);
      }
      bGlow.Draw(afProj, afRange, TexGL(_txGlow2, "sprite_glow.tga", true), 1);
      b.Draw(afProj, afRange, TexGL(_txFire, "fire1_64.tga", true), us_iFireLook == 1 ? 2 : 1);
    }
    // (their lights: moved to the fires seen, the rest let go)
    for (INDEX k = 0; k < 6; k++) {
      if (k < (INDEX)avLit.size()) {
        if (_aiLights[k] != 0) lights::Move(_aiLights[k], avLit[k]);
        else _aiLights[k] = lights::Flash(avLit[k], 1.0f, 0.49f, 0.0f, 10.0f, 5.0f, lights::F_NONE, 0.0f, 0.3f);
      } else if (_aiLights[k] != 0) {
        lights::Kill(_aiLights[k]);
        _aiLights[k] = 0;
      }
    }
  }
  vmdraw::End();
};

void Reset(void) {
  if (_bSpraying) feel::Loop(feel::SND_GASLOOP, FALSE);
  feel::Loop(feel::SND_FIRE, FALSE);
  _awb.clear();
  _adr.clear();
  _ast.clear();
  _mapEnemies.clear();
  _mapZoneHurt.clear();
  _fFuel = 1.0f;
  _bSpraying = FALSE;
  _iDropsFx = 0;   // (the particles' own reset takes it)
  _tmStarStop = -1000.0f;
  _tmPlayerHurt = -1000.0f;
  _iOldest = 0;
  for (INDEX k = 0; k < 6; k++) {
    if (_aiLights[k] != 0) lights::Kill(_aiLights[k]);
    _aiLights[k] = 0;
  }
};

CTString Status(void) {
  INDEX ctBurning = 0, ctOiled = 0, ctBurningE = 0;
  for (size_t i = 0; i < _ast.size(); i++) if (_ast[i].tmBurn >= 0.0f) ctBurning++;
  for (std::map<ULONG, Oiled>::const_iterator it = _mapEnemies.begin(); it != _mapEnemies.end(); ++it) {
    if (it->second.fFuel > 0.0f) ctOiled++;
    if (it->second.bBurning) ctBurningE++;
  }
  return CTString(0, "gasoline %s: fuel %.2f%s; %u drops (%u flying), %u stains made (%u now, %d burning), %u onto enemies "
    "(%d gasolined, %d burning), %u lit, %u enemy burns (%u put out by water), %u fire zone hurts, player hurt %u times; "
    "%u fires drawn (%u voxels); lit in water: %u explosions, %u gone; last: %s",
    us_bGasoline ? "on" : "off", _fFuel, _bSpraying ? " (spraying)" : "", _ctDrops, (ULONG)_adr.size(), _ctStains,
    (ULONG)_ast.size(), ctBurning, _ctOnEnemies, ctOiled, ctBurningE, _ctIgnited, _ctEnemyBurns, _ctPutOut, _ctZoneHurts,
    _ctHurts, _ctFiresDrawn,
    _ctVoxelsBurning, _ctWetBlasts, _ctWetGone, _strLast.str_String);
};

}

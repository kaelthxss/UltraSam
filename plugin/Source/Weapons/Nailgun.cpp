/* UltraSam - ULTRAKILL's nailgun. See Nailgun.h. */
#include "StdH.h"
#include "GameTime.h"
#include "RealTime.h"
#include "Aim.h"
#include "HitLog.h"
#include "Knockback.h"
#include "Nailgun.h"
#include "Fist.h"
#include "DualWield.h"
#include "UsWeapons.h"
#include "Viewmodel.h"
#include "VmDraw.h"
#include "Feel.h"
#include "Style.h"
#include "Particles.h"
#include "Player.h"
#include "SBridge.h"
#include "Sweep.h"
#include "Blood.h"
#include "Beams.h"
#include "Lights.h"
#include "UsMove.h"
#include "Usmd.h"
#include "Tga.h"
#include "Coins.h"
#include "Water.h"
#include "Damage.h"
#include <vector>
#include <stdlib.h>

namespace nailgun {

INDEX us_bNailgun = TRUE;
// (2026-11-04: 75 nails round a magnet 0.65 ms a frame, 2.4 at worst - every one built behind the view too, and drawn by
// itself: its own draw, two buffers made for it)
INDEX us_bNailBatch = TRUE;

static const FLOAT U = 1.9f / 2.9f;   // m in a unit (D-013)
static const FLOAT NAIL_SPEED = 200.0f, GRAVITY = 40.0f;          // u/s, u/s^2
static const FLOAT NAIL_RADIUS = 0.25f;                           // u: a saw's sweep (its OverlapSphere 0.5 for enemies, halved)
// (a plain nail's: its prefab's CapsuleCollider r 0.16 u - ours swept 0.25; the audit, 2026-12-01. A nailbomb's switches on
// a trigger sphere of 0.96 u on enemies alone (Magnet.Launch) - not here yet: one sweep meets the world and enemies alike)
static const FLOAT NAIL_PLAIN_R = 0.16f;
// (a nailbomb's nails: AddForce(strength x 10) on 0.2 of mass in one step - 120 u/s; each to an enemy within 5 u of its
// way out in 100 u - its SphereCast)
static const FLOAT BURST_SPEED = 120.0f, BURST_AIM_R = 5.0f, BURST_AIM_LEN = 100.0f;
static const FLOAT NAIL_LIFE = 5.0f, NAIL_LIFE_MAGNET = 60.0f;    // s: RemoveTime, MasterRemoveTime
static const FLOAT SAW_LIFE_X = 3.0f;     // a sawblade's RemoveTime that many times a nail's (its removeTimeMultiplier)
static const FLOAT MAGNET_SPEED = 100.0f, MAGNET_LIFE = 12.0f, MAGNET_RADIUS = 25.0f;   // its Harpoon, its TimeBomb, its Sphere
// the weight a magnet holds (its prefab's maxWeight) - each one touching its field (its connectedMagnets) as much more;
// past it, it goes (its TimeBomb destroyed). A nail's own (its Rigidbody's mass): 0.2; a saw the Attractor's
// (NailAltFodder) 1, the JumpStart's (NailAlt) 0.5, the Overheat's heated (NailAltHeated) 3 - at most 75 nails a magnet
static const FLOAT MAGNET_WEIGHT = 15.0f;
// The Harpoon as measured in ULTRAKILL itself (2026-12-02, work/night_1201/magnet_uk.py - its colliders in the world): its
// field - its Magnet, on its Sphere - 1.35 u ahead of its root (its model's origin); its trigger a box 0.3 wide from its
// root 4 u on - the world or an enemy in it stops it (its OnTriggerEnter): so stuck, it stands out of a wall its trigger's
// length, its field 2.65 u off it; its Cube - what a beam meets (the Limb layer, its Breakable) - a box 0.6 wide from
// 0.2 u behind its root 4.5 u on. Ours till then: its field at the wall, its model mostly in it.
static const FLOAT MAGNET_TOUCH = 1.35f;  // u: its field ahead of its root
static const FLOAT HARPOON_TRIGGER = 4.0f, HARPOON_TRIGGER_HALF = 0.15f;     // u
static const FLOAT HARPOON_CUBE_BACK = 0.2f, HARPOON_CUBE_LEN = 4.5f, HARPOON_CUBE_HALF = 0.3f;   // u
static const FLOAT MAGNET_UNSTUCK = 5.0f;  // s: a magnet never stuck gone so long after its shot (its DestroyIfNotHit)
static const INDEX MAX_NAILS = 600;
static const FLOAT UK_FIXED_STEP = 0.008f;   // s: ULTRAKILL's physics step (its TimeManager's Fixed Timestep)
static const FLOAT HELD_SHOOT = 0.04f;   // s: its Shoot no further in while held - the Attractor's interval

// Their trails - each prefab's TrailRenderer: added, its alpha at it down to none at the tail, its width x its curve (1 at
// it to 0 at the tail - the magnet's even), its colour from its own at it to the tail's; a point lives so long. Ours took
// none but the nails' (0.015 s of their way, a guess): the owner, 2026-10-26 - "the saws have a trail, the magnet has a
// trail, the hot saw its own". Its points: where it was at each tick's start and end, each turn round a magnet between.
enum TrailLook { TL_NAIL = 0, TL_NAIL_FODDER, TL_NAIL_HOT, TL_SAW, TL_SAW_FODDER, TL_SAW_HOT, TL_MAGNET };
struct TrailLookData { FLOAT fLife, fWidth, fAlpha; BOOL bEven; UBYTE aubHead[3], aubTail[3]; };
static const TrailLookData _atl[7] = {
  { 0.25f, 0.2f, 0.49f, FALSE, { 255, 255, 255 }, { 255, 255, 255 } },  // Nail: the Overheat's and the JumpStart's nails
  { 0.25f, 0.2f, 0.49f, FALSE, { 64, 231, 255 }, { 64, 231, 255 } },    // NailFodder: the Attractor's
  { 1.0f, 0.4f, 0.686f, FALSE, { 255, 151, 0 }, { 255, 151, 0 } },      // NailHeated: burning out
  { 0.5f, 2.0f, 0.49f, FALSE, { 128, 128, 128 }, { 255, 255, 255 } },   // NailAlt: the Overheat's and the JumpStart's saws
  { 0.5f, 2.0f, 0.49f, FALSE, { 0, 223, 255 }, { 255, 255, 255 } },     // NailAltFodder: the Attractor's saws
  { 0.5f, 3.0f, 0.49f, FALSE, { 255, 151, 0 }, { 255, 255, 255 } },     // NailAltHeated: the super saw
  { 1.0f, 0.5f, 0.49f, TRUE, { 0, 223, 255 }, { 255, 255, 255 } },      // Harpoon: the magnet
};
static const INDEX TRAIL_POINTS = 48;
static const FLOAT TRAIL_CORE = 0.75f;   // its middle this much of the way to white (by eye, from ULTRAKILL's frames)
struct Trail {
  FLOAT3D av[TRAIL_POINTS];   // m
  FLOAT atm[TRAIL_POINTS];    // when it was there: its step's time (its place before a tick the tick's, after it the next's)
  INDEX ct, iNext;
};
static FLOAT _tmStep = 0.0f;  // the last step's time (drawn between it and a tick on)

static void TrailClear(Trail &t) { t.ct = 0; t.iNext = 0; };
static INDEX TrailIndex(const Trail &t, INDEX k) { return (t.iNext + TRAIL_POINTS - t.ct + k) % TRAIL_POINTS; };
static void TrailAdd(Trail &t, const FLOAT3D &v, FLOAT tm) {
  t.av[t.iNext] = v;
  t.atm[t.iNext] = tm;
  t.iNext = (t.iNext + 1) % TRAIL_POINTS;
  t.ct = Min(t.ct + 1, TRAIL_POINTS);
};
// a step begun from v: its place then (the time gone back - a save loaded: anew)
static void TrailStart(Trail &t, const FLOAT3D &v, FLOAT tm) {
  if (t.ct > 0 && t.atm[TrailIndex(t, t.ct - 1)] > tm + 0.001f) TrailClear(t);
  if (t.ct == 0 || t.atm[TrailIndex(t, t.ct - 1)] < tm - 0.001f) TrailAdd(t, v, tm);
};

struct Nail {
  FLOAT3D vPos, vPrev, vVel;   // m, m/s
  FLOAT tmBorn;
  FLOAT fDamage;
  BOOL bHeated, bMagnet;
  INDEX iState;      // 0 flying, 1 stuck in the world, 2 stuck in an enemy
  ULONG ulEnemy;
  FLOAT3D vRel;      // stuck in an enemy: its place in his own space
  FLOAT3D vAlong;    // stuck: the way it flew
  FLOAT fBounces;    // its hitAmount: a magnet's nail 0.1 a wall; a saw 1 an enemy, 0.25 a wall (0.1 by a magnet)
  INDEX iTurn;       // its magnetRotationDirection: -1 or 1
  BOOL bSaw, bToNormal;   // a sawblade (through enemies, off walls); off a wall straight out (the super saw's)
  BOOL bChainsaw;    // Sawed-On's saw its chain snapped by the Knuckleblaster (ChainsawBlade)
  INDEX iMulti;      // a saw's hits on an enemy at once (its multiHitAmount)
  ULONG ulLast;      // a saw's last enemy - not again for 0.15 s (its sameEnemyHitCooldown)
  FLOAT tmLast;
  FLOAT fAhead;      // s of its way to fly with its first step - its shot that far into the tick (swept with it)
  ULONG ulBurst;     // a magnet's nailbomb it burst out of (0 none) - an enemy hit once a burst
  FLOAT fBurstMul = 1.0f;   // ...its damage x this at the hit (its originalNailCount / 2: not kept on the nail - caught again, plain)
  particles::LightCache lc;   // its light (D-025), read when stale
  INDEX iLook;       // its trail's (TrailLook)
  Trail tr;
  INDEX iLight;      // the super saw's own light (its Point Light) - 0 none
  FLOAT fMass;       // its weight on a magnet (MAGNET_WEIGHT)
  FLOAT tmHeld;      // a magnet's field held it last then (bMagnet) - its RemoveTime again from its letting go
  BOOL bPunchable = FALSE;   // a saw off a wall or in a magnet's field once: the Feedbacker punches it on (its punchable)
  FLOAT tmPunched = -100.0f; // punched then (its punchedTimer: 3 s)
  FLOAT fPunchDist = 0.0f;   // ...its magnet that far off then: straight on till it's farther (its punchDistance)
};
struct Magnet {
  FLOAT3D vPos, vPrev, vVel;
  FLOAT tmBorn;
  FLOAT fBeep;       // s to its next beep
  INDEX iState;      // 0 flying, 1 stuck in the world, 2 in an enemy
  ULONG ulEnemy;
  FLOAT3D vRel;
  FLOAT fWear;       // its health spent (DamageMagnet: 3 and it breaks)
  FLOAT tmStuck;     // in an enemy since (the newest one a rocket's way)
  FLOAT tmArmed;     // its TimeBomb counting down since (it stuck: in the world or an enemy) - -1 flying
  FLOAT3D vFwd;      // the way it flies - its velocity's, as its LookAt (its model along it)
  FLOAT3D vRootOff;  // its root (its model, its Cube, its trail) from its field: -vFwd x 1.35 u; in an enemy where it
                     // stopped, its field moved to his middle (its magnet.transform.position = other.bounds.center)
  particles::LightCache lc;
  Trail tr;
  FLOAT fWeight;     // the nails' and saws' in its field now (MAGNET_WEIGHT)
  BOOL bOverload;    // over its weight - it goes
  ULONG ulID;        // ours, for its zaps on their way (MagnetZap)
  FLOAT tmRelay;     // a zap through it began then - its beenZapped 1.25 s from it (Magnet.Zap)
  FLOAT3D vShot;     // the eyes it was shot from: its first step's trigger looks from there (bShot) - a body nearer than its root
  BOOL bShot = FALSE;
};
static std::vector<Nail> _anl;
static std::vector<Magnet> _amg;
static ULONG _ulMagnetIDs = 0;
static FLOAT3D Root(const Magnet &m) { return m.vPos + m.vRootOff; };
// the JumpStart's zapper (its Zapper - D-024, its numbers): shot from the eyes at 100 u/s, falling by the player's
// gravity, on a cable from the gun (its ZapperPosition; the player when it's put away) held to 15 u while it flies (its
// joint's limit, maxDistance less 5); the world met - broken; an enemy within its 1 u (its trigger) - caught: on a small
// one in his middle, on a big one where it met him, its prongs closed; then its charge to 5 (1 a second), its pulse
// running down the cable faster as it grows, and its zap (10, exploding him) - or his death zaps it at once. Caught, its
// cable over 20 u or out of sight - its warnings, broken in 1 s (0.5 s out of sight). Its charge (the weapon's) back in
// 5 s after a zap only; one broken - another at once.
// A sawblade through him (each pass): its zap 0.5 more, its charge 0.5 on - at 5 it zaps (ZapBoost).
struct Zapper {
  BOOL bOn, bAttached, bBlocked;
  FLOAT3D vPos, vPrev, vVel, vRel;   // m; caught - its place in his space
  FLOAT3D vFwd, vFwdRel;             // its way (its model's forward): flying, in the world; caught, in his space
  ULONG ulEnemy;
  FLOAT fCharge, fChargePrev, fBreak, fDist;   // its charge, its breakTimer, its cable's length (m)
  FLOAT fBoost;                      // its zap over its 10: the saws' through him (0.5 each)
  FLOAT tmCaught;                    // when it caught him
  INDEX iLight;                      // its orb's light
  FLOAT fSparkNext;                  // s to its orb's next lightning sprite
};
static Zapper _zp = { FALSE, FALSE, FALSE };
static ULONG _ctZaps = 0, _ctZapBreaks = 0, _ctZapCaught = 0, _ctZapSnaps = 0, _ctZapBoosts = 0;
static const FLOAT ZAP_SPEED = 100.0f, ZAP_MAX = 20.0f, ZAP_DAMAGE = 10.0f;
static const FLOAT ZAP_CATCH = 1.0f;     // u: its trigger's radius (enemies)
static const FLOAT ZAP_SOLID = 0.25f;    // u: its box (0.5 x 0.5 x 0.25) against the world
static const FLOAT ZAP_BIG = 4.0f;       // m: an enemy this tall or more one of its bigEnemies (caught where it met him)
// its orb's lightning (its ParticleSystem: 15 a second, each 0.2 s, 1 to 1.5 u, turned any way)
struct ZapSpark { FLOAT tmBorn, fSize, fAngle; };
static std::vector<ZapSpark> _azs;
static void ZapBreak(CEntity *pen, BOOL bZapped);

// its state (WeaponCharges' and its own): heat, heat sinks, burning out, its cooldown (s), the Attractor's nails and
// magnets, the barrels' spin
static FLOAT _fHeat = 0.0f, _fSinks = 2.0f, _fCool = 0.0f, _fAmmo = 100.0f, _fMagnets = 3.0f, _fZap = 5.0f, _fSpin = 0.0f;
static BOOL _bBurnOut = FALSE, _bShotOk = FALSE, _bInHand = FALSE, _bTicked = FALSE, _bFireWas = FALSE;
static BOOL _bFireKeyWas = FALSE;   // its trigger held - the key itself, shot or not (its Fire1.IsPressed)
static FLOAT _fDrawn = 1000.0f;   // s since it was drawn (its canShoot: Tick)
static INDEX _iVariant = V_MAGNET;
// its alternatives (the sawblade launchers): in hand now; the Attractor's saws (10, +0.5 a second), the Overheat's heat
// sink (1 - naiSawHeatsinks)
static BOOL _bSaw = FALSE;
static FLOAT _fSaws = 10.0f, _fSawSinks = 1.0f;
static ULONG _ctSaws = 0, _ctSuperSaws = 0;
static ULONG _ctFired = 0, _ctHits = 0, _ctStuck = 0, _ctMagnets = 0, _ctBurnOuts = 0, _ctBeeps = 0, _ctMagnetEnds = 0;
static ULONG _ctOverloads = 0;   // magnets gone over their weight (MAGNET_WEIGHT)
static ULONG _ctChainsaws = 0;   // Sawed-On's saws turned into sawblades (ChainsawBlade)
static ULONG _ctMagnetsStuck = 0, _ctSlamBreaks = 0;
static CTString _strLast = "none";

INDEX us_bTestNailLog = FALSE;

static FLOAT Rnd(FLOAT f0, FLOAT f1) { return f0 + (f1 - f0) * (rand() / (FLOAT)RAND_MAX); };
static BOOL IsMonster(CEntity *pen) {
  return pen != NULL && UsBody(pen) && UsEnemy(pen);
};
static CEntity *Find(CWorld *pwo, ULONG ul) {
  if (pwo == NULL || ul == 0) return NULL;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    if (iten->en_ulID == ul) return (iten->GetFlags() & ENF_DELETED) ? NULL : &*iten;
  }
  return NULL;
};

// (its rate now: hundredths of a second a nail - Update's currentFireRate)
static FLOAT RateNow(void) {
  static const FLOAT FIRE_RATE = 4.0f;
  if (_bSaw) {
    // (the sawblade launchers' fireRate 24; the JumpStart's twice it with no zapper out - with one, as its nails': 3.5
    // more, less its heat x 3.5 - its heat 1 while the zapper's on an enemy (a saw a 0.24 s), 0.33 flying (ours had it
    // twice always: half its saws into a zapped one); the Overheat's x 65 over half heat)
    static const FLOAT SAW_RATE = 24.0f;
    if (_iVariant == V_ZAP) return _zp.bOn ? SAW_RATE + 3.5f - _fHeat * 3.5f : SAW_RATE * 2.0f;
    if (_iVariant == V_MAGNET) return SAW_RATE + 3.5f - _fHeat * 3.5f;
    if (_bBurnOut) return 3.0f;
    if (_fSawSinks >= 1.0f) return _fHeat < 0.5f ? SAW_RATE : SAW_RATE + (_fHeat - 0.5f) * 65.0f;
    return SAW_RATE + 50.0f;
  }
  if (_iVariant != V_HEAT) return FIRE_RATE + 3.5f - _fHeat * 3.5f;
  if (_bBurnOut) return FIRE_RATE - 2.5f;
  if (_fSinks >= 1.0f) return _fHeat < 0.5f ? FIRE_RATE : FIRE_RATE + (_fHeat - 0.5f) * 7.0f;
  return FIRE_RATE + 10.0f;
};

// a vector turned about an axis (degrees)
static FLOAT3D Turned(const FLOAT3D &v, const FLOAT3D &vAxis, FLOAT fDeg) {
  const FLOAT c = Cos(fDeg), s = Sin(fDeg);
  return v * c + (vAxis * v) * s + vAxis * ((vAxis % v) * (1.0f - c));
};

// a nail fired: from a unit before the eyes (from the eyes point-blank: Muzzle), its spread's turn (each way up to a third of
// it), tmAhead s of its way flown with its first step - swept: put that far ahead at once, it passed through whatever was
// between, up to 7 m of it (the first shot after a pause a whole tick's; the JumpStart's saws, one a 0.48 s, any part of it -
// the owner's "its damage short", 2026-11-03)
static void Fire(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir, FLOAT fSpread, BOOL bHeated, FLOAT tmAhead) {
  FLOAT3D vRight = vDir * FLOAT3D(0, 1, 0);
  if (vRight.Length() < 0.01f) vRight = FLOAT3D(1, 0, 0);
  vRight.SafeNormalize();
  const FLOAT3D vUp = vRight * vDir;
  FLOAT3D v = Turned(vDir, vUp, Rnd(-fSpread, fSpread) / 3.0f);
  v = Turned(v, vRight, Rnd(-fSpread, fSpread) / 3.0f);
  v.SafeNormalize();
  if ((INDEX)_anl.size() >= MAX_NAILS) _anl.erase(_anl.begin());
  Nail n;
  n.vVel = v * (NAIL_SPEED * U);
  n.vPos = n.vPrev = sweep::Muzzle(pen, vEyes, vDir, U, (_bSaw ? NAIL_RADIUS : NAIL_PLAIN_R) * U);
  n.fAhead = tmAhead;
  n.tmBorn = _pTimer->CurrentTick() - tmAhead;
  n.fDamage = _iVariant == V_MAGNET && !bHeated ? 0.205f : 0.185f;
  n.bHeated = bHeated;
  n.bMagnet = FALSE;
  n.iState = 0;
  n.ulEnemy = 0;
  n.fBounces = 3.9f;
  n.iTurn = rand() % 2 ? 1 : -1;
  n.bSaw = _bSaw;
  n.bToNormal = FALSE;
  n.bChainsaw = FALSE;
  n.iMulti = 1;
  n.ulLast = 0;
  n.tmLast = -100.0f;
  n.ulBurst = 0;
  n.fBurstMul = 1.0f;
  n.iLook = _bSaw ? (_iVariant == V_MAGNET ? TL_SAW_FODDER : TL_SAW) : bHeated ? TL_NAIL_HOT :
    _iVariant == V_MAGNET ? TL_NAIL_FODDER : TL_NAIL;
  TrailClear(n.tr);
  n.iLight = 0;
  n.fMass = 0.2f;
  n.tmHeld = -1.0f;
  if (_bSaw) {
    // (its saws: NailAlt 0.6 and 2.9 hits, the Attractor's NailAltFodder 0.75 and 3.9; the Overheat's by its heat -
    // 3 cold to 1 hot, with a heat sink; the JumpStart's one)
    n.fDamage = _iVariant == V_MAGNET ? 0.75f : 0.6f;
    n.fBounces = _iVariant == V_MAGNET ? 3.9f : _iVariant == V_HEAT && _fSawSinks >= 1.0f ? 3.0f - 2.0f * _fHeat : 1.0f;
    n.fMass = _iVariant == V_MAGNET ? 1.0f : _iVariant == V_HEAT && bHeated ? 3.0f : 0.5f;
  }
  _anl.push_back(n);
  _ctFired++;
};

void ChainsawBlade(CEntity *pen, const FLOAT3D &vAt, const FLOAT3D &vVel) {
  if ((INDEX)_anl.size() >= MAX_NAILS) _anl.erase(_anl.begin());
  Nail n;
  n.vPos = n.vPrev = vAt;
  n.vVel = vVel;
  n.fAhead = 0.0f;
  n.tmBorn = _pTimer->CurrentTick();
  n.fDamage = 1.5f;
  n.bHeated = FALSE;
  n.bMagnet = FALSE;
  n.iState = 0;
  n.ulEnemy = 0;
  n.fBounces = 5.9f;
  n.iTurn = rand() % 2 ? 1 : -1;
  n.bSaw = TRUE;
  n.bToNormal = FALSE;
  n.bChainsaw = TRUE;
  n.iMulti = 1;
  n.ulLast = 0;
  n.tmLast = -100.0f;
  n.ulBurst = 0;
  n.fBurstMul = 1.0f;
  n.iLook = TL_SAW;
  TrailClear(n.tr);
  n.iLight = 0;
  n.fMass = 5.0f;
  n.tmHeld = -1.0f;
  _anl.push_back(n);
  _ctChainsaws++;
  _strLast.PrintF("a chainsaw's chain snapped: on as a saw at %.0f u/s", vVel.Length() / U);
  US_LOG(SB_TAG " nailgun %s\n", _strLast.str_String);
};

// its muzzle flash at its next barrel's ShootPoint (left and right in turn - before the eyes as they hang in its camera:
// 0.59 / 0.21 right, 0.51 down, 2.35 ahead of ULTRAKILL's units): its NailgunMuzzleFlash - its sprite 0.32 x 3 x 8 u,
// shrinking and fading 37.5 a second, an orange light of 10 u fading out by 200 a second; burning out NailgunMuzzleFlash
// 2 - twice its size, 0.75 of it seen, its light 15 u. The sawblade launchers' at their one Shootpoint (0.5 right, 0.55
// down, 2.19 ahead): a saw's NailgunMuzzleFlash 3 - the revolver's star (sprite_muzzleflash) 0.32 x 3 x 8 u at 25 a
// second, its light as the nails'; the super saw's 4 - the nailgun's star twice that at 25 a second, its light 15 u
// fading 75 a second (ours gave the saws burning out's flash and the super saw none - the owner, 2026-10-26)
enum Flash { FL_NAIL = 1, FL_BURN, FL_SAW, FL_SUPER };
static INDEX _iBarrel = 0;
static void MuzzleFlash(CEntity *pen, INDEX iFlash) {
  _iBarrel = (_iBarrel + 1) % 2;
  const CPlacement3D plView = aim::Seen(pen, TRUE);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  const FLOAT u = usmove::_settings.fUnit;
  // (a Dual Wield copy's: its own barrel - DualWield.h)
  const BOOL bSaw = iFlash == FL_SAW || iFlash == FL_SUPER;
  const FLOAT3D vAt = plView.pl_PositionVector + (bSaw ? FLOAT3D(dualwield::Right(0.5f) * u, -0.55f * u, -2.19f * u) :
    FLOAT3D(dualwield::Right(_iBarrel == 0 ? 0.59f : 0.21f) * u, -0.51f * u, -2.35f * u)) * m;
  if (iFlash == FL_SAW) {
    beams::Flash(vAt, "muzzleflash.tga", 0.32f * 3.0f * 8.0f, 25.0f, 1.0f);
    lights::Flash(vAt, 1.0f, 0.3f, 0.0f, 10.0f, 10.0f, lights::F_RANGE, 200.0f, 0.1f);
  } else if (iFlash == FL_SUPER) {
    beams::Flash(vAt, "muzzleflashnailgun.tga", 0.32f * 6.0f * 8.0f, 25.0f, 1.0f);
    lights::Flash(vAt, 1.0f, 0.3f, 0.0f, 15.0f, 15.0f, lights::F_RANGE, 75.0f, 1.0f);
  } else {
    const BOOL bBig = iFlash == FL_BURN;
    beams::Flash(vAt, "muzzleflashnailgun.tga", 0.32f * (bBig ? 6.0f : 3.0f) * 8.0f, 37.5f, bBig ? 0.75f : 1.0f);
    lights::Flash(vAt, 1.0f, 0.3f, 0.0f, bBig ? 15.0f : 10.0f, bBig ? 15.0f : 10.0f, lights::F_RANGE, bBig ? 150.0f : 200.0f, 0.1f);
  }
};

static void Shoot(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir, FLOAT tmAhead) {
  // (a Dual Wield copy's shot: its nail, its flash, its sound - the gun's nails spent, its heat, its clip, its shake the
  // gun's own)
  const BOOL bCopy = dualwield::CopyNow() >= 0;
  // (the Attractor's nails: none left - its no-ammo click, its last-shot sound after a nail)
  if (!bCopy && _iVariant == V_MAGNET && (_bSaw ? _fSaws : _fAmmo) < 0.5f) {
    feel::Play(_bShotOk ? feel::SND_NAILLAST : feel::SND_NAILEMPTY);
    _bShotOk = FALSE;
    _fCool += RateNow() / 100.0f;
    return;
  }
  if (!bCopy && _iVariant == V_MAGNET) {
    if (_bSaw) _fSaws = Max(_fSaws - 1.0f, 0.0f);
    else _fAmmo = Max(_fAmmo - 1.0f, 0.0f);
  }
  if (!bCopy) _bShotOk = TRUE;
  FLOAT fSpread = _iVariant == V_HEAT ? 20.0f : 10.0f;
  if (_bBurnOut) fSpread *= 2.0f;
  // (the saws: none but the Overheat's - 45 burning out or with no heat sink, else from a quarter of its heat on)
  if (_bSaw) fSpread = _iVariant != V_HEAT ? 0.0f : (_bBurnOut || _fSawSinks < 1.0f) ? 45.0f : 45.0f * Max(0.0f, _fHeat - 0.25f);
  Fire(pen, vEyes, vDir, fSpread, _bBurnOut, tmAhead);
  MuzzleFlash(pen, _bSaw ? FL_SAW : _bBurnOut ? FL_BURN : FL_NAIL);
  if (us_bTestNailLog) {
    US_LOG(SB_TAG " nail shot: game %.3f, real %.3f\n", _pTimer->CurrentTick() + tmAhead,
      realtime::Now());
  }
  if (_bSaw && !bCopy) {
    _ctSaws++;
    if (_iVariant == V_HEAT && _fSawSinks >= 1.0f) _fHeat = Min(_fHeat + 0.125f, 1.0f);
  }
  // (its muzzle flash's sound - its RandomPitch: 1 +-0.1; the Overheat with no heat sink softer and 0.75. Burning out:
  // its muzzleFlash2's RandomPitch - 1.1 +-0.05, its nailgunOverheatFix randomizing it at its Start, after the Nailgun's
  // SetPitch(2): heard at 1.1, not 2 - ours an octave up, the tester's "its sound goes wrong with the alternate fire",
  // 2026-11-21. The sawblade launchers' own - PlasmaFire, 0.45, 1.5 +-0.1, its heat not in it (altVersion); ours played
  // the nails' shot for saws too)
  if (_bSaw) feel::PlayAt(feel::SND_SAWSHOT, 1.0f, 1.0f + Rnd(-0.1f, 0.1f) / 1.5f);
  else if (_bBurnOut) feel::PlayAt(feel::SND_NAILSHOT, 1.0f, 1.1f + Rnd(-0.05f, 0.05f));
  else if (_iVariant == V_HEAT && _fSinks < 1.0f) feel::PlayAt(feel::SND_NAILSHOT, 0.25f / 0.65f, 0.75f);
  else feel::PlayAt(feel::SND_NAILSHOT, 1.0f, 1.0f + Rnd(-0.1f, 0.1f));
  // (its Shoot trigger: its Shoot clip from its start each shot - every variant's recoil, the owner 2026-10-21: "the
  // blue and the red ones are just still"; the viewmodel's second layer, its weight in Tick)
  if (bCopy) return;
  viewmodel::PlayLayer("Shoot", tmAhead);
  feel::ShakeUk(_bBurnOut ? 0.35f : 0.1f);
};

// (Dual Wield's copies' nails - DualWield.h: the shot again from the view now, the nailgun still in hand as it was -
// iSawAhead its saw (1) and its moment in the tick (ms, x2))
static void EchoNail(CEntity *pen, INDEX iVariant, INDEX iSawAhead) {
  if (!_bInHand || iVariant != _iVariant || (iSawAhead & 1) != (_bSaw ? 1 : 0)) return;
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  FLOAT3D vDir;
  AnglesToDirectionVector(plView.pl_OrientationAngle, vDir);
  Shoot(pen, plView.pl_PositionVector, vDir, (iSawAhead >> 1) / 1000.0f);
};

// (Dual Wield's copies' super saws: each copy's own SuperSaw, its delay on - as hot as the gun's (each copy heated with
// it), its heat sink and heat the gun's alone to spend)
static void EchoSuperSaw(CEntity *pen, INDEX iMulti, INDEX iVariant) {
  if (!_bInHand || iVariant != _iVariant || !_bSaw || _iVariant != V_HEAT) return;
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  FLOAT3D vDir;
  AnglesToDirectionVector(plView.pl_OrientationAngle, vDir);
  const BOOL bWas = _bBurnOut;
  _bBurnOut = TRUE;
  Fire(pen, plView.pl_PositionVector, vDir, 0.0f, TRUE, 0.0f);
  _bBurnOut = bWas;
  Nail &n = _anl.back();
  n.fDamage = 1.0f;
  n.fBounces = 20.9f;
  n.bToNormal = TRUE;
  n.iMulti = iMulti;
  n.iLook = TL_SAW_HOT;
  MuzzleFlash(pen, FL_SUPER);
  feel::PlayAt(feel::SND_ZAPSHOOT, 0.25f / 0.35f, 1.0f / 1.5f);
  feel::PlayAt(feel::SND_SAWSHOT, 1.0f, 1.0f + Rnd(-0.1f, 0.1f) / 1.5f);
  _ctSuperSaws++;
};

void Tick(CEntity *pen, INDEX iVariant, BOOL bSaw, BOOL bFireKey, BOOL bAltPress, const FLOAT3D &vEyes,
  const FLOAT3D &vDir) {
  const FLOAT dt = _pTimer->TickQuantum;
  // (drawn - out of the hand last tick, another variant, the launcher and back: its OnDisable's canShoot off till its
  // Equip clip's CanShoot event - 0.4463 s at x1.45 for the nailguns, 0.3002 s at x1 for the sawblade launchers; the
  // magnet and the zapper ungated. Ours fired on our 0.3 s after any swap - D-074, "all pauses as ULTRAKILL")
  if (!_bInHand || iVariant != _iVariant || bSaw != _bSaw) _fDrawn = 0.0f;
  if (iVariant != _iVariant || bSaw != _bSaw) {
    _iVariant = iVariant;
    _bSaw = bSaw;
    _bBurnOut = FALSE;
    feel::Loop(feel::SND_NAILSTEAM, FALSE);
  }
  _bInHand = TRUE;
  _bTicked = TRUE;
  const BOOL bCanShoot = _fDrawn + 0.001f >= (_bSaw ? 0.3002f : 0.4463f / 1.45f);
  _fDrawn = Min(_fDrawn + dt, 1000.0f);
  const BOOL bFire = bFireKey && bCanShoot;
  // its heat (Update): burning out or no heat sink - down 1 a second; firing - the variant's; else down 0.3
  if (_bBurnOut || (_iVariant == V_HEAT && (_bSaw ? _fSawSinks : _fSinks) < 1.0f)) {
    _fHeat = Max(_fHeat - dt, 0.0f);
    if (_bBurnOut && _fHeat <= 0.0f) {
      _bBurnOut = FALSE;
      feel::Loop(feel::SND_NAILSTEAM, FALSE);
    }
  } else if (bFire && (_fHeat < 1.0f || _iVariant == V_ZAP)) {
    if (_iVariant == V_ZAP) _fHeat = _zp.bOn && _zp.bAttached ? 1.0f : 0.33f;
    else if (_iVariant == V_MAGNET) _fHeat = 1.0f;
    else if (!_bSaw) _fHeat = Min(_fHeat + dt * 0.55f, 1.0f);
  } else if (!bFire && _fHeat > 0.0f) {
    // (the saws': 0.2 a second, 0.03 while its next is coming)
    _fHeat = Max(_fHeat - dt * (!_bSaw ? 0.3f : _fCool <= 0.0f ? 0.2f : 0.03f), 0.0f);
  }
  // the barrels' spin: 250 + heat x 2250 while firing, down 1000 a second
  _fSpin = bFire ? 250.0f + _fHeat * 2250.0f : Max(_fSpin - dt * 1000.0f, 0.0f);
  // (its animator: its base layer's Shoot on each shot - every variant's recoil (ours the viewmodel's second layer, while
  // it plays); its second layer its IDLE clip by UpdateAnimationWeight - the Overheat not burning out 0.9 with no heat
  // sink, else its heat x 0.6, the rest 0 (0.75 all at ULTRAKILL's middle position, not ours): the gun drawn back to rest
  // over its recoil - ours the Shoot's weight less it)
  const FLOAT fIdleW = _iVariant == V_HEAT && !_bBurnOut ? ((_bSaw ? _fSawSinks : _fSinks) < 1.0f ? 0.9f : _fHeat * 0.6f) : 0.0f;
  viewmodel::SetLayerWeight(1.0f - fIdleW);
  // (held firing, every variant as the Attractor: its Shoot no further in than its 0.04 s interval - a jerk back and
  // forth, its lift and swing once let go; the Overheat hot and the JumpStart fire every 0.06-0.08 s, their clip into
  // its swing each nail - the owner, 2026-10-21: the blue one's right)
  // (out of nails, held: no Shoot comes - its last one plays to its end, as ULTRAKILL's does; ours held it at the cap,
  // the gun stopped dead in its recoil - the tester, 2026-11-21: "the blue nailgun's animation cuts off as the nails
  // run out")
  viewmodel::SetLayerCap(bFire && !_bSaw && _bShotOk ? HELD_SHOOT : 0.0f);
  // (its Spin components - the nailgun's two barrels, the launcher's blade - at it, frame by frame)
  viewmodel::SetNailHeat(_fHeat);
  viewmodel::SetDrive(0, _fSpin, TRUE);
  viewmodel::SetDrive(1, _fSpin, TRUE);
  // the alternate fire (the Overheat's - its super saw, its burnout - only once it canShoot)
  if (bAltPress && (bCanShoot || _iVariant != V_HEAT)) {
    if (_iVariant == V_HEAT && _bSaw) {
      // (its SuperSaw: a heated saw - 1.0, 20.9 hits, off walls straight out, its heat x 3 hits an enemy at once)
      if (_fSawSinks >= 1.0f && _fHeat >= 0.1f) {
        const BOOL bWas = _bBurnOut;
        _bBurnOut = TRUE;
        Fire(pen, vEyes, vDir, 0.0f, TRUE, 0.0f);
        _bBurnOut = bWas;
        Nail &n = _anl.back();
        n.fDamage = 1.0f;
        n.fBounces = 20.9f;
        n.bToNormal = TRUE;
        n.iMulti = Max((INDEX)floorf(_fHeat * 3.0f + 0.5f), 1L);
        n.iLook = TL_SAW_HOT;
        _fSawSinks -= 1.0f;
        _fHeat = 0.0f;
        _fCool = RateNow() / 100.0f;
        // (its muzzleFlash2 alone - its star, its light, harpoonShoot 0.25 and PlasmaFire 0.45 at 1.5 +-0.1; its
        // animator's SuperShoot (its ShootSuper clip); the camera shaken 0.5. Ours played a nail's shot at 0.5)
        MuzzleFlash(pen, FL_SUPER);
        feel::PlayAt(feel::SND_ZAPSHOOT, 0.25f / 0.35f, 1.0f / 1.5f);
        feel::PlayAt(feel::SND_SAWSHOT, 1.0f, 1.0f + Rnd(-0.1f, 0.1f) / 1.5f);
        viewmodel::Play("ShootSuper");
        feel::ShakeUk(0.5f);
        _ctSuperSaws++;
        _strLast = "a super saw";
        dualwield::Echo(EchoSuperSaw, _anl.back().iMulti, _iVariant);
      }
    } else if (_iVariant == V_HEAT) {
      if (!_bBurnOut && _fSinks >= 1.0f && _fHeat >= 0.1f) {
        _bBurnOut = TRUE;
        _fCool = 0.0f;
        _fSinks -= 1.0f;
        feel::Loop(feel::SND_NAILSTEAM, TRUE);
        _ctBurnOuts++;
        _strLast = "burning out";
      }
    } else if (_iVariant == V_MAGNET) {
      if (_fMagnets >= 1.0f) {
        Magnet m;
        m.vVel = vDir * (MAGNET_SPEED * U);
        // (its root 1 u before the camera, at the camera itself with a wall nearer - its ShootMagnet; its field on from it. Ours had its field
        // there, its root behind the eyes, till 2026-12-31: at a wall within 5 u it stuck 1.35 u short of ULTRAKILL's)
        const FLOAT3D vRoot = sweep::Sphere(pen, vEyes, vEyes + vDir * U, 0.0f).bWorld ? vEyes : vEyes + vDir * U;
        m.vPos = m.vPrev = vRoot + vDir * (MAGNET_TOUCH * U);
        m.vShot = vEyes;
        m.bShot = TRUE;
        m.tmBorn = _pTimer->CurrentTick();
        m.fBeep = 0.0f;
        m.iState = 0;
        m.ulEnemy = 0;
        m.fWear = 0.0f;
        m.tmStuck = -1.0f;
        m.tmArmed = -1.0f;
        m.vFwd = vDir;
        m.vRootOff = -vDir * (MAGNET_TOUCH * U);
        m.fWeight = 0.0f;
        m.bOverload = FALSE;
        m.ulID = ++_ulMagnetIDs;
        m.tmRelay = -100.0f;
        TrailClear(m.tr);
        _amg.push_back(m);
        _fMagnets -= 1.0f;
        // (its magnetShotSound: HarpoonShoot - harpoonShoot 0.35 at 1.5 +-0.1; ours played the last nail's at 0.6)
        feel::PlayAt(feel::SND_ZAPSHOOT, 1.0f, 1.0f + Rnd(-0.1f, 0.1f) / 1.5f);
        _ctMagnets++;
        _strLast = "a magnet out";
      } else {
        feel::Play(feel::SND_NAILEMPTY);
      }
    } else {
      // (the JumpStart's zapper - ShootZapper: charged - 5 s back after its last zap; one out - broken for the new one;
      // from the eyes along the view, its HarpoonShoot, its animator's Shoot)
      if (_fZap >= 5.0f) {
        if (_zp.bOn) ZapBreak(pen, FALSE);
        _zp.bOn = TRUE;
        _zp.bAttached = _zp.bBlocked = FALSE;
        _zp.vVel = vDir * (ZAP_SPEED * U);
        _zp.vPos = _zp.vPrev = vEyes;
        _zp.vFwd = vDir;
        _zp.ulEnemy = 0;
        _zp.fCharge = _zp.fChargePrev = _zp.fBreak = 0.0f;
        _zp.fDist = _zp.fBoost = 0.0f;
        _zp.iLight = 0;
        _zp.fSparkNext = 0.0f;
        _azs.clear();
        feel::PlayAt(feel::SND_ZAPSHOOT, 1.0f, 1.0f + Rnd(-0.1f, 0.1f) / 1.5f);
        viewmodel::Play("Shoot");
        _strLast = "its zapper out";
      } else {
        feel::Play(feel::SND_NAILEMPTY);
      }
    }
  }
  // its fire (FixedUpdate): its cooldown down, a nail each time it's out while the trigger's held (or burning out) -
  // several a tick, each as far along as its moment in the tick
  _fCool -= dt;
  if (bFire || _bBurnOut) {
    while (_fCool <= 0.0f) {
      const FLOAT tmAhead = Clamp(-_fCool, 0.0f, dt);
      _fCool += RateNow() / 100.0f;
      Shoot(pen, vEyes, vDir, tmAhead);
      if (_bShotOk) dualwield::Echo(EchoNail, _iVariant, (_bSaw ? 1 : 0) | ((INDEX)(tmAhead * 1000.0f) << 1));
    }
  } else {
    _fCool = Max(_fCool, 0.0f);
    if (!bFire) _bShotOk = FALSE;
  }
  _bFireWas = bFire;
  _bFireKeyWas = bFireKey;
  // its screen (its Nailgun's): the Attractor's nails (or saws) and its magnets' charges; the Overheat's heat and heat
  // sinks; the JumpStart's status (UpdateZapHud: recharging - nothing; free - an enemy along the view within its cable
  // less 5 READY, farther OUT OF RANGE, none NO TARGET; caught - DISTANCE, red to white as it nears, over the cable or out
  // of sight OUT OF RANGE / BLOCKED), its distance meter and its zap meter
  if (_iVariant == V_MAGNET) {
    viewmodel::SetCoins(_fMagnets);
    viewmodel::SetNailScreen(0, _bSaw ? _fSaws : _fAmmo, 0.0f, 0.0f, "", 0, 0, 0);
  } else if (_iVariant == V_HEAT) {
    const FLOAT fSinks = _bSaw ? _fSawSinks : _fSinks;
    viewmodel::SetCoins(fSinks);
    viewmodel::SetNailScreen(1, 0.0f, _fHeat, fSinks >= 1.0f ? 1.0f : 0.0f, "", 0, 0, 0);
  } else {
    // (UpdateZapHud: recharging - its overlay alone (its bell as it ends); no zapper out - what's along the view, its
    // meter easing there 10 a second; one out - its zap meter while charging, its X over its cable too long or out of
    // sight)
    static FLOAT fMeterShown = 0.0f;
    static BOOL bRecharging = FALSE;
    char ach[32] = "";
    UBYTE r = 255, g = 255, b = 255;
    FLOAT fMeter = 0.0f, fZapM = 0.0f;
    INDEX iX = 0;
    const FLOAT fReach = ZAP_MAX - 5.0f;
    if (_fZap < 5.0f) {
      bRecharging = TRUE;
      fMeterShown = 0.0f;
    } else {
      if (bRecharging) {
        bRecharging = FALSE;
        feel::Play(feel::SND_ZAPREADY);
      }
      if (!_zp.bOn) {
        // (its ray: the first of the enemies and the world, a live enemy's)
        const sweep::Hit h = sweep::Sphere(pen, vEyes, vEyes + vDir * (1000.0f * U), 0.0f);
        FLOAT fTo = 0.0f;
        if (h.pen != NULL && IsMonster(h.pen) && (h.pen->GetFlags() & ENF_ALIVE)) {
          const FLOAT d = (h.vHit - vEyes).Length() / U;
          if (d < fReach) {
            strcpy(ach, "READY");
            fTo = 1.0f - (fReach - d) / fReach;
          } else {
            // (the launcher - its altVersion - says it its way; its variant's red)
            strcpy(ach, _bSaw ? "TOO FAR" : "OUT OF RANGE");
            r = 255; g = 60; b = 60;
          }
        } else {
          strcpy(ach, _bSaw ? "NULL" : "NO TARGET");
          r = g = b = 128;
        }
        fMeterShown = fTo > fMeterShown ? Min(fMeterShown + dt * 10.0f, fTo) : Max(fMeterShown - dt * 10.0f, fTo);
        fMeter = fMeterShown;
      } else {
        fZapM = Min(_zp.fCharge / 5.0f, 1.0f);
        const FLOAT d = _zp.fDist / U;
        if (_zp.bAttached && (d > ZAP_MAX || _zp.bBlocked)) {
          strcpy(ach, _zp.bBlocked ? "BLOCKED" : _bSaw ? "TOO FAR" : "OUT OF RANGE");
          r = 255; g = 60; b = 60;
          fMeter = 1.0f;
          iX = fmodf(_zp.fBreak, 0.1f) > 0.05f ? 1 : 2;
        } else {
          // (red to white as it nears - Color.Lerp, held at its ends)
          const FLOAT f = Clamp((ZAP_MAX - d) / ZAP_MAX, 0.0f, 1.0f);
          sprintf(ach, _bSaw ? "%.1f" : "DISTANCE: %.1f", d);
          g = b = (UBYTE)(255.0f * f);
          fMeter = 1.0f - (ZAP_MAX - d) / ZAP_MAX;
        }
        fMeterShown = fMeter;
      }
    }
    viewmodel::SetNailScreen(2, _fZap / 5.0f, fMeter, fZapM, ach, r, g, b);
    viewmodel::SetZapX(iX);
  }
  feel::Tune(feel::SND_NAILSPIN, _fSpin > 0.0f ? 1.0f : 0.0f, Max(_fSpin / 750.0f, 0.05f));
  feel::Loop(feel::SND_NAILSPIN, _fSpin > 0.0f);
};

// a nail's or a magnet's stuck place now (an enemy's: where it moved); bAlive - none once he's dead (Sam's dead fall
// in their animation, his place stays standing: what was in him hung in the air - the owner, 2026-10-21)
static BOOL StuckAt(CWorld *pwo, ULONG ulEnemy, const FLOAT3D &vRel, FLOAT3D &vAt, BOOL bAlive = FALSE) {
  CEntity *penE = Find(pwo, ulEnemy);
  if (penE == NULL || (bAlive && !(penE->GetFlags() & ENF_ALIVE))) return FALSE;
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, penE->GetPlacement().pl_OrientationAngle);
  vAt = penE->GetPlacement().pl_PositionVector + vRel * m;
  return TRUE;
};
static FLOAT3D RelTo(CEntity *penE, const FLOAT3D &vAt) {
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, penE->GetPlacement().pl_OrientationAngle);
  return (vAt - penE->GetPlacement().pl_PositionVector) * !m;
};

// the zapper's cable's start (its lineStartTransform): the gun's ZapperPosition before the eyes as it hangs in its
// camera (0.395 right, 1 down, 0.75 ahead of ULTRAKILL's units - tools/convert_viewmodel.py --debug-nodes); the sawblade
// launcher's own, its ZapperAttach (0.5 right, 0.925 down, 0.985 ahead - ours took the nailgun's for it too: the tester,
// 2026-11-21, "the red launcher's wire flies as if out of the camera"); the gun put away - the player himself (his
// middle, a unit under his eyes). Those its rest; the node itself, as the gun's clips move it (its Shoot kicks the gun up
// - ours held still under it, the tester again, 2026-11-28: "the cable flies out as if from the camera"), from the gun's
// file where it has it (viewmodel::CableStart; its frame now, its bob)
static FLOAT3D ZapStart(const CPlacement3D &plView) {
  const FLOAT u = usmove::_settings.fUnit;
  if (!_bInHand) return plView.pl_PositionVector - FLOAT3D(0, u, 0);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  FLOAT3D vAt;
  if (!viewmodel::CableStart(vAt)) vAt = _bSaw ? FLOAT3D(0.5f, -0.925f, -0.985f) : FLOAT3D(0.395f, -1.0f, -0.75f);
  return plView.pl_PositionVector + vAt * u * m;
};
static FLOAT3D ZapStart(CEntity *pen) {
  return ZapStart(aim::Seen(pen, FALSE));
};
// its orb's place along the cable (Update: t = charge % (0.25 / (charge / 4)) x charge, from the cable's start)
static FLOAT ZapOrbT(FLOAT fCharge) {
  if (fCharge <= 0.0f) return 0.0f;
  return Clamp(fmodf(fCharge, 0.25f / (fCharge / 4.0f)) * fCharge, 0.0f, 1.0f);
};
// a sound of its at this distance (its sources' linear roll-off: full within 1 u, none at their max distance)
static FLOAT ZapNear(CEntity *pen, const FLOAT3D &vAt, FLOAT fMax) {
  const FLOAT d = (vAt - pen->GetPlacement().pl_PositionVector).Length() / U;
  return Clamp(1.0f - (d - 1.0f) / (fMax - 1.0f), 0.0f, 1.0f);
};
static void ZapLoopsOff(void) {
  feel::Loop(feel::SND_ZAPCHARGE, FALSE);
  feel::Loop(feel::SND_ZAPPULSE, FALSE);
  feel::Loop(feel::SND_ZAPTIGHTEN, FALSE);
  feel::Loop(feel::SND_ZAPWARNING, FALSE);
};
// gone with no trace (its enemy gone, a new world)
static void ZapGone(void) {
  ZapLoopsOff();
  if (_zp.iLight != 0) lights::Kill(_zp.iLight);
  _zp.iLight = 0;
  _zp.bOn = FALSE;
  _azs.clear();
};
// its Break: BreakParticleMetalSaw (metal bits, sparks, sawBreak 0.45) where it is; its cable snapping (RopeSnap) if it
// broke caught - not by its zap
static void ZapBreak(CEntity *pen, BOOL bZapped) {
  if (!_zp.bOn) return;
  particles::Spawn("BreakParticleMetalSaw", _zp.vPos, FLOAT3D(0, 0, 1), FLOAT3D(0, 1, 0));
  const FLOAT fNear = ZapNear(pen, _zp.vPos, 75.0f);
  if (fNear > 0.0f) feel::PlayAt(feel::SND_SAWBREAK, fNear * 0.45f / 0.25f, 1.0f);
  if (_zp.bAttached && !bZapped) {
    if (fNear > 0.0f) feel::PlayAt(feel::SND_ZAPSNAP, fNear, 1.0f);
    _ctZapSnaps++;
  }
  if (!bZapped) {
    _ctZapBreaks++;
    _strLast = "its zapper broken";
  }
  ZapGone();
};
// The current through water - ULTRAKILL's (D-074, the owner 2026-12-01: "as ULTRAKILL"): ZapWater. Ours till then
// (the owner's list, 2026-10-21) ran a zap into an enemy in water to every enemy in any water within 25 u, CONDUCTOR 60
// each. An arc to each zapped, 0.25 s
static const FLOAT ARC_LIFE = 0.25f;
// (and a saw's boost's - its electricLine from the zapper up its cable: 8 to 15 wide, its own 2 to 6 - ours three
// times an arc's; faded in 1 s)
static const FLOAT BOOST_LIFE = 1.0f, BOOST_WIDTH = 0.45f;
struct Arc { FLOAT3D v0, v1; FLOAT tmBorn; BOOL bBoost; };
static std::vector<Arc> _aarc;
static ULONG _ctConducted = 0;
static BOOL _bLastWet = FALSE;   // (the last one zapped was in water)

static BOOL InWater(CEntity *pen) {
  if (pen == NULL || !(pen->GetPhysicsFlags() & EPF_MOVABLE)) return FALSE;
  CMovableEntity *pm = (CMovableEntity *)pen;
  CWorld *pwo = pen->GetWorld();
  if (pm->en_fImmersionFactor <= 0.0f || pwo == NULL) return FALSE;
  const INDEX i = pm->en_iDnContent;
  return i >= 0 && i < pwo->wo_actContentTypes.Count() && (pwo->wo_actContentTypes[i].ct_ulFlags & CTF_SWIMABLE);
};

static void ZapSparks(const FLOATaabbox3D &box) {
  const FLOAT3D c = box.Center(), s = box.Size() * 0.5f;
  const FLOAT3D av[7] = { c, c + FLOAT3D(0, s(2) * 0.75f, 0), c + FLOAT3D(s(1) * 0.7f, s(2) * 0.3f, 0),
    c + FLOAT3D(-s(1) * 0.7f, s(2) * 0.3f, 0), c + FLOAT3D(0, s(2) * 0.3f, s(3) * 0.7f),
    c + FLOAT3D(s(1) * 0.35f, -s(2) * 0.7f, 0), c + FLOAT3D(-s(1) * 0.35f, -s(2) * 0.7f, 0) };
  for (INDEX k = 0; k < 7; k++) {
    const INDEX h = particles::Spawn("SparksNail", av[k], FLOAT3D(0, 0, 1), FLOAT3D(0, 1, 0));
    if (h != 0) particles::Boost(h, 0.5f, 1.0f, 1.0f);
  }
};

// (V1 in the water a zap runs through - its GetHurt(50, invincible: true, its hard damage x1): half his health, all of it
// hard; dashing, none (layer 15). After one, 0.8 s with no more of the current - its invincibility, here the zaps' alone:
// the owner refused it for all the rest (D-074, 1) and said "as you think" for this - without it one beam into his own pool
// with four enemies in it hurt him 50 + 4 x 50, and each Dual Wield copy's beam 50 more. The tester, 2026-11-21: "using
// the rail under water, its electric discharge doesn't hit me for half my health")
static FLOAT _tmPlayerZapped = -1000.0f;
static ULONG _ctSelfZaps = 0, _ctSelfZapsKept = 0;
static void ZapPlayer(CEntity *pen, const FLOAT3D &vAt) {
  if (pen == NULL || !(pen->GetFlags() & ENF_ALIVE) || usmove::Invulnerable()) return;
  const FLOAT tmNow = _pTimer->CurrentTick();
  if (_tmPlayerZapped > tmNow + 1.0f) _tmPlayerZapped = -1000.0f;   // (the time gone back: a save loaded)
  if (gametime::Since(tmNow, _tmPlayerZapped) < 0.8f - 0.001f) {
    _ctSelfZapsKept++;
    return;
  }
  _tmPlayerZapped = tmNow;
  FLOATaabbox3D box;
  pen->GetBoundingBox(box);
  Arc a = { vAt, box.Center(), tmNow };
  _aarc.push_back(a);
  pen->InflictDirectDamage(pen, pen, DMT_BULLET, 50.0f, box.Center(), FLOAT3D(0, 0, 0));
  // (its hard part: all 50 - our hit took 0.35 of it; ULTRAKILL's hard damage only from Standard up)
  if (damage::Difficulty() >= 2) damage::AddHardOnly(pen, 50.0f * 0.65f);
  _ctSelfZaps++;
  US_LOG(SB_TAG " nailgun: a zap through the water he's in - him hurt 50\n");
};


// The aftershock (EnemyIdentifier's DelayedAfterShock, AfterShock, Zap - D-024): an enemy with nails or magnets in him hit by
// electricity - 0.5 s on, from his middle: his nails out (a splash each - its PreShockBleed), its damage min(6, nails / 15)
// + his magnets (its code computes it and, on the current patch, never hands it on - its wiki: "doesn't work"; ours as
// meant, the owner 2026-10-21); every other grounded enemy within 30 u in sight (a flier only in water) zapped max(2, it)
// - 0.5 if zapped within 5 s - an arc to each; magnets within 30 u conduct it on; then him: CONDUCTOR (15 a point of it,
// 1 at least) and its damage; the camera shaken 1. And water: one touching water hit by electricity has his too (D-074) -
// no nails, no magnets: water-only, its damage ULTRAKILL's as played (0: CONDUCTOR 1), through his water alone (ZapWater).
static const FLOAT SHOCK_DELAY = 0.5f, SHOCK_RANGE = 30.0f;
// (dead while one's coming - EnemyIdentifier.Death: if beingZapped, DelayedAfterShock(0.1) - another, the first still due)
static const FLOAT DEATH_SHOCK_DELAY = 0.1f;
struct Shock { ULONG ulEnemy; FLOAT tmAt; FLOAT3D vAt; BOOL bWaterOnly; BOOL bDeath; };
static std::vector<Shock> _ashk;
static ULONG _ctDeathShocks = 0;
struct Nailed { ULONG ulEnemy; INDEX ctNails; FLOAT tmZapped; };   // its nailsAmount, its lastZapped
static std::vector<Nailed> _anld;
static ULONG _ctShocks = 0;

static Nailed *NailedOf(ULONG ulEnemy, BOOL bMake) {
  for (size_t i = 0; i < _anld.size(); i++) if (_anld[i].ulEnemy == ulEnemy) return &_anld[i];
  if (!bMake) return NULL;
  if (_anld.size() >= 256) _anld.erase(_anld.begin());
  Nailed nd = { ulEnemy, 0, -100.0f };
  _anld.push_back(nd);
  return &_anld.back();
};

static INDEX MagnetsIn(ULONG ulEnemy) {
  INDEX ct = 0;
  for (size_t i = 0; i < _amg.size(); i++) if (_amg[i].iState == 2 && _amg[i].ulEnemy == ulEnemy) ct++;
  return ct;
};

static BOOL Shocking(ULONG ulEnemy) {
  for (size_t i = 0; i < _ashk.size(); i++) if (_ashk[i].ulEnemy == ulEnemy) return TRUE;
  return FALSE;
};

static BOOL HasNails(CEntity *penE) {
  const Nailed *pnd = NailedOf(penE->en_ulID, FALSE);
  return (pnd != NULL && pnd->ctNails > 0) || MagnetsIn(penE->en_ulID) > 0;
};

// (its DelayedAfterShock wears the magnets in him - each its stuckMagnet.health-- - at each one coming: ours not till
// 02.12)
static void WearStuck(ULONG ulEnemy) {
  for (size_t i = 0; i < _amg.size(); i++) if (_amg[i].iState == 2 && _amg[i].ulEnemy == ulEnemy) _amg[i].fWear += 1.0f;
};

BOOL Electrify(CEntity *pen, CEntity *penE, BOOL bJustKilled) {
  if (pen == NULL || penE == NULL || !IsMonster(penE) || Shocking(penE->en_ulID)) return FALSE;
  // (its DelayedAfterShock: nails, magnets - or water he touches, EnemyIdentifier's touchingWaters)
  const BOOL bNails = HasNails(penE);
  INDEX aiB[1];
  if (!bNails && water::BodiesOf(penE, aiB, 1) == 0) return FALSE;
  FLOATaabbox3D box;
  penE->GetBoundingBox(box);
  Shock s = { penE->en_ulID, gametime::After(_pTimer->CurrentTick(), SHOCK_DELAY), box.Center(), !bNails, FALSE };
  _ashk.push_back(s);
  WearStuck(penE->en_ulID);
  _strLast = bNails ? "an enemy's nails lit: its aftershock coming" : "an enemy in water lit: its aftershock coming";
  // (killed by the very hit that lit him - ours told after its damage: its DeliverDamage lights him before his GetHurt,
  // so his Death saw it - its 0.1 s one too. Dead before it lit him - the zapper's wire on one killed: his Death long
  // over, none)
  if (bJustKilled) OnEnemyDeath(penE);
  return TRUE;
};

void OnEnemyDeath(CEntity *penE) {
  if (penE == NULL) return;
  const Shock *psComing = NULL;
  for (size_t i = 0; i < _ashk.size(); i++) {
    if (_ashk[i].ulEnemy != penE->en_ulID) continue;
    if (_ashk[i].bDeath) return;   // (its Death's once)
    psComing = &_ashk[i];
  }
  if (psComing == NULL) return;
  // (from where he is now - its overrideCenter or his transform, at his death; water-only as the one coming)
  FLOATaabbox3D box;
  penE->GetBoundingBox(box);
  Shock s = { penE->en_ulID, gametime::After(_pTimer->CurrentTick(), DEATH_SHOCK_DELAY), box.Center(),
    psComing->bWaterOnly, TRUE };
  _ashk.push_back(s);
  WearStuck(penE->en_ulID);
  _ctDeathShocks++;
  US_LOG(SB_TAG " nailgun: an enemy dead with his aftershock coming (%u): another 0.1 s on\n", penE->en_ulID);
};

ULONG ZapWater(CEntity *pen, const FLOAT3D &vAt, INDEX iBody, FLOAT fUk, ULONG ulSource, BOOL bWaterOnly,
  std::vector<ULONG> *paulDone) {
  if (pen == NULL || iBody < 0) return 0;
  if (water::Touches(pen, iBody)) ZapPlayer(pen, vAt);
  const FLOAT tmNow = _pTimer->CurrentTick();
  std::vector<CEntity *> apen;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penO = iten;
    if (!IsMonster(penO) || !(penO->GetFlags() & ENF_ALIVE) || penO->en_ulID == ulSource) continue;
    BOOL bDone = FALSE;
    if (paulDone != NULL) for (size_t k = 0; k < paulDone->size(); k++) bDone |= (*paulDone)[k] == penO->en_ulID;
    if (bDone || !water::Touches(penO, iBody)) continue;
    // (a water-only zap: not on one zapped within a second - its coroutines a frame late, so a second on ours goes
    // through, as theirs does)
    const Nailed *pnd = NailedOf(penO->en_ulID, FALSE);
    if (bWaterOnly && pnd != NULL && gametime::Since(tmNow, pnd->tmZapped) < 1.0f - 0.001f) continue;
    apen.push_back(penO);
  }
  for (size_t i = 0; i < apen.size(); i++) {
    CEntity *penO = apen[i];
    Nailed *pnd = NailedOf(penO->en_ulID, TRUE);
    const FLOAT fHit = Max(gametime::Since(tmNow, pnd->tmZapped) < 5.0f ? 0.5f : 2.0f, fUk);
    pnd->tmZapped = tmNow;
    if (paulDone != NULL) paulDone->push_back(penO->en_ulID);
    FLOATaabbox3D box;
    penO->GetBoundingBox(box);
    Arc a = { vAt, box.Center(), tmNow };
    _aarc.push_back(a);
    ZapSparks(box);
    style::SetHitter(19);
    hitlog::From from("zap through water");
    knockback::Next kb(0.0f);
    blood::Electric el;
    const BOOL bWasAlive = UsAlive(penO);
    pen->InflictDirectDamage(penO, pen, DMT_EXPLOSION, fHit * weapons::us_fDamageScale, box.Center(), FLOAT3D(0, 1, 0));
    style::SetHitter(0);
    // (its "zap" hit on one in water: his own aftershock 0.5 s on - killed by it too: its DeliverDamage lights him before
    // his GetHurt, his Death's 0.1 s one then; ours left the killed unlit till 02.12)
    Electrify(pen, penO, bWasAlive && !UsAlive(penO));
    _ctConducted++;
  }
  return (ULONG)apen.size();
};

// (in sight of each other: brushes only)
static BOOL ShockClear(CEntity *pen, const FLOAT3D &v0, const FLOAT3D &v1) {
  CCastRay cr(pen, v0, v1);
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitTranslucentPortals = FALSE;
  pen->GetWorld()->CastRay(cr);
  return cr.cr_penHit == NULL;
};

// its Nailbomb: a magnet gone - the nails it held (flying within its field, turned by it) burst out every way at their
// speed, each its damage x (their count / 2); an enemy hit once a burst
static ULONG _ulBurstNext = 1, _ctNailbombs = 0;
struct BombHit { ULONG ulBurst, ulEnemy; };
static std::vector<BombHit> _abh;
static BOOL BombHitFirst(ULONG ulBurst, ULONG ulEnemy) {
  for (size_t i = 0; i < _abh.size(); i++) if (_abh[i].ulBurst == ulBurst && _abh[i].ulEnemy == ulEnemy) return FALSE;
  if (_abh.size() >= 256) _abh.erase(_abh.begin());
  BombHit b = { ulBurst, ulEnemy };
  _abh.push_back(b);
  return TRUE;
};
static void Nailbomb(CEntity *pen, size_t iMagnet, const FLOAT3D &vAt) {
  std::vector<size_t> ai;
  for (size_t i = 0; i < _anl.size(); i++) {
    const Nail &n = _anl[i];
    if (n.iState != 0 || !n.bMagnet || n.bSaw || (n.vPos - vAt).Length() > MAGNET_RADIUS * U) continue;
    // (one another magnet's field holds too: it stays there - its Launch skips a nail with other magnets)
    BOOL bOther = FALSE;
    for (size_t j = 0; j < _amg.size() && !bOther; j++) {
      bOther = j != iMagnet && (_amg[j].vPos - n.vPos).Length() <= MAGNET_RADIUS * U;
    }
    if (!bOther) ai.push_back(i);
  }
  if (ai.empty()) return;
  const ULONG ulBurst = _ulBurstNext++;
  // (its originalNailCount / 2 - whole numbers: one nail held, its burst x0 - as its code)
  const FLOAT fMul = (FLOAT)((INDEX)ai.size() / 2);
  // (the live enemies once: each nail's way checked against them)
  std::vector<CEntity *> apen;
  if (pen != NULL && pen->GetWorld() != NULL) {
    FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
      CEntity *penE = iten;
      if (IsMonster(penE) && (penE->GetFlags() & ENF_ALIVE)) apen.push_back(penE);
    }
  }
  INDEX ctAimed = 0;
  for (size_t k = 0; k < ai.size(); k++) {
    Nail &n = _anl[ai[k]];
    // (straight out from the magnet, along magnet -> nail; an enemy within 5 u of that way, the nearest along it - at him)
    FLOAT3D v = n.vPos - vAt;
    if (v.Length() < 0.01f) v = FLOAT3D(Rnd(-1.0f, 1.0f), Rnd(-1.0f, 1.0f), Rnd(-1.0f, 1.0f));
    if (v.Length() < 0.01f) v = FLOAT3D(0, 1, 0);
    v.SafeNormalize();
    FLOAT fBest = BURST_AIM_LEN * U;
    FLOAT3D vAim(0, 0, 0);
    BOOL bAim = FALSE;
    for (size_t e = 0; e < apen.size(); e++) {
      FLOATaabbox3D box;
      apen[e]->GetBoundingBox(box);
      const FLOAT3D vC = box.Center();
      const FLOAT fAlong = (vC - n.vPos) % v;
      if (fAlong < 0.0f || fAlong > fBest) continue;
      // (its sphere of 5 u along the way meeting his box - near enough: its middle off the way less his half diagonal)
      const FLOAT fOff = (vC - (n.vPos + v * fAlong)).Length() - box.Size().Length() * 0.5f;
      if (fOff > BURST_AIM_R * U) continue;
      fBest = fAlong;
      vAim = vC;
      bAim = TRUE;
    }
    if (bAim && (vAim - n.vPos).Length() > 0.01f) {
      v = (vAim - n.vPos).SafeNormalize();
      ctAimed++;
    }
    n.vVel = v * (BURST_SPEED * U);
    n.bMagnet = FALSE;
    n.ulBurst = ulBurst;
    n.fBurstMul = fMul;
    n.tmBorn = _pTimer->CurrentTick();
  }
  _ctNailbombs++;
  _strLast.PrintF("a magnet gone - its nailbomb: %d nails, x%.1f each, %d at an enemy", (INDEX)ai.size(), fMul, ctAimed);
  US_LOG(SB_TAG " nailgun %s\n", _strLast.str_String);
};

// its Launch's saws: those it held (flying within its field) sent at its middle at their speed - through it, every way
// (the owner, 2026-10-26: "the saws fly every way"; ours left them circling on, or flying off as they last turned)
static ULONG _ctSawsLaunched = 0;
static void LaunchSaws(const FLOAT3D &vAt) {
  for (size_t i = 0; i < _anl.size(); i++) {
    Nail &n = _anl[i];
    if (n.iState != 0 || !n.bSaw || !n.bMagnet || (n.vPos - vAt).Length() > MAGNET_RADIUS * U) continue;
    FLOAT3D v = vAt - n.vPos;
    if (v.Length() < 0.001f) continue;
    v.SafeNormalize();
    n.vVel = v * n.vVel.Length();
    n.bMagnet = FALSE;
    _ctSawsLaunched++;
  }
};

BOOL EnemyMagnet(CEntity *pen, const FLOAT3D &vFrom, FLOAT3D &vAt, BOOL &bInField) {
  INDEX iField = -1, iNewest = -1;
  FLOAT fField = MAGNET_RADIUS * U, tmNewest = -1.0f;
  for (INDEX i = 0; i < (INDEX)_amg.size(); i++) {
    const Magnet &m = _amg[i];
    if (m.iState != 2) continue;
    const FLOAT f = (m.vPos - vFrom).Length();
    if (f < fField) {
      fField = f;
      iField = i;
    }
    if (m.tmStuck > tmNewest && ShockClear(pen, vFrom, m.vPos)) {
      tmNewest = m.tmStuck;
      iNewest = i;
    }
  }
  bInField = iField >= 0;
  const INDEX i = iField >= 0 ? iField : iNewest;
  if (i < 0) return FALSE;
  vAt = _amg[i].vPos;
  return TRUE;
};

// (how near two segments come - Ericson's closest points)
static FLOAT SegmentToSegment(const FLOAT3D &p1, const FLOAT3D &q1, const FLOAT3D &p2, const FLOAT3D &q2) {
  const FLOAT3D d1 = q1 - p1, d2 = q2 - p2, r = p1 - p2;
  const FLOAT a = d1 % d1, e = d2 % d2, f = d2 % r;
  FLOAT s = 0.0f, t = 0.0f;
  if (a <= 1e-9f && e <= 1e-9f) return r.Length();
  if (a <= 1e-9f) {
    t = Clamp(f / e, 0.0f, 1.0f);
  } else {
    const FLOAT c = d1 % r;
    if (e <= 1e-9f) {
      s = Clamp(-c / a, 0.0f, 1.0f);
    } else {
      const FLOAT b = d1 % d2, fDenom = a * e - b * b;
      s = fDenom > 1e-9f ? Clamp((b * f - c * e) / fDenom, 0.0f, 1.0f) : 0.0f;
      t = (b * s + f) / e;
      if (t < 0.0f) { t = 0.0f; s = Clamp(-c / a, 0.0f, 1.0f); }
      else if (t > 1.0f) { t = 1.0f; s = Clamp((b - c) / a, 0.0f, 1.0f); }
    }
  }
  return ((p1 + d1 * s) - (p2 + d2 * t)).Length();
};

// (its Cube's axis: from 0.2 u behind its root 4.5 u on along it - a box 0.6 u wide about it)
static void CubeAxis(const Magnet &m, FLOAT3D &vA, FLOAT3D &vB) {
  vA = Root(m) - m.vFwd * (HARPOON_CUBE_BACK * U);
  vB = vA + m.vFwd * (HARPOON_CUBE_LEN * U);
};

ULONG SlamMagnets(const FLOAT3D &v0, const FLOAT3D &v1, FLOAT fR) {
  ULONG ct = 0;
  for (size_t i = 0; i < _amg.size(); i++) {
    Magnet &m = _amg[i];
    if (m.iState != 1 || m.fWear >= 3.0f) continue;
    // (its Cube - forceGroundSlammable: its whole shaft out of what it's in; ours took five points from the wall back to
    // its root)
    FLOAT3D vA, vB;
    CubeAxis(m, vA, vB);
    if (SegmentToSegment(vA, vB, v0, v1) > fR + HARPOON_CUBE_HALF * U) continue;
    m.fWear = 3.0f;
    ct++;
    _ctSlamBreaks++;
    _strLast = "a magnet slammed: broken";
  }
  return ct;
};

void WearMagnets(CEntity *penEnemy, FLOAT fWear) {
  if (penEnemy == NULL) return;
  for (size_t i = 0; i < _amg.size(); i++) {
    if (_amg[i].iState == 2 && _amg[i].ulEnemy == penEnemy->en_ulID) _amg[i].fWear += fWear;
  }
};

// The Feedbacker's punch that met nothing else (Punch: a Standard punch, nothing hit or parried) - the saws: a punchable
// one within 3 u of 3 u ahead of the eyes - on at its speed where he looks (its stopped one at its first speed); none,
// a magnet whose middle is 6 to 12 u from a unit ahead (3 u up or down at most): its farthest saw put a unit before the
// eyes and sent so - let go by the magnet if that's away from it. The tester, 2026-11-21: "you can't parry the saws"
static ULONG _ctSawsPunched = 0;
static ULONG _ctPunchedHits = 0;   // a punched saw's hits within its 3 s - x2 each
BOOL PunchSaws(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead) {
  if (pen == NULL || _anl.empty()) return FALSE;
  // (where he looks - its GetParryLookTarget, fist::ParryLookTarget: the enemy the view's ray meets, a wall doesn't stop
  // it; none - 1000 u on. Ours took the first thing the view met, a wall too - 2026-12-01)
  const FLOAT3D vLook = fist::ParryLookTarget(pen, vEyes, vAhead);
  const FLOAT tmNow = _pTimer->CurrentTick();
  const FLOAT3D vNear = vEyes + vAhead * (3.0f * U);
  BOOL bAny = FALSE;
  for (size_t i = 0; i < _anl.size(); i++) {
    Nail &n = _anl[i];
    if (!n.bSaw || n.iState != 0 || !n.bPunchable) continue;
    if ((n.vPos - vNear).Length() > 3.0f * U + NAIL_RADIUS * U) continue;
    FLOAT3D vWay = vLook - n.vPos;
    if (vWay.Length() < 1e-4f) vWay = vAhead;
    n.vVel = vWay.SafeNormalize() * n.vVel.Length();
    n.tmPunched = tmNow;
    n.fPunchDist = 0.0f;
    for (size_t k = 0; k < _amg.size() && n.bMagnet; k++) {
      const FLOAT f = (_amg[k].vPos - n.vPos).Length();
      if (f < MAGNET_RADIUS * U && (n.fPunchDist == 0.0f || f < n.fPunchDist)) n.fPunchDist = f;
    }
    bAny = TRUE;
  }
  if (!bAny) {
    const FLOAT3D vAt = vEyes + vAhead * U;
    for (size_t k = 0; k < _amg.size() && !bAny; k++) {
      const FLOAT3D vTo = _amg[k].vPos - vAt;
      const FLOAT f = vTo.Length();
      if (f < 6.0f * U || f > 12.0f * U || Abs(vTo(2)) > 3.0f * U) continue;
      // (its farthest saw in its field)
      INDEX iBest = -1;
      FLOAT fBest = -1.0f;
      for (size_t i = 0; i < _anl.size(); i++) {
        const Nail &n = _anl[i];
        if (!n.bSaw || n.iState != 0 || !n.bMagnet) continue;
        const FLOAT fd = (n.vPos - _amg[k].vPos).Length();
        if (fd > MAGNET_RADIUS * U) continue;
        const FLOAT fFromMe = (n.vPos - vEyes).Length();
        if (fFromMe > fBest) { fBest = fFromMe; iBest = (INDEX)i; }
      }
      if (iBest < 0) continue;
      Nail &n = _anl[iBest];
      n.vPos = n.vPrev = vAt;
      FLOAT3D vWay = vLook - n.vPos;
      if (vWay.Length() < 1e-4f) vWay = vAhead;
      n.vVel = vWay.SafeNormalize() * n.vVel.Length();
      n.tmPunched = tmNow;
      // (on away from the magnet - let go of it; else straight on till it's farther than now)
      const FLOAT fNow = (_amg[k].vPos - n.vPos).Length();
      const FLOAT fNext = (_amg[k].vPos - (n.vPos + n.vVel * (1.0f / Max(n.vVel.Length(), 0.001f)))).Length();
      n.fPunchDist = fNext > fNow ? 0.0f : fNow;
      if (fNext > fNow) n.bMagnet = FALSE;
      bAny = TRUE;
    }
  }
  if (bAny) {
    _ctSawsPunched++;
    _strLast.PrintF("a saw punched on where he looks (%u so far)", _ctSawsPunched);
    US_LOG(SB_TAG " nailgun %s\n", _strLast.str_String);
  }
  return bAny;
};

// (its Cube - a box 0.6 u wide along its shaft, 4.5 u: a beam as thick as it is within it breaks it (the beam's
// SphereCast on the Limb layer); ended in its next step as worn out - its nailbomb, its metal, its sound. The tester,
// 2026-11-21: "the pistol can't break the magnet the saws and nails go round". Ours a ball of 0.6 u at the wall till
// 02.12, its Cube measured in ULTRAKILL)
static ULONG _ctMagnetsShot = 0;
void ShootMagnets(const FLOAT3D &vFrom, const FLOAT3D &vTo, FLOAT fBeamR) {
  if (_amg.empty()) return;
  if ((vTo - vFrom).Length() < 1e-4f) return;
  for (size_t i = 0; i < _amg.size(); i++) {
    Magnet &m = _amg[i];
    // (one stuck in an enemy - never shot off: its OnTriggerEnter on a live one destroys its Breakable children; rockets,
    // zaps and his death still wear it - the audit's B7)
    if (m.fWear >= 3.0f || m.iState == 2) continue;
    FLOAT3D vA, vB;
    CubeAxis(m, vA, vB);
    if (SegmentToSegment(vA, vB, vFrom, vTo) > (fBeamR + HARPOON_CUBE_HALF) * U) continue;
    m.fWear = 3.0f;
    _ctMagnetsShot++;
    _strLast.PrintF("a magnet shot - broken (%u so far)", _ctMagnetsShot);
    US_LOG(SB_TAG " nailgun %s\n", _strLast.str_String);
  }
};

// (an enemy a zap reaches - EnemyIdentifier.Zap, not water-only: within 30 u, or under it - up to 60 u down within 30 u
// across; in sight either way (ShockClear, the caller's). Ours the 30 u sphere alone till 02.12)
static BOOL InZapReach(const FLOAT3D &vFrom, const FLOAT3D &vAt) {
  const FLOAT fR = SHOCK_RANGE * U;
  if ((vAt - vFrom).Length() < fR) return TRUE;
  const FLOAT fDown = vFrom(2) - vAt(2);
  const FLOAT3D vAcross(vAt(1) - vFrom(1), 0.0f, vAt(3) - vFrom(3));
  return fDown > 0.0f && fDown < 60.0f * U && vAcross.Length() < fR;
};

// The coins a zap goes through (their Zappable - EnemyIdentifier.Zap, after the enemies and the magnets: the zappables
// within 30 u in sight): each, 0.25 s on, its own Zap from where it is - half of max(0.5, the zap's) - on to the
// enemies about and on to other coins; a coin once in 1.25 s. The tester, 2026-11-21: "the coins don't conduct"
struct CoinZap { FLOAT3D vAt; FLOAT tmAt; FLOAT fDamage; std::vector<ULONG> aulDone; };
static std::vector<CoinZap> _acz;
static ULONG _ctCoinZaps = 0;
static void ZapCoins(CEntity *pen, const FLOAT3D &vFrom, FLOAT fDamage, const std::vector<ULONG> &aulDone) {
  FLOAT3D av[8];
  const INDEX ct = coins::Zappable(vFrom, SHOCK_RANGE * U, av, 8);
  const FLOAT tmNow = _pTimer->CurrentTick();
  for (INDEX k = 0; k < ct; k++) {
    if (!ShockClear(pen, vFrom, av[k])) {
      US_LOG(SB_TAG " nailgun: a zap's coin %.1f m off out of its sight\n", (av[k] - vFrom).Length());
      continue;
    }
    Arc a = { vFrom, av[k], tmNow };
    _aarc.push_back(a);
    CoinZap cz;
    cz.vAt = av[k];
    cz.tmAt = gametime::After(tmNow, 0.25f);
    cz.fDamage = Max(0.5f, fDamage) / 2.0f;
    cz.aulDone = aulDone;
    _acz.push_back(cz);
  }
};

// Its Zap's enemies from a coin's or a magnet's place (EnemyIdentifier.Zap, not water-only): the live ones within 30 u
// in sight, but those done - each max(0.5 if zapped within 5 s, else 2; fDamage), no knockback, no style; each its own
// aftershock coming (Electrify). The zapped added to aulDone. How many.
static INDEX ZapEnemiesAround(CEntity *pen, const FLOAT3D &vAt, FLOAT fDamage, std::vector<ULONG> &aulDone,
  const char *strFrom) {
  CWorld *pwo = pen->GetWorld();
  const FLOAT tmNow = _pTimer->CurrentTick();
  INDEX ctHit = 0;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    CEntity *penO = iten;
    if (!IsMonster(penO) || !(penO->GetFlags() & ENF_ALIVE)) continue;
    BOOL bDone = FALSE;
    for (size_t k = 0; k < aulDone.size(); k++) bDone |= aulDone[k] == penO->en_ulID;
    if (bDone) continue;
    if (IsDerivedFromClass(penO, "Enemy Fly") && !InWater(penO)) continue;
    FLOATaabbox3D box;
    penO->GetBoundingBox(box);
    if (!InZapReach(vAt, box.Center()) || !ShockClear(pen, vAt, box.Center())) continue;
    aulDone.push_back(penO->en_ulID);
    Nailed *pndO = NailedOf(penO->en_ulID, TRUE);
    const FLOAT fHit = Max(gametime::Since(tmNow, pndO->tmZapped) < 5.0f ? 0.5f : 2.0f, fDamage);
    pndO->tmZapped = tmNow;
    Arc a = { vAt, box.Center(), tmNow };
    _aarc.push_back(a);
    ZapSparks(box);
    // (its "zap" - no style of its own; ours scored the zapper's - the audit's item 8)
    style::SetHitter(19);
    hitlog::From from(strFrom);
    knockback::Next kb(0.0f);
    blood::Electric el;
    const BOOL bWasAlive = UsAlive(penO);
    pen->InflictDirectDamage(penO, pen, DMT_EXPLOSION, fHit * weapons::us_fDamageScale, box.Center(), FLOAT3D(0, 1, 0));
    style::SetHitter(0);
    Electrify(pen, penO, bWasAlive && !UsAlive(penO));
    ctHit++;
  }
  return ctHit;
};

// The magnets a zap goes through (EnemyIdentifier.Zap, after its enemies, not water-only: each magnet within 30 u in
// sight - not in an enemy it's done with - its Magnet.Zap with max(0.5, the zap's)): one not zapped through in 1.25 s
// (its beenZapped), 0.25 s on, zaps from its own place with half of it - its enemies, the magnets and coins near it -
// and loses 1 of its 3 (its DamageMagnet). Ours till 02.12: the magnets near an aftershock were zap points of its own at
// once, its full damage, unworn - and its own enemy's ones too.
struct MagnetZap { ULONG ulMagnet; FLOAT tmAt; FLOAT fDamage; std::vector<ULONG> aulDone; };
static std::vector<MagnetZap> _amz;
static ULONG _ctMagnetZaps = 0;
static void ZapMagnets(CEntity *pen, const FLOAT3D &vFrom, FLOAT fDamage, const std::vector<ULONG> &aulDone) {
  const FLOAT tmNow = _pTimer->CurrentTick();
  for (size_t i = 0; i < _amg.size(); i++) {
    Magnet &m = _amg[i];
    if (m.fWear >= 3.0f || gametime::Since(tmNow, m.tmRelay) < 1.25f - 0.001f) continue;
    if (m.iState == 2) {
      BOOL bDone = FALSE;
      for (size_t k = 0; k < aulDone.size(); k++) bDone |= aulDone[k] == m.ulEnemy;
      if (bDone) continue;
    }
    if ((m.vPos - vFrom).Length() >= SHOCK_RANGE * U || !ShockClear(pen, vFrom, m.vPos)) continue;
    m.tmRelay = tmNow;
    Arc a = { vFrom, m.vPos, tmNow };
    _aarc.push_back(a);
    MagnetZap mz;
    mz.ulMagnet = m.ulID;
    mz.tmAt = gametime::After(tmNow, 0.25f);
    mz.fDamage = Max(0.5f, fDamage);
    mz.aulDone = aulDone;
    _amz.push_back(mz);
  }
};

static void MagnetZapNow(CEntity *pen, MagnetZap &mz) {
  // (its coroutine on the magnet: gone with it)
  Magnet *pm = NULL;
  for (size_t i = 0; i < _amg.size() && pm == NULL; i++) if (_amg[i].ulID == mz.ulMagnet) pm = &_amg[i];
  if (pm == NULL || pm->fWear >= 3.0f) return;
  const FLOAT3D vAt = pm->vPos;
  const FLOAT fHalf = mz.fDamage / 2.0f;
  const INDEX ctHit = ZapEnemiesAround(pen, vAt, fHalf, mz.aulDone, "zap through a magnet");
  ZapMagnets(pen, vAt, fHalf, mz.aulDone);
  ZapCoins(pen, vAt, fHalf, mz.aulDone);
  // (its DamageMagnet(1) - the vector may have grown: found again)
  for (size_t i = 0; i < _amg.size(); i++) if (_amg[i].ulID == mz.ulMagnet) _amg[i].fWear += 1.0f;
  _ctMagnetZaps++;
  _strLast.PrintF("a zap through a magnet: %d enemies (%.2f), it worn", ctHit, fHalf);
  US_LOG(SB_TAG " nailgun %s\n", _strLast.str_String);
};

static void CoinZapNow(CEntity *pen, CoinZap &cz) {
  const INDEX ctHit = ZapEnemiesAround(pen, cz.vAt, cz.fDamage, cz.aulDone, "zap through a coin");
  // (and on through the magnets and the coins near it)
  ZapMagnets(pen, cz.vAt, cz.fDamage, cz.aulDone);
  ZapCoins(pen, cz.vAt, cz.fDamage, cz.aulDone);
  _ctCoinZaps++;
  _strLast.PrintF("a zap through a coin: %d enemies (%.2f)", ctHit, cz.fDamage);
  US_LOG(SB_TAG " nailgun %s\n", _strLast.str_String);
};

static void Aftershock(CEntity *pen, const Shock &s) {
  CWorld *pwo = pen->GetWorld();
  CEntity *penE = Find(pwo, s.ulEnemy);
  FLOAT3D vAt = s.vAt;
  if (penE != NULL) {
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    vAt = box.Center();
  }
  INDEX ctNails = 0;
  Nailed *pnd = NailedOf(s.ulEnemy, FALSE);
  if (pnd != NULL) {
    ctNails = pnd->ctNails;
    pnd->ctNails = 0;
  }
  const INDEX ctMagnets = MagnetsIn(s.ulEnemy);
  FLOAT fUk = Min(6.0f, ctNails / 15.0f) + (FLOAT)ctMagnets;
  // (in water 1 at least, as its code computes it - D-038 hands that on for nails and magnets; a water-only one as
  // ULTRAKILL plays it, none handed on: 0 - D-074)
  INDEX aiBodies[4];
  const INDEX ctBodies = penE != NULL ? water::BodiesOf(penE, aiBodies, 4) : 0;
  if (s.bWaterOnly) fUk = 0.0f;
  else if (fUk < 1.0f && ctBodies > 0) fUk = 1.0f;
  // (its PreShockBleed: his nails out, a splash each - its 10 kept at most)
  INDEX ctSplash = 0;
  for (size_t i = 0; i < _anl.size();) {
    if (_anl[i].iState == 2 && _anl[i].ulEnemy == s.ulEnemy) {
      if (ctSplash++ < 10) {
        particles::Spawn("BloodSplatter", _anl[i].vPos, -_anl[i].vAlong, FLOAT3D(0, 1, 0));
        // (each a healing one - its BS Body Small made ready, he alive; ours had the sight alone)
        blood::NailBleed(penE, _anl[i].vPos);
      }
      _anl.erase(_anl.begin() + i);
      continue;
    }
    i++;
  }
  // (its Zap: from his middle - the others near it, each once; then on through the magnets near it, each its own 0.25 s
  // on (ZapMagnets), and the coins. Water-only: through his water alone - no sphere about him, no magnets, no coins:
  // Zap's waterOnly)
  std::vector<FLOAT3D> avFrom;
  if (!s.bWaterOnly) avFrom.push_back(vAt);
  const FLOAT tmNow = _pTimer->CurrentTick();
  std::vector<ULONG> aulDone;
  aulDone.push_back(s.ulEnemy);
  INDEX ctOthers = 0;
  for (size_t f = 0; f < avFrom.size(); f++) {
    std::vector<CEntity *> apen;
    FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
      CEntity *penO = iten;
      if (!IsMonster(penO) || !(penO->GetFlags() & ENF_ALIVE)) continue;
      BOOL bDone = FALSE;
      for (size_t k = 0; k < aulDone.size(); k++) bDone |= aulDone[k] == penO->en_ulID;
      if (bDone) continue;
      if (IsDerivedFromClass(penO, "Enemy Fly") && !InWater(penO)) continue;
      FLOATaabbox3D box;
      penO->GetBoundingBox(box);
      if (!InZapReach(avFrom[f], box.Center()) || !ShockClear(pen, avFrom[f], box.Center())) continue;
      apen.push_back(penO);
      aulDone.push_back(penO->en_ulID);
    }
    for (size_t i = 0; i < apen.size(); i++) {
      CEntity *penO = apen[i];
      Nailed *pndO = NailedOf(penO->en_ulID, TRUE);
      const FLOAT fHit = Max(gametime::Since(tmNow, pndO->tmZapped) < 5.0f ? 0.5f : 2.0f, fUk);
      pndO->tmZapped = tmNow;
      FLOATaabbox3D box;
      penO->GetBoundingBox(box);
      Arc a = { avFrom[f], box.Center(), tmNow };
      _aarc.push_back(a);
      ZapSparks(box);
      // (its "zap" - no style of its own: ours scored the zapper's 60 each, the audit's item 8)
      style::SetHitter(19);
      hitlog::From from("aftershock chain");
      knockback::Next kb(0.0f);
      blood::Electric el;
      const BOOL bWasAlive = UsAlive(penO);
      pen->InflictDirectDamage(penO, pen, DMT_EXPLOSION, fHit * weapons::us_fDamageScale, box.Center(), FLOAT3D(0, 1, 0));
      style::SetHitter(0);
      ctOthers++;
      // (one with nails of his own: his aftershock too - its chain, 0.5 at least)
      Electrify(pen, penO, bWasAlive && !UsAlive(penO));
    }
  }
  // (the magnets and the coins about it: on through them)
  if (!s.bWaterOnly) ZapMagnets(pen, vAt, fUk, aulDone);
  if (!s.bWaterOnly) ZapCoins(pen, vAt, fUk, aulDone);
  // (and the water he touches: every enemy in it, any distance, V1 too - water-only, not one zapped within a second)
  for (INDEX b = 0; b < ctBodies; b++) {
    ctOthers += (INDEX)ZapWater(pen, vAt, aiBodies[b], fUk, s.ulEnemy, s.bWaterOnly, &aulDone);
  }
  if (penE != NULL && UsAlive(penE)) {
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    ZapSparks(box);
    // (CONDUCTOR: max(1, its damage x 15) - a water-only one's 1)
    style::AddPoints(Max((INDEX)1, (INDEX)floorf(fUk * 15.0f + 0.5f)), "conductor", weapons::InHand());
    if (fUk > 0.0f) {
      style::SetHitter(19);
      hitlog::From from("aftershock");
      knockback::Next kb(0.0f);
      blood::Electric el;
      pen->InflictDirectDamage(penE, pen, DMT_EXPLOSION, fUk * weapons::us_fDamageScale, vAt, FLOAT3D(0, 1, 0));
      style::SetHitter(0);
    }
  }
  feel::ShakeUk(1.0f);
  const FLOAT fNear = ZapNear(pen, vAt, 75.0f);
  if (fNear > 0.0f) feel::PlayAt(feel::SND_ZAPZAP, fNear, 0.8f + Rnd(-0.1f, 0.1f));
  _ctShocks++;
  _strLast.PrintF("its aftershock%s%s: %d nails, %d magnets - %.2f, %d others zapped", s.bWaterOnly ? " (water-only)" : "",
    s.bDeath ? " (on his death)" : "", ctNails, ctMagnets, fUk, ctOthers);
  US_LOG(SB_TAG " nailgun %s\n", _strLast.str_String);
};

// its Zap: 10 to him where it's caught (up x 1000, exploding him - Sam's explosion's damage: his gibs), its charge
// (the weapon's) from 0; SparksNail (nailZap) on each of his limbs at half their size - here over his body: his middle,
// his head, his arms, his legs
static void Zap(CEntity *pen, CEntity *penE) {
  if (penE != NULL) {
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    const BOOL bWet = InWater(penE);
    _bLastWet = bWet;
    if (penE->GetFlags() & ENF_ALIVE) {
      // (nails or magnets in him: his aftershock coming - the zap itself leaves him alive for it, as its multiplier
      // kept under his health)
      FLOAT fZap = (ZAP_DAMAGE + _zp.fBoost) * weapons::us_fDamageScale;
      if (Electrify(pen, penE)) fZap = Min(fZap, ((CLiveEntity *)penE)->en_fHealth - 0.001f);
      style::SetHitter(8);
      if (fZap > 0.0f) {
        hitlog::From from("zap");
        knockback::Next kb(1000.0f, 0, FLOAT3D(0, 1, 0));
        blood::Electric el;
        pen->InflictDirectDamage(penE, pen, DMT_EXPLOSION, fZap, _zp.vPos, FLOAT3D(0, 1, 0));
      }
      style::SetHitter(0);
    } else {
      // (his death zapped it at once - its DeliverDamage on the dead one still lights the nails in him: its aftershock
      // on to the enemies about, as for a live one - EnemyIdentifier has no "alive" in that. The tester, 2026-11-21:
      // "kill the one the red nailgun's wire is on - no blast, nothing spreads to those near")
      Electrify(pen, penE);
    }
    // (in water: no zap of its own through it any more - his aftershock, 0.5 s on, runs through his water: Electrify.
    // Ours conducted the zap's 10 at once to every enemy in water within 25 u, CONDUCTOR 60 each - D-074)
    _fZap = 0.0f;
    ZapSparks(box);
    const FLOAT fNear = ZapNear(pen, box.Center(), 75.0f);
    if (fNear > 0.0f) feel::PlayAt(feel::SND_ZAPZAP, fNear, 1.0f + Rnd(-0.2f, 0.2f));
    _ctZaps++;
    _strLast.PrintF("its zap: %.1f (%.1f of it the saws') after %.2f s on him", ZAP_DAMAGE + _zp.fBoost, _zp.fBoost,
      _pTimer->CurrentTick() - _zp.tmCaught);
    US_LOG(SB_TAG " nailgun %s\n", _strLast.str_String);
  }
  ZapBreak(pen, TRUE);
};

// a sawblade through the one it's on (Nail's, on his zapperer - each pass, its 0.15 s a hit): its zap 0.5 more,
// its charge 0.5 on - at 5 it zaps (ChargeBoost); its electricLine from it up its cable (thick, 1 s), that line's
// light (0, 0.88, 1; 10 u, 5) as long, its boostSound (ZapperBoost: 0.85, pitch +-0.2) and the line's own (Zap:
// 1, +-0.1), both to 100 u
static void ZapBoost(CEntity *pen) {
  _zp.fBoost += 0.5f;
  _zp.fCharge += 0.5f;
  _ctZapBoosts++;
  const Arc a = { _zp.vPos, ZapStart(pen), _pTimer->CurrentTick(), TRUE };
  _aarc.push_back(a);
  lights::Flash(_zp.vPos, 0.0f, 0.882f, 1.0f, 10.0f, 5.0f, lights::F_NONE, 0.0f, BOOST_LIFE);
  const FLOAT fNear = ZapNear(pen, _zp.vPos, 100.0f);
  if (fNear > 0.0f) {
    feel::PlayAt(feel::SND_ZAPBOOST, fNear, 1.0f + Rnd(-0.2f, 0.2f));
    feel::PlayAt(feel::SND_ZAPLINE, fNear, 1.0f + Rnd(-0.1f, 0.1f));
  }
  _strLast.PrintF("its zap boosted by a saw: %.1f, its charge %.2f", ZAP_DAMAGE + _zp.fBoost, _zp.fCharge);
  US_LOG(SB_TAG " nailgun %s\n", _strLast.str_String);
};

static void Hurt(CEntity *pen, CEntity *penE, FLOAT fUk, const FLOAT3D &vAt, const FLOAT3D &vDir) {
  style::SetHitter(6);
  hitlog::From from("nail");
  knockback::Next kb(3000.0f);
  pen->InflictDirectDamage(penE, pen, DMT_BULLET, fUk * weapons::us_fDamageScale, vAt, vDir);
  style::SetHitter(0);
};

// a sound of the magnet's this far away (its sources' linear roll-off: full within 1 u, none at fMax u)
static FLOAT MagnetNear(const Magnet &m, const FLOAT3D &vEar, FLOAT fMax) {
  return Clamp(1.0f - ((m.vPos - vEar).Length() / U - 1.0f) / (fMax - 1.0f), 0.0f, 1.0f);
};

// its TimeBomb's Beep: its sound (its Beeper's source: to 80 u - ours 40), its Beeper's flash; the next a sixth of the
// time it has left
// (what a magnet holds: its maxWeight, as much more for each one whose field touches its own - its connectedMagnets)
static FLOAT MagnetHolds(size_t k) {
  INDEX ctTouching = 0;
  for (size_t j = 0; j < _amg.size(); j++) {
    if (j != k && (_amg[j].vPos - _amg[k].vPos).Length() < 2.0f * MAGNET_RADIUS * U) ctTouching++;
  }
  return MAGNET_WEIGHT * (ctTouching + 1);
};

static void MagnetBeep(Magnet &m, const FLOAT3D &vEar, FLOAT tmNow) {
  m.fBeep = (MAGNET_LIFE - (tmNow - m.tmArmed)) / 6.0f;
  _ctBeeps++;
  const FLOAT fNear = MagnetNear(m, vEar, 80.0f);
  if (fNear > 0.0f) feel::PlayAt(feel::SND_MAGNETBEEP, fNear, 1.0f);
  // (its Beeper's sprite: the Additive material, not Sprites/Default)
  beams::Flash(m.vPos, "muzzleflashnailgun.tga", 0.32f * 200.0f * 0.1f, 2.5f, 1.0f, FALSE, TRUE);
};

void OnStep(CEntity *pen) {
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT tmNow = _pTimer->CurrentTick();
  // (the aftershocks due)
  for (size_t i = 0; pen != NULL && i < _ashk.size();) {
    if (tmNow >= _ashk[i].tmAt) {
      const Shock s = _ashk[i];
      _ashk.erase(_ashk.begin() + i);
      Aftershock(pen, s);
      continue;
    }
    i++;
  }
  // (the zaps through coins due - each may queue more, on through the coins near it)
  for (size_t i = 0; pen != NULL && i < _acz.size();) {
    if (tmNow >= _acz[i].tmAt) {
      CoinZap cz = _acz[i];
      _acz.erase(_acz.begin() + i);
      CoinZapNow(pen, cz);
      continue;
    }
    i++;
  }
  // (the zaps through magnets due - the same)
  for (size_t i = 0; pen != NULL && i < _amz.size();) {
    if (tmNow >= _amz[i].tmAt) {
      MagnetZap mz = _amz[i];
      _amz.erase(_amz.begin() + i);
      MagnetZapNow(pen, mz);
      continue;
    }
    i++;
  }
  // its charges come back (WeaponCharges.Charge): heat sinks 0.125 a second - the Overheat's in hand not while its
  // trigger's held (its Nailgun.Update: variation 0 && !Fire1; the audit's B14 - ours always till 02.12), the
  // Attractor's nails 5 a second (not while its trigger's held), magnets 3 a second up to 3 less those out, the zapper 1
  // a second up to 5
  const BOOL bOverheatHeld = _bInHand && _iVariant == V_HEAT && _bFireKeyWas;
  if (!(bOverheatHeld && !_bSaw)) _fSinks = Min(_fSinks + dt * 0.125f, 2.0f);
  if (!(bOverheatHeld && _bSaw)) _fSawSinks = Min(_fSawSinks + dt * 0.125f, 1.0f);
  if (!(_bInHand && _bSaw && _iVariant == V_MAGNET && _bFireWas)) _fSaws = Min(_fSaws + dt * 0.5f, 10.0f);
  if (!(_bInHand && _iVariant == V_MAGNET && _bFireWas)) _fAmmo = Min(_fAmmo + dt * 5.0f, 100.0f);
  _fMagnets = Min(_fMagnets + dt * 3.0f, Max(_fMagnets, 3.0f - (FLOAT)_amg.size()));
  _fZap = Min(_fZap + dt, 5.0f);
  // not in hand this tick: its spin and its heat down, its loops off
  if (!_bTicked) {
    _bInHand = FALSE;
    _fSpin = 0.0f;
    _fHeat = Max(_fHeat - dt * 0.3f, 0.0f);
    _bBurnOut = FALSE;
    _bFireWas = FALSE;
    _bFireKeyWas = FALSE;
    feel::Loop(feel::SND_NAILSPIN, FALSE);
    feel::Loop(feel::SND_NAILSTEAM, FALSE);
  }
  _bTicked = FALSE;
  if (pen == NULL) return;
  CWorld *pwo = pen->GetWorld();
  // (CONDUCTOR's arcs: gone after their 0.25 s)
  for (size_t k = 0; k < _aarc.size();) {
    const FLOAT fLife = _aarc[k].bBoost ? BOOST_LIFE : ARC_LIFE;
    if (tmNow - _aarc[k].tmBorn > fLife || tmNow < _aarc[k].tmBorn - 0.01f) _aarc.erase(_aarc.begin() + k);
    else k++;
  }
  // the zapper
  if (_zp.bOn) {
    _zp.vPrev = _zp.vPos;
    _zp.fChargePrev = _zp.fCharge;
    const CPlacement3D plView = aim::Seen(pen, FALSE);
    if (_zp.bAttached) {
      // (on him: where he's moved; his death or its charge full - its zap)
      CEntity *penE = Find(pwo, _zp.ulEnemy);
      FLOAT3D vAt;
      if (penE == NULL || !StuckAt(pwo, _zp.ulEnemy, _zp.vRel, vAt)) {
        ZapGone();
      } else {
        _zp.vPos = vAt;
        _zp.fCharge = Min(_zp.fCharge + dt, 5.0f);
        if (_zp.fCharge >= 5.0f || !(penE->GetFlags() & ENF_ALIVE)) Zap(pen, penE);
      }
    } else {
      // (flying: the player's gravity; its joint - held to 15 u from where it left, the eyes: its way out of it taken
      // away)
      _zp.vVel(2) -= GRAVITY * U * dt;
      FLOAT3D vTo = _zp.vPos + _zp.vVel * dt;
      const FLOAT3D vAnchor = plView.pl_PositionVector;
      const FLOAT fOut = (vTo - vAnchor).Length();
      if (fOut > (ZAP_MAX - 5.0f) * U) {
        const FLOAT3D n = (vTo - vAnchor) / fOut;
        vTo = vAnchor + n * ((ZAP_MAX - 5.0f) * U);
        const FLOAT fV = _zp.vVel % n;
        if (fV > 0.0f) _zp.vVel -= n * fV;
      }
      // (an enemy within its trigger's 1 u - caught; the world met by its box - broken; the rest (corpses, items)
      // passed by)
      const sweep::Hit hW = sweep::Sphere(pen, _zp.vPos, vTo, ZAP_SOLID * U);
      const sweep::Hit hM = sweep::Sphere(pen, _zp.vPos, vTo, ZAP_CATCH * U);
      const BOOL bWorld = hW.pen != NULL && hW.bWorld;
      if (hM.pen != NULL && !hM.bWorld && IsMonster(hM.pen) && (hM.pen->GetFlags() & ENF_ALIVE) &&
        (!bWorld || hM.fDist <= hW.fDist)) {
        // (CheckAttach: a small one - in his middle; a big one - where it met him, turned to it)
        CEntity *penE = hM.pen;
        FLOATaabbox3D box;
        penE->GetBoundingBox(box);
        const BOOL bBig = box.Size()(2) >= ZAP_BIG;
        FLOAT3D vDirMove = vTo - _zp.vPos;
        vDirMove.SafeNormalize();
        const FLOAT3D vMet = _zp.vPos + vDirMove * hM.fDist;
        const FLOAT3D vAt = bBig ? hM.vHit : box.Center();
        if (bBig && (vAt - vMet).Length() > 0.01f) {
          _zp.vFwd = vAt - vMet;
          _zp.vFwd.SafeNormalize();
        }
        FLOATmatrix3D m;
        MakeRotationMatrixFast(m, penE->GetPlacement().pl_OrientationAngle);
        _zp.bAttached = TRUE;
        _zp.ulEnemy = penE->en_ulID;
        _zp.vRel = RelTo(penE, vAt);
        _zp.vFwdRel = _zp.vFwd * !m;
        _zp.vPos = _zp.vPrev = vAt;
        _zp.fCharge = _zp.fChargePrev = 0.0f;
        // (its own sound on, its attach sound, its orb on at the cable's start with its light)
        const FLOAT fNear = ZapNear(pen, vAt, 75.0f);
        feel::Loop(feel::SND_ZAPCHARGE, TRUE);
        feel::Loop(feel::SND_ZAPPULSE, TRUE);
        feel::PlayAt(feel::SND_ZAPATTACH, fNear, 1.0f + Rnd(-0.1f, 0.1f) / 2.5f);
        _zp.iLight = lights::Flash(ZapStart(plView), 0.0f, 0.694f, 1.0f, 10.0f, 5.0f, lights::F_NONE, 0.0f, 0.3f);
        _ctZapCaught++;
        _zp.tmCaught = _pTimer->CurrentTick();
        _strLast = "its zapper on an enemy";
      } else if (bWorld) {
        _zp.vPos = hW.vHit;
        ZapBreak(pen, FALSE);
      } else {
        _zp.vPos = vTo;
      }
    }
    if (_zp.bOn) {
      // (its cable: its length every frame; caught - out of sight (the world between it and the cable's start) or
      // over 20 u: its warnings started, its breakTimer up 1 a second (out of sight 2) - full, broken; back in - all off)
      const FLOAT3D vStart = ZapStart(plView);
      _zp.fDist = (_zp.vPos - vStart).Length();
      if (_zp.bAttached) {
        CCastRay cr(sweep::CastFrom(_zp.vPos), _zp.vPos, vStart);
        cr.cr_ttHitModels = CCastRay::TT_NONE;
        cr.cr_bHitTranslucentPortals = FALSE;
        pwo->CastRay(cr);
        _zp.bBlocked = cr.cr_penHit != NULL;
        if (_zp.fDist > ZAP_MAX * U || _zp.bBlocked) {
          if (_zp.fBreak == 0.0f) {
            feel::Loop(feel::SND_ZAPTIGHTEN, TRUE);
            feel::Loop(feel::SND_ZAPWARNING, TRUE);
          }
          feel::Tune(feel::SND_ZAPTIGHTEN, ZapNear(pen, _zp.vPos, 300.0f), _zp.bBlocked ? 2.0f : 1.0f);
          feel::Tune(feel::SND_ZAPWARNING, ZapNear(pen, _zp.vPos, 150.0f), _zp.bBlocked ? 2.0f : 1.0f);
          _zp.fBreak = Min(_zp.fBreak + dt * (_zp.bBlocked ? 2.0f : 1.0f), 1.0f);
          if (_zp.fBreak >= 1.0f) ZapBreak(pen, FALSE);
        } else {
          if (_zp.fBreak != 0.0f) {
            feel::Loop(feel::SND_ZAPTIGHTEN, FALSE);
            feel::Loop(feel::SND_ZAPWARNING, FALSE);
          }
          _zp.fBreak = 0.0f;
        }
      }
    }
    if (_zp.bOn && _zp.bAttached) {
      // (its sounds by its charge and where they are; its orb's light along the cable; its orb's lightning, 15 a second)
      const FLOAT3D vStart = ZapStart(plView);
      const FLOAT3D vOrb = Lerp(vStart, _zp.vPos, ZapOrbT(_zp.fCharge));
      feel::Tune(feel::SND_ZAPCHARGE, ZapNear(pen, _zp.vPos, 75.0f), 1.0f + _zp.fCharge / 5.0f);
      feel::Tune(feel::SND_ZAPPULSE, ZapNear(pen, vOrb, 100.0f), 1.0f);
      if (_zp.iLight != 0) lights::Move(_zp.iLight, vOrb);
      _zp.fSparkNext -= dt;
      while (_zp.fSparkNext <= 0.0f) {
        _zp.fSparkNext += 1.0f / 15.0f;
        ZapSpark zs;
        zs.tmBorn = tmNow;
        zs.fSize = Rnd(1.0f, 1.5f);
        zs.fAngle = Rnd(0.0f, 360.0f);
        _azs.push_back(zs);
      }
      for (size_t k = 0; k < _azs.size();) {
        if (tmNow - _azs[k].tmBorn > 0.2f) _azs.erase(_azs.begin() + k);
        else k++;
      }
    }
  }
  // the magnets: flying (gravity), stuck where they hit (an enemy: in him) - its TimeBomb started there (none flying:
  // ours beeped from the gun on, its first flash over the view, its 12 s from the shot): a beep at once and each a sixth
  // of the time left after, its Beeper's flash (0.32 x 200 x its 0.1 u) shrinking away; gone 12 s on - or, never stuck,
  // 5 s after the shot (its DestroyIfNotHit). At its end its explosion, BreakParticleMetal - broken metal, its debris'
  // sound. Its enemy dead (or gone) - it goes with him: his Death's DestroyMagnets (ours fell off him and lay out its 12 s)
  _tmStep = tmNow;
  const FLOAT3D vEar = pen->GetPlacement().pl_PositionVector;
  for (size_t i = 0; i < _amg.size();) {
    Magnet &m = _amg[i];
    FLOAT3D vIn;
    const BOOL bHisEnd = m.iState == 2 && !StuckAt(pwo, m.ulEnemy, m.vRel, vIn, TRUE);
    const BOOL bOver = m.tmArmed < 0.0f ? gametime::Since(tmNow, m.tmBorn) > MAGNET_UNSTUCK : gametime::Since(tmNow, m.tmArmed) > MAGNET_LIFE;
    if (tmNow < m.tmBorn - 0.01f || bOver || m.fWear >= 3.0f || bHisEnd || m.bOverload) {
      LaunchSaws(m.vPos);
      Nailbomb(pen, i, m.vPos);
      particles::Spawn("BreakParticleMetal", m.vPos, FLOAT3D(0, 1, 0), FLOAT3D(0, 0, 1));
      _ctMagnetEnds++;
      if (m.bOverload) {
        _ctOverloads++;
        _strLast.PrintF("a magnet overloaded: %.1f in its field (it holds %.0f)", m.fWeight, MagnetHolds(i));
        US_LOG(SB_TAG " nailgun %s\n", _strLast.str_String);
      }
      const FLOAT fNear = MagnetNear(m, vEar, 50.0f);
      if (fNear > 0.0f) feel::PlayAt(feel::SND_MAGNETBREAK, fNear, Rnd(0.9f, 1.1f));
      _amg.erase(_amg.begin() + i);
      continue;
    }
    if (m.tmArmed >= 0.0f) {
      m.fBeep -= dt;
      if (m.fBeep <= 0.0f) MagnetBeep(m, vEar, tmNow);
    }
    // (its trail - from its root: on flying and in an enemy - stuck in the world, off (its tr.emitting))
    const BOOL bTrail = m.iState != 1;
    if (bTrail) TrailStart(m.tr, Root(m), tmNow);
    m.vPrev = m.vPos;
    if (m.iState == 2) m.vPos = vIn;
    if (m.iState == 0) {
      m.vVel(2) -= GRAVITY * U * dt;
      // (along its velocity as it flies - its Update's LookAt)
      const FLOAT fSpeed = m.vVel.Length();
      if (fSpeed > 1.0f * U) {
        m.vFwd = m.vVel / fSpeed;
        m.vRootOff = -m.vFwd * (MAGNET_TOUCH * U);
      }
      const FLOAT3D vStep = m.vVel * dt;
      // its trigger: what's in it now - shot at a wall near, its root to its front - then its front along this step;
      // the world, or a live enemy: stopped there (its OnTriggerEnter). Ours met things by its field's point alone
      const FLOAT fR = HARPOON_TRIGGER_HALF * U;
      const FLOAT3D vRoot = Root(m);
      const FLOAT3D vFront = vRoot + m.vFwd * ((HARPOON_TRIGGER - HARPOON_TRIGGER_HALF) * U);
      struct S { static BOOL Stops(const sweep::Hit &h) {
        return h.pen != NULL && (sweep::IsWorld(h.pen) || (IsMonster(h.pen) && (h.pen->GetFlags() & ENF_ALIVE)));
      } };
      FLOAT3D vMove = vStep;
      sweep::Hit hit = sweep::Sphere(pen, m.bShot ? m.vShot : vRoot, vFront, fR);
      m.bShot = FALSE;
      if (S::Stops(hit)) {
        vMove = FLOAT3D(0, 0, 0);
      } else {
        hit = sweep::Sphere(pen, vFront, vFront + vStep, fR);
        const FLOAT fStep = vStep.Length();
        if (S::Stops(hit) && fStep > 1e-6f) vMove = vStep * (Clamp(hit.fDist, 0.0f, fStep) / fStep);
      }
      const FLOAT3D vTo = m.vPos + vMove;
      const BOOL bLiving = hit.pen != NULL && IsMonster(hit.pen) && (hit.pen->GetFlags() & ENF_ALIVE);
      if (S::Stops(hit)) {
        m.vPos = vTo;
        if (bLiving) {
          // (its field to his middle - the hit limb's bounds' centre; Sam's have one box - the harpoon itself stays)
          FLOATaabbox3D box;
          hit.pen->GetBoundingBox(box);
          const FLOAT3D vRootAt = Root(m), vRootOffWas = m.vRootOff;
          m.vPos = box.Center();
          m.vRootOff = vRootAt - m.vPos;
          // (its root drawn on from where it was a tick ago - not jumping with its field to his middle)
          m.vPrev += vRootOffWas - m.vRootOff;
          m.iState = 2;
          m.tmStuck = _pTimer->CurrentTick();
          m.ulEnemy = hit.pen->en_ulID;
          m.vRel = RelTo(hit.pen, m.vPos);
        } else {
          m.iState = 1;
        }
        m.vVel = FLOAT3D(0, 0, 0);
        // (its own source, 1 to 100 u: in an enemy its enemyHitSound - harpoonPierce, in the world its
        // environmentHitSound - harpoonStop, each 0.4 at 0.9..1.1; then its StartCountdown: its first beep at once)
        const FLOAT fNear = MagnetNear(m, vEar, 100.0f);
        if (fNear > 0.0f && bLiving) feel::PlayAt(feel::SND_DRILLHIT, fNear, Rnd(0.9f, 1.1f));
        else if (fNear > 0.0f) feel::PlayAt(feel::SND_NAILLAST, fNear * 0.4f / 0.5f, Rnd(0.9f, 1.1f) / 1.25f);
        m.tmArmed = tmNow;
        MagnetBeep(m, vEar, tmNow);
        _ctMagnetsStuck++;
      } else {
        m.vPos = vTo;
      }
    }
    if (bTrail) TrailAdd(m.tr, Root(m), tmNow + dt);
    i++;
  }
  // the nails: each gone 5 s from its shot - a saw's 15 (its RemoveTime); not while a magnet holds it, 5 again from its
  // letting go (its MagnetRelease); none in an enemy - all 60 s from the shot (its MasterRemoveTime). Ours held one a
  // magnet had ever touched 60 s: hundreds round the magnets, each swept every tick - the tester's lag, 2026-11-04
  for (size_t i = 0; i < _anl.size();) {
    Nail &n = _anl[i];
    const FLOAT fRemove = NAIL_LIFE * (n.bSaw ? SAW_LIFE_X : 1.0f);
    const BOOL bRemove = n.iState != 2 && (n.bMagnet ? gametime::Since(tmNow, n.tmHeld) > fRemove : gametime::Since(tmNow, n.tmBorn) > fRemove);
    if (tmNow < n.tmBorn - 0.01f || gametime::Since(tmNow, n.tmBorn) > NAIL_LIFE_MAGNET || bRemove) {
      _anl.erase(_anl.begin() + i);
      continue;
    }
    n.vPrev = n.vPos;
    if (n.iState == 2) {
      FLOAT3D vAt;
      if (!StuckAt(pwo, n.ulEnemy, n.vRel, vAt, TRUE)) {
        _anl.erase(_anl.begin() + i);
        continue;
      }
      n.vPos = vAt;
      i++;
      continue;
    }
    if (n.iState == 1) {
      i++;
      continue;
    }
    // (its step: a tick - the first one and its shot's part of the tick before it)
    const FLOAT dtMove = dt + n.fAhead;
    n.fAhead = 0.0f;
    // (a magnet's 25 u: its way turned to it, 85 degrees aside about the vertical - round it - its speed kept)
    INDEX iNear = -1;
    FLOAT fNear = MAGNET_RADIUS * U;
    for (size_t k = 0; k < _amg.size(); k++) {
      const FLOAT f = (_amg[k].vPos - n.vPos).Length();
      if (f < fNear) {
        fNear = f;
        iNear = (INDEX)k;
      }
    }
    FLOAT3D vRound = n.vPos;
    // (its trail: its place at the step's start; its turns round a magnet between)
    TrailStart(n.tr, n.vPos, tmNow);
    FLOAT3D avTurn[8];
    INDEX ctTurns = 0;
    FLOAT fTurnStep = dtMove;
    if (iNear >= 0) {
      // (turned so every 0.008 s - ULTRAKILL's FixedUpdate step, its TimeManager's: the circle it keeps comes of that
      // step's length, about 5.7 of them across. Ours turned once a tick, 0.05 s, and circled six times wider - past the
      // field's edge: the owner's "such a big radius round the magnet")
      n.bMagnet = TRUE;
      n.tmHeld = tmNow;
      // (a nailbomb's nail caught again: plain once more - its MagnetCaught's nbc = null)
      n.ulBurst = 0;
      if (n.bSaw) n.bPunchable = TRUE;   // (its MagnetCaught: a saw punchable)
      // (open, 2026-11-21 - the tester: "the nails circle like the saws, they should be right at the magnet's centre".
      // ULTRAKILL's Nail.FixedUpdate returns at once for a nail that isn't a saw: the 85 degree turns are the saws' only;
      // its plain nails get the Magnet's pull alone (its Update's AddForce on its affectedRbs). That pull, by its code,
      // let nails through or round at ~11 u in a model - not "at the centre" without what else ULTRAKILL's physics does
      // (nails knocking into each other?): kept as it was till it's measured in ULTRAKILL itself - the status line's
      // "held by magnets" is the number to compare)
      const FLOAT fSpeed = n.vVel.Length();
      const INDEX ctSteps = Max((INDEX)ceilf(dtMove / UK_FIXED_STEP - 0.001f), (INDEX)1);
      const FLOAT h = dtMove / ctSteps;
      fTurnStep = h;
      // (punched lately - its punchedTimer 3 s: straight on while no farther from its magnet than at the punch, then
      // turned again - its punchDistance gone)
      const BOOL bPunched = gametime::Since(tmNow, n.tmPunched) < 3.0f && tmNow >= n.tmPunched;
      for (INDEX s = 0; s < ctSteps; s++) {
        FLOAT3D vToMag = _amg[iNear].vPos - vRound;
        const FLOAT fToMag = vToMag.Length();
        if (bPunched && n.fPunchDist > 0.0f && fToMag <= n.fPunchDist) {
          vRound += n.vVel * h;
          if (s + 1 < ctSteps && ctTurns < 8) avTurn[ctTurns++] = vRound;
          continue;
        }
        if (bPunched) n.fPunchDist = 0.0f;
        vToMag.SafeNormalize();
        n.vVel = Turned(vToMag, FLOAT3D(0, 1, 0), 85.0f * n.iTurn) * fSpeed;
        vRound += n.vVel * h;
        if (s + 1 < ctSteps && ctTurns < 8) avTurn[ctTurns++] = vRound;
      }
    } else if (!n.bSaw) {
      n.vVel(2) -= GRAVITY * U * dtMove;
    }
    const FLOAT3D vTo = iNear >= 0 ? vRound : n.vPos + n.vVel * dtMove;
    BOOL bGone = FALSE, bMoved = FALSE;
    CEntity *penFrom = pen;
    FLOAT3D vFrom = n.vPos;
    FLOAT3D vDir = n.vVel;
    vDir.SafeNormalize();
    for (INDEX k = 0; k < 4 && !bGone && !bMoved; k++) {
      const sweep::Hit hit = sweep::Sphere(penFrom, vFrom, vTo,
        (n.bSaw ? NAIL_RADIUS : NAIL_PLAIN_R) * U);
      if (hit.pen == NULL) break;
      if (sweep::IsWorld(hit.pen)) {
        if (n.bSaw) {
          // (a saw: worn out - broken; else off the wall (the super one straight out of it), 0.25 off it - 0.1 by a magnet)
          if (n.fBounces <= 0.0f || hit.pbpo == NULL) {
            bGone = TRUE;
            break;
          }
          FLOAT3D vN = FLOAT3D(hit.pbpo->bpo_pbplPlane->bpl_plAbsolute);
          vN.SafeNormalize();
          const FLOAT fSpeed = n.vVel.Length();
          n.vVel = n.bToNormal ? vN * fSpeed : n.vVel - vN * (2.0f * (n.vVel % vN));
          n.vPos = hit.vHit + vN * (NAIL_RADIUS * U);
          n.fBounces -= n.bMagnet ? 0.1f : 0.25f;
          n.bPunchable = TRUE;
          if (n.bMagnet) n.iTurn = -n.iTurn;
          particles::Spawn("BulletSpark", hit.vHit, vN, FLOAT3D(0, 1, 0));
          bMoved = TRUE;
          break;
        }
        if (n.bMagnet && hit.pbpo != NULL) {
          // (a magnet's: off the wall, a little worn - its hitAmount 0.1 a wall)
          FLOAT3D vN = FLOAT3D(hit.pbpo->bpo_pbplPlane->bpl_plAbsolute);
          vN.SafeNormalize();
          n.vVel = n.vVel - vN * (2.0f * (n.vVel % vN));
          n.vPos = hit.vHit + vN * (NAIL_RADIUS * U);
          n.fBounces -= 0.1f;
          if (n.fBounces <= 0.0f) bGone = TRUE;
          bMoved = TRUE;
          break;
        }
        // (stuck where it hit, gone 5 s after it was fired)
        n.iState = 1;
        n.vPos = hit.vHit;
        n.vAlong = vDir;
        _ctStuck++;
        particles::Spawn("BulletSpark", hit.vHit, -vDir, FLOAT3D(0, 1, 0));
        bMoved = TRUE;
        break;
      }
      if (n.bSaw && IsMonster(hit.pen) && (hit.pen->GetFlags() & ENF_ALIVE)) {
        // (a saw: through him - its hits at once, one off its count; not him again for 0.15 s)
        if (!(n.ulLast == hit.pen->en_ulID && gametime::Since(tmNow, n.tmLast) < 0.15f)) {
          // (the one the zapper's on: its boost first, once a pass whatever its hits at once)
          if (_zp.bOn && _zp.bAttached && _zp.ulEnemy == hit.pen->en_ulID) ZapBoost(pen);
          // (punched - its punched, 3 s of its punchedTimer: each hit x2 (its DamageEnemy); another enemy than its last
          // one ends it - its TouchEnemy's previouslyHitEnemy. Ours never doubled till 02.12 - the audit's arm A1)
          if (n.ulLast != 0 && n.ulLast != hit.pen->en_ulID) n.tmPunched = -100.0f;
          const BOOL bPunchedNow = gametime::Since(tmNow, n.tmPunched) < 3.0f && tmNow >= n.tmPunched;
          if (bPunchedNow) _ctPunchedHits++;
          const FLOAT fSawHit = n.fDamage * (bPunchedNow ? 2.0f : 1.0f);
          // (while he lives - its "!dead": by his health, Sam's ENF_ALIVE comes off later - UsAlive)
          for (INDEX k2 = 0; k2 < n.iMulti && UsAlive(hit.pen); k2++) Hurt(pen, hit.pen, fSawHit, hit.vHit, vDir);
          _ctHits++;
          n.ulLast = hit.pen->en_ulID;
          n.tmLast = tmNow;
          n.fBounces -= 1.0f;
          if (n.fBounces < 1.0f && !n.bToNormal) {
            bGone = TRUE;
            break;
          }
        }
        penFrom = hit.pen;
        vFrom = hit.vHit;
        continue;
      }
      if (IsMonster(hit.pen) && (hit.pen->GetFlags() & ENF_ALIVE)) {
        // (alive before it - its Nail's "dead", taken before its hit - and after it, by his health: Sam's ENF_ALIVE comes
        // off later, UsAlive. Ours read the flag after it: a nailbomb's kill was never NAILBOMBED, 2026-12-01)
        const BOOL bWasAlive = UsAlive(hit.pen);
        if (n.ulBurst == 0 || BombHitFirst(n.ulBurst, hit.pen->en_ulID)) {
          Hurt(pen, hit.pen, n.fDamage * (n.ulBurst != 0 ? n.fBurstMul : 1.0f), hit.vHit, vDir);
        }
        // (a nailbomb's: its style each nail of it that meets him - the damage the burst's first one's alone)
        if (n.ulBurst != 0 && bWasAlive) {
          const BOOL bKilled = !UsAlive(hit.pen);
          style::AddPoints(bKilled ? 120 : 10, bKilled ? "nailbombed" : "nailbombedalive", weapons::InHand());
        }
        _ctHits++;
        // (stuck in him if he lived till it - its "!dead": its place in his space, a little back along its way)
        if (bWasAlive) {
          n.iState = 2;
          n.ulEnemy = hit.pen->en_ulID;
          NailedOf(hit.pen->en_ulID, TRUE)->ctNails++;
          n.vRel = RelTo(hit.pen, hit.vHit - vDir * (0.3f * U));
          n.vAlong = vDir;
          n.vPos = hit.vHit;
        } else {
          bGone = TRUE;
        }
        bMoved = TRUE;
        break;
      }
      // (a corpse, an item, the player: on through it)
      penFrom = hit.pen;
      vFrom = hit.vHit;
    }
    if (bGone) {
      _anl.erase(_anl.begin() + i);
      continue;
    }
    // (its trail: its turns - none if it met something on its way, its end there - and its end)
    if (!bMoved) {
      n.vPos = vTo;
      for (INDEX k = 0; k < ctTurns; k++) TrailAdd(n.tr, avTurn[k], tmNow + fTurnStep * (k + 1));
    }
    TrailAdd(n.tr, n.vPos, tmNow + dt);
    i++;
  }
  // each magnet's weight: the nails and saws flying in its field (its affectedRbs, its sawblades); past what it holds, it
  // goes next tick - its end, its nailbomb
  for (size_t k = 0; k < _amg.size(); k++) _amg[k].fWeight = 0.0f;
  for (size_t i = 0; i < _anl.size() && !_amg.empty(); i++) {
    const Nail &n = _anl[i];
    if (n.iState != 0) continue;
    for (size_t k = 0; k < _amg.size(); k++) {
      if ((_amg[k].vPos - n.vPos).Length() < MAGNET_RADIUS * U) _amg[k].fWeight += n.fMass;
    }
  }
  for (size_t k = 0; k < _amg.size(); k++) {
    if (_amg[k].fWeight > MagnetHolds(k)) _amg[k].bOverload = TRUE;
  }
  // the super saws flying: their hum by the nearest (its source on the saw: 0.25, 1 to 50 u, linear) and each its own
  // light (its Point Light: 1 0.3 0, 15 u, 5 - carried along frame by frame, OnFrame)
  FLOAT fHum = 0.0f;
  for (size_t i = 0; i < _anl.size(); i++) {
    Nail &n = _anl[i];
    if (n.iLook != TL_SAW_HOT || n.iState != 0) continue;
    if (n.iLight == 0) n.iLight = lights::Flash(n.vPos, 1.0f, 0.302f, 0.0f, 15.0f, 5.0f, lights::F_NONE, 0.0f, 0.15f);
    const FLOAT d = (n.vPos - vEar).Length() / U;
    fHum = Max(fHum, Clamp(1.0f - (d - 1.0f) / 49.0f, 0.0f, 1.0f));
  }
  feel::Loop(feel::SND_SAWHUM, fHum > 0.0f);
  feel::Tune(feel::SND_SAWHUM, fHum, 1.0f);
};

void OnFrame(void) {
  if (_anl.empty()) return;
  const FLOAT fLerp = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  for (size_t i = 0; i < _anl.size(); i++) {
    const Nail &n = _anl[i];
    if (n.iLight != 0 && n.iState == 0) lights::Move(n.iLight, Lerp(n.vPrev, n.vPos, fLerp));
  }
};

// the zapper's model files and pictures (tools/convert_zapper.py): its body, its prongs open and closed; its cable's
// texture, its orb's lightning, its orb
static usmd::Model _amdZap[3];
static const char *const _astrZapModel[3] = { "ZapperBody.usmd", "ZapperOpen.usmd", "ZapperClosed.usmd" };
static const char *const _astrZapPic[3] = { "ZapperCable.tga", "ZapperSpark.tga", "ZapperOrb.tga" };
static unsigned int _auZapPic[3] = { 0, 0, 0 };
static unsigned long _aulZapPicGen[3] = { 0, 0, 0 };
static BOOL _abZapPicTried[3] = { FALSE, FALSE, FALSE };

static unsigned int ZapTexture(INDEX i) {
  if (_auZapPic[i] != 0 && _aulZapPicGen[i] == vmdraw::Generation()) return _auZapPic[i];
  if (_abZapPicTried[i] && _auZapPic[i] == 0 && _aulZapPicGen[i] == vmdraw::Generation()) return 0;
  _abZapPicTried[i] = TRUE;
  _aulZapPicGen[i] = vmdraw::Generation();
  INDEX w = 0, h = 0;
  std::vector<UBYTE> aub;
  _auZapPic[i] = tga::Read(_fnmApplicationPath + CTString("Mods\\UltraSam\\Models\\") + _astrZapPic[i], w, h, aub)
    ? vmdraw::MakeTexture(w, h, &aub[0], true) : 0;
  return _auZapPic[i];
};

// a ribbon facing the view from a to b, fW0 wide at a to fW1 at b, its colour at each end; its texture along it (u)
// and across it (v) - a LineRenderer's, stretched
static BOOL ZapRibbon(CAnyProjection3D &apr, const FLOAT3D &a, const FLOAT3D &b, FLOAT fW0, FLOAT fW1, const UBYTE *aub0,
  const UBYTE *aub1, std::vector<float> &afPos, std::vector<float> &afUV, std::vector<UBYTE> &aubCol,
  std::vector<unsigned int> &auIdx) {
  FLOAT3D v0, v1;
  apr->PreClip(a, v0);
  apr->PreClip(b, v1);
  if (v0(3) > -0.05f && v1(3) > -0.05f) return FALSE;
  FLOAT3D vSide = (v1 - v0) * v0;
  if (vSide.Length() < 1e-6f) return FALSE;
  vSide.SafeNormalize();
  const unsigned int n = (unsigned int)(afPos.size() / 3);
  const FLOAT3D av[4] = { v0 - vSide * (fW0 * 0.5f), v0 + vSide * (fW0 * 0.5f), v1 - vSide * (fW1 * 0.5f),
    v1 + vSide * (fW1 * 0.5f) };
  static const float afQUV[8] = { 0, 0, 0, 1, 1, 0, 1, 1 };
  for (INDEX k = 0; k < 4; k++) {
    afPos.push_back(av[k](1)); afPos.push_back(av[k](2)); afPos.push_back(av[k](3));
    afUV.push_back(afQUV[k * 2]); afUV.push_back(afQUV[k * 2 + 1]);
    const UBYTE *aub = k < 2 ? aub0 : aub1;
    for (INDEX c = 0; c < 4; c++) aubCol.push_back(aub[c]);
  }
  auIdx.push_back(n); auIdx.push_back(n + 2); auIdx.push_back(n + 1);
  auIdx.push_back(n + 1); auIdx.push_back(n + 2); auIdx.push_back(n + 3);
  return TRUE;
};

// the nails', saws' and magnets' models (tools/convert_projectile.py - ULTRAKILL's own, the night task of 2026-10-21: ours
// were lines): Nail's (its tip the origin, its body 0.53 u back), NailAlt's and NailAltHeated's blades (Unity's quad
// flat across its way, 3 u and 6 u - the picture's alpha its teeth), Harpoon's Plane002 (from its origin on ahead)
static usmd::Model _mdNail, _mdSaw, _mdSawHot, _mdMagnet;
// (a snapped chainsaw's: Sawed-On's own saw - its body and blade, NailAltChainsaw's, as the thrown one's size)
static usmd::Model _mdChainsaw, _mdChainsawBlade;
static const FLOAT CHAINSAW_SCALE = 0.5f;
static const FLOAT NAIL_LENGTH = 0.531f;  // u: the nail's model back from its tip
struct ModelAt { usmd::Model *pmd; FLOAT3D vAt; FLOATmatrix3D m; FLOAT fSpin; FLOAT fScale; UBYTE aub[3]; };

// where it was at tm by its trail's points (between the two about it - its turns round a magnet kept); none - vElse
static FLOAT3D TrailPlace(const Trail &t, DOUBLE tm, const FLOAT3D &vElse) {
  for (INDEX k = t.ct - 1; k >= 1; k--) {
    const INDEX j0 = TrailIndex(t, k - 1), j1 = TrailIndex(t, k);
    if (t.atm[j0] <= tm && tm <= t.atm[j1]) {
      const FLOAT f = t.atm[j1] > t.atm[j0] ? (FLOAT)((tm - t.atm[j0]) / ((DOUBLE)t.atm[j1] - t.atm[j0])) : 1.0f;
      return Lerp(t.av[j0], t.av[j1], f);
    }
  }
  return vElse;
};

// A trail into the batch: its points still alive (the oldest first) up to its head where it's drawn now - a ribbon facing
// the view; its width, colour and alpha along it from the head (0) to its oldest point (1) by the way between them, as a
// TrailRenderer's curve and gradient go over its length (its oldest point none wide, none seen: a new one tapers to its
// start, not a fan before the eyes); added as ULTRAKILL adds (particles::AddedOver - its light at its head's).
static ULONG _ctTrailsDrawn = 0;
static void TrailDraw(CAnyProjection3D &apr, const Trail &t, INDEX iLook, const FLOAT3D &vHead, DOUBLE tmHead,
  const FLOAT *afLight, std::vector<float> &afPos, std::vector<float> &afUV, std::vector<UBYTE> &aubCol,
  std::vector<unsigned int> &auIdx) {
  const TrailLookData &tl = _atl[iLook];
  FLOAT3D avW[TRAIL_POINTS + 1];
  INDEX ct = 0;
  for (INDEX k = 0; k < t.ct; k++) {
    const INDEX j = TrailIndex(t, k);
    // (gone, or not reached yet - this tick's ahead of what's drawn)
    if (tmHead - t.atm[j] >= tl.fLife || t.atm[j] > tmHead + 0.0001f) continue;
    if (ct > 0 && (t.av[j] - avW[ct - 1]).Length() < 0.01f * U) continue;
    avW[ct++] = t.av[j];
  }
  if (ct > 0 && (vHead - avW[ct - 1]).Length() < 0.01f * U) ct--;
  avW[ct++] = vHead;
  if (ct < 2) return;
  // (its length from the head back)
  FLOAT afAlong[TRAIL_POINTS + 1];
  afAlong[ct - 1] = 0.0f;
  for (INDEX k = ct - 2; k >= 0; k--) afAlong[k] = afAlong[k + 1] + (avW[k + 1] - avW[k]).Length();
  const FLOAT fLen = afAlong[0];
  if (fLen < 0.001f) return;
  FLOAT3D av[TRAIL_POINTS + 1];
  for (INDEX k = 0; k < ct; k++) apr->PreClip(avW[k], av[k]);
  const unsigned int n0 = (unsigned int)(afPos.size() / 3);
  for (INDEX k = 0; k < ct; k++) {
    const FLOAT f = afAlong[k] / fLen;
    // (across the way it goes and the line of sight)
    FLOAT3D vSide = (av[Min(k + 1, ct - 1)] - av[Max(k - 1, (INDEX)0)]) * av[k];
    if (vSide.Length() < 1e-6f) vSide = FLOAT3D(1, 0, 0);
    vSide.SafeNormalize();
    // (us_iUkLooks: the nails' widths' curve smooth - its keys' slopes 0; the saws' straight, as before)
    const BOOL bUk = particles::us_iUkLooks != 0;
    vSide *= tl.fWidth * U * 0.5f * (tl.bEven ? 1.0f : bUk && iLook <= TL_NAIL_HOT ? 1.0f - f * f * (3.0f - 2.0f * f) : 1.0f - f);
    // (its edges its colour, its middle near white - as ULTRAKILL shows it: a cyan saw's trail white down its middle,
    // seen in the owner's game 2026-10-26)
    FLOAT afEdge[4], afMid[4];
    for (INDEX c = 0; c < 3; c++) {
      afEdge[c] = (tl.aubHead[c] + (tl.aubTail[c] - tl.aubHead[c]) * f) / 255.0f;
      afMid[c] = afEdge[c] + (1.0f - afEdge[c]) * TRAIL_CORE;
    }
    afEdge[3] = afMid[3] = tl.fAlpha * (1.0f - f);
    if (bUk) {
      // (its material's shader, no picture across it: one colour from edge to edge)
      particles::TrailAdded(afEdge);
      for (INDEX c = 0; c < 4; c++) afMid[c] = afEdge[c];
    } else {
      particles::AddedOver(afEdge, afLight);
      particles::AddedOver(afMid, afLight);
    }
    for (INDEX s = 0; s < 3; s++) {
      const FLOAT3D v = av[k] + vSide * (FLOAT)(s - 1);
      const FLOAT *afC = s == 1 ? afMid : afEdge;
      afPos.push_back(v(1)); afPos.push_back(v(2)); afPos.push_back(v(3));
      afUV.push_back(0.0f); afUV.push_back(0.0f);
      for (INDEX c = 0; c < 3; c++) aubCol.push_back((UBYTE)Clamp(afC[c] * 255.0f, 0.0f, 255.0f));
      aubCol.push_back(255);
    }
  }
  for (INDEX k = 0; k + 1 < ct; k++) {
    // (two strips: its left edge to its middle, its middle to its right edge)
    for (INDEX s = 0; s < 2; s++) {
      const unsigned int a = n0 + k * 3 + s, b = a + 1, c = a + 3, d = a + 4;
      auIdx.push_back(a); auIdx.push_back(c); auIdx.push_back(b);
      auIdx.push_back(b); auIdx.push_back(c); auIdx.push_back(d);
    }
  }
  _ctTrailsDrawn++;
};

// a nail in the view - its model and its trail (us_bNailBatch): the sphere about where it's drawn out past its model's
// farthest point and its trail's
static ULONG _ctNailsCulled = 0;
static ULONG _ctBatchCompared = 0;   // us_bNailBatch 2: points placed both ways
static FLOAT _fBatchOff = 0.0f;      // ... the most they differed, u of the view
static BOOL NailInView(CAnyProjection3D &apr, const Nail &n, const FLOAT3D &vAt, FLOAT fModel) {
  FLOAT fR = fModel;
  for (INDEX k = 0; k < n.tr.ct; k++) fR = Max(fR, (n.tr.av[TrailIndex(n.tr, k)] - vAt).Length());
  const CProjection3D *ppr = apr;
  return apr->TestSphereToFrustum(vAt * ppr->pr_RotationMatrix + ppr->pr_TranslationVector, fR + 0.2f * U) >= 0;
};

// one to draw: at vAt, its -z along vFwd, turned fSpin degrees about its own y; afLight its light
static void AddModel(std::vector<ModelAt> &amt, usmd::Model &md, const FLOAT3D &vAt, const FLOAT3D &vFwd, FLOAT fSpin,
  const FLOAT *afLight) {
  if (!md.bOk) return;
  ModelAt ma;
  ma.pmd = &md;
  ma.vAt = vAt;
  FLOAT3D vF = vFwd;
  if (vF.Length() < 1e-4f) vF = FLOAT3D(0, 0, -1);
  vF.SafeNormalize();
  ANGLE3D a;
  DirectionVectorToAngles(vF, a);
  MakeRotationMatrixFast(ma.m, a);
  ma.fSpin = fSpin;
  ma.fScale = 1.0f;
  for (INDEX k = 0; k < 3; k++) ma.aub[k] = (UBYTE)Clamp(afLight[k] * 255.0f, 0.0f, 255.0f);
  amt.push_back(ma);
};

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if ((_anl.empty() && _amg.empty() && !_zp.bOn && _aarc.empty()) || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL ||
    _pGfx->GetCurrentAPI() != GAT_OGL || !apr.IsPerspective()) return;
  if (!_mdNail.bTried) usmd::Load(_mdNail, "Nail.usmd", "nail");
  if (!_mdSaw.bTried) usmd::Load(_mdSaw, "Saw.usmd", "saw");
  if (!_mdSawHot.bTried) usmd::Load(_mdSawHot, "SawHeated.usmd", "saw");
  if (!_mdMagnet.bTried) usmd::Load(_mdMagnet, "Magnet.usmd", "magnet");
  if (!_mdChainsaw.bTried) usmd::Load(_mdChainsaw, "Chainsaw.usmd", "saw");
  if (!_mdChainsawBlade.bTried) usmd::Load(_mdChainsawBlade, "ChainsawBlade.usmd", "saw");
  static std::vector<ModelAt> amt;
  amt.clear();
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT fLerp = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  std::vector<float> afPos, afUV;
  std::vector<UBYTE> aubCol;
  std::vector<unsigned int> auIdx;
  // (a line from a to b, so wide, its colour at each end)
  struct L {
    static void Add(CAnyProjection3D &apr, const FLOAT3D &a, const FLOAT3D &b, FLOAT fW, const UBYTE *aub0, const UBYTE *aub1,
      std::vector<float> &afPos, std::vector<float> &afUV, std::vector<UBYTE> &aubCol, std::vector<unsigned int> &auIdx) {
      FLOAT3D v0, v1;
      apr->PreClip(a, v0);
      apr->PreClip(b, v1);
      if (v0(3) > -0.05f && v1(3) > -0.05f) return;
      FLOAT3D vSide = (v1 - v0) * v0;
      if (vSide.Length() < 1e-6f) return;
      vSide.SafeNormalize();
      vSide *= fW * 0.5f;
      const unsigned int n = (unsigned int)(afPos.size() / 3);
      const FLOAT3D av[4] = { v0 - vSide, v0 + vSide, v1 - vSide, v1 + vSide };
      for (INDEX k = 0; k < 4; k++) {
        afPos.push_back(av[k](1)); afPos.push_back(av[k](2)); afPos.push_back(av[k](3));
        afUV.push_back(0.0f); afUV.push_back(0.0f);
        const UBYTE *aub = k < 2 ? aub0 : aub1;
        for (INDEX c = 0; c < 4; c++) aubCol.push_back(aub[c]);
      }
      auIdx.push_back(n); auIdx.push_back(n + 2); auIdx.push_back(n + 1);
      auIdx.push_back(n + 1); auIdx.push_back(n + 2); auIdx.push_back(n + 3);
    }
  };
  static const UBYTE aubSteel[4] = { 170, 170, 175, 255 }, aubHot[4] = { 255, 140, 40, 255 };
  // (their trails: added, after the rest)
  // (as drawn, in double over the step's own length - gametime::Drawn's way: the float sum stepped by ~1 ms late in a game,
  // the nails jumping along their trails)
  const DOUBLE tmDrawn = (DOUBLE)_tmStep + (DOUBLE)fLerp * (DOUBLE)gametime::Step(_tmStep);
  std::vector<float> afT, afTUV;
  std::vector<UBYTE> aubT;
  std::vector<unsigned int> auT;
  for (size_t i = 0; i < _anl.size(); i++) {
    Nail &n = _anl[i];
    // (flying: where its trail's points put it now - round a magnet along its turns, not across them)
    const FLOAT3D vLerp = Lerp(n.vPrev, n.vPos, fLerp);
    const FLOAT3D vAt = n.iState == 0 ? TrailPlace(n.tr, tmDrawn, vLerp) : vLerp;
    if (us_bNailBatch) {
      const FLOAT fModel = (n.bChainsaw ? Max(_mdChainsaw.fReach, _mdChainsawBlade.fReach) * CHAINSAW_SCALE :
        n.bSaw ? Max(Max(_mdSaw.fReach, _mdSawHot.fReach), 0.9f) : Max(_mdNail.fReach, 0.5f) + 0.1f) * U;
      if (!NailInView(aprC, n, vAt, fModel)) {
        _ctNailsCulled++;
        continue;
      }
    }
    // (its light: Sam's picture there - D-025)
    FLOAT afL[3] = { 1, 1, 1 };
    particles::CachedLight(pdp, aprC, vAt, n.lc, afL);
    TrailDraw(aprC, n.tr, n.iLook, vAt, tmDrawn, afL, afT, afTUV, aubT, auT);
    if (n.iState == 0 && n.bChainsaw && _mdChainsaw.bOk) {
      // (a snapped chainsaw: Sawed-On's own saw, whole, along its way - no spin: NailAltChainsaw's Animator has no
      // controller, its Spinner is under an inactive Cube; the thrown one's has none either. Ours spun it as the
      // nailgun's saws - the tester, 2026-11-21: "the saw shot off by the red arm flies spinning, not straight")
      const FLOAT fSpin = 0.0f;
      AddModel(amt, _mdChainsaw, vAt, n.vVel, fSpin, afL);
      amt.back().fScale = CHAINSAW_SCALE;
      if (_mdChainsawBlade.bOk) {
        AddModel(amt, _mdChainsawBlade, vAt, n.vVel, fSpin, afL);
        amt.back().fScale = CHAINSAW_SCALE;
      }
      continue;
    }
    if (n.iState == 0 && n.bSaw && (n.bToNormal ? _mdSawHot.bOk : _mdSaw.bOk)) {
      // (a saw: its blade flat across its way, spinning - the super one ULTRAKILL's heated one, twice as big)
      AddModel(amt, n.bToNormal ? _mdSawHot : _mdSaw, vAt, n.vVel, gametime::Spin(1440.0f), afL);
      continue;
    }
    if (n.iState == 0 && n.bSaw) {
      // (a saw: a spinning blade - a ring of its teeth, the super one orange)
      const FLOAT r = (n.bToNormal ? 0.9f : 0.6f) * U, a0 = gametime::Spin(1440.0f);
      for (INDEX k = 0; k < 8; k++) {
        const FLOAT a = a0 + k * 45.0f, b = a + 45.0f;
        L::Add(aprC, vAt + FLOAT3D(Cos(a) * r, 0, Sin(a) * r), vAt + FLOAT3D(Cos(b) * r * 0.8f, 0, Sin(b) * r * 0.8f),
          0.12f * U, n.bToNormal ? aubHot : aubSteel, n.bToNormal ? aubHot : aubSteel, afPos, afUV, aubCol, auIdx);
      }
      continue;
    }
    if (n.iState == 0) {
      // (flying: its body - not in its first moment, at the muzzle, a band across the view)
      if (gametime::Drawn() - n.tmBorn < 0.03) continue;
      FLOAT3D vDir = n.vVel;
      vDir.SafeNormalize();
      const FLOAT fBody = (_mdNail.bOk ? NAIL_LENGTH : 0.5f) * U;
      if (_mdNail.bOk) AddModel(amt, _mdNail, vAt, vDir, 0.0f, afL);
      else L::Add(aprC, vAt, vAt - vDir * fBody, 0.04f * U, n.bHeated ? aubHot : aubSteel, n.bHeated ? aubHot : aubSteel,
        afPos, afUV, aubCol, auIdx);
    } else if (_mdNail.bOk) {
      // (stuck: its tip in what it hit, its body out along the way it came)
      AddModel(amt, _mdNail, vAt + n.vAlong * (0.1f * U), n.vAlong, 0.0f, afL);
    } else {
      // (stuck: its head out of what it hit)
      L::Add(aprC, vAt - n.vAlong * (0.5f * U), vAt + n.vAlong * (0.1f * U), 0.07f * U, n.bHeated ? aubHot : aubSteel,
        aubSteel, afPos, afUV, aubCol, auIdx);
    }
  }
  // the magnets: its model (a blue spike without it). No ring of its reach: its Sphere (the 25 u field) has a mesh and
  // no renderer - unseen in ULTRAKILL (the tester, 2026-11-21: "a magnet's field is shown, in ULTRAKILL it isn't")
  static const UBYTE aubBlue[4] = { 64, 231, 255, 255 };
  for (size_t i = 0; i < _amg.size(); i++) {
    Magnet &m = _amg[i];
    const FLOAT3D vAt = Lerp(m.vPrev, m.vPos, fLerp);
    FLOAT afL[3] = { 1, 1, 1 };
    particles::CachedLight(pdp, aprC, vAt, m.lc, afL);
    // (its trail from its root - the Harpoon's)
    TrailDraw(aprC, m.tr, TL_MAGNET, vAt + m.vRootOff, tmDrawn, afL, afT, afTUV, aubT, auT);
    if (_mdMagnet.bOk) {
      // (its model from its root along its way: out of what it hit by its trigger's length)
      AddModel(amt, _mdMagnet, vAt + m.vRootOff, m.vFwd, 0.0f, afL);
    } else {
      L::Add(aprC, vAt - FLOAT3D(0, 0.6f * U, 0), vAt + FLOAT3D(0, 0.6f * U, 0), 0.35f * U, aubBlue, aubBlue, afPos, afUV,
        aubCol, auIdx);
    }
  }
  // the zapper: its model (tools/convert_zapper.py) turned along its way - its body in the picture's light (D-025), its
  // prongs open flying, closed caught, shining by themselves; its cable (its LineRenderer: 0.1 u, its Gradient's
  // texture across it) from the gun - grey 0.5, red over its last 10 u, black and white in turn while breaking; caught,
  // its LightningPulseOrb running down it (its Charge glow, 0.75 u), its lightning sprites about it and its pulse line
  // back to the cable's start (0.5 u to nothing, its blue to a clear white, added: its Additive's tint 0.25 x 2)
  const BOOL bZap = _zp.bOn;
  FLOAT3D vZap(0, 0, 0), vZapStart(0, 0, 0), vZapFwd(0, 0, 1), vOrb(0, 0, 0);
  FLOAT afZapLight[3] = { 1, 1, 1 };
  if (bZap) {
    vZap = Lerp(_zp.vPrev, _zp.vPos, fLerp);
    vZapStart = ZapStart(apr->pr_ViewerPlacement);
    vZapFwd = _zp.vFwd;
    if (_zp.bAttached) {
      CEntity *penE = Find(&wo, _zp.ulEnemy);
      if (penE != NULL) {
        FLOATmatrix3D m;
        MakeRotationMatrixFast(m, penE->GetPlacement().pl_OrientationAngle);
        vZapFwd = _zp.vFwdRel * m;
      }
      vOrb = Lerp(vZapStart, vZap, ZapOrbT(Lerp(_zp.fChargePrev, _zp.fCharge, fLerp)));
    }
    static particles::LightCache lc;
    particles::CachedLight(pdp, aprC, vZap, lc, afZapLight);
    for (INDEX k = 0; k < 3; k++) if (!_amdZap[k].bTried) usmd::Load(_amdZap[k], _astrZapModel[k], "zapper");
  }
  if (auIdx.empty() && !bZap && _aarc.empty() && amt.empty() && auT.empty()) return;
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  // the nails', saws' and magnets' models: in their light; the saws' blades cut out by their picture's alpha. Each kind
  // in one draw, its copies one after another in the same buffers every frame (us_bNailBatch; 0: one draw each)
  if (us_bNailBatch) {
    static std::vector<float> afBV, afBUV;
    static std::vector<UBYTE> aubBC;
    static std::vector<unsigned int> auBI;
    const CProjection3D *ppr = aprC;
    for (size_t k0 = 0; k0 < amt.size(); k0++) {
      usmd::Model &md = *amt[k0].pmd;
      // (a kind drawn already - with its first)
      size_t kFirst = 0;
      while (amt[kFirst].pmd != &md) kFirst++;
      if (kFirst != k0) continue;
      const INDEX ctV = (INDEX)md.afPos.size() / 3;
      afBV.clear();
      afBUV.clear();
      aubBC.clear();
      auBI.clear();
      for (size_t k = k0; k < amt.size(); k++) {
        const ModelAt &ma = amt[k];
        if (ma.pmd != &md) continue;
        const unsigned int uBase = (unsigned int)(afBV.size() / 3);
        // (one matrix a copy - the view's turn, its own, its spin about its y, its scale - and the view's place after it:
        // each point one product, not four and the projection's own call. us_bNailBatch 2: that call too, the most the
        // two ways differ noted)
        const FLOAT fC = Cos(ma.fSpin), fS = Sin(ma.fSpin);
        FLOATmatrix3D mSpin;
        mSpin(1, 1) = fC;   mSpin(1, 2) = 0.0f; mSpin(1, 3) = -fS;
        mSpin(2, 1) = 0.0f; mSpin(2, 2) = 1.0f; mSpin(2, 3) = 0.0f;
        mSpin(3, 1) = fS;   mSpin(3, 2) = 0.0f; mSpin(3, 3) = fC;
        FLOATmatrix3D mC = ppr->pr_RotationMatrix * ma.m * mSpin;
        const FLOAT fScale = U * ma.fScale;
        for (INDEX r = 1; r <= 3; r++) for (INDEX c = 1; c <= 3; c++) mC(r, c) *= fScale;
        const FLOAT3D vT = ma.vAt * ppr->pr_RotationMatrix + ppr->pr_TranslationVector;
        afBV.resize(afBV.size() + ctV * 3);
        aubBC.resize(aubBC.size() + ctV * 4);
        float *pf = &afBV[uBase * 3];
        UBYTE *pub = &aubBC[uBase * 4];
        const float *pfIn = &md.afPos[0];
        for (INDEX v = 0; v < ctV; v++) {
          const FLOAT x = pfIn[v * 3], y = pfIn[v * 3 + 1], z = pfIn[v * 3 + 2];
          pf[v * 3] = mC(1, 1) * x + mC(1, 2) * y + mC(1, 3) * z + vT(1);
          pf[v * 3 + 1] = mC(2, 1) * x + mC(2, 2) * y + mC(2, 3) * z + vT(2);
          pf[v * 3 + 2] = mC(3, 1) * x + mC(3, 2) * y + mC(3, 3) * z + vT(3);
          pub[v * 4] = ma.aub[0]; pub[v * 4 + 1] = ma.aub[1]; pub[v * 4 + 2] = ma.aub[2]; pub[v * 4 + 3] = 255;
        }
        if (us_bNailBatch == 2) {
          for (INDEX v = 0; v < ctV; v++) {
            const FLOAT x = pfIn[v * 3], y = pfIn[v * 3 + 1], z = pfIn[v * 3 + 2];
            const FLOAT3D vLocal(x * fC - z * fS, y, x * fS + z * fC);
            FLOAT3D vView;
            aprC->PreClip(ma.vAt + (vLocal * fScale) * ma.m, vView);
            _fBatchOff = Max(_fBatchOff, (vView - FLOAT3D(pf[v * 3], pf[v * 3 + 1], pf[v * 3 + 2])).Length());
            _ctBatchCompared++;
          }
        }
        afBUV.insert(afBUV.end(), md.afUV.begin(), md.afUV.end());
        const size_t iI = auBI.size();
        auBI.resize(iI + md.auIdx.size());
        for (size_t q = 0; q < md.auIdx.size(); q++) auBI[iI + q] = uBase + md.auIdx[q];
      }
      const BOOL bCut = &md == &_mdSaw || &md == &_mdSawHot;
      if (bCut) vmdraw::SetCutoff(0.5f);
      vmdraw::DrawWorld(afProj, afRange, usmd::Texture(md), &afBV[0], &afBUV[0], &aubBC[0], (int)(afBV.size() / 3),
        &auBI[0], (int)auBI.size(), bCut ? 5 : 0);
    }
  }
  for (size_t k = 0; k < amt.size() && !us_bNailBatch; k++) {
    const ModelAt &ma = amt[k];
    usmd::Model &md = *ma.pmd;
    const INDEX ctV = (INDEX)md.afPos.size() / 3;
    std::vector<float> afV(ctV * 3);
    std::vector<UBYTE> aubC(ctV * 4, 255);
    const FLOAT fC = Cos(ma.fSpin), fS = Sin(ma.fSpin);
    for (INDEX v = 0; v < ctV; v++) {
      const FLOAT x = md.afPos[v * 3], y = md.afPos[v * 3 + 1], z = md.afPos[v * 3 + 2];
      const FLOAT3D vLocal(x * fC - z * fS, y, x * fS + z * fC);
      FLOAT3D vView;
      aprC->PreClip(ma.vAt + (vLocal * (U * ma.fScale)) * ma.m, vView);
      afV[v * 3] = vView(1); afV[v * 3 + 1] = vView(2); afV[v * 3 + 2] = vView(3);
      for (INDEX c = 0; c < 3; c++) aubC[v * 4 + c] = ma.aub[c];
    }
    const BOOL bCut = ma.pmd == &_mdSaw || ma.pmd == &_mdSawHot;
    if (bCut) vmdraw::SetCutoff(0.5f);
    vmdraw::DrawWorld(afProj, afRange, usmd::Texture(md), &afV[0], &md.afUV[0], &aubC[0], ctV, &md.auIdx[0],
      (int)md.auIdx.size(), bCut ? 5 : 0);
  }
  if (bZap) {
    // (its model: Sam's -z its forward)
    ANGLE3D a;
    DirectionVectorToAngles(vZapFwd, a);
    FLOATmatrix3D mRot;
    MakeRotationMatrixFast(mRot, a);
    for (INDEX k = 0; k < 3; k++) {
      if (k == 1 && _zp.bAttached) continue;
      if (k == 2 && !_zp.bAttached) continue;
      usmd::Model &md = _amdZap[k];
      if (!md.bOk) continue;
      const INDEX ctV = (INDEX)md.afPos.size() / 3;
      std::vector<float> afV(ctV * 3);
      std::vector<UBYTE> aubC(ctV * 4, 255);
      for (INDEX v = 0; v < ctV; v++) {
        const FLOAT3D vLocal(md.afPos[v * 3], md.afPos[v * 3 + 1], md.afPos[v * 3 + 2]);
        FLOAT3D vView;
        aprC->PreClip(vZap + (vLocal * U) * mRot, vView);
        afV[v * 3] = vView(1); afV[v * 3 + 1] = vView(2); afV[v * 3 + 2] = vView(3);
        if (k == 0) for (INDEX c = 0; c < 3; c++) aubC[v * 4 + c] = (UBYTE)Clamp(afZapLight[c] * 255.0f, 0.0f, 255.0f);
      }
      vmdraw::DrawWorld(afProj, afRange, usmd::Texture(md), &afV[0], &md.afUV[0], &aubC[0], ctV, &md.auIdx[0],
        (int)md.auIdx.size(), 0);
    }
    // (its cable)
    UBYTE aubCable[4] = { 128, 128, 128, 255 };
    if (_zp.fBreak > 0.0f) {
      const UBYTE c = fmodf(_zp.fBreak, 0.1f) > 0.05f ? 0 : 255;
      aubCable[0] = aubCable[1] = aubCable[2] = c;
    } else {
      const FLOAT d = (vZap - vZapStart).Length() / U;
      if (d > ZAP_MAX - 10.0f) {
        const FLOAT f = Clamp((ZAP_MAX - d) / 10.0f, 0.0f, 1.0f);
        aubCable[0] = (UBYTE)(255.0f + (128.0f - 255.0f) * f);
        aubCable[1] = aubCable[2] = (UBYTE)(128.0f * f);
      }
    }
    std::vector<float> afC, afCUV;
    std::vector<UBYTE> aubCC;
    std::vector<unsigned int> auC;
    if (ZapRibbon(aprC, vZapStart, vZap, 0.1f * U, 0.1f * U, aubCable, aubCable, afC, afCUV, aubCC, auC)) {
      vmdraw::DrawWorld(afProj, afRange, ZapTexture(0), &afC[0], &afCUV[0], &aubCC[0], (int)afC.size() / 3, &auC[0],
        (int)auC.size(), 0);
    }
  }
  if (!auIdx.empty()) {
    vmdraw::DrawWorld(afProj, afRange, 0, &afPos[0], &afUV[0], &aubCol[0], (int)afPos.size() / 3, &auIdx[0], (int)auIdx.size(), 2);
  }
  if (!auT.empty()) {
    vmdraw::DrawWorld(afProj, afRange, 0, &afT[0], &afTUV[0], &aubT[0], (int)afT.size() / 3, &auT[0], (int)auT.size(), 1);
  }
  if (!_aarc.empty()) {
    // (CONDUCTOR's arcs: from the zapped one to each through the water - six jagged steps, blue, added, fading; a
    // saw's boost's up the zapper's cable, thicker)
    std::vector<float> afA, afAUV;
    std::vector<UBYTE> aubA;
    std::vector<unsigned int> auA;
    const DOUBLE tmA = gametime::Drawn();
    for (size_t k = 0; k < _aarc.size(); k++) {
      const Arc &a = _aarc[k];
      const FLOAT f = Clamp(1.0f - (FLOAT)(tmA - a.tmBorn) / (a.bBoost ? BOOST_LIFE : ARC_LIFE), 0.0f, 1.0f);
      const FLOAT w = (a.bBoost ? BOOST_WIDTH : 0.15f) * U;
      const UBYTE aubC[4] = { 60, 160, 255, (UBYTE)(255.0f * f) };
      FLOAT3D vWas = a.v0;
      for (INDEX j = 1; j <= 6; j++) {
        FLOAT3D v = Lerp(a.v0, a.v1, j / 6.0f);
        if (j < 6) v += FLOAT3D(Rnd(-0.4f, 0.4f), Rnd(-0.4f, 0.4f), Rnd(-0.4f, 0.4f)) * U;
        ZapRibbon(aprC, vWas, v, w, w, aubC, aubC, afA, afAUV, aubA, auA);
        vWas = v;
      }
    }
    if (!auA.empty()) vmdraw::DrawWorld(afProj, afRange, 0, &afA[0], &afAUV[0], &aubA[0], (int)afA.size() / 3, &auA[0],
      (int)auA.size(), 1);
  }
  if (bZap && _zp.bAttached) {
    // (its pulse line: added)
    static const UBYTE aubP0[4] = { 0, 78, 128, 255 }, aubP1[4] = { 128, 128, 128, 0 };
    std::vector<float> afP, afPUV;
    std::vector<UBYTE> aubPC;
    std::vector<unsigned int> auP;
    if (ZapRibbon(aprC, vOrb, vZapStart, 0.5f * U, 0.0f, aubP0, aubP1, afP, afPUV, aubPC, auP)) {
      vmdraw::DrawWorld(afProj, afRange, 0, &afP[0], &afPUV[0], &aubPC[0], (int)afP.size() / 3, &auP[0], (int)auP.size(), 1);
    }
    // (its orb and its lightning: sprites facing the view, blended)
    FLOAT3D vO;
    aprC->PreClip(vOrb, vO);
    if (vO(3) < -0.05f) {
      const DOUBLE tmNow = gametime::Drawn();
      for (INDEX s = -1; s < (INDEX)_azs.size(); s++) {
        const FLOAT fR = (s < 0 ? 0.85f : _azs[s].fSize) * 0.5f * U;
        if (s >= 0 && tmNow - _azs[s].tmBorn > 0.2) continue;
        const FLOAT a = s < 0 ? 0.0f : _azs[s].fAngle;
        const FLOAT c = Cos(a) * fR, si = Sin(a) * fR;
        const float afQ[12] = { vO(1) - c + si, vO(2) - si - c, vO(3),  vO(1) + c + si, vO(2) + si - c, vO(3),
          vO(1) - c - si, vO(2) - si + c, vO(3),  vO(1) + c - si, vO(2) + si + c, vO(3) };
        static const float afQUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
        static const UBYTE aubW[16] = { 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255 };
        static const unsigned int auQ[6] = { 0, 1, 2, 2, 1, 3 };
        const unsigned int uTex = ZapTexture(s < 0 ? 2 : 1);
        if (uTex != 0) vmdraw::DrawWorld(afProj, afRange, uTex, afQ, afQUV, aubW, 4, auQ, 6, 2);
      }
    }
  }
  vmdraw::End();
};

// (its models read ahead - a world's load, Main's US_OnWorldLoad: their first use read them then, a hitch)
void Preload(void) {
  if (!_mdNail.bTried) usmd::Load(_mdNail, "Nail.usmd", "nail");
  if (!_mdSaw.bTried) usmd::Load(_mdSaw, "Saw.usmd", "saw");
  if (!_mdSawHot.bTried) usmd::Load(_mdSawHot, "SawHeated.usmd", "saw");
  if (!_mdMagnet.bTried) usmd::Load(_mdMagnet, "Magnet.usmd", "magnet");
  if (!_mdChainsaw.bTried) usmd::Load(_mdChainsaw, "Chainsaw.usmd", "saw");
  if (!_mdChainsawBlade.bTried) usmd::Load(_mdChainsawBlade, "ChainsawBlade.usmd", "saw");
  for (INDEX k = 0; k < 3; k++) if (!_amdZap[k].bTried) usmd::Load(_amdZap[k], _astrZapModel[k], "zapper");
};

void TestMagnet(CEntity *pen, const char *strArgs) {
  if (pen == NULL) return;
  // ("clear": the magnets gone, no end of theirs - the next check's nails not pulled)
  if (strcmp(strArgs, "clear") == 0) {
    _amg.clear();
    _amz.clear();
    US_LOG(SB_TAG " test magnet: all cleared\n");
    return;
  }
  // ("<m ahead> [m up]": its field there along the view, stuck in the world as if shot down into it - armed now)
  FLOAT fDist = 5.0f, fUp = 0.0f;
  sscanf(strArgs, "%f %f", &fDist, &fUp);
  CPlayerEntity *ppl = (CPlayerEntity *)pen;
  CPlacement3D plView = ppl->en_plViewpoint;
  plView.RelativeToAbsolute(pen->GetPlacement());
  FLOATmatrix3D mView;
  MakeRotationMatrixFast(mView, plView.pl_OrientationAngle);
  Magnet m;
  m.vPos = m.vPrev = plView.pl_PositionVector + FLOAT3D(0, 0, -1) * mView * fDist + FLOAT3D(0, fUp, 0);
  m.vVel = FLOAT3D(0, 0, 0);
  m.tmBorn = _pTimer->CurrentTick();
  m.fBeep = 0.0f;
  m.iState = 1;
  m.ulEnemy = 0;
  m.vRel = FLOAT3D(0, 0, 0);
  m.fWear = 0.0f;
  m.tmStuck = -1.0f;
  m.tmArmed = _pTimer->CurrentTick();
  m.vFwd = FLOAT3D(0, -1, 0);
  m.vRootOff = -m.vFwd * (MAGNET_TOUCH * U);
  m.fWeight = 0.0f;
  m.bOverload = FALSE;
  m.ulID = ++_ulMagnetIDs;
  m.tmRelay = -100.0f;
  TrailClear(m.tr);
  _amg.push_back(m);
  US_LOG(SB_TAG " test magnet: %.1f m ahead, %.1f m up (%u)\n", fDist, fUp, m.ulID);
};

void Reset(void) {
  _anl.clear();
  _amg.clear();
  _ashk.clear();
  _tmPlayerZapped = -1000.0f;
  _acz.clear();
  _amz.clear();
  _anld.clear();
  _abh.clear();
  _fHeat = 0.0f;
  _fSinks = 2.0f;
  _fCool = 0.0f;
  _fAmmo = 100.0f;
  _fMagnets = 3.0f;
  _fZap = 5.0f;
  _fSpin = 0.0f;
  _fSaws = 10.0f;
  _fSawSinks = 1.0f;
  // (its light went with the old world)
  _zp.iLight = 0;
  ZapGone();
  _aarc.clear();
  _bBurnOut = FALSE;
  _bInHand = _bTicked = _bFireWas = FALSE;
  feel::Loop(feel::SND_NAILSPIN, FALSE);
  feel::Loop(feel::SND_NAILSTEAM, FALSE);
  feel::Loop(feel::SND_SAWHUM, FALSE);
};

ULONG Fired(void) { return _ctFired; };
ULONG Hits(void) { return _ctHits; };

CTString Status(void) {
  static const char *astr[3] = { "the Attractor", "the Overheat", "the JumpStart" };
  // (the flying nails a magnet holds: how far from it - the nearest one - on average and at most; saws apart)
  FLOAT fNailSum = 0.0f, fNailMax = 0.0f, fSawSum = 0.0f;
  INDEX ctNailHeld = 0, ctSawHeld = 0;
  for (size_t i = 0; i < _anl.size(); i++) {
    const Nail &n = _anl[i];
    if (n.iState != 0 || !n.bMagnet || _amg.empty()) continue;
    FLOAT fNear = 1e9f;
    for (size_t k = 0; k < _amg.size(); k++) fNear = Min(fNear, (_amg[k].vPos - n.vPos).Length() / U);
    if (fNear > MAGNET_RADIUS) continue;
    if (n.bSaw) { fSawSum += fNear; ctSawHeld++; }
    else { fNailSum += fNear; fNailMax = Max(fNailMax, fNear); ctNailHeld++; }
  }
  CTString strHeld(0, "held by magnets: %d nails %.2f u off on average (%.2f at most), %d saws %.2f u off; ", ctNailHeld,
    ctNailHeld > 0 ? fNailSum / ctNailHeld : 0.0f, fNailMax, ctSawHeld, ctSawHeld > 0 ? fSawSum / ctSawHeld : 0.0f);
  // (those stuck in the world: how far off the farthest is, over the floor - tests: one shot through a wall sticks beyond it)
  const CEntity *penMe = player::Local();
  FLOAT fStuckFar = 0.0f;
  INDEX ctStuckNow = 0;
  for (size_t i = 0; i < _anl.size() && penMe != NULL; i++) {
    if (_anl[i].iState != 1) continue;
    FLOAT3D v = _anl[i].vPos - penMe->GetPlacement().pl_PositionVector;
    v(2) = 0.0f;
    fStuckFar = Max(fStuckFar, v.Length());
    ctStuckNow++;
  }
  strHeld += CTString(0, "stuck in the world now %d, the farthest %.2f m off; ", ctStuckNow, fStuckFar);
  // (each magnet's health spent, of its 3; the newest's field from his eyes - tests)
  if (!_amg.empty()) {
    strHeld += "magnets worn:";
    for (size_t k = 0; k < _amg.size() && k < 6; k++) {
      strHeld += CTString(0, " %.1f%s", _amg[k].fWear, _amg[k].iState == 2 ? " in an enemy" : "");
    }
    strHeld += "; ";
    if (penMe != NULL) {
      CPlacement3D plEyes = ((CPlayerEntity *)penMe)->en_plViewpoint;
      plEyes.RelativeToAbsolute(penMe->GetPlacement());
      strHeld += CTString(0, "the newest %.2f m from the eyes; ", (_amg.back().vPos - plEyes.pl_PositionVector).Length());
    }
  }
  return CTString(0, "nailgun %s: %s%s%s; heat %.2f, heat sinks %.2f%s, nails %.0f, magnets %.1f (%d out), spin %.0f; "
    "%u nails fired, %u hits, %u stuck in the world, %u flying or stuck now; %u magnets (%u beeps, %u ended, %u overloaded), %u burn-outs; saws %.1f, "
    "saw heat sink %.2f, %u saws, %u super saws, %u launched by a magnet's end, %u trails drawn, %u nails out of the view not built (%s; %u points placed both ways, off %.6f at most), %u magnets stuck, %u slammed; zapper %s (charge %.1f, cable %.1f u, break %.2f%s), recharge %.1f, "
    "%u caught, %u zaps (the last %s), %u saw boosts (its zap %.1f), %u broken (%u snapped), %u conducted (%u on him, %u kept off), %u aftershocks (%u on a death), %u zaps through magnets, %u punched saws' hits x2, %u nailbombs, %u chainsaws turned saws; %slast: %s",
    us_bNailgun ? "on" : "off", astr[Clamp(_iVariant, 0L, 2L)], _bSaw ? " (its sawblade launcher)" : "",
    _bInHand ? " in hand" : "", _fHeat, _fSinks,
    _bBurnOut ? " (burning out)" : "", _fAmmo, _fMagnets, (INDEX)_amg.size(), _fSpin, _ctFired, _ctHits, _ctStuck,
    (INDEX)_anl.size(), _ctMagnets, _ctBeeps, _ctMagnetEnds, _ctOverloads, _ctBurnOuts, _fSaws, _fSawSinks, _ctSaws, _ctSuperSaws, _ctSawsLaunched, _ctTrailsDrawn, _ctNailsCulled, us_bNailBatch ? "each kind one draw" : "one draw each", _ctBatchCompared, _fBatchOff, _ctMagnetsStuck, _ctSlamBreaks,
    !_zp.bOn ? "none" : _zp.bAttached ? "on an enemy" : "flying", _zp.fCharge, _zp.fDist / U, _zp.fBreak,
    _zp.bBlocked ? ", blocked" : "", _fZap, _ctZapCaught, _ctZaps, _bLastWet ? "in water" : "dry", _ctZapBoosts, ZAP_DAMAGE + _zp.fBoost, _ctZapBreaks, _ctZapSnaps, _ctConducted, _ctSelfZaps, _ctSelfZapsKept, _ctShocks, _ctDeathShocks, _ctMagnetZaps, _ctPunchedHits, _ctNailbombs, _ctChainsaws, strHeld.str_String, _strLast.str_String);
};

}; // namespace

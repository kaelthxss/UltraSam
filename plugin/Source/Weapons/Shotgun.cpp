/* UltraSam - ULTRAKILL's shotgun's primary fire. See Shotgun.h. */
#include "StdH.h"
#include "GameTime.h"
#include "HitLog.h"
#include "Knockback.h"
#include "Shotgun.h"
#include "DualWield.h"
#include "UsWeapons.h"
#include "UsMove.h"
#include "Feel.h"
#include "TimeStop.h"
#include "Style.h"
#include "Particles.h"
#include "VmDraw.h"
#include "Tga.h"
#include "Lights.h"
#include "Blast.h"
#include "Fist.h"
#include "SBridge.h"
#include "Sweep.h"
#include "Usmd.h"
#include "Beams.h"
#include "Aim.h"
#include "Coins.h"
#include <vector>
#include <stdlib.h>

namespace shotgun {

static const FLOAT U = 1.9f / 2.9f;   // m in a unit (D-013)
// its Shotgun's and its pellet's (Shotgun Projectile) numbers
static const INDEX PELLETS = 12;
static const FLOAT SPREAD = 10.0f;        // deg each way, about each axis
static const FLOAT SPEED = 75.0f, SPEED_RND = 10.0f;   // u/s
static const FLOAT DAMAGE = 1.0f / 4.0f;  // its damage 1, a player's bullet's / 4
static const FLOAT RADIUS = 0.1f;         // u, its trigger sphere: r 0.5 on a root scaled 0.2 ("Shotgun Projectile";
                                          // ours was 0.5 - the scale missed), x4 boosted
static const FLOAT LIFE = 5.0f;
static const FLOAT TRAIL_TIME = 0.1f, TRAIL_WIDTH = 0.5f;
static const FLOAT ZONE = 4.0f, ZONE_DAMAGE = 4.0f;   // its point-blank ray
static const FLOAT PUSH = 1.0f;           // u/s the player's pushed along the view
static const FLOAT HIT_STOP = 0.005f;

struct Pellet {
  FLOAT3D vPos, vPrev, vDir;
  FLOAT fSpeed;   // u/s
  FLOAT tmBorn;
  BOOL bBoosted;  // punched (its projectile boost): twice as fast, 4 x its sphere, no damage of its own - an Explosion
};
// the punch's reach for a pellet (its raycast and box cast 4 u ahead, its 0.3 box, its parry zone around the view)
static const FLOAT BOOST_REACH = 4.0f, BOOST_OFF = 1.5f;
// (made human - the owner: "a bigger window, Sam's ticks": a pellet of a shot in the last us_fBoostAfter s at any distance,
// the one nearest the view's line)
FLOAT us_fBoostAfter = 0.3f;
static std::vector<Pellet> _apl;
static ULONG _ctShots = 0, _ctPellets = 0, _ctHits = 0, _ctWall = 0, _ctZone = 0, _ctDrawn = 0, _ctBoosted = 0;
static CTString _strLast = "none";

static FLOAT Rnd(FLOAT f0, FLOAT f1) { return f0 + (f1 - f0) * (rand() / (FLOAT)RAND_MAX); };
static INDEX _iLight = 0;   // the flying pellets' light (Lights.h)

// its pellet's own body: a ball 0.2 u across (Unity's sphere at its scale 0.2), FriendlyBullet - its yellow (255, 216,
// 0), shining by itself; a round dot facing the view (its own small picture, made here)
static const FLOAT BALL = 0.2f;
static unsigned int _uBall = 0;
static unsigned long _ulBallGen = 0;

static unsigned int BallTexture(void) {
  if (_uBall != 0 && _ulBallGen == vmdraw::Generation()) return _uBall;
  _ulBallGen = vmdraw::Generation();
  UBYTE aub[16 * 16 * 4];
  for (INDEX y = 0; y < 16; y++) {
    for (INDEX x = 0; x < 16; x++) {
      const FLOAT dx = x - 7.5f, dy = y - 7.5f;
      const FLOAT f = Clamp(8.0f - Sqrt(dx * dx + dy * dy), 0.0f, 1.0f);
      UBYTE *p = &aub[(y * 16 + x) * 4];
      p[0] = p[1] = p[2] = 255;
      p[3] = (UBYTE)(f * 255.0f);
    }
  }
  _uBall = vmdraw::MakeTexture(16, 16, aub, false);
  return _uBall;
};

// its muzzle flash (ShotgunMuzzleFlash: a star sprite, its own picture) at the muzzle - in the view's space, where the
// gun's barrel ends; drawn over the world, shrinking and fading over FLASH_TIME [check by eye: ULTRAKILL's sprite is
// 7.7 u, kept by its prefab a moment - here smaller and quicker, not to fill the screen]
static const FLOAT FLASH_TIME = 0.08f, FLASH_SIZE = 2.5f;   // s; u across
static const FLOAT3D FLASH_AT(0.3f, -0.35f, -1.6f);         // u: right, up, ahead (the view's)
// (as drawn - gametime::Drawn)
static DOUBLE _tmFlash = -1000.0;
static DOUBLE _atmFlashCopy[dualwield::MAX_COPIES] = { -1000.0, -1000.0, -1000.0, -1000.0, -1000.0, -1000.0 };
static unsigned int _uFlash = 0;
static unsigned long _ulFlashGen = 0;
static BOOL _bFlashTried = FALSE;

static unsigned int FlashTexture(void) {
  if (_uFlash != 0 && _ulFlashGen == vmdraw::Generation()) return _uFlash;
  if (_bFlashTried && _uFlash == 0 && _ulFlashGen == vmdraw::Generation()) return 0;
  _bFlashTried = TRUE;
  _ulFlashGen = vmdraw::Generation();
  INDEX w = 0, h = 0;
  std::vector<UBYTE> aub;
  _uFlash = tga::Read(_fnmApplicationPath + "Mods\\UltraSam\\Particles\\sprite_muzzleflashshotgun.tga", w, h, aub)
    ? vmdraw::MakeTexture(w, h, &aub[0], true) : 0;
  return _uFlash;
};

// ULTRAKILL's own (us_iUkLooks): ShotgunMuzzleFlash at its ShootPoint - each Shoot's, the overpumped one's too, and a core's throw's
// (ShootSinks): its star 0.32 x 3 x 8 = 7.68 u, shrinking and fading 7.5 a second; its light 1, 0.575, 0 of 20 u, intensity
// 20, its range down 80 a second. Ours was a 2.5 u star, no light, none at a throw (its frames beside ours, 2026-12-03)
static void MuzzleFlashUk(CEntity *pen) {
  const CPlacement3D plView = aim::Seen(pen, TRUE);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  const FLOAT3D vAt = plView.pl_PositionVector + FLOAT3D(dualwield::Right(FLASH_AT(1)) * U, FLASH_AT(2) * U, FLASH_AT(3) * U) * m;
  beams::Flash(vAt, "sprite_muzzleflashshotgun.tga", 0.32f * 3.0f * 8.0f, 7.5f, 1.0f);
  lights::Flash(vAt, 1.0f, 0.5754f, 0.0f, 20.0f, 20.0f, lights::F_RANGE, 80.0f, 0.5f);
};

static BOOL IsMonster(CEntity *pen) {
  return pen != NULL && UsBody(pen) && UsEnemy(pen);
};
static BOOL IsWorld(CEntity *pen) {
  return pen != NULL && (pen->GetRenderType() == CEntity::RT_BRUSH || pen->GetRenderType() == CEntity::RT_FIELDBRUSH
    || pen->GetRenderType() == CEntity::RT_TERRAIN);
};

// its hit's spark: on an enemy along the way it flew, on the world out of the polygon
static void Spark(const sweep::Hit &h, const FLOAT3D &vDir, BOOL bEnemy) {
  FLOAT3D vFwd = vDir;
  if (!bEnemy && h.pbpo != NULL) {
    vFwd = FLOAT3D(h.pbpo->bpo_pbplPlane->bpl_plAbsolute);
    vFwd.SafeNormalize();
    if ((vFwd % vDir) > 0.0f) vFwd = -vFwd;
  } else if (!bEnemy) {
    vFwd = -vDir;
  }
  particles::Spawn("BulletSpark", h.vHit, vFwd, FLOAT3D(0, 1, 0));
};

// Ours on an enemy (Sam's damage, the style's hitter the shotgun's)
static void Hurt(CEntity *penPlayer, CEntity *penE, FLOAT fUk, const FLOAT3D &vAt, const FLOAT3D &vDir, BOOL bZone) {
  style::SetHitter(bZone ? 5 : 4);
  hitlog::From from(bZone ? "shotgun zone" : "pellet");
  knockback::Next kb(bZone ? 10000.0f : 2500.0f);
  penPlayer->InflictDirectDamage(penE, penPlayer, DMT_BULLET, fUk * weapons::us_fDamageScale, vAt, vDir);
  style::SetHitter(0);
};

void Fire(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir, BOOL bQuick, INDEX ctPellets, FLOAT fSpreadMul,
  FLOAT fPitchLo, FLOAT fPitchHi) {
  // the view's sides (for the spread)
  FLOAT3D vRight = vDir * FLOAT3D(0, 1, 0);
  if (vRight.Length() < 0.01f) vRight = FLOAT3D(1, 0, 0);
  vRight.SafeNormalize();
  const FLOAT3D vUp = vRight * vDir;
  const FLOAT tmNow = _pTimer->CurrentTick();
  const FLOAT fSpread = SPREAD * fSpreadMul;
  for (INDEX i = 0; i < ctPellets; i++) {
    Pellet p;
    p.vDir = vDir + vRight * Tan(Rnd(-fSpread, fSpread)) + vUp * Tan(Rnd(-fSpread, fSpread));
    p.vDir.SafeNormalize();
    p.vPos = p.vPrev = vEyes;
    p.fSpeed = SPEED + Rnd(-SPEED_RND, SPEED_RND);
    p.tmBorn = tmNow;
    p.bBoosted = FALSE;
    _apl.push_back(p);
    _ctPellets++;
  }
  // the point-blank zone: every enemy on the first 4 u of the view's line, 4 each
  INDEX ctZone = 0;
  {
    CEntity *penFrom = pen;
    FLOAT3D vFrom = vEyes;
    const FLOAT3D vTo = vEyes + vDir * (ZONE * U);
    for (INDEX k = 0; k < 8; k++) {
      CCastRay cr(penFrom, vFrom, vTo);
      cr.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
      cr.cr_bHitTranslucentPortals = FALSE;
      sweep::Cast(pen->GetWorld(), cr);
      if (cr.cr_penHit == NULL || IsWorld(cr.cr_penHit)) break;
      if (IsMonster(cr.cr_penHit) && (cr.cr_penHit->GetFlags() & ENF_ALIVE)) {
        // (its "shotgunzone": nothing on a body unless he's in a parryable attack - x1.5 and parried, a shotgun parry -
        // or it finishes him: ULTRAKILL's GetHurt; ours dealt its 4 every time)
        if (!fist::ZoneParry(pen, cr.cr_penHit, ZONE_DAMAGE * 1.5f)) {
          if (((CLiveEntity *)cr.cr_penHit)->en_fHealth - ZONE_DAMAGE * weapons::us_fDamageScale > 0.0f) {
            penFrom = cr.cr_penHit;
            vFrom = cr.cr_vHit;
            continue;
          }
          Hurt(pen, cr.cr_penHit, ZONE_DAMAGE, cr.cr_vHit, vDir, TRUE);
        }
        if (bQuick) style::AddPoints(50, "quickdraw", 4);
        ctZone++;
        _ctZone++;
      }
      penFrom = cr.cr_penHit;
      vFrom = cr.cr_vHit;
    }
  }
  // the player pushed along the view (flat), the camera shaken, its sound, its muzzle flash
  // (a Dual Wield copy's shot: its sound and its flash on its side, its push too - the shake the gun's own)
  const INDEX iCopy = dualwield::CopyNow();
  FLOAT3D vFlat = vDir - FLOAT3D(0, 1, 0) * vDir(2);
  // (each copy's shot too - its Shoot() pushes on every call, Dual Wield's delayed ones with no guard)
  if (vFlat.Length() > 0.01f) usmove::Push(vFlat.SafeNormalize() * (PUSH * U));
  if (iCopy < 0) feel::ShakeUk(1.0f);
  feel::PlayAt(feel::SND_SHOTGUNSHOT, 1.0f, Rnd(fPitchLo, fPitchHi));
  if (particles::us_iUkLooks) MuzzleFlashUk(pen);
  else if (iCopy < 0) _tmFlash = gametime::Drawn();
  else if (iCopy < dualwield::MAX_COPIES) _atmFlashCopy[iCopy] = gametime::Drawn();
  _ctShots++;
  _strLast.PrintF("shot: %d pellets (spread x%.2f), the zone hit %d", ctPellets, fSpreadMul, ctZone);
  US_LOG(SB_TAG " shotgun %s\n", _strLast.str_String);
};

FLOAT3D Muzzle(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir) {
  // (its overpump's explosion: a unit ahead of the eyes - its position + forward; a wall within it: 0.1 u before it.
  // Ours took the muzzle flash's 1.4 u)
  FLOAT fAhead = 1.0f * U;
  CCastRay cr(pen, vEyes, vEyes + vDir * fAhead);
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitTranslucentPortals = FALSE;
  pen->GetWorld()->CastRay(cr);
  if (cr.cr_penHit != NULL) fAhead = Max(cr.cr_fHitDistance - 0.1f * U, 0.0f);
  return vEyes + vDir * fAhead;
};

// (where its heat sinks are in the view: right of and below the eyes, a unit ahead [check by eye])
static const FLOAT3D SINKS_AT(0.35f, -0.45f, -1.1f);

void ReleaseHeat(const FLOAT3D &vEyes, const FLOAT3D &vDir) {
  FLOAT3D vRight = vDir * FLOAT3D(0, 1, 0);
  if (vRight.Length() < 0.01f) vRight = FLOAT3D(1, 0, 0);
  vRight.SafeNormalize();
  const FLOAT3D vUp = vRight * vDir;
  const FLOAT3D vAt = vEyes + (vRight * SINKS_AT(1) + vUp * SINKS_AT(2) - vDir * SINKS_AT(3)) * U;
  static const char *const astr[4] = { "ShotgunHeat0", "ShotgunHeat1", "ShotgunHeat2", "ShotgunHeat3" };
  for (INDEX i = 0; i < 4; i++) particles::Spawn(astr[i], vAt, vDir, vUp);
  feel::Play(feel::SND_SHOTGUNHISS);
};

// The punch's first moment (its canProjectileBoost - Punch.ParryProjectile): one of its own pellets before it boosted
BOOL Boost(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead) {
  INDEX iBest = -1;
  FLOAT fBest = 1e9f;   // (its line's angle off the view: the nearest to it)
  const FLOAT tmNow = _pTimer->CurrentTick();
  for (INDEX i = 0; i < (INDEX)_apl.size(); i++) {
    if (_apl[i].bBoosted) continue;
    const FLOAT3D vTo = _apl[i].vPos - vEyes;
    const FLOAT fAlong = vTo % vAhead;
    if (fAlong < 0.0f) continue;
    const FLOAT fOff = (vTo - vAhead * fAlong).Length();
    const BOOL bNear = fAlong <= BOOST_REACH * U && fOff <= BOOST_OFF * U;
    const BOOL bFresh = gametime::Since(tmNow, _apl[i].tmBorn) <= us_fBoostAfter + 0.001f;
    if (!bNear && !bFresh) continue;
    const FLOAT fAngle = fOff / Max(fAlong, 0.01f);
    if (fAngle >= fBest) continue;
    fBest = fAngle;
    iBest = i;
  }
  if (iBest < 0) return FALSE;
  Pellet &p = _apl[iBest];
  p.bBoosted = TRUE;
  p.fSpeed *= 2.0f;
  // (on to where the player looks: Punch.ParryProjectile's GetParryLookTarget, the pellet too - the enemy the view's ray
  // meets through walls, else 1000 u ahead; D-070)
  const FLOAT3D vLook = fist::ParryLookTarget(pen, vEyes, vAhead);
  if ((vLook - p.vPos).Length() > 0.5f) p.vDir = (vLook - p.vPos).SafeNormalize();
  fist::ParryFlash();
  _ctBoosted++;
  _strLast = "a pellet boosted";
  US_LOG(SB_TAG " shotgun: a pellet boosted %.2f u ahead\n", (p.vPos - vEyes).Length() / U);
  return TRUE;
};

// --- the core (Core Eject's alternate fire: its Shotgun.ShootSinks, its Grenade)
struct Core {
  FLOAT3D vPos, vPrev, vVel;   // m, m/s
  FLOAT tmBorn;
  INDEX iLight;
  FLOATmatrix3D mRot0;         // its turn as thrown (Random.rotation)
  FLOAT3D vSpinAxis;           // its spin: about this, at fSpin rad/s (its torque's, kept - no angular drag of note)
  FLOAT fSpin;
  ULONG ulId;                  // its own, kept (the Whiplash holds it by it)
  BOOL bHooked;                // caught by the Whiplash: where its hook is, no flight of its own (its hooked)
  particles::RibbonTrail trUk; // its trail by its way (us_iUkLooks)
};
static std::vector<Core> _acr;
static ULONG _ulNextCore = 1;
static const FLOAT CORE_R = 0.2f;        // u: its capsule's 0.4 at its scale 0.5
static const FLOAT CORE_BEAM_R = 1.5f;   // u: the hammer's reach to it (the owner: "hard to hit"; its swing isn't a beam)
// u: its sphere a beam meets (ULTRAKILL's: the core's Sphere, a trigger r 0.5 x scale 5 x 0.5 - ParryHelper's), the
// beam's own sphere around it (RevolverBeam: 0.4 a beam of one hit, 0.6 a piercing one, 1.2 the rail's)
static const FLOAT CORE_SPHERE_R = 1.25f;
static const FLOAT CORE_LIFE = 30.0f;    // its RemoveOnTime
static const FLOAT CORE_GRAVITY = 40.0f; // u/s/s: V1's world's
// (its trail - its TrailRenderer: 0.25 s, 0.524 u wide to nothing, yellow - 1, 0.851, 0 - whole to clear, its White
// material blended by alpha; ours was orange, 0.4 u, till 2026-12-02. us_iUkLooks: along its way - till 2026-12-03 a straight
// line back along its speed, which its fall turns down: a yellow post up into the sky, ULTRAKILL's frames have a short wedge)
static const FLOAT CORE_BALL = 0.5f, CORE_GLOW = 1.6f, CORE_TRAIL = 0.25f, CORE_TRAIL_W = 0.524f;
// its star (the Grenade prefab's muzzleflash: a SpriteRenderer, muzzleflashshotgun - its mesh 0.32 u across - under its
// scales 24 and 0.5: 3.84 u, facing the eye - AlwaysLookAtCamera; added, 1, 0.741, 0.486 under its additive material's tint
// 0.25 (its shader's x 2: a half of it, its alpha's x 2 up to 1); its SpriteController blinking - its alpha down by 50 a
// second to 0 and back up to 1, over and over). The owner, 2026-11-21: "the blue Jackhammer's core has no star round it" -
// ours had an orange glow of its own (2026-10-20) where it is, still the one without the sprite's picture; then, till
// 2026-12-02, half its size (0.16 u taken for its width - its mesh's half) and twice its brightness
static const FLOAT CORE_STAR = 0.32f * 24.0f * 0.5f, CORE_STAR_BLINK = 50.0f;
static ULONG _ctCores = 0, _ctCoreBlasts = 0, _ctCoreSuper = 0;
static usmd::Model _mdlCore;   // its body: the Grenade prefab's mesh (tools/convert_projectile.py)

static FLOAT3D RandomUnit(void) {
  for (INDEX k = 0; k < 20; k++) {
    const FLOAT3D v(Rnd(-1.0f, 1.0f), Rnd(-1.0f, 1.0f), Rnd(-1.0f, 1.0f));
    const FLOAT f = v.Length();
    if (f > 0.05f && f <= 1.0f) return v / f;
  }
  return FLOAT3D(0, 1, 0);
};

// a turn of fAngle (rad) about a unit axis (Rodrigues)
static FLOATmatrix3D AxisTurn(const FLOAT3D &a, FLOAT fAngle) {
  const FLOAT c = cos(fAngle), s = sin(fAngle), t = 1.0f - c;
  FLOATmatrix3D m;
  m(1, 1) = c + t * a(1) * a(1);        m(1, 2) = t * a(1) * a(2) - s * a(3); m(1, 3) = t * a(1) * a(3) + s * a(2);
  m(2, 1) = t * a(1) * a(2) + s * a(3); m(2, 2) = c + t * a(2) * a(2);        m(2, 3) = t * a(2) * a(3) - s * a(1);
  m(3, 1) = t * a(1) * a(3) - s * a(2); m(3, 2) = t * a(2) * a(3) + s * a(1); m(3, 3) = c + t * a(3) * a(3);
  return m;
};
INDEX us_bTestCoreHold = FALSE;
INDEX us_bProjectileDebug = FALSE;   // tests: what the cores and rockets touch, logged   // tests: the cores hang where they are (a still target for a beam)

void ThrowCore(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir, FLOAT fForce) {
  fForce = Clamp(fForce, 0.0f, 60.0f);
  Core c;
  c.vPos = c.vPrev = vEyes + vDir * (0.5f * U);
  // (its grenadeVector: the view and force x 0.002 up, not made unit; its velocity that x (force + 10))
  c.vVel = (vDir + FLOAT3D(0, fForce * 0.002f, 0)) * ((fForce + 10.0f) * U);
  c.tmBorn = _pTimer->CurrentTick();
  // (its Point Light: 1, 0.24, 0, 10 u, intensity 10 - the rocket's the same; ours 5 u, intensity 4, till 2026-12-02)
  c.iLight = lights::Flash(c.vPos, 1.0f, 0.24f, 0.0f, 10.0f, 10.0f, lights::F_NONE, 0.0f, 0.5f);
  // (thrown at a random turn, spun by AddTorque(insideUnitSphere x force x 3) - Unity's rigidbodies capped at 7 rad/s)
  c.mRot0 = AxisTurn(RandomUnit(), Rnd(0.0f, 6.2831853f));
  const FLOAT3D vSpin = RandomUnit() * (Rnd(0.0f, 1.0f) * fForce * 3.0f);
  c.fSpin = Min(vSpin.Length(), 7.0f);
  c.vSpinAxis = c.fSpin > 0.001f ? vSpin / vSpin.Length() : FLOAT3D(0, 1, 0);
  c.ulId = _ulNextCore++;
  c.bHooked = FALSE;
  _acr.push_back(c);
  // its sounds: the throw's quieter the more force; the shot's louder with it, low (0.75..0.85); a shake
  feel::PlayAt(feel::SND_SHOTGUNTHROW, Sqrt(Max(1.0f - fForce * fForce / 3600.0f, 0.0f)), 1.0f);
  feel::PlayAt(feel::SND_SHOTGUNSHOT, fForce / 60.0f, Rnd(0.75f, 0.85f));
  feel::ShakeUk(1.0f);
  if (particles::us_iUkLooks) MuzzleFlashUk(pen);
  _ctCores++;
  _strLast.PrintF("a core thrown, force %.0f", fForce);
  US_LOG(SB_TAG " shotgun %s\n", _strLast.str_String);
};

void LobCore(const FLOAT3D &vAt, const FLOAT3D &vVel) {
  Core c;
  c.vPos = c.vPrev = vAt;
  c.vVel = vVel;
  c.tmBorn = _pTimer->CurrentTick();
  // (its Point Light: 1, 0.24, 0, 10 u, intensity 10 - the rocket's the same; ours 5 u, intensity 4, till 2026-12-02)
  c.iLight = lights::Flash(c.vPos, 1.0f, 0.24f, 0.0f, 10.0f, 10.0f, lights::F_NONE, 0.0f, 0.5f);
  // (Random.rotation, no torque)
  c.mRot0 = AxisTurn(RandomUnit(), Rnd(0.0f, 6.2831853f));
  c.fSpin = 0.0f;
  c.vSpinAxis = FLOAT3D(0, 1, 0);
  c.ulId = _ulNextCore++;
  c.bHooked = FALSE;
  _acr.push_back(c);
  _ctCores++;
  _strLast = "a core lobbed";
  US_LOG(SB_TAG " shotgun %s\n", _strLast.str_String);
};

// (one on the line before fMax: how far along - anywhere on its way this tick: from where it was as the tick began to
// where it is, it's seen between the two, up to 3.5 u apart at full force - the owner's "the ticks")
static BOOL CoreOnBeam(INDEX i, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, FLOAT &fAlong, FLOAT fReach) {
  BOOL bOn = FALSE;
  fAlong = fMax;
  for (INDEX k = 0; k <= 4; k++) {
    const FLOAT3D vTo = Lerp(_acr[i].vPrev, _acr[i].vPos, k / 4.0f) - vFrom;
    const FLOAT f = vTo % vDir;
    if (f < 0.0f || f > fAlong || (vTo - vDir * f).Length() > fReach * U) continue;
    fAlong = f;
    bOn = TRUE;
  }
  return bOn;
};

INDEX CoreBeamHit(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, FLOAT &fAlong, FLOAT fBeamRadius) {
  INDEX iBest = -1;
  fAlong = fMax;
  for (INDEX i = 0; i < (INDEX)_acr.size(); i++) {
    FLOAT f;
    if (!CoreOnBeam(i, vFrom, vDir, fAlong, f, CORE_SPHERE_R + fBeamRadius)) continue;
    fAlong = f;
    iBest = i;
  }
  return iBest;
};

void CoreBeamHits(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, std::vector<ULONG> &aulIds, std::vector<FLOAT> &afAlong) {
  for (INDEX i = 0; i < (INDEX)_acr.size(); i++) {
    FLOAT f;
    if (!CoreOnBeam(i, vFrom, vDir, fMax, f, CORE_BEAM_R)) continue;
    aulIds.push_back(_acr[i].ulId);
    afAlong.push_back(f);
  }
};

static INDEX CoreById(ULONG ulId) {
  for (INDEX i = 0; i < (INDEX)_acr.size(); i++) if (_acr[i].ulId == ulId) return i;
  return -1;
};

BOOL CoreThere(ULONG ulId) { return CoreById(ulId) >= 0; };

ULONG HookCore(const FLOAT3D &a, const FLOAT3D &b, FLOAT fR) {
  const FLOAT3D vD = b - a;
  const FLOAT fLen2 = Max(vD % vD, 1e-6f);
  for (INDEX i = 0; i < (INDEX)_acr.size(); i++) {
    if (_acr[i].bHooked) continue;
    const FLOAT t = Clamp(((_acr[i].vPos - a) % vD) / fLen2, 0.0f, 1.0f);
    if ((_acr[i].vPos - (a + vD * t)).Length() > fR + CORE_R * U) continue;
    _acr[i].bHooked = TRUE;
    return _acr[i].ulId;
  }
  return 0;
};

BOOL HoldCore(ULONG ulId, const FLOAT3D &vAt) {
  const INDEX i = CoreById(ulId);
  if (i < 0) return FALSE;
  _acr[i].vPos = vAt;
  _acr[i].vVel = FLOAT3D(0, 0, 0);
  return TRUE;
};

void ReleaseCore(ULONG ulId, const FLOAT3D &vVel) {
  const INDEX i = CoreById(ulId);
  if (i < 0) return;
  _acr[i].bHooked = FALSE;
  _acr[i].vVel = vVel;
};

void ExplodeCoreId(ULONG ulId) { ExplodeCore(CoreById(ulId), FALSE); };

BOOL CoreAt(ULONG ulId, FLOAT3D &vPos) {
  const INDEX i = CoreById(ulId);
  if (i < 0) return FALSE;
  vPos = _acr[i].vPos;
  return TRUE;
};

BOOL CoreShotByBeam(ULONG ulId) {
  const INDEX i = CoreById(ulId);
  if (i < 0) return FALSE;
  ExplodeCore(i, TRUE);
  return TRUE;
};

INDEX NearestCore(const FLOAT3D &vFrom, FLOAT fMax, FLOAT3D &vAt, const FLOAT3D *pvNear, FLOAT fNear) {
  INDEX iBest = -1;
  for (INDEX i = 0; i < (INDEX)_acr.size(); i++) {
    const FLOAT f = (_acr[i].vPos - vFrom).Length();
    if (f > fMax) continue;
    if (pvNear != NULL && (_acr[i].vPos - *pvNear).Length() >= fNear) continue;
    fMax = f;
    iBest = i;
    vAt = _acr[i].vPos;
  }
  return iBest;
};

BOOL NewestCore(FLOAT3D &vAt) {
  if (_acr.empty()) return FALSE;
  vAt = _acr.back().vPos;
  return TRUE;
};

static void CoreGone(INDEX i) {
  if (_acr[i].iLight != 0) lights::Kill(_acr[i].iLight);
  _acr.erase(_acr.begin() + i);
};

void ExplodeCore(INDEX i, BOOL bSuper, FLOAT fSize, INDEX iBlastFlags, BOOL bFlash) {
  if (i < 0 || i >= (INDEX)_acr.size()) return;
  blast::Start(_acr[i].vPos, bSuper ? blast::SUPER : blast::NORMAL, fSize, iBlastFlags);
  if (bSuper) {
    if (bFlash) fist::ParryFlash(FALSE);
    _ctCoreSuper++;
  }
  _ctCoreBlasts++;
  _strLast = bSuper ? "a core shot: its super explosion" : "a core blown up";
  US_LOG(SB_TAG " shotgun %s\n", _strLast.str_String);
  CoreGone(i);
};

BOOL BeamCore(ULONG ulId, const FLOAT3D &vTo, BOOL *pbCoin) {
  const INDEX i = CoreById(ulId);
  if (i < 0) return FALSE;
  // (its Grenade Beam - a RevolverBeam, 0.4 u, not the revolver's: a coin on its way takes it and sends its copy on
  // (RevolverBeam: a "Coin" met - DelayedReflectRevolver); else its hitParticle where it goes - Explosion Big. Ours went
  // past coins to an explosion of the usual size - the owner, 2026-11-22: "in ULTRAKILL it ricochets off the coin")
  const FLOAT3D vFrom = _acr[i].vPos;
  const FLOAT fLen = (vTo - vFrom).Length();
  FLOAT fAt = 0.0f;
  const INDEX iCoin = fLen > 0.01f ? coins::HitTest(vFrom, (vTo - vFrom) / fLen, fLen, fAt, 0.4f) : -1;
  if (iCoin >= 0) {
    const FLOAT3D vHit = vFrom + (vTo - vFrom) / fLen * fAt;
    beams::FireFrom(vFrom, vHit, TRUE);
    coins::ShootNade(iCoin, vHit, FALSE);
    if (pbCoin != NULL) *pbCoin = TRUE;
    _strLast = "a core hammered: its beam into a coin - its copy on from it";
  } else {
    beams::FireFrom(vFrom, vTo, TRUE);
    blast::Start(vTo, blast::BIG);
    _strLast = "a core hammered: its beam, its big explosion where it went";
  }
  _ctCoreBlasts++;
  US_LOG(SB_TAG " shotgun %s\n", _strLast.str_String);
  CoreGone(i);
  return TRUE;
};

static void StepCores(CEntity *pen) {
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT tmNow = _pTimer->CurrentTick();
  static const INDEX STEPS = 4;
  const FLOAT h = dt / STEPS;
  for (INDEX i = (INDEX)_acr.size() - 1; i >= 0; i--) {
    Core &c = _acr[i];
    if (tmNow < c.tmBorn - 0.01f || tmNow - c.tmBorn > CORE_LIFE) { CoreGone(i); continue; }
    c.vPrev = c.vPos;
    if (us_bTestCoreHold || c.bHooked) continue;
    BOOL bGone = FALSE;
    for (INDEX s = 0; s < STEPS && !bGone; s++) {
      c.vVel -= FLOAT3D(0, CORE_GRAVITY * U * h, 0);
      const FLOAT3D vTo = c.vPos + c.vVel * h;
      CEntity *penFrom = pen;
      FLOAT3D vFrom = c.vPos;
      for (INDEX k = 0; k < 4; k++) {
        const sweep::Hit hit = sweep::Sphere(penFrom, vFrom, vTo, CORE_R * U);
        if (hit.pen == NULL) break;
        const BOOL bLive = IsMonster(hit.pen) && (hit.pen->GetFlags() & ENF_ALIVE);
        if (IsWorld(hit.pen) || bLive) {
          // (any touch blows it up - on a live enemy a hit stop of 0.05)
          c.vPos = hit.vHit;
          if (bLive) timestop::HitStop(0.05f);
          if (us_bProjectileDebug) {
            US_LOG(SB_TAG " core: into %s (%u) at %.1f %.1f %.1f\n", hit.pen->GetClass()->ec_pdecDLLClass->dec_strName,
              hit.pen->en_ulID, c.vPos(1), c.vPos(2), c.vPos(3));
          }
          ExplodeCore(i, FALSE);
          bGone = TRUE;
          break;
        }
        // (a corpse, an item, the player: on through it)
        if (us_bProjectileDebug) {
          US_LOG(SB_TAG " core: through %s (%u, render %d)\n", hit.pen->GetClass()->ec_pdecDLLClass->dec_strName,
            hit.pen->en_ulID, (INDEX)hit.pen->GetRenderType());
        }
        penFrom = hit.pen;
        vFrom = hit.vHit;
      }
      if (!bGone && us_bProjectileDebug > 1) {
        US_LOG(SB_TAG " core step: %.3f %.3f %.3f -> %.3f %.3f %.3f\n", c.vPos(1), c.vPos(2), c.vPos(3), vTo(1), vTo(2), vTo(3));
      }
      if (!bGone) c.vPos = vTo;
    }
    if (!bGone && c.iLight != 0) lights::Move(c.iLight, c.vPos);
    // (debug: one far under the player - through the floor)
    if (!bGone && us_bProjectileDebug && c.vPos(2) < pen->GetPlacement().pl_PositionVector(2) - 40.0f) {
      US_LOG(SB_TAG " core: FELL THROUGH - at %.1f %.1f %.1f\n", c.vPos(1), c.vPos(2), c.vPos(3));
      CoreGone(i);
      continue;
    }
  }
};

void OnStep(CEntity *pen) {
  if (pen != NULL && !_acr.empty()) StepCores(pen);
  if (_apl.empty() || pen == NULL) return;
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT tmNow = _pTimer->CurrentTick();
  for (size_t i = 0; i < _apl.size();) {
    Pellet &p = _apl[i];
    // (the time gone back - a save loaded - or its life over: gone)
    if (tmNow < p.tmBorn - 0.01f || tmNow - p.tmBorn > LIFE) {
      _apl.erase(_apl.begin() + i);
      continue;
    }
    p.vPrev = p.vPos;
    const FLOAT3D vTo = p.vPos + p.vDir * (p.fSpeed * U * dt);
    BOOL bGone = FALSE;
    CEntity *penFrom = pen;
    FLOAT3D vFrom = p.vPos;
    for (INDEX k = 0; k < 4 && !bGone; k++) {
      const sweep::Hit hit = sweep::Sphere(penFrom, vFrom, vTo, RADIUS * (p.bBoosted ? 4.0f : 1.0f) * U);
      if (hit.pen == NULL) break;
      // (a boosted one: its Explosion where it hits - on a live enemy, PROJECTILE BOOST)
      if (p.bBoosted && (IsWorld(hit.pen) || (IsMonster(hit.pen) && (hit.pen->GetFlags() & ENF_ALIVE)))) {
        if (!IsWorld(hit.pen)) style::AddPoints(90, "projectileboost", 4);
        blast::Start(hit.vHit, blast::NORMAL, 1.0f, blast::F_BOOSTED);
        bGone = TRUE;
        break;
      }
      if (IsWorld(hit.pen)) {
        Spark(hit, p.vDir, FALSE);
        _ctWall++;
        bGone = TRUE;
        break;
      }
      if (IsMonster(hit.pen) && (hit.pen->GetFlags() & ENF_ALIVE)) {
        Hurt(pen, hit.pen, DAMAGE, hit.vHit, p.vDir, FALSE);
        Spark(hit, p.vDir, TRUE);
        timestop::HitStop(HIT_STOP);
        _ctHits++;
        bGone = TRUE;
        break;
      }
      // (a corpse, an item, the player: on through it)
      penFrom = hit.pen;
      vFrom = hit.vHit;
    }
    if (bGone) {
      _apl.erase(_apl.begin() + i);
      continue;
    }
    p.vPos = vTo;
    i++;
  }
  // their light: each pellet's own (yellow, 5, range 2 u) as one, in the middle of those flying - twelve of Sam's dynamic
  // lights a shot would cost frames; gone with the last of them
  if (_apl.empty()) {
    if (_iLight != 0) lights::Kill(_iLight);
    _iLight = 0;
    return;
  }
  FLOAT3D vMid(0, 0, 0);
  for (size_t i = 0; i < _apl.size(); i++) vMid += _apl[i].vPos;
  vMid /= (FLOAT)_apl.size();
  if (_iLight != 0) lights::Move(_iLight, vMid);
  else _iLight = lights::Flash(vMid, 1.0f, 0.747f, 0.0f, 2.0f, 5.0f, lights::F_NONE, 0.0f, 0.5f);
};

// the trails: from each pellet back along its way for its last 0.1 s (from where it started at most), 0.5 u wide at
// its head and orange, narrowing and fading to nothing behind - into the world's depth, shining by themselves
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  const FLOAT fFlash = gametime::Age(_tmFlash) / FLASH_TIME;

  if ((_apl.empty() && _acr.empty() && (fFlash < 0.0f || fFlash >= 1.0f)) || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL ||
    !apr.IsPerspective()) return;
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  // (the depth as the world's: Sam draws it in the buffer's first 0.9, a sky or not)
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT fLerp = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  const DOUBLE tmNow = gametime::Drawn();
  std::vector<float> afPos, afUV;
  std::vector<UBYTE> aubCol;
  std::vector<unsigned int> auIdx;
  for (size_t i = 0; i < _apl.size(); i++) {
    const Pellet &p = _apl[i];
    const FLOAT3D vHead = Lerp(p.vPrev, p.vPos, fLerp);
    const FLOAT fBack = Min(TRAIL_TIME, Max((FLOAT)(tmNow - p.tmBorn), 0.0f)) * p.fSpeed * U;
    if (fBack < 0.01f) continue;
    FLOAT3D v0, v1;
    aprC->PreClip(vHead, v0);
    aprC->PreClip(vHead - p.vDir * fBack, v1);
    if (v0(3) > -0.05f && v1(3) > -0.05f) continue;
    FLOAT3D vSide = (v1 - v0) * v0;
    if (vSide.Length() < 1e-6f) continue;
    vSide.SafeNormalize();
    vSide *= TRAIL_WIDTH * 0.5f * U;
    const unsigned int n = (unsigned int)(afPos.size() / 3);
    const FLOAT3D av[4] = { v0 - vSide, v0 + vSide, v1, v1 };
    for (INDEX k = 0; k < 4; k++) {
      afPos.push_back(av[k](1)); afPos.push_back(av[k](2)); afPos.push_back(av[k](3));
      afUV.push_back(0.0f); afUV.push_back(0.0f);
      aubCol.push_back(255); aubCol.push_back(p.bBoosted ? 89 : 197); aubCol.push_back(0); aubCol.push_back(k < 2 ? 255 : 0);
    }
    auIdx.push_back(n); auIdx.push_back(n + 2); auIdx.push_back(n + 1);
    auIdx.push_back(n + 1); auIdx.push_back(n + 2); auIdx.push_back(n + 3);
  }
  vmdraw::Begin();
  if (!auIdx.empty()) {
    vmdraw::DrawWorld(afProj, afRange, 0, &afPos[0], &afUV[0], &aubCol[0], (int)afPos.size() / 3, &auIdx[0],
      (int)auIdx.size(), 2);
    _ctDrawn++;
  }
  // the cores: a short yellow trail back along their way, their star, their body - the Grenade's mesh (its Projectile
  // material's orange; shining by itself), or a ball without it
  if (!_acr.empty() && !_mdlCore.bTried) usmd::Load(_mdlCore, "Core.usmd", "core");
  const BOOL bMesh = _mdlCore.bOk;
  const unsigned int uStar = _acr.empty() ? 0 : FlashTexture();
  if (!_acr.empty() && BallTexture() != 0) {
    std::vector<float> afT, afTUV, afB, afBUV, afG, afM, afMUV, afS, afSUV;
    std::vector<UBYTE> aubT, aubB, aubG, aubM, aubS;
    std::vector<unsigned int> auT, auB, auG, auM, auS;
    for (size_t i = 0; i < _acr.size(); i++) {
      Core &c = _acr[i];
      const FLOAT3D vAt = Lerp(c.vPrev, c.vPos, fLerp);
      if (particles::us_iUkLooks) {
        static const FLOAT afHead[4] = { 1.0f, 0.851f, 0.0f, 1.0f }, afTail[4] = { 1.0f, 0.851f, 0.0f, 0.0f };
        c.trUk.Draw(aprC, afProj, afRange, vAt, gametime::Drawn(), CORE_TRAIL, CORE_TRAIL_W, FALSE, afHead, afTail, TRUE);
      }
      FLOAT3D v0, v1;
      aprC->PreClip(vAt, v0);
      if (v0(3) > -0.05f) continue;
      const FLOAT fBack = Min(CORE_TRAIL, Max((FLOAT)(tmNow - c.tmBorn), 0.0f));
      aprC->PreClip(vAt - c.vVel * fBack, v1);
      FLOAT3D vSide = (v1 - v0) * v0;
      if (!particles::us_iUkLooks && vSide.Length() > 1e-6f && v1(3) < -0.05f) {
        vSide.SafeNormalize();
        vSide *= CORE_TRAIL_W * 0.5f * U;
        const unsigned int n = (unsigned int)(afT.size() / 3);
        const FLOAT3D av[4] = { v0 - vSide, v0 + vSide, v1, v1 };
        for (INDEX k = 0; k < 4; k++) {
          afT.push_back(av[k](1)); afT.push_back(av[k](2)); afT.push_back(av[k](3));
          afTUV.push_back(0.0f); afTUV.push_back(0.0f);
          aubT.push_back(255); aubT.push_back(217); aubT.push_back(0); aubT.push_back(k < 2 ? 255 : 0);
        }
        auT.push_back(n); auT.push_back(n + 2); auT.push_back(n + 1);
        auT.push_back(n + 1); auT.push_back(n + 2); auT.push_back(n + 3);
      }
      if (bMesh) {
        const FLOATmatrix3D mRot = AxisTurn(c.vSpinAxis, c.fSpin * Max((FLOAT)(tmNow - c.tmBorn), 0.0f)) * c.mRot0;
        const INDEX ctV = (INDEX)_mdlCore.afPos.size() / 3;
        const unsigned int n = (unsigned int)(afM.size() / 3);
        for (INDEX v = 0; v < ctV; v++) {
          const FLOAT3D vLocal(_mdlCore.afPos[v * 3], _mdlCore.afPos[v * 3 + 1], _mdlCore.afPos[v * 3 + 2]);
          FLOAT3D vView;
          aprC->PreClip(vAt + (vLocal * U) * mRot, vView);
          afM.push_back(vView(1)); afM.push_back(vView(2)); afM.push_back(vView(3));
          afMUV.push_back(_mdlCore.afUV[v * 2]); afMUV.push_back(_mdlCore.afUV[v * 2 + 1]);
          aubM.push_back(255); aubM.push_back(255); aubM.push_back(255); aubM.push_back(255);
        }
        for (size_t k = 0; k < _mdlCore.auIdx.size(); k++) auM.push_back(n + _mdlCore.auIdx[k]);
      }
      if (uStar != 0) {
        // (its star, blinking: 1 down to 0 and back over 2 / 50 s - from its throw on)
        const FLOAT fPhase = fmodf(Max((FLOAT)(tmNow - c.tmBorn), 0.0f) * CORE_STAR_BLINK, 2.0f);
        const UBYTE a = (UBYTE)Clamp(Abs(1.0f - fPhase) * 2.0f * 255.0f, 0.0f, 255.0f);
        const FLOAT r = CORE_STAR * 0.5f * U;
        const unsigned int n = (unsigned int)(afS.size() / 3);
        const float afQ[12] = { v0(1) - r, v0(2) - r, v0(3),  v0(1) + r, v0(2) - r, v0(3),  v0(1) - r, v0(2) + r, v0(3),
          v0(1) + r, v0(2) + r, v0(3) };
        const float afQUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
        for (INDEX k = 0; k < 12; k++) afS.push_back(afQ[k]);
        for (INDEX k = 0; k < 8; k++) afSUV.push_back(afQUV[k]);
        for (INDEX k = 0; k < 4; k++) {
          aubS.push_back(128); aubS.push_back(95); aubS.push_back(62); aubS.push_back(a);
        }
        auS.push_back(n); auS.push_back(n + 1); auS.push_back(n + 2);
        auS.push_back(n + 2); auS.push_back(n + 1); auS.push_back(n + 3);
      }
      for (INDEX q = uStar != 0 ? 1 : 0; q < (bMesh ? 1 : 2); q++) {
        const FLOAT r = (q == 0 ? CORE_GLOW : CORE_BALL) * 0.5f * U;
        std::vector<float> &af = q == 0 ? afG : afB;
        std::vector<UBYTE> &aub = q == 0 ? aubG : aubB;
        std::vector<unsigned int> &au = q == 0 ? auG : auB;
        const unsigned int n = (unsigned int)(af.size() / 3);
        const float afQ[12] = { v0(1) - r, v0(2) - r, v0(3),  v0(1) + r, v0(2) - r, v0(3),  v0(1) - r, v0(2) + r, v0(3),
          v0(1) + r, v0(2) + r, v0(3) };
        for (INDEX k = 0; k < 12; k++) af.push_back(afQ[k]);
        for (INDEX k = 0; k < 4; k++) {
          aub.push_back(255); aub.push_back(q == 0 ? 140 : 122); aub.push_back(q == 0 ? 30 : 0); aub.push_back(q == 0 ? 110 : 255);
        }
        au.push_back(n); au.push_back(n + 1); au.push_back(n + 2);
        au.push_back(n + 2); au.push_back(n + 1); au.push_back(n + 3);
      }
      // (the quads' uv, as many as the glow's or the ball's - the glow's alone with the mesh)
      const size_t ctQuadUV = Max(afB.size(), afG.size()) / 3 * 2;
      if (afBUV.size() < ctQuadUV) {
        while (afBUV.size() < ctQuadUV) {
          const float afQUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
          for (INDEX k = 0; k < 8; k++) afBUV.push_back(afQUV[k]);
        }
      }
    }
    if (!auT.empty()) vmdraw::DrawWorld(afProj, afRange, 0, &afT[0], &afTUV[0], &aubT[0], (int)afT.size() / 3, &auT[0],
      (int)auT.size(), 2);
    if (!auM.empty()) vmdraw::DrawWorld(afProj, afRange, usmd::Texture(_mdlCore), &afM[0], &afMUV[0], &aubM[0],
      (int)afM.size() / 3, &auM[0], (int)auM.size());
    if (!auG.empty()) vmdraw::DrawWorld(afProj, afRange, BallTexture(), &afG[0], &afBUV[0], &aubG[0], (int)afG.size() / 3,
      &auG[0], (int)auG.size(), 1);
    if (!auB.empty()) vmdraw::DrawWorld(afProj, afRange, BallTexture(), &afB[0], &afBUV[0], &aubB[0], (int)afB.size() / 3,
      &auB[0], (int)auB.size(), 2);
    if (!auS.empty()) vmdraw::DrawWorld(afProj, afRange, uStar, &afS[0], &afSUV[0], &aubS[0], (int)afS.size() / 3,
      &auS[0], (int)auS.size(), 1);
  }
  // the pellets' bodies: a yellow ball at each head, over its trail
  const unsigned int uBall = _apl.empty() ? 0 : BallTexture();
  if (uBall != 0) {
    std::vector<float> afB, afBUV;
    std::vector<UBYTE> aubB;
    std::vector<unsigned int> auB;
    const FLOAT r = BALL * 0.5f * U;
    for (size_t i = 0; i < _apl.size(); i++) {
      FLOAT3D c;
      aprC->PreClip(Lerp(_apl[i].vPrev, _apl[i].vPos, fLerp), c);
      if (c(3) > -0.05f) continue;
      const unsigned int n = (unsigned int)(afB.size() / 3);
      const float afQ[12] = { c(1) - r, c(2) - r, c(3),  c(1) + r, c(2) - r, c(3),  c(1) - r, c(2) + r, c(3),
        c(1) + r, c(2) + r, c(3) };
      const float afQUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
      for (INDEX k = 0; k < 12; k++) afB.push_back(afQ[k]);
      for (INDEX k = 0; k < 8; k++) afBUV.push_back(afQUV[k]);
      for (INDEX k = 0; k < 4; k++) {
        aubB.push_back(255); aubB.push_back(_apl[i].bBoosted ? 89 : 216); aubB.push_back(0); aubB.push_back(255);
      }
      auB.push_back(n); auB.push_back(n + 1); auB.push_back(n + 2);
      auB.push_back(n + 2); auB.push_back(n + 1); auB.push_back(n + 3);
    }
    if (!auB.empty()) {
      vmdraw::DrawWorld(afProj, afRange, uBall, &afB[0], &afBUV[0], &aubB[0], (int)afB.size() / 3, &auB[0],
        (int)auB.size(), 2);
    }
  }
  // the flash: over everything (no depth), at the muzzle in the view's space - and Dual Wield's copies' at theirs
  for (INDEX f = -1; f < dualwield::Copies() && f < dualwield::MAX_COPIES; f++) {
    const FLOAT fAge = f < 0 ? fFlash : gametime::Age(_atmFlashCopy[f]) / FLASH_TIME;
    const unsigned int uFlash = fAge >= 0.0f && fAge < 1.0f ? FlashTexture() : 0;
    if (uFlash == 0) continue;
    const FLOAT r = FLASH_SIZE * 0.5f * U * (1.0f - 0.5f * fAge);
    FLOAT3D c = FLASH_AT * U;
    if (f >= 0) c(1) = dualwield::RightFor(f, FLASH_AT(1)) * U;
    const float afF[12] = { c(1) - r, c(2) - r, c(3),  c(1) + r, c(2) - r, c(3),  c(1) - r, c(2) + r, c(3),
      c(1) + r, c(2) + r, c(3) };
    const float afFUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
    const UBYTE a = (UBYTE)Clamp((1.0f - fAge) * 255.0f, 0.0f, 255.0f);
    const UBYTE aubF[16] = { 255, 255, 255, a,  255, 255, 255, a,  255, 255, 255, a,  255, 255, 255, a };
    const unsigned int auF[6] = { 0, 1, 2, 2, 1, 3 };
    const float afNoDepth[2] = { 0.0f, 0.0f };
    vmdraw::DrawWorld(afProj, afNoDepth, uFlash, afF, afFUV, aubF, 4, auF, 6, 2);
  }
  vmdraw::End();
};

// (its models read ahead - a world's load, Main's US_OnWorldLoad: their first use read them then, a hitch)
void Preload(void) {
  if (!_mdlCore.bTried) usmd::Load(_mdlCore, "Core.usmd", "core");
};

void Reset(void) {
  _apl.clear();
  _acr.clear();
  // (the world took its lights with it)
  _iLight = 0;
};

CTString Status(void) {
  return CTString(0, "shotgun: %u shots, %u pellets (%d flying), %u hits, %u on the world, %u by the zone, %u boosted; drawn %u; "
    "cores %u thrown (%d flying), %u blown up, %u by the revolver; last %s", _ctShots, _ctPellets, (INDEX)_apl.size(), _ctHits,
    _ctWall, _ctZone, _ctBoosted, _ctDrawn, _ctCores, (INDEX)_acr.size(), _ctCoreBlasts, _ctCoreSuper, _strLast.str_String);
};

}; // namespace

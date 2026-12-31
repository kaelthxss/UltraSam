/* UltraSam - ULTRAKILL's explosions. See Blast.h. */
#include "StdH.h"
#include "HitLog.h"
#include "Knockback.h"
#include "Blast.h"
#include "UsWeapons.h"
#include "UsMove.h"
#include "Particles.h"
#include "Movement.h"
#include "SBridge.h"
#include "Feel.h"
#include "Gasoline.h"
#include "Player.h"
#include "Fist.h"
#include "Breakables.h"
#include "DualWield.h"
#include <vector>
#include <stdlib.h>

namespace blast {

// its prefabs' numbers: the Explosion's spheres 12 x 0.2236 u at the start, their scale + 0.05 x speed each of ULTRAKILL's
// fixed steps, 125 a second (TimeManager's 0.008 s - speed 1: x(1 + 6.25 t)); their maxSize; their damage. The push
// sphere (each prefab's Sphere_8 (1)): speed 2.5, damage 0, canHit EnemiesOnly - its prefabs' own (Explosion, Explosion
// Super, Explosion Big read 2026-11-28): enemies pushed unhurt, the player never - his launch the damage sphere's alone.
// Ours had it the player's only: a launch with no hurt past the damage sphere (a core's 6 - 8 u, a super one's 12 - 16, a
// cannonball's 13.5 - 18) - ULTRAKILL gives none there (D-067)
const Kind BIG = { 2.688f, 6.25f, 13.5f, 5.0f, 50.0f, "ExplosionBig", "cannon blast", FALSE, 0.8f, 150.0f,
  6.25f * 2.5f, 18.0f, PUSH_ENEMIES_UNHURT };
const Kind NORMAL = { 2.683f, 6.25f, 6.0f, 3.5f, 35.0f, "Explosion", "blast", FALSE, 1.0f, 75.0f, 6.25f * 2.5f, 8.0f,
  PUSH_ENEMIES_UNHURT };
const Kind SUPER = { 2.683f, 6.25f * 1.75f, 12.0f, 7.0f, 35.0f, "ExplosionSuper", "super blast", TRUE, 1.0f, 75.0f,
  6.25f * 2.5f, 16.0f, PUSH_ENEMIES_UNHURT };
// (Shotgun, variation 1, its charge 3: every sphere of its explosion's damage 50, maxSize x1.5 - not their speed. Its
// Sphere_8 (1) is the enemies' only (canHit EnemiesOnly - seen in ULTRAKILL by tools/ukprobe, 2026-10-20): the player's
// is the slow sphere alone, a dash on the shot's frame outruns it - the owner's "dodge the pump's blast")
const Kind PUMP = { 2.683f, 6.25f, 9.0f, 5.0f, 50.0f, "Explosion", "overpump blast", FALSE, 1.0f, 75.0f, 6.25f * 2.5f, 12.0f,
  PUSH_ENEMIES };
// (Railcannon Beam Malicious' hitParticle: its Sphere_8 speed 1.5, maxSize 13.5, damage 50, enemyDamageMultiplier
// 1.25, halved; its Sphere_8 (1) harmless, canHit EnemiesOnly - nothing; its RandomPitch 0.5 +-0.1)
const Kind MALICE = { 2.688f, 6.25f * 1.5f, 13.5f, 6.25f, 50.0f, "ExplosionMalice", "malicious blast", FALSE, 0.5f,
  150.0f, 0.0f, 0.0f, 0.0f, TRUE };
// (Arm Red's blastWave - Explosion Wave Knuckleblaster: its Sphere_8 (1) speed 2.5, maxSize 12, damage 10 (1 an enemy),
// halved already, canHit EnemiesOnly, pushForceMultiplier 1.5; its push along the view - playerProjectileForceDirection)
const Kind KNUCKLE = { 2.683f, 6.25f * 2.5f, 12.0f, 1.0f, 0.0f, "ExplosionWave", "knuckleblaster wave", FALSE, 1.0f,
  75.0f, 0.0f, 0.0f, 0.0f, TRUE };
// (Explosion Rocket Harmless: its Sphere_8 - 35, to 6 u - off and never turned on; its Sphere_8 (1): speed 2.5, to 8,
// damage 0, canHit all, halved, rocketExplosion - Blast.h)
const Kind HARMLESS = { 2.683f, 6.25f, 0.0f, 0.0f, 0.0f, "ExplosionHarmless", "harmless blast", FALSE, 1.0f, 75.0f,
  6.25f * 2.5f, 8.0f, 0.0f, TRUE, TRUE };
// (ShotgunHammer's pumpExplosion - Explosion Hammer Weak, its charge 1 or 2: ONE sphere - speed 2.5, maxSize 4 (x2 with
// two pumps), damage 35: 3.5 an enemy, halved already, canHit EnemiesOnly - never the player; no ExplosionController:
// no gasoline lit. Ours was NORMAL: it hurt him 35 and launched him)
const Kind HAMMERWEAK = { 2.683f, 6.25f * 2.5f, 4.0f, 3.5f, 0.0f, "Explosion", "weak hammer blast", FALSE, 1.0f, 75.0f,
  0.0f, 0.0f, 0.0f, TRUE };

struct Blast {
  FLOAT3D vAt;
  FLOAT tmStart;
  const Kind *pk;
  FLOAT fSize;        // its maxSize and growth x this (a frozen rocket's, one shot: 1.5 - Grenade.Explode)
  INDEX iFlags;
  FLOAT fExtra;       // ULTRAKILL's damage to an enemy added (Start)
  BOOL abPlayerHit[2];   // its damage sphere, its push sphere: each touches him once (its hasHitPlayer)
  BOOL abDashedBy[2];    // ...each passed him by as he dashed (logged once)
  std::vector<ULONG> aulHit;
  std::vector<ULONG> aulPushHit;   // an enemies' push sphere's own (each sphere its own hitColliders)
  std::vector<ULONG> aulDeflected; // the enemies' thrown things it sent off
  std::vector<ULONG> aulWalls;     // Sam's walls that break it touched (Breakables.h)
  BOOL bForce;        // its push one way (its playerProjectileForceDirection): the shots it sends off go that way
  FLOAT3D vForce;
  BOOL bWaitTick;     // a Dual Wield copy's (made in the copies' step, before the blasts'): touches from the next tick
  FLOAT fBack;        // s: the tick it's made, the player met as he was this long before his place now (BackLast)
  INDEX nStep, nPushStep;   // its spheres' last physics steps tested (BLAST_STEP each; -1 none yet)
};
static const FLOAT BLAST_STEP = 0.008f;   // s: ULTRAKILL's fixed step - its spheres grow and meet things each
static std::vector<Blast> _abl;
static ULONG _ctStarted = 0, _ctLaunched = 0, _ctBlocked = 0, _ctDeflected = 0, _ctDashedBy = 0;
INDEX us_bBlastLaunch = TRUE;
// the player's: hurt by one lately (NewMovement.exploded - till his hurt invincibility's over), a push lately (its
// safeExplosionLaunchCooldown), his rocket jumps since the ground (its rocketJumps)
static FLOAT _tmExplodedUntil = -1.0f, _tmSafeUntil = -1.0f;
// (NewMovement.explosionLaunchResistance: 0.5 s after a hammer jump no explosion launches him - its hurt still lands)
static FLOAT _tmResistUntil = -1.0f;
void LaunchResistance(FLOAT fSeconds) { _tmResistUntil = _pTimer->CurrentTick() + fSeconds; };
void ClearExploded(void) { _tmExplodedUntil = -1.0f; };
BOOL Exploded(void) { return _pTimer->CurrentTick() < _tmExplodedUntil; };
static INDEX _ctRocketJumps = 0;
static ULONG _ulEnemyStepsWas = 0;
static CTString _strLast = "none";

static FLOAT U(void) { return usmove::_settings.fUnit; };
static FLOAT Now(void) { return _pTimer->CurrentTick(); };

// ULTRAKILL's "jumping" (NewMovement.jumping: 0.25 s after a jump, 0.5 after a launch) - LaunchFromPoint's all of its
// push, the rocket jumps' count kept. The uk rules' own; ours looked at Sam's jump mark, which V1's jump never sets: a
// rocket jump right after a jump got its distance's share only (2026-11-26)
static BOOL Jumping(CEntity *pen) {
  const FLOAT fLeft = usmove::JumpingLeft();
  if (fLeft >= 0.0f) return fLeft > 0.0f;
  return Now() - ((CMovableEntity *)pen)->en_tmJumped < 0.5f || usmove::LaunchedAgo() < 0.5f;
};

static BOOL Touches(const FLOATaabbox3D &box, const FLOAT3D &v, FLOAT r) {
  FLOAT3D vNear;
  for (INDEX k = 1; k <= 3; k++) vNear(k) = Clamp(v(k), box.Min()(k), box.Max()(k));
  return (vNear - v).Length() <= r;
};

// Its spheres step by step, as ULTRAKILL's physics grows them (BLAST_STEP each; fFrom x (1 + fRate x t), u): the radius at
// step n; the last step within fMax (-1: it starts past it); the first step to reach fDist out - the radius its trigger met
// a thing that far with (its damage halved by that step's, not by the tick's)
static FLOAT StepR(FLOAT fFrom, FLOAT fRate, INDEX n) {
  return fFrom * (1.0f + fRate * BLAST_STEP * (FLOAT)Max(n, (INDEX)0));
};
static INDEX LastStep(FLOAT fFrom, FLOAT fRate, FLOAT fMax) {
  if (fFrom > fMax) return -1;
  if (fRate <= 0.0f) return 1000000;
  return (INDEX)floorf((fMax / fFrom - 1.0f) / (fRate * BLAST_STEP) + 0.0001f);
};
static FLOAT FirstStepR(FLOAT fFrom, FLOAT fRate, FLOAT fDist) {
  if (fDist <= fFrom || fRate <= 0.0f) return fFrom;
  return StepR(fFrom, fRate, (INDEX)ceilf((fDist / fFrom - 1.0f) / (fRate * BLAST_STEP) - 0.0001f));
};
static FLOAT BoxDist(const FLOATaabbox3D &box, const FLOAT3D &v) {
  FLOAT3D vNear;
  for (INDEX k = 1; k <= 3; k++) vNear(k) = Clamp(v(k), box.Min()(k), box.Max()(k));
  return (vNear - v).Length();
};

// ULTRAKILL's Explosion.Start shaking the camera, a sphere's (fDist, fMaxSize: u): the eyes within 3 of its maxSize - 1.5;
// on to 85 u less and less, (1.5 - (d - 20) / 65 x 1.5) / 6 x its maxSize (a big one's over 1.5 just past its 3 maxSizes,
// as there); past 85 none. A sphere of no damage a quarter of it (fK)
static FLOAT ShakeOf(FLOAT fDist, FLOAT fMaxSize, FLOAT fK) {
  if (fMaxSize <= 0.0f) return 0.0f;
  if (fDist < 3.0f * fMaxSize) return 1.5f * fK;
  if (fDist < 85.0f) return (1.5f - (fDist - 20.0f) / 65.0f * 1.5f) / 6.0f * fMaxSize * fK;
  return 0.0f;
};

// (the parried shots' explosions: each its own damage - kinds kept while they grow, a second or so: 16 of them by turns)
static Kind _akParried[16];
static INDEX _iParried = 0;
void StartParried(const FLOAT3D &vAt, FLOAT fUkDamage) {
  Kind &k = _akParried[_iParried];
  _iParried = (_iParried + 1) % 16;
  // (Explosion - NORMAL's prefab; its damage sphere on all, enemyDamageMultiplier 1: an enemy its / 10; its push sphere
  // canHit EnemiesOnly, its damage 0 - pushed, unhurt)
  k = NORMAL;
  k.fDamage = fUkDamage / 10.0f;
  k.fPlayer = fUkDamage;
  k.fPushPlayer = PUSH_ENEMIES_UNHURT;
  k.strLog = "parried blast";
  // (its push on the enemies half of ULTRAKILL's - Sam's side, the owner's, 2026-11-28: "a parried laser throws the blue
  // Biomech far too far, halve it" - a chain of them, two pushes of 50000 each, had a Walker flying ~56 u/s a laser)
  k.fKnock = 0.5f;
  // (the scorpions and the blue Biomech not at all - fist::ParryUnmoved, the owner's: "only them")
  k.bParried = TRUE;
  Start(vAt, k);
};

// Its damage sphere lights gasoline and sets the gasolined alight (ignite 1 on Explosion, Explosion Super, Explosion Big,
// Explosion Malicious Railcannon and the overpump's Explosion; not the weak hammer's, not the Knuckleblaster's wave)
static BOOL Ignites(const Kind &k) {
  return &k == &NORMAL || &k == &SUPER || &k == &BIG || &k == &MALICE || &k == &PUMP;
};

void Start(const FLOAT3D &vAt, const Kind &k, FLOAT fSize, INDEX iFlags, FLOAT fExtra) {
  Blast bl;
  bl.vAt = vAt;
  bl.tmStart = Now();
  bl.pk = &k;
  bl.fSize = Max(fSize, 0.1f);
  bl.iFlags = iFlags;
  bl.fExtra = fExtra;
  bl.abPlayerHit[0] = bl.abPlayerHit[1] = FALSE;
  bl.abDashedBy[0] = bl.abDashedBy[1] = FALSE;
  bl.bForce = FALSE;
  bl.vForce = FLOAT3D(0, 0, 0);
  // (a copy's blast is made in the copies' step at the tick's start, the gun's own in the actions after it: the gun's
  // first touched the player a tick on, he moved in between - dashing past it, thrown forward - and the copy's touched
  // him at once, still ahead of him: thrown back. The owner, 2026-11-21: "the second blast boosts us the other way, not
  // forward". In ULTRAKILL both are met in the physics step after they're made - the copy's waits its tick too)
  bl.bWaitTick = dualwield::CopyNow() >= 0;
  bl.fBack = 0.0f;
  bl.nStep = bl.nPushStep = -1;
  _abl.push_back(bl);
  particles::Spawn(k.strEffect, vAt, FLOAT3D(0, 0, -1), FLOAT3D(0, 1, 0));
  // (it lights the gasoline about - Grenade.Explode's TryIgniteAt)
  // (not the weak hammer's, not the Knuckleblaster's wave - its prefab has no ExplosionController, its sphere's ignite 0;
  // ours lit gasoline 12 u round it - the audit, 2026-12-01)
  if (Ignites(k)) gasoline::IgniteAt(vAt, k.fMax * Max(fSize, 0.1f) * U());
  // its sound, softer the farther the player is (its source's 3D falloff to its max distance - ours a straight fade)
  CEntity *penMe = player::Local();
  const FLOAT fDist = penMe != NULL ? (penMe->GetPlacement().pl_PositionVector - vAt).Length() / U() : 0.0f;
  const FLOAT fVolume = Clamp(1.0f - fDist / k.fHear, 0.0f, 1.0f);
  // (a harmless one's own: Explosion Harmless, its RandomPitch 1 +-0.25)
  if (fVolume > 0.0f && k.bHarmless && feel::Has(feel::SND_EXPLOSIONHARMLESS)) {
    feel::PlayAt(feel::SND_EXPLOSIONHARMLESS, fVolume, k.fPitch * (0.75f + 0.5f * (rand() / (FLOAT)RAND_MAX)));
  } else if (fVolume > 0.0f) {
    feel::PlayAt(k.bSuperSound ? feel::SND_EXPLOSIONSUPER : feel::SND_EXPLOSION, fVolume, k.fPitch);
  }
  US_LOG(SB_TAG " %s %.1f u off: its sound at %.2f\n", k.strLog, fDist, fVolume);
  // (the camera shaken by each sphere as it starts, by its distance from his eyes - its Explosion.Start: the most of
  // them. The owner's camera "all as in ULTRAKILL" had it, ours never did)
  if (penMe != NULL) {
    CPlacement3D plEyes = ((CPlayerEntity *)penMe)->en_plViewpoint;
    plEyes.RelativeToAbsolute(penMe->GetPlacement());
    const FLOAT fEyes = (plEyes.pl_PositionVector - vAt).Length() / U();
    const FLOAT fScale = Max(fSize, 0.1f);
    FLOAT fShake = 0.0f;
    // (its damage sphere - never on in a harmless one; its push sphere, harmless - but the overpump's, all of its 50)
    if (!k.bHarmless) fShake = Max(fShake, ShakeOf(fEyes, k.fMax * fScale, 1.0f));
    fShake = Max(fShake, ShakeOf(fEyes, k.fPushMax * fScale, k.fPushPlayer == PUSH_ENEMIES ? 1.0f : 0.25f));
    if (fShake > 0.0f) feel::ShakeUk(fShake);
  }
  _ctStarted++;
};

// One of its spheres (radius fR u) on the enemies it touches, each once (aulHit - its hitColliders).
static void HitEnemies(CEntity *pen, Blast &bl, std::vector<ULONG> &aulHit, FLOAT fR, FLOAT fRate, FLOAT fHalfAt,
  const char *strSphere) {
  const Kind &k = *bl.pk;
  const FLOAT u = U();
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!UsEnemy(penE) || !(penE->GetFlags() & ENF_ALIVE)) continue;
    BOOL bSeen = FALSE;
    for (size_t n = 0; n < aulHit.size(); n++) bSeen |= aulHit[n] == penE->en_ulID;
    if (bSeen) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    if (!Touches(box, bl.vAt, fR * u)) continue;
    aulHit.push_back(penE->en_ulID);
    // (halved if the step that first reached it was past half its size)
    const FLOAT fHalf = FirstStepR(k.fFrom, fRate, BoxDist(box, bl.vAt) / u) > fHalfAt ? 1.5f : 1.0f;
    // (its push: from its centre - or along the view, the Knuckleblaster's)
    const FLOAT3D vDir = bl.bForce ? bl.vForce : (box.Center() - bl.vAt).SafeNormalize();
    // (past half its size its whole damage / 1.5 rounded - Mathf.RoundToInt on its int damage - then / 10 x its
    // enemyDamageMultiplier: a NORMAL's 35 -> 23, 2.3 an enemy)
    const FLOAT fExtra = &aulHit == &bl.aulHit ? bl.fExtra : 0.0f;
    FLOAT fDamage = k.fDamage + fExtra;
    if (fHalf > 1.0f && k.fPlayer > 0.0f) {
      const FLOAT fMul = k.fDamage * 10.0f / k.fPlayer;
      const FLOAT fWhole = k.fPlayer + fExtra * 10.0f / fMul;
      fDamage = floorf(fWhole / fHalf + 0.5f) / 10.0f * fMul;
    } else {
      fDamage /= fHalf;
    }
    // (its knockback: 50000, the Knuckleblaster's wave x its push 1.5 - up at least half; x its fKnock - a parried shot's)
    hitlog::From from(k.strLog);
    const FLOAT fKnock = k.bParried && fist::ParryUnmoved(penE) ? 0.0f : k.fKnock > 0.0f ? k.fKnock : 1.0f;
    knockback::Next kb((&k == &KNUCKLE ? 75000.0f : 50000.0f) * fKnock, knockback::KF_UPHALF);
    pen->InflictDirectDamage(penE, pen, DMT_EXPLOSION, fDamage * weapons::us_fDamageScale, box.Center(), vDir);
    // (its damage sphere's ignite: a gasolined enemy it hurt set burning - Explosion.Collide's StartBurning, his fuel's
    // Flammables catching; ours lit the floor's stains alone. A dry one by the table that's still the owner's - AUDIT_UK
    // 2.6. The audit, 2026-12-01)
    if (&aulHit == &bl.aulHit && Ignites(k)) gasoline::OnEnemyBurnt(penE);
    US_LOG("[UltraSam] %s%s hit %s (%lu) %.2f u from it: ULTRAKILL's %.2f\n", k.strLog, strSphere,
      penE->GetClass()->ec_pdecDLLClass->dec_strName, penE->en_ulID, (box.Center() - bl.vAt).Length() / u, fDamage);
  }
};

// A harmless one's push sphere (radius fR u) on the enemies it touches, each once: its damage 0 - its DeliverDamage a push
// alone, 50000 from its centre, up at least half (Explosion.Collide); unhurt.
static void PushEnemies(CEntity *pen, Blast &bl, FLOAT fR) {
  const FLOAT u = U();
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!UsEnemy(penE) || !(penE->GetFlags() & ENF_ALIVE)) continue;
    BOOL bSeen = FALSE;
    for (size_t n = 0; n < bl.aulPushHit.size(); n++) bSeen |= bl.aulPushHit[n] == penE->en_ulID;
    if (bSeen) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    if (!Touches(box, bl.vAt, fR * u)) continue;
    bl.aulPushHit.push_back(penE->en_ulID);
    FLOAT3D vDir = box.Center() - bl.vAt;
    if (vDir.Length() < 0.001f) vDir = FLOAT3D(0, 1, 0);
    if (bl.pk->bParried && fist::ParryUnmoved(penE)) continue;
    knockback::Push(penE, 50000.0f * (bl.pk->fKnock > 0.0f ? bl.pk->fKnock : 1.0f), knockback::KF_UPHALF,
      vDir.SafeNormalize());
    US_LOG(SB_TAG " %s pushed %s (%lu) %.2f u from it, unhurt\n", bl.pk->strLog,
      penE->GetClass()->ec_pdecDLLClass->dec_strName, penE->en_ulID, (box.Center() - bl.vAt).Length() / u);
  }
};

// Its spheres on the enemies' thrown things (Explosion.Collide, a Projectile's): each sent off away from its centre at no
// less than 65 u/s, not homing, friendly - an explosion clears the shots about it.
static void Deflect(CEntity *pen, Blast &bl, FLOAT fR) {
  const FLOAT u = U();
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penP = iten;
    if (!fist::IsThrown(penP)) continue;
    const FLOAT3D vP = penP->GetPlacement().pl_PositionVector;
    if ((vP - bl.vAt).Length() > fR * u) continue;
    BOOL bSeen = FALSE;
    for (size_t n = 0; n < bl.aulDeflected.size(); n++) bSeen |= bl.aulDeflected[n] == penP->en_ulID;
    if (bSeen) continue;
    bl.aulDeflected.push_back(penP->en_ulID);
    // (away from its centre - the Knuckleblaster's wave's too: its playerProjectileForceDirection is for the player's own
    // bullets alone, an enemy's Projectile looks away from the explosion's origin. Ours sent them all along the view; the
    // audit, 2026-12-01)
    FLOAT3D vDir = vP - bl.vAt;
    if (vDir.Length() < 0.001f) vDir = bl.bForce ? bl.vForce : FLOAT3D(0, 1, 0);
    vDir.SafeNormalize();
    if (fist::Deflect(pen, penP, vDir, 65.0f * u)) {
      _ctDeflected++;
      US_LOG(SB_TAG " %s sent off %s (%u) along %.2f %.2f %.2f\n", bl.pk->strLog,
        penP->GetClass()->ec_pdecDLLClass->dec_strName, penP->en_ulID, vDir(1), vDir(2), vDir(3));
    }
  }
};

FLOAT3D Middle(CEntity *pen) {
  // (ULTRAKILL's V1 transform: 1.5 u over his feet, its capsule 3.5 u from there; low - sliding, ducked - its 1.25 u
  // capsule, the transform 1.125 u lower: 0.375 u over his feet (NewMovement.StartSlide); D-013. Not his box's middle -
  // lower or higher, a blast at his feet or his eyes threw him another way)
  const BOOL bLow = usmove::Sliding() || usmove::Ducked();
  return pen->GetPlacement().pl_PositionVector + FLOAT3D(0, 1, 0) * ((bLow ? 0.375f : 1.5f) * U());
};

// One of its spheres on the player (Explosion.Collide): his launch, his hurt.
static void OnPlayer(CEntity *pen, const Blast &bl, BOOL bPush, FLOAT fMax, FLOAT fDamage) {
  const Kind &k = *bl.pk;
  const FLOAT u = U();
  FLOATaabbox3D box;
  pen->GetBoundingBox(box);
  const FLOAT3D vUp(0, 1, 0);
  // (him where ULTRAKILL measures V1 from (Middle), as he was when its physics met him with it - the tick it's made, a
  // rocket's (BackLast))
  FLOAT3D vMe = Middle(pen);
  const BOOL bBack = bl.fBack > 0.0f && Now() - bl.tmStart < 0.001f;
  if (bBack) vMe -= usmove::Velocity() * bl.fBack;
  // (an ultrabooster's hurt: its own - 35 within 3 u, else 50 - over its spheres')
  if ((bl.iFlags & F_ULTRABOOST) && fDamage > 0.0f) fDamage = (vMe - bl.vAt).Length() / u < 3.0f ? 35.0f : 50.0f;
  const BOOL bExploded = Now() < _tmExplodedUntil;
  const BOOL bLaunchable = us_bBlastLaunch && movement::Active() && !bExploded && Now() >= _tmResistUntil &&
    (Now() >= _tmSafeUntil || fDamage > 0.0f);
  CTString strWhat = "";
  if (bLaunchable) {
    // (from its centre - or, right under or over him (a quarter unit across), from himself: straight up. A fup one - the
    // Whiplash's rocket blown up at his centre - meets him a tick on, as he's moved from it: thrown on along his way at a
    // walk already, straight up only standing. The owner in ULTRAKILL, 2026-11-21: "60 forward even from a walk, only
    // standing still - up" - its one physics step, 0.008 s, scaled in for the quarter unit, had a walk thrown up.)
    FLOAT3D vWay = vMe - bl.vAt;
    const FLOAT3D vFlat = vWay - vUp * (vWay % vUp);
    if (vFlat.Length() < 0.25f * u) vWay = vUp;
    vWay.SafeNormalize();
    const FLOAT fDist = vFlat.Length() < 0.25f * u ? 0.0f : (vMe - bl.vAt).Length() / u;
    const FLOAT fUpNow = (usmove::Velocity() % vUp) / u;
    FLOAT3D v(0, 0, 0);   // u/s
    FLOAT fWind = -1.0f;
    BOOL bJumpingNow = FALSE;
    if (bl.iFlags & (F_BOOSTED | F_FUP)) {
      // (LaunchFromPointAtSpeed: at max(60, his speed) - its fup's 60 - up at least half of it - his velocity that, no mass)
      const FLOAT fSpeed = (bl.iFlags & F_FUP) ? 60.0f : Max(60.0f, usmove::Velocity().Length() / u);
      v = vWay * fSpeed;
      v += vUp * Max(0.0f, 0.5f * fSpeed - (v % vUp));
    } else {
      // (its strength: 200; a rocket jump's push the less the more of them since the ground - 100, 75, 60...)
      FLOAT fStrength = 200.0f;
      const BOOL bRocketJump = (bl.iFlags & F_ROCKETJUMP) && bPush && fDamage <= 0.0f;
      if (bRocketJump) {
        fStrength = (FLOAT)(INDEX)floorf(100.0f / ((_ctRocketJumps + 3) / 3.0f) + 0.5f);
        _ctRocketJumps++;
        fWind = 0.75f;
      }
      // (LaunchFromPoint: as deep as he's inside its maxSize - all of it while jumping; up at least half; x8 / mass 100)
      const BOOL bJumping = Jumping(pen);
      bJumpingNow = bJumping;
      const FLOAT fNum = bJumping ? fMax : Max(fMax - fDist, 0.0f);
      FLOAT3D vF = vWay * (fNum * fStrength);
      vF = vF - vUp * (vF % vUp) + vUp * Max(fUpNow, 0.5f * fNum * fStrength);
      if (vF.Length() > 1000.0f) vF = vF.SafeNormalize() * 1000.0f;
      v = vF * (8.0f / 100.0f);
      // (an ultrabooster within 12 u: LaunchFromPoint again at once - he's "jumping" from the first, so all of it, his
      // velocity zeroed again but the first impulse still to come: the two add up - the Malicious railcannon's boost)
      if ((bl.iFlags & F_ULTRABOOST) && fDist < 12.0f) {
        FLOAT3D vF2 = vWay * (fMax * fStrength);
        vF2 = vF2 - vUp * (vF2 % vUp) + vUp * (0.5f * fMax * fStrength);
        if (vF2.Length() > 1000.0f) vF2 = vF2.SafeNormalize() * 1000.0f;
        v += vF2 * (8.0f / 100.0f);
      }
    }
    if (v.Length() > 0.01f) {
      // (his velocity before it - zeroed by it, Launch; where it was from him - across, up - as the probe logs ULTRAKILL's)
      const FLOAT3D vRel = vMe - bl.vAt;
      const FLOAT fUpOff = (vRel % vUp) / u, fAcross = (vRel - vUp * (vRel % vUp)).Length() / u;
      const FLOAT fBefore = usmove::Velocity().Length() / u;
      usmove::Launch(v * u, fWind);
      _ctLaunched++;
      strWhat.PrintF("launched %.1f u/s (%.1f up)%s", v.Length(), v % vUp, fWind > 0.0f ? ", a rocket jump" : "");
      US_LOG("[UltraSam] %s launched the player: %.1f u/s (%.1f up)%s%s; before %.1f u/s, him from it %.2f across %.2f up%s%s\n",
        k.strLog, v.Length(), v % vUp, bPush ? " - its push" : "", (bl.iFlags & F_BOOSTED) ? " - boosted" :
        fWind > 0.0f ? " - a rocket jump" : "", fBefore, fAcross, fUpOff, bBack ? CTString(0, ", %.3f s back", bl.fBack).str_String : "",
        bJumpingNow ? ", jumping" : "");
    }
    if (fDamage <= 0.0f) _tmSafeUntil = Now() + 0.5f;
  } else {
    _ctBlocked++;
    strWhat = bExploded ? "not launched (hurt by one lately)" : "not launched (pushed lately)";
  }
  // its hurt (his hurt invincibility after it: 0.5 s - 0.8 for 50 or more; no other blast's hurt or launch in it). A
  // dashing V1 never gets here: the spheres pass him by (OnStep)
  if (fDamage > 0.0f && !bExploded) {
    // (no way given: Sam's own knockback for an explosion would throw him a hundred metres - the launch above)
    pen->InflictDirectDamage(pen, pen, DMT_EXPLOSION, fDamage, box.Center(), FLOAT3D(0, 0, 0));
    _tmExplodedUntil = Now() + (fDamage >= 50.0f ? 0.8f : 0.5f);
    strWhat += CTString(0, ", hurt %.0f", fDamage);
    US_LOG(SB_TAG " %s hurt the player %.0f%s\n", k.strLog, fDamage, (bl.iFlags & F_ULTRABOOST) ? " (an ultrabooster)" : "");
  } else if (fDamage > 0.0f) {
    strWhat += ", not hurt (hurt lately)";
  }
  _strLast.PrintF("%s's %s: %s", k.strLog, bPush ? "push" : "damage sphere", strWhat.str_String);
  // (the tick it touched him: a Dual Wield copy's blast a tick after the gun's - tests)
  US_LOG(SB_TAG " %s on the player at %.2f\n", _strLast.str_String, Now());
};

// One of its spheres reached him as he dashed: it passes him by (layer 15 against 23), no hurt, no launch - logged once
static void DashedBy(Blast &bl, INDEX iSphere) {
  if (bl.abDashedBy[iSphere]) return;
  bl.abDashedBy[iSphere] = TRUE;
  _ctDashedBy++;
  _strLast.PrintF("%s's %s: passed him by (dashing)", bl.pk->strLog, iSphere == 1 ? "push" : "damage sphere");
  US_LOG(SB_TAG " %s at %.2f\n", _strLast.str_String, Now());
};

void OnStep(CEntity *pen) {
  if (pen == NULL) return;
  // (his rocket jumps counted again from the ground, not jumping - or an enemy step: its EnemyStepResets)
  const ULONG ulSteps = usmove::EnemySteps();
  if ((usmove::Ground() && !Jumping(pen)) || ulSteps != _ulEnemyStepsWas) _ctRocketJumps = 0;
  _ulEnemyStepsWas = ulSteps;
  if (_tmExplodedUntil > Now() + 1.0f) _tmExplodedUntil = -1.0f;   // (the time gone back: a save loaded)
  if (_tmSafeUntil > Now() + 1.0f) _tmSafeUntil = -1.0f;
  if (_tmResistUntil > Now() + 1.0f) _tmResistUntil = -1.0f;
  if (_abl.empty()) return;
  const FLOAT u = U();
  for (INDEX i = (INDEX)_abl.size() - 1; i >= 0; i--) {
    Blast &bl = _abl[i];
    const Kind &k = *bl.pk;
    // (the time gone back - a save loaded: gone)
    if (Now() < bl.tmStart - 0.001f) { _abl.erase(_abl.begin() + i); continue; }
    if (bl.bWaitTick && Now() < bl.tmStart + 0.001f) continue;
    const FLOAT t = Now() - bl.tmStart;
    const FLOAT fMax = k.fMax * bl.fSize, fPushMax = k.fPushMax * bl.fSize;
    // (ULTRAKILL grows it every physics step - 0.008 s - and its triggers meet what's in it at each: ours tested the tick's
    // radius alone and stopped at the first tick past its max - the steps just under it fell between two ticks (a core's
    // reach 5.20 u, not 5.90; a harmless rocket's push 6.88, not 7.71), and a thing met at an early step was halved by the
    // tick's size. Now each tick its sphere at its last step reached within its max, each thing it meets halved by the
    // step that first reached it; the audit, 2026-12-01)
    const FLOAT fRate = k.fGrow * bl.fSize, fPushRate = k.fPushGrow * bl.fSize;
    const INDEX nTo = (INDEX)floorf(t / BLAST_STEP + 0.001f);
    const INDEX nLastR = LastStep(k.fFrom, fRate, fMax), nLastPush = LastStep(k.fFrom, fPushRate, fPushMax);
    const INDEX nR = Min(nTo, nLastR), nPush = Min(nTo, nLastPush);
    const BOOL bR = nR > bl.nStep, bPush = nPush > bl.nPushStep;
    if ((!bR && !bPush && nTo > nLastR && nTo > nLastPush) || t > 10.0f) { _abl.erase(_abl.begin() + i); continue; }
    const FLOAT fR = StepR(k.fFrom, fRate, nR), fPushR = StepR(k.fFrom, fPushRate, nPush);
    // (the enemies' shots: whichever of its spheres reaches farther now)
    Deflect(pen, bl, Max(bR ? fR : 0.0f, bPush && k.fPushGrow > 0.0f ? fPushR : 0.0f));
    if (bR) {
      bl.nStep = nR;
      // (past half its size: its damage / 1.5, rounded - its halved)
      const FLOAT fHalfAt = k.bHalved ? 1e9f : fMax * 0.5f;
      HitEnemies(pen, bl, bl.aulHit, fR, fRate, fHalfAt, "");
      // Sam's walls that break (its damage sphere: Breakable.Break(damage) in its Collide)
      breakables::Blast(pen, bl.vAt, fR * u, (k.fDamage + bl.fExtra) / (fR > fHalfAt ? 1.5f : 1.0f), bl.aulWalls, k.strLog);
      // the player in it - not while he dashes: ULTRAKILL's explosion spheres are on layer 23, a dashing V1 on 15, and its
      // physics never lets those two meet - no hurt, no launch. Not marked met either: a sphere still growing when his
      // dash is over (Move puts him back on layer 2) meets him then. The owner, 2026-12-01 (D-074): "with the dash we just
      // dodge it, it doesn't throw you" - his 2026-11-20 boost off a dash undone; the blue core's freeslide its stand-in
      if (!bl.abPlayerHit[0] && !(bl.iFlags & F_NOPLAYER) && (pen->GetFlags() & ENF_ALIVE)) {
        FLOATaabbox3D box;
        pen->GetBoundingBox(box);
        if (Touches(box, bl.vAt, fR * u)) {
          if (usmove::Invulnerable() || usmove::DashComing()) {
            DashedBy(bl, 0);
          } else {
            bl.abPlayerHit[0] = TRUE;
            const FLOAT fHalf = FirstStepR(k.fFrom, fRate, BoxDist(box, bl.vAt) / u) > fHalfAt ? 1.5f : 1.0f;
            OnPlayer(pen, bl, FALSE, fMax, floorf(k.fPlayer / fHalf + 0.5f));
          }
        }
      }
    }
    if (bPush) {
      bl.nPushStep = nPush;
      // (a harmless one's push sphere on the enemies too - pushed, unhurt - and on Sam's walls, broken as a rocket's
      // blast broke them: its Breakable.Break(0) breaks all with no durability)
      if (k.bHarmless) {
        PushEnemies(pen, bl, fPushR);
        breakables::Blast(pen, bl.vAt, fPushR * u, NORMAL.fDamage, bl.aulWalls, k.strLog);
      }
      // its push sphere: the enemies' only, unhurt (the prefabs' canHit EnemiesOnly) - hurt by the overpump's; the
      // player's a harmless one's alone (its rocket jump - its push on all)
      if (k.fPushPlayer == PUSH_ENEMIES) {
        HitEnemies(pen, bl, bl.aulPushHit, fPushR, fPushRate, fPushMax * 0.5f, "'s second sphere");
      } else if (k.fPushPlayer == PUSH_ENEMIES_UNHURT) {
        PushEnemies(pen, bl, fPushR);
      } else if (!bl.abPlayerHit[1] && !(bl.iFlags & F_NOPLAYER) && (pen->GetFlags() & ENF_ALIVE)) {
        FLOATaabbox3D box;
        pen->GetBoundingBox(box);
        if (Touches(box, bl.vAt, fPushR * u)) {
          if (usmove::Invulnerable() || usmove::DashComing()) {
            DashedBy(bl, 1);
          } else {
            bl.abPlayerHit[1] = TRUE;
            const FLOAT fHalf = FirstStepR(k.fFrom, fPushRate, BoxDist(box, bl.vAt) / u) > fPushMax * 0.5f ? 1.5f : 1.0f;
            OnPlayer(pen, bl, TRUE, fPushMax, floorf(k.fPushPlayer / fHalf + 0.5f));
          }
        }
      }
    }
  }
};

void ForceLast(const FLOAT3D &vDir) {
  if (_abl.empty()) return;
  _abl.back().bForce = TRUE;
  _abl.back().vForce = vDir;
};

void BackLast(FLOAT fBack) {
  if (_abl.empty()) return;
  _abl.back().fBack = Max(fBack, 0.0f);
};

void Reset(void) {
  _abl.clear();
  _tmExplodedUntil = _tmSafeUntil = _tmResistUntil = -1.0f;
  _ctRocketJumps = 0;
};

ULONG Count(void) { return (ULONG)_abl.size(); };
ULONG Launched(void) { return _ctLaunched; };

CTString Status(void) {
  return CTString(0, "blasts: %u started, %u growing; the player launched %u times (%u blocked), %u passed him by dashing, "
    "rocket jumps %d since the ground; %u enemy shots sent off; last: %s", _ctStarted, (ULONG)_abl.size(), _ctLaunched,
    _ctBlocked, _ctDashedBy, _ctRocketJumps, _ctDeflected, _strLast.str_String);
};

}; // namespace

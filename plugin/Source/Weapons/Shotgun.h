/* UltraSam - ULTRAKILL's shotgun, Core Eject's primary fire (MECHANICS 3.2; its Shotgun.Shoot and its pellets'
 * Projectile, by its code - D-024):
 *   - 12 pellets from the eyes, each turned a random +-10 deg (its spread) about each axis - flying ones, not rays:
 *     75 +- 10 u/s, no gravity, 0.25 each (its damage 1 / 4), a sphere of 0.5 u, gone after 5 s; through a corpse, stopped
 *     by a live enemy or the world (its BulletSpark there; a 0.005 s hit stop on a live one); a trail of 0.1 s behind,
 *     0.5 u wide at its head, orange (1, 0.77, 0) fading;
 *   - the point-blank zone: a ray of 4 u along the view through every enemy on it - 4 to each (its "shotgunzone");
 *   - the player pushed 1 u/s along the view (flat), the camera shaken (1), its shot's sound (0.45, pitch 0.95..1.05),
 *     its muzzle flash. */
#ifndef ULTRASAM_SHOTGUN_H
#define ULTRASAM_SHOTGUN_H

#include "StdH.h"
#include <vector>

namespace shotgun {

// A shot from the player's eyes along vDir (bQuick: the gun still being drawn - QUICKDRAW for the zone's hits): ctPellets
// pellets (Core Eject's 12; Pump Charge's 10/16/24 by its pumps, 0 its overpump - only the zone, the push, the sound),
// their spread x fSpreadMul, its sound's pitch fPitchLo..fPitchHi.
void Fire(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vDir, BOOL bQuick, INDEX ctPellets = 12,
  FLOAT fSpreadMul = 1.0f, FLOAT fPitchLo = 0.95f, FLOAT fPitchHi = 1.05f);
// Where its muzzle is (m): its barrel ahead of the eyes - short of a wall closer than it (0.1 u before it).
FLOAT3D Muzzle(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vDir);
// Its clip's ReleaseHeat: the heat sinks' steam (its heatReleaseParticles - ShotgunHeat0..3) and their hiss.
void ReleaseHeat(const FLOAT3D &vEyes, const FLOAT3D &vDir);
// The punch's first moment: one of its own pellets before it (4 u ahead, 1.5 u off the view) boosted - its projectile
// boost: twice as fast, on to where the player looks, orange, an Explosion where it hits (PROJECTILE BOOST on an
// enemy); the parry's flash. FALSE: none.
BOOL Boost(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vAhead);
extern FLOAT us_fBoostAfter;   // s after a shot its pellets can be boosted at any distance (0.3; ULTRAKILL's: in reach only)
// Its core (Core Eject's alternate fire: its ShootSinks) let go with this force (0..60 - held a second for all of it): from
// 0.5 u ahead of the eyes, at (the view + force x 0.002 up) x (force + 10) u/s, falling (40 u/s/s); any touch of the world
// or a live enemy blows it up (the plain Explosion; a hit stop on an enemy); orange, glowing, a trail, a light.
void ThrowCore(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vDir, FLOAT fForce);
// A core put at vAt flying at vVel (m/s) - the Jackhammer's ThrowNade - no sound, no spin.
void LobCore(const FLOAT3D &vAt, const FLOAT3D &vVel);
// A beam's line meeting a core (its sphere of 1.25 u and the beam's own, fBeamRadius u - RevolverBeam's 0.4 / 0.6 /
// 1.2): its index (-1 none), how far along (m).
INDEX CoreBeamHit(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, FLOAT &fAlong, FLOAT fBeamRadius = 0.4f);
// ...every one on the hammer's line (1.5 u of it): their ids and how far each (added to the lists).
void CoreBeamHits(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, std::vector<ULONG> &aulIds, std::vector<FLOAT> &afAlong);
BOOL CoreThere(ULONG ulId);
// A core blown up: shot by the revolver its super explosion (and the parry's flash), else the plain one.
// (bFlash: a beam's hit - its ParryFlash with the super one; FALSE: a plain coin's - Grenade.Explode alone)
void ExplodeCore(INDEX iCore, BOOL bSuper, FLOAT fSize = 1.0f, INDEX iBlastFlags = 0, BOOL bFlash = TRUE);
// A core hit by the Jackhammer (its Grenade.GrenadeBeam): a beam from it to vTo, its Explosion Big there - or a coin on its
// way taking it (*pbCoin: TRUE), its copy on from the coin (Coins' ShootNade). FALSE: gone already.
BOOL BeamCore(ULONG ulId, const FLOAT3D &vTo, BOOL *pbCoin = NULL);
// (tests) The last core thrown's place (FALSE: none).
BOOL NewestCore(FLOAT3D &vAt);
// The core nearest vFrom within fMax (m) - its place; -1 none (a coin's target, Coins.cpp). pvNear: only one within
// fNear (m) of it too (a coin's: the player's - ULTRAKILL's explosiveQuery).
INDEX NearestCore(const FLOAT3D &vFrom, FLOAT fMax, FLOAT3D &vAt, const FLOAT3D *pvNear = NULL, FLOAT fNear = 0.0f);
// The Whiplash's (HookArm's caughtGrenade): a core within fR (m) of the hook's way a..b caught - its id (0 none);
// held where the hook is, no flight of its own; let go at a velocity (m/s); blown up where it is.
ULONG HookCore(const FLOAT3D &a, const FLOAT3D &b, FLOAT fR);
BOOL HoldCore(ULONG ulId, const FLOAT3D &vAt);
void ReleaseCore(ULONG ulId, const FLOAT3D &vVel);
void ExplodeCoreId(ULONG ulId);
// (where it is now - a hammered one's beam starts there; FALSE: gone)
BOOL CoreAt(ULONG ulId, FLOAT3D &vPos);
// (shot by a beam, by its id: its super explosion and the parry's flash - RevolverBeam's on a core; FALSE: gone)
BOOL CoreShotByBeam(ULONG ulId);
extern INDEX us_bTestCoreHold;   // tests: the cores hang still
extern INDEX us_bProjectileDebug;   // tests: what the cores and rockets touch, logged
// Every tick: the pellets fly.
void OnStep(CEntity *penPlayer);
// The pellets' trails, into the world's depth.
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// A new world: none.
void Reset(void);
void Preload(void);   // its models read ahead - a world's load (Main's US_OnWorldLoad)
CTString Status(void);

}; // namespace

#endif

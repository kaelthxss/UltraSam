/* UltraSam - ULTRAKILL's rocket launcher on Sam's own (D-033: his model in hand, slot 4 - its first variant): its rockets
 * (100 u/s along the view, blowing up at what they touch - an Explosion, a super one at a live enemy after they've been
 * frozen a second or ridden), its alternate fire freezing them all (Freezeframe: 5 s of it, back at half the speed),
 * riding them. By its code's numbers (MECHANICS 3.4, D-024). */
#pragma once

#include <vector>

namespace rockets {

extern INDEX us_bTestHitchhike;   // tests: put over an enemy's rocket within 10 m, falling
extern INDEX us_bRideDebug;        // tests: a ride's gap each tick (his feet to its riding place) logged
extern INDEX us_bTestRideHome;    // tests: an enemy's rocket ridden - its nose at its sender (keys can't aim it so)
extern INDEX us_bSamRocket;      // 1: our rockets look as Sam's own (his model), 0: ULTRAKILL's
extern INDEX us_bSamRocketShot;  // 1: the shot sounds as Sam's own rocket launcher (the owner, 2026-11-26), 0: ULTRAKILL's
extern FLOAT us_fRocketScale;     // ...Sam's at this size (1: his own; 1.25 - the owner's)
extern FLOAT us_fEnemyRocketScale; // the Biomech's rockets (Sam's same model) at this size (1.25 - the owner's)
extern INDEX us_bRockets;   // 1: Sam's rocket launcher by ULTRAKILL's rules (0: his own)

// A shot from the eyes along the view (its sound, its shake; Sam's model's fire animation is the caller's).
void Fire(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vDir);
// Its alternate fire pressed: frozen <-> let go (only with freeze time left).
void ToggleFreeze(void);
BOOL Frozen(void);
FLOAT FreezeLeft(void);   // s of freeze left (0..5)

// A beam along vDir from vFrom, its sphere fBeamRadius (u): the first rocket it meets before fMax (m) - its trigger
// sphere of 1.75 u and the beam's (ULTRAKILL's RevolverBeam on the Rocket's collider, D-074); -1 none; fAlong: how far.
INDEX BeamHit(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, FLOAT &fAlong, FLOAT fBeamRadius = 0.4f);
// ...every one on the Jackhammer's swing (a sphere of 1.5 u - made human): their ids and how far each (added to the
// lists).
void BeamHits(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, std::vector<ULONG> &aulIds, std::vector<FLOAT> &afAlong);
BOOL There(ULONG ulId);
// One shot by a beam: the parry flash, its explosion half again as big (Grenade.Explode's big).
// (bFlash FALSE: a plain coin's - its Grenade.Explode alone, no flash)
void ShotByBeam(INDEX iRocket, BOOL bFlash = TRUE);
// ...by the Malicious railcannon's: its explosion twice as big (Grenade.Explode(big, size 2)); where: its nose.
void ShotByRail(INDEX iRocket, FLOAT3D &vAt);
// ...by the Jackhammer (its GrenadeBeam): a beam from it to vTo, its Explosion Big there (Super if it was levelled up) - or
// a coin on its way taking it (*pbCoin: TRUE), its copy on from the coin; the rocket gone (FALSE: gone already).
BOOL Hammered(ULONG ulId, const FLOAT3D &vTo, BOOL *pbCoin = NULL);
// (its nose now - a hammered one's beam starts there; FALSE: gone)
BOOL NoseOf(ULONG ulId, FLOAT3D &vNose);
// (tests) The rocket he rides blown up as a beam's shot would ("beam") or the Malicious railcannon's ("rail")
void TestBlowRidden(const char *strHow);
// (shot by a beam, by its id - ShotByBeam's; FALSE: gone)
BOOL ShotByBeamId(ULONG ulId, BOOL bFlash = TRUE);

// Every tick: their flight, what they touch; the freeze's time.
void OnStep(CEntity *penPlayer);
// After the world is drawn: their bodies, trails and glows, in its depth.
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
void Reset(void);
void Preload(void);   // its models read ahead - a world's load (Main's US_OnWorldLoad)
ULONG Count(void);
// The rocket nearest vFrom within fMax (m), not the one ridden - its middle; -1 none (a coin's target). pvNear: only one
// within fNear (m) of it too (a coin's: the player's - ULTRAKILL's explosiveQuery).
INDEX Nearest(const FLOAT3D &vFrom, FLOAT fMax, FLOAT3D &vAt, const FLOAT3D *pvNear = NULL, FLOAT fNear = 0.0f);
// The Whiplash's (HookArm's caughtGrenade): a rocket within fR (m) of the hook's way a..b caught - its id (0 none);
// held with its middle where the hook is; blown up where it is (iFlags: blast::F_FUP - back in the hand).
ULONG HookRocket(const FLOAT3D &a, const FLOAT3D &b, FLOAT fR);
// Off the rocket he rides (its PlayerRideEnd: the Whiplash pulling him - HookArm.ForceGroundCheck).
void EndRide(void);
BOOL HoldRocket(ULONG ulId, const FLOAT3D &vAt);
// ...its tail - its transform, the point it blows up at - put at vAt (back in his hand: HookArm sets the rocket's
// position to his).
BOOL HoldRocketTail(ULONG ulId, const FLOAT3D &vAt);
// The Whiplash's rocket brought to him, he looking down or holding the jump (HookArm: its PlayerRideStart): ridden at
// once - its riding place at vFeet, its way its own; FALSE - he rides one already (then it's blown up at him).
BOOL RideStart(ULONG ulId, const FLOAT3D &vFeet);
// A rocket blown up by its id (the Whiplash's): bSuper - its super explosion (HookArm: the rocket brought back to him
// off the ground, Explode(super: rocket && !onGround, fup) - the tester, 2026-11-20: "red in the air, not yellow")
void ExplodeRocketId(ULONG ulId, INDEX iFlags, BOOL bSuper = FALSE);
// (tests) The newest's middle (m); FALSE none.
BOOL Newest(FLOAT3D &vAt);
// (tests) The player put 1 u over the newest's mount point, to fall onto it.
void TestOver(CEntity *penPlayer);
CTString Status(void);

}

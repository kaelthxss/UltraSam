/* UltraSam - Sam's SBC Cannon by ULTRAKILL's cannonball's rules (D-031; MECHANICS 3.1b): Sam's model in hand (drawn by us
 * where Sam holds it, with ULTRAKILL's weapon bob), his ball's model, his sounds (Prepare, Fire); everything else is
 * ULTRAKILL's - its RocketLauncher's cannonball (the charge 1 back over 8 s; held, the force 0..1 in 1 s; let go, the ball
 * out at max(15, force x 150) u/s and some of the player's speed), its Cannonball (1 u, falling at 40 u/s2: an enemy hit
 * for min(5, 0.15 x speed) x K_DMG, a bounce off it when fast, broken on the world - on a floor with the slam's
 * shockwave), a punch sending it on straight at 150 u/s (CANNONBOOST, DUNKED), a revolver shot exploding it (its Explosion
 * Big: 5 x K_DMG to each enemy as it grows to 13.5 u, 50 to the player in it), its style (CANNONBALLED). */
#ifndef ULTRASAM_CANNON_H
#define ULTRASAM_CANNON_H

#include "StdH.h"

namespace cannon {

extern FLOAT us_fCannonDamage;   // its ball's hit x this over the usual damage scale (5: D-033)
extern INDEX us_bCannon;   // 1: the cannon is ours (0: Sam's own)

// Every tick, with the cannon in hand (the action filter): the fire key held or not. TRUE: its ball fired this tick.
BOOL OnFire(CEntity *penPlayer, CEntity *penWeapons, BOOL bFire);
// Every tick: the charge comes back, the balls fly, the blasts grow.
void OnStep(CEntity *penPlayer);
// A punch (Fist.h): a ball within its reach sent on along the view. TRUE: one was.
BOOL Punch(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vAhead);
// The Knuckleblaster on a ball (its Punch, Heavy - ParryHelper on a Cannonball): broken, the parry's flash; V1 thrown
// up by how far down he looks (his up velocity: the view's down x 42 u/s). FALSE: none in reach.
BOOL HeavyPunch(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vAhead);
// A beam from vFrom along vDir before fMax m: the first ball it goes through (its index, -1 none) and how far along.
// (fBeamRadius u: the beam's own sphere around the ball's InterruptHelper of 2 u - RevolverBeam's 0.4, 0.6 a piercing one,
// 1.2 the rail's; below 0 - the hammer's line: the ball's own 1 u alone)
INDEX BeamHit(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, FLOAT &fAlong, FLOAT fBeamRadius = 0.4f);
// That ball blown up (a revolver's beam - ULTRAKILL's RevolverBeam, a coin's).
// (bFlash FALSE: a plain coin's - its Explode alone, no flash)
void Explode(CEntity *penPlayer, INDEX iBall, BOOL bFlash = TRUE);
// The cannonball nearest vFrom within fMax (m) - its place; -1 none (a coin's target). pvNear: only one within fNear (m)
// of it too (a coin's: the player's - ULTRAKILL's explosiveQuery).
INDEX Nearest(const FLOAT3D &vFrom, FLOAT fMax, FLOAT3D &vAt, const FLOAT3D *pvNear = NULL, FLOAT fNear = 0.0f);
// The Whiplash (its HookArm on a physics Cannonball): a ball within fR (m) of the segment a-b caught - its id (0: none):
// still (its Unlaunch), its hits at its whole damage, 1000 along its way (forceMaxSpeed), no grace after a bounce
// (InstaBreakDefenceCancel). HoldBall: carried to vAt along vDir - what it's dragged through hit; FALSE: it's gone
// (broken on one). ReleaseBall: let go at vVel, its hits forgotten. BallHit: it hit that enemy (the hook doesn't catch
// one its ball hit - back).
ULONG HookBall(const FLOAT3D &a, const FLOAT3D &b, FLOAT fR);
BOOL HoldBall(CEntity *penPlayer, ULONG ulId, const FLOAT3D &vAt, const FLOAT3D &vDir);
void ReleaseBall(ULONG ulId, const FLOAT3D &vVel);
BOOL BallHit(ULONG ulId, ULONG ulEnemy);
// The cannon in the hand's charge now (0..1; -1 not holding), the ball's charge (0..1, 1 ready) - the viewmodel's shake.
FLOAT Holding(void);
FLOAT Ready(void);
// After the view: the balls drawn (Sam's model, the light of the picture around them).
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// Put away to be drawn again (a variant key on it): its charge gone - RocketLauncher.OnDisable's cbCharge 0.
void Away(void);
void Reset(void);
CTString Status(void);
// Tests: a ball "<m ahead> <speed u/s> [launched]" before the eyes, flying along the view.
void TestBall(CEntity *penPlayer, const char *strArgs);

}; // namespace

#endif

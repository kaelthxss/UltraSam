/* UltraSam - Sawed-On: the shotgun's third variant (D-033; MECHANICS 3.2 - ULTRAKILL's numbers from its code, D-024).
 * On Sam's shotgun's Q after Core Eject and Pump Charge; its left button Core Eject's pellets (UsWeapons).
 *
 * Its saw's charge (WeaponCharges.shoSawCharge) back 0.25 a second (0.125 while a saw is out); full - the saw on the gun.
 * The right button held with it full: the saw runs - its force up 60 a second to 60, the zone across the gun's front
 * (its SawTrigger: 0.25 an enemy every 0.05 s) saws what's in it. Let go: the saw thrown on its chain at (force + 10) x 1.5
 * u/s - pulled back to the player as it goes (Chainsaw.FixedUpdate: towards him at its distance x 10 a second, back at up
 * to 100 u/s), off walls at half its speed, stopping in an enemy for its 3 hits of 1.5 (0.05 s apart), gone as it's back
 * to him (or its chain blocked by a wall 0.25 s). */
#ifndef ULTRASAM_SAW_H
#define ULTRASAM_SAW_H

#include "StdH.h"

namespace saw {

extern INDEX us_bSaw;   // 1: Sawed-On on the shotgun's Q
extern INDEX us_bSawTrail;   // 1: its flight's trail drawn (off - not seen in ULTRAKILL's frames)
extern INDEX us_bTestPunchBack;   // tests: the punch pressed as a saw's back in the player

// Every tick it's in hand (its gun drawn, ready for the right button: bReady): the right button held. TRUE: it's sawing
// (the left button waits). *pbThrown: its saw thrown this tick (the caller's clip and wait after it).
BOOL OnHold(CEntity *penPlayer, BOOL bAlt, BOOL bReady, BOOL *pbThrown);
// A tick it isn't in hand: its sawing stopped (its sound off, its force gone).
void Away(void);
// Every tick (the player's): its charge back; its thrown saws fly.
void OnStep(CEntity *penPlayer);
// A punch's parry moment (Fist.cpp): a saw back in the player, or in reach before him (6 u ahead, 1.5 u to a side) -
// punched on where he looks at 105 u/s (Punch.ChainsawPunchRoutine: its GetPunched, a hit stop of 0.1). TRUE: one was.
BOOL Punch(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vAhead);
// The Knuckleblaster's on one in reach (as Punch's): its chain snapped - the saw a sawblade of its own (Nailgun's
// ChainsawBlade), on to where he looks at 105 u/s (ULTRAKILL's heavy punch: its TurnIntoSawblade). TRUE: one was.
BOOL HeavyPunch(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vAhead);
// The Jackhammer's impact (ShotgunHammer.Impact): a saw on its ray, 8 u along the view - sent on as by a punch, no
// hit stop (the impact goes on). TRUE: one was.
BOOL Hammer(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vDir);
// Tests: a saw where Hammer would find it now.
BOOL InHammerReach(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vDir);
// After Sam's world is drawn: its saws in the air and their chains.
void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp);
FLOAT Charge(void);   // 0..1 (the HUD's, the gun's screen)
FLOAT Force(void);    // 0..60 while its throw's held (its grenadeForce - the blade's spin on the gun)
// Every tick it's in hand, after the gun's own: its screen by its charge.
void Meter(void);
INDEX Out(void);      // its saws in the air
void Reset(void);
void Preload(void);   // its models read ahead - a world's load (Main's US_OnWorldLoad)
CTString Status(void);

}; // namespace

#endif

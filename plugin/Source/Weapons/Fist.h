/* UltraSam - V1's punch: the Feedbacker (the blue arm; M4.1 - the owner's order, 2026-10-19: after the Marksman), as
 * ULTRAKILL's code has it (Punch, FistControl, WeaponCharges, TimeController - D-026: how and why, rewritten here).
 *
 * The punch key (F, read every frame): the arm jabs (Jab or Jab2 at random). In its parry window (us_fParryWindow: 0.15 s
 * - made human, the owner's ask: ULTRAKILL's 6 active frames are one tick of Sam's) it parries what's in front - an
 * enemy's projectile within 4 u ahead or in the zone before the view (3 u wide, 6 u deep, 1.5 u up and 2.5 down), now or
 * on its way in the coming tick, goes at the enemy under the crosshair, else back at its sender, twice as fast (100 u/s at
 * least), his own; the parry heals him to full, fills his stamina, flashes the screen white and stills the game 0.25 s
 * (TimeStop.h). In its first 0.05 s (its active frames) it else hits the nearest enemy 4 u ahead (a ray, a sphere of
 * 1 u along it) for 1 (x K_DMG), the game still 0.1 s. Ready again 0.33 s on (its ReadyToPunch), a cooldown of 0.5 going down 2 a second, two punches of
 * stamina coming back 1.25 a second. The arm is drawn by the viewmodel (Arm_Blue.usvm). */
#ifndef ULTRASAM_FIST_H
#define ULTRASAM_FIST_H

#include "StdH.h"

namespace fist {

extern INDEX us_bParryStagger;   // 1: an enemy parried up close staggered (its wound, its swing broken off)
extern FLOAT us_fParryFlash;   // the parry's white screen's strength (0.35; 1 - ULTRAKILL's full white)
extern INDEX us_bFist;        // 1: V1's punch (the arm drawn)
extern INDEX us_iArm;         // the arm on: 0 the Feedbacker, 1 the Knuckleblaster
extern INDEX us_bKnuckleblaster;   // 1: the Knuckleblaster had (G changes the arm)
extern INDEX us_iKeyArm;      // the arm's change key (ULTRAKILL's ChangeFist; G)
extern INDEX us_iTestArm;     // tests: the change key pressed
extern INDEX us_iTestArmKey;  // tests: an arm's own punch key pressed (1 the Feedbacker's, 2 the Knuckleblaster's)
extern INDEX us_iKeyPunch;    // its key (a Windows virtual-key code; F)
extern INDEX us_iKeyFeedbacker;      // a punch by the Feedbacker - put on if it isn't (ULTRAKILL's Punch (Feedbacker);
extern INDEX us_iKeyKnuckleblaster;  //   ...the Knuckleblaster's) - none at first (0), as ULTRAKILL's
extern INDEX us_iTestPunch;   // tests: a punch pressed
extern FLOAT us_fParryWindow; // s a punch parries for (0.15; ULTRAKILL's: 0.048, a single tick here)
extern INDEX us_bTestPunchOnCharge;   // tests: a punch pressed as a charging enemy comes into reach
extern INDEX us_bTestPunchOnShot;     // tests: a punch pressed as an enemy's projectile comes into reach
extern INDEX us_bTestPunchOnSwing;   // tests: a punch pressed as the next swing of an enemy near starts
extern FLOAT us_fTestShotOnSwing;    // tests: s into the next swing the screen is shot (Mods/UltraSam/Shots/swinghint.tga)

// Every tick (the player's): the punch's key, its active frames, its cooldown and stamina.
void OnStep(CEntity *penPlayer);
// Every frame: the punch's key (a press between ticks kept).
void OnFrame(void);
// After the gun is drawn: the parry's white flash.
void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp);
void Reset(void);
// Not in a punch (its ReadyToPunch past): the arm free for a coin's toss (ULTRAKILL's punch.ready).
BOOL Ready(void);
// Its punches now (0..2: the HUD's arm icon fills by them).
FLOAT PunchStamina(void);
CTString Status(void);
// Tests: "<enemy id> [m ahead] [type]" - one of Sam's enemy projectiles flying at the eyes from that far, that enemy's.
void TestProjectile(CEntity *penPlayer, const char *strArgs);
// Sam's CPlayer::ReceiveDamage, a close-range blow from penFrom: TRUE - parried (a punch just before, the enemy before
// the player) or the blow of a swing parried: it doesn't land (Damage.cpp).
BOOL OnMeleeDamage(CEntity *penPlayer, CEntity *penFrom);
// ULTRAKILL's TimeController.ParryFlash with its Hook: the flash, the game still 0.25 s, a shake of 0.5 - no heal, no
// points (a punched cannonball, a ball shot). bPunch FALSE: the flash alone - no Hook, no punch's sound (a beam's hit:
// a cannonball or a shotgun's core shot - RevolverBeam calls TimeController.ParryFlash, no fist moves).
void ParryFlash(BOOL bPunch = TRUE);
// Where the player looks for what his punch sends on - ULTRAKILL's Punch.GetParryLookTarget (D-070): the ray from the eyes
// along the view, the enemies' bodies alone (a wall on the way doesn't stop it) - the point it meets the first at; none -
// the point 1000 u along it. A parried shot, a punched saw or sawblade, a punched cannonball go there. (pstrTo: what for
// the log.)
FLOAT3D ParryLookTarget(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vAhead, CTString *pstrTo = NULL);
// An enemy whose blow was parried a moment ago: none of its damage lands (its explosion either - a parried kamikaze).
BOOL Immune(CEntity *penFrom);
// A point-blank zone's hit (the shotgun's, the Jackhammer's - its "shotgunzone"/"hammerzone"): him in a swing or a charge
// - parried by it, fUk ULTRAKILL's to him (its 4 x 1.5); TRUE. Else nothing (FALSE).
BOOL ZoneParry(CEntity *penPlayer, CEntity *penEnemy, FLOAT fUk);
// A kick (Sam's KickEntity - the Werebull's ram, the Kleer's blow) on the player right after a parry: none.
BOOL KicksOff(void);
// Tests: "<entity id>" - its AI's state stack by name, and whether in a swing.
CTString EnemyState(const char *strArgs);
// Tests: who a projectile is now (its launcher's id; 0 none).
ULONG Launcher(ULONG ulProjectile);
// Something thrown (a projectile of Sam's, a cannonball, the Larva's offspring) - what a punch sends back.
BOOL IsThrown(CEntity *pen);
// The Whiplash thrown: the fist ready within 0.1 s (HookArm's FistControl.fistCooldown).
void OnHookThrown(void);
// One of the enemies' shots he parried within fRadius (m) of vAt - flying now, or burst there this tick (FRIENDLY FIRE).
BOOL SentNear(const FLOAT3D &vAt, FLOAT fRadius);
// An enemy a parried shot never pushes - its hit nor its explosion: the Arachnoids (Scorpman, all of them) and the blue
// Biomech (Walker, its soldier). Sam's side - the owner, 2026-11-28: "the scorpion and the blue Biomech still fly far
// even at half - none for them, only them" (their streams parried in a chain threw them off the field).
BOOL ParryUnmoved(CEntity *penE);
// An enemy's thrown thing an explosion touched (Explosion.Collide): sent off along vDir at no less than fMinSpeed (m/s),
// homing no more, now the player's. FALSE: not an enemy's thrown thing.
BOOL Deflect(CEntity *penPlayer, CEntity *penP, const FLOAT3D &vDir, FLOAT fMinSpeed);

}; // namespace

#endif

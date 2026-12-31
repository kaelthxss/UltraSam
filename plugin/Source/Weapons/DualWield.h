/* UltraSam - ULTRAKILL's Dual Wield for Sam's power-ups (the owner, 2026-10-22: "the power-ups from ULTRAKILL, ours in
 * place of Sam's"): ULTRAKILL has but the one for the player (Overheal is its HUD's colour, Radiance the enemies'), so
 * all of Sam's - invisibility, invulnerability, serious damage, speed, the bomb - are it. Its numbers and ways (its code,
 * D-024: DualWieldPickup, DualWield, PowerUpMeter):
 *  - a pickup taken: its effect (PowerUpDualGet: BlackHoleLaunch 0.85 at pitch 0.5, LandingHeavy 0.9 - a shockwave, a
 *    light), the camera shaken 0.35, another copy of the gun in hand - the first mirrored on the left, the next at 1.5 u
 *    out by turns right and left; each one's shots its gun's 0.05 s later, the next copy's 0.05 more;
 *  - its alternate fire too (a copy is the whole gun again, its own scripts on the same buttons, each action Invoked its
 *    delay on): free - the charges the gun's alone to spend - the Marksman's coin, Core Eject's core, Pump Charge's
 *    pumps (and so its overpump's blast), the saws (Sawed-On's, the Jackhammer's), the Jackhammer's strike (all of it
 *    but its overheat) and its core, the Overheat launcher's super saw, the napalm's drops; not the Attractor's magnet
 *    nor the Freezeframe's freeze (the gun's alone there); the JumpStart's zapper not yet (one a gun, here);
 *  - its juice: 30 s, back to full by another pickup (not added); it runs down with the game's time (Time.deltaTime -
 *    a hit-stop holds it); out: all the copies gone at once, its end effect (PowerUpEnd: EnrageEnd);
 *  - shown: the meter around the crosshair (its PowerUpBar: 45 u across on the crosshair's canvas, filled round from the
 *    top - juice / its most) and the screen's vignette in its colour (1, 0.6, 0) by the same share.
 * The items: Items.h (a power-up item kept, Sam's touch of it off, ours taking it - here). The copies drawn: Viewmodel;
 * their shots: each gun's own. */
#ifndef ULTRASAM_DUALWIELD_H
#define ULTRASAM_DUALWIELD_H

#include "StdH.h"

namespace dualwield {

extern INDEX us_bDualWield;   // 1: Sam's power-ups are ULTRAKILL's Dual Wield
extern FLOAT us_fDualJuice;   // s: its time (DualWieldPickup.juiceAmount: 30)
extern INDEX us_iTestDual;    // tests: n - n pickups taken now (the player's); -1 - over now

// A pickup taken by the player at vAt: another copy, the juice back to its most.
void Give(CEntity *penPlayer, const FLOAT3D &vAt);
// Every tick (the game's): the juice down by the tick; out - the copies gone.
void OnStep(CEntity *penPlayer);
// A new world: none.
void Reset(void);
// The copies of the gun in hand now (0 none).
INDEX Copies(void);
// The meter: the juice's share of its most (0 none).
FLOAT Juice01(void);
// Copy i's (0..): its shots' delay after the gun's (s); its place - mirrored (on the left) or not, and its side's step
// out from the gun's own (ULTRAKILL's units: 0, 1.5, 1.5, 3...).
FLOAT Delay(INDEX iCopy);
BOOL Mirrored(INDEX iCopy);
FLOAT Out(INDEX iCopy);
// A shot of the gun's, again for each copy, its delay on (each gun's own code: pfn, the player and two numbers of its) -
// while it's made, CopyNow() is the copy: its muzzle mirrored or out (Right), the gun's own effects (its clip, Sam's
// recoil, the view's kick) left out. Gone with the copies.
typedef void (*EchoFn)(CEntity *penPlayer, INDEX i0, INDEX i1);
void Echo(EchoFn pfn, INDEX i0 = 0, INDEX i1 = 0);
// Tests (us_bTestDrawGate): a gun drawn - its first fire after it (its Echo) logged with the time from the draw.
extern INDEX us_bTestDrawGate;
void TestDrawn(const char *strGun);
// The copy whose shot is being made now (-1: the gun's own).
INDEX CopyNow(void);
// A point of the gun's this far right of the eyes (u, as its camera holds it): the copy's being made - mirrored to the
// left, out by its step.
FLOAT Right(FLOAT fRight);
// ...copy i's, drawn (no shot of its being made); its count of the most there may be.
FLOAT RightFor(INDEX iCopy, FLOAT fRight);
static const INDEX MAX_COPIES = 6;
CTString Status(void);

}; // namespace

#endif

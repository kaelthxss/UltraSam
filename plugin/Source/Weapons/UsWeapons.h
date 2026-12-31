/* UltraSam - ULTRAKILL's guns on Sam's (M2; D-003, MECHANICS §3). The frame as SeriousHL's Weapons.cpp (D-009: its frame,
 * not its rules): while one of ULTRAKILL's guns is in hand, Sam's own firing and reloading are taken out of every action
 * he applies (SeriousBridge's action filter, Movement.h) and the gun fires by the rules in GunRules.h.
 *
 * A shot: our own ray from the eyes says what it hits and whether through the crit point (a headshot); Sam's own bullet
 * (CPlayerWeapons::FireMachineBullet from the middle of the view, no spread) carries the damage, so its trail, sparks,
 * blood and stains on the walls are Sam's.
 *
 * M2 slice 1: the Revolver (Piercer's primary fire) on Sam's colt and double colt; the rest of Sam's guns stay his.
 * M2 slice 3: the Piercer's alternate fire on the right mouse button (us_iKeyAlt): held 0.5 s it charges (ULTRAKILL's
 * charging sounds), let go charged a beam of 3 hits goes through what it kills (our rays, our damage: Sam's bullet
 * can't pierce); a 2.5 s cooldown.
 * Damage: ULTRAKILL's times us_fDamageScale (K_DMG, MECHANICS §0). */
#ifndef ULTRASAM_WEAPONS_H
#define ULTRASAM_WEAPONS_H

#include "StdH.h"

namespace weapons {

extern INDEX us_bWeapons;       // 1: ULTRAKILL's guns on Sam's; 0: Sam's own
extern INDEX us_bShotgun;       // 1: Sam's shotguns ULTRAKILL's (Core Eject)
extern FLOAT us_fDamageScale;   // Sam's damage for ULTRAKILL's 1 (K_DMG) [check: tuned on M6]
extern INDEX us_iKeyAlt;        // the alternate fire's key (a Windows virtual-key code; the right mouse button)
extern FLOAT us_fSwitchAnim;    // Sam's own weapon change's animations at this of their time (0.35; 1 his own)
extern FLOAT us_fSwitchAwayAnim;   // ...his put-down's (0.01: at once - the owner)
extern INDEX us_iRevolverAlt;   // the alternative revolvers: 1 the Piercer, 2 the Marksman, 4 the Sharpshooter
extern INDEX us_iNailgunAlt;   // the nailguns' sawblade launchers: 1 the Attractor's, 2 the Overheat's, 4 the JumpStart's
extern INDEX us_iShotgunAlt;   // the shotguns' Jackhammers: 1 Core Eject's, 2 Pump Charge's, 4 Sawed-On's (Hammer.h)
// The slots' order (ULTRAKILL's weapon.rev.order, weapon.sho.order - the shop's arrows): each variant's place, a digit
// each - slot 1's for the Piercer, the Marksman, the Sharpshooter (213: green, blue, red - the owner's); slot 3's for
// Core Eject, Pump Charge, Sawed-On (123: blue, green, red).
extern INDEX us_iRevolverOrder;
extern INDEX us_iShotgunOrder;
extern INDEX us_iNailgunOrder;   // slot 2's: the Attractor, the Overheat, the JumpStart (123)
extern INDEX us_iRailOrder;
extern INDEX us_iRocketsOrder;   // slot 4's: the rocket launcher, the cannon, the flamer (123)
extern INDEX us_bInstantSwitch;   // 1: a slot's gun in Sam's hand at once (one plane), 0: his own change      // slot X's: the Electric, the Screwdriver, the Malicious (123)
// The variants unequipped (ULTRAKILL's weapon.<name> 0 - not in their slot): 1, 2, 4 the revolvers (as above); 8, 16,
// 32 the shotguns; 64, 128, 256 the nailguns; 512, 1024, 2048 the railcannons; 4096, 8192, 16384 slot 4's.
extern INDEX us_iGunsOff;
// The shop's: a variant's place in its slot (1..3; iSlot 0 the revolvers, 1 the shotguns; iVariant as above) and its
// move by iBy (ULTRAKILL's WeaponOrderController: the variant at the new place takes the old one).
INDEX VariantPlace(INDEX iSlot, INDEX iVariant);
void MoveVariant(INDEX iSlot, INDEX iVariant, INDEX iBy);
// Tests: this tick's selection of Sam's own number (us_iTestSelect) let through, his own keys 1-4 kept out as ever.
void TestSelects(void);
// The revolver in hand an alternative one (its HUD icon).
BOOL InHandAlt(void);
// An alternative revolver's shot (0 the Piercer, 1 the Marksman, 2 the Sharpshooter): its cocking 0.89 s on, its
// pick-up charge (2 s).
void AltShot(INDEX iVariant);
extern INDEX us_iTestSlot;      // tests: a slot key pressed - 1 the revolver's, 5 the cannon's, 9 the variants' (Q)
extern INDEX us_iTestSlotWait;  // tests: us_iTestSlot taken this many ticks on (a sequence inside the dev hook's poll)
extern FLOAT us_fTestPunchAfterShot;   // tests: a punch this many s after the shotgun's next shot
extern INDEX us_iTestAlt;       // tests: the alternate fire held for this many of the player's actions

// Plugin startup: find Sam's weapon functions, put the action filter in. FALSE: Sam's guns stay.
BOOL Init(void);
// A level, a new game: the triggers ready.
void Reset(void);
// ...a level begun from its start (no save's load): the Piercer drawn first beeps its battery full, as its Start's.
void NewLevel(void);
// Every frame: the Piercer's charge heard as it grows.
void OnFrame(void);
CTString Status(void);
// The gun in hand: 0 none of ours, 1 the Piercer (the colt), 2 the Marksman (the double colt), 3 the cannon, 4 the
// shotgun, 5 the rocket launcher, 6 the flamethrower, 7 the Sharpshooter, 8 Pump Charge, 9 Sawed-On.
INDEX InHand(void);
// ... by name (the hit journal's): "piercer", "marksman", ... "pump alt"; "sam's" one of his own, "-" ours off.
CTString InHandName(void);
// How many of ours he has, every variant one (ULTRAKILL's weapon count - its freshness's floor).
INDEX Owned(CEntity *pen);
// A railcannon owned (Sam's laser or sniper picked up, ours on): the HUD's charge meter shown.
BOOL HasRail(CEntity *pen);
// Sam's weapon in hand, his napalm, our instant switches (tests).
CTString SamStatus(void);
// Each frame before the view: our gun for Sam's current one at once (not a tick late).
void SyncView(CEntity *pen);
extern INDEX us_bViewSync;   // 1: SyncView on (0: the gun known a tick late, as before - for a test's comparison)
extern INDEX us_bNoSniperZoom;   // 1: Sam's sniper zoom never on, ours on (TSE; dev - 0: Sam's, for a test's comparison)
// What the view must show for Sam's current weapon now: SetInHand's 1, 2, 4, 100 the cannon, 0 his own (-1: not known -
// dead, a cutscene, ours off).
INDEX ViewNow(CEntity *pen);
// A piercing beam from vFrom along vDir (unit): fDamage (ULTRAKILL's) a hit, ctHits hits handed out along it, through
// each monster's crit point x2.5; fEnd: where it stopped (m); strLog: what it hit.
void PierceAlong(CEntity *penPlayer, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fDamage, INDEX ctHits, FLOAT &fEnd,
  CTString &strLog, FLOAT fReach = 0.0f, BOOL bCoins = TRUE);
// The next PierceAlong's as the alternative revolver's charged beam (a coin's going on: Coins.cpp) - FALSE after;
// bPlain: its plain beam's (Revolver Beam Alternative), a coin on the way taking it as that.
void SetPierceAlt(BOOL bAlt, BOOL bPlain = FALSE);
// (fReach: so far only, 0 - its range; bCoins: coins on its way take it - not coin to coin, Coins.cpp's)
// A piercing beam's hits dealt one a tick, each with its 0.05 s stop (ULTRAKILL's PiercingShotCheck): a new beam (its
// first hit due fDelay s on), its targets' hits queued in turn - fUk ULTRAKILL's damage a hit, already with the head's
// multiplier - then FlushHits (every tick, and at once after queueing: the first due now). A target's hits over: its
// "beam hit: <class> (<id>) HEAD|body x<n> of <damage>, health <a> -> <b>" logged.
INDEX NewBeam(FLOAT fDelay = 0.0f);
// A beam's thickness (D-074 - ULTRAKILL's sphere cast; walls and Sam's things that aren't enemies stay the thin line's,
// fCap): the nearest enemy or corpse within fR (m) of the line from vFrom along vDir before fCap (m) - its point on the
// line, how far; penFrom its origin (NULL: the sector holding vFrom's); NULL none.
CEntity *BeamThick(CWorld *pwo, CEntity *penFrom, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fCap, FLOAT fR,
  FLOAT3D &vHit, FLOAT &fDist);
// (fForce: its knockback - the beam's bulletForce, Knockback.h)
void QueueHits(INDEX iBeam, CEntity *penTarget, INDEX ctHits, FLOAT fUk, const FLOAT3D &vHit, const FLOAT3D &vDir, BOOL bHead,
  BOOL bQuick, INDEX iGun, FLOAT fForce = 5000.0f);
void FlushHits(CEntity *penPlayer);
// ...after its hits queued so far: the headshot combo over (the beam's end on the world, its hits not all spent).
void QueueComboOver(INDEX iBeam, INDEX iGun);
// An alternative revolver's piercing beam into that coin: cocked at once if it's in its window of two hits (InstaClick).
void CoinInsta(INDEX iCoin);
// Tests: "<entity id> head|body" - the player turned to look at that monster's crit point or the middle of its box.
void AimAt(CEntity *penPlayer, const char *strArgs);

}; // namespace

#endif

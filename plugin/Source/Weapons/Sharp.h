/* UltraSam - the Sharpshooter: the Revolver's red variant (D-033; MECHANICS 3.1c - ULTRAKILL's numbers from its code,
 * D-024). On the revolver's Q with the Piercer and the Marksman; its left button the revolver's plain shot (UsWeapons).
 *
 * The right button held twirls the gun: its charge (pierceShotCharge) grows 75 a second to 100 while the reserve
 * (WeaponCharges.rev2charge: 300, a shot 100, back 15 a second) holds a shot; the twirl's level min(3, charge / 25) + 1
 * spins the gun faster (1200 x (level / 3 + 0.5) degrees a second), its charge loop higher (0.5 + level / 2). Let go -
 * or the left button - with a charge of 25 or more: the sharp beam (Revolver Beam Sharp) - 1 a hit, every enemy along it
 * once (hitAmount 999, maxHitsPerTarget 1; the alternative's 1.25, twice), then min(3, charge / 25) ricochets off the
 * walls, each 0.1 s on from where the last stopped, turned to the nearest enemy in sight within 5 u of its way (its crit
 * point), each one hit once more on one enemy (to 3; the alternative's 4). A coin it meets sends a copy of it on, two
 * more hits on one (to 3, 4) - no damage added: it has ricocheters (RevolverBeam.hasBeenRicocheter). Let go under 25:
 * the charge runs back down, nothing fired. */
#ifndef ULTRASAM_SHARP_H
#define ULTRASAM_SHARP_H

#include "StdH.h"

namespace sharp {

extern INDEX us_bSharp;   // 1: the Sharpshooter on the revolver's Q

// Every tick it's in hand (its gun drawn): the left button (bFire, its trigger ready - bReady: the gun may shoot now) and
// the right one held. TRUE: this tick's left button is the sharp beam's (no plain shot then). Its charged shot fired:
// *pbShot set (the caller's cooldown after it).
// The alternative one in hand (or not), each tick before OnHold.
void SetAlt(BOOL bAlt);
// bGunReady: its gunReady (drawn, its clip's ReadyGun past) - nothing of it moves before; bReady: that and its
// shootReady.
BOOL OnHold(CEntity *penPlayer, CEntity *pw, BOOL bFire, BOOL bAlt, BOOL bGunReady, BOOL bReady, BOOL *pbShot);
// A tick it isn't in hand (or not drawn yet): the twirl stopped, its sound off.
void Away(void);
// Every tick (the player's): the reserve back; the ricochets due.
void OnStep(CEntity *penPlayer);
// A sharp beam going on from a coin (the copy of it the coin was hit by - Coins.cpp): from vFrom along vDir, its
// ricochets left, each enemy hit up to iPerTarget times (bAlt: the alternative's). Drawn, dealt.
void BeamFrom(CEntity *penPlayer, const FLOAT3D &vFrom, const FLOAT3D &vDir, INDEX ctLeft, INDEX iPerTarget, BOOL bAlt);
// ...on to the next coin fReach (m) away: the enemies on the way hit, no other coin taken, no ricochet.
void Along(CEntity *penPlayer, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fReach, INDEX iPerTarget, BOOL bAlt);
// Its reserve (0..300) - the HUD's.
FLOAT Reserve(void);
// Spinning now (the plain shot waits).
BOOL Twirling(void);
void Reset(void);
CTString Status(void);

}; // namespace

#endif

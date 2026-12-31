/* UltraSam - the guns on the floor as ULTRAKILL's (the owner, 2026-10-20; PLAN M5 8): Sam's weapon items of the guns
 * ours replace - the shotguns (the shotgun), the tommyguns and miniguns (the nailgun), the lasers and sniper rifles (the
 * railcannon - the owner's "Ballista"), the colts (the revolver, while they're on the floor - Items.h) - drawn as
 * ULTRAKILL's guns (tools/convert_pickups.py, Mods\UltraSam\Models\Pickup<Gun>_<i>.usmd), where his model of the gun is
 * - its item holder's attachment, turning and bobbing as his, but about its own middle on the holder's axis (his
 * middle's off it: ours went round in an orbit - the owner, 2026-10-22) - his own shrunk to nothing; lit by Sam's picture
 * (D-025). A story's item kept (Items.h: a supply or a gun's away, with a target) drawn so too, as ULTRAKILL's skull - a
 * health one red, the rest blue - all its holder holds hidden; a power-up's as ULTRAKILL's Dual Wield (DualWield.h): its
 * orb and its sign. The rest - slot 4's (Sam's own in our hands too) - stay his. The item itself (its touch, its respawn)
 * untouched here. */
#ifndef ULTRASAM_PICKUPS_H
#define ULTRASAM_PICKUPS_H

#include "StdH.h"

namespace pickups {

extern INDEX us_bUkPickups;          // 1: ULTRAKILL's guns on the floor
extern INDEX us_iPickupDebug;        // debugging: 1 - all our models still before the player (their turns set by them)
extern FLOAT us_fPickupRevolver;     // its length, m
extern FLOAT us_fPickupShotgun;
extern FLOAT us_fPickupNailgun;
extern FLOAT us_fPickupRail;
extern FLOAT us_fPickupSkull;
extern FLOAT us_fPickupDual;         // Dual Wield's orb across, m
extern FLOAT us_fPickupFar;          // drawn out to this far, m (and only where the eye sees them)
extern FLOAT us_fPickupRevH, us_fPickupRevP, us_fPickupRevB;   // its model's turn onto Sam's item's axes, degrees
extern FLOAT us_fPickupSgH, us_fPickupSgP, us_fPickupSgB;
extern FLOAT us_fPickupNailB, us_fPickupRailB;                 // (the guns from a prefab: as held - their bank alone)
extern FLOAT us_fPickupSkullH, us_fPickupSkullP, us_fPickupSkullB; // the skull upright, its face ahead

// Right after Sam's world is drawn from a view: the guns drawn (his hidden), depth tested.
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// A new world: the items known forgotten.
void Reset(void);
void Preload(void);   // its models read ahead - a world's load (Main's US_OnWorldLoad)
CTString Status(void);

}; // namespace

#endif

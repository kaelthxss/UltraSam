/* UltraSam - ULTRAKILL's shop (D-019, PLAN M5.7): its terminal (tools/convert_shop.py -> Mods\UltraSam\Models\Shop:
 * Shop.txt and its parts) stood at each level's start - beside the level's first player marker, its screen to it, on the
 * floor -, drawn by us and lit by Sam's picture (D-025); not walked through (its solid box). In its ShopZone, its screen
 * on: ULTRAKILL's crosshair is its pointer (ControllerPointer), fire its click - the gun doesn't fire at it. Its page:
 * the revolver's three variants, each STANDARD or ALTERNATE (ULTRAKILL's weapon.rev0..2: 1, 2 -> us_iRevolverAlt); the
 * shotgun's, standard (no alternative of ours yet). Sam and his monsters don't know it's there: it's ours alone. */
#ifndef ULTRASAM_SHOP_H
#define ULTRASAM_SHOP_H

#include "StdH.h"

namespace shop {

extern INDEX us_bShop;   // 1: the shop at each level's start
extern INDEX us_iTestShopClick;   // tests: a click on its screen's row n (1..3 the revolvers), as if aimed and fired
extern INDEX us_bShopMusic;   // 1: its own music in its zone (ULTRAKILL's ScreenZone: shopmusic, Sounds\UltraSam\Music\Shop)

// Every tick (the player's): stood if not yet, the player kept out of it, its zone and pointer.
void OnStep(CEntity *penPlayer);
// Every frame: its own music - played on, its pitch up in its zone and down out of it, by the game's time.
void OnFrame(void);
// The plugin's end: its music's sound object stopped and deleted.
void Shutdown(void);
// The player's action (weapons' filter): TRUE - its screen's under the crosshair, fire was its (taken out of the action).
BOOL OnAction(CEntity *penPlayer, CPlayerAction &pa);
// After Sam's world is drawn: the terminal and its screen.
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// A world in (its file's name, no folder or .wld): stood again.
void Reset(const CTString &strLevel);
// LevelStarts.txt's second place of this level (its file's name): where V1 is put as it's begun. FALSE: it has none.
BOOL PutAt(const CTString &strLevel, CPlacement3D &pl);
// The first room's (FirstRoom.h): stood there - its floor's point, its screen's way (a heading) - not beside the marker.
void PlaceAt(const FLOAT3D &vFloor, FLOAT fHeading);
// Tests: the player put before its screen (in its zone, looking at it).
void PutBefore(CEntity *penPlayer);
CTString Status(void);
// The player in its zone now (its gun put away, the arm's finger up - Viewmodel's SetShop).
BOOL InZone(void);

}; // namespace

#endif

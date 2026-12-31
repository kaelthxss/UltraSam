/* UltraSam - the level's name at its start, as ULTRAKILL's Level Name Popup (its code - D-024, its numbers; its HUD
 * prefab's layout): its layer typed a letter each 0.01 s at the top (VCR font, 26 of its 1280 x 720 canvas, 245 over
 * the middle), its typing's click looping (countingClick, 0.5, pitch 0.75) while letters come; 0.5 s on, the level's
 * number and name the same way under it (46, 210 over the middle); 3 s on, both fade (alpha down 1 a second). Shown a
 * second after a level's start once the player's in it (its first room's door in ULTRAKILL) - not on a save loaded.
 * The names: Mods\UltraSam\LevelNames.txt (plugin/LevelNames.txt) - Sam has no layers (the owner): the top line his
 * game (THE SECOND ENCOUNTER), the name the level's own (as his Custom Level list shows it).
 * Drawn by the HUD (Hud.cpp, over the screen). */
#ifndef ULTRASAM_LEVELNAME_H
#define ULTRASAM_LEVELNAME_H

#include "StdH.h"

namespace levelname {

extern INDEX us_bLevelName;   // 1: the level's name shown at its start

// A world loaded: a level's own (not a save) - its name armed.
void Reset(CWorld *pwo, const CTFileName &fnmWorld);
// Every tick: armed and the player in it a second - shown; its click while letters come.
void OnStep(CEntity *penPlayer);
// What the HUD draws now: its two lines so far (empty - none), their alpha.
struct View { CTString strLayer, strName; FLOAT fAlpha; };
void GetView(View &v);
// Tests: shown now ("top|name").
void Test(const char *strArgs);
// The level's name, in capitals: the table's, else the world's own (the end window's title - EndWindow.h).
CTString Title(CWorld *pwo);
CTString Status(void);

}; // namespace

#endif

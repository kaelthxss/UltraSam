/* UltraSam - Sam's menu in ULTRAKILL's style (the owner, 2026-10-20: "black and white; a picture from ULTRAKILL as a
 * placeholder - I'll redraw it in Sam's style"; docs/notes/ultrakill-menu.md).
 *
 * Its look is a Classics Patch menu theme of ours (its own mechanism - gam_strClassicsPatchTheme, a theme's ini: its
 * backdrop, no Sam nor stone column, no clouds nor grid, its colours black, greys and white): the ini written by the plugin
 * into Mods\UltraSam\Menu\, its backdrop and logo made from the player's ULTRAKILL (tools/extract_menu.py). The theme set
 * while it's on, the player's own kept (us_strMenuWasTheme - persistent) and put back when it's turned off.
 * The logos the menu draws itself (Sam's "SERIOUS SAM - THE SECOND ENCOUNTER", Croteam's, Godgames') aren't the theme's:
 * the engine's CDrawPort::PutTexture is hooked - Sam's logo drawn as ULTRAKILL's, the other two not at all.
 * The game's menu (Escape in a game) under ULTRAKILL's rules (Saves.h) - ULTRAKILL's pause menu, its look or not: RESUME,
 * CHECKPOINT, RESTART MISSION, OPTIONS, QUIT MISSION (Sam's own buttons re-made, MenuStyle.cpp's PauseMenu). */
#ifndef ULTRASAM_MENUSTYLE_H
#define ULTRASAM_MENUSTYLE_H

#include "StdH.h"

namespace menustyle {

extern INDEX us_bMenuStyle;         // 1: ULTRAKILL's style
extern INDEX us_bMenuOpen;          // 1: each screen's boxes opening one after another, as ULTRAKILL's
extern CTString us_strMenuWasTheme; // (the player's own theme while it's on; "" none kept)

// At the start: the logos' hook.
void Init(void);
// The plugin's end: our sound objects stopped and deleted.
void Shutdown(void);
// Every frame (the menu's too): its theme set or put back.
void OnFrame(CDrawPort *pdp);
// Tests: the game's menu's button (or its question's) with that text activated, as Sam's own click does - FALSE if none
// there, or it's dim.
BOOL Press(const char *strText);
CTString Status(void);

}; // namespace

#endif

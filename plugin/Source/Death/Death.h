/* UltraSam - ULTRAKILL's death screen in place of Sam's (the owner, 2026-10-19; docs/MECHANICS.md §2.7).
 *
 * As V1 dies: the DeathSequence's diagnostic types out over the view, a line each us_fDiagLineTime (its saved
 * data: 0.05 s), each with its sound (ERROR / orange WARNING), the view going dark; then the BlackScreen: the screen
 * goes off (a red flash closing up and across, "TV Off"), the CRT background, the laughing skull (8bitAhh), the buzz
 * looping, "[YOU ARE DEAD]" and "Press [R] TO RESTART". R restarts at the last checkpoint (D-018, Checkpoints.h: the
 * level's start if none reached; none saved - Sam's quick load), his fire to respawn kept out.
 *
 * Its text and images are ULTRAKILL's, from the player's own copy (D-002): Mods\UltraSam\Text\death.txt and
 * Mods\UltraSam\Textures\Death\*.tga (tools/extract_ultrakill_ui.py, tools/convert_textures.py). Without them Sam's
 * own death stays. Drawn by the plugin over the frame, as the HUD. */
#ifndef ULTRASAM_DEATH_H
#define ULTRASAM_DEATH_H

#include "StdH.h"

namespace death {

extern INDEX us_bDeathScreen;  // 1: ULTRAKILL's death screen (persistent)
extern FLOAT us_fDiagLineTime; // s a diagnostic line (saved data: the typewriter's delay, 0.05)
extern FLOAT us_fDiagHold;     // s the diagnostic stays after its last line [check: by eye]
extern FLOAT us_fFlashTime;    // s the screen takes to go off [check: its saved speed is 30]
extern FLOAT us_fLaughCycle;   // s of one laugh: the mouth open its first half, its sound as it opens [check]
extern INDEX us_iLaughs;       // laughs, once the screen is off [check]

// Every tick: V1's death noticed (his health), or his life back (a load) - the screen ended.
void OnStep(CEntity *penPlayer, BOOL bOn);
// Every frame: the screen drawn over it, its sounds in time, R read.
void OnFrame(CDrawPort *pdp);
// Up now (Sam's fire to respawn is kept out of the player's action, his HUD's own lines drawn over).
BOOL Showing(void);
// Tests: R pressed.
void Restart(void);
// A world loaded or the game stopped.
void Reset(void);
CTString Status(void);

}; // namespace

#endif

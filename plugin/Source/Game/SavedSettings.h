/* UltraSam - our settings that aren't saved, with a line from an old save. A setting of ours declared "user", not
 * "persistent user", may still have a line in the game's Scripts\PersistentSymbols.ini - "persistent extern user FLOAT
 * us_x=(FLOAT)100;" - from a build that saved it. The game reads that file before the plugins are loaded: the line
 * declares the symbol, and when we declare ours the shell takes its value into our variable and keeps it saved - the
 * file's value over the code's, every game, never ours again. The coin's reach so: 100 m for the owner, the code's 500
 * (D-034) - the Lava Golem out of a punched coin's reach from the middle of its arena (2026-10-27; the console's 5 kept
 * a Kleer 17 m off out of it: the console's is the code's). So ours are declared through Declare: a 4-byte one not
 * saved its code's value kept before the shell's declaring; made a saved one by the file - its value back to the code's,
 * saved no more (its line gone from the file at the exit). */
#ifndef ULTRASAM_SAVEDSETTINGS_H
#define ULTRASAM_SAVEDSETTINGS_H

#include "StdH.h"

namespace savedsettings {

// _pShell->DeclareSymbol for ours: an old save's value over one of ours not saved - the code's back, not saved. The
// player's settings are declared by it; the rest of ours are our PC's build's alone (D-050, StdH.h).
void Declare(const char *strDecl, void *pv);
CTString Status(void);
// The game's own settings that ours hold while it runs - the pixel look its textures' size and filtering, the raw mouse its smoothing, our
// blood Classics Patch's theme - are written to its file as the player's own. Sam writes it at the game's end (CGame::EndInternal:
// StorePersistentSymbols) before a plugin's told to go, and ours went into it: the old Sam, started through Steam, came up in our
// pixels, Classics Patch's without us with no colour in its blood (2026-12-31: the page says "started the usual way it is the old Sam").
void InitStore(void);
// how many of ours the shell has (the players' build: the player's settings alone)
INDEX Declared(void);
// The players' build, once all of ours are declared: none of them the console's. The menu page finds a setting in the shell
// by its name and the game saves it from there, so they have to be the shell's; but not "user" ones - neither Tab nor
// ListSymbols() shows them (an older build's left in the file too) - and a line in the console, in a script or on a key
// doesn't set them, the menu does. How many: ours and the older builds'.
INDEX CloseConsole(void);

}; // namespace

#endif

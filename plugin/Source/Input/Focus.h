/* UltraSam - Sam's window and other programs (the owner's ask, 2026-10-19).
 *
 * The mouse: the game client turns the engine's input on whenever its window isn't minimized (CustomGameClient
 * SeriousSam.cpp, UpdateInputEnabledState), so with another program in front the cursor is still pulled to the middle
 * of the screen. Here the engine's input is turned off while another program is in front and back on when Sam's
 * window is (the client keeps its own idea of it: CInput's Enable/Disable skip a state it is already in).
 *
 * Behind: a test starts the game with ULTRASAM_BEHIND=<window> (tools/test_smoke.py launch): once Sam's window is up
 * it goes under the other windows and that window gets the focus back, so a test doesn't cover what the owner is
 * doing. (The client's own loading logo comes before plugins load: the test hides it from outside.) */
#ifndef ULTRASAM_FOCUS_H
#define ULTRASAM_FOCUS_H

#include "StdH.h"

namespace focus {

// 1 - the mouse is let go while another program is in front
extern INDEX us_bFreeMouse;

// A test's game (ULTRASAM_BEHIND set): the screen's mode never reset by Sam's client, its windows never activated and
// made under the others (a CBT hook on its thread - see Focus.cpp) - the owner's game in fullscreen left alone. At
// load, before the client's first video mode. TRUE: hooked.
BOOL Init(void);
// A window of this process in front.
BOOL InFront(void);
// A key pressed and let go on Sam's window, as the player's (posted: his window's loop takes it in its turn - his menu
// closed by Escape as he'd close it).
void PostKey(INDEX iVirtualKey);
// Every frame (OnFrame).
void OnFrame(void);
// "window: in front 0, engine input off (let go here)" - us_Status.
CTString Status(void);

}; // namespace

#endif

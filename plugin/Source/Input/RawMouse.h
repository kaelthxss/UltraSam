/* UltraSam - the mouse, raw (the owner, 2026-10-22: "kill all the stinking mouse smoothing, so raw input works right -
 * Sam's mouse is like in jelly"). How Sam's mouse goes (the Classics Patch's ExtendedInput in CInput::GetInput's place,
 * Game's CControls, Player.es):
 *  1. no mouse is read - Windows's cursor is: how far it went from the window's middle (GetCursorPos), put back there
 *     (SetCursorPos). Windows's pointer speed and acceleration in it (inp_bAllowMouseAcceleration), the way the mouse
 *     went between the read and the put-back lost, the cursor stopped by the window's edge on a fast turn;
 *  2. inp_bFilterMouse - each read averaged with the last; inp_bMousePrecision - slower when moved slowly;
 *  3. the controls' axes smoothed - ctrl_bSmoothAxes, on in Sam's default controls (00-Default.ctl): each reading the
 *     mean of it and the one before, read twice a frame with the prescan;
 *  4. the view - without "sharp turning" (the player profile's PSF_SHARPTURNING) drawn between two ticks, 50 ms late;
 *  5. read on two threads (2026-12-02, stopseries' one frame in 900 with no turn): each frame's prescan (GameRedrawView)
 *     and each tick (GameHandleTimer, the timer's own thread). GetInput leaves the way since the last read in CInput's axis
 *     readings, CControls::CreateAction takes it from there - the prescan's GetInput is before the timer's lock, its
 *     CreateAction inside (GameMP.dll 1.07, Croteam's source alike): a tick between the two overwrites the frame's
 *     reading - that frame's way is gone.
 * Ours: the mouse's own counts (Raw Input, a thread of its own with a hidden window - each count as it comes), set as the
 * mouse's readings right at CControls::CreateAction (patched; both its callers hold the timer's lock) and taken out after
 * it - each count once, in the first frame's or tick's action after it; Sam's sensitivity, axes and inversion as they are.
 * GetInput's own look at the cursor (GetCursorPos patched, for it alone) tells it nothing. 2 and 3 kept off while playing
 * (his own back in the menu - the controls are saved from there), the player's view sharp.
 * Till 2026-12-02 the counts went in through GetCursorPos, the frames' reads alone: 5 as it was, and the tick's read was
 * the real cursor's - the way since the last frame turned him twice, once by the cursor and once by its counts, up to a
 * frame's way each tick. us_iRawMouseWay 0 - that (tests; the observer camera and demos, reading the mouse themselves; a
 * Game library whose CreateAction isn't found - the tick's read then nothing). */
#ifndef ULTRASAM_RAWMOUSE_H
#define ULTRASAM_RAWMOUSE_H

#include "StdH.h"

namespace rawmouse {

extern INDEX us_bRawMouse;   // 1: the mouse raw, Sam's smoothing off, the view sharp
extern INDEX us_iRawMouseWay; // how its counts get in: 1 - at the player's action, 0 - through the cursor the game reads
extern INDEX us_iTestRawSpin; // tests: counts added every frame (a turn held)
extern INDEX us_bRawMouseLog; // debugging: each way given to the game logged, with its state

// The thread and the patch (on the game's main thread).
BOOL Init(void);
// Every frame: Sam's smoothing off while playing, his own back in the menu; the view sharp.
void OnFrame(void);
// The game's settings' file being written (SavedSettings.h, InitStore) - quit out of a level: his smoothing back, the controls' too (they're
// saved right after it); still playing, the next frame has it off again.
void ForFile(void);
// The game closing: the thread stopped, his settings back.
void Shutdown(void);
// Tests: "<dx> <dy>" - counts as if the mouse had sent them (us_TestRawMouse).
void TestCounts(const char *strArgs);
CTString Status(void);

}; // namespace

#endif

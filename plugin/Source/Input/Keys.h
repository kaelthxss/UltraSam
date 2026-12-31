/* UltraSam - V1's own keys (D-011): read straight from Windows (GetAsyncKeyState), as SeriousPortal's portal keys
 * and SeriousHL's second fire are - only while Sam's window is in front and the game is being played (no menu,
 * console or Netricsa over it). The keys are Windows virtual-key codes in persistent console variables. Local player
 * only (D-005: single player).
 *
 * Sub-ticks (D-017): the keys are read every frame, and a press or a release is kept with the time it came at - the
 * fraction of the way to the next tick (the timer's lerp factor) - so the rules' sub-steps in that tick see it from the
 * right one, not from the tick's start. */
#ifndef ULTRASAM_KEYS_H
#define ULTRASAM_KEYS_H

#include "StdH.h"

namespace keys {

extern INDEX us_iKeyDash;   // VK_SHIFT (ULTRAKILL's default: left Shift)
extern INDEX us_iKeySlide;  // VK_CONTROL (ULTRAKILL's default: left Ctrl - the slide on the ground, the slam in the air)
extern INDEX us_iKeyJump;   // VK_SPACE: Sam's own jump key, read here too for its time in the tick (Super Slide Jump's
                            // window is 3 of ULTRAKILL's 125 Hz steps); rebound in Sam's controls, his action's is used
// Tests: 1 - the real input is ignored: V1's keys here, the mouse, movement keys and buttons in the player's action
// (Main.cpp); only the test hooks move him, so someone at the PC can't spoil a run
extern INDEX us_bIgnoreKeys;
// The player's own moves and buttons locked (the tube's fall - TubeFall.h: V1 not activated yet, as ULTRAKILL's falls
// into its first room): none of V1's keys here down, the action's moves and buttons none (Main.cpp) - the look free.
void SetLocked(BOOL bLocked);
BOOL Locked(void);
extern INDEX us_iTestAltTaps;   // tests: this many alternate-fire presses by a beat, each at its frame (Keys.cpp)
extern FLOAT us_fTestAltEvery;  // ...one every this many seconds of game time

enum Key { KEY_DASH = 0, KEY_SLIDE = 1, KEY_JUMP = 2, KEY_COUNT };

// ULTRAKILL's slots (the owner: "1 the revolver, 5 the cannon; Q - the variants of the one in hand, the revolver's blue and
// green, a shotgun's later"): Sam's own selection on these keys is kept out while they're down (UsWeapons.cpp)
extern INDEX us_iKeyRevolver;   // '1'
extern INDEX us_iKeyCannon;     // '5' - no longer used (D-033)
extern INDEX us_iKeyRockets;    // '4': slot 4 - the rocket launcher, the cannon, the flamethrower (Q between them, D-033)
extern INDEX us_iKeyVariant;    // 'Q'
extern INDEX us_iKeyShotgun;    // '3': the shotgun - Core Eject, Pump Charge, Sawed-On (the owner, 2026-10-21)
extern INDEX us_iKeyNailgun;    // '2': the nailgun - the Attractor, the Overheat, the JumpStart (the owner, 2026-10-21)
extern INDEX us_iKeyRail;       // 'X': the railcannon - the Electric, the Screwdriver, the Malicious (the owner, 2026-10-21)
// ULTRAKILL's Variation Slot 1, 2, 3 (its GunControl's SelectVariant1-3: SwitchWeapon(currentSlotIndex, 0-2)) - the gun in
// hand's first, second, third variant, the one in hand drawn again; none by default, as its own (the tester, 2026-11-21:
// "a slot variation key for the coins' spam" - the Marksman drawn again is ready to throw at once)
extern INDEX us_iKeyVariant1;
extern INDEX us_iKeyVariant2;
extern INDEX us_iKeyVariant3;
enum Slot { SLOT_REVOLVER = 0, SLOT_ROCKETS = 1, SLOT_VARIANT = 2, SLOT_SHOTGUN = 3, SLOT_NAILGUN = 4, SLOT_RAIL = 5,
  SLOT_VAR1 = 6, SLOT_VAR2 = 7, SLOT_VAR3 = 8, SLOT_COUNT };
// A slot key's press since it was last taken (read every frame).
BOOL TakeSlot(Slot s);
// One of the slot keys down, or pressed and not taken yet.
BOOL SlotKeyDown(void);
// The alternate fire's key (UsWeapons names it): its press since it was last taken, read every frame - a tap quicker
// than a tick, or in a time stop (no ticks run then), isn't lost. atmAt: each press's own game time, as the frame it
// came in was drawn (the first ALT_PRESSES of them; *pct how many) - ULTRAKILL takes a press in its frame, not a tick.
static const INDEX ALT_PRESSES = 4;
void WatchAlt(INDEX iVK);
BOOL TakeAltPress(FLOAT *atmAt = NULL, INDEX *pct = NULL);

// Sam's window in front and the game being played.
BOOL Playing(void);
// The key held now (FALSE while not Playing()).
BOOL Down(INDEX iVK);

// Every frame (OnFrame): V1's keys read, their presses and releases kept with the time in the tick they came.
void SampleFrame(void);
// Held at this fraction (0..1] of the tick being simulated.
BOOL HeldAt(Key k, FLOAT fAt);
// Down at any time in the tick being simulated.
BOOL Seen(Key k);
// The tick done: what came in it is spent.
void EndTick(void);
// Tests: a tap of the key at this fraction of the coming tick, let go as the next one starts.
void InjectTap(Key k, FLOAT fAt);
// The fraction (0..1) of the tick being simulated the key was pressed at (-1: not pressed in it) - the debug line's times.
FLOAT PressedAt(Key k);
// Tests: a virtual key, read every frame as a real one is (and whatever window is in front) - presses with a frame's
// timing, as a person's (UsMove's test bot).
void SetVirtual(Key k, BOOL bDown);

}; // namespace

#endif

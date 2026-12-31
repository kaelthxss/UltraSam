/* UltraSam - V1's keys in the UltraSam menu (the owner, 2026-10-21: "the slots' binds in our menu"): the Classics
 * Patch menu's KeyBind gadget (Scripts\CustomOptions\UltraSam.cfg) keeps Sam's own key ids (KID_*, Engine's KeyNames.h)
 * in us_iBind* variables; our keys (Keys.h, the weapons' and the fist's) are Windows virtual-key codes. Each frame the
 * two are kept the same: a bind changed in the menu sets its key, a key set in the console sets its bind. Backspace in
 * the menu (no key) - none. */
#ifndef ULTRASAM_BINDS_H
#define ULTRASAM_BINDS_H

#include "StdH.h"

namespace binds {

// Its variables in the shell (persistent).
void Declare(void);
// Each frame: the binds and the keys made the same.
void Sync(void);

// (tests) Sam's key id for a Windows key code, and back (0: none of his).
INDEX KidOfVk(INDEX iVK);
INDEX VkOfKid(INDEX iKID);
CTString Status(void);

}; // namespace

#endif

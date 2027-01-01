/* UltraSam - the mod updated from its own main menu (D-082; the owner, 2027-01-01: "yes, in the 1.1 to come make it so that one can
 * update right in the game").
 *
 * As the game starts, a thread asks the releases' page on GitHub for latest.txt (Release.h) - nothing of the player's goes with the
 * question, GitHub sees what it sees of anyone opening the page; us_bUpdateCheck 0, the player's own switch, and nothing's asked. A
 * newer version there: a fourth button under QUIT, UPDATE 1.2, with what's new in a panel beside it while it's the one lit. Nothing's
 * loaded, closed or changed until it's pressed. Pressed: the archive is loaded and checked, its setup unpacked into
 * Mods\UltraSam\Update - how far it is stands on the button; pressed again, it stops. The player may go and play meanwhile: then it waits
 * in the main menu for another press. Then the new version's own setup is started (UltraSamSetup.exe --update), the game closed; the
 * setup puts the new version over this one - records, checkpoints and settings stay - and starts the game again.
 * So all that a version out there has to do is load and start the next one's setup: how it's put in is the next one's own business, and
 * its command line (Update.cpp's Go, installer/ultrasam_setup.py's update_args) is the one thing that must never change. */
#ifndef ULTRASAM_UPDATE_H
#define ULTRASAM_UPDATE_H

#include "StdH.h"

namespace update {

extern INDEX us_bUpdateCheck;     // 1: the newest version asked for as the game starts (the player's; saved)

// The plugin's start, the player's settings read: the thread, the question
void Init(void);
// Its end: whatever's under way stopped
void Shutdown(void);
// Every frame, and whether it's the main menu that's up: what was loaded put in
void OnFrame(BOOL bMainMenu);

// The button (MenuStyle.cpp draws it): TRUE - there; its text; how much is done (0..1; below 0 - nothing under way); pressed
BOOL Offered(void);
CTString Button(void);
FLOAT Part(void);
void Press(void);
// Its panel's title and text
CTString Title(void);
CTString Text(void);

CTString Status(void);

}; // namespace

#endif

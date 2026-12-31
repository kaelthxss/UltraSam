/* UltraSam - a level's switches pressed by a punch (the owner, 2026-10-20: "not by USE as in Sam - just a punch at them"):
 * Sam's Switch entities (and the moving brushes that relay one) take a trigger from the player when his punch starts
 * with one under his aim within its reach - as his USE does (Player.es UsePressed: an ETrigger from him); his USE at a
 * switch does nothing then (its action's button taken out); USE at anything else (a message to analyse) as before. */
#ifndef ULTRASAM_SWITCHES_H
#define ULTRASAM_SWITCHES_H

#include "StdH.h"

namespace switches {

extern INDEX us_bPunchSwitches;   // 1: switches by a punch, not by USE

// A target triggered as Sam's SendToTarget(EET_TRIGGER) does: Global.es's ETrigger, penCaused its cause.
void SendTrigger(CEntity *penTarget, CEntity *penCaused);
// A punch just started (Fist.h) from vEyes along vAhead: the switch it reaches (fReach m) triggered - TRUE if one was.
BOOL Punch(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead, FLOAT fReach);
// The player's action as it comes: USE taken out while it'd press a switch.
void OnAction(CEntity *pen, CPlayerAction &pa);
// Something his USE would use now (Player.es UsePressed): a useable switch under his aim within its 2 m (a moving brush's
// relayed one too), or a message to analyse within its own distance.
BOOL UsableAhead(CEntity *pen);
CTString Status(void);

}; // namespace

#endif

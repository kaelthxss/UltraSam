/* UltraSam - the view as it's drawn (the owner, 2026-10-22, the mouse "like in jelly"). Sam draws his eyes with "sharp
 * turning" (Player.es GetLerpedAbsoluteViewPlacement, PSF_SHARPTURNING - RawMouse.h keeps it on): the view the last
 * tick left plus what the mouse turned since the last action was applied (m_aLocalRotation - m_aLastRotation) - each
 * frame as it comes. Our guns took the view the tick left (IWorld::GetViewpoint) - our step comes at a tick's start,
 * before its action: a shot went where the crosshair was up to a tick ago, a turn's worth of a frame or more behind it;
 * the gun in hand, the muzzle flashes and the HUD's sway too. Here: the view as drawn - for a shot from where he is now
 * (the tick's place), for what's drawn by the frame's (between the ticks); its turn the latest either way.
 * us_bAimAsSeen 0: the tick's, as before. */
#ifndef ULTRASAM_AIM_H
#define ULTRASAM_AIM_H

#include "StdH.h"

namespace aim {

extern INDEX us_bAimAsSeen;   // 1: shots and the gun in hand by the view as drawn

// The player's eyes as drawn: bLerped - the place between the ticks (what's drawn); else the tick's (a shot's), the
// turn the latest for both. Sam's own view (his IWorld::GetViewpoint) while his view isn't sharp or this is off.
CPlacement3D Seen(CEntity *penPlayer, BOOL bLerped);
// What the mouse turned since the last action (heading, pitch, 0): the view drawn ahead of the tick's by this much.
ANGLE3D Ahead(CEntity *penPlayer);
CTString Status(void);

}; // namespace

#endif

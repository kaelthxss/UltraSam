/* UltraSam - the rocket launcher's clock (the owner, 2026-10-20: "the blue clock on top, as ULTRAKILL's rocket launcher
 * has it - animated; somewhere in the middle of its body, your choice"). ULTRAKILL's Rocket Launcher Freeze carries a
 * hologram over its body (its HologramDisplay canvas, 128 x 128): a faint ring and a glow, four markers in from its edge,
 * an inner ring filled round from the right, clockwise, by its freeze time left (its timerMeter's fillAmount =
 * rocketFreezeTime / 5), a white dot and an arm turned to where the fill ends (its timerArm: z = lerp(360, 0, that)) - all
 * in the variant's blue but the arm and its dot. Here: that canvas laid on Sam's rocket launcher's body, tilted towards
 * the player, drawn right after his model in its own projection and depth (Viewmodel.cpp). Its pictures: the HUD's
 * (tools/extract_hud.py: Clock_*.tga - ULTRAKILL's sprites, the player's own copy, D-002). */
#ifndef ULTRASAM_CLOCK_H
#define ULTRASAM_CLOCK_H

#include "StdH.h"

namespace rclock {

extern INDEX us_bRocketClock;   // 1: the clock on the rocket launcher
extern FLOAT us_fClockSize;     // m across (its 128 canvas units)
extern FLOAT us_fClockTilt;     // degrees: up from lying flat, towards the player
extern FLOAT us_fClockX, us_fClockZ;   // m: where on the gun (its model's axes: x right, -z ahead)
extern FLOAT us_fClockY;               // m: its middle over the body's top there

// Right after Sam's gun is drawn (its model view over): the clock on it - aprWeapon the gun's projection, plWeapon its
// placement (absolute), pmo its model (the clock follows its animated vertices), fFill its freeze left 0..1.
void Draw(CAnyProjection3D &aprWeapon, CDrawPort *pdp, const CPlacement3D &plWeapon, CModelObject *pmo, FLOAT fFill);
ULONG Drawn(void);
void Reset(void);   // a world's load: its anchor found again at the launcher's next raise

}; // namespace

#endif

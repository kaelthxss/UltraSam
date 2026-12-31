/* UltraSam - ULTRAKILL's flashes of light (its Point Lights on V1's effects: a beam's hit, its muzzle, the Piercer's
 * charge, a coin's flash) as Sam's own dynamic lights: a Light entity (Classes\Light.ecl - point, Dynamic) put there,
 * its colour and fall-off set every frame as ULTRAKILL's light fades - its range shrinking (ScaleNFade on a light), or its
 * intensity going down (RevolverBeam's muzzle light) - then gone. Sam's dynamic lights light the walls and the models
 * (his rockets' lights); our own drawn things take it from the picture (D-025).
 *
 * Unity's light at an intensity over 1 saturates near it: here its colour full while the intensity is 2 or more, less
 * below; its range (u) its fall-off, the hot spot a third of it.
 *
 * Each one's entity named ours: a save made while one's on keeps it, and its load brings it back with nobody keeping it
 * - a light left on for good (a checkpoint's banner light stands for minutes); after a world's load those are put out. */
#ifndef ULTRASAM_LIGHTS_H
#define ULTRASAM_LIGHTS_H

#include "StdH.h"

namespace lights {

extern INDEX us_bLights;   // 1: ULTRAKILL's flashes of light
extern INDEX us_bLightsCut;   // 1: none on the far texels of coarse shadow maps (the engine lights those fully by mistake)

enum Fade { F_NONE = 0, F_RANGE = 1, F_INTENSITY = 2 };

// A flash at vAt (m): ULTRAKILL's colour (0..1), range (u), intensity; how it fades (by so much a second) and lives at
// most fLife s. Its handle (0: none).
INDEX Flash(const FLOAT3D &vAt, FLOAT r, FLOAT g, FLOAT b, FLOAT fRange, FLOAT fIntensity, INDEX iFade, FLOAT fFade,
  FLOAT fLife);
// Moved along (one riding something - the Piercer's charge at the muzzle); kept on (its life from now again).
void Move(INDEX iHandle, const FLOAT3D &vAt);
// Its range (u) from now: one that grows with something (the Piercer's charge - its light's range set by it each frame).
void SetRange(INDEX iHandle, FLOAT fRange);
void Kill(INDEX iHandle);
// Still on (not faded, killed, nor put out as the oldest of 16).
BOOL Alive(INDEX iHandle);
// Every frame: the fades; gone ones removed.
void OnFrame(void);
// A new world: none (they went with the old one) - and ours a loaded save brought back put out at the next frame.
void Reset(void);
CTString Status(void);

}; // namespace

#endif

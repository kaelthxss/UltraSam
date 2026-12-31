/* UltraSam - ULTRAKILL's revolver beams seen: a ribbon from the gun to what the shot hit, white at the gun, coloured
 * at the end, added over the picture, thinning away (the prefabs Revolver Beam / Revolver Beam Super: their
 * LineRenderers' width 0.25 / 0.5 and colour gradients; RevolverBeam's code: the width -1.5 a second - D-024, its
 * numbers). Drawn right after Sam's world, before the gun (Viewmodel.cpp): both ends projected by Sam's own view, the
 * ribbon on the screen (its width shrinking with the distance). */
#ifndef ULTRASAM_BEAMS_H
#define ULTRASAM_BEAMS_H

#include "StdH.h"

namespace beams {

extern INDEX us_bBeams;   // 1: the beams drawn
extern FLOAT us_fBeamThin; // width lost a second (RevolverBeam's code: 1.5; tests slow it to see one)

// The beams' kinds (bSuper below): the revolver's, the Piercer's charged one (TRUE), the Sharpshooter's.
// ...and the railcannon's: the Electric's (BEAM_RAIL), the Malicious' (BEAM_MALICE) - 1 u wide, no muzzle flash.
enum { BEAM_PLAIN = 0, BEAM_SUPER = 1, BEAM_SHARP = 2, BEAM_RAIL = 3, BEAM_MALICE = 4 };
// A beam from the gun of the player (his eyes, the view's direction) to vEnd; bSuper: the Piercer's charged one.
void Fire(CEntity *penPlayer, const FLOAT3D &vEnd, BOOL bSuper);
// A beam between two points (a shot going on from a coin): no muzzle flash.
// Where the revolver's beams start: its ShootPoint before the eyes.
FLOAT3D Muzzle(CEntity *pen);
void FireFrom(const FLOAT3D &vStart, const FLOAT3D &vEnd, BOOL bSuper);
// A muzzle flash alone at a point (the nailgun's, the beams'): a sprite of the gun's file (its texture's name) fSize u
// across, shrinking and fading by fRate a second (its SpriteController's), at this alpha; bDouble: a second star in it,
// turned 45 degrees, 0.75 of it (the alternative revolvers').
void Flash(const FLOAT3D &vAt, const char *strTexture, FLOAT fSize, FLOAT fRate, FLOAT fAlpha, BOOL bDouble = FALSE,
  BOOL bAdded = FALSE);
// Inside the viewmodel's GL pass, before the gun: the beams alive now, through this view (drawport w, h).
void Draw(CAnyProjection3D &apr, int w, int h);
void Reset(void);
ULONG Count(void);
ULONG Drawn(void);

}; // namespace

#endif

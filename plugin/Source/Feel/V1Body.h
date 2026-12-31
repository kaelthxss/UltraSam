/* UltraSam - V1 whole in Sam's body's place (the owner, 2026-11-03: "V1 in the third person - above all, no Sam to be
 * seen; at death too").
 *
 * Sam's body - his player's model, his gun in its hand - is never drawn: ENF_HIDDEN set on the player only while the
 * game's frame is drawn (OnPreDraw to OnPostDraw: Sam's renderer leaves a hidden model out; his rays, physics and enemies'
 * sight never see the flag). V1 is drawn where he stands in every view but his own eyes' - the cinematics' cameras, the
 * levels' ends, the games' endings, the death view, the third-person view - and only where Sam would have been drawn (his
 * model shown: not blown up, not hidden by his own scripts). The body: ULTRAKILL's own third-person V1 (4-S Clash of the
 * Brandicoot's PlatformerController: tools/convert_v1body.py - Mods\UltraSam\Models\V1Body.usvb from the player's copy,
 * D-002), skinned by 4 bones a vertex, lit by Sam's picture around it (D-025) and a light from above, its wings' glow added.
 * Its clip by what he does (each tick): Idle, Running (as fast as he moves), Jump - Falling - Landing, our Dash, Sliding,
 * SlamStart - SlamEnd; dead - V2's KnockedDown (the same rig); standing in the game's ending - its VictoryDance (the owner:
 * "the dance is funny, let's do it"). A clip to the next faded over 0.15 s. Without the file Sam's still hidden (his
 * "above all"), nothing drawn. OpenGL only (VmDraw.h). */
#ifndef ULTRASAM_V1BODY_H
#define ULTRASAM_V1BODY_H

#include "StdH.h"

namespace v1body {

extern INDEX us_bV1Body;      // 1: V1 in Sam's body's place, Sam's never drawn; 0: Sam's own (persistent)
extern FLOAT us_fV1Height;    // m: V1's height, his feet to the top of his head
extern FLOAT us_fV1RunSpeed;  // m/s: his run's clip played at its own pace at this speed [check by eye]
// Tests (our look at him): >0 - V1 also drawn 4.5 m ahead of the player's eyes facing him, turned us_fV1Turn degrees about
// up, tilted us_fV1Pitch about his side (from above, from below); his clip us_iV1Clip (0 Idle .. 11 KnockedDown; -1 the
// game's) at us_fV1Time s (-1: playing)
extern INDEX us_iV1Debug;
extern INDEX us_iV1Clip;
extern FLOAT us_fV1Time;
extern FLOAT us_fV1Turn;
extern FLOAT us_fV1Pitch;

// The game's frame begins / ends (Classics Patch's OnPreDraw / OnPostDraw): Sam's body hidden for it / shown again.
void OnPreDraw(void);
void OnPostDraw(void);
// Every tick: what the player does - his clip's choice (and the body never left hidden past a frame).
void OnStep(CEntity *penPlayer);
// Right after Sam's world is drawn from a view: V1 where he stands, if it's not his own eyes' view.
void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp);
// The file read ahead (a world's load: the first cinematic's frame doesn't wait for it).
void Preload(void);
CTString Status(void);

}; // namespace

#endif

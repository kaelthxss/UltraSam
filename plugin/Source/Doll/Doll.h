/* UltraSam - the M2.0 spike of D-022, "the doll": how the arsenal's things in the world (coins, nails, rockets, cores,
 * magnets, saws...) are to be made. One doll on a stub:
 *   - the body: an invisible Sam entity (ModelHolder2 with the editor's collision box, colliding, its colour masked
 *     out) - what rays (CCastRay) hit and what the world keeps;
 *   - the picture: a Sam model (the grenade, for now) the plugin draws itself where the body is, right after Sam's
 *     world in the same view (OnRenderView), so Sam's depth buffer hides it behind his walls;
 *   - the movement: ours (gravity, bounces off walls and floors by rays), not Sam's physics;
 *   - the light: a Light entity of Sam's, dynamic, following the body - its light on the walls around.
 * Console: us_DollSpawn("speed up") throws one ahead, us_DollPlace("x y z") puts one still there, us_DollShoot() casts
 * the player's view ray and says whether it hits the body, us_DollRemove(). */
#ifndef ULTRASAM_DOLL_H
#define ULTRASAM_DOLL_H

#include "StdH.h"

namespace doll {

extern INDEX us_bDollLight;    // 1: the doll has its light
extern INDEX us_bDollPicture;  // 1: its picture drawn (0: the body alone)
extern INDEX us_iDollDebug;    // debugging: 1 - its picture drawn with no depth test
extern FLOAT us_fDollNear;     // debugging: >0 - its view's near clip distance (m) instead of the one the world came in
extern FLOAT us_fDollBounce;   // of the speed into a wall or floor kept off it [check: per arsenal thing]

void Spawn(CEntity *penPlayer, const char *strArgs);
void Place(CEntity *penPlayer, const char *strArgs);
void Shoot(CEntity *penPlayer);
void Remove(void);
// Every tick: the movement, the body and the light put where it is.
void OnStep(void);
// Right after Sam's world is drawn from a view: the picture, depth tested.
void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp);
// A world loaded or the game stopped: the entities are gone with it.
void Reset(void);
CTString Status(void);

}; // namespace

#endif

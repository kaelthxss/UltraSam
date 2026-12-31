/* UltraSam - ULTRAKILL's drop down its red tube at a level's start, as a picture over the screen (the owner, 2026-11-26:
 * "I don't need a real tube in the world - put a flight down the tube on the screen, then it goes up"). Nothing of it
 * in Sam's world: its walls are drawn about the eyes, over everything (the first room's slice of depth, FirstRoom.h),
 * and only the frame's picture says V1 falls - he stands at the level's start all along.
 *
 * ULTRAKILL's numbers (its first room's pit, its prefab - D-024): a shaft 10 x 10 u inside, its walls the red truss of
 * finalframeTB (5 u across, 10 u up a repeat - the first room's own texture, tools/convert_firstroom.py), three lamps
 * up its middle 30 u apart from 29.7 u over its mouth (point lights, colour 1, 0.522, 0.278, intensity 5, range 10) and
 * V1's own light (white, 0.5, range 15 - his gun's: its walls black between the lamps); a lid 11.2 u over where he
 * starts. He falls at 100 u/s from the start (its StatsManager.Start throws him down so, a level begun) - 1 s to its
 * mouth; its wind (Whoosh) 100/120 high and 100/240 loud (not activated yet). Out of its mouth: its Player Fall Activator
 * - V1 activated: a camera shake of 1, its Landing at pitch 0.5, volume 0.25, the gun drawn, the HUD's pieces on one by
 * one 0.2 s apart (PlayerActivatorRelay), each with its own sound, its health and stamina bars filling from none (Hud.h
 * Boot); 7 u on he lands - a hard landing (its LandingImpact: LandingHeavy, dust, bits of the floor, hard steps) - and the
 * tube goes on up out of sight. Till he's activated: his moves and buttons none (the look free - ULTRAKILL locks its
 * camera too, Sam's action can't be held without the view jumping after), the gun and the HUD off, the level's music held,
 * its name waiting; till he lands, Sam's centred message (Hatshepsut's "Dayr el-Bahri, Egypt, 1378 B.C.") and his quote
 * (its "Ready for battle!") held - shown and said as he lands (the owner, 2026-11-26). */
#ifndef ULTRASAM_TUBEFALL_H
#define ULTRASAM_TUBEFALL_H

#include "StdH.h"

namespace tubefall {

extern INDEX us_iTubeFall;   // 0 none; 1 at the campaigns' first levels: Hatshepsut (the owner's), Sierra de Chiapas; 2 every level's
extern INDEX us_bStartPut;   // 1: a level of LevelStarts.txt's second place begun - V1 put there, not at Sam's own start (Shop.h PutAt)
extern FLOAT us_fTubeTime;   // s down it before its mouth comes (ULTRAKILL's first room: ~1; longer for a long take)

// A world in: a level's own start (its .wld, not a save) of us_iTubeFall's - armed: the gun and the HUD off, the music held.
void Reset(CWorld *pwo, const CTFileName &fnmWorld);
// Every tick: the player in the level (its intro and walk-in over) - put at its own place, if it has one; armed - the fall; its mouth passed - V1
// activated; 7 u on - his landing; the tube out of sight - done.
void OnStep(CEntity *penPlayer);
// After Sam's world and our effects in it, before the gun: the tube over all of it.
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// V1 not activated yet (armed, or falling to its mouth): the level's name waits.
BOOL Holding(void);
// Tests and takes: the fall from here, now.
void StartHere(CEntity *penPlayer);
CTString Status(void);

}; // namespace

#endif

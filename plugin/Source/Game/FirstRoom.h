/* UltraSam - ULTRAKILL's first room at a level's start (the owner, 2026-10-21: "a tube V1 falls from at a mission's start
 * in Hatshepsut; doors; the music as soon as they start to open; for Sam and his monsters it doesn't exist - for the
 * vibe"). Its model: tools/convert_firstroom.py -> Mods\UltraSam\Models\FirstRoom (the pit, the room, the hallway, the
 * final door's two halves); which levels and where: Mods\UltraSam\FirstRooms.txt (plugin\FirstRooms.txt).
 *
 * Stood with its final door at the spot the level starts the player at, its way out the way he looks there; drawn by us,
 * lit by Sam's picture (D-025). A level begun there: V1 put at the top of its pit, falling (ULTRAKILL: 100 u/s); the
 * level's music held. Its walls keep the player in (its triangles: the sides and the ceilings; the floor is Sam's ground
 * there - not below the room's own). In front of the final door (its FinalDoorOpener's trigger): the door's sound, a
 * second later its halves slide open (Door: openPos at its speed) and the music starts (OnLevelStart.StartLevel). From
 * inside it's drawn over Sam's world (his columns don't come through its walls); his world shows through its door. Its
 * shop stands where ULTRAKILL's does (Shop.h). A save loaded elsewhere in the level: the room stands open, no fall. */
#ifndef ULTRASAM_FIRSTROOM_H
#define ULTRASAM_FIRSTROOM_H

#include "StdH.h"

namespace firstroom {

extern INDEX us_bFirstRoomOn;   // 1: the first rooms of FirstRooms.txt's levels

// Every tick (the player's): stood, the fall, the walls, the door.
void OnStep(CEntity *penPlayer);
// Before the shop and our other drawing: the room.
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// A world in: its level looked up (the music held if it's one of them).
void Reset(const CTString &strLevel);
// The player's eyes inside it now: drawn over Sam's world (the shop too, in the same slice of depth).
BOOL Inside(void);
// On, and this world one of its levels (after its Reset): its own pit's fall at the start - the tube's (TubeFall.h) none.
BOOL Here(void);
// The depth slice it's drawn in from inside (DrawWorld's range).
const float *InsideRange(void);
// Tests: a room stood here (the player's feet, his heading) and the start played: the fall, the door.
void StartHere(CEntity *penPlayer);
// Tests: the player put at a point of the room's own ("x y z [heading]": its units, its axes; the heading from its way out).
void GoLocal(CEntity *penPlayer, const char *strArgs);
CTString Status(void);

}; // namespace

#endif

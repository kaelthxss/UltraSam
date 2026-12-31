/* UltraSam - the empty-space grid: a ray of ours with nothing it could meet anywhere near it isn't cast at all
 * (docs/PERF.md item 18).
 *
 * A ray the engine casts from an entity tests every polygon of every brush registered in the sectors it starts in - in
 * a level's huge outdoor sector (Teotihuacan's plazas and sky) that is most of the level, for each short ray. Our
 * movement casts 8 a tick on the ground, 14 in the air: 0.03 ms a tick on the ground, 0.75 in the air on our PC - and
 * 7-30 ms on a tester's laptop, whose caches don't hold the level (his guard v3, 27.11: 25-60 fps the moment he is 20 m
 * up, and on the open plazas). Coins in the air the same.
 *
 * The grid is made once a level, at its first ray. Its box: where the level's polygons are thick (far scenery - a sky's
 * box kilometres out - left out of it; a ray reaching out of it is cast as ever). Cut into cells (2 m or more a side, 32 M
 * at most), each listing the polygons some ray of ours could meet that pass through it (by their box and plane, both with
 * a margin far over their floats' error). A ray is looked at along its length, as far as a meeting counts (its hit
 * distance): each polygon of the cells it passes is one it could meet only if the ray starts on its front (the engine
 * meets none from behind), reaches within the margin of its plane, and there is within its box. None such: the engine
 * would have met nothing - the ray left out, its "met nothing" filled in as the engine leaves it (checked against the
 * engine's own: us_iRayGridCheck). Brushes that move (doors, lifts - movable, or set on something that is) aren't in the
 * grid: each looked at where it is now, by its box.
 *
 * Only rays that meet brushes alone (models not tested: TT_NONE) - their polygons are all the grid knows. From an
 * entity: physical, or not asking for portals - left out if nothing is near, else cast as ever. A world with a terrain:
 * all cast as ever. Anything else - cast as ever.
 *
 * A ray from none (no fields asked; portals may be): the engine's whole-world test - every polygon of every brush of the
 * level, on each ray, however short. The shop's stand looked for round a level's start is some 500 such rays, nearly all
 * at walls: 52 ms on our PC at Teotihuacan, 1.77 s on the tester's laptop (his guard v3, 27.11). Near something, such a
 * ray is tested the engine's own way on what could meet it alone: the brushes that stay - each sector's near polygons,
 * by the engine's own TestBrushSector (its polygon array narrowed to them for the call), in its order; the moving brushes
 * near it whole; a brush with an empty mip as the engine meets it (TestModel) - all in the order of the world's entities
 * now (one removed puts the last in its place: looked for by pointer, again when it has moved). What it skips can't meet
 * the ray: the same met, as far, at the same point to the bit (us_iRayGridCheck casts it all the same and compares; D-066).
 * The hit point - such a ray's and a left-out one's - is the engine's own: its Cast on the world with no entities for the
 * call (its x87 arithmetic in the FPU's mode of the moment; ours, in SSE, came out a last digit off now and then for rays
 * cast from the console). us_bRayGridNear 0: such rays cast as ever (left out only if nothing is near). */
#ifndef ULTRASAM_RAYGRID_H
#define ULTRASAM_RAYGRID_H

namespace raygrid {

// 0: every ray cast, as before (the player's switch)
extern INDEX us_bRayGrid;
// (dev) the rays it would leave out cast all the same: any that met something counted and logged - must be none; those
// from none it tests on what's near them alone cast all the same too: any not as the engine's counted and logged
extern INDEX us_iRayGridCheck;
// (dev) 0: a ray from none near something cast as ever
extern INDEX us_bRayGridNear;

// The ray cast in the world - or left out with nothing it could meet near it (its "met nothing": no entity, no polygon,
// the hit distance it came with, the hit point that far along it - as the engine's own CastRay leaves such a ray)
void Cast(CWorld *pwo, CCastRay &cr);
// A new world (OnWorldLoad): the grid made again at its first ray; the old one's brushes forgotten, never touched again
void Reset(void);
// (dev) ct rays from none round the player - half from a polygon near him to another (along walls, into corners), half
// anywhere within 60 m, any way; a third asking for portals - each tested by the grid and cast by the engine all the same
void TestNear(CEntity *pen, INDEX ct);
CTString Status(void);

}; // namespace

#endif

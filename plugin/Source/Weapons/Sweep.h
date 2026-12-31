/* UltraSam - a moving sphere's sweep through Sam's world: the shotgun's cores and pellets, the rockets.
 *
 * The engine's ray with a test radius (CCastRay's cr_fTestR) misses a wall it starts within that radius of: a projectile
 * whose last step ended that near one went through it, and on through the floor behind (the owner, 2026-10-20: cores and
 * rockets through walls in Sand Canyon's underground; reproduced on the Tomb of Ramses' sealed door). So the world (its
 * brushes, its doors - "solid" render types) by the centre's thin line run on fR further, and models (enemies, their
 * corpses, items) by the thick ray as before; the nearer of the two. And the world's ray has no origin entity: the engine
 * looks for what a ray meets from its origin's sectors - the player's room - and a core already past its door (another
 * sector) met nothing there (found 2026-10-20: all of them hit it once the ray had none). With none, though, the engine
 * looks at each of the level's entities - 190 us a ray on the Ziggurat (3384 of them), from the player's sectors 6 us:
 * 40 sweeps a tick under the shotgun and its two Dual Wield copies made the tick 12 ms (2026-10-27). So a ray that
 * starts in one of the player's sectors goes from them (CastFrom: the player its origin - passed through, as these
 * sweeps pass him anyway); one that doesn't, from the sector holding its start, by an entity there no ray meets (a
 * marker, a light); none found - from none, as before. */
#ifndef ULTRASAM_SWEEP_H
#define ULTRASAM_SWEEP_H
#include "StdH.h"
#include "Perf.h"
#include "RayGrid.h"

namespace sweep {

struct Hit {
  CEntity *pen;            // what it met (NULL: nothing on the way)
  FLOAT3D vHit;            // where: on the world's surface, or the ray's point on a model's box
  FLOAT fDist;             // m along the way its centre went to meet it (the world: the surface less fR)
  CBrushPolygon *pbpo;     // the world's polygon met (NULL a model)
  BOOL bWorld;
};

// A ray's origin for one from v: the player, when v is in one of his sectors; else an entity of the sector holding v that
// no ray meets; else NULL - the level's every entity looked at (Sweep.cpp). Given pbInNone: v in no sector of the world
// at all (in a wall, under a floor) - *pbInNone TRUE, the caller to leave its ray out (counted apart)
CEntity *CastFrom(const FLOAT3D &v, BOOL *pbInNone = NULL);
// The point in the sector (its box, then its BSP tree - the engine's TestSphere for a point, which it doesn't export;
// both in the world's space)
BOOL InSector(CBrushSector *pbsc, const FLOAT3D &v);
// The point in any sector of the world's zoning brushes (FALSE: in a wall, under a floor, out of the map)
BOOL InWorld(CWorld *pwo, const FLOAT3D &v);
// How far the world goes (m): its zoning sectors' boxes' box's diagonal - a ray from in it (ULTRAKILL's infinite ones:
// a punched coin's on along the view) meets nothing of its sectors past that (0: no world)
FLOAT WorldSpan(CWorld *pwo);
// A ray's origin from v0 to v1 (CastFrom's for v0) - or bOut: both its ends out of the world (over the map, past its edge,
// in a wall), nothing to meet between them: its ray left out. From none it would look at each of the level's entities -
// rockets flown off into Teotihuacan's sky, 8 such rays each a tick for their 30 s, made the tester's tick 42 ms and his
// game 5 fps (27.11, his guard; PERF.md item 17)
CEntity *CastFromTo(const FLOAT3D &v0, const FLOAT3D &v1, BOOL &bOut);
extern INDEX us_bRaysFromSectors;   // 0: no origin for any of them, as before
extern INDEX us_iSweepDebug;        // the next this many left with no origin logged
CTString Status(void);
void Reset(void);   // a new world's

inline BOOL IsWorld(CEntity *pen) {
  return pen != NULL && (pen->GetRenderType() == CEntity::RT_BRUSH || pen->GetRenderType() == CEntity::RT_FIELDBRUSH ||
    pen->GetRenderType() == CEntity::RT_TERRAIN);
};

// The engine's rays meet the models drawn as models, an editor model never in a game (WorldRayCasting.cpp: RT_EDITORMODEL
// only with the editor's models shown). Sam's Air Elemental stays one all its life - its body a collision box Sam's
// projectiles meet and none of our rays did (the owner, 2026-11-03, the Pit's boss: "our rockets literally go through him,
// and all I shoot"; only the blasts' range reached him). So after the engine's, a ray of ours meets the fight's boss
// (music::Boss - Sam's MusicHolder holds him) when he's such a body (UsBody, not drawn as a model): by his collision
// spheres, as the engine's TestModelCollisionBox meets a model's - nearer than what the engine's ray met.
extern INDEX us_bUnseenBodies;   // 0: as before - such a boss met by none of our rays
void AlsoUnseen(CCastRay &cr);
// Our rays that meet models: the engine's, then that body.
inline void Cast(CWorld *pwo, CCastRay &cr) {
  pwo->CastRay(cr);
  AlsoUnseen(cr);
};

// A sphere of fR (m) moved from vFrom to vTo, penOrigin (the one it's from, or the last thing it went through) left out.
inline Hit Sphere(CEntity *penOrigin, const FLOAT3D &vFrom, const FLOAT3D &vTo, FLOAT fR) {
  Hit h;
  h.pen = NULL;
  h.vHit = vTo;
  h.pbpo = NULL;
  h.bWorld = FALSE;
  FLOAT3D vDir = vTo - vFrom;
  const FLOAT fLen = vDir.Length();
  h.fDist = fLen;
  if (fLen < 1e-6f) return h;
  vDir /= fLen;
  CWorld *pwo = penOrigin->GetWorld();
  // the world: the thin line, fR further - none at all, and no models either, with both its ends out of the world
  BOOL bOut = FALSE;
  CEntity *penW = CastFromTo(vFrom, vTo + vDir * fR, bOut);
  if (bOut) return h;
  CCastRay crW(penW, vFrom, vTo + vDir * fR);
  crW.cr_ttHitModels = CCastRay::TT_NONE;
  crW.cr_bHitTranslucentPortals = FALSE;
  crW.cr_fTestR = 0.0f;
  { perf::TickScope ts(perf::TS_SWEEP_WORLD); raygrid::Cast(pwo, crW); }
  if (crW.cr_penHit != NULL) {
    h.pen = crW.cr_penHit;
    h.vHit = crW.cr_vHit;
    h.fDist = Max(crW.cr_fHitDistance - fR, 0.0f);
    h.pbpo = crW.cr_pbpoBrushPolygon;
    h.bWorld = TRUE;
  }
  // models: the thick ray (a world it meets there left to the thin one) - with no origin too: from its origin's sectors
  // the engine saw no model where a rocket far from the player was (the owner, 2026-10-21: rockets through enemies past
  // 20-30 m, the Ziggurat's field). Its origin met on the way (the player, as it leaves him; the one it went through)
  // stepped over - a few times at most
  FLOAT3D vStart = vFrom;
  FLOAT fDone = 0.0f;
  for (INDEX k = 0; k < 3; k++) {
    CCastRay crM(CastFrom(vStart), vStart, vTo);
    crM.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
    crM.cr_bHitTranslucentPortals = FALSE;
    crM.cr_fTestR = fR;
    { perf::TickScope ts(perf::TS_SWEEP_MODELS); Cast(pwo, crM); }
    if (crM.cr_penHit == NULL || IsWorld(crM.cr_penHit)) break;
    if (crM.cr_penHit == penOrigin) {
      // (on past where the ray leaves its box - not a step into the enemy right before it: the shotgun point-blank)
      FLOATaabbox3D box;
      penOrigin->GetBoundingBox(box);
      // (it leaves at the nearest of the far faces)
      FLOAT fExit = 1e9f;
      for (INDEX a = 1; a <= 3; a++) {
        if (Abs(vDir(a)) < 1e-6f) continue;
        fExit = Min(fExit, ((vDir(a) > 0.0f ? box.Max()(a) : box.Min()(a)) - vStart(a)) / vDir(a));
      }
      const FLOAT fOut = Max(crM.cr_fHitDistance, fExit < 1e8f ? fExit : 0.0f);
      const FLOAT fStep = Min(fOut, crM.cr_fHitDistance + 3.0f) + 0.05f;
      if (fDone + fStep >= fLen) break;
      fDone += fStep;
      vStart = vFrom + vDir * fDone;
      continue;
    }
    if (fDone + crM.cr_fHitDistance < h.fDist) {
      h.pen = crM.cr_penHit;
      h.vHit = crM.cr_vHit;
      h.fDist = fDone + crM.cr_fHitDistance;
      h.pbpo = NULL;
      h.bWorld = FALSE;
    }
    break;
  }
  return h;
};

// Where a shot comes out: fAhead (m) before the eyes - ULTRAKILL's camera's place and 1 u along its forward - or, with something nearer
// than that, the eyes themselves. ULTRAKILL's nail does so for a wall (its Shoot's raycast of the environment), and its nail, saw, ball
// or drop of gasoline put into a body touches him at once: their colliders. A ray of the engine's begun in a body, or behind a wall's
// face, meets nothing of either - point-blank ours went through: every saw at a Boneman 1.6 m off (zapboost's miss, 2026-12-31).
extern INDEX us_bPointBlank;   // 0: always fAhead before the eyes, as before
inline FLOAT3D Muzzle(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vDir, FLOAT fAhead, FLOAT fR) {
  const FLOAT3D vOut = vEyes + vDir * fAhead;
  return us_bPointBlank && Sphere(pen, vEyes, vOut, fR).pen != NULL ? vEyes : vOut;
};

}; // namespace

#endif

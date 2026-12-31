/* UltraSam - the crit point of each of Sam's enemies (ULTRAKILL's heads: its "Head"-tagged colliders take x2 and more).
 * Sam's models have no bones or head colliders: the head is found on the model as it is this frame - its vertices in the
 * world (CModelObject::GetModelVertices), each scored by how far up and how far ahead it is in the enemy's own axes, the
 * class's weights saying which way its head is (up for the upright ones, ahead for the Werebull, the Fish, the Gnaar's
 * eye...). Its centre: the middle of the vertices scoring in the top slice; its radius: how far they spread (0.12 m to
 * 0.6 m). Enemies with no head (the cannons) and anything with no model: the old rule - the box's top. */
#ifndef ULTRASAM_CRIT_H
#define ULTRASAM_CRIT_H

#include "StdH.h"

namespace crit {

extern INDEX us_bShowCrit;   // debugging: each enemy's crit point drawn (a green ring where it is, its radius)

// The crit point of penE (an enemy): its centre and radius (m). FALSE: the box's rule was used.
BOOL Point(CEntity *penE, FLOAT3D &vCentre, FLOAT &fRadius);
// Its head colliders: the nearest enemy whose crit sphere a ray from vFrom along vDir enters before fMax (m) - none of
// those in aulSkip; where it enters (along, and the point). A beam's thickness fBeamR (m): the sphere it sweeps meets the
// head as the line meets a head fBeamR bigger (ULTRAKILL's SphereCast against the "Head" collider - D-074). NULL: none.
CEntity *HeadAlong(CWorld *pwo, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, const ULONG *aulSkip, INDEX ctSkip,
  FLOAT &fAlong, FLOAT3D &vAt, FLOAT fBeamR = 0.0f);
// After the view: the rings, while us_bShowCrit.
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
CTString Status(void);

}; // namespace

#endif

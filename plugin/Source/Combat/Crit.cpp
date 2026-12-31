/* UltraSam - the crit point of each of Sam's enemies. See Crit.h. */
#include "StdH.h"
#include "Crit.h"
#include "GunRules.h"
#include "VmDraw.h"
#include "SBridge.h"
#include <math.h>
#include <string.h>

namespace crit {

INDEX us_bShowCrit = FALSE;

// which way each class's head is: its score up and ahead (its own axes, each 0..1 over the model) less how far aside it
// is (0..1 from its middle line - raised arms, horns, wings), the slice taken; the height band looked in (0..1)
struct Rule { const char *strClass; FLOAT fUp, fAhead, fAside, fSlice, fLo, fHi; };
static const Rule RULES[] = {
  // upright: the top, a little ahead (the face), in the middle
  { "Headman", 1.0f, 0.2f, 0.6f, 0.12f, 0.0f, 1.0f }, { "Boneman", 1.0f, 0.25f, 0.6f, 0.12f, 0.0f, 1.0f },
  { "Grunt", 1.0f, 0.3f, 0.8f, 0.18f, 0.0f, 1.0f }, { "GruntSka", 1.0f, 0.3f, 0.8f, 0.18f, 0.0f, 1.0f },
  { "ChainsawFreak", 1.0f, 0.2f, 0.6f, 0.10f, 0.0f, 1.0f }, { "Guffy", 1.0f, 0.3f, 0.8f, 0.10f, 0.0f, 1.0f },
  { "Demon", 1.0f, 0.5f, 1.2f, 0.12f, 0.0f, 1.0f }, { "Devil", 1.0f, 0.3f, 1.0f, 0.08f, 0.0f, 1.0f },
  { "Elemental", 1.0f, 0.3f, 0.8f, 0.10f, 0.0f, 1.0f }, { "AirElemental", 1.0f, 0.0f, 0.8f, 0.10f, 0.0f, 1.0f },
  { "Beast", 1.0f, 0.5f, 1.2f, 0.12f, 0.0f, 1.0f }, { "Summoner", 1.0f, 0.2f, 0.8f, 0.10f, 0.0f, 1.0f },
  { "Santa", 1.0f, 0.2f, 0.6f, 0.10f, 0.0f, 1.0f }, { "Walker", 1.0f, 0.2f, 0.8f, 0.25f, 0.0f, 1.0f },
  { "BigHead", 1.0f, 0.0f, 0.3f, 0.40f, 0.0f, 1.0f },
  // the harpy: her wings rise over her head - more ahead, in the middle
  { "Woman", 0.6f, 1.0f, 1.0f, 0.12f, 0.0f, 1.0f },
  // the head ahead: the bull's; the scorpion soldier's (its tail curls up behind); the fish's; the marsh hopper
  { "Werebull", 0.6f, 1.0f, 0.4f, 0.12f, 0.0f, 1.0f }, { "Scorpman", 0.7f, 1.0f, 0.6f, 0.08f, 0.0f, 1.0f },
  { "Fish", 0.0f, 1.0f, 0.4f, 0.15f, 0.0f, 1.0f }, { "Gizmo", 0.5f, 1.0f, 0.4f, 0.30f, 0.0f, 1.0f },
  { "ExotechLarva", 0.3f, 1.0f, 0.6f, 0.10f, 0.0f, 1.0f },
  // the Gnaar's eye: ahead, in the middle of its body (its arms reach out lower)
  { "Eyeman", 0.0f, 1.0f, 0.8f, 0.20f, 0.35f, 0.85f },
};
// (no head: the box's rule)
static const char *NO_HEAD[] = { "CannonStatic", "CannonRotating" };

static ULONG _ctModel = 0, _ctBox = 0, _ctDrawn = 0;
static CTString _strLast = "none";

static const char *ClassName(CEntity *pen) {
  return pen->GetClass()->ec_pdecDLLClass->dec_strName;
};

static const Rule *RuleOf(CEntity *pen) {
  const char *str = ClassName(pen);
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(NO_HEAD); i++) if (strcmp(str, NO_HEAD[i]) == 0) return NULL;
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(RULES); i++) if (strcmp(str, RULES[i].strClass) == 0) return &RULES[i];
  static const Rule DEFAULT = { "", 1.0f, 0.2f, 0.6f, 0.12f, 0.0f, 1.0f };
  return &DEFAULT;
};

static void BoxRule(CEntity *penE, FLOAT3D &vCentre, FLOAT &fRadius) {
  FLOATaabbox3D box;
  penE->GetBoundingBox(box);
  gunrules::CritPoint(box, vCentre, fRadius);
  _ctBox++;
};

BOOL Point(CEntity *penE, FLOAT3D &vCentre, FLOAT &fRadius) {
  const Rule *pr = penE != NULL ? RuleOf(penE) : NULL;
  CModelObject *pmo = (penE != NULL && penE->GetRenderType() == CEntity::RT_MODEL) ? penE->GetModelObject() : NULL;
  if (pr == NULL || pmo == NULL || pmo->GetData() == NULL) {
    if (penE != NULL) BoxRule(penE, vCentre, fRadius);
    return FALSE;
  }
  // the model as it is: its vertices in the world
  static CStaticStackArray<FLOAT3D> avVerts;
  avVerts.PopAll();
  FLOATmatrix3D mRot = penE->GetRotationMatrix();
  FLOAT3D vPos = penE->GetPlacement().pl_PositionVector;
  pmo->GetModelVertices(avVerts, mRot, vPos, 0.0f, 0.0f);
  const INDEX ct = avVerts.Count();
  if (ct < 4) {
    BoxRule(penE, vCentre, fRadius);
    return FALSE;
  }
  // its own up, ahead and aside (Sam's models look down -z)
  const FLOAT3D vUp = FLOAT3D(mRot(1, 2), mRot(2, 2), mRot(3, 2));
  const FLOAT3D vAhead = -FLOAT3D(mRot(1, 3), mRot(2, 3), mRot(3, 3));
  const FLOAT3D vAside = FLOAT3D(mRot(1, 1), mRot(2, 1), mRot(3, 1));
  FLOAT fUpMin = 1e9f, fUpMax = -1e9f, fAMin = 1e9f, fAMax = -1e9f, fSMin = 1e9f, fSMax = -1e9f;
  for (INDEX i = 0; i < ct; i++) {
    const FLOAT3D v = avVerts[i] - vPos;
    const FLOAT fU = v % vUp, fA = v % vAhead, fS = v % vAside;
    fUpMin = Min(fUpMin, fU); fUpMax = Max(fUpMax, fU);
    fAMin = Min(fAMin, fA); fAMax = Max(fAMax, fA);
    fSMin = Min(fSMin, fS); fSMax = Max(fSMax, fS);
  }
  const FLOAT fUpSpan = Max(fUpMax - fUpMin, 0.01f), fASpan = Max(fAMax - fAMin, 0.01f);
  const FLOAT fSMid = (fSMin + fSMax) * 0.5f, fSHalf = Max((fSMax - fSMin) * 0.5f, 0.01f);
  // (each vertex's score; out of the band: none)
  static CStaticStackArray<FLOAT> afScore;
  afScore.PopAll();
  FLOAT fBest = -1e9f;
  for (INDEX i = 0; i < ct; i++) {
    const FLOAT3D v = avVerts[i] - vPos;
    const FLOAT fU = ((v % vUp) - fUpMin) / fUpSpan;
    FLOAT &f = afScore.Push();
    if (fU < pr->fLo || fU > pr->fHi) { f = -1e9f; continue; }
    f = pr->fUp * fU + pr->fAhead * ((v % vAhead) - fAMin) / fASpan - pr->fAside * Abs((v % vAside) - fSMid) / fSHalf;
    fBest = Max(fBest, f);
  }
  // the top slice: its middle, its spread
  const FLOAT fFrom = fBest - pr->fSlice * (pr->fUp + pr->fAhead);
  FLOAT3D vSum(0, 0, 0);
  INDEX ctIn = 0;
  for (INDEX i = 0; i < ct; i++) {
    if (afScore[i] < fFrom) continue;
    vSum += avVerts[i];
    ctIn++;
  }
  if (ctIn == 0) {
    BoxRule(penE, vCentre, fRadius);
    return FALSE;
  }
  vCentre = vSum / (FLOAT)ctIn;
  FLOAT fSq = 0.0f;
  for (INDEX i = 0; i < ct; i++) {
    if (afScore[i] >= fFrom) fSq += (avVerts[i] - vCentre) % (avVerts[i] - vCentre);
  }
  fRadius = Clamp(sqrtf(fSq / (FLOAT)ctIn) * 1.3f, 0.12f, 0.6f);
  _ctModel++;
  _strLast.PrintF("%s: %d of %d vertices, %.2f m", ClassName(penE), ctIn, ct, fRadius);
  return TRUE;
};

CEntity *HeadAlong(CWorld *pwo, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, const ULONG *aulSkip, INDEX ctSkip,
  FLOAT &fAlong, FLOAT3D &vAt, FLOAT fBeamR) {
  CEntity *penBest = NULL;
  FLOAT3D vCritBest(0, 0, 0);
  fAlong = fMax;
  if (pwo == NULL) return NULL;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE)) continue;
    BOOL bSkip = FALSE;
    for (INDEX i = 0; i < ctSkip; i++) bSkip |= aulSkip[i] == penE->en_ulID;
    if (bSkip) continue;
    // (near the ray at all: its box's sphere, a metre more)
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    const FLOAT3D vC = box.Center();
    const FLOAT fA = (vC - vFrom) % vDir;
    if (fA < -box.Size().Length() || fA > fMax + box.Size().Length()) continue;
    if ((vC - (vFrom + vDir * fA)).Length() > box.Size().Length() * 0.5f + 1.0f) continue;
    FLOAT3D vCrit;
    FLOAT fR;
    Point(penE, vCrit, fR);
    // (a beam's sphere: the head as much bigger - the 1 m above covers it)
    fR += Max(fBeamR, 0.0f);
    const FLOAT fCa = (vCrit - vFrom) % vDir;
    if (fCa < 0.0f) continue;
    const FLOAT fOff = (vCrit - (vFrom + vDir * fCa)).Length();
    if (fOff > fR) continue;
    const FLOAT fEnter = fCa - sqrtf(Max(fR * fR - fOff * fOff, 0.0f));
    if (fEnter > fAlong) continue;
    fAlong = Max(fEnter, 0.0f);
    penBest = penE;
    vCritBest = vCrit;
  }
  if (penBest == NULL) return NULL;
  vAt = vFrom + vDir * fAlong;
  // (a beam's sphere: where it touches the head itself - its centre then a radius short of it, on the line; ULTRAKILL's
  // hit point is on the collider. Ours was the centre: the blood a quarter metre nearer him, healing him at 6 m)
  if (fBeamR > 0.0f) {
    FLOAT3D vTo = vCritBest - vAt;
    const FLOAT fTo = vTo.Length();
    if (fTo > fBeamR) vAt += vTo * (fBeamR / fTo);
  }
  return penBest;
};

// ---- debugging: a ring at each enemy's crit point, facing the view
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (!us_bShowCrit || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL ||
    !apr.IsPerspective()) return;
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT3D vEye = aprC->pr_ViewerPlacement.pl_PositionVector;
  static const INDEX SIDES = 20;
  float afPos[(SIDES * 2) * 3], afUV[(SIDES * 2) * 2];
  unsigned char aubCol[(SIDES * 2) * 4];
  unsigned int auIdx[SIDES * 6];
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  FOREACHINDYNAMICCONTAINER(wo.wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE)) continue;
    if ((penE->GetPlacement().pl_PositionVector - vEye).Length() > 80.0f) continue;
    FLOAT3D vC;
    FLOAT fR;
    const BOOL bModel = Point(penE, vC, fR);
    FLOAT3D vCv;
    aprC->PreClip(vC, vCv);
    // (a ring of the radius, 15% thick, facing the view: green from the model, yellow from the box)
    for (INDEX i = 0; i < SIDES; i++) {
      const FLOAT a = i * (6.2831853f / SIDES);
      const FLOAT c = cosf(a), s = sinf(a);
      for (INDEX k = 0; k < 2; k++) {
        const FLOAT r = fR * (k == 0 ? 1.0f : 0.85f);
        const INDEX iv = i * 2 + k;
        afPos[iv * 3 + 0] = vCv(1) + c * r; afPos[iv * 3 + 1] = vCv(2) + s * r; afPos[iv * 3 + 2] = vCv(3);
        afUV[iv * 2 + 0] = 0; afUV[iv * 2 + 1] = 0;
        aubCol[iv * 4 + 0] = bModel ? 40 : 255; aubCol[iv * 4 + 1] = 255; aubCol[iv * 4 + 2] = 40; aubCol[iv * 4 + 3] = 255;
      }
      const unsigned int a0 = i * 2, a1 = a0 + 1, b0 = ((i + 1) % SIDES) * 2, b1 = b0 + 1;
      const unsigned int aq[6] = { a0, b0, a1, a1, b0, b1 };
      for (INDEX q = 0; q < 6; q++) auIdx[i * 6 + q] = aq[q];
    }
    // (over everything: a debugging aid)
    vmdraw::Draw(afProj, 0, afPos, afUV, aubCol, SIDES * 2, auIdx, SIDES * 6, 2);
    _ctDrawn++;
  }
  vmdraw::End();
};

CTString Status(void) {
  return CTString(0, "crit points: %u from the models, %u from the boxes, %u rings drawn%s; last: %s", _ctModel, _ctBox,
    _ctDrawn, us_bShowCrit ? " (shown)" : "", _strLast.str_String);
};

}; // namespace

/* UltraSam - the guns on the floor as ULTRAKILL's. See Pickups.h. */
#include "StdH.h"
#include "Perf.h"
#include "Sweep.h"
#include "Pickups.h"
#include "SBridge.h"
#include "Player.h"
#include "Usmd.h"
#include "VmDraw.h"
#include "Particles.h"
#include "Items.h"
#include "Nailgun.h"
#include "Rail.h"
#include "Tga.h"
#include <Engine/Models/ModelData.h>
#include <Engine/Models/Model_internal.h>
#include <vector>

namespace pickups {

INDEX us_bUkPickups = TRUE;
INDEX us_iPickupDebug = 0;
// (as long as Sam's on his items - his colt stretched 4.5 times is ~1 m, his shotguns ~1.6 m: seen side by side)
FLOAT us_fPickupRevolver = 1.0f;
FLOAT us_fPickupShotgun = 1.6f;
// (his tommygun's ~1.3 m, his minigun's ~1.6 m, his laser's ~1.7 m; a skull where his health was - smaller, as ULTRAKILL's
// is held in a hand)
FLOAT us_fPickupNailgun = 1.5f;
FLOAT us_fPickupRail = 1.8f;
FLOAT us_fPickupSkull = 0.6f;
// (Dual Wield's orb: across, m)
FLOAT us_fPickupDual = 1.0f;
// (drawn out to this far, m - farther it's a few pixels; and only where the eye sees it: a ray to it every few frames)
FLOAT us_fPickupFar = 250.0f;
// (their models lying as Sam's guns on his items - barrel level, grip down, side on: set by us_iPickupDebug's shots,
// 2026-10-20 - the revolver's mesh on its side, the shotgun pickup's bind pose tilted)
FLOAT us_fPickupRevH = 0.0f, us_fPickupRevP = 0.0f, us_fPickupRevB = 90.0f;
FLOAT us_fPickupSgH = 0.0f, us_fPickupSgP = 0.0f, us_fPickupSgB = 35.0f;
FLOAT us_fPickupNailB = 0.0f, us_fPickupRailB = 0.0f;
// (the skull's model upright, its face ahead - turned so by convert_pickups.py; the owner, 2026-10-22/23: "the skulls fell
// on their side", "is that where a skull's put, correct?" - a bank of ours had only rolled it onto its other side)
FLOAT us_fPickupSkullH = 0.0f, us_fPickupSkullP = 0.0f, us_fPickupSkullB = 0.0f;

// CWeaponItem (class 802): its m_EwitType (1) - WIT_COLT 1, WIT_SINGLESHOTGUN 2, WIT_DOUBLESHOTGUN 3, WIT_TOMMYGUN 4,
// WIT_MINIGUN 5, WIT_SNIPER 8 (TSE's; TFE's 8 an obsolete one), WIT_LASER 10
static const ULONG WI_TYPE = (802UL << 8) | 1;
static const INDEX ATT_ITEM = 0;   // ITEMHOLDER_ATTACHMENT_ITEM: the gun's model on its holder
enum { GUN_NONE = -1, GUN_REVOLVER = 0, GUN_SHOTGUN, GUN_NAILGUN, GUN_RAIL, GUN_SKULLRED, GUN_SKULLBLUE, GUN_DUAL,
  GUN_COUNT };
static const char *GUN_NAMES[GUN_COUNT] = { "Revolver", "Shotgun", "Nailgun", "Railcannon", "SkullRed", "SkullBlue",
  "DualWield" };
// (Dual Wield's: no model - its orb and its sign, sprites)
static const INDEX GUN_PARTS[GUN_COUNT] = { 1, 3, 1, 1, 1, 1, 0 };
static usmd::Model _amdl[GUN_COUNT][3];

// (all its holder holds hidden under ours: a skull's, Dual Wield's)
static BOOL IsSkull(INDEX iGun) { return iGun == GUN_SKULLRED || iGun == GUN_SKULLBLUE || iGun == GUN_DUAL; };

static FLOAT SizeOf(INDEX iGun) {
  switch (iGun) {
    case GUN_REVOLVER: return us_fPickupRevolver;
    case GUN_SHOTGUN: return us_fPickupShotgun;
    case GUN_NAILGUN: return us_fPickupNailgun;
    case GUN_RAIL: return us_fPickupRail;
  }
  return us_fPickupSkull;
};

// (its model's turn onto Sam's gun's axes on his item - the skull's onto the item's own)
static ANGLE3D TurnOf(INDEX iGun) {
  switch (iGun) {
    case GUN_REVOLVER: return ANGLE3D(us_fPickupRevH, us_fPickupRevP, us_fPickupRevB);
    case GUN_SHOTGUN: return ANGLE3D(us_fPickupSgH, us_fPickupSgP, us_fPickupSgB);
    case GUN_NAILGUN: return ANGLE3D(0.0f, 0.0f, us_fPickupNailB);
    case GUN_RAIL: return ANGLE3D(0.0f, 0.0f, us_fPickupRailB);
  }
  return ANGLE3D(us_fPickupSkullH, us_fPickupSkullP, us_fPickupSkullB);
};

// (an item kept by its ID, never by a CEntityPointer: our Reset comes after a new world's load, when the old world's
// entities are freed - a pointer let go then took a reference off whatever lives there now: the next level's WorldBase,
// deleted, its saves unloadable (the owner's Valley of the Kings crash, 2026-10-20))
struct Item {
  ULONG ulID;
  CEntity *penSeen;      // where it was found (only compared with the world's pointers, never read - Resolve)
  CEntity *pen;          // this frame's (Resolve) - NULL: gone
  INDEX iGun;
  BOOL bHidden;
  particles::LightCache lc;
  BOOL bMiddle;          // vMiddle known
  FLOAT3D vMiddle;       // his gun's middle in its own space (stretched), where ours is put
  BOOL bSeen;            // the eye's line to it clear the last time looked
  INDEX iSeenFrame;      // when (-1000: never - drawn till it is)
  FLOAT3D vSeenFrom;     // the eye then
  Item() : ulID(0), penSeen(NULL), pen(NULL), iGun(-1), bHidden(FALSE), bMiddle(FALSE), vMiddle(0, 0, 0), bSeen(TRUE),
    iSeenFrame(-1000), vSeenFrom(0, 0, 0) {}
};
static std::vector<Item> _aItems;
static CWorld *_pwoKnown = NULL;
static INDEX _iLookedFrame = -1000, _iFrame = 0;
static ULONG _ulNextSeen = 0;   // the world's next entity ID when last looked (a new one made since: looked at at once)
static ULONG _ctDrawn = 0, _ctItems = 0;
// (why nothing's drawn, when it isn't - 02.12's full runs: late in them a spawned item ahead never drawn: the views this
// was called for, those that got past its first checks, and the last one's items left aside for each reason)
static ULONG _ctViews = 0, _ctViewsDrawing = 0;
static INDEX _ctLastAside = 0, _ctLastFar = 0, _ctLastUnplaced = 0, _ctLastUnlit = 0;
static CTString _strNewest = "none";   // (the newest item in the last view: where it is, in the view, on the screen)
static std::vector<ULONG> _aulDrawnNow;   // (the items drawn the last view: their IDs)
static std::vector<ULONG> _aulUnseenNow;  // (and the ones in it left as out of the eye's sight)
// (the eye's lines to the items in view: RAYS a frame at most; an item's looked at again this many frames on - as many as
// the items in view need for all of them to have theirs)
static const INDEX RAYS = 4;
static INDEX _iSeenEvery = 2;

static INDEX GunOf(CEntity *pen) {
  const INDEX iStory = items::StoryKind(pen);
  if (iStory != 0) return iStory == 1 ? GUN_SKULLRED : iStory == 2 ? GUN_SKULLBLUE : GUN_DUAL;
  if (!IsOfClass(pen, "Weapon Item")) return GUN_NONE;
  switch (player::PropIndex(pen, WI_TYPE, 0)) {
    // (the colts: away while all three revolvers are given - Items.h)
    case 1: return items::us_bAllRevolvers ? GUN_NONE : GUN_REVOLVER;
    case 2: case 3: return GUN_SHOTGUN;
    case 4: case 5: return nailgun::us_bNailgun ? GUN_NAILGUN : GUN_NONE;
#if SE1_GAME != SS_TFE
    case 8:
#endif
    case 10: return rail::us_bRail ? GUN_RAIL : GUN_NONE;
  }
  return GUN_NONE;
};

static CModelObject *GunModel(CEntity *pen) {
  CModelObject *pmo = pen->GetModelObject();
  if (pmo == NULL) return NULL;
  CAttachmentModelObject *pamo = pmo->GetAttachmentModel(ATT_ITEM);
  return pamo != NULL ? &pamo->amo_moModelObject : NULL;
};

// (his gun's model and its own attachments - its bullets, its cock, its barrels...: a parent's stretch isn't theirs - each
// shrunk to nothing, or each given back its own: kept by the model object, the first time it's shrunk)
struct Stretched { CModelObject *pmo; FLOAT3D v; };
static std::vector<Stretched> _aStretched;

static void Shrink(CModelObject *pmo, BOOL bShrink) {
  if (pmo == NULL) return;
  if (bShrink) {
    if (pmo->mo_Stretch(1) > 0.001f) {
      BOOL bKnown = FALSE;
      for (size_t i = 0; i < _aStretched.size() && !bKnown; i++) {
        if (_aStretched[i].pmo == pmo) { _aStretched[i].v = pmo->mo_Stretch; bKnown = TRUE; }
      }
      if (!bKnown) { Stretched s = { pmo, pmo->mo_Stretch }; _aStretched.push_back(s); }
    }
    pmo->mo_Stretch = FLOAT3D(0.0001f, 0.0001f, 0.0001f);
  } else {
    for (size_t i = 0; i < _aStretched.size(); i++) if (_aStretched[i].pmo == pmo) pmo->mo_Stretch = _aStretched[i].v;
  }
  FOREACHINLIST(CAttachmentModelObject, amo_lnInMain, pmo->mo_lhAttachments, itamo) {
    Shrink(&itamo->amo_moModelObject, bShrink);
  }
};

// (his model under ours: a gun's - its holder's item; a skull's - all its holder holds, his flare too; the holder itself
// never - its size is its touch's)
static void Hide(CEntity *pen, INDEX iGun, BOOL bHide) {
  if (!IsSkull(iGun)) {
    Shrink(GunModel(pen), bHide);
    return;
  }
  CModelObject *pmo = pen->GetModelObject();
  if (pmo == NULL) return;
  FOREACHINLIST(CAttachmentModelObject, amo_lnInMain, pmo->mo_lhAttachments, itamo) {
    Shrink(&itamo->amo_moModelObject, bHide);
  }
};

static void Show(Item &it, BOOL bOurs) {
  CEntity *pen = it.pen;
  if (pen == NULL) return;
  CModelObject *pmoGun = GunModel(pen);
  if (pmoGun == NULL) return;
  if (bOurs) {
    // (his gun's middle on its holder, the first time - before it's shrunk: ours put there - his models aren't held by
    // their middles, ours are)
    if (!it.bMiddle && pmoGun->mo_Stretch(1) > 0.001f) {
      FLOATaabbox3D box;
      pmoGun->GetAllFramesBBox(box);
      const FLOAT3D vS = pmoGun->mo_Stretch;
      const FLOAT3D vC = box.Center();
      it.vMiddle = FLOAT3D(vC(1) * vS(1), vC(2) * vS(2), vC(3) * vS(3));
      it.bMiddle = TRUE;
      US_LOG(SB_TAG " pickups: his gun's middle %.2f %.2f %.2f (its box %.2f..%.2f high, stretch %.2f)\n", it.vMiddle(1),
        it.vMiddle(2), it.vMiddle(3), box.Min()(2), box.Max()(2), vS(1));
    }
    // (each frame: the item sets its gun's stretch again - its respawn, a weapons-stay game's...)
    Hide(pen, it.iGun, TRUE);
    it.bHidden = TRUE;
  } else if (it.bHidden) {
    Hide(pen, it.iGun, FALSE);
    it.bHidden = FALSE;
  }
};

void Reset(void) {
  // (a new world: the old one's items gone with it - nothing to give back)
  _aItems.clear();
  _aStretched.clear();
  _pwoKnown = NULL;
  _iLookedFrame = -1000;
  _ulNextSeen = 0;
};

// (the world's weapon items of our guns: looked for again every 2 s or so, and the ones made since (ulFrom: their IDs
// from it) as soon as any is - one dropped or spawned later found at once, not seen as Sam's first)
static void LookForItems(CWorld &wo, ULONG ulFrom) {
  if (_pwoKnown != &wo) {
    Reset();
    ulFrom = 0;
  }
  _pwoKnown = &wo;
  if (ulFrom == 0) _iLookedFrame = _iFrame;
  _ulNextSeen = wo.wo_ulNextEntityID;
  FOREACHINDYNAMICCONTAINER(wo.wo_cenEntities, CEntity, iten) {
    CEntity *pen = &*iten;
    if (pen->en_ulID < ulFrom || (pen->GetFlags() & ENF_DELETED)) continue;
    if (!IsOfClass(pen, "Weapon Item") && items::StoryKind(pen) == 0) continue;
    BOOL bKnown = FALSE;
    for (size_t i = 0; i < _aItems.size() && !bKnown; i++) {
      bKnown = _aItems[i].ulID == pen->en_ulID;
      if (bKnown) _aItems[i].penSeen = pen;
    }
    if (bKnown) continue;
    const INDEX iGun = GunOf(pen);
    if (iGun == GUN_NONE) continue;
    Item it;
    it.ulID = pen->en_ulID;
    it.penSeen = pen;
    it.pen = pen;
    it.iGun = iGun;
    it.bHidden = FALSE;
    _aItems.push_back(it);
    const FLOAT3D v = pen->GetPlacement().pl_PositionVector;
    US_LOG(SB_TAG " pickups: a %s item at %.1f %.1f %.1f (%lu)\n", GUN_NAMES[iGun], v(1), v(2), v(3), pen->en_ulID);
  }
  _ctItems = (ULONG)_aItems.size();
};

// (the items' entities this frame - a taken one gone: each one's pointer as it was found looked for among the world's
// pointers (no entity touched - a freed one's memory never read), then its ID checked (another one where a freed one
// was). Its IDs looked for in all the world's entities each frame cost 0.3 ms of every frame, 2026-10-22.)
static void Resolve(CWorld &wo) {
  INDEX ctLeft = 0;
  for (size_t i = 0; i < _aItems.size(); i++) {
    _aItems[i].pen = NULL;
    if (_aItems[i].penSeen != NULL) ctLeft++;
  }
  const INDEX ct = wo.wo_cenEntities.Count();
  for (INDEX e = 0; e < ct && ctLeft > 0; e++) {
    CEntity *pen = wo.wo_cenEntities.Pointer(e);
    for (size_t i = 0; i < _aItems.size(); i++) {
      Item &it = _aItems[i];
      if (it.penSeen != pen || it.pen != NULL) continue;
      ctLeft--;
      if (!(pen->GetFlags() & ENF_DELETED) && pen->en_ulID == it.ulID) it.pen = pen;
      break;
    }
  }
  // (not among them, or another one there now: gone)
  for (size_t i = 0; i < _aItems.size(); i++) if (_aItems[i].pen == NULL) _aItems[i].penSeen = NULL;
};

// (where its holder holds his gun, in the holder's own space, its animation's this frame: as the engine places an
// attachment - three of the holder's vertices (its centre, one ahead, one up) make its axes, its relative placement on
// them; the engine's own GetAttachmentTransformations gives nothing sane outside a model's drawing)
static CStaticStackArray<FLOAT3D> _avHolder;

static BOOL AttachmentPlace(CModelObject *pmo, FLOATmatrix3D &m, FLOAT3D &v) {
  CModelData *pmd = (CModelData *)pmo->GetData();
  if (pmd == NULL || pmd->md_aampAttachedPosition.Count() <= ATT_ITEM) return FALSE;
  const CAttachedModelPosition &amp = pmd->md_aampAttachedPosition[ATT_ITEM];
  _avHolder.PopAll();
  FLOATmatrix3D mOne;
  mOne.Diagonal(1.0f);
  FLOAT3D vZero(0, 0, 0);
  pmo->GetModelVertices(_avHolder, mOne, vZero, 0.0f, 0.0f);
  const INDEX ct = _avHolder.Count();
  if (amp.amp_iCenterVertex >= ct || amp.amp_iFrontVertex >= ct || amp.amp_iUpVertex >= ct) return FALSE;
  const FLOAT3D vC = _avHolder[amp.amp_iCenterVertex];
  FLOAT3D vY = _avHolder[amp.amp_iUpVertex] - vC;
  FLOAT3D vZ = vC - _avHolder[amp.amp_iFrontVertex];
  if (vY.Length() < 1e-6f || vZ.Length() < 1e-6f) return FALSE;
  vY.Normalize();
  vZ.Normalize();
  // (x = y cross z; y again = z cross x - square)
  FLOAT3D vX(vY(2) * vZ(3) - vY(3) * vZ(2), vY(3) * vZ(1) - vY(1) * vZ(3), vY(1) * vZ(2) - vY(2) * vZ(1));
  vX.Normalize();
  vY = FLOAT3D(vZ(2) * vX(3) - vZ(3) * vX(2), vZ(3) * vX(1) - vZ(1) * vX(3), vZ(1) * vX(2) - vZ(2) * vX(1));
  FLOATmatrix3D mAxes;
  mAxes(1, 1) = vX(1); mAxes(1, 2) = vY(1); mAxes(1, 3) = vZ(1);
  mAxes(2, 1) = vX(2); mAxes(2, 2) = vY(2); mAxes(2, 3) = vZ(2);
  mAxes(3, 1) = vX(3); mAxes(3, 2) = vY(3); mAxes(3, 3) = vZ(3);
  FLOATmatrix3D mRel;
  MakeRotationMatrixFast(mRel, amp.amp_plRelativePlacement.pl_OrientationAngle);
  v = vC + amp.amp_plRelativePlacement.pl_PositionVector * mAxes;
  m = mAxes * mRel;
  return TRUE;
};

// (the holder's turn about its own axis alone: its item's ahead, level)
static void Upright(const FLOATmatrix3D &m, FLOATmatrix3D &mUp) {
  const FLOAT3D vAhead = FLOAT3D(0.0f, 0.0f, -1.0f) * m;
  const FLOAT fH = (vAhead(1) * vAhead(1) + vAhead(3) * vAhead(3)) < 1e-6f ? 0.0f
    : atan2f(-vAhead(1), -vAhead(3)) * 180.0f / PI;
  MakeRotationMatrixFast(mUp, ANGLE3D(fH, 0.0f, 0.0f));
};

// (Dual Wield's pickup as ULTRAKILL's: an orb in its colour - its Bonus 3: (1, 0.55, 0), its rim brighter (its fresnel) -
// and its sign in it (dualwieldpowerup, its sprite: convert_pickups.py), both facing the camera; the orb a glow of ours)
static std::vector<UBYTE> _aubSign;
static INDEX _wSign = 0, _hSign = 0;
static BOOL _bSignTried = FALSE;
static unsigned int _uGlow = 0, _uSign = 0;
static ULONG _ulSpriteGen = 0;

static BOOL DualSprites(void) {
  if (!_bSignTried) {
    _bSignTried = TRUE;
    tga::Read(_fnmApplicationPath + "Mods\\UltraSam\\Models\\PickupDualWield_sign.tga", _wSign, _hSign, _aubSign);
  }
  if (_aubSign.empty()) return FALSE;
  if (_uSign == 0 || _ulSpriteGen != vmdraw::Generation()) {
    static UBYTE aubGlow[64 * 64 * 4];
    for (INDEX y = 0; y < 64; y++) {
      for (INDEX x = 0; x < 64; x++) {
        const FLOAT dx = (x + 0.5f) / 32.0f - 1.0f, dy = (y + 0.5f) / 32.0f - 1.0f, r = sqrtf(dx * dx + dy * dy);
        // (its body faint, its rim bright, its edge soft)
        const FLOAT fBody = r < 1.0f ? 0.3f + 0.7f * r * r * r : 0.0f;
        const FLOAT fEdge = Clamp((1.0f - r) * 10.0f, 0.0f, 1.0f);
        UBYTE *pub = &aubGlow[(y * 64 + x) * 4];
        pub[0] = 255; pub[1] = 140; pub[2] = 0; pub[3] = (UBYTE)(255.0f * fBody * fEdge);
      }
    }
    _uGlow = vmdraw::MakeTexture(64, 64, aubGlow, false);
    _uSign = vmdraw::MakeTexture(_wSign, _hSign, &_aubSign[0], true);
    _ulSpriteGen = vmdraw::Generation();
  }
  return TRUE;
};

// (a sprite facing the camera at vView (the view's space), fHalf m each way from it)
static void DrawSprite(const float *afProj, const float *afRange, unsigned int uTex, const FLOAT3D &vView, FLOAT fHalf,
  INDEX iBlend) {
  const float afPos[12] = { vView(1) - fHalf, vView(2) - fHalf, vView(3),  vView(1) + fHalf, vView(2) - fHalf, vView(3),
    vView(1) - fHalf, vView(2) + fHalf, vView(3),  vView(1) + fHalf, vView(2) + fHalf, vView(3) };
  const float afUV[8] = { 0, 1,  1, 1,  0, 0,  1, 0 };
  const UBYTE aub[16] = { 255, 255, 255, 255,  255, 255, 255, 255,  255, 255, 255, 255,  255, 255, 255, 255 };
  const unsigned int auIdx[6] = { 0, 1, 2, 2, 1, 3 };
  vmdraw::DrawWorld(afProj, afRange, uTex, afPos, afUV, aub, 4, auIdx, 6, iBlend);
};

// (a gun drawn: its parts, at vAt turned by mAll, fSize m long, lit by afLight)
static std::vector<float> _afV;
static std::vector<UBYTE> _aubC;

static void DrawGun(CAnyProjection3D &aprC, const float *afProj, const float *afRange, INDEX iGun, const FLOAT3D &vAt,
  const FLOATmatrix3D &mAll, FLOAT fSize, const FLOAT *afLight) {
  for (INDEX p = 0; p < GUN_PARTS[iGun]; p++) {
    usmd::Model &md = _amdl[iGun][p];
    if (!md.bOk) continue;
    const INDEX ctV = (INDEX)md.afPos.size() / 3;
    _afV.resize(ctV * 3);
    _aubC.resize(ctV * 4);
    // (a part with no picture of its own: its material's grey, dark metal)
    const FLOAT fTint = md.strTexture == "" ? 0.35f : 1.0f;
    for (INDEX v = 0; v < ctV; v++) {
      const FLOAT3D vLocal(md.afPos[v * 3], md.afPos[v * 3 + 1], md.afPos[v * 3 + 2]);
      FLOAT3D vView;
      aprC->PreClip(vAt + (vLocal * fSize) * mAll, vView);
      _afV[v * 3] = vView(1);
      _afV[v * 3 + 1] = vView(2);
      _afV[v * 3 + 2] = vView(3);
      for (INDEX k = 0; k < 3; k++) _aubC[v * 4 + k] = (UBYTE)Clamp(afLight[k] * fTint * 255.0f, 0.0f, 255.0f);
      _aubC[v * 4 + 3] = 255;
    }
    vmdraw::DrawWorld(afProj, afRange, usmd::Texture(md), &_afV[0], &md.afUV[0], &_aubC[0], ctV, &md.auIdx[0],
      (int)md.auIdx.size());
  }
};

// The eye's line to an item clear of the world (its brushes and doors; models not): to half a metre over its base, or to a
// metre and a half - one's enough, a gun on a step half hidden still seen. From the sectors the eye is in on through their
// portals (penFrom: Sweep.h's CastFrom), as Sam's enemies look at the player (IsVisible)
static BOOL SeenFrom(CWorld &wo, CEntity *penFrom, const FLOAT3D &vEye, const FLOAT3D &vItem) {
  for (INDEX k = 0; k < 2; k++) {
    CCastRay cr(penFrom, vEye, vItem + FLOAT3D(0.0f, 0.5f + k * 1.0f, 0.0f));
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
    wo.CastRay(cr);
    if (cr.cr_penHit == NULL) return TRUE;
  }
  return FALSE;
};

// (its models read ahead - a world's load, Main's US_OnWorldLoad: the level's first frame read them all then, ~47 ms)
void Preload(void) {
  for (INDEX g = 0; g < GUN_COUNT; g++) {
    for (INDEX p = 0; p < GUN_PARTS[g]; p++) {
      if (_amdl[g][p].bTried) continue;
      CTString strFile;
      strFile.PrintF("Pickup%s_%d.usmd", GUN_NAMES[g], p);
      usmd::Load(_amdl[g][p], strFile.str_String, "pickup");
    }
  }
};

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  _iFrame++;
  _ctViews++;
  if (!us_bUkPickups) {
    if (_pwoKnown != &wo) return;
    Resolve(wo);
    for (size_t i = 0; i < _aItems.size(); i++) Show(_aItems[i], FALSE);
    return;
  }
  if (pdp == NULL || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL || !apr.IsPerspective()) return;
  {
    perf::SubScope ss(perf::SUB_PICKUPS_LOOK);
    if (_pwoKnown != &wo || _iFrame - _iLookedFrame > 240) LookForItems(wo, 0);
    else if (wo.wo_ulNextEntityID != _ulNextSeen) LookForItems(wo, _ulNextSeen);
  }
  if (_aItems.empty()) return;
  _ctViewsDrawing++;
  _ctLastAside = _ctLastFar = _ctLastUnplaced = _ctLastUnlit = 0;
  { perf::SubScope ss(perf::SUB_PICKUPS_RESOLVE); Resolve(wo); }
  Preload();
  // the view as Sam's world was drawn in (its object at the origin), the depth as the world's
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  _aulDrawnNow.clear();
  _aulUnseenNow.clear();
  const FLOAT3D vEye = apr->pr_ViewerPlacement.pl_PositionVector;
  INDEX ctRays = 0, ctInView = 0;
  CEntity *penEye = NULL;   // (the eye's rays' origin: found with the first of them)
  BOOL bEyeKnown = FALSE;
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  ULONG ulNewest = 0;
  for (size_t i = 0; i < _aItems.size(); i++) ulNewest = Max(ulNewest, _aItems[i].ulID);
  for (size_t i = 0; i < _aItems.size(); i++) {
    Item &it = _aItems[i];
    CEntity *pen = it.pen;
    if (it.ulID == ulNewest && pen == NULL) _strNewest.PrintF("%lu: no entity", it.ulID);
    if (pen == NULL) continue;
    // (ours drawn only where his would be: the item there - not taken, not waiting to respawn)
    if (pen->GetRenderType() != CEntity::RT_MODEL) continue;
    CModelObject *pmo = pen->GetModelObject();
    if (pmo == NULL || GunModel(pen) == NULL) continue;
    // (no model of ours - not made from the player's copy: his stays)
    if (it.iGun == GUN_DUAL ? !DualSprites() : !_amdl[it.iGun][0].bOk) {
      Show(it, FALSE);
      continue;
    }
    Show(it, TRUE);
    // (out of the view - behind or aside: none of it seen; its holder's vertices, all of them animated to find three,
    // not worked out - each frame for each item they cost, 2026-10-22)
    const FLOAT3D vItemAt = pen->GetLerpedPlacement().pl_PositionVector;
    FLOAT3D vView;
    aprC->PreClip(vItemAt, vView);
    if (it.ulID == ulNewest) {
      FLOAT3D vS;
      aprC->ProjectCoordinate(vItemAt, vS);
      const FLOAT3D &vPl = pen->GetPlacement().pl_PositionVector;
      const ANGLE3D &aV = apr->pr_ViewerPlacement.pl_OrientationAngle;
      _strNewest.PrintF("%lu at %.1f %.1f %.1f (placed %.1f %.1f %.1f), in the view %.1f %.1f %.1f (frustum %d), on the "
        "screen %.0f %.0f of %dx%d; the eye %.1f %.1f %.1f heading %.0f pitch %.0f", it.ulID, vItemAt(1), vItemAt(2),
        vItemAt(3), vPl(1), vPl(2), vPl(3), vView(1), vView(2), vView(3), aprC->TestSphereToFrustum(vView, 2.0f), vS(1),
        vS(2), (INDEX)pdp->GetWidth(), (INDEX)pdp->GetHeight(), vEye(1), vEye(2), vEye(3), aV(1), aV(2));
    }
    if (aprC->TestSphereToFrustum(vView, 2.0f) < 0) {
      _ctLastAside++;
      continue;
    }
    // (too far - a few pixels: left. Behind the world - none of it seen: left too - all of a level's were drawn each
    // frame, those across the map behind walls as well: 0.8 ms of every frame, 2026-10-27. The eye's lines to the ones in
    // view looked at in turn, RAYS a frame - each one's again once all the others have had theirs; one not looked at
    // lately, or from far from here, drawn till it is: where it's behind a wall the world's depth hides it, as before)
    if ((vItemAt - vEye).Length() > us_fPickupFar) {
      _ctLastFar++;
      continue;
    }
    ctInView++;
    if ((_iFrame - it.iSeenFrame >= _iSeenEvery || (it.vSeenFrom - vEye).Length() >= 4.0f) && ctRays < RAYS) {
      ctRays++;
      perf::SubScope ss(perf::SUB_PICKUPS_RAYS);
      if (!bEyeKnown) {
        penEye = sweep::CastFrom(vEye);
        bEyeKnown = TRUE;
      }
      // (the eye in no sector it knows - out of the map: seen; a look from none goes through every entity of the level)
      it.bSeen = penEye == NULL || SeenFrom(wo, penEye, vEye, vItemAt);
      it.iSeenFrame = _iFrame;
      it.vSeenFrom = vEye;
    }
    if (!it.bSeen && _iFrame - it.iSeenFrame <= 2 * _iSeenEvery && (it.vSeenFrom - vEye).Length() < 4.0f) {
      _aulUnseenNow.push_back(it.ulID);
      continue;
    }
    // its place: his gun's on its holder (turning and bobbing as his), in the world
    FLOATmatrix3D mAtt;
    FLOAT3D vAtt;
    BOOL bPlaced;
    { perf::SubScope ss(perf::SUB_PICKUPS_HOLDER); bPlaced = AttachmentPlace(pmo, mAtt, vAtt); }
    if (!bPlaced) {
      _ctLastUnplaced++;
      continue;
    }
    const CPlacement3D plItem = pen->GetLerpedPlacement();
    FLOATmatrix3D mItem;
    MakeRotationMatrixFast(mItem, plItem.pl_OrientationAngle);
    // (its middle on the holder's axis, at his gun's middle's height: his turning about the axis, ours about its own
    // middle - his middle's off the axis, and ours, put there, went round it: the owner's "orbit", 2026-10-22)
    const FLOAT3D vOnHolder = vAtt + it.vMiddle * mAtt;
    const FLOAT3D vAt = plItem.pl_PositionVector + FLOAT3D(0.0f, vOnHolder(2), 0.0f) * mItem;
    // its turn: its model's onto his gun's axes, then his gun's, then the item's - a skull upright, turned as his gun is
    // about the holder's axis
    FLOATmatrix3D mBase;
    MakeRotationMatrixFast(mBase, TurnOf(it.iGun));
    FLOATmatrix3D mHeld = mAtt;
    if (IsSkull(it.iGun)) Upright(mAtt, mHeld);
    const FLOATmatrix3D mAll = mItem * mHeld * mBase;
    const FLOAT fSize = SizeOf(it.iGun);
    // (Dual Wield's: its orb and its sign - glowing, not lit)
    if (it.iGun == GUN_DUAL) {
      FLOAT3D vView;
      aprC->PreClip(vAt, vView);
      DrawSprite(afProj, afRange, _uGlow, vView, us_fPickupDual * 0.5f, 1);
      DrawSprite(afProj, afRange, _uSign, vView + FLOAT3D(0.0f, 0.0f, 0.05f), us_fPickupDual * 0.3f, 2);
      _ctDrawn++;
      _aulDrawnNow.push_back(it.ulID);
      continue;
    }
    // its light: Sam's picture around it (D-025)
    FLOAT afLight[3] = { 1, 1, 1 };
    BOOL bLit;
    { perf::SubScope ss(perf::SUB_PICKUPS_LIGHT); bLit = particles::CachedLight(pdp, aprC, vAt, it.lc, afLight); }
    if (!bLit) {
      if (!it.lc.bHas) {
        _ctLastUnlit++;
        continue;
      }
      for (INDEX k = 0; k < 3; k++) afLight[k] = it.lc.af[k];
    }
    { perf::SubScope ss(perf::SUB_PICKUPS_DRAW); DrawGun(aprC, afProj, afRange, it.iGun, vAt, mAll, fSize, afLight); }
    _ctDrawn++;
    _aulDrawnNow.push_back(it.ulID);
  }
  // (the next view's turns: as many frames between an item's looks as the ones in view need at RAYS a frame)
  _iSeenEvery = Max(INDEX(2), (ctInView + RAYS - 1) / RAYS);
  // (debugging: both guns still before the player - their models' turn alone - to set their turns by)
  CEntity *penP = player::Local();
  if (us_iPickupDebug && penP != NULL) {
    const CPlacement3D pl = penP->GetLerpedPlacement();
    FLOATmatrix3D mView;
    MakeRotationMatrixFast(mView, ANGLE3D(pl.pl_OrientationAngle(1), 0, 0));
    const FLOAT afWhite[3] = { 1, 1, 1 };
    for (INDEX g = 0; g < GUN_COUNT; g++) {
      FLOATmatrix3D mBase;
      MakeRotationMatrixFast(mBase, TurnOf(g));
      const FLOAT3D vAt = pl.pl_PositionVector + FLOAT3D(-3.0f + g * 1.2f, 1.7f, -3.5f) * mView;
      DrawGun(aprC, afProj, afRange, g, vAt, mView * mBase, SizeOf(g), afWhite);
    }
  }
  vmdraw::End();
};

CTString Status(void) {
  ULONG ctHidden = 0;
  for (size_t i = 0; i < _aItems.size(); i++) if (_aItems[i].bHidden) ctHidden++;
  CTString strDrawn;
  for (size_t i = 0; i < _aulDrawnNow.size(); i++) strDrawn += CTString(0, " %lu", _aulDrawnNow[i]);
  CTString strUnseen;
  for (size_t i = 0; i < _aulUnseenNow.size(); i++) strUnseen += CTString(0, " %lu", _aulUnseenNow[i]);
  return CTString(0, "pickups %s: %u of our guns' items known, %u hidden, %u drawn (the last view's:%s); out of the eye's "
    "sight in it:%s; views %lu, %lu past the first checks (the last one's left: %d aside, %d far, %d unplaced, %d unlit); "
    "the newest: %s",
    us_bUkPickups ? "on" : "off", _ctItems, ctHidden, _ctDrawn,
    strDrawn == "" ? " none" : strDrawn.str_String, strUnseen == "" ? " none" : strUnseen.str_String, _ctViews,
    _ctViewsDrawing, _ctLastAside, _ctLastFar, _ctLastUnplaced, _ctLastUnlit, _strNewest.str_String);
};

}; // namespace

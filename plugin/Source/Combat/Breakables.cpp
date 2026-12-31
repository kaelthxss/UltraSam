/* UltraSam - Sam's walls that break, under our guns. See Breakables.h. */
#include "StdH.h"
#include "Breakables.h"
#include "Blast.h"
#include "Player.h"
#include "SBridge.h"

namespace breakables {

INDEX us_bBreakWalls = TRUE;

static const FLOAT SAM_ROCKET = 150.0f;       // Sam's rocket on the wall it hits: its direct 100 + its range 50
static const FLOAT SAM_CANNONBALL = 750.0f;   // Sam's cannonball at its full speed (IRON_DAMAGE_MAX)
static const FLOAT ROCKET_BLAST = 3.5f;       // our rocket's blast to an enemy (blast::NORMAL)
// (who may break it: Moving Brush's "Blowup by Bull" 66 and "Blowup by Damager" 77, DestroyableArchitecture's 14 - their
// walls ours don't break, as Sam's rocket didn't)
static const ULONG PROP_MB_BULL = (101UL << 8) | 66, PROP_MB_DAMAGER = (101UL << 8) | 77;
static const ULONG PROP_DA_DAMAGER = (107UL << 8) | 14;
// (a statue: ModelHolder2's "Destruction" 60 - its ModelDestruction's "Health" 20)
static const ULONG PROP_MH2_DESTRUCTION = (210UL << 8) | 60;
static const ULONG PROP_MD_HEALTH = (217UL << 8) | 20;

static ULONG _ctHits = 0, _ctBroken = 0, _ctStatueHits = 0;
static CTString _strLast = "none";

BOOL IsBattery(CEntity *pen) {
  return pen != NULL && pen->GetRenderType() == CEntity::RT_MODEL && !(pen->GetFlags() & (ENF_HIDDEN | ENF_DELETED)) &&
    IsOfClass(pen, "ExotechLarvaBattery") && ((CLiveEntity *)pen)->en_fHealth > 0.0f;
};

BOOL IsStatue(CEntity *pen) {
  return pen != NULL && pen->GetRenderType() == CEntity::RT_MODEL && !(pen->GetFlags() & (ENF_HIDDEN | ENF_DELETED)) &&
    IsOfClass(pen, "ModelHolder2") && player::PropEntity(pen, PROP_MH2_DESTRUCTION) != NULL;
};

BOOL IsModel(CEntity *pen) { return IsBattery(pen) || IsStatue(pen); };

BOOL Is(CEntity *pen) {
  if (IsModel(pen)) return TRUE;
  if (pen == NULL || pen->GetRenderType() != CEntity::RT_BRUSH || (pen->GetFlags() & (ENF_HIDDEN | ENF_DELETED))) {
    return FALSE;
  }
  return IsOfClass(pen, "Moving Brush") || IsOfClass(pen, "DestroyableArchitecture");
};

// Its health now (Sam's: below 0 - no wall that breaks, or broken). A statue's: its destruction's - no CLiveEntity, it
// keeps it whole (ModelHolder2.es: the hits summed over 3 ticks against it, past it - its death as an event)
static FLOAT Health(CEntity *pen) {
  if (IsStatue(pen)) {
    const FLOAT *pfHealth = (const FLOAT *)player::Prop(player::PropEntity(pen, PROP_MH2_DESTRUCTION), PROP_MD_HEALTH);
    return pfHealth != NULL ? *pfHealth : 0.0f;
  }
  return ((CLiveEntity *)pen)->en_fHealth;
};

static BOOL ByOthersOnly(CEntity *pen) {
  const BOOL *pbBull = (const BOOL *)player::Prop(pen, PROP_MB_BULL);
  const BOOL *pbDamager = (const BOOL *)player::Prop(pen, IsOfClass(pen, "Moving Brush") ? PROP_MB_DAMAGER : PROP_DA_DAMAGER);
  return (pbBull != NULL && *pbBull) || (pbDamager != NULL && *pbDamager);
};

// Sam's damage for ULTRAKILL's to an enemy
static FLOAT SamDamage(FLOAT fUk) {
  return fUk == OUTRIGHT ? SAM_CANNONBALL : fUk * SAM_ROCKET / ROCKET_BLAST;
};

// The sphere (fR about vAt) on its first mip's polygons: one within fR of its plane with the point there in its box
// (grown by fR) - Sam's own range damage on a brush goes by its polygons too, not its box. A model (a battery, a
// statue): its box.
static BOOL Touches(CEntity *pen, const FLOAT3D &vAt, FLOAT fR, FLOAT3D &vNear) {
  FLOATaabbox3D box;
  pen->GetBoundingBox(box);
  for (INDEX k = 1; k <= 3; k++) vNear(k) = Clamp(vAt(k), box.Min()(k), box.Max()(k));
  if ((vNear - vAt).Length() > fR) return FALSE;
  if (IsModel(pen)) return TRUE;
  if (pen->en_pbrBrush == NULL) return FALSE;
  CBrushMip *pbm = pen->en_pbrBrush->GetFirstMip();
  if (pbm == NULL) return FALSE;
  FLOAT fBest = fR;
  BOOL bTouch = FALSE;
  FOREACHINDYNAMICARRAY(pbm->bm_abscSectors, CBrushSector, itbsc) {
    FOREACHINSTATICARRAY(itbsc->bsc_abpoPolygons, CBrushPolygon, itbpo) {
      const FLOATplane3D &pl = itbpo->bpo_pbplPlane->bpl_plAbsolute;
      const FLOAT fD = pl.PointDistance(vAt);
      if (Abs(fD) > fBest) continue;
      const FLOAT3D vOn = vAt - FLOAT3D(pl) * fD;
      FLOATaabbox3D boxP = itbpo->bpo_boxBoundingBox;
      boxP.Expand(fR);
      if (!boxP.HasContactWith(FLOATaabbox3D(vOn))) continue;
      fBest = Abs(fD);
      vNear = vOn;
      bTouch = TRUE;
    }
  }
  return bTouch;
};

static BOOL Damage(CEntity *penPlayer, CEntity *pen, enum DamageType dmt, FLOAT fDamage, const FLOAT3D &vHit,
  const FLOAT3D &vDir, const char *strWhat) {
  // (a statue: Sam's own rules - an explosion's x1.5, a cannonball's whole, a bullet's none on rock; past its health it
  // breaks as its event comes, later this tick)
  if (IsStatue(pen)) {
    penPlayer->InflictDirectDamage(pen, penPlayer, dmt, fDamage, vHit, vDir);
    _ctHits++;
    _ctStatueHits++;
    _strLast.PrintF("%s on the statue \"%s\" (%lu): %.0f, its health %.0f", strWhat, pen->GetName().str_String,
      pen->en_ulID, fDamage, Health(pen));
    US_LOG(SB_TAG " wall: %s\n", _strLast.str_String);
    return FALSE;
  }
  const FLOAT fBefore = Health(pen);
  penPlayer->InflictDirectDamage(pen, penPlayer, dmt, fDamage, vHit, vDir);
  const FLOAT fAfter = Health(pen);
  // (a door, a lift: health below 0 - Sam's ReceiveDamage left it be, or sent its events; not counted)
  if (fBefore <= 0.0f) return FALSE;
  _ctHits++;
  const BOOL bBroke = fAfter <= 0.0f && fAfter < fBefore;
  if (bBroke) _ctBroken++;
  _strLast.PrintF("%s on \"%s\" (%lu): %.0f, its health %.0f -> %.0f%s%s", strWhat, pen->GetName().str_String, pen->en_ulID,
    fDamage, fBefore, fAfter, bBroke ? " - broken" : "", ByOthersOnly(pen) ? " (the bull's or a damager's only)" : "");
  US_LOG(SB_TAG " wall: %s\n", _strLast.str_String);
  return bBroke;
};

void Blast(CEntity *penPlayer, const FLOAT3D &vAt, FLOAT fR, FLOAT fUk, std::vector<ULONG> &aulHit, const char *strWhat) {
  if (!us_bBreakWalls || penPlayer == NULL || fUk <= 0.0f) return;
  FOREACHINDYNAMICCONTAINER(penPlayer->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *pen = iten;
    if (!Is(pen)) continue;
    BOOL bSeen = FALSE;
    for (size_t n = 0; n < aulHit.size(); n++) bSeen |= aulHit[n] == pen->en_ulID;
    if (bSeen) continue;
    FLOAT3D vNear;
    if (!Touches(pen, vAt, fR, vNear)) continue;
    aulHit.push_back(pen->en_ulID);
    FLOAT3D vDir = vNear - vAt;
    if (vDir.Length() < 0.001f) vDir = FLOAT3D(0, -1, 0);
    vDir.SafeNormalize();
    Damage(penPlayer, pen, DMT_EXPLOSION, SamDamage(fUk), vNear, vDir, strWhat);
  }
};

BOOL Hit(CEntity *penPlayer, CEntity *penHit, const FLOAT3D &vHit, const FLOAT3D &vDir, FLOAT fUk, const char *strWhat) {
  if (!us_bBreakWalls || penPlayer == NULL || !Is(penHit) || (fUk <= 0.0f && fUk != OUTRIGHT)) return FALSE;
  return Damage(penPlayer, penHit, DMT_CANNONBALL, SamDamage(fUk), vHit, vDir, strWhat);
};

CEntity *BatteriesAlong(CEntity *penPlayer, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fLen, FLOAT fR, FLOAT fUk,
  BOOL bAll, const char *strWhat, FLOAT *pfAt) {
  if (pfAt != NULL) *pfAt = -1.0f;
  if (!us_bBreakWalls || penPlayer == NULL) return NULL;
  // (each one's box within fR of the line - its point nearest the box's middle - the rail's enemies' test)
  std::vector<CEntity *> apen;
  std::vector<FLOAT> afAt;
  FOREACHINDYNAMICCONTAINER(penPlayer->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *pen = iten;
    if (!IsModel(pen)) continue;
    FLOATaabbox3D box;
    pen->GetBoundingBox(box);
    const FLOAT fAlong = Clamp((box.Center() - vFrom) % vDir, 0.0f, fLen);
    const FLOAT3D vOn = vFrom + vDir * fAlong;
    FLOAT3D vNear;
    for (INDEX k = 1; k <= 3; k++) vNear(k) = Clamp(vOn(k), box.Min()(k), box.Max()(k));
    if ((vNear - vOn).Length() > fR) continue;
    apen.push_back(pen);
    afAt.push_back(fAlong);
  }
  INDEX iNear = -1;
  for (INDEX i = 0; i < (INDEX)apen.size(); i++) {
    if (iNear < 0 || afAt[i] < afAt[iNear]) iNear = i;
  }
  if (iNear < 0) return NULL;
  if (pfAt != NULL) *pfAt = afAt[iNear];
  if (fUk == 0.0f) return apen[iNear];
  for (INDEX i = 0; i < (INDEX)apen.size(); i++) {
    if (!bAll && i != iNear) continue;
    Hit(penPlayer, apen[i], vFrom + vDir * afAt[i], vDir, fUk, strWhat);
  }
  return apen[iNear];
};

void Test(CEntity *penPlayer, const char *strArgs) {
  char strWhat[32] = "", strOnly[32] = "";
  FLOAT fMax = 100.0f;
  if (penPlayer == NULL || sscanf(strArgs, "%31s %f %31s", strWhat, &fMax, strOnly) < 1) return;
  // (a third word "statue": Sam's statues alone)
  const BOOL bStatues = strcmp(strOnly, "statue") == 0;
  const FLOAT3D vMe = penPlayer->GetPlacement().pl_PositionVector;
  CEntity *penBest = NULL;
  FLOAT fBest = fMax;
  FLOAT3D vBest(0, 0, 0);
  INDEX ct = 0;
  FOREACHINDYNAMICCONTAINER(penPlayer->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *pen = iten;
    if (!Is(pen) || Health(pen) <= 0.0f || (bStatues && !IsStatue(pen))) continue;
    FLOATaabbox3D box;
    pen->GetBoundingBox(box);
    FLOAT3D vNear;
    for (INDEX k = 1; k <= 3; k++) vNear(k) = Clamp(vMe(k), box.Min()(k), box.Max()(k));
    const FLOAT f = (vNear - vMe).Length();
    if (f > fMax) continue;
    ct++;
    US_LOG(SB_TAG " wall: %s\"%s\" (%lu) health %.0f%s, %.1f m off, its middle %.1f %.1f %.1f\n",
      IsStatue(pen) ? "a statue " : "", pen->GetName().str_String, pen->en_ulID, Health(pen),
      ByOthersOnly(pen) ? " (the bull's or a damager's only)" : "", f, box.Center()(1), box.Center()(2), box.Center()(3));
    if (!ByOthersOnly(pen) && f < fBest) {
      fBest = f;
      penBest = pen;
      vBest = vNear;
    }
  }
  US_LOG(SB_TAG " walls that break within %.0f m: %d\n", fMax, ct);
  if (penBest == NULL || strcmp(strWhat, "list") == 0) return;
  FLOAT3D vDir = vBest - vMe;
  vDir.SafeNormalize();
  if (strcmp(strWhat, "blast") == 0) blast::Start(vBest, blast::NORMAL, 1.0f, blast::F_NOPLAYER);
  else if (strcmp(strWhat, "outright") == 0) Hit(penPlayer, penBest, vBest, vDir, OUTRIGHT, "a test's outright hit");
  else if (strcmp(strWhat, "hit") == 0) Hit(penPlayer, penBest, vBest, vDir, ROCKET_BLAST, "a test's hit");
};

void Reset(void) {
  _strLast = "none";
};

CTString Status(void) {
  return CTString(0, "walls: %s, %u hits on those that break (%u on statues), %u broken; last: %s",
    us_bBreakWalls ? "ours break them" : "off", _ctHits, _ctStatueHits, _ctBroken, _strLast.str_String);
};

}; // namespace

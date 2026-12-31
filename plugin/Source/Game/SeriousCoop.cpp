/* UltraSam - Serious co-op's enemies on every difficulty. See SeriousCoop.h. */
#include "StdH.h"
#include "SeriousCoop.h"
#include "Player.h"
#include "SBridge.h"

namespace seriouscoop {

INDEX us_bSeriousCoopSpawns = TRUE;

// Sam's CEnemySpawner (EnemySpawner.es, class 304): its total, its type, its group, its Double in serious mode, its
// enemies triggered (a MaintainGroup's count kept up - its group size, set in its Main)
static const ULONG SPAWNER_TOTAL = (304UL << 8) | 8;
static const ULONG SPAWNER_TYPE = (304UL << 8) | 15;
static const ULONG SPAWNER_GROUP = (304UL << 8) | 17;
static const ULONG SPAWNER_DOUBLE = (304UL << 8) | 20;
static const ULONG SPAWNER_TRIGGERED = (304UL << 8) | 52;
static const INDEX EST_MAINTAINGROUP = 6;

static BOOL _bHooked = FALSE;
static ULONG _ctLevels = 0, _ctEnemies = 0, _ctSpawners = 0, _ctDoubled = 0;
static CTString _strLast = "none";
static BOOL _bAtStart = TRUE;         // the last single player level's start: the setting then

typedef void (CWorld::*CFilter)(ULONG);
static CFilter _pFilter = NULL;

BOOL AtStart(void) { return _bAtStart; };

static void Before(CWorld *pwo, ULONG ulFlags) {
  if (pwo != NULL && (ulFlags & SPF_SINGLEPLAYER)) _bAtStart = us_bSeriousCoopSpawns != 0;
  // (a game not single player - co-op itself, deathmatch, a flyover: as it is)
  if (!us_bSeriousCoopSpawns || pwo == NULL || !(ulFlags & SPF_SINGLEPLAYER)) return;
  const ULONG ulDiff = ulFlags & SPF_MASK_DIFFICULTY, ulMode = ulFlags & SPF_MASK_GAMEMODE;
  const BOOL bSerious = (ulDiff & SPF_EXTREME) != 0;
  ULONG ctE = 0, ctS = 0, ctD = 0;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    CEntity *pen = iten;
    if (pen->en_RenderType == CEntity::RT_BRUSH || pen->en_RenderType == CEntity::RT_FIELDBRUSH) continue;
    const BOOL bSpawner = IsOfClass(pen, "Enemy Spawner");
    if (!bSpawner && !IsDerivedFromClass(pen, "Enemy Base")) continue;
    const ULONG ulE = pen->GetSpawnFlags();
    const BOOL bFits = (ulE & ulFlags & SPF_MASK_DIFFICULTY) && (ulE & ulFlags & SPF_MASK_GAMEMODE);
    const BOOL bSeriousCoop = (ulE & SPF_EXTREME) && (ulE & SPF_COOPERATIVE);
    if (!bFits && bSeriousCoop) {
      pen->SetSpawnFlags(ulE | ulDiff | ulMode);
      if (bSpawner) ctS++; else ctE++;
    }
    // (a spawner kept: its Double in serious mode on every difficulty - Sam's own Main does it on Serious; once, whether
    // its Main ran before this or comes after: a MaintainGroup's count kept up doubled with it, if it's been set)
    if (bSpawner && !bSerious && (bFits || bSeriousCoop)) {
      const INDEX *pbDouble = (const INDEX *)player::Prop(pen, SPAWNER_DOUBLE);
      INDEX *pctGroup = (INDEX *)player::Prop(pen, SPAWNER_GROUP);
      INDEX *pctTotal = (INDEX *)player::Prop(pen, SPAWNER_TOTAL);
      if (pbDouble != NULL && *pbDouble != 0 && pctGroup != NULL && pctTotal != NULL) {
        const INDEX *piType = (const INDEX *)player::Prop(pen, SPAWNER_TYPE);
        INDEX *piTriggered = (INDEX *)player::Prop(pen, SPAWNER_TRIGGERED);
        if (piType != NULL && *piType == EST_MAINTAINGROUP && piTriggered != NULL && *piTriggered == *pctGroup) {
          *piTriggered *= 2;
        }
        *pctGroup *= 2;
        *pctTotal *= 2;
        ctD++;
      }
    }
  }
  _ctLevels++;
  _ctEnemies += ctE;
  _ctSpawners += ctS;
  _ctDoubled += ctD;
  _strLast.PrintF("%s: %u spawners and %u enemies of Serious co-op's kept, %u spawners doubled (flags %08X)",
    pwo->wo_fnmFileName.FileName().str_String, ctS, ctE, ctD, ulFlags);
  CPrintF(SB_TAG " serious co-op: %s\n", _strLast.str_String);
};

class CWorldHook : public CWorld {
public:
  void P_Filter(ULONG ulFlags) {
    Before(this, ulFlags);
    (this->*_pFilter)(ulFlags);
  };
};

BOOL Init(void) {
  _pFilter = &CWorld::FilterEntitiesBySpawnFlags;
  HFuncPatch hPatch = CreatePatch(_pFilter, &CWorldHook::P_Filter, "UltraSam: CWorld::FilterEntitiesBySpawnFlags()");
  _bHooked = hPatch != NULL && hPatch->IsPatched();
  US_LOG_PROBLEM(!_bHooked, SB_TAG " CWorld::FilterEntitiesBySpawnFlags: %s\n", _bHooked ?
    "patched - Serious co-op's enemies on every difficulty" : "NOT patched - the difficulty's own enemies");
  return _bHooked;
};

CTString Status(void) {
  return CTString(0, "serious co-op's enemies: %s (%s); %u level starts - %u spawners, %u enemies kept, %u spawners "
    "doubled; last: %s", us_bSeriousCoopSpawns ? "on" : "off", _bHooked ? "patched" : "NOT patched", _ctLevels,
    _ctSpawners, _ctEnemies, _ctDoubled, _strLast.str_String);
};

}; // namespace

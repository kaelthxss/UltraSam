/* UltraSam - Sam's bosses fought as their ULTRAKILL twins. See Bosses.h. */
#include "StdH.h"
#include "Bosses.h"
#include "UsWeapons.h"
#include "Player.h"
#include "Physics.h"
#include "SBridge.h"
#include <map>
#include <string>
#include <stdio.h>

namespace bosses {

INDEX us_bBossTwins = TRUE;

// (CEnemyBase: m_fMaxHealth 143, m_bBoss 144)
static const ULONG PROP_MAX_HEALTH = (310UL << 8) | 143;
static const ULONG PROP_IS_BOSS = (310UL << 8) | 144;

static CTString _strLevel = "";
static std::map<std::string, FLOAT> _mapTwins;   // this level's: its class -> the twin's health ("": any boss of it)
static INDEX _ctTable = 0;                       // the table's lines read
static CTString _strLast = "none";

void OnWorldLoad(const CTFileName &fnmWorld) {
  _strLevel = fnmWorld.FileName();
  _mapTwins.clear();
  _ctTable = 0;
  FILE *f = fopen((_fnmApplicationPath + "Mods\\UltraSam\\Bosses.txt").str_String, "r");
  if (f == NULL) return;
  const std::string strPrefix = std::string("boss:") + _strLevel.str_String;
  char strLine[512];
  while (fgets(strLine, sizeof(strLine), f) != NULL) {
    char *pchComment = strstr(strLine, "//");
    if (pchComment != NULL) *pchComment = 0;
    char strKey[128] = "";
    FLOAT fHealth = 0.0f;
    if (sscanf(strLine, "%127s %f", strKey, &fHealth) != 2 || fHealth <= 0.0f) continue;
    _ctTable++;
    // ("boss:<level>" - any of its bosses; "boss:<level>:<class>" - that class's)
    const std::string str = strKey;
    if (str == strPrefix) _mapTwins[""] = fHealth;
    else if (str.compare(0, strPrefix.size() + 1, strPrefix + ":") == 0) _mapTwins[str.substr(strPrefix.size() + 1)] = fHealth;
  }
  fclose(f);
  if (!_mapTwins.empty()) {
    CTString str = "";
    for (std::map<std::string, FLOAT>::const_iterator it = _mapTwins.begin(); it != _mapTwins.end(); ++it) {
      str += CTString(0, "%s%s %.0f", str != "" ? ", " : "", it->first != "" ? it->first.c_str() : "any", it->second);
    }
    US_LOG(SB_TAG " bosses: %s's twins of ULTRAKILL's - %s\n", _strLevel.str_String, str.str_String);
  }
};

FLOAT Twin(CEntity *pen) {
  if (!us_bBossTwins || pen == NULL || _mapTwins.empty() || !IsDerivedFromClass(pen, "Enemy Base")) return 0.0f;
  if (player::PropIndex(pen, PROP_IS_BOSS, 0) == 0) return 0.0f;
  std::map<std::string, FLOAT>::const_iterator it = _mapTwins.find(pen->GetClass()->ec_pdecDLLClass->dec_strName);
  if (it == _mapTwins.end()) it = _mapTwins.find("");
  return it != _mapTwins.end() ? it->second : 0.0f;
};

FLOAT Mul(CEntity *pen) {
  const FLOAT fTwin = Twin(pen);
  if (fTwin <= 0.0f) return 1.0f;
  const FLOAT fMax = player::PropFloat(pen, PROP_MAX_HEALTH, -1.0f);
  const FLOAT fSamMax = fMax > 0.0f ? fMax : ((CLiveEntity *)pen)->en_fHealth;
  if (fSamMax <= 0.0f) return 1.0f;
  return fSamMax / Max(weapons::us_fDamageScale, 0.001f) / fTwin;
};

FLOAT Scale(CEntity *pen) {
  return Max(weapons::us_fDamageScale, 0.001f) * Mul(pen);
};

// (CAirElemental, class 347: m_bAttGrow 34, m_iSize 35 - the growth it's in; its afGrowArray's health shares)
INDEX us_bGrowHold = TRUE;
static const ULONG PROP_AIR_GROWING = (347UL << 8) | 34, PROP_AIR_SIZE = (347UL << 8) | 35;
static const FLOAT _afAirShare[3] = { 0.8f, 0.6f, 0.4f };
static ULONG _ctHeldBack = 0;
static CTString _strHeld = "none";

FLOAT GrowHold(CEntity *pen) {
  if (!us_bGrowHold || pen == NULL || !IsOfClass(pen, "AirElemental")) return -1.0f;
  if (player::PropIndex(pen, PROP_AIR_GROWING, 0) == 0) return -1.0f;
  const INDEX iSize = player::PropIndex(pen, PROP_AIR_SIZE, -1);
  if (iSize == 2) return 1.0f;
  const FLOAT fMax = player::PropFloat(pen, PROP_MAX_HEALTH, -1.0f);
  if (iSize < 0 || iSize > 1 || fMax <= 0.0f) return -1.0f;
  return _afAirShare[iSize + 1] * fMax;
};

void HoldBack(CEntity *pen, FLOAT fHealthBefore) {
  CLiveEntity *pen0 = (CLiveEntity *)pen;
  _strHeld.PrintF("%s (%lu) growing (its size %d): %.0f taken back to %.0f, its line %.0f",
    pen->GetClass()->ec_pdecDLLClass->dec_strName, pen->en_ulID, player::PropIndex(pen, PROP_AIR_SIZE, -1),
    pen0->en_fHealth, fHealthBefore, GrowHold(pen));
  pen0->en_fHealth = fHealthBefore;
  _ctHeldBack++;
};

void Test(const char *strArgs) {
  ULONG ulID = 0;
  // "hurt <id> <ULTRAKILL's damage> [bullet]": the player's hit on it (an explosion's, or a bullet's) - its state after;
  // "state <id>": its state
  FLOAT fUk = 0.0f;
  char strKind[16] = "explosion";
  if (sscanf(strArgs, "hurt %lu %f %15s", &ulID, &fUk, strKind) >= 2 || sscanf(strArgs, "state %lu", &ulID) == 1) {
    CEntity *pen = physics::FindEntity(ulID);
    CEntity *penPlayer = player::Local();
    if (pen == NULL || penPlayer == NULL || !IsDerivedFromClass(pen, "Enemy Base")) {
      US_LOG(SB_TAG " bosses: no enemy %lu\n", ulID);
      return;
    }
    CEntityPointer penKeep = pen;
    const FLOAT fBefore = ((CLiveEntity *)pen)->en_fHealth;
    if (strArgs[0] == 'h') {
      FLOATaabbox3D box;
      pen->GetBoundingBox(box);
      const FLOAT3D vAt = box.Center();
      FLOAT3D vDir = vAt - penPlayer->GetPlacement().pl_PositionVector;
      vDir.SafeNormalize();
      penPlayer->InflictDirectDamage(pen, penPlayer, strcmp(strKind, "bullet") == 0 ? DMT_BULLET : DMT_EXPLOSION,
        fUk * weapons::us_fDamageScale, vAt, vDir);
    }
    US_LOG(SB_TAG " bosses: %s %s (%lu) from %.1f: %s\n", strArgs[0] == 'h' ? "hurt" : "state",
      pen->GetClass()->ec_pdecDLLClass->dec_strName, ulID, fBefore, StateOf(pen).str_String);
    return;
  }
  if (sscanf(strArgs, "boss %lu", &ulID) != 1) return;
  CEntity *pen = physics::FindEntity(ulID);
  BOOL *pbBoss = pen != NULL ? (BOOL *)player::Prop(pen, PROP_IS_BOSS) : NULL;
  if (pbBoss == NULL) {
    US_LOG(SB_TAG " bosses: no enemy %lu\n", ulID);
    return;
  }
  *pbBoss = TRUE;
  _strLast.PrintF("%s (%lu) made a boss: its twin %.0f, its health %.0f, our hits x%.3f",
    pen->GetClass()->ec_pdecDLLClass->dec_strName, ulID, Twin(pen),
    ((CLiveEntity *)pen)->en_fHealth, Mul(pen));
  US_LOG(SB_TAG " bosses: %s\n", _strLast.str_String);
};

CTString Status(void) {
  return CTString(0, "bosses: twins %s; %s - %d twins of %d lines in the table; last: %s; the Air Elemental's growth hold "
    "%s, %lu hits taken back (last: %s)", us_bBossTwins ? "on" : "off", _strLevel.str_String, (INDEX)_mapTwins.size(),
    _ctTable, _strLast.str_String, us_bGrowHold ? "on" : "off", _ctHeldBack, _strHeld.str_String);
};

}; // namespace

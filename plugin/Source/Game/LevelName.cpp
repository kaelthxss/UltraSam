/* UltraSam - the level's name at its start. See LevelName.h. */
#include "StdH.h"
#include "LevelName.h"
#include "TubeFall.h"
#include "Feel.h"
#include "Keys.h"
#include "Player.h"
#include "SBridge.h"
#include "GameTime.h"
#include <map>
#include <string>
#include <stdio.h>

namespace levelname {

INDEX us_bLevelName = TRUE;

static const FLOAT LETTER = 0.01f;   // s a letter (its textTimer's step)
static const FLOAT PAUSE = 0.5f;     // s between its lines
static const FLOAT HOLD = 3.0f;      // s before it fades
static const FLOAT FADE = 1.0f;      // alpha a second
static const FLOAT DELAY = 1.0f;     // s in the level before it's shown

static CTString _strLayer = "", _strName = "";
static BOOL _bArmed = FALSE, _bShown = FALSE;
static FLOAT _tmArmed = -1.0f, _tmStart = -1.0f;
static ULONG _ctShown = 0;
static CTString _strLast = "none";

static FLOAT Now(void) { return _pTimer->CurrentTick(); };

static CTString Upper(const char *str) {
  CTString s = str;
  for (char *pch = (char *)s.str_String; *pch != 0; pch++) *pch = (char)toupper((UBYTE)*pch);
  return s;
};

// its line in the table: "<top line>[|<name>]" for this level; FALSE none
static BOOL Lookup(const char *strLevel, CTString &strLayer, CTString &strName) {
  FILE *f = fopen((_fnmApplicationPath + "Mods\\UltraSam\\LevelNames.txt").str_String, "r");
  if (f == NULL) return FALSE;
  char strLine[512];
  BOOL bFound = FALSE;
  while (!bFound && fgets(strLine, sizeof(strLine), f) != NULL) {
    char *pch = strstr(strLine, "//");
    if (pch != NULL) *pch = 0;
    char strKey[128] = "";
    INDEX iUsed = 0;
    if (sscanf(strLine, "%127s %n", strKey, &iUsed) < 1 || strcmp(strKey, strLevel) != 0) continue;
    // (the rest: its fields split by |, the line's end off)
    std::string strRest = strLine + iUsed;
    while (!strRest.empty() && (strRest[strRest.size() - 1] == '\n' || strRest[strRest.size() - 1] == '\r' ||
      strRest[strRest.size() - 1] == ' ')) strRest.erase(strRest.size() - 1);
    const size_t i1 = strRest.find('|');
    strLayer = strRest.substr(0, i1).c_str();
    strName = i1 == std::string::npos ? "" : strRest.substr(i1 + 1).c_str();
    bFound = TRUE;
  }
  fclose(f);
  return bFound;
};

CTString Title(CWorld *pwo) {
  if (pwo == NULL) return "";
  CTString strLayer, strName;
  if (!Lookup(pwo->wo_fnmFileName.FileName(), strLayer, strName) || strName == "") strName = pwo->wo_strName;
  return Upper(strName);
};

void Reset(CWorld *pwo, const CTFileName &fnmWorld) {
  _bArmed = _bShown = FALSE;
  _tmArmed = _tmStart = -1.0f;
  _strLayer = _strName = "";
  feel::Loop(feel::SND_LEVELNAMECLICK, FALSE);
  // (a level's own file - a save's load gives the save's: not then)
  if (!us_bLevelName || pwo == NULL || fnmWorld.FileExt() != ".wld") return;
  const CTString strLevel = fnmWorld.FileName();
  CTString strLayer, strName;
  if (!Lookup(strLevel, strLayer, strName)) {
    _strLast.PrintF("%s: not in the table", strLevel.str_String);
    return;
  }
  if (strName == "") strName = pwo->wo_strName;
  _strLayer = Upper(strLayer);
  _strName = Upper(strName);
  _bArmed = TRUE;
  _strLast.PrintF("%s: armed (%s | %s)", strLevel.str_String, _strLayer.str_String, _strName.str_String);
  US_LOG(SB_TAG " level name: %s\n", _strLast.str_String);
};

static void Start(void) {
  _bShown = TRUE;
  _bArmed = FALSE;
  _tmStart = Now();
  _ctShown++;
  _strLast.PrintF("shown: %s | %s", _strLayer.str_String, _strName.str_String);
  US_LOG(SB_TAG " level name %s\n", _strLast.str_String);
};

// (its times: the layer's letters from the start, the name's after them and the pause, its hold, its fade)
static FLOAT LayerEnd(void) { return _tmStart + (_strLayer.Length() + 1) * LETTER; };
static FLOAT NameStart(void) { return LayerEnd() + PAUSE; };
static FLOAT NameEnd(void) { return NameStart() + (_strName.Length() + 1) * LETTER; };

void OnStep(CEntity *pen) {
  // (not by itself in the tests - their real keys ignored: their frames clean; us_TestLevelName shows it)
  if (keys::us_bIgnoreKeys) _bArmed = FALSE;
  // (the tube's fall first - V1 activated out of its mouth, as ULTRAKILL's level starts: a second from then)
  if (tubefall::Holding()) _tmArmed = -1.0f;
  if (_bArmed && pen != NULL && (pen->GetFlags() & ENF_ALIVE) && player::PropEntity(pen, player::PROP_CAMERA) == NULL &&
    !tubefall::Holding()) {
    if (_tmArmed < 0.0f || _tmArmed > Now()) _tmArmed = Now();
    if (Now() - _tmArmed >= DELAY) Start();
  }
  if (!_bShown) return;
  const FLOAT tm = Now();
  // (its click while letters come)
  const BOOL bTyping = (tm >= _tmStart && tm < LayerEnd()) || (tm >= NameStart() && tm < NameEnd());
  feel::Loop(feel::SND_LEVELNAMECLICK, bTyping);
  if (tm > NameEnd() + HOLD + 1.0f / FADE || tm < _tmStart - 1.0f) {
    _bShown = FALSE;
    feel::Loop(feel::SND_LEVELNAMECLICK, FALSE);
  }
};

void GetView(View &v) {
  v.strLayer = v.strName = "";
  v.fAlpha = 0.0f;
  if (!_bShown) return;
  const DOUBLE tm = gametime::Drawn();
  const INDEX ctLayer = Clamp((INDEX)floor((tm - _tmStart) / LETTER), (INDEX)0, (INDEX)_strLayer.Length());
  const INDEX ctName = tm < NameStart() ? 0 : Clamp((INDEX)floor((tm - NameStart()) / LETTER), (INDEX)0,
    (INDEX)_strName.Length());
  v.strLayer = _strLayer;
  v.strLayer.TrimRight(ctLayer);
  v.strName = _strName;
  v.strName.TrimRight(ctName);
  v.fAlpha = Clamp((FLOAT)(1.0 - (tm - (NameEnd() + HOLD)) * FADE), 0.0f, 1.0f);
};

void Test(const char *strArgs) {
  const std::string s(strArgs);
  const size_t i = s.find('|');
  _strLayer = Upper(s.substr(0, i).c_str());
  _strName = i == std::string::npos ? "" : Upper(s.substr(i + 1).c_str());
  Start();
};

CTString Status(void) {
  return CTString(0, "level name %s: %u shown; %s; last: %s", us_bLevelName ? "on" : "off", _ctShown,
    _bShown ? "showing" : _bArmed ? "armed" : "idle", _strLast.str_String);
};

}; // namespace

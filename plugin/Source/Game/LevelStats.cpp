/* UltraSam - a level's end as ULTRAKILL's; Sam's enemy count audited, the level's run measured. See LevelStats.h. */
#include "StdH.h"
#include "LevelStats.h"
#include "Style.h"
#include "SBridge.h"
#include "Player.h"
#include "EndWindow.h"
#include "Hud.h"
#include "LevelName.h"
#include "TimeStop.h"
#include "Checkpoints.h"
#include "Coins.h"
#include "SeriousCoop.h"
#include "ShellVar.h"
#include <CustomMod/Game/SessionProperties.h>
#include <stdio.h>
#include <time.h>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace levelstats {

// Sam's properties' ids ((its class << 8) | its number - EntitiesTSE): EnemySpawner 304, EnemyBase 310, MusicHolder 222,
// Trigger 205
static const ULONG SPAWNER_TEMPLATE = (304UL << 8) | 1, SPAWNER_TOTAL = (304UL << 8) | 8, SPAWNER_KIND = (304UL << 8) | 15;
static const ULONG SPAWNER_SERIOUS = (304UL << 8) | 21;
static const ULONG ENEMY_TEMPLATE = (310UL << 8) | 86;
static const ULONG MUSIC_ENEMIES = (222UL << 8) | 104;
static const ULONG TRIGGER_AUTOSTART = (205UL << 8) | 31, TRIGGER_SCORE = (205UL << 8) | 16;
static const INDEX KIND_DESTROYABLE = 2, KIND_TELEPORTER = 4;   // (a teleporter moves its target, a placed enemy: not counted)
static const char *KINDS[8] = { "simple", "respawner", "destroyable", "triggered", "teleporter", "respawn-one",
  "maintain", "respawn-group" };
// its EventEType's: what a pointer sends
static const INDEX EET_START = 0, EET_TRIGGER = 2, EET_ACTIVATE = 4, EET_UNKNOWN = -1;
// its events' codes (1.07: the engine's EDeath, Global.es' others)
static const SLONG EV_DEATH = 0x0005000e, EV_STOP = 0x00, EV_DEACTIVATE = 0x03, EV_TRIGGER = 0x07,
  EV_KILLEDENEMY = 0x0f, EV_SECRETFOUND = 0x10;

static const char *ClassName(CEntity *pen) {
  return pen != NULL && pen->en_pecClass != NULL && pen->en_pecClass->ec_pdecDLLClass != NULL ?
    pen->en_pecClass->ec_pdecDLLClass->dec_strName : "?";
};

// an entity pointing at another, and the event it sends that way (EET_UNKNOWN: none told - taken as a start)
struct Link { CEntity *penFrom; INDEX iEvent; };

// an enum of Sam's EventEType (its values' names: "Trigger event" among them)
static BOOL IsEventType(const CEntityProperty &ep) {
  if (ep.ep_eptType != CEntityProperty::EPT_ENUM || ep.ep_pepetEnumType == NULL) return FALSE;
  const CEntityPropertyEnumType &et = *ep.ep_pepetEnumType;
  for (INDEX i = 0; i < et.epet_ctValues; i++) {
    const char *str = et.epet_aepevValues[i].epev_strName;
    if (str != NULL && strcmp(str, "Trigger event") == 0) return TRUE;
  }
  return FALSE;
};

static std::string FirstWord(const char *str) {
  std::string s;
  for (; str != NULL && *str != 0 && *str != ' '; str++) s += (char)tolower((UBYTE)*str);
  return s;
};

// an entity's pointers into mapTo, each with the event it sends: its EventEType named after it ("Event type Target 01" -
// "Target 01": its name holds the pointer's; "Death event type" - "Death target": the same first word)
static void AddLinks(CEntity *pen, std::map<CEntity *, std::vector<Link> > &mapTo) {
  std::vector<const CEntityProperty *> apPtr, apEvent;
  for (CDLLEntityClass *pdec = pen->en_pecClass->ec_pdecDLLClass; pdec != NULL; pdec = pdec->dec_pdecBase) {
    for (INDEX i = 0; i < pdec->dec_ctProperties; i++) {
      const CEntityProperty &ep = pdec->dec_aepProperties[i];
      if (ep.ep_eptType == CEntityProperty::EPT_ENTITYPTR) apPtr.push_back(&ep);
      else if (IsEventType(ep)) apEvent.push_back(&ep);
    }
  }
  for (size_t i = 0; i < apPtr.size(); i++) {
    const CEntityProperty &ep = *apPtr[i];
    CEntity *penT = *(CEntity *const *)(((const UBYTE *)pen) + ep.ep_slOffset);
    if (penT == NULL || penT == pen) continue;
    Link l = { pen, EET_UNKNOWN };
    const char *strP = ep.ep_strName;
    if (strP != NULL && strP[0] != 0) {
      const CEntityProperty *pepE = NULL;
      for (size_t k = 0; k < apEvent.size() && pepE == NULL; k++) {
        if (strstr(apEvent[k]->ep_strName, strP) != NULL) pepE = apEvent[k];
      }
      for (size_t k = 0; k < apEvent.size() && pepE == NULL; k++) {
        if (FirstWord(apEvent[k]->ep_strName) == FirstWord(strP)) pepE = apEvent[k];
      }
      if (pepE != NULL) l.iEvent = *(const INDEX *)(((const UBYTE *)pen) + pepE->ep_slOffset);
    }
    mapTo[penT].push_back(l);
  }
};

// the world's count: Sam's, what's in it, and the dead spawners (their ids, their enemies)
struct Count {
  INDEX ctSam, ctSecrets, ctPlaced, ctCounted, ctDead, ctDeadSum;
  std::set<ULONG> setDeadIds;
};

static void Analyze(Count &c, BOOL bPrint, BOOL bEach) {
  CWorld &wo = _pNetwork->ga_World;
  std::map<CEntity *, std::vector<Link> > mapTo;
  std::vector<CEntity *> apenSpawners, apenTriggers;
  std::set<CEntity *> setLive;
  CEntity *penMusic = NULL;
  c.ctSam = c.ctSecrets = c.ctPlaced = c.ctCounted = c.ctDead = c.ctDeadSum = 0;
  c.setDeadIds.clear();
  // (taken as able to send: everything but the relays - triggers, spawners - and templates: touch fields, switches,
  // items, placed enemies dying...)
  FOREACHINDYNAMICCONTAINER(wo.wo_cenEntities, CEntity, iten) {
    CEntity *pen = &*iten;
    if (pen->en_pecClass == NULL || pen->en_pecClass->ec_pdecDLLClass == NULL) continue;
    AddLinks(pen, mapTo);
    if (IsDerivedFromClass(pen, "Enemy Base")) {
      if (player::PropIndex(pen, ENEMY_TEMPLATE, 0)) continue;
      c.ctPlaced++;
    } else if (IsDerivedFromClass(pen, "Enemy Spawner")) {
      apenSpawners.push_back(pen);
      continue;
    } else if (IsOfClass(pen, "Trigger")) {
      apenTriggers.push_back(pen);
      // (a secret: a trigger with a score - as Sam's MusicHolder counts them)
      if (player::PropFloat(pen, TRIGGER_SCORE, 0.0f) > 0.0f) c.ctSecrets++;
      if (!player::PropIndex(pen, TRIGGER_AUTOSTART, 0)) continue;
    } else if (IsOfClass(pen, "MusicHolder")) {
      penMusic = pen;
    }
    setLive.insert(pen);
  }
  // the relays started by live ones (a trigger by a start or trigger; a spawner too - a destroyable one by an
  // activation - and with a template), a live spawner's templates sending (their copies' deaths), till none more
  BOOL bMore = TRUE;
  while (bMore) {
    bMore = FALSE;
    for (size_t i = 0; i < apenTriggers.size(); i++) {
      CEntity *pen = apenTriggers[i];
      if (setLive.count(pen)) continue;
      const std::vector<Link> &al = mapTo[pen];
      for (size_t k = 0; k < al.size(); k++) {
        const INDEX e = al[k].iEvent;
        if (setLive.count(al[k].penFrom) && (e == EET_START || e == EET_TRIGGER || e == EET_UNKNOWN)) {
          setLive.insert(pen);
          bMore = TRUE;
          break;
        }
      }
    }
    for (size_t i = 0; i < apenSpawners.size(); i++) {
      CEntity *pen = apenSpawners[i];
      if (setLive.count(pen)) continue;
      CEntity *penT = player::PropEntity(pen, SPAWNER_TEMPLATE);
      if (penT == NULL) continue;
      const BOOL bDestroyable = player::PropIndex(pen, SPAWNER_KIND, 0) == KIND_DESTROYABLE;
      const std::vector<Link> &al = mapTo[pen];
      for (size_t k = 0; k < al.size(); k++) {
        const INDEX e = al[k].iEvent;
        if (setLive.count(al[k].penFrom) && (e == EET_START || e == EET_TRIGGER || e == EET_UNKNOWN ||
          (bDestroyable && e == EET_ACTIVATE))) {
          setLive.insert(pen);
          setLive.insert(penT);
          CEntity *penS = player::PropEntity(pen, SPAWNER_SERIOUS);
          if (penS != NULL) setLive.insert(penS);
          bMore = TRUE;
          break;
        }
      }
    }
  }
  INDEX ctTeleporters = 0, ctNoTemplate = 0, ctNoTemplateSum = 0, ctNoStart = 0, ctOnlyDead = 0, ctOnlyStops = 0;
  for (size_t i = 0; i < apenSpawners.size(); i++) {
    CEntity *pen = apenSpawners[i];
    const INDEX iKind = player::PropIndex(pen, SPAWNER_KIND, 0);
    const INDEX ctTotal = player::PropIndex(pen, SPAWNER_TOTAL, 0);
    CEntity *penT = player::PropEntity(pen, SPAWNER_TEMPLATE);
    if (iKind == KIND_TELEPORTER) { ctTeleporters++; continue; }
    c.ctCounted += ctTotal;
    const BOOL bTemplate = penT != NULL && IsDerivedFromClass(penT, "Enemy Base") && player::PropIndex(penT, ENEMY_TEMPLATE, 0);
    const BOOL bLive = setLive.count(pen) && bTemplate;
    if (!bLive) {
      c.ctDead++;
      c.ctDeadSum += ctTotal;
      c.setDeadIds.insert(pen->en_ulID);
    }
    if (!bPrint) continue;
    const std::vector<Link> &al = mapTo[pen];
    const BOOL bDestroyable = iKind == KIND_DESTROYABLE;
    CTString strBy, strWhy;
    BOOL bAnyStart = FALSE;
    for (size_t k = 0; k < al.size(); k++) {
      const INDEX e = al[k].iEvent;
      bAnyStart |= e == EET_START || e == EET_TRIGGER || e == EET_UNKNOWN || (bDestroyable && e == EET_ACTIVATE);
      if (k < 3) {
        strBy += CTString(0, "%s%s \"%s\"%s (%s)", k > 0 ? ", " : "", ClassName(al[k].penFrom),
          al[k].penFrom->GetName().str_String, setLive.count(al[k].penFrom) ? "" : " dead", e == EET_UNKNOWN ? "?" :
          e == EET_START ? "start" : e == EET_TRIGGER ? "trigger" : e == EET_ACTIVATE ? "activate" : e == 1 ? "stop" :
          e == 5 ? "deactivate" : "other");
      }
    }
    if (al.size() > 3) strBy += CTString(0, " +%d", (INDEX)al.size() - 3);
    if (!bLive) {
      if (!bTemplate) { ctNoTemplate++; ctNoTemplateSum += ctTotal; strWhy = "no template"; }
      else if (al.empty()) { ctNoStart++; strWhy = "nothing points at it"; }
      else if (!bAnyStart) { ctOnlyStops++; strWhy = "never told to start (only stopped, deactivated or activated)"; }
      else { ctOnlyDead++; strWhy = "started only by dead ones"; }
    }
    if (bEach || !bLive) {
      const FLOAT3D v = pen->GetPlacement().pl_PositionVector;
      US_LOG(SB_TAG " audit: spawner %u \"%s\" %s x%d of %s \"%s\" at %.0f %.0f %.0f; by %d: %s%s%s\n", pen->en_ulID,
        pen->GetName().str_String, KINDS[Clamp(iKind, (INDEX)0, (INDEX)7)], ctTotal, ClassName(penT),
        penT != NULL ? penT->GetName().str_String : "-", v(1), v(2), v(3), (INDEX)al.size(),
        al.empty() ? "nothing" : strBy.str_String, bLive ? "" : " - DEAD: ", strWhy.str_String);
    }
  }
  // (Sam's own count, made as the player came - till then (0): ours, the same sum)
  c.ctSam = penMusic != NULL ? player::PropIndex(penMusic, MUSIC_ENEMIES, 0) : 0;
  if (c.ctSam <= 0) c.ctSam = c.ctPlaced + c.ctCounted;
  if (!bPrint) return;
  US_LOG(SB_TAG " audit: %s - Sam's total %d (now: %d placed + %d in %d spawners; %d teleporters apart); dead %d "
    "spawners (%d enemies): %d nothing points at, %d never told to start, %d started only by dead ones, %d no template (%d "
    "enemies); without them %d\n", wo.wo_fnmFileName.FileName().str_String, c.ctSam, c.ctPlaced, c.ctCounted,
    (INDEX)apenSpawners.size() - ctTeleporters, ctTeleporters, c.ctDead, c.ctDeadSum, ctNoStart, ctOnlyStops, ctOnlyDead,
    ctNoTemplate, ctNoTemplateSum, c.ctPlaced + c.ctCounted - c.ctDeadSum);
};

void Audit(BOOL bEach) {
  Count c;
  Analyze(c, TRUE, bEach);
};

// --- the level's run
static BOOL _bRun = FALSE;            // a level's run measured
static BOOL _bFromSave = FALSE;       // begun from a save, not the level's start
static BOOL _bCounted = FALSE;        // its count audited (at its first tick)
static BOOL _bCoopStart = TRUE;       // begun with Serious co-op's enemies there (the player's setting then)
static BOOL _bEnded = FALSE;          // its world link triggered: the level done
static CTFileName _strLevel;          // its world's file
static FLOAT _tmPlayed = 0.0f;        // s, the player in control
static INDEX _ctRestarts = 0;
static INDEX _ctDeaths = 0, _ctCredited = 0;   // enemies dead (any kill); Sam's own count (his kills)
static std::set<ULONG> _setDead, _setStopped;
static Count _cStart;                 // the count at its start
static INDEX _ctStoppedSum = 0;       // enemies never to come: left in spawners stopped in play
static ULONG _ulStyle = 0, _ulStyleSeen = 0;
static INDEX _ctSecrets = 0;
static BOOL _bHurt = FALSE;
static FLOAT _fHealthWas = -1.0f;
static ULONG _ulCheats = 0;           // 1 god, 2 invisible, 4 fly, 8 ghost, 16 infinite coins
static INDEX _ctOobReturns = 0;       // out of the map: brought back (OutOfBounds.h), s out in all
static FLOAT _tmOob = 0.0f;
static BOOL _bReported = FALSE;

// The game's last bosses - Ugh-Zan III (the Great Pyramid's Devil), the Summoner (the Corridor of Death's): their levels
// end in Sam's ending - its cameras, its markers walking him, its credits, the game's end - no world link, no level change
// for the window to hold (the owner, 2026-11-03: "a stats window after the final bosses' kills too - the cutscenes start
// there"). One dead: the run's time stops (his ending's wait isn't the run's), its kills still count (the Summoner takes
// his own down with him), and the window comes as the ending takes the player - its camera, or its markers walking him -
// the game held still behind it; fire: the ending goes on as Sam made it (not skipped as a level's intro - Skips.h)
static BOOL _bFinalDown = FALSE;
static ULONG _ctFinals = 0;

static BOOL IsFinalBoss(CEntity *pen) {
  return IsOfClass(pen, "Devil") || IsOfClass(pen, "Summoner");
};

// The run's numbers as each save of it was made (by its file): loaded - back to them, as ULTRAKILL's respawn takes the
// kills and the style back to its checkpoint's (CheckPoint.OnRespawn); its time, restarts, hurt and cheats go on.
struct Kept {
  INDEX ctDeaths, ctCredited, ctSecrets, ctStoppedSum;
  std::set<ULONG> setDead, setStopped;
  ULONG ulStyle;
  BOOL bFinalDown;
};
static std::map<std::string, Kept> _mapKept;

static std::string SaveKey(const CTFileName &fnm) {
  std::string s = fnm.str_String;
  for (size_t i = 0; i < s.size(); i++) s[i] = (char)tolower((UBYTE)s[i]);
  return s;
};

static void NewRun(const CTFileName &strLevel, BOOL bFromSave) {
  _mapKept.clear();
  _bRun = TRUE;
  _bFromSave = bFromSave;
  _bCounted = FALSE;
  _bEnded = FALSE;
  _bReported = FALSE;
  _strLevel = strLevel;
  _tmPlayed = 0.0f;
  _ctRestarts = 0;
  _ctDeaths = _ctCredited = 0;
  _setDead.clear();
  _setStopped.clear();
  _ctStoppedSum = 0;
  _ulStyle = _ulStyleSeen = 0;
  _ctSecrets = 0;
  _bHurt = FALSE;
  _fHealthWas = -1.0f;
  _ulCheats = 0;
  _ctOobReturns = 0;
  _tmOob = 0.0f;
  _bFinalDown = FALSE;
};

static CTString Clock(FLOAT tm) {
  const INDEX iMin = (INDEX)(tm / 60.0f);
  return CTString(0, "%d:%06.3f", iMin, tm - iMin * 60.0f);
};

static INDEX RealTotal(void) { return _cStart.ctSam - _cStart.ctDeadSum - _ctStoppedSum; };

static CTString Line(const char *strHow) {
  const INDEX ctReal = RealTotal();
  CTString strCheats = "none";
  if (_ulCheats != 0) {
    strCheats = "";
    if (_ulCheats & 1) strCheats += " god";
    if (_ulCheats & 2) strCheats += " invisible";
    if (_ulCheats & 4) strCheats += " fly";
    if (_ulCheats & 8) strCheats += " ghost";
    if (_ulCheats & 16) strCheats += " infinite-coins";
  }
  // (out of the map: marked only if he was - the unrestricted mode's run, or brought back in the restricted one)
  const CTString strOob = _tmOob > 0.0f || _ctOobReturns > 0
    ? CTString(0, "; OUT OF THE MAP %.2f s, brought back %d times", _tmOob, _ctOobReturns) : CTString("");
  return CTString(0, "%s %s %s%s; kills %d of %d (%.1f%%; Sam's count %d: %d in dead spawners, %d left in stopped "
    "ones; Sam credited %d); style %u; secrets %d of %d; restarts %d; %s; cheats: %s%s",
    _strLevel.FileName().str_String, strHow, Clock(_tmPlayed).str_String, _bFromSave ? " (from a save)" : "", _ctDeaths,
    ctReal, ctReal > 0 ? 100.0f * _ctDeaths / ctReal : 0.0f, _cStart.ctSam, _cStart.ctDeadSum, _ctStoppedSum, _ctCredited,
    _ulStyle, _ctSecrets, _cStart.ctSecrets, _ctRestarts, _bHurt ? "hurt" : "NO DAMAGE", strCheats.str_String,
    strOob.str_String);
};

// the run into the log and Mods\UltraSam\LevelRuns.txt (the game's log is written anew each start)
static void Report(const char *strHow) {
  // (a second's play at least - not the menu's own world)
  if (!_bRun || _bReported || _tmPlayed < 1.0f) return;
  _bReported = TRUE;
  const CTString str = Line(strHow);
  US_LOG(SB_TAG " level run: %s\n", str.str_String);
  CreateDirectoryA((_fnmApplicationPath + "Mods\\UltraSam").str_String, NULL);
  FILE *f = fopen((_fnmApplicationPath + "Mods\\UltraSam\\LevelRuns.txt").str_String, "a");
  if (f == NULL) return;
  char achWhen[32] = "";
  const time_t t = time(NULL);
  strftime(achWhen, sizeof(achWhen), "%Y-%m-%d %H:%M", localtime(&t));
  fprintf(f, "%s  %s\n", achWhen, str.str_String);
  fclose(f);
};

static void DropHold(void);
static void EndFinal(BOOL bCamera);
static BOOL _bHolding = FALSE;
// (the game stopped with a run on - a load stops it first: a save of the run's level next is a restart, else the run's
// over, told then. Told at the stop, a load's restart had never counted: every run of the owner's said "restarts 0")
static BOOL _bStopped = FALSE;
static BOOL _bStopHeld = FALSE;       // ...with its end window up

void OnWorldLoad(CWorld *pwo, const CTFileName &fnmWorld) {
  const CTFileName strWorld = pwo != NULL && pwo->wo_fnmFileName != "" ? pwo->wo_fnmFileName : fnmWorld;
  const BOOL bSave = fnmWorld.FileExt() == ".sav";
  // (the end window gone with its world: a save loaded in it - back in the level, its run not over)
  const BOOL bWasHolding = _bHolding || _bStopHeld;
  const BOOL bStopped = _bStopped;
  DropHold();
  _bStopped = _bStopHeld = FALSE;
  // (a save of this run's level, before its end: a restart - the run goes on, its time kept. One starting the level over
  // - RESTART MISSION's, Sam's own under ULTRAKILL's rules (Checkpoints.h) - a new run, as a level's start)
  const BOOL bStartsOver = bSave && checkpoints::StartsOver(fnmWorld);
  if (bSave && !bStartsOver && _bRun && (!_bEnded || bWasHolding) && strWorld == _strLevel) {
    _bEnded = FALSE;
    _bReported = FALSE;
    _ctRestarts++;
    _fHealthWas = -1.0f;
    _ulStyleSeen = 0;
    _bFinalDown = FALSE;
    // (its numbers back to the save's, if it's one of this run's)
    std::map<std::string, Kept>::const_iterator it = _mapKept.find(SaveKey(fnmWorld));
    if (it != _mapKept.end()) {
      const Kept &k = it->second;
      _ctDeaths = k.ctDeaths;
      _ctCredited = k.ctCredited;
      _ctSecrets = k.ctSecrets;
      _ctStoppedSum = k.ctStoppedSum;
      _setDead = k.setDead;
      _setStopped = k.setStopped;
      _ulStyle = k.ulStyle;
      _bFinalDown = k.bFinalDown;
    }
    return;
  }
  if (_bRun && !_bEnded) {
    Report(bStartsOver && strWorld == _strLevel ? "started over after" : bStopped ? "stopped after" : "left after");
  }
  NewRun(strWorld, bSave && !bStartsOver);
};

void OnStep(CEntity *pen) {
  if (!_bRun || _bEnded || pen == NULL) return;
  // (its count at its first tick with him in it - Sam's own made as he came; a run from a save: as it is then)
  if (!_bCounted) {
    _bCounted = TRUE;
    _bCoopStart = seriouscoop::AtStart();
    Analyze(_cStart, FALSE, FALSE);
  }
  const BOOL bCamera = player::PropEntity(pen, player::PROP_CAMERA) != NULL;
  // (the game's last boss dead: the run done as his ending takes the player - its camera, or its markers walking him)
  if (_bFinalDown && (bCamera || player::PropEntity(pen, player::PROP_ACTION_MARKER) != NULL)) {
    EndFinal(bCamera);
    return;
  }
  // (its time: his in control - not a level's intro, nor the wait for the game's ending, its last boss dead)
  if (bCamera) return;
  if (!_bFinalDown) _tmPlayed += _pTimer->TickQuantum;
  // (the style points: the meter's total since the world's load - a load starts it anew)
  const ULONG ulNow = style::Total();
  if (ulNow < _ulStyleSeen) _ulStyleSeen = 0;
  _ulStyle += ulNow - _ulStyleSeen;
  _ulStyleSeen = ulNow;
  const FLOAT fHealth = ((CLiveEntity *)pen)->en_fHealth;
  if (_fHealthWas >= 0.0f && fHealth < _fHealthWas - 0.01f) _bHurt = TRUE;
  _fHealthWas = fHealth;
  if (_pShell->GetINDEX("cht_bGod")) _ulCheats |= 1;
  if (_pShell->GetINDEX("cht_bInvisible")) _ulCheats |= 2;
  if (_pShell->GetINDEX("cht_bFly")) _ulCheats |= 4;
  if (_pShell->GetINDEX("cht_bGhost")) _ulCheats |= 8;
  // (ours by its variable: the players' build has no console name for it - D-050)
  if (coins::us_bInfiniteCoins) _ulCheats |= 16;
};

void OnOutOfMap(BOOL bReturned, FLOAT tmOut) {
  if (!_bRun || _bEnded) return;
  _tmOob += tmOut;
  if (bReturned) _ctOobReturns++;
};

void OnEnemyDeath(CEntity *penEnemy) {
  // (an enemy's death - anything's kill, as ULTRAKILL counts; each once)
  if (!_bRun || _bEnded || penEnemy == NULL || player::PropIndex(penEnemy, ENEMY_TEMPLATE, 0)) return;
  if (_setDead.insert(penEnemy->en_ulID).second) _ctDeaths++;
  // (the game's last boss: the run done with him - its window as his ending begins)
  if (!_bFinalDown && IsFinalBoss(penEnemy)) {
    _bFinalDown = TRUE;
    _ctFinals++;
    US_LOG(SB_TAG " level end: %s dead, the game's last boss - the run's time stopped at %s, its window as his ending "
      "takes the player\n", ClassName(penEnemy), Clock(_tmPlayed).str_String);
  }
};

void OnSendEvent(CEntity *pen, const CEntityEvent &ee) {
  if (!_bRun || _bEnded || pen == NULL) return;
  const SLONG sl = ee.ee_slEvent;
  if (sl == EV_DEATH) {
    // (the engine's own EDeath isn't listened to - Damage.cpp tells OnEnemyDeath; an entity's sent one counts here)
    if (IsDerivedFromClass(pen, "Enemy Base")) OnEnemyDeath(pen);
  } else if (sl == EV_STOP || sl == EV_DEACTIVATE) {
    // (a spawner stopped - it ends, its leftover never to come; a destroyable one's deactivation only pauses it)
    if (!IsDerivedFromClass(pen, "Enemy Spawner")) return;
    const INDEX iKind = player::PropIndex(pen, SPAWNER_KIND, 0);
    if (iKind == KIND_TELEPORTER || (iKind == KIND_DESTROYABLE && sl == EV_DEACTIVATE)) return;
    if (_cStart.setDeadIds.count(pen->en_ulID) || !_setStopped.insert(pen->en_ulID).second) return;
    _ctStoppedSum += Max(player::PropIndex(pen, SPAWNER_TOTAL, 0), (INDEX)0);
  } else if (sl == EV_KILLEDENEMY) {
    if (IsOfClass(pen, "Player")) _ctCredited++;
  } else if (sl == EV_SECRETFOUND) {
    if (IsOfClass(pen, "Player")) _ctSecrets++;
  } else if (sl == EV_TRIGGER) {
    // (the level's end: its world link triggered)
    if (IsOfClass(pen, "World link")) {
      _bEnded = TRUE;
      Report("done in");
    }
  }
};

void OnGameSave(const CTFileName &fnmSave) {
  if (!_bRun || _bEnded) return;
  Kept &k = _mapKept[SaveKey(fnmSave)];
  k.ctDeaths = _ctDeaths;
  k.ctCredited = _ctCredited;
  k.ctSecrets = _ctSecrets;
  k.ctStoppedSum = _ctStoppedSum;
  k.setDead = _setDead;
  k.setStopped = _setStopped;
  k.ulStyle = _ulStyle;
  k.bFinalDown = _bFinalDown;
};

void OnGameStop(void) {
  // (told at the next world's load: a restart, or the run over; or at the plugin's end)
  if (_bHolding) _bStopHeld = TRUE;
  DropHold();
  if (_bRun) _bStopped = TRUE;
};

void Shutdown(void) {
  if (_bRun && !_bEnded) Report("stopped after");
  _bRun = FALSE;
};

// --- the level's end window: Sam's level change held till it's done
INDEX us_bEndWindow = TRUE;
CTString us_strEndTest = "";

typedef void (CNetworkLibrary::*CChangeLevel)(const CTFileName &fnmNextLevel, BOOL bRemember, INDEX iUserData);
static CChangeLevel _pChangeLevel = NULL;
static BOOL _bHooked = FALSE;
static BOOL _bLeaving = FALSE;        // let go, the next level not come yet
static CTFileName _fnmNext;           // the change held: its arguments
static BOOL _bNextRemember = FALSE;
static INDEX _iNextUserData = 0;
static ULONG _ctHeld = 0, _ctLetGo = 0;
static CTString _strRanks = "none yet";

class CNetworkHook : public CNetworkLibrary {
public:
  void P_ChangeLevel(const CTFileName &fnmNextLevel, BOOL bRemember, INDEX iUserData);
};

// the difficulty's column in LevelRanks.txt: TOURIST, NORMAL, SERIOUS (the menu's three; a save of another one - Easy with
// Normal, Hard and Mental with Serious)
static INDEX DifficultyColumn(void) {
  const CSessionProperties *psp = (const CSessionProperties *)_pNetwork->GetSessionProperties();
  if (psp == NULL) return 1;
  const INDEX i = (INDEX)psp->sp_gdGameDifficulty;   // (-1 Tourist .. 3 Serious)
  return psp->sp_bMental || i >= 2 ? 2 : i < 0 ? 0 : 1;
};

// the level's S time, S style and S kills from Mods\UltraSam\LevelRanks.txt ("<level> <m:ss or -> <points or -> <kills on
// TOURIST> <on NORMAL> <on SERIOUS> <enemies there on TOURIST> <on NORMAL> <on SERIOUS>", a "-" - none of its own); FALSE -
// no such level there
static BOOL TableS(const CTString &strLevel, FLOAT &tmS, INDEX &ctStyleS, INDEX &ctKillsS, INDEX &ctThere) {
  tmS = -1.0f;
  ctStyleS = -1;
  ctKillsS = -1;
  ctThere = -1;
  FILE *f = fopen((_fnmApplicationPath + "Mods\\UltraSam\\LevelRanks.txt").str_String, "r");
  if (f == NULL) return FALSE;
  char strLine[512];
  BOOL bFound = FALSE;
  while (!bFound && fgets(strLine, sizeof(strLine), f) != NULL) {
    char *pch = strstr(strLine, "//");
    if (pch != NULL) *pch = 0;
    char strKey[128] = "", strTime[64] = "", strStyle[64] = "", astrKills[3][64] = { "", "", "" };
    char astrThere[3][64] = { "", "", "" };
    if (sscanf(strLine, "%127s %63s %63s %63s %63s %63s %63s %63s %63s", strKey, strTime, strStyle, astrKills[0], astrKills[1],
      astrKills[2], astrThere[0], astrThere[1], astrThere[2]) < 1 || strcmp(strKey, strLevel.str_String) != 0) {
      continue;
    }
    bFound = TRUE;
    INDEX iMin = 0;
    FLOAT fSec = 0.0f;
    if (sscanf(strTime, "%ld:%f", &iMin, &fSec) == 2) tmS = iMin * 60.0f + fSec;
    INDEX ct = 0;
    if (sscanf(strStyle, "%ld", &ct) == 1 && ct > 0) ctStyleS = ct;
    if (sscanf(astrKills[DifficultyColumn()], "%ld", &ct) == 1 && ct > 0) ctKillsS = ct;
    if (sscanf(astrThere[DifficultyColumn()], "%ld", &ct) == 1 && ct > 0) ctThere = ct;
  }
  fclose(f);
  return bFound;
};

// a number's rank (0 D .. 4 S): its thresholds passed, each its share of the S (bLess: the less the better - the time)
static INDEX Rank(FLOAT f, FLOAT fS, const FLOAT *afLadder, BOOL bLess) {
  INDEX iRank = 0;
  for (INDEX i = 0; i < 4; i++) {
    const FLOAT fAt = fS * afLadder[i];
    if (bLess ? f <= fAt : f >= fAt) iRank = i + 1;
  }
  return iRank;
};

static CTString Difficulty(void) {
  const CSessionProperties *psp = (const CSessionProperties *)_pNetwork->GetSessionProperties();
  if (psp == NULL) return "";
  static const char *const astr[5] = { "TOURIST", "EASY", "NORMAL", "HARD", "SERIOUS" };
  const char *str = psp->sp_bMental ? "MENTAL" : astr[Clamp((INDEX)psp->sp_gdGameDifficulty + 1, 0L, 4L)];
  return CTString(0, "-- %s --", str);
};

// The window's numbers and ranks from the run
static void Fill(endwindow::Result &r) {
  CWorld *pwo = IWorld::GetWorld();
  r.strTitle = levelname::Title(pwo);
  r.strDifficulty = Difficulty();
  r.tmTime = _tmPlayed;
  r.ctKills = _ctDeaths;
  r.ctStyle = (INDEX)_ulStyle;
  r.ctRestarts = _ctRestarts;
  r.bNoDamage = !_bHurt;
  r.bCheats = _ulCheats != 0;
  r.ctSecrets = _ctSecrets;
  r.ctSecretsAll = _cStart.ctSecrets;
  // (tests: the look's numbers given)
  if (us_strEndTest != "") {
    FLOAT tm = r.tmTime;
    INDEX ctK = r.ctKills, ctS = r.ctStyle, ctR = r.ctRestarts, iNoDmg = r.bNoDamage, iCheats = r.bCheats;
    INDEX ctSec = r.ctSecrets, ctSecAll = r.ctSecretsAll;
    sscanf(us_strEndTest.str_String, "%f %ld %ld %ld %ld %ld %ld %ld", &tm, &ctK, &ctS, &ctR, &iNoDmg, &iCheats, &ctSec,
      &ctSecAll);
    r.tmTime = tm;
    r.ctKills = ctK;
    r.ctStyle = ctS;
    r.ctRestarts = ctR;
    r.bNoDamage = iNoDmg != 0;
    r.bCheats = iCheats != 0;
    r.ctSecrets = ctSec;
    r.ctSecretsAll = ctSecAll;
  }
  // the S's: the table's (the owner's: his kills on that difficulty, his time, his style), else by the enemies - the kills'
  // 95 % of the real count
  const INDEX ctReal = Max(RealTotal(), (INDEX)1);
  FLOAT tmS;
  INDEX ctStyleS, ctKillsS, ctThere;
  const BOOL bTable = TableS(_strLevel.FileName(), tmS, ctStyleS, ctKillsS, ctThere);
  const BOOL bTimeOwn = tmS > 0.0f, bStyleOwn = ctStyleS > 0, bKillsOwn = ctKillsS > 0;
  // (the table's made with Serious co-op's enemies there (SeriousCoop.h), as the mod comes. Turned off by a player: fewer of
  // them, the same share of his - or an S never to be had. With them: the table to the unit - the count's a few apart by who
  // counted first, Sam or us (the Grand Cathedral 1194 come to from the level before, 1178 started). A save's run: its count
  // is that moment's - the table as it is)
  const INDEX ctStart = _cStart.ctSam - _cStart.ctDeadSum;
  const FLOAT fShare = !_bCoopStart && !_bFromSave && ctStart > 0 && ctStart < ctThere ? (FLOAT)ctStart / ctThere : 1.0f;
  if (bTimeOwn) tmS *= fShare;
  if (bStyleOwn) ctStyleS = Max((INDEX)floorf(ctStyleS * fShare + 0.5f), (INDEX)1);
  if (bKillsOwn) ctKillsS = Max((INDEX)floorf(ctKillsS * fShare + 0.5f), (INDEX)1);
  if (!bTimeOwn) tmS = 3.0f * ctReal;
  if (!bStyleOwn) ctStyleS = 150 * ctReal;
  const FLOAT fKillsS = bKillsOwn ? (FLOAT)ctKillsS : 0.95f * ctReal;
  static const FLOAT afTime[4] = { 2.0f, 1.4f, 1.15f, 1.0f }, afKills[4] = { 0.5f, 0.78f, 0.92f, 1.0f };
  static const FLOAT afStyle[4] = { 0.3f, 0.6f, 0.85f, 1.0f };
  r.iTimeRank = Rank(r.tmTime, tmS, afTime, TRUE);
  r.iKillsRank = Rank((FLOAT)r.ctKills, fKillsS, afKills, FALSE);
  r.iStyleRank = Rank((FLOAT)r.ctStyle, (FLOAT)ctStyleS, afStyle, FALSE);
  // the total: ULTRAKILL's - summed less the restarts, a third of it rounded; P all three S, none, no cheats
  const INDEX iSum = r.iTimeRank + r.iKillsRank + r.iStyleRank;
  if (iSum == 12 && r.ctRestarts == 0 && !r.bCheats) {
    r.iTotal = 5;
  } else {
    r.iTotal = Clamp((INDEX)floorf((iSum - r.ctRestarts) / 3.0f + 0.5f), 0L, 4L);
  }
  _strRanks.PrintF("S time %s (%s), S kills %.1f of %d (%s), S style %d (%s)%s%s", CTString(0, "%d:%06.3f", (INDEX)(tmS / 60.0f),
    tmS - (INDEX)(tmS / 60.0f) * 60.0f).str_String, bTimeOwn ? "his run" : "a placeholder, 3 s an enemy", fKillsS, ctReal,
    bKillsOwn ? CTString(0, "his table, column %d", DifficultyColumn() + 1).str_String : "95 % of the count",
    ctStyleS, bStyleOwn ? "his run" : "a placeholder, 150 an enemy", bTable ? "" : "; not in LevelRanks.txt",
    fShare < 1.0f ? CTString(0, "; %d enemies there for the table's %d: its share", ctStart, ctThere).str_String : "");
};

// (Sam's own end of a level - its PAA_SHOWSTATS marker: his view not drawn while its stats are up, PLF_DONTRENDER, then
// "m_ulFlags&=!PLF_DONTRENDER" as they close (Player.es) - a logical not, all of his flags gone, PLF_INITIALIZED too:
// his view a black dummy one (RenderGameView) till the next level comes. Sam's own change comes at once - none sees it;
// ours held for the window, it stayed black behind it, its sounds alone (the owner, 2026-11-03: "a black screen, no HUD,
// the stats' sounds"). Given back while the window's up: drawn, not a dummy)
static const ULONG PROP_PLAYER_FLAGS = (401UL << 8) | 7;   // CPlayer::m_ulFlags
static const ULONG PLF_INITIALIZED = 1UL << 0, PLF_DONTRENDER = 1UL << 5;
static ULONG _ctViewsBack = 0;
INDEX us_bEndViewBack = TRUE;

static void ViewBack(void) {
  if (!us_bEndViewBack) return;
  CEntity *pen = player::Local();
  ULONG *pul = pen != NULL ? (ULONG *)player::Prop(pen, PROP_PLAYER_FLAGS) : NULL;
  if (pul == NULL || ((*pul & PLF_INITIALIZED) && !(*pul & PLF_DONTRENDER))) return;
  *pul = (*pul | PLF_INITIALIZED) & ~PLF_DONTRENDER;
  _ctViewsBack++;
};

// (the game's last boss's window: up once - a level change his ending may ask after it isn't held for another)
static BOOL _bFinalShown = FALSE;
// (the game's ending let go: the fire that let it go kept from Sam till it's up - a new press of his cuts its camera)
static BOOL _bFireOut = FALSE;
static ShellVar<INDEX> _svFire("ctl_bFire");

// The window up, the game held still behind it: the level's change to fnmNextLevel held - or none, "" (the game's last
// boss dead, his ending to go on)
static BOOL Hold(const CTFileName &fnmNextLevel, BOOL bRemember, INDEX iUserData) {
  // (one held already: another level's change asked meanwhile - the first stays, as Sam's own takes the first)
  if (_bHolding) return TRUE;
  // (the run's level ended - by its world link, or its last boss - played here alone, the window there to be seen)
  if (!us_bEndWindow || !_bRun || !_bEnded || _bLeaving || _bFinalShown || _pNetwork->IsPlayingDemo() ||
    !hud::CanDraw()) {
    return FALSE;
  }
  const CSessionProperties *psp = (const CSessionProperties *)_pNetwork->GetSessionProperties();
  if (psp == NULL || !psp->sp_bSinglePlayer) return FALSE;
  CEntity *penPlayer = player::Local();
  if (penPlayer == NULL || !(penPlayer->GetFlags() & ENF_ALIVE)) return FALSE;
  // (a story's recap, not a level - The Second Encounter's own first, In The Last Episode: over before a second of it was played
  // (Report's own measure), nobody killed - on to the next at once. A new player's first sight of the mod was its window: C for
  // 0:00.150. Not a test's, its numbers given)
  if (_tmPlayed < 1.0f && _ctDeaths == 0 && us_strEndTest == "") {
    US_LOG(SB_TAG " level end: %s: nothing of it played (%.2f s; %d enemies there) - on to %s\n", _strLevel.FileName().str_String,
      _tmPlayed, _cStart.ctSam, fnmNextLevel.str_String);
    return FALSE;
  }
  _bHolding = TRUE;
  _fnmNext = fnmNextLevel;
  _bNextRemember = bRemember;
  _iNextUserData = iUserData;
  _ctHeld++;
  endwindow::Result r;
  Fill(r);
  endwindow::Open(r);
  timestop::Hold(TRUE);
  ViewBack();
  if (fnmNextLevel != "") {
    US_LOG(SB_TAG " level end: the change to %s held for its window (%s)\n", fnmNextLevel.str_String,
      _strRanks.str_String);
  }
  return TRUE;
};

// (the game's last boss dead, his ending taking the player: the run done, the window over the ending's start)
static void EndFinal(BOOL bCamera) {
  _bEnded = TRUE;
  Report("done in");
  const BOOL bHeld = Hold(CTFileName(), FALSE, 0);
  _bFinalShown = TRUE;
  US_LOG(SB_TAG " level end: the game's ending begins (%s) - %s (%s)\n", bCamera ? "its camera" : "its markers walk him",
    bHeld ? "held for its window" : "no window", _strRanks.str_String);
};

void CNetworkHook::P_ChangeLevel(const CTFileName &fnmNextLevel, BOOL bRemember, INDEX iUserData) {
  if (Hold(fnmNextLevel, bRemember, iUserData)) return;
  (this->*_pChangeLevel)(fnmNextLevel, bRemember, iUserData);
};

void Init(void) {
  _pChangeLevel = &CNetworkLibrary::ChangeLevel;
  HFuncPatch hPatch = CreatePatch(_pChangeLevel, &CNetworkHook::P_ChangeLevel, "UltraSam: CNetworkLibrary::ChangeLevel()");
  _bHooked = hPatch != NULL && hPatch->IsPatched();
  if (!_bHooked) CPrintF(SB_TAG " level end: couldn't hook CNetworkLibrary::ChangeLevel - no end window\n");
};

static void DropHold(void) {
  _bHolding = _bLeaving = _bFireOut = _bFinalShown = FALSE;
  endwindow::Close();
  timestop::Hold(FALSE);
};

void OnFrame(void) {
  if (_bHolding) ViewBack();
  if (_bFireOut && _svFire.Get(0) == 0) _bFireOut = FALSE;
  if (!_bHolding || !endwindow::WantsNext()) return;
  // (let go: the game on again, Sam's change as it was asked)
  _bHolding = FALSE;
  _ctLetGo++;
  endwindow::Close();
  timestop::Hold(FALSE);
  // (the game's last boss's: no level to change to - his ending goes on)
  if (_fnmNext == "") {
    _bFireOut = TRUE;
    US_LOG(SB_TAG " level end: on with the game's ending\n");
    return;
  }
  _bLeaving = TRUE;
  US_LOG(SB_TAG " level end: on to %s\n", _fnmNext.str_String);
  (_pNetwork->*_pChangeLevel)(_fnmNext, _bNextRemember, _iNextUserData);
};

BOOL Holding(void) { return _bHolding || _bLeaving || _bFireOut; };

BOOL GameEnding(void) { return _bRun && _bFinalDown; };

// Global.es's ETrigger (its class 0, its 7th event): who caused it
struct Trigger : public CEntityEvent {
  CEntityPointer penCaused;
  Trigger() : CEntityEvent(EV_TRIGGER) {};
  CEntityEvent *MakeCopy(void) { return new Trigger(*this); };
};

void TestEnd(CEntity *penPlayer) {
  if (penPlayer == NULL) return;
  FOREACHINDYNAMICCONTAINER(penPlayer->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *pen = &*iten;
    if (!IsOfClass(pen, "World link")) continue;
    Trigger e;
    e.penCaused = penPlayer;
    pen->SendEvent(e);
    US_LOG(SB_TAG " level run: its world link \"%s\" triggered\n", pen->GetName().str_String);
    return;
  }
  US_LOG(SB_TAG " level run: no world link\n");
};

CTString Status(void) {
  // (the game's ending now: its camera on him, its markers walking him, or he's in control; the game finished - Sam's end)
  CTString strEnding;
  if (_bRun && _bFinalDown) {
    CEntity *pen = player::Local();
    const BOOL bCamera = pen != NULL && player::PropEntity(pen, player::PROP_CAMERA) != NULL;
    const BOOL bMarkers = pen != NULL && player::PropEntity(pen, player::PROP_ACTION_MARKER) != NULL;
    strEnding.PrintF(" (now his ending: %s%s%s)", bCamera ? "its camera" : "", bCamera && bMarkers ? ", " : "",
      bMarkers ? "its markers" : !bCamera ? "in his control" : "");
  }
  if (_pNetwork->IsGameFinished()) strEnding += ", the game finished";
  const CTString strEnd(0, "; level end %s%s: %s, held %u, let go %u, his view given back %u, the game's last boss "
    "down %u%s; ranks: %s", _bHooked ? "hooked" : "NOT HOOKED", us_bEndWindow ? "" : " (window off)", _bHolding ?
    "HOLDING" : _bLeaving ? "leaving" : _bFireOut ? "his fire kept out" : "-", _ctHeld, _ctLetGo, _ctViewsBack, _ctFinals,
    strEnding.str_String, _strRanks.str_String);
  if (!_bRun) return "level run: none" + strEnd;
  return CTString(0, "level run: %s", Line(_bEnded ? "done in" : "so far").str_String) + strEnd;
};

}; // namespace

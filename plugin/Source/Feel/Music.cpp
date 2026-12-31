/* UltraSam - the music. See Music.h. */
#include "StdH.h"
#include "RealTime.h"
#include "Music.h"
#include "Player.h"
#include "SBridge.h"
#include <Engine/Sound/SoundLibrary.h>
#include <Engine/Sound/SoundData.h>
#include <Engine/Sound/SoundObject.h>
#include <map>
#include <string>
#include <stdio.h>

namespace music {

INDEX us_bSamsMusic = FALSE;
CTString us_strMusic = "";          // (tests) a track over the table's, in a game
CTString us_strMenuMusic = "";      // (tests) ...on the title menu
FLOAT us_fMusicVolume = 1.0f;
FLOAT us_fMenuCutoff = 3500.0f;
FLOAT us_fMusicFade = 1.0f;         // ULTRAKILL's MusicManager.fadeSpeed (its default 1: a second across)

static ULONG _ctSilenced = 0;

// Mods\UltraSam\Music.txt: a level (its world file's name) -> its track; "menu", "default"
static std::map<std::string, std::string> _mapTracks;
static CTString _strLevel = "";      // the level now (its world file's name)
static CTString _strLevelTrack = ""; // the table's track for it
static CTString _strMenuTrack = "";

static void ReadTable(void) {
  _mapTracks.clear();
  FILE *f = fopen((_fnmApplicationPath + "Mods\\UltraSam\\Music.txt").str_String, "r");
  if (f == NULL) return;
  char strLine[512];
  while (fgets(strLine, sizeof(strLine), f) != NULL) {
    char *pchComment = strstr(strLine, "//");
    if (pchComment != NULL) *pchComment = 0;
    char strKey[128] = "", strTrack[128] = "";
    if (sscanf(strLine, "%127s %127s", strKey, strTrack) == 2) _mapTracks[strKey] = strTrack;
  }
  fclose(f);
};

// (a level not there: the default's; the menu has its own or none)
static CTString Track(const char *strKey) {
  std::map<std::string, std::string>::const_iterator it = _mapTracks.find(strKey);
  if (it == _mapTracks.end() && strcmp(strKey, "menu") != 0) it = _mapTracks.find("default");
  return it != _mapTracks.end() ? CTString(it->second.c_str()) : CTString("");
};

// ours: the battle version (<name>.wav) and the calm one (<name>_Clean.wav, if there), started together - one length,
// the same samples' time - and kept so, only their volumes crossing (MusicManager: both always playing)
enum { BATTLE = 0, CALM = 1 };
static CSoundObject *_apso[2] = { NULL, NULL };
static BOOL _bPair = FALSE;         // the calm one there too
static FLOAT _fBattle = 0.0f;       // the battle version's share now (1: all)
static BOOL _bSnap = TRUE;          // a new track: its share as wanted at once
static BOOL _bInGame = FALSE;
static CTString _strPlaying = "";
static CTString _strFailed = "";
static FLOAT _fMenuWet = 0.0f;      // the menu's filter on ours now (1: full, easing out)
static DOUBLE _tLast = -1.0;

// Sam's own music state: his level's MusicHolder (class 222) and its m_mtCurrentMusic (103) - light, medium, heavy,
// event, continuous (MusicHolder.es: medium and heavy by the score of the enemies fighting him near, an event by a
// trigger - a boss's)
static CEntity *_penHolder = NULL;
static BOOL _bLooked = FALSE;
static INDEX _iSams = -1;
static BOOL _bBossesLogged = FALSE;
static const ULONG PROP_CURRENT_MUSIC = (222UL << 8) | 103;
enum { MT_LIGHT = 0, MT_MEDIUM = 1, MT_HEAVY = 2, MT_EVENT = 3, MT_CONTINUOUS = 4 };
static const char *const _astrSams[5] = { "light", "medium", "heavy", "event", "continuous" };

// Sam's fuss makers - the enemies fighting the player now (EnemyBase.es: AddToFuss as one starts on him, RemoveFromFuss
// as it dies or gives up, 10 s with no fuss): his MusicHolder's m_cenFussMakers - not a property, the member right after
// its last one, m_iSubChannel4 (134). ULTRAKILL's battle music is this (an enemy awake - PlayBattleMusic; the last of
// them dead - PlayCleanMusic); Sam's medium music follows it only where a level lets it: TSE's last level asks a score
// of 1000000 for it (never), its fights cued by its triggers' continuous Fight03 - ours stayed calm through all of them
// (the owner, 2026-11-20: "the track there has no fight version, so ours plays the calm one all along - it's odd")
static const ULONG PROP_SUBCHANNEL4 = (222UL << 8) | 134;
static INDEX _iFussOk = 0;    // the list where it's thought to be: 1 - seen holding an enemy of the world; -1 - not (Sam's
                              // own state then, as before); 0 - not seen holding one yet
static INDEX _ctFuss = -1;
INDEX FussNow(void) { return _ctFuss; };

// (read under a guard: a wrong guess at the place reads garbage, not a crash)
static INDEX ReadFuss(const CDynamicContainer<CEntity> *pc, CEntity **ppenFirst) {
  __try {
    const INDEX ct = pc->Count();
    *ppenFirst = NULL;
    if (ct > 0 && ct <= 4096) *ppenFirst = ((CDynamicContainer<CEntity> *)pc)->Pointer(0);
    return ct;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return -1;
  }
};

static INDEX FussMakers(CEntity *penHolder) {
  if (_iFussOk < 0) return -1;
  void *p = player::Prop(penHolder, PROP_SUBCHANNEL4);
  if (p == NULL) {
    _iFussOk = -1;
    return -1;
  }
  const CDynamicContainer<CEntity> *pc = (const CDynamicContainer<CEntity> *)((UBYTE *)p + sizeof(INDEX));
  CEntity *penFirst = NULL;
  const INDEX ct = ReadFuss(pc, &penFirst);
  BOOL bOk = ct >= 0 && ct <= 4096;
  if (bOk && _iFussOk == 0 && ct > 0) {
    // (its first one an enemy among the world's entities - its pointer looked for, not followed, before it's trusted)
    BOOL bThere = FALSE;
    CWorld *pwo = penHolder->GetWorld();
    if (pwo != NULL && penFirst != NULL) {
      FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
        if (&*iten == penFirst) { bThere = TRUE; break; }
      }
    }
    bOk = bThere && IsDerivedFromClass(penFirst, "Enemy Base");
    if (bOk) {
      _iFussOk = 1;
      US_LOG(SB_TAG " music: Sam's fuss makers read - %d now, the first %s\n", ct,
        penFirst->GetClass()->ec_pdecDLLClass->dec_strName);
    }
  }
  if (!bOk) {
    _iFussOk = -1;
    US_LOG(SB_TAG " music: Sam's fuss makers not where they were looked for (%d) - his own music's state instead\n", ct);
    return -1;
  }
  return ct;
};

static CEntity *Holder(void) {
  CWorld *pwo = IWorld::GetWorld();
  if (pwo == NULL) return NULL;
  if (!_bLooked) {
    _bLooked = TRUE;
    _penHolder = NULL;
    _iFussOk = 0;
    FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
      if (!(iten->GetFlags() & ENF_DELETED) && IsOfClass(iten, "MusicHolder")) {
        _penHolder = iten;
        break;
      }
    }
  }
  if (_penHolder != NULL && (_penHolder->GetFlags() & ENF_DELETED)) _penHolder = NULL;
  return _penHolder;
};

// ULTRAKILL's battle music while enemies fight (Enemy: PlayBattleMusic as one wakes, PlayCleanMusic as the last dies) -
// here Sam's fuss makers, any; his list not read - his own say: his medium, heavy or event music
static BOOL Fighting(void) {
  CEntity *pen = Holder();
  _iSams = pen != NULL ? player::PropIndex(pen, PROP_CURRENT_MUSIC, -1) : -1;
  _ctFuss = pen != NULL ? FussMakers(pen) : -1;
  if (_ctFuss >= 0) return _ctFuss > 0;
  return _iSams == MT_MEDIUM || _iSams == MT_HEAVY || _iSams == MT_EVENT;
};

// A boss's fight (the owner, 2026-10-20: "a new track as a boss fight starts - for every boss bar"): Sam's boss bar is
// his MusicHolder's m_penBoss (100) while it's alive - an enemy with m_bBoss (CEnemyBase 144) puts itself there as it
// joins the fight (EnemyBase.es AddToFuss), his HUD draws its health. Its track: Music.txt's "boss:<level>:<class>",
// else "boss:<level>", else "boss" - none: the level's own goes on.
static const ULONG PROP_BOSS = (222UL << 8) | 100;
static const ULONG PROP_IS_BOSS = (310UL << 8) | 144;
static const ULONG PROP_TEMPLATE = (310UL << 8) | 86;   // CEnemyBase.m_bTemplate
static CTString _strBoss = "";       // the boss now (its class; "" none)
static CTString _strBossTrack = "";

static CTString BossTrack(const CTString &strClass) {
  const char *astrKeys[3] = { NULL, NULL, "boss" };
  const CTString strLevelClass = CTString("boss:") + _strLevel + ":" + strClass, strLevel = CTString("boss:") + _strLevel;
  astrKeys[0] = strLevelClass.str_String;
  astrKeys[1] = strLevel.str_String;
  for (INDEX i = 0; i < 3; i++) {
    std::map<std::string, std::string>::const_iterator it = _mapTracks.find(astrKeys[i]);
    // ("-": none of its own - the level's goes on; the owner, 2026-11-29: the Tower's secret frog dies at a poke)
    if (it != _mapTracks.end()) return it->second == "-" ? CTString("") : CTString(it->second.c_str());
  }
  return "";
};

CEntity *Boss(void) {
  CEntity *penHolder = Holder();
  CEntity *penBoss = penHolder != NULL ? player::PropEntity(penHolder, PROP_BOSS) : NULL;
  if (penBoss == NULL || !(penBoss->GetFlags() & ENF_ALIVE) || (penBoss->GetFlags() & ENF_DELETED)) return NULL;
  return penBoss;
};

// (Sam's wave fight: his MusicHolder's m_penCounter (102), an EnemyCounter (class 339) - m_iCountFrom (4), m_iCount (5);
// his HUD's bar while its count is over 0)
static const ULONG PROP_COUNTER = (222UL << 8) | 102;
static const ULONG PROP_COUNT_FROM = (339UL << 8) | 4, PROP_COUNT = (339UL << 8) | 5;

BOOL Counter(INDEX &ctLeft, INDEX &ctFrom) {
  CEntity *penHolder = Holder();
  CEntity *pen = penHolder != NULL ? player::PropEntity(penHolder, PROP_COUNTER) : NULL;
  if (pen == NULL || (pen->GetFlags() & ENF_DELETED)) return FALSE;
  ctLeft = player::PropIndex(pen, PROP_COUNT, -1);
  ctFrom = player::PropIndex(pen, PROP_COUNT_FROM, 0);
  return ctLeft > 0 && ctFrom > 0;
};

// (the counter itself while its bar's up)
static CEntity *CounterUp(void) {
  CEntity *penHolder = Holder();
  CEntity *pen = penHolder != NULL ? player::PropEntity(penHolder, PROP_COUNTER) : NULL;
  if (pen == NULL || (pen->GetFlags() & ENF_DELETED)) return NULL;
  return player::PropIndex(pen, PROP_COUNT, -1) > 0 && player::PropIndex(pen, PROP_COUNT_FROM, 0) > 0 ? pen : NULL;
};

// (its boss now, as Sam's HUD shows its bar: there and alive; none - his wave counter's bar, while it's up: a fight's
// track as well (the owner, 2026-11-29: "boss bars with no boss music" - the Ziggurat's 40 Kleers, its "Boss Boneman
// Line"; the Tower of Babylon's secret 9, its "Mighty Gizmo Line" - the only two counters in Sam's levels), the class in
// its key EnemyCounter. A boss's own bar first - with both up, the boss's fight is the one heard)
static void LookAtBoss(void) {
  CEntity *pen = Boss();
  if (pen == NULL) pen = CounterUp();
  const CTString strClass = pen != NULL ? CTString(pen->GetClass()->ec_pdecDLLClass->dec_strName) : CTString("");
  if (strClass != _strBoss) {
    _strBoss = strClass;
    _strBossTrack = strClass != "" ? BossTrack(strClass) : CTString("");
    US_LOG(SB_TAG " music: %s\n", strClass != "" ? (CTString("a boss's fight - ") + strClass + " (" +
      pen->GetName() + "), its track " + (_strBossTrack != "" ? _strBossTrack : CTString("none: the level's"))).str_String
      : "the boss's fight over");
  }
};

// (a level's bosses - every enemy with m_bBoss - into the log once it's loaded: which bars it has)
static void LogBosses(void) {
  CWorld *pwo = IWorld::GetWorld();
  if (pwo == NULL) return;
  CTString str = "";
  INDEX ct = 0;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    if ((iten->GetFlags() & ENF_DELETED) || !IsDerivedFromClass(iten, "Enemy Base")) continue;
    if (player::PropIndex(iten, PROP_IS_BOSS, 0) == 0) continue;
    // (a template - the editors' still ones in a box off the map, copied in by a spawner as the fight starts (the owner,
    // 2026-10-20) - said so: not where the fight is)
    const FLOAT3D v = iten->GetPlacement().pl_PositionVector;
    const BOOL bTemplate = player::PropIndex(iten, PROP_TEMPLATE, 0) != 0;
    if (ct < 12) str += CTString(0, "%s%s (%s, %u at %.0f %.0f %.0f%s)", ct > 0 ? ", " : "",
      iten->GetClass()->ec_pdecDLLClass->dec_strName, iten->GetName().str_String, iten->en_ulID, v(1), v(2), v(3),
      bTemplate ? ", a spawner's template" : "");
    ct++;
  }
  US_LOG(SB_TAG " music: %s's bosses: %d%s%s\n", _strLevel.str_String, ct, ct > 0 ? " - " : "", str.str_String);
  // (and its wave counters - the same bar while one's counting)
  CTString strCounters = "";
  INDEX ctCounters = 0;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    if ((iten->GetFlags() & ENF_DELETED) || !IsOfClass(iten, "EnemyCounter")) continue;
    if (ctCounters < 6) strCounters += CTString(0, "%s\"%s\" (%u, of %d)", ctCounters > 0 ? ", " : "",
      iten->GetName().str_String, iten->en_ulID, player::PropIndex(iten, PROP_COUNT_FROM, 0));
    ctCounters++;
  }
  if (ctCounters > 0) US_LOG(SB_TAG " music: %s's wave counters: %d - %s\n", _strLevel.str_String, ctCounters,
    strCounters.str_String);
};

// Sam's sound filter is one pole (the mixer: a sample's step taken by 1/f of the way), Unity's lowpass two (12 dB an
// octave): ours put lower (x0.52), so an octave over ULTRAKILL's cut-off is as quiet (-12 dB) as there. f for its fHz
// at the 44.1 kHz mixing.
static FLOAT FilterFor(FLOAT fHz) {
  if (fHz <= 0.0f) return 1.0f;
  const FLOAT fAlpha = 1.0f - exp(-2.0f * 3.14159265f * fHz * 0.52f / 44100.0f);
  return Clamp(1.0f / Max(fAlpha, 0.001f), 1.0f, 1000.0f);
};

// ULTRAKILL's pause: its music mixer's "Paused" snapshot at once (a lowpass at 3500 Hz - the VHS-like muffle), back
// to "Unpaused" over 0.5 s when it closes (MusicManager.FilterMusic / UnfilterMusic). In a game only.
static FLOAT MenuFilter(FLOAT fDt) {
  CGameAPI *pGame = GetGameAPI();
  const BOOL bMenu = _bInGame && pGame != NULL && pGame->IsMenuOn() && us_fMenuCutoff > 0.0f;
  _fMenuWet = bMenu ? 1.0f : Max(_fMenuWet - fDt / 0.5f, 0.0f);
  // (the step's share eased: none -> the cut-off's)
  const FLOAT fAlpha = Lerp(1.0f, 1.0f / FilterFor(us_fMenuCutoff), _fMenuWet);
  return 1.0f / Max(fAlpha, 0.001f);
};

// Every other music playing stopped: Sam's level music (his MusicHolder's channels, its events') and his title menu's -
// all SOF_MUSIC sounds but ours (as the engine knows them: each sound file's list of its objects playing it)
// (gathered first, stopped after: a stop takes the object off its sound's list - and the sound off the engine's, its
// last one gone - under the walk)
static void SilenceSams(void) {
  if (_pSound == NULL) return;
  CTSingleLock slSounds(&_pSound->sl_csSound, TRUE);
  CSoundObject *apso[16];
  INDEX ct = 0;
  FOREACHINLIST(CSoundData, sd_Node, _pSound->sl_ClhAwareList, itsd) {
    FOREACHINLIST(CSoundObject, so_Node, itsd->sd_ClhLinkList, itso) {
      CSoundObject *pso = itso;
      if (pso == _apso[BATTLE] || pso == _apso[CALM] || !(pso->so_slFlags & SOF_MUSIC) || !pso->IsPlaying()) continue;
      if (ct < 16) apso[ct++] = pso;
    }
  }
  for (INDEX i = 0; i < ct; i++) {
    apso[i]->Stop();
    _ctSilenced++;
  }
};

// The plugin's end: its objects stopped and deleted - not left on the engine's lists of each sound's objects (its
// CSoundLibrary::Clear at the game's end walked them: Engine.dll +0x77ef7, the game crashing as it closed, from 10-21)
void Shutdown(void) {
  for (INDEX i = 0; i < 2; i++) {
    if (_apso[i] == NULL) continue;
    _apso[i]->Stop();
    delete _apso[i];
    _apso[i] = NULL;
  }
};

static void StopOurs(void) {
  for (INDEX i = 0; i < 2; i++) {
    if (_apso[i] != NULL) _apso[i]->Stop();
  }
  _strPlaying = "";
};

static CTFileName FileOf(const CTString &strName, INDEX iVersion) {
  // (Ogg Vorbis, streamed as Sam's own music is; a .wav if that's what's there)
  const CTString strBase = CTString("Sounds\\UltraSam\\Music\\") + strName + (iVersion == CALM ? "_Clean" : "");
  return FileExists(CTFileName(strBase + ".ogg")) ? CTFileName(strBase + ".ogg") : CTFileName(strBase + ".wav");
};

// Both versions started in the same frame (the calm one only if there): TRUE if the battle one plays
static BOOL Start(const CTString &strWant) {
  for (INDEX i = 0; i < 2; i++) {
    if (_apso[i] == NULL) _apso[i] = new CSoundObject;
    _apso[i]->Stop();
  }
  _bPair = FileExists(FileOf(strWant, CALM));
  try {
    _apso[BATTLE]->Play_t(FileOf(strWant, BATTLE), SOF_MUSIC | SOF_LOOP | SOF_NONGAME);
    if (_bPair) _apso[CALM]->Play_t(FileOf(strWant, CALM), SOF_MUSIC | SOF_LOOP | SOF_NONGAME);
  } catch (char *strError) {
    CPrintF(SB_TAG " music %s: %s\n", strWant.str_String, strError);
    StopOurs();
    _strFailed = strWant;
    return FALSE;
  }
  _strPlaying = strWant;
  _bSnap = TRUE;
  US_LOG(SB_TAG " music: %s%s\n", FileOf(strWant, BATTLE).str_String, _bPair ? " (and its calm one)" : "");
  return TRUE;
};

static BOOL _bHold = FALSE;

void Hold(BOOL bHold) { _bHold = bHold; };

static BOOL _bDuck = FALSE;
static FLOAT _fDuck = 1.0f;

void Duck(BOOL bDown) { _bDuck = bDown; };

static void Ours(FLOAT fDt) {
  // (a game on: its track - a boss's while its bar's up; none: the title menu's - ULTRAKILL's main menu theme)
  if (_bInGame) {
    if (!_bBossesLogged && Holder() != NULL) {
      _bBossesLogged = TRUE;
      LogBosses();
    }
    LookAtBoss();
  }
  const CTString strWant = _bInGame ? (us_strMusic != "" ? us_strMusic : _strBossTrack != "" ? _strBossTrack : _strLevelTrack)
    : (us_strMenuMusic != "" ? us_strMenuMusic : _strMenuTrack);
  if (strWant == "" || (_bInGame && _bHold)) {
    StopOurs();
    return;
  }
  const BOOL bLost = _apso[BATTLE] == NULL || !_apso[BATTLE]->IsPlaying() || (_bPair && !_apso[CALM]->IsPlaying());
  if (strWant != _strPlaying || bLost) {
    if (strWant == _strFailed || !Start(strWant)) return;
  }
  // the calm one and the battle one crossing: MoveTowards at fadeSpeed a second (all battle with no calm one)
  const FLOAT fWant = !_bPair ? 1.0f : (_bInGame && Fighting()) ? 1.0f : 0.0f;
  if (_bSnap) {
    _fBattle = fWant;
    _bSnap = FALSE;
  } else {
    const FLOAT fStep = Max(us_fMusicFade, 0.01f) * fDt;
    _fBattle = fWant > _fBattle ? Min(_fBattle + fStep, fWant) : Max(_fBattle - fStep, fWant);
  }
  _fDuck = _bDuck && _bInGame ? Max(_fDuck - fDt, 0.0f) : Min(_fDuck + fDt, 1.0f);
  const FLOAT fVol = Clamp(us_fMusicVolume, 0.0f, 4.0f) * _fDuck;
  const FLOAT fFilter = MenuFilter(fDt);
  _apso[BATTLE]->SetVolume(fVol * _fBattle, fVol * _fBattle);
  _apso[BATTLE]->SetFilter(fFilter, fFilter);
  if (_bPair) {
    _apso[CALM]->SetVolume(fVol * (1.0f - _fBattle), fVol * (1.0f - _fBattle));
    _apso[CALM]->SetFilter(fFilter, fFilter);
  }
};

static BOOL _bMenuLooked = FALSE;   // the title menu's track looked up (a world's load, a game's stop, or here)

void OnFrame(void) {
  const DOUBLE tNow = realtime::Now();
  const FLOAT fDt = _tLast < 0.0 ? 0.0f : (FLOAT)Min(tNow - _tLast, 0.25);
  _tLast = tNow;
  if (!us_bSamsMusic) SilenceSams();
  // (the title menu's track known from the first frame on: Esc at once past the intro (the owner's speedrunner's habit)
  // the intro's world came without a load of ours - the menu silent, "ours none", 2026-10-22)
  if (!_bInGame && !_bMenuLooked) {
    _bMenuLooked = TRUE;
    if (_strMenuTrack == "") {
      ReadTable();
      _strMenuTrack = Track("menu");
    }
  }
  Ours(fDt);
};

void Reset(const CTFileName &fnmWorld) {
  // (the title menu runs over Sam's intro world - sam_strIntroLevel, the Classics Patch's: Levels\LevelsMP\Intro.wld)
  const CTString strIntro = _pShell->GetString("sam_strIntroLevel");
  CTString strWorld = fnmWorld;
  _bInGame = !(strWorld == strIntro || strWorld.FindSubstr("Intro.wld") >= 0);
  // (the table read again each level: an edit to it heard from the next one on)
  ReadTable();
  _strLevel = fnmWorld.FileName();
  _strLevelTrack = Track(_strLevel.str_String);
  _strMenuTrack = Track("menu");
  _strFailed = "";
  _penHolder = NULL;
  _bLooked = FALSE;
  _bBossesLogged = FALSE;
  _strBoss = _strBossTrack = "";
};

void Stop(void) {
  _bInGame = FALSE;
  ReadTable();
  _strMenuTrack = Track("menu");
  _penHolder = NULL;
  _bLooked = FALSE;
  _strBoss = _strBossTrack = "";
};

CTString Status(void) {
  return CTString(0, "music: ours %s (%s %s), a bar's fight %s, battle %.2f%s, Sam's %s (his state %s, his fuss makers %d "
    "- %s; stopped %u times)", _strPlaying != "" ? _strPlaying.str_String : "none", _bInGame ? "the level" : "the title menu",
    _bInGame ? _strLevel.str_String : "", _strBoss != "" ? _strBoss.str_String : "none", _fBattle,
    _bPair ? " (with its calm one)" : " (no calm one)", us_bSamsMusic ? "on" : "silenced",
    _iSams >= 0 && _iSams <= 4 ? _astrSams[_iSams] : "none", _ctFuss,
    _iFussOk > 0 ? "read" : _iFussOk < 0 ? "not read: his state rules" : "none seen yet", _ctSilenced);
};

}; // namespace

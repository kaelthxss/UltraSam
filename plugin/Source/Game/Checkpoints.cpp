/* UltraSam - ULTRAKILL's checkpoints. See Checkpoints.h. */
#include "StdH.h"
#include "Checkpoints.h"
#include "Saves.h"
#include "SBridge.h"
#include "Player.h"
#include "Physics.h"
#include "UsMove.h"
#include "Rockets.h"
#include "ShellVar.h"
#include "RealTime.h"
#include "Aim.h"
#include "Feel.h"
#include "Lights.h"
#include "Particles.h"
#include "Tga.h"
#include "VmDraw.h"
#include <stdio.h>
#include <time.h>
#include <algorithm>
#include <vector>

namespace checkpoints {

INDEX us_bCheckpoints = TRUE;
INDEX us_bCheckpointLight = TRUE;
INDEX us_bCheckpointCandidates = FALSE;
INDEX us_bCheckpointMarkers = TRUE;
FLOAT us_fCheckpointMarkerShare = 0.4f;

static const char *SAVE = "Mods\\UltraSam\\Checkpoint.sav";
// the level's start kept apart (a copy of its special save - the checkpoints save over that one): RESTART MISSION's
static const char *SAVE_START = "Mods\\UltraSam\\LevelStart.sav";
// the table (ours, the deploy's copy) and the ones added in the game (us_CheckpointHere - its own file: the deploy
// never writes over it)
static const char *TABLE = "Mods\\UltraSam\\Checkpoints.txt";
static const char *TABLE_ADDED = "Mods\\UltraSam\\CheckpointsAdded.txt";
// the candidates: Croteam's own respawn points for co-op in each level (its Player Markers, numbered as theirs - the
// level's way through: tools/checkpoint_candidates.py), for the owner to pick from (us_CheckpointTake)
static const char *TABLE_CANDIDATES = "Mods\\UltraSam\\CheckpointCandidates.txt";
// Croteam's own checkpoints: its co-op respawn points (Player Markers, "Player Start - <n>") - each made the respawn point
// by the level's own triggers as the player comes that way (PlayerMarker.es: an ETrigger sets its MusicHolder's
// m_penRespawnMarker; in single player Sam's autosave there, PSF_AUTOSAVE)
static const ULONG PROP_RESPAWN_MARKER = (222UL << 8) | 105;   // CMusicHolder.m_penRespawnMarker
static const char *MARKER_NAME = "Player Start - ";
// (numbered by the level's way through; from 90 on Croteam's own out of its order - 95, 99, 100, 150, 666: none taken)
static const INDEX MARKER_SPECIAL = 90;
static const FLOAT START_NEAR = 15.0f;    // m: a marker this near where he starts the level - its start, not one ahead
static const FLOAT DELETE_NEAR = 20.0f;   // m: us_CheckpointDelete's reach round him
static const FLOAT SAME_PLACE = 0.5f;     // m: a deletion's line takes out the one there
static const FLOAT LABEL_FAR = 80.0f;      // m: the candidates' numbers shown this far
static const FLOAT LABEL_UP = 1.2f;        // m over the floor
static const FLOAT HEALTH_FULL = 100.0f;   // V1's on a respawn (its NewMovement.Respawn)

static const FLOAT U = 1.9f / 2.9f;   // m in a unit (D-013)
// ULTRAKILL's checkpoint (its data - the first room's, and all of 0-1's alike): its place 0.25 u over the floor (its
// OnRespawn puts the player's middle 1.25 u over it, his feet 1.5 u under that - D-013); its Hitbox a trigger round its
// place 10 u across its way, 20 u high, 1 u thick; its graphic a quad 10 x 2 u, its middle 2.3 u over its place,
// ULTRAKILL/Additive - its texture (checkpoint: CHECKPOINT on a magenta band) times twice its tint 0.5 0.5 0.5 0.247,
// added; culled from behind - seen from the way it's come at; a point light on it, 0.906 0.388 0.792, intensity 2, range
// 20 u. Our places are the floor's (his feet's).
static const FLOAT GATE_W = 10.0f, GATE_H = 20.0f, GATE_D = 1.0f;   // u
static const FLOAT PLACE_UP = 0.25f;                                 // u over the floor
static const FLOAT BANNER_H = 2.0f, BANNER_UP = 2.3f;                // u (its width the gate's)
static const FLOAT BANNER_ALPHA = 2.0f * 0.247f;
static const FLOAT LIGHT_RGB[3] = { 0.906f, 0.388f, 0.792f };
// (its light's fall-off: Unity's vertex lights by 1 / (1 + 25 (d / range)^2), times its intensity 2 - its colour full
// to a fifth of its range, a quarter left at half of it; Sam's dynamic light full to its hot spot (a third of the range
// given) and down in a line to its fall-off - given 12 u: full to 4, gone at 12. At its 20 u Sam's lit the whole room
// pink (2026-10-27, Sand Canyon's tomb))
static const FLOAT LIGHT_RANGE = 12.0f, LIGHT_INTENSITY = 2.0f;
static const char *BANNER_TEXTURE = "Mods\\UltraSam\\Particles\\checkpoint.tga";
static const char *EFFECT = "CheckpointActivate";   // its activateEffect (Particles: its sparks, ring and flash)
// (its sparks' drops: theirs BloodDropMult, multiplying what's behind them - ours, blended, bright pink blobs: x 0.5,
// colour and alpha - a quarter. Their trails as ULTRAKILL's shader draws them - Particles' us_bUkTrails)
static const FLOAT EFFECT_BRIGHT = 0.5f;
static const FLOAT BODY_DOWN = 1.4f;   // u under the eye: the body's middle (Feel's) - its effect comes out there
static const FLOAT LIGHT_NEAR = 50.0f;     // m: its light on while he's this near (each of Sam's dynamic lights costs)
static const FLOAT BANNER_FAR = 300.0f;    // m: drawn this far
static const FLOAT TELEPORT = 10.0f;       // m: a tick's move longer - a teleport, not a way through

struct Point {
  FLOAT3D v;            // its place: where he stood (his feet)
  FLOAT fHeading;       // the way through it - he faces it respawned
  FLOAT fWidth;         // m across (ULTRAKILL's 10 u, or the table's own)
  BOOL bMarker;         // Croteam's (its marker's place and way): reached by its trigger too
  BOOL bReached;
  INDEX iLight;         // its banner's light (lights' handle; 0: none)
  particles::LightCache lc;   // the light of Sam's picture behind it (D-025: what the banner's added over)
};
static std::vector<Point> _apt;      // the level's checkpoints, the table's order
static CTString _strLevel = "";      // the level they're for (its world's file name)
static INDEX _iLast = -1;            // the last reached (-1: the level's start)
static BOOL _bHave = FALSE;          // the run's special save on disk
static BOOL _bStartDue = FALSE;      // the level's start: saved at its first tick with him in control
static BOOL _bSaveDue = FALSE;       // a special save asked (made between the ticks)
static CTString _strAsked = "";
static BOOL _bStartAsked = FALSE;    // ...the level's start (kept apart too)
static BOOL _bHaveStart = FALSE;     // the level's start kept (SAVE_START), this level's
static ULONG _ctLevelRestarts = 0;
static BOOL _bRespawnDue = FALSE;    // the special save loaded: its first tick puts him at the last one
static FLOAT3D _vPrev(0, 0, 0);      // his feet the tick before (a gate's entered between the two)
static BOOL _bPrev = FALSE;
static ULONG _ctSaves = 0, _ctRespawns = 0, _ctDrawn = 0;
static FLOAT _afBackLast[3] = { 0, 0, 0 };   // the last banner's light behind it (its read)
static CTString _strLast = "none";

struct Candidate { INDEX iNumber; FLOAT3D v; FLOAT fHeading; };
static std::vector<Candidate> _acand;   // the level's candidates (TABLE_CANDIDATES)
struct Label { PIX pixX, pixY; INDEX iNumber; FLOAT fDist; BOOL bTaken; };
static std::vector<Label> _alabels;     // this frame's on the screen: OnRenderView finds them, DrawLabels writes them
static INDEX _ctLabelsLast = 0;         // ...how many the last frame wrote
static ULONG _ctTaken = 0, _ctDeleted = 0;
// Croteam's markers: the level's MusicHolder (looked up after each load - the marker sets the one named so), its respawn
// marker the tick before; the first tick after a load takes it as it is (a save's own - none reached by it)
static CEntity *_penHolder = NULL;
static BOOL _bHolderLooked = FALSE;
static CEntity *_penMarkerSeen = NULL;
static BOOL _bMarkerSync = FALSE;
static INDEX _ctMarkers = 0, _ctMarkersAll = 0;   // Croteam's taken of the level's on its way
static ULONG _ctByMarker = 0;
static CTString _strMarkerLast = "none";

static ShellVar<CTString> _svIntro("sam_strIntroLevel");

static CTString Where(INDEX i) {
  return i < 0 ? CTString("the level's start") : CTString(0, "checkpoint %d", i + 1);
};

static Point MakePoint(const FLOAT3D &v, FLOAT fHeading, FLOAT fWidth) {
  Point pt;
  pt.v = v;
  pt.fHeading = fHeading;
  pt.fWidth = fWidth > 0.0f ? fWidth : GATE_W * U;
  pt.bMarker = FALSE;
  pt.bReached = FALSE;
  pt.iLight = 0;
  return pt;
};

// the level's checkpoint nearest a place, fMax m at most (-1: none)
static INDEX Nearest(const FLOAT3D &v, FLOAT fMax) {
  INDEX iBest = -1;
  FLOAT fBest = fMax;
  for (INDEX i = 0; i < (INDEX)_apt.size(); i++) {
    const FLOAT f = (_apt[i].v - v).Length();
    if (f <= fBest) {
      fBest = f;
      iBest = i;
    }
  }
  return iBest;
};

// the level's lines of a table: "<level> <x> <y> <z> [<heading> [<width, m>]]"; one deleted in the game, "- <level> <x>
// <y> <z>" - the one there read before it out (Croteam's markers, the table's, the game's own)
static void ReadFile(const char *strFile, const CTString &strLevel) {
  FILE *f = fopen((_fnmApplicationPath + strFile).str_String, "r");
  if (f == NULL) return;
  char strLine[512];
  while (fgets(strLine, sizeof(strLine), f) != NULL) {
    char *pch = strstr(strLine, "//");
    if (pch != NULL) *pch = 0;
    const char *pchLine = strLine;
    while (*pchLine == ' ' || *pchLine == '\t') pchLine++;
    const BOOL bDelete = pchLine[0] == '-' && (pchLine[1] == ' ' || pchLine[1] == '\t');
    if (bDelete) pchLine += 2;
    char strKey[128] = "";
    FLOAT x = 0.0f, y = 0.0f, z = 0.0f, h = 0.0f, w = 0.0f;
    if (sscanf(pchLine, "%127s %f %f %f %f %f", strKey, &x, &y, &z, &h, &w) < 4 ||
      stricmp(strKey, strLevel.str_String) != 0) {
      continue;
    }
    if (bDelete) {
      const INDEX i = Nearest(FLOAT3D(x, y, z), SAME_PLACE);
      if (i >= 0) _apt.erase(_apt.begin() + i);
      continue;
    }
    _apt.push_back(MakePoint(FLOAT3D(x, y, z), h, w));
  }
  fclose(f);
};

struct MarkerAt { INDEX iNumber; FLOAT3D v; FLOAT fHeading; FLOAT fAlong; BOOL bKept; };
static bool ByNumber(const MarkerAt &a, const MarkerAt &b) { return a.iNumber < b.iNumber; };

// Croteam's markers of the level (us_bCheckpointMarkers): its "Player Start - <n>" on its way through - not its single
// player's own start ("Player Start - ", no group), nor one from another level ("... - Palenque 1 - Palenque 2"), nor
// its special ones, nor the editor's quick start. A share of them (the owner, 2026-10-28: "far too many - two and a
// half times fewer; hardcore, but not impassable"): the last always (the level's end - its last fight mostly), the rest
// the nearest to even marks along the way, marker to marker
static void ReadMarkers(CWorld *pwo) {
  _ctMarkers = _ctMarkersAll = 0;
  if (!us_bCheckpointMarkers || pwo == NULL) return;
  const size_t ctPrefix = strlen(MARKER_NAME);
  std::vector<MarkerAt> am;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    // (its class by its name in Sam's entities - PlayerMarker.es: "Player Marker")
    if ((iten->GetFlags() & ENF_DELETED) || !IsOfClass(iten, "Player Marker")) continue;
    const CTString &strName = iten->GetName();
    if (strncmp(strName.str_String, MARKER_NAME, ctPrefix) != 0) continue;
    const char *pchNumber = strName.str_String + ctPrefix;
    BOOL bNumber = *pchNumber != 0;
    for (const char *pch = pchNumber; *pch != 0; pch++) if (*pch < '0' || *pch > '9') bNumber = FALSE;
    if (!bNumber || atoi(pchNumber) >= MARKER_SPECIAL) continue;
    const CPlacement3D &pl = iten->GetPlacement();
    const MarkerAt m = { atoi(pchNumber), pl.pl_PositionVector, pl.pl_OrientationAngle(1), 0.0f, FALSE };
    am.push_back(m);
  }
  const INDEX ct = (INDEX)am.size();
  _ctMarkersAll = ct;
  if (ct == 0) return;
  std::sort(am.begin(), am.end(), ByNumber);
  for (INDEX i = 1; i < ct; i++) am[i].fAlong = am[i - 1].fAlong + (am[i].v - am[i - 1].v).Length();
  const FLOAT fShare = Clamp(us_fCheckpointMarkerShare, 0.0f, 1.0f);
  const INDEX ctKeep = Clamp((INDEX)floor(ct * fShare + 0.5f), (INDEX)1, ct);
  am[ct - 1].bKept = TRUE;
  const FLOAT fLength = am[ct - 1].fAlong;
  for (INDEX j = 1; j < ctKeep; j++) {
    const FLOAT fMark = fLength * j / ctKeep;
    INDEX iBest = -1;
    FLOAT fBest = 1e9f;
    for (INDEX i = 0; i < ct; i++) {
      if (am[i].bKept || Abs(am[i].fAlong - fMark) >= fBest) continue;
      fBest = Abs(am[i].fAlong - fMark);
      iBest = i;
    }
    if (iBest >= 0) am[iBest].bKept = TRUE;
  }
  for (INDEX i = 0; i < ct; i++) {
    if (!am[i].bKept) continue;
    Point pt = MakePoint(am[i].v, am[i].fHeading, 0.0f);
    pt.bMarker = TRUE;
    _apt.push_back(pt);
    _ctMarkers++;
  }
};

// the level's candidates: "<level> <number> <x> <y> <z> <heading>"
static void ReadCandidates(const CTString &strLevel) {
  _acand.clear();
  FILE *f = fopen((_fnmApplicationPath + TABLE_CANDIDATES).str_String, "r");
  if (f == NULL) return;
  char strLine[512];
  while (fgets(strLine, sizeof(strLine), f) != NULL) {
    char *pch = strstr(strLine, "//");
    if (pch != NULL) *pch = 0;
    char strKey[128] = "";
    int iNumber = 0;
    FLOAT x = 0.0f, y = 0.0f, z = 0.0f, h = 0.0f;
    if (sscanf(strLine, "%127s %d %f %f %f %f", strKey, &iNumber, &x, &y, &z, &h) < 6 ||
      stricmp(strKey, strLevel.str_String) != 0) {
      continue;
    }
    const Candidate c = { iNumber, FLOAT3D(x, y, z), h };
    _acand.push_back(c);
  }
  fclose(f);
};

static void KillLights(void) {
  for (size_t i = 0; i < _apt.size(); i++) {
    if (_apt[i].iLight != 0) lights::Kill(_apt[i].iLight);
    _apt[i].iLight = 0;
  }
};

static void ReadTable(const CTString &strLevel, CWorld *pwo) {
  _apt.clear();
  ReadMarkers(pwo);
  ReadFile(TABLE, strLevel);
  ReadFile(TABLE_ADDED, strLevel);
  ReadCandidates(strLevel);
};

static BOOL IsSpecialSave(const CTFileName &fnm) {
  return stricmp((fnm.FileName() + fnm.FileExt()).str_String, "Checkpoint.sav") == 0;
};

static BOOL IsStartSave(const CTFileName &fnm) {
  return stricmp((fnm.FileName() + fnm.FileExt()).str_String, "LevelStart.sav") == 0;
};

BOOL StartsOver(const CTFileName &fnmLoaded) {
  if (IsStartSave(fnmLoaded)) return TRUE;
  if (!saves::UkRules()) return FALSE;
  // (one of Sam's own: his save folder's - a mod's too)
  char achLower[512];
  strncpy(achLower, fnmLoaded.str_String, sizeof(achLower) - 1);
  achLower[sizeof(achLower) - 1] = 0;
  _strlwr(achLower);
  return strstr(achLower, "savegame\\") != NULL;
};

void OnWorldLoad(CWorld *pwo, const CTFileName &fnmWorld) {
  _bSaveDue = _bRespawnDue = FALSE;
  _bPrev = FALSE;
  // (Croteam's markers: the new world's MusicHolder looked up again, its respawn marker as the load left it taken as it is)
  _penHolder = NULL;
  _bHolderLooked = FALSE;
  _penMarkerSeen = NULL;
  _bMarkerSync = TRUE;
  // (their lights went with the old world or the load - a save's own put out by Lights; made again as he's near. Not
  // killed here: their entities' ids are the old world's - in the new one they'd be someone else's)
  for (size_t i = 0; i < _apt.size(); i++) _apt[i].iLight = 0;
  const CTString strLevel = (pwo != NULL && pwo->wo_fnmFileName != "" ? pwo->wo_fnmFileName : fnmWorld).FileName();
  const BOOL bSameLevel = stricmp(strLevel.str_String, _strLevel.str_String) == 0;
  // (the special save: the respawn - the checkpoints as they were)
  if (IsSpecialSave(fnmWorld) && bSameLevel) {
    _bRespawnDue = TRUE;
    return;
  }
  // (another save of the same level - F9, a test's: as it was, the special save there or still due; one starting the
  // level over - its start below)
  if (fnmWorld.FileExt() == ".sav" && bSameLevel && !StartsOver(fnmWorld)) return;
  // a level's own start, a save of another, or one starting it over: its checkpoints read, none reached, its start to be
  // saved (RESTART MISSION's own save: this level's start, still kept)
  _strLevel = strLevel;
  ReadTable(strLevel, pwo);
  _iLast = -1;
  _bHave = FALSE;
  _bHaveStart = IsStartSave(fnmWorld) && bSameLevel;
  _bStartDue = TRUE;
};

static void Ask(const CTString &strWhat, BOOL bStart) {
  _bSaveDue = TRUE;
  _strAsked = strWhat;
  _bStartAsked = bStart;
};

// its axes: along its way (the heading's), across it (to the right going through)
static void Axes(const Point &pt, FLOAT3D &vAlong, FLOAT3D &vAcross) {
  vAlong = FLOAT3D(-Sin(pt.fHeading), 0.0f, -Cos(pt.fHeading));
  vAcross = FLOAT3D(Cos(pt.fHeading), 0.0f, -Sin(pt.fHeading));
};

// a point in its gate's own axes: across, up, along
static void Local(const Point &pt, const FLOAT3D &v, FLOAT *af) {
  FLOAT3D vAlong, vAcross;
  Axes(pt, vAlong, vAcross);
  const FLOAT3D d = v - pt.v;
  af[0] = d % vAcross;
  af[1] = d(2) - PLACE_UP * U;
  af[2] = d % vAlong;
};

static void Half(const Point &pt, FLOAT *afHalf) {
  afHalf[0] = pt.fWidth * 0.5f;
  afHalf[1] = GATE_H * 0.5f * U;
  afHalf[2] = GATE_D * 0.5f * U;
};

static BOOL InGate(const Point &pt, const FLOAT3D &v) {
  FLOAT af[3], afHalf[3];
  Local(pt, v, af);
  Half(pt, afHalf);
  return Abs(af[0]) <= afHalf[0] && Abs(af[1]) <= afHalf[1] && Abs(af[2]) <= afHalf[2];
};

// the way from a to b through its gate (a box: its slabs across, up and along cut the way down to the part in all three)
static BOOL Through(const Point &pt, const FLOAT3D &a, const FLOAT3D &b) {
  FLOAT afA[3], afB[3], afHalf[3];
  Local(pt, a, afA);
  Local(pt, b, afB);
  Half(pt, afHalf);
  FLOAT t0 = 0.0f, t1 = 1.0f;
  for (INDEX k = 0; k < 3; k++) {
    const FLOAT d = afB[k] - afA[k];
    if (Abs(d) < 1e-6f) {
      if (Abs(afA[k]) > afHalf[k]) return FALSE;
      continue;
    }
    const FLOAT tA = (-afHalf[k] - afA[k]) / d, tB = (afHalf[k] - afA[k]) / d;
    t0 = Max(t0, Min(tA, tB));
    t1 = Min(t1, Max(tA, tB));
    if (t0 > t1) return FALSE;
  }
  return TRUE;
};

static FLOAT3D BannerMiddle(const Point &pt) { return pt.v + FLOAT3D(0, 1, 0) * ((PLACE_UP + BANNER_UP) * U); };

// ULTRAKILL's CheckPoint.OnRespawn: at it, facing its way, still; health full (the level's start: as it was saved)
static void Respawn(CEntity *pen) {
  _bRespawnDue = FALSE;
  _ctRespawns++;
  if (_iLast >= 0 && _iLast < (INDEX)_apt.size()) {
    const Point &pt = _apt[_iLast];
    rockets::EndRide();
    ((CPlayerEntity *)pen)->en_plViewpoint.pl_OrientationAngle = ANGLE3D(0, 0, 0);
    const FLOAT3D vStill(0, 0, 0);
    physics::PlaceNow(pen, CPlacement3D(pt.v, ANGLE3D(pt.fHeading, 0, 0)), &vStill);
  }
  ((CMovableEntity *)pen)->en_vCurrentTranslationAbsolute = FLOAT3D(0, 0, 0);
  usmove::SetVelocity(FLOAT3D(0, 0, 0), FALSE);
  CLiveEntity *penLive = (CLiveEntity *)pen;
  if (penLive->en_fHealth < HEALTH_FULL) penLive->en_fHealth = HEALTH_FULL;
  const FLOAT3D v = pen->GetPlacement().pl_PositionVector;
  _strLast.PrintF("respawned at %s (%.2f %.2f %.2f), health %.0f", Where(_iLast).str_String, v(1), v(2), v(3),
    penLive->en_fHealth);
  US_LOG(SB_TAG " checkpoint: %s\n", _strLast.str_String);
};

// ULTRAKILL's ActivateCheckPoint: spent - its graphic off; its activateEffect at the player (sparks, a ring along the
// floor, a flash of light; its sound); the special save
static void Reach(CEntity *pen, INDEX i) {
  Point &pt = _apt[i];
  pt.bReached = TRUE;
  _iLast = i;
  if (pt.iLight != 0) lights::Kill(pt.iLight);
  pt.iLight = 0;
  const FLOATmatrix3D &m = pen->GetRotationMatrix();
  const FLOAT3D vUp(m(1, 2), m(2, 2), m(3, 2));
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  FLOAT3D vAlong, vAcross;
  Axes(pt, vAlong, vAcross);
  const INDEX h = particles::Spawn(EFFECT, plView.pl_PositionVector - vUp * (BODY_DOWN * U), vAlong, vUp);
  particles::Boost(h, 1.0f, EFFECT_BRIGHT, 1.0f);
  feel::Play(feel::SND_CHECKPOINT);
  Ask(Where(i), FALSE);
};

// the banners' lights while he's near them (Sam's dynamic lights: each a cost in the frame)
static void KeepLights(const FLOAT3D &vAt) {
  for (size_t i = 0; i < _apt.size(); i++) {
    Point &pt = _apt[i];
    const FLOAT3D vLight = BannerMiddle(pt);
    const BOOL bOn = us_bCheckpointLight && !pt.bReached && (vLight - vAt).Length() < LIGHT_NEAR;
    if (!bOn) {
      if (pt.iLight != 0) lights::Kill(pt.iLight);
      pt.iLight = 0;
    } else if (pt.iLight == 0 || !lights::Alive(pt.iLight)) {
      pt.iLight = lights::Flash(vLight, LIGHT_RGB[0], LIGHT_RGB[1], LIGHT_RGB[2], LIGHT_RANGE, LIGHT_INTENSITY,
        lights::F_NONE, 0.0f, 1.0f);
    } else {
      lights::Move(pt.iLight, vLight);
    }
  }
};

// the level's start: Croteam's markers round where he starts spent - its own start, none a checkpoint ahead of him
static void StartMarkers(const FLOAT3D &vAt) {
  for (size_t i = 0; i < _apt.size(); i++) {
    if (_apt[i].bMarker && (_apt[i].v - vAt).Length() < START_NEAR) _apt[i].bReached = TRUE;
  }
};

// the MusicHolder a marker sets (PlayerMarker.es: the entity named so, of its class)
static CEntity *Holder(void) {
  if (!_bHolderLooked) {
    _bHolderLooked = TRUE;
    CEntity *penFound = _pNetwork->GetEntityWithName("MusicHolder", 0);
    _penHolder = penFound != NULL && IsOfClass(penFound, "MusicHolder") ? penFound : NULL;
  }
  if (_penHolder != NULL && (_penHolder->GetFlags() & ENF_DELETED)) _penHolder = NULL;
  return _penHolder;
};

// Croteam's: the level's own trigger made a marker its respawn point - ours there reached (once; one put back there by
// hand after its deletion too)
static void ByMarker(CEntity *pen) {
  if (!us_bCheckpointMarkers) return;
  CEntity *penHolder = Holder();
  CEntity *penMarker = penHolder != NULL ? player::PropEntity(penHolder, PROP_RESPAWN_MARKER) : NULL;
  if (_bMarkerSync) {
    _bMarkerSync = FALSE;
    _penMarkerSeen = penMarker;
    return;
  }
  if (penMarker == _penMarkerSeen) return;
  _penMarkerSeen = penMarker;
  if (penMarker == NULL || (penMarker->GetFlags() & ENF_DELETED)) return;
  _strMarkerLast = penMarker->GetName();
  const INDEX i = Nearest(penMarker->GetPlacement().pl_PositionVector, SAME_PLACE);
  if (i < 0 || _apt[i].bReached) return;
  _ctByMarker++;
  Reach(pen, i);
};

void OnStep(CEntity *pen) {
  if (!us_bCheckpoints || pen == NULL || !(pen->GetFlags() & ENF_ALIVE)) {
    KillLights();
    return;
  }
  // (his own play: not a level's intro, nor a demo, nor Sam's menu's intro - a game of its own)
  if (player::PropEntity(pen, player::PROP_CAMERA) != NULL || _pNetwork->IsPlayingDemo()) return;
  const CTString *pstrIntro = _svIntro.Ptr();
  if (pstrIntro != NULL && pen->GetWorld()->wo_fnmFileName == CTFileName(*pstrIntro)) return;
  if (_bRespawnDue) {
    Respawn(pen);
    _bPrev = FALSE;
    return;
  }
  if (_bStartDue) {
    _bStartDue = FALSE;
    Ask(Where(-1), TRUE);
    StartMarkers(pen->GetPlacement().pl_PositionVector);
  }
  ByMarker(pen);
  // a checkpoint reached: its gate entered (ULTRAKILL's OnTriggerEnter: from outside it - one put where he stands is
  // his once he's gone out and come through)
  const FLOAT3D vAt = pen->GetPlacement().pl_PositionVector;
  const BOOL bWay = _bPrev && (vAt - _vPrev).Length() <= TELEPORT;
  for (INDEX i = 0; i < (INDEX)_apt.size(); i++) {
    const Point &pt = _apt[i];
    if (pt.bReached || !bWay || InGate(pt, _vPrev) || !Through(pt, _vPrev, vAt)) continue;
    Reach(pen, i);
  }
  _vPrev = vAt;
  _bPrev = TRUE;
  KeepLights(vAt);
};

void OnFrame(void) {
  if (!_bSaveDue) return;
  _bSaveDue = FALSE;
  if (_pGame == NULL || !GetGameAPI()->IsGameOn()) return;
  CreateDirectoryA((_fnmApplicationPath + "Mods\\UltraSam").str_String, NULL);
  const DOUBLE t0 = realtime::Now();
  const BOOL bOk = _pGame->SaveGame(CTFileName(CTString(SAVE)));
  if (bOk) {
    _bHave = TRUE;
    _ctSaves++;
  }
  // (the level's start: its copy kept apart - RESTART MISSION's)
  BOOL bKept = FALSE;
  if (bOk && _bStartAsked) {
    bKept = CopyFileA((_fnmApplicationPath + SAVE).str_String, (_fnmApplicationPath + SAVE_START).str_String, FALSE);
    _bHaveStart = bKept;
  }
  const DOUBLE tSave = realtime::Now() - t0;
  _strLast.PrintF("%s saved%s%s (%.0f ms)", _strAsked.str_String, bOk ? "" : " - FAILED",
    !_bStartAsked || !bOk ? "" : bKept ? ", kept apart too" : ", its copy apart FAILED",
    tSave * 1000.0);
  US_LOG(SB_TAG " checkpoint: %s\n", _strLast.str_String);
};

// the banner's picture (the player's own ULTRAKILL's, tools/extract_particles.py), sharp as its point filter
static BOOL _bTexTried = FALSE, _bTexOk = FALSE;
static INDEX _wTex = 0, _hTex = 0;
static std::vector<UBYTE> _aubTex;
static unsigned int _uTex = 0;
static ULONG _ulTexGen = 0;

static unsigned int Texture(void) {
  if (!_bTexTried) {
    _bTexTried = TRUE;
    _bTexOk = tga::Read(_fnmApplicationPath + BANNER_TEXTURE, _wTex, _hTex, _aubTex) && !_aubTex.empty();
  }
  if (!_bTexOk) return 0;
  if (_uTex == 0 || _ulTexGen != vmdraw::Generation()) {
    _uTex = vmdraw::MakeTexture(_wTex, _hTex, &_aubTex[0], true);
    _ulTexGen = vmdraw::Generation();
  }
  return _uTex;
};

// the candidates' numbers' places on the screen this frame: over each near one's floor, before the eye
static void FindLabels(CAnyProjection3D &aprC, CDrawPort *pdp, const FLOAT3D &vEye) {
  for (size_t i = 0; i < _acand.size(); i++) {
    const Candidate &c = _acand[i];
    const FLOAT3D v = c.v + FLOAT3D(0, 1, 0) * LABEL_UP;
    const FLOAT fDist = (v - vEye).Length();
    if (fDist > LABEL_FAR) continue;
    FLOAT3D vS;
    aprC->ProjectCoordinate(v, vS);
    if (vS(3) >= 0.0f) continue;
    // (its y from the bottom)
    const PIX pixX = (PIX)vS(1), pixY = (PIX)(pdp->GetHeight() - vS(2));
    if (pixX < 0 || pixY < 0 || pixX >= pdp->GetWidth() || pixY >= pdp->GetHeight()) continue;
    BOOL bTaken = FALSE;
    for (size_t k = 0; k < _apt.size(); k++) if ((_apt[k].v - c.v).Length() < 0.5f) bTaken = TRUE;
    const Label l = { pixX, pixY, c.iNumber, fDist, bTaken };
    _alabels.push_back(l);
  }
};

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  _alabels.clear();
  if (!us_bCheckpoints || _pNetwork->IsPlayingDemo() || pdp == NULL || !apr.IsPerspective()) return;
  const BOOL bLabels = us_bCheckpointCandidates && !_acand.empty();
  const FLOAT3D vEye = apr->pr_ViewerPlacement.pl_PositionVector;
  // (the ones to draw: not reached, near enough - from either side: ULTRAKILL's culls its back, its levels bring him at
  // its front; ours stand where Croteam's markers do, and he comes at many from behind - entered all the same, unseen;
  // the tester, 2026-11-04)
  std::vector<INDEX> ai;
  for (INDEX i = 0; i < (INDEX)_apt.size(); i++) {
    const Point &pt = _apt[i];
    const FLOAT3D vTo = vEye - BannerMiddle(pt);
    if (pt.bReached || vTo.Length() > BANNER_FAR) continue;
    ai.push_back(i);
  }
  if (ai.empty() && !bLabels) return;
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  // (the world's depth: Sam draws it in the buffer's first 0.9 - Particles.cpp)
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  if (bLabels) FindLabels(aprC, pdp, vEye);
  if (ai.empty() || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL) return;
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  // (made inside the pass: GL's texture binding is Sam's own outside it)
  const unsigned int uTex = Texture();
  for (size_t k = 0; k < ai.size() && uTex != 0; k++) {
    Point &pt = _apt[ai[k]];
    FLOAT3D vAlong, vAcross;
    Axes(pt, vAlong, vAcross);
    // its colour: added as ULTRAKILL adds, over what's behind it (D-025 - it shines by itself): Sam's picture read at
    // its middle - asked before it's drawn this frame, so of what's behind it (at its foot, the floor its own light
    // makes pink: the banner a dull grey over a dark wall, 2026-10-27)
    FLOAT afLight[3] = { 1, 1, 1 };
    particles::CachedLight(pdp, aprC, BannerMiddle(pt), pt.lc, afLight);
    for (INDEX c = 0; c < 3; c++) _afBackLast[c] = afLight[c];
    FLOAT afC[4] = { 1, 1, 1, BANNER_ALPHA };
    particles::AddedOver(afC, afLight);
    // (seen from behind: its left and right swapped - its picture the right way round from there too)
    const FLOAT fSide = (vEye - BannerMiddle(pt)) % vAlong >= 0.0f ? -1.0f : 1.0f;
    const FLOAT3D vMid = BannerMiddle(pt), vW = vAcross * (pt.fWidth * 0.5f * fSide);
    const FLOAT3D vH = FLOAT3D(0, 1, 0) * (BANNER_H * 0.5f * U);
    // (from the left going through, its picture's rows from the top)
    const FLOAT3D av[4] = { vMid - vW - vH, vMid + vW - vH, vMid - vW + vH, vMid + vW + vH };
    const float afUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
    float afPos[12];
    unsigned char aubCol[16];
    for (INDEX v = 0; v < 4; v++) {
      FLOAT3D vView;
      aprC->PreClip(av[v], vView);
      afPos[v * 3] = vView(1);
      afPos[v * 3 + 1] = vView(2);
      afPos[v * 3 + 2] = vView(3);
      for (INDEX c = 0; c < 4; c++) aubCol[v * 4 + c] = (unsigned char)Clamp(afC[c] * 255.0f, 0.0f, 255.0f);
    }
    const unsigned int auIdx[6] = { 0, 1, 2, 2, 1, 3 };
    // (added, depth tested - behind Sam's walls - not written)
    vmdraw::DrawWorld(afProj, afRange, uTex, afPos, afUV, aubCol, 4, auIdx, 6, 1);
    _ctDrawn++;
  }
  vmdraw::End();
};

BOOL Restart(void) {
  const CTFileName fnm = CTString(SAVE);
  if (!us_bCheckpoints || !_bHave || _pGame == NULL || !FileExists(fnm)) return FALSE;
  const BOOL bOk = _pGame->LoadGame(fnm);
  US_LOG_PROBLEM(!bOk, SB_TAG " checkpoint: back to %s%s\n", Where(_iLast).str_String, bOk ? "" : " - the load FAILED");
  return bOk;
};

BOOL RestartLevel(void) {
  const CTFileName fnm = CTString(SAVE_START);
  if (!us_bCheckpoints || !_bHaveStart || _pGame == NULL || !FileExists(fnm)) return FALSE;
  _ctLevelRestarts++;
  const BOOL bOk = _pGame->LoadGame(fnm);
  US_LOG_PROBLEM(!bOk, SB_TAG " checkpoint: the level again from its start%s\n", bOk ? "" : " - the load FAILED");
  return bOk;
};

BOOL StartDue(void) { return _bStartDue; };
BOOL HaveSave(void) { return us_bCheckpoints && _bHave; };
BOOL Reached(void) { return us_bCheckpoints && _bHave && _iLast >= 0; };
BOOL HaveStart(void) { return us_bCheckpoints && _bHaveStart; };

// one into the game's own table (TABLE_ADDED) and the level's list: its line, what it was; FALSE - not written
static BOOL Add(const CTString &strLevel, const FLOAT3D &v, FLOAT fHeading, const char *strWhat, CTString &strLine) {
  strLine.PrintF("%-22s %.3f %.3f %.3f %.1f", strLevel.str_String, v(1), v(2), v(3), fHeading);
  CreateDirectoryA((_fnmApplicationPath + "Mods\\UltraSam").str_String, NULL);
  FILE *f = fopen((_fnmApplicationPath + TABLE_ADDED).str_String, "a");
  if (f != NULL) {
    char achWhen[32] = "";
    const time_t t = time(NULL);
    strftime(achWhen, sizeof(achWhen), "%Y-%m-%d %H:%M", localtime(&t));
    fprintf(f, "%s   // %s %s\n", strLine.str_String, strWhat, achWhen);
    fclose(f);
  }
  if (stricmp(strLevel.str_String, _strLevel.str_String) == 0) _apt.push_back(MakePoint(v, fHeading, 0.0f));
  return f != NULL;
};

void AddHere(CEntity *pen) {
  if (pen == NULL) return;
  const CPlacement3D pl = pen->GetPlacement();
  CTString strLine;
  const BOOL bOk = Add(pen->GetWorld()->wo_fnmFileName.FileName(), pl.pl_PositionVector, pl.pl_OrientationAngle(1),
    "added in the game", strLine);
  US_LOG(SB_TAG " checkpoint added: %s%s\n", strLine.str_String, bOk ? "" : " (the table not written)");
};

void Take(CEntity *pen, const char *strNumbers) {
  if (pen == NULL || strNumbers == NULL) return;
  const CTString strLevel = pen->GetWorld()->wo_fnmFileName.FileName();
  int iNumber = 0, ctRead = 0;
  for (const char *pch = strNumbers; sscanf(pch, "%d%n", &iNumber, &ctRead) == 1; pch += ctRead) {
    const Candidate *pc = NULL;
    for (size_t i = 0; i < _acand.size() && pc == NULL; i++) if (_acand[i].iNumber == iNumber) pc = &_acand[i];
    if (pc == NULL || stricmp(strLevel.str_String, _strLevel.str_String) != 0) {
      US_LOG(SB_TAG " checkpoint candidate %d: none in %s\n", iNumber, strLevel.str_String);
      continue;
    }
    CTString strLine;
    const BOOL bOk = Add(strLevel, pc->v, pc->fHeading, CTString(0, "candidate %d (Croteam's respawn point), taken in the "
      "game", iNumber).str_String, strLine);
    _ctTaken++;
    US_LOG(SB_TAG " checkpoint taken: candidate %d - %s%s\n", iNumber, strLine.str_String,
      bOk ? "" : " (the table not written)");
  }
};

void DeleteNear(CEntity *pen) {
  if (pen == NULL) return;
  const CTString strLevel = pen->GetWorld()->wo_fnmFileName.FileName();
  const FLOAT3D vAt = pen->GetPlacement().pl_PositionVector;
  const INDEX i = stricmp(strLevel.str_String, _strLevel.str_String) == 0 ? Nearest(vAt, DELETE_NEAR) : -1;
  if (i < 0) {
    US_LOG(SB_TAG " checkpoint delete: none within %.0f m in %s\n", DELETE_NEAR, strLevel.str_String);
    return;
  }
  const Point pt = _apt[i];
  const char *strWhose = pt.bMarker ? "Croteam's marker" : "one of the table";
  CTString strLine;
  strLine.PrintF("- %-20s %.3f %.3f %.3f", strLevel.str_String, pt.v(1), pt.v(2), pt.v(3));
  CreateDirectoryA((_fnmApplicationPath + "Mods\\UltraSam").str_String, NULL);
  FILE *f = fopen((_fnmApplicationPath + TABLE_ADDED).str_String, "a");
  if (f != NULL) {
    char achWhen[32] = "";
    const time_t t = time(NULL);
    strftime(achWhen, sizeof(achWhen), "%Y-%m-%d %H:%M", localtime(&t));
    fprintf(f, "%s   // deleted in the game (%s) %s\n", strLine.str_String, strWhose, achWhen);
    fclose(f);
  }
  if (pt.iLight != 0) lights::Kill(pt.iLight);
  _apt.erase(_apt.begin() + i);
  // (the last one reached: its special save stays - a respawn there by the save itself; the ones after it a place down)
  if (_iLast == i) {
    _iLast = -1;
  } else if (_iLast > i) {
    _iLast--;
  }
  if (pt.bMarker) _ctMarkers--;
  _ctDeleted++;
  US_LOG(SB_TAG " checkpoint deleted: %s at %.1f %.1f %.1f, %.1f m from you - %d left in the level%s\n", strWhose,
    pt.v(1), pt.v(2), pt.v(3), (pt.v - vAt).Length(), (INDEX)_apt.size(), f != NULL ? "" : " (the table not written)");
};

void DrawLabels(CDrawPort *pdp) {
  // (this frame's only: no world drawn - the menu, the console - none left over it)
  _ctLabelsLast = (INDEX)_alabels.size();
  if (pdp == NULL || _alabels.empty() || !us_bCheckpointCandidates || GetGameAPI()->IsMenuOn()) {
    _alabels.clear();
    return;
  }
  const FLOAT fPix = Max(pdp->GetHeight() * 0.03f, 10.0f);
  const FLOAT fFont = (FLOAT)Max(_pfdConsoleFont->GetHeight(), (PIX)1);
  pdp->SetFont(_pfdConsoleFont);
  pdp->SetTextAspect(1.0f);
  for (size_t i = 0; i < _alabels.size(); i++) {
    const Label &l = _alabels[i];
    // (its number - pink, grey once taken - over its distance; each with a shadow, over any floor)
    const COLOR col = l.bTaken ? 0xA0A0A0FF : 0xFF40D0FF;
    const CTString strNumber(0, "%d", l.iNumber), strDist(0, "%.0f m%s", l.fDist, l.bTaken ? ", taken" : "");
    pdp->SetTextScaling(fPix / fFont);
    pdp->PutTextC(strNumber, l.pixX + 2, (PIX)(l.pixY - fPix) + 2, 0x000000C0);
    pdp->PutTextC(strNumber, l.pixX, (PIX)(l.pixY - fPix), col);
    pdp->SetTextScaling(fPix * 0.5f / fFont);
    pdp->PutTextC(strDist, l.pixX + 1, l.pixY + 3, 0x000000C0);
    pdp->PutTextC(strDist, l.pixX, l.pixY + 2, col);
  }
  _alabels.clear();
};

CTString Status(void) {
  INDEX ctReached = 0, ctLit = 0;
  for (size_t i = 0; i < _apt.size(); i++) {
    ctReached += _apt[i].bReached ? 1 : 0;
    ctLit += _apt[i].iLight != 0 && lights::Alive(_apt[i].iLight) ? 1 : 0;
  }
  return CTString(0, "checkpoints %s: %s - %d of %d reached, the last %s; special save %s, the level's start %s; %u saves, "
    "%u respawns, %u restarts of the level; "
    "banners drawn %u (picture %s; the light behind the last %.2f %.2f %.2f), lit %d; candidates %d (%s, %d on the screen), "
    "%u taken, %u deleted; Croteam's markers %d of %d (%s, share %.2f), %u reached by their triggers, the last marker "
    "set %s; last: %s",
    us_bCheckpoints ? "on" : "off",
    _strLevel != "" ? _strLevel.str_String : "-", ctReached, (INDEX)_apt.size(), Where(_iLast).str_String,
    _bHave ? "made" : _bStartDue ? "due" : "none", _bHaveStart ? "kept" : "none", _ctSaves, _ctRespawns,
    _ctLevelRestarts, _ctDrawn,
    !_bTexTried ? "not read yet" : _bTexOk ? "read" : "MISSING", _afBackLast[0], _afBackLast[1], _afBackLast[2], ctLit,
    (INDEX)_acand.size(), us_bCheckpointCandidates ? "shown" : "hidden", _ctLabelsLast, _ctTaken, _ctDeleted,
    _ctMarkers, _ctMarkersAll, us_bCheckpointMarkers ? "on" : "off", us_fCheckpointMarkerShare, _ctByMarker,
    _strMarkerLast.str_String, _strLast.str_String);
};

}; // namespace

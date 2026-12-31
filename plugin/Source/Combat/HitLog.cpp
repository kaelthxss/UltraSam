/* UltraSam - the hit journal. See HitLog.h. */
#include "StdH.h"
#include "RealTime.h"
#include "Bosses.h"
#include "HitLog.h"
#include "Viewmodel.h"
#include "Damage.h"
#include "Enemies.h"
#include "Keys.h"
#include "Movement.h"
#include "UsWeapons.h"
#include "SBridge.h"

#include <stdio.h>

namespace hitlog {

INDEX us_bHitLog = US_DEV_ON;   // (the players' build: off - D-050)
INDEX us_iKeyMark = 'M';

// --- the source named now
static const char *_strFrom = NULL;

From::From(const char *strFrom) {
  strWas = _strFrom;
  _strFrom = strFrom;
};

From::~From() {
  _strFrom = strWas;
};

const char *Current(const char *strElse) {
  return _strFrom != NULL ? _strFrom : strElse;
};

// --- the file
static FILE *_pf = NULL;
static CTString _strFile = "";   // its name from the game's folder (Mods\UltraSam\HitLog\...txt)
static CTString _strStem = "";   // ... without ".txt" (its marks' shots: <stem>_markNN.tga)
static BOOL _bFailed = FALSE, _bDirty = FALSE;
static double _tmFlushed = 0.0;
static ULONG _ctHits = 0, _ctOff = 0, _ctUnreached = 0, _ctMarks = 0;
static CTString _strWorld = "", _strLoaded = "";
static BOOL _bWorldDue = FALSE;

static double RealNow(void) { return realtime::Now(); };

static CTString Clock(void) {
  SYSTEMTIME st;
  GetLocalTime(&st);
  return CTString(0, "%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
};

static BOOL Open(void) {
  if (_pf != NULL) return TRUE;
  if (_bFailed) return FALSE;
  SYSTEMTIME st;
  GetLocalTime(&st);
  CreateDirectoryA((_fnmApplicationPath + "Mods\\UltraSam\\HitLog").str_String, NULL);
  // (a test run's - the dev hook on - "test_": the owner's own journals apart from them)
  const char *strDev = getenv("SERIOUSBRIDGE_DEV");
  _strStem.PrintF("Mods\\UltraSam\\HitLog\\%s%04d-%02d-%02d_%02d-%02d-%02d", strDev != NULL && strDev[0] == '1' ? "test_" : "",
    st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
  _strFile = _strStem + ".txt";
  _pf = fopen((_fnmApplicationPath + _strFile).str_String, "wb");
  if (_pf == NULL) {
    _bFailed = TRUE;
    US_LOG(SB_TAG " hit journal: couldn't open %s - none written\n", _strFile.str_String);
    return FALSE;
  }
  fprintf(_pf, "# UltraSam's hit journal, %04d-%02d-%02d %02d:%02d:%02d - tools/check_hitlog.py reads it\n", st.wYear,
    st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
  fprintf(_pf, "# asked, taken: ULTRAKILL's damage (ours / us_fDamageScale %.2f); before, after: Sam's health; knock: u/s "
    "given (0 none, - not ours); dist: m from the player; reached: his ReceiveDamage got it\n", weapons::us_fDamageScale);
  fprintf(_pf, "# HIT\tn\tclock\ttime\tfrom\thand\tclass\tid\tweight\tzone\tdmt\tasked\tbefore\tafter\ttaken\tkilled\tknock\t"
    "dist\treached\tscale\n");
  US_LOG(SB_TAG " hit journal: %s\n", _strFile.str_String);
  return TRUE;
};

static void WorldLine(void) {
  if (!_bWorldDue || _pf == NULL) return;
  _bWorldDue = FALSE;
  fprintf(_pf, "WORLD\t%s\t%s\t%s\n", Clock().str_String, _strWorld.str_String, _strLoaded.str_String);
};

static const char *ZoneName(INDEX iZone) {
  return iZone == damage::HZ_HEAD ? "head" : iZone == damage::HZ_LIMB ? "limb" : "body";
};

static CTString DmtName(INDEX iDmt) {
  switch (iDmt) {
    case DMT_EXPLOSION: return "explosion";
    case DMT_PROJECTILE: return "projectile";
    case DMT_CLOSERANGE: return "closerange";
    case DMT_BULLET: return "bullet";
    case DMT_IMPACT: return "impact";
    case DMT_BURNING: return "burning";
    case DMT_CANNONBALL: return "cannonball";
    case DMT_CANNONBALL_EXPLOSION: return "cannonball_explosion";
    case DMT_CHAINSAW: return "chainsaw";
  }
  return CTString(0, "dmt%d", iDmt);
};

static void Write(CEntity *penE, INDEX iDmt, FLOAT fDamage, FLOAT fBefore, FLOAT fAfter, BOOL bKilled, INDEX iZone,
  FLOAT fKnock, const FLOAT3D &vHit, BOOL bReached, const char *strFrom) {
  if (!Open()) return;
  WorldLine();
  const FLOAT fScale = bosses::Scale(penE);
  const FLOAT fAsked = fDamage / fScale, fTaken = (fBefore - fAfter) / fScale;
  CEntity *penP = movement::Tracked();
  const FLOAT fDist = penP != NULL ? (vHit - penP->GetPlacement().pl_PositionVector).Length() : -1.0f;
  // (a float's own error on his health: a tiny damage off a big health isn't exact - 4 of its steps)
  const FLOAT fUlp = 4.0f * 1.2e-7f * Max(fabsf(fBefore), fabsf(fAfter)) / fScale;
  _ctHits++;
  if (!bReached) _ctUnreached++;
  else if (fabsf(fTaken - fAsked) > 0.005f + fAsked * 0.001f + fUlp) _ctOff++;
  const CTString strKnock = fKnock < 0.0f ? CTString("-") : CTString(0, "%.1f", fKnock);
  fprintf(_pf, "HIT\t%lu\t%s\t%.2f\t%s\t%s\t%s\t%lu\t%s\t%s\t%s\t%.3f\t%.2f\t%.2f\t%.3f\t%d\t%s\t%.1f\t%d\t%g\n",
    _ctHits, Clock().str_String, _pTimer->CurrentTick(), strFrom, weapons::InHandName().str_String,
    penE->GetClass()->ec_pdecDLLClass->dec_strName, penE->en_ulID, enemies::WeightName(enemies::WeightOf(penE)),
    ZoneName(iZone), DmtName(iDmt).str_String, fAsked, fBefore, fAfter, fTaken, bKilled ? 1 : 0, strKnock.str_String, fDist,
    bReached ? 1 : 0, fScale);
  _bDirty = TRUE;
};

// --- the hits caught where they're dealt: each one of the player's on a live enemy, a frame while it's dealt (one
// dealt inside another's - a death's - on top of it)
struct Frame { ULONG ulID; BOOL bReached; FLOAT fKnock; };
static const INDEX CT_FRAMES = 8;
static Frame _afr[CT_FRAMES];
static INDEX _ctFrames = 0;
static BOOL _bHooked = FALSE;

typedef void (CEntity::*CInflict)(CEntity *, CEntity *, enum DamageType, FLOAT, const FLOAT3D &, const FLOAT3D &);
static CInflict _pInflict = NULL;

class CInflictHook : public CEntity {
public:
  void P_Inflict(CEntity *penToDamage, CEntity *penInflictor, enum DamageType dmt, FLOAT fDamage, const FLOAT3D &vHit,
    const FLOAT3D &vDirection) {
    if (!us_bHitLog || fDamage <= 0.0f || penToDamage == NULL || penInflictor == NULL ||
      penInflictor != movement::Tracked() || !(penToDamage->GetFlags() & ENF_ALIVE) ||
      !UsEnemy(penToDamage) || _ctFrames >= CT_FRAMES) {
      (this->*_pInflict)(penToDamage, penInflictor, dmt, fDamage, vHit, vDirection);
      return;
    }
    // (kept till its line's written, whatever his death does)
    CEntityPointer penKeep = penToDamage;
    const FLOAT fBefore = ((CLiveEntity *)penToDamage)->en_fHealth;
    const INDEX iZone = damage::Zone(penToDamage, vHit, vDirection);
    Frame &fr = _afr[_ctFrames++];
    fr.ulID = penToDamage->en_ulID;
    fr.bReached = FALSE;
    fr.fKnock = -1.0f;
    (this->*_pInflict)(penToDamage, penInflictor, dmt, fDamage, vHit, vDirection);
    const Frame frDone = _afr[--_ctFrames];
    const FLOAT fAfter = ((CLiveEntity *)penToDamage)->en_fHealth;
    const BOOL bKilled = !(penToDamage->GetFlags() & ENF_ALIVE) || fAfter <= 0.0f;
    // (none named - not one of ours: whoever dealt it, a projectile of Sam's sent back by a parry, ...)
    CTString strBy = "-";
    if (Current(NULL) == NULL && this != penInflictor) strBy.PrintF("by %s", GetClass()->ec_pdecDLLClass->dec_strName);
    Write(penToDamage, dmt, fDamage, fBefore, fAfter, bKilled, iZone, frDone.fKnock, vHit, frDone.bReached,
      Current(strBy.str_String));
  };
};

BOOL Init(void) {
  _pInflict = &CEntity::InflictDirectDamage;
  HFuncPatch hPatch = CreatePatch(_pInflict, &CInflictHook::P_Inflict, "UltraSam: CEntity::InflictDirectDamage()");
  _bHooked = hPatch != NULL && hPatch->IsPatched();
  if (!_bHooked) {
    CPrintF(SB_TAG " hit journal: couldn't hook CEntity::InflictDirectDamage - only the hits reaching an enemy written\n");
  }
  return _bHooked;
};

void Reached(CEntity *penE, INDEX iDmt, FLOAT fDamage, FLOAT fBefore, FLOAT fAfter, BOOL bKilled, INDEX iZone,
  FLOAT fKnock, const FLOAT3D &vHit) {
  if (!us_bHitLog || penE == NULL) return;
  for (INDEX i = _ctFrames - 1; i >= 0; i--) {
    if (_afr[i].ulID != penE->en_ulID) continue;
    _afr[i].bReached = TRUE;
    _afr[i].fKnock = fKnock;
    return;
  }
  // (not one of ours dealt directly - Sam's range damage: its line now)
  Write(penE, iDmt, fDamage, fBefore, fAfter, bKilled, iZone, fKnock, vHit, TRUE, Current("range"));
};

// --- the marks
static BOOL _bShotDue = FALSE, _bKeyWas = FALSE;
static CTString _strShot = "";
static double _tmToast = -100.0;
static const double TOAST_ON = 2.0, TOAST_FADE = 0.5;

void Mark(void) {
  if (!us_bHitLog || !Open()) return;
  WorldLine();
  _ctMarks++;
  _strShot.PrintF("%s_mark%02lu.tga", _strStem.str_String, _ctMarks);
  const CTFileName fnmShot = _strShot;
  fprintf(_pf, "MARK\t%lu\t%s\t%.2f\t%s\n", _ctMarks, Clock().str_String, _pTimer->CurrentTick(),
    (fnmShot.FileName() + fnmShot.FileExt()).str_String);
  fflush(_pf);
  _bDirty = FALSE;
  _bShotDue = TRUE;
  _tmToast = RealNow();
  US_LOG(SB_TAG " hit journal: MARK %lu\n", _ctMarks);
  // (the arm as it was drawn - the owner's small red arm in the middle hunted, 2026-10-22)
  viewmodel::LogArm();
};

void OnFrame(CDrawPort *pdp) {
  // (its key's press - the frame it went down)
  const BOOL bKey = us_bHitLog && us_iKeyMark > 0 && keys::Down(us_iKeyMark);
  if (bKey && !_bKeyWas) Mark();
  _bKeyWas = bKey;
  // (the screen as he saw it as he marked it - before "MARK n" shows on it)
  if (_bShotDue && pdp != NULL) {
    _bShotDue = FALSE;
    try {
      CImageInfo ii;
      pdp->GrabScreen(ii, 0);
      ii.SaveTGA_t(CTFileName(_strShot));
      US_LOG(SB_TAG " hit journal: its shot %s\n", _strShot.str_String);
    } catch (char *strError) {
      CPrintF(SB_TAG " hit journal: its shot - %s\n", strError);
    }
  }
  const double tmNow = RealNow();
  if (_pf != NULL && _bDirty && tmNow - _tmFlushed > 0.5) {
    fflush(_pf);
    _bDirty = FALSE;
    _tmFlushed = tmNow;
  }
};

void Reset(const CTFileName &fnmWorld, const CTFileName &fnmLoaded) {
  _strWorld = fnmWorld;
  _strLoaded = fnmLoaded;
  _bWorldDue = TRUE;
  _ctFrames = 0;
};

BOOL Toast(CTString &str, FLOAT &fAlpha) {
  const double t = RealNow() - _tmToast;
  if (t < 0.0 || t > TOAST_ON + TOAST_FADE) return FALSE;
  str.PrintF("MARK %lu", _ctMarks);
  fAlpha = Clamp((FLOAT)((TOAST_ON + TOAST_FADE - t) / TOAST_FADE), 0.0f, 1.0f);
  return TRUE;
};

void Close(void) {
  if (_pf == NULL) return;
  fclose(_pf);
  _pf = NULL;
};

CTString Status(void) {
  return CTString(0, "hit journal %s (%s): %lu hits written (%lu asked and taken apart, %lu not reached him), %lu marks; "
    "%s", us_bHitLog ? "on" : "off", _bHooked ? "caught where dealt" : "only those reaching him", _ctHits, _ctOff,
    _ctUnreached, _ctMarks, _strFile == "" ? "no file yet" : _strFile.str_String);
};

}; // namespace

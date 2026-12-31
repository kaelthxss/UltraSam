/* UltraSam - ULTRAKILL's Dual Wield for Sam's power-ups. See DualWield.h. */
#include "StdH.h"
#include "DualWield.h"
#include "SBridge.h"
#include "Player.h"
#include "Feel.h"
#include "Lights.h"
#include <vector>

namespace dualwield {

INDEX us_bDualWield = TRUE;
FLOAT us_fDualJuice = 30.0f;
INDEX us_iTestDual = 0;

static INDEX _ctCopies = 0;
static FLOAT _fJuice = 0.0f, _fJuiceMax = 0.0f;
static ULONG _ctGiven = 0, _ctEnded = 0, _ctEchoed = 0;
// (the copies' shots to come: each its copy and its time - the game's)
struct Pending { EchoFn pfn; INDEX i0, i1, iCopy; FLOAT tmDue; };
static std::vector<Pending> _aPending;
static INDEX _iCopyNow = -1;

void Reset(void) {
  _ctCopies = 0;
  _fJuice = _fJuiceMax = 0.0f;
  _aPending.clear();
};

// tests (drawgate): a gun's draw and its first fire after it - every gun's fire comes through Echo
INDEX us_bTestDrawGate = FALSE;
static FLOAT _tmTestDrawn = -1.0f;
static CTString _strTestDrawn = "";

void TestDrawn(const char *strGun) {
  if (!us_bTestDrawGate) return;
  _tmTestDrawn = _pTimer->CurrentTick();
  _strTestDrawn = strGun;
  US_LOG(SB_TAG " drawgate: %s drawn at %.2f\n", strGun, _tmTestDrawn);
};

void Echo(EchoFn pfn, INDEX i0, INDEX i1) {
  if (us_bTestDrawGate && _iCopyNow < 0 && _tmTestDrawn >= 0.0f) {
    US_LOG(SB_TAG " drawgate: %s first fired %.2f s after its draw\n", _strTestDrawn.str_String,
      _pTimer->CurrentTick() - _tmTestDrawn);
    _tmTestDrawn = -1.0f;
  }
  if (pfn == NULL || _iCopyNow >= 0) return;
  for (INDEX c = 0; c < _ctCopies; c++) {
    Pending p = { pfn, i0, i1, c, _pTimer->CurrentTick() + Delay(c) };
    _aPending.push_back(p);
  }
};

INDEX CopyNow(void) { return _iCopyNow; };

FLOAT RightFor(INDEX iCopy, FLOAT fRight) {
  return Mirrored(iCopy) ? -fRight - Out(iCopy) : fRight + Out(iCopy);
};

FLOAT Right(FLOAT fRight) { return _iCopyNow < 0 ? fRight : RightFor(_iCopyNow, fRight); };

// (the copies' shots due by this tick, in turn)
static void Echoes(CEntity *penPlayer) {
  if (_aPending.empty() || penPlayer == NULL) return;
  const FLOAT tmNow = _pTimer->CurrentTick() + 0.001f;
  std::vector<Pending> aDue;
  size_t iKept = 0;
  for (size_t i = 0; i < _aPending.size(); i++) {
    if (_aPending[i].tmDue <= tmNow) aDue.push_back(_aPending[i]);
    else _aPending[iKept++] = _aPending[i];
  }
  _aPending.resize(iKept);
  for (size_t i = 0; i < aDue.size(); i++) {
    if (aDue[i].iCopy >= _ctCopies) continue;
    _iCopyNow = aDue[i].iCopy;
    aDue[i].pfn(penPlayer, aDue[i].i0, aDue[i].i1);
    _iCopyNow = -1;
    _ctEchoed++;
  }
};

INDEX Copies(void) { return _ctCopies; };
FLOAT Juice01(void) { return _fJuiceMax > 0.0f ? Clamp(_fJuice / _fJuiceMax, 0.0f, 1.0f) : 0.0f; };
// (DualWieldPickup: 0.05, and a twentieth of a second more for each copy before it)
FLOAT Delay(INDEX iCopy) { return 0.05f + iCopy * 0.05f; };
// (...the copies before it even: mirrored; its holder 1.5 u out a step for each pair before it)
BOOL Mirrored(INDEX iCopy) { return iCopy % 2 == 0; };
FLOAT Out(INDEX iCopy) { return iCopy % 2 == 0 ? (iCopy / 2) * 1.5f : ((iCopy + 1) / 2) * 1.5f; };

void Give(CEntity *penPlayer, const FLOAT3D &vAt) {
  if (_ctCopies < MAX_COPIES) _ctCopies++;
  if (_fJuice < us_fDualJuice) {
    _fJuiceMax = us_fDualJuice;
    _fJuice = us_fDualJuice;
  }
  _ctGiven++;
  // its effect: PowerUpDualGet's sounds, its light; the camera shaken
  feel::Play(feel::SND_DUALGET);
  feel::Play(feel::SND_SLAMLAND);
  feel::ShakeUk(0.35f);
  lights::Flash(vAt, 1.0f, 0.6f, 0.0f, 15.0f, 10.0f, lights::F_INTENSITY, 20.0f, 0.5f);
  US_LOG(SB_TAG " dual wield: a pickup taken - %d copies, %.0f s\n", _ctCopies, _fJuice);
};

void OnStep(CEntity *penPlayer) {
  if (us_iTestDual > 0 && penPlayer != NULL) {
    for (INDEX i = 0; i < us_iTestDual; i++) Give(penPlayer, penPlayer->GetPlacement().pl_PositionVector);
    us_iTestDual = 0;
  }
  // (tests: -1 - over now)
  if (us_iTestDual < 0) {
    us_iTestDual = 0;
    if (_ctCopies > 0) _fJuice = 0.0f;
  }
  Echoes(penPlayer);
  if (_ctCopies <= 0) return;
  // (the game's time: a tick's - a hit-stop's ticks don't come)
  _fJuice -= _pTimer->TickQuantum;
  if (_fJuice > 0.0f) return;
  _ctCopies = 0;
  _fJuice = _fJuiceMax = 0.0f;
  _aPending.clear();
  _ctEnded++;
  feel::Play(feel::SND_DUALEND);
  if (penPlayer != NULL) {
    lights::Flash(penPlayer->GetPlacement().pl_PositionVector, 1.0f, 0.6f, 0.0f, 15.0f, 10.0f, lights::F_INTENSITY,
      20.0f, 0.5f);
  }
  US_LOG(SB_TAG " dual wield: over\n");
};

CTString Status(void) {
  return CTString(0, "dual wield %s: %d copies, %.1f s of %.1f left; %u pickups taken, %u ended; %u copies' shots",
    us_bDualWield ? "on" : "off", _ctCopies, _fJuice, _fJuiceMax, _ctGiven, _ctEnded, _ctEchoed);
};

}; // namespace

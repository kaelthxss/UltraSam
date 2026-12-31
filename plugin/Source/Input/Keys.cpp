/* UltraSam - V1's own keys. See Keys.h. */
#include "StdH.h"
#include "Keys.h"

namespace keys {

INDEX us_iKeyDash = VK_SHIFT;
INDEX us_iKeySlide = VK_CONTROL;
INDEX us_iKeyJump = VK_SPACE;
INDEX us_bIgnoreKeys = FALSE;
INDEX us_iKeyRevolver = '1';
INDEX us_iKeyCannon = '5';     // (no longer used: the cannon is on slot 4 - D-033; kept, his saved value read)
INDEX us_iKeyRockets = '4';
INDEX us_iKeyVariant = 'Q';
INDEX us_iKeyShotgun = '3';
INDEX us_iKeyNailgun = '2';
INDEX us_iKeyRail = 'X';
INDEX us_iKeyVariant1 = 0;
INDEX us_iKeyVariant2 = 0;
INDEX us_iKeyVariant3 = 0;

// the slot keys: a press kept till it's taken (a tap between two ticks isn't lost)
static BOOL _abSlotDown[SLOT_COUNT] = { FALSE };
static BOOL _abSlotPressed[SLOT_COUNT] = { FALSE };
// the alternate fire's the same (the owner, 2026-10-23: coins thrown on in a railcoin's stops weren't seen - his taps came
// while no tick ran, read only at the tick)
static INDEX _iAltVK = 0;
static BOOL _bAltDown = FALSE, _bAltPressed = FALSE;
static FLOAT _atmAlt[ALT_PRESSES];   // the presses' game times (between the ticks, as drawn) since they were last taken
static INDEX _ctAlt = 0;
// tests: alternate-fire presses made by a beat - us_iTestAltTaps of them, one every us_fTestAltEvery s of game time, each
// at the frame it comes in, as a hand's would
INDEX us_iTestAltTaps = 0;
FLOAT us_fTestAltEvery = 0.21f;
static FLOAT _tmTestAltNext = -1.0f;

static INDEX SlotKey(Slot s) {
  return s == SLOT_REVOLVER ? us_iKeyRevolver : s == SLOT_ROCKETS ? us_iKeyRockets : s == SLOT_SHOTGUN ? us_iKeyShotgun :
    s == SLOT_NAILGUN ? us_iKeyNailgun : s == SLOT_RAIL ? us_iKeyRail : s == SLOT_VAR1 ? us_iKeyVariant1 :
    s == SLOT_VAR2 ? us_iKeyVariant2 : s == SLOT_VAR3 ? us_iKeyVariant3 :
    us_iKeyVariant;
};

// a key between two ticks: held when the tick started, its first press and first release in it (fractions; -1: none)
struct Track {
  BOOL bHeld;       // now
  BOOL bWasHeld;    // as the tick started
  FLOAT fPress, fRelease;
  BOOL bTap;        // a test's tap: let go as the next tick starts
};
static Track _atr[KEY_COUNT] = { { FALSE, FALSE, -1.0f, -1.0f, FALSE }, { FALSE, FALSE, -1.0f, -1.0f, FALSE },
  { FALSE, FALSE, -1.0f, -1.0f, FALSE } };

static BOOL _abVirtual[KEY_COUNT] = { FALSE, FALSE, FALSE };

BOOL Playing(void) {
  HWND hwnd = GetForegroundWindow();
  DWORD dwPid = 0;
  GetWindowThreadProcessId(hwnd, &dwPid);
  if (dwPid != GetCurrentProcessId()) return FALSE;
  CGameAPI *pGame = GetGameAPI();
  return pGame->IsGameOn() && !pGame->IsMenuOn() && pGame->GetConState() == 0 && pGame->GetCompState() == 0;
};

static BOOL _bLocked = FALSE;
void SetLocked(BOOL bLocked) { _bLocked = bLocked; };
BOOL Locked(void) { return _bLocked; };

BOOL Down(INDEX iVK) {
  if (us_bIgnoreKeys || _bLocked || iVK <= 0 || iVK >= 256 || !Playing()) return FALSE;
  return (GetAsyncKeyState(iVK) & 0x8000) != 0;
};

void SampleFrame(void) {
  for (INDEX s = 0; s < SLOT_COUNT; s++) {
    const BOOL bDown = Down(SlotKey((Slot)s));
    if (bDown && !_abSlotDown[s]) _abSlotPressed[s] = TRUE;
    _abSlotDown[s] = bDown;
  }
  if (us_iTestAltTaps > 0) {
    const FLOAT tmNow = _pTimer->CurrentTick() + Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f) * _pTimer->TickQuantum;
    if (_tmTestAltNext < 0.0f || tmNow >= _tmTestAltNext) {
      _bAltPressed = TRUE;
      if (_ctAlt < ALT_PRESSES) _atmAlt[_ctAlt++] = tmNow;
      us_iTestAltTaps--;
      _tmTestAltNext = us_iTestAltTaps > 0 ? (_tmTestAltNext < 0.0f ? tmNow : _tmTestAltNext) + us_fTestAltEvery : -1.0f;
    }
  }
  if (_iAltVK > 0) {
    const BOOL bDown = Down(_iAltVK);
    if (bDown && !_bAltDown) {
      _bAltPressed = TRUE;
      if (_ctAlt < ALT_PRESSES) {
        _atmAlt[_ctAlt++] = _pTimer->CurrentTick() + Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f) * _pTimer->TickQuantum;
      }
    }
    _bAltDown = bDown;
  }
  const INDEX aiVK[KEY_COUNT] = { us_iKeyDash, us_iKeySlide, us_iKeyJump };
  // (how far the game is between its last tick and the next as this frame is drawn)
  const FLOAT fAt = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  for (INDEX i = 0; i < KEY_COUNT; i++) {
    Track &tr = _atr[i];
    if (tr.bTap) continue; // (a test's tap owns the key until it's let go)
    // (a test's virtual key is down whatever window is in front)
    const BOOL bDown = _abVirtual[i] || Down(aiVK[i]);
    if (bDown && !tr.bHeld && tr.fPress < 0.0f) tr.fPress = fAt;
    if (!bDown && tr.bHeld && tr.fRelease < 0.0f) tr.fRelease = fAt;
    tr.bHeld = bDown;
  }
};

BOOL HeldAt(Key k, FLOAT fAt) {
  const Track &tr = _atr[k];
  const BOOL bPressed = tr.fPress >= 0.0f && tr.fPress < fAt;
  const BOOL bReleased = tr.fRelease >= 0.0f && tr.fRelease < fAt;
  if (!tr.bWasHeld) {
    // up as the tick started: down from its press, up again from a release after it
    return bPressed && !(bReleased && tr.fRelease > tr.fPress);
  }
  // down as the tick started: up from its release, down again from a press after it
  return !bReleased || (bPressed && tr.fPress > tr.fRelease);
};

BOOL Seen(Key k) {
  const Track &tr = _atr[k];
  return tr.bWasHeld || tr.bHeld || tr.fPress >= 0.0f;
};

FLOAT PressedAt(Key k) {
  const Track &tr = _atr[k];
  if (tr.fPress < 0.0f) return -1.0f;
  // a press in this tick: up as it started, or let go and pressed again
  return (!tr.bWasHeld || (tr.fRelease >= 0.0f && tr.fRelease < tr.fPress)) ? tr.fPress : -1.0f;
};

void SetVirtual(Key k, BOOL bDown) {
  _abVirtual[k] = bDown;
};

void EndTick(void) {
  for (INDEX i = 0; i < KEY_COUNT; i++) {
    Track &tr = _atr[i];
    tr.bWasHeld = tr.bHeld;
    tr.fPress = tr.fRelease = -1.0f;
    if (tr.bTap) {
      // the tap is let go right as the next tick starts
      tr.bTap = FALSE;
      tr.bHeld = FALSE;
      tr.fRelease = 0.0f;
    }
  }
};

BOOL TakeSlot(Slot s) {
  const BOOL b = _abSlotPressed[s];
  _abSlotPressed[s] = FALSE;
  return b;
};

void WatchAlt(INDEX iVK) { _iAltVK = iVK; };

BOOL TakeAltPress(FLOAT *atmAt, INDEX *pct) {
  const BOOL b = _bAltPressed;
  if (atmAt != NULL) for (INDEX i = 0; i < _ctAlt; i++) atmAt[i] = _atmAlt[i];
  if (pct != NULL) *pct = _ctAlt;
  _bAltPressed = FALSE;
  _ctAlt = 0;
  return b;
};

BOOL SlotKeyDown(void) {
  for (INDEX s = 0; s < SLOT_COUNT; s++) {
    if (_abSlotDown[s] || _abSlotPressed[s]) return TRUE;
  }
  return FALSE;
};

void InjectTap(Key k, FLOAT fAt) {
  Track &tr = _atr[k];
  tr.bWasHeld = FALSE;
  tr.bHeld = TRUE;
  tr.fPress = Clamp(fAt, 0.0f, 0.999f);
  tr.fRelease = -1.0f;
  tr.bTap = TRUE;
};

}; // namespace

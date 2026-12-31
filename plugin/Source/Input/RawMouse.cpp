/* UltraSam - the mouse, raw. See RawMouse.h. */
#include "StdH.h"
#include "RealTime.h"
#include "RawMouse.h"
#include "Player.h"
#include "SBridge.h"
#include "ShellVar.h"

#include <Extras/XGizmo/Objects/StructPtr.h>
#include <intrin.h>
#include <stdio.h>
#include <stdlib.h>

namespace rawmouse {

INDEX us_bRawMouse = TRUE;

// --- the mouse's counts (its thread)
static volatile LONG _lDX = 0, _lDY = 0;          // counts since the game's last read
static volatile LONG _ctEvents = 0, _ctAbsolute = 0;
static volatile LONG _bLastAbsolute = FALSE;       // the last motion came as a place, not a way (a tablet, a remote desktop)
static volatile LONG _bRegistered = FALSE;
static HWND _hwnd = NULL;
static HANDLE _hThread = NULL;
static DWORD _ulThread = 0;

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  if (msg == WM_INPUT) {
    RAWINPUT ri;
    UINT cb = sizeof(ri);
    if (GetRawInputData((HRAWINPUT)lParam, RID_INPUT, &ri, &cb, sizeof(RAWINPUTHEADER)) != (UINT)-1 &&
      ri.header.dwType == RIM_TYPEMOUSE && (ri.data.mouse.lLastX != 0 || ri.data.mouse.lLastY != 0)) {
      InterlockedIncrement(&_ctEvents);
      if (ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) {
        InterlockedIncrement(&_ctAbsolute);
        InterlockedExchange(&_bLastAbsolute, TRUE);
      } else {
        InterlockedExchangeAdd(&_lDX, ri.data.mouse.lLastX);
        InterlockedExchangeAdd(&_lDY, ri.data.mouse.lLastY);
        InterlockedExchange(&_bLastAbsolute, FALSE);
      }
    }
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
};

static DWORD WINAPI Thread(LPVOID) {
  WNDCLASSEXW wc;
  memset(&wc, 0, sizeof(wc));
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = WndProc;
  wc.hInstance = GetModuleHandleW(NULL);
  wc.lpszClassName = L"UltraSamRawMouse";
  RegisterClassExW(&wc);
  // (a window of no screen's - only its messages; the mouse's counts come to it whoever's in front)
  _hwnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL);
  if (_hwnd != NULL) {
    RAWINPUTDEVICE rid;
    rid.usUsagePage = 0x01;   // generic desktop
    rid.usUsage = 0x02;       // mouse
    rid.dwFlags = RIDEV_INPUTSINK;
    rid.hwndTarget = _hwnd;
    if (RegisterRawInputDevices(&rid, 1, sizeof(rid))) InterlockedExchange(&_bRegistered, TRUE);
  }
  // (above the game's own: a count waits for no frame)
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0) > 0) DispatchMessageW(&msg);
  if (_bRegistered) {
    RAWINPUTDEVICE rid;
    rid.usUsagePage = 0x01;
    rid.usUsage = 0x02;
    rid.dwFlags = RIDEV_REMOVE;
    rid.hwndTarget = NULL;
    RegisterRawInputDevices(&rid, 1, sizeof(rid));
    InterlockedExchange(&_bRegistered, FALSE);
  }
  if (_hwnd != NULL) DestroyWindow(_hwnd);
  _hwnd = NULL;
  return 0;
};

// --- how the counts get into the game
typedef BOOL (WINAPI *CGetCursorPos)(LPPOINT);
static CGetCursorPos _pGetCursorPos = NULL;
static BOOL _bPatched = FALSE;
static DWORD _ulGameThread = 0;
static double _tmServed = -100.0;
static ULONG _ctServed = 0, _ctDropped = 0;
static double _fCounts = 0.0;   // all the counts given (both ways)
static LONG _lLastX = 0, _lLastY = 0;   // the last way given

INDEX us_bRawMouseLog = FALSE;
// (1 since 2026-12-03, measured in the game with Windows's own mouse events, 3000 counts one way and back: each count once at
// 60, 144 and all the frames a second there are; the way before turned him by 16 %, 10 %, 9 % more - its events merged by
// Windows to 125 a second, the test's window being behind: a window in front gets them as they come, its last about 2 %)
INDEX us_iRawMouseWay = 1;

typedef void (CControls::*CCreateAction)(const CPlayerCharacter &, CPlayerAction &, BOOL);
static CCreateAction _pCreateAction = NULL;
static BOOL _bActionHooked = FALSE, _bActionTried = FALSE;
static volatile LONG _bAtAction = FALSE;   // the counts go in at the action now (each frame: OnFrame)
static LONG _ctCentred = 0;                // the mouse's events as the real cursor was last put back in the middle
// (the old way's two faults, counted as it's on - the tests': us_iRawMouseWay 0)
static ULONG _ctTickReads = 0, _ctLost = 0, _ctTwice = 0;
static double _fTickWay = 0.0;             // the real cursor's way the ticks' reads took beside the counts
static LONG _lFrameX = 0, _lTickX = 0;     // what the last frame's and the last tick's read were told

// (Sam's, by address - his GetInput's own: ShellVar.h; looked up on the game's thread - OnFrame)
static ShellVar<FLOAT> _svSensitivity("inp_fMouseSensitivity");
static ShellVar<INDEX> _svAcceleration("inp_bAllowMouseAcceleration"), _svInvert("inp_bInvertMouse");
static ShellVar<INDEX> _svObserver("ocam_bActive");   // (the Classics Patch's observer camera on)

// (the counts since they were last taken; none taken for a while - the menu, the console, another program in front: what
// came meanwhile isn't the game's)
static void Take(LONG &dx, LONG &dy) {
  dx = InterlockedExchange(&_lDX, 0);
  dy = InterlockedExchange(&_lDY, 0);
  const double tmNow = realtime::Now();
  if (tmNow - _tmServed > 0.25) {
    if (dx != 0 || dy != 0) _ctDropped++;
    dx = dy = 0;
  }
  _tmServed = tmNow;
  _ctServed++;
  _fCounts += labs(dx) + labs(dy);
  if (dx != 0 || dy != 0) {
    _lLastX = dx;
    _lLastY = dy;
    // (debugging: each way given, and the game's state as it's read - paused, its menu, its console)
    if (us_bRawMouseLog) {
      US_LOG(SB_TAG " raw mouse: %ld %ld given (paused %d, local pause %d, menu %d, console %d, game on %d)\n", dx, dy,
        _pNetwork->IsPaused(), _pNetwork->GetLocalPause(), GetGameAPI()->IsMenuOn(), GetGameAPI()->GetConState(),
        GetGameAPI()->IsGameOn());
    }
  }
};

// the mouse's two readings, as GetInput makes them of a way (its precision and filter kept off while playing: Keep)
static FLOAT Sensitivity(void) {
  const FLOAT f = _svSensitivity.sv_p != NULL ? *_svSensitivity.sv_p : 1.0f;
  return _svAcceleration.sv_p != NULL && *_svAcceleration.sv_p ? f * 0.25f : f;
};

static void SetReadings(LONG dx, LONG dy) {
  const FLOAT fSens = Sensitivity();
  const BOOL bInvert = _svInvert.sv_p != NULL && *_svInvert.sv_p;
  _pInput->inp_caiAllAxisInfo[MOUSE_X_AXIS].cai_fReading = +FLOAT(dx) * fSens;
  _pInput->inp_caiAllAxisInfo[MOUSE_Y_AXIS].cai_fReading = (bInvert ? +FLOAT(dy) : -FLOAT(dy)) * fSens;
};

// Sam's controls making the player's action - each frame's prescan, each tick: both under the timer's lock
class CControlsHook : public CControls {
public:
  void P_CreateAction(const CPlayerCharacter &pc, CPlayerAction &pa, BOOL bPreScan) {
    // (a second player's without the mouse - none of its counts)
    BOOL bMouse = FALSE;
    for (INDEX a = 0; a < AXIS_ACTIONS_CT && !bMouse; a++) {
      const INDEX iAxis = ctrl_aaAxisActions[a].aa_iAxisAction;
      bMouse = iAxis == MOUSE_X_AXIS || iAxis == MOUSE_Y_AXIS;
    }
    const BOOL bOurs = bMouse && _bAtAction && _pInput != NULL;
    if (bOurs) {
      LONG dx, dy;
      Take(dx, dy);
      SetReadings(dx, dy);
    }
    (this->*_pCreateAction)(pc, pa, bPreScan);
    if (bOurs) SetReadings(0, 0);
  };
};

// (the vanilla Game's CreateAction: its vtable's 9th - known by its call of the player's ctl_ComposeActionPacket, the
// Entities library's; a Game library with another there isn't touched)
static const INDEX ACTION_SLOT = 8;
static const char *const SYM_COMPOSE = "?ctl_ComposeActionPacket@@YAXABVCPlayerCharacter@@AAVCPlayerAction@@H@Z";

static void HookAction(void) {
  if (_bActionTried || _pGame == NULL) return;
  _bActionTried = TRUE;
  const size_t iCompose = (size_t)ClassicsCore_GetEntitiesSymbol(SYM_COMPOSE);
  const UBYTE *pub = (const UBYTE *)(*(void ***)&_pGame->gm_actrlControls[0])[ACTION_SLOT];
  BOOL bFound = FALSE;
  MEMORY_BASIC_INFORMATION mbi;
  if (iCompose != 0 && VirtualQuery(pub, &mbi, sizeof(mbi)) != 0 && mbi.State == MEM_COMMIT &&
    (mbi.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) {
    const UBYTE *pubEnd = Min((const UBYTE *)mbi.BaseAddress + mbi.RegionSize, pub + 1024) - 6;
    for (const UBYTE *p = pub; p < pubEnd && !bFound; p++) {
      if (p[0] != 0xFF || p[1] != 0x15) continue;   // call [address]
      const size_t *piCell = *(const size_t *const *)(p + 2);
      MEMORY_BASIC_INFORMATION mbiCell;
      bFound = VirtualQuery(piCell, &mbiCell, sizeof(mbiCell)) != 0 && mbiCell.State == MEM_COMMIT &&
        !(mbiCell.Protect & (PAGE_NOACCESS | PAGE_GUARD)) && *piCell == iCompose;
    }
  }
  if (bFound) {
    // (no tick inside it as it's patched)
    CTSingleLock slTicks(&_pTimer->tm_csHooks, TRUE);
    StructPtr ptr((size_t)pub);
    _pCreateAction = ptr(CCreateAction());
    HFuncPatch hPatch = CreatePatch(_pCreateAction, &CControlsHook::P_CreateAction, "UltraSam: CControls::CreateAction()");
    _bActionHooked = hPatch != NULL && hPatch->IsPatched();
  }
  US_LOG_PROBLEM(!_bActionHooked, SB_TAG " raw mouse: the player's action (%08X) %s\n", (ULONG)(size_t)pub,
    _bActionHooked ? "patched - each count in it once" : bFound ? "NOT patched - the counts through the cursor" :
    "isn't Sam's CreateAction - the counts through the cursor");
};

// (Sam's GetInput asking - the engine's own or the Classics Patch's ExtendedInput - not an overlay's or another library's)
static size_t _aiInput[2][2] = { { 0, 0 }, { 0, 0 } };

static void FindInput(void) {
  static const char *const astr[2] = { "Engine.dll", "ExtendedInput.dll" };
  for (INDEX i = 0; i < 2; i++) {
    if (_aiInput[i][1] != 0) continue;
    HMODULE h = GetModuleHandleA(astr[i]);
    if (h == NULL) continue;
    const IMAGE_NT_HEADERS *pnt = (const IMAGE_NT_HEADERS *)((const UBYTE *)h + ((const IMAGE_DOS_HEADER *)h)->e_lfanew);
    _aiInput[i][0] = (size_t)h;
    _aiInput[i][1] = (size_t)h + pnt->OptionalHeader.SizeOfImage;
  }
};

static BOOL ByInput(size_t iFrom) {
  return (iFrom >= _aiInput[0][0] && iFrom < _aiInput[0][1]) || (iFrom >= _aiInput[1][0] && iFrom < _aiInput[1][1]);
};

static BOOL WINAPI P_GetCursorPos(LPPOINT ppt) {
  if (us_bRawMouse && _bRegistered && !_bLastAbsolute && ppt != NULL && _pInput != NULL && _pInput->IsInputEnabled()
    && ByInput((size_t)_ReturnAddress())) {
    const BOOL bFrame = GetCurrentThreadId() == _ulGameThread;
    ppt->x = _pInput->inp_slScreenCenterX;
    ppt->y = _pInput->inp_slScreenCenterY;
    if (_bAtAction) {
      // (the tick's: under the lock - nothing; the vanilla GetInput reads the wheel only with the cursor read)
      if (!bFrame) return TRUE;
      // (the frame's: outside it - the readings left alone, a tick's action may be at them: a read that failed. The real
      // cursor back in the middle as the mouse has moved: GetInput puts it there itself when it isn't told it's there)
      const LONG ctEvents = _ctEvents;
      if (ctEvents != _ctCentred) {
        _ctCentred = ctEvents;
        ppt->x++;
      }
      return FALSE;
    }
    if (bFrame) {
      LONG dx, dy;
      Take(dx, dy);
      ppt->x += dx;
      ppt->y += dy;
      _lFrameX = dx;
      return TRUE;
    }
    // (the tick's, the counts through the cursor: as till 2026-12-02 for the tests - the real cursor's way beside them;
    // else nothing)
    if (_bActionHooked && us_iRawMouseWay == 0 && US_DEV_ON) {
      const BOOL bRead = _pGetCursorPos(ppt);
      _lTickX = ppt->x - _pInput->inp_slScreenCenterX;
      _ctTickReads++;
      _fTickWay += labs(_lTickX) + labs(ppt->y - _pInput->inp_slScreenCenterY);
      return bRead;
    }
    _lTickX = 0;
    return TRUE;
  }
  return _pGetCursorPos(ppt);
};

BOOL Init(void) {
  _ulGameThread = GetCurrentThreadId();
  HMODULE hUser = GetModuleHandleA("user32.dll");
  _pGetCursorPos = hUser != NULL ? (CGetCursorPos)GetProcAddress(hUser, "GetCursorPos") : NULL;
  if (_pGetCursorPos != NULL) {
    HFuncPatch hPatch = CreatePatch(_pGetCursorPos, &P_GetCursorPos, "UltraSam: GetCursorPos()");
    _bPatched = hPatch != NULL && hPatch->IsPatched();
  }
  if (!_bPatched) {
    CPrintF(SB_TAG " raw mouse: couldn't hook GetCursorPos - Sam's cursor-read mouse stays\n");
    return FALSE;
  }
  _hThread = CreateThread(NULL, 0, Thread, NULL, 0, &_ulThread);
  return _hThread != NULL;
};

// --- Sam's smoothing: off while playing, his own back in the menu (the controls are saved from there)
static const INDEX CT_CONTROLS = 9;   // the 8 profiles' and the extra
static BOOL _bKept = FALSE;
static INDEX _iFilterWas = 0, _iPrecisionWas = 0;
static BOOL _abSmoothWas[CT_CONTROLS];
static BOOL _aabAxisWas[CT_CONTROLS][AXIS_ACTIONS_CT];
static ULONG _ctSharpened = 0;

static CControls &ControlsOf(INDEX i) {
  return i < 8 ? _pGame->gm_actrlControls[i] : _pGame->gm_ctrlControlsExtra;
};

// (Sam's two, by address - each frame: ShellVar.h)
static ShellVar<INDEX> _svFilter("inp_bFilterMouse"), _svPrecision("inp_bMousePrecision");

static void Keep(BOOL bOff) {
  if (_pGame == NULL) return;
  if (bOff) {
    if (!_bKept) {
      _bKept = TRUE;
      _iFilterWas = _pShell->GetINDEX("inp_bFilterMouse");
      _iPrecisionWas = _pShell->GetINDEX("inp_bMousePrecision");
      for (INDEX i = 0; i < CT_CONTROLS; i++) {
        CControls &c = ControlsOf(i);
        _abSmoothWas[i] = c.ctrl_bSmoothAxes;
        for (INDEX a = 0; a < AXIS_ACTIONS_CT; a++) _aabAxisWas[i][a] = c.ctrl_aaAxisActions[a].aa_bSmooth;
      }
    }
    if (_svFilter.Get(0) != 0) _pShell->SetINDEX("inp_bFilterMouse", 0);
    if (_svPrecision.Get(0) != 0) _pShell->SetINDEX("inp_bMousePrecision", 0);
    for (INDEX i = 0; i < CT_CONTROLS; i++) {
      CControls &c = ControlsOf(i);
      c.ctrl_bSmoothAxes = FALSE;
      for (INDEX a = 0; a < AXIS_ACTIONS_CT; a++) c.ctrl_aaAxisActions[a].aa_bSmooth = FALSE;
    }
  } else if (_bKept) {
    _bKept = FALSE;
    _pShell->SetINDEX("inp_bFilterMouse", _iFilterWas);
    _pShell->SetINDEX("inp_bMousePrecision", _iPrecisionWas);
    for (INDEX i = 0; i < CT_CONTROLS; i++) {
      CControls &c = ControlsOf(i);
      c.ctrl_bSmoothAxes = _abSmoothWas[i];
      for (INDEX a = 0; a < AXIS_ACTIONS_CT; a++) c.ctrl_aaAxisActions[a].aa_bSmooth = _aabAxisWas[i][a];
    }
  }
};

// the player's view sharp: his character's settings (its copy in the game - the profile's own untouched) - Game's
// CPlayerSettings: the model's 16 chars, 2 bytes, then its flags (aligned, at 20); PSF_SHARPTURNING 1 << 5
static const INDEX PS_FLAGS = 20;
static const ULONG PSF_SHARP = 1UL << 5;

INDEX us_iTestRawSpin = 0;

void OnFrame(void) {
  // (tests: a turn held - these counts every frame, as a hand turning steadily)
  if (us_iTestRawSpin != 0) InterlockedExchangeAdd(&_lDX, us_iTestRawSpin);
  const BOOL bPlaying = us_bRawMouse && _pGame != NULL && GetGameAPI()->IsGameOn() && !_pGame->gm_bMenuOn;
  Keep(bPlaying);
  CEntity *pen = bPlaying ? player::Local() : NULL;
  if (pen != NULL) {
    HookAction();
    FindInput();
    _svSensitivity.Ptr();
    _svAcceleration.Ptr();
    _svInvert.Ptr();
  }
  // (the observer camera and a demo read the mouse themselves: through the cursor)
  InterlockedExchange(&_bAtAction, pen != NULL && us_iRawMouseWay == 1 && _bActionHooked && _bPatched && _bRegistered
    && !_bLastAbsolute && !_pNetwork->IsPlayingDemo() && !_svObserver.Get(0));
  if (pen == NULL) return;
  ULONG &ulFlags = *(ULONG *)(((CPlayerEntity *)pen)->en_pcCharacter.pc_aubAppearance + PS_FLAGS);
  if (!(ulFlags & PSF_SHARP)) {
    ulFlags |= PSF_SHARP;
    _ctSharpened++;
  }
};

void ForFile(void) { Keep(FALSE); };

void Shutdown(void) {
  Keep(FALSE);
  if (_hThread == NULL) return;
  PostThreadMessageW(_ulThread, WM_QUIT, 0, 0);
  WaitForSingleObject(_hThread, 1000);
  CloseHandle(_hThread);
  _hThread = NULL;
};

void TestCounts(const char *strArgs) {
  long dx = 0, dy = 0;
  if (sscanf(strArgs, "%ld %ld", &dx, &dy) < 2) return;
  InterlockedExchangeAdd(&_lDX, dx);
  InterlockedExchangeAdd(&_lDY, dy);
  US_LOG(SB_TAG " raw mouse: test counts %ld %ld\n", dx, dy);
};

// a count's turn in degrees (Sam's: inp_fMouseSensitivity, a quarter of it with inp_bAllowMouseAcceleration, his
// controls' turn axis - CalculateInfluencesForAllAxis: 1.2 ^ ((global - 50) / 5) x 2 ^ ((the axis's - 50) / 5))
static FLOAT DegreesACount(void) {
  if (_pGame == NULL) return 0.0f;
  FLOAT f = _pShell->GetFLOAT("inp_fMouseSensitivity");
  if (_pShell->GetINDEX("inp_bAllowMouseAcceleration")) f *= 0.25f;
  // (the single player's profile - its controls)
  const INDEX iProfile = Clamp((INDEX)GetGameAPI()->GetProfileForSP(), (INDEX)0, (INDEX)7);
  return f * fabsf(_pGame->gm_actrlControls[iProfile].ctrl_aaAxisActions[4 /* AXIS_TURN_LR */].aa_fAxisInfluence);
};

CTString Status(void) {
  CEntity *pen = player::Local();
  const ULONG ulFlags = pen != NULL ? *(ULONG *)(((CPlayerEntity *)pen)->en_pcCharacter.pc_aubAppearance + PS_FLAGS) : 0;
  // (the eyes' way the tick left: standing, Sam turns the head alone - the body follows past HEADING_MAX or walking -
  // so the body's heading isn't the look's)
  const ANGLE3D aLook = pen != NULL ? IWorld::GetViewpoint((CPlayerEntity *)pen, FALSE).pl_OrientationAngle : ANGLE3D(0, 0, 0);
  // (all he's turned since his first action, not taken round: the counts given against it - the tests)
  const ANGLE3D *paLocal = pen != NULL ? (const ANGLE3D *)player::Prop(pen, player::PROP_LOCAL_ROTATION) : NULL;
  return CTString(0, "raw mouse %s (%s, %s; in %s): %ld events (%ld as places), %lu reads answered, %.0f counts given, %lu "
    "dropped after a pause; last %ld %ld; %.7f deg a count; turned in all %.4f %.4f; the old way: %lu ticks' reads of the real "
    "cursor - %.0f px, %lu frames' ways lost, %lu ticks given a frame's; look heading %.3f pitch %.3f; Sam's smoothing %s "
    "(filter %d, precision %d); view %s (made sharp %lu times)", us_bRawMouse ? "on" : "off",
    _bPatched ? "cursor patched" : "UNPATCHED", _bRegistered ? "registered" : "NOT REGISTERED",
    _bAtAction ? "at the action" : _bActionHooked ? "through the cursor" : "through the cursor, the action not patched",
    _ctEvents, _ctAbsolute, _ctServed, _fCounts, _ctDropped, _lLastX, _lLastY, DegreesACount(),
    paLocal != NULL ? (*paLocal)(1) : 0.0f, paLocal != NULL ? (*paLocal)(2) : 0.0f, _ctTickReads, _fTickWay, _ctLost, _ctTwice,
    aLook(1), aLook(2),
    _bKept ? "kept off" : "his own", _pShell->GetINDEX("inp_bFilterMouse"), _pShell->GetINDEX("inp_bMousePrecision"),
    (ulFlags & PSF_SHARP) ? "sharp" : "lerped between ticks", _ctSharpened);
};

}; // namespace

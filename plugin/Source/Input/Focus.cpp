/* UltraSam - Sam's window and other programs. See Focus.h. */
#include "StdH.h"
#include "Focus.h"

namespace focus {

INDEX us_bFreeMouse = TRUE;

static BOOL _bLetGo = FALSE;      // the input was turned off here
static BOOL _bBehindDone = FALSE;

BOOL InFront(void) {
  DWORD dwPid = 0;
  GetWindowThreadProcessId(GetForegroundWindow(), &dwPid);
  return dwPid == GetCurrentProcessId();
};

// Sam's main window: a visible top-level window of this thread with a title (the loading logo has gone by now)
static HWND _hwndFound = NULL;
static BOOL CALLBACK FindMain(HWND hwnd, LPARAM) {
  char achTitle[64];
  if (!IsWindowVisible(hwnd) || GetWindowTextA(hwnd, achTitle, sizeof(achTitle)) <= 0) return TRUE;
  if (strncmp(achTitle, "Serious Sam", 11) != 0) return TRUE;
  _hwndFound = hwnd;
  return FALSE;
};

static HWND MainWindow(void) {
  _hwndFound = NULL;
  EnumThreadWindows(GetCurrentThreadId(), &FindMain, 0);
  return _hwndFound;
};

void PostKey(INDEX iVirtualKey) {
  HWND hwnd = MainWindow();
  if (hwnd == NULL) return;
  PostMessageA(hwnd, WM_KEYDOWN, (WPARAM)iVirtualKey, 1);
  PostMessageA(hwnd, WM_KEYUP, (WPARAM)iVirtualKey, 0xC0000001);
};

// ---- a test's game kept off the owner's screen (2026-12-02, his ask of 01.12: "the runs re-enter the game - mine
// keeps minimizing"): Sam's client resets the whole screen's mode at each OpenGL start out of fullscreen and at its end
// (Engine's CDS_ResetMode - ChangeDisplaySettings(NULL, 0): a game of his in exclusive fullscreen minimizes on it,
// focus or none), and shows its windows activated (ShowWindow SW_SHOW, SetWindowPos without SWP_NOACTIVATE). Only a
// test's game - ULTRASAM_BEHIND set (tools/test_smoke.py launch); our plugin loads before the client's first
// ApplyVideoMode. The reset: ChangeDisplaySettingsA patched. The activations: user32's ShowWindow and SetWindowPos can't
// be patched in place (02.12: Classics Patch's "Cannot set function patch", a FatalError at each test's launch) - a CBT
// hook on the client's thread instead (it makes and shows all its windows): each of them kept from being activated,
// whoever asks (HCBT_ACTIVATE refused), the top-level ones made under the others (HCBT_CREATEWND). The loading logo
// comes before the plugins: Windows' own foreground lock keeps it off while the owner plays (a process not started by
// the one in front, no input of his); the test hides it.
typedef LONG (WINAPI *CChangeDisplaySettingsA)(DEVMODEA *, DWORD);
static CChangeDisplaySettingsA _pChangeDisplaySettingsA = NULL;
static HHOOK _hhkCbt = NULL;
static ULONG _ctResetsSkipped = 0, _ctActivationsKept = 0, _ctMadeUnder = 0;
static BOOL _bTestHooks = FALSE;

static LONG WINAPI P_ChangeDisplaySettingsA(DEVMODEA *pdm, DWORD dwFlags) {
  // (back to the registry's mode: the screen as it is - a fullscreen mode set for real still goes through)
  if (pdm == NULL) {
    _ctResetsSkipped++;
    return DISP_CHANGE_SUCCESSFUL;
  }
  return _pChangeDisplaySettingsA(pdm, dwFlags);
};

static LRESULT CALLBACK CbtHook(int iCode, WPARAM wParam, LPARAM lParam) {
  if (iCode == HCBT_ACTIVATE) {
    _ctActivationsKept++;
    return 1;   // (refused: the window shows, the one in front stays in front)
  }
  if (iCode == HCBT_CREATEWND) {
    CBT_CREATEWNDA *pcw = (CBT_CREATEWNDA *)lParam;
    if (pcw != NULL && pcw->lpcs != NULL && pcw->lpcs->hwndParent == NULL) {
      pcw->hwndInsertAfter = HWND_BOTTOM;
      _ctMadeUnder++;
    }
  }
  return CallNextHookEx(_hhkCbt, iCode, wParam, lParam);
};


BOOL Init(void) {
  const char *strBack = getenv("ULTRASAM_BEHIND");
  if (strBack == NULL || *strBack == 0) return FALSE;
  HMODULE hUser = GetModuleHandleA("user32.dll");
  if (hUser == NULL) return FALSE;
  _pChangeDisplaySettingsA = (CChangeDisplaySettingsA)GetProcAddress(hUser, "ChangeDisplaySettingsA");
  INDEX ct = 0;
  if (_pChangeDisplaySettingsA != NULL) {
    HFuncPatch h = CreatePatch(_pChangeDisplaySettingsA, &P_ChangeDisplaySettingsA, "UltraSam: ChangeDisplaySettingsA()");
    ct += h != NULL && h->IsPatched() ? 1 : 0;
  }
  _hhkCbt = SetWindowsHookExA(WH_CBT, &CbtHook, NULL, GetCurrentThreadId());
  ct += _hhkCbt != NULL ? 1 : 0;
  _bTestHooks = ct == 2;
  CPrintF("[UltraSam] window: a test's game - %d of 2 hooked (the screen's mode never reset, its windows never "
    "activated)\n", ct);
  return _bTestHooks;
};

// Once: under the other windows, the focus back to the one a test named (if it's ours - or no one's: the loading logo
// took it, gone now).
static void GoBehind(void) {
  _bBehindDone = TRUE;
  const char *strBack = getenv("ULTRASAM_BEHIND");
  if (strBack == NULL || *strBack == 0) return;
  HWND hwndMain = MainWindow();
  if (hwndMain == NULL) {
    _bBehindDone = FALSE;  // (not up yet)
    return;
  }
  SetWindowPos(hwndMain, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  HWND hwndBack = (HWND)(size_t)strtoul(strBack, NULL, 10);
  if (IsWindow(hwndBack) && (InFront() || GetForegroundWindow() == NULL)) SetForegroundWindow(hwndBack);
  US_LOG("[UltraSam] window: under the others (a test)\n");
};

void OnFrame(void) {
  if (!_bBehindDone) GoBehind();
  if (_pInput == NULL) return;
  if (!InFront() && us_bFreeMouse) {
    if (_pInput->IsInputEnabled()) {
      _pInput->DisableInput();
      _bLetGo = TRUE;
      US_LOG("[UltraSam] window: another program in front - the mouse let go\n");
    }
    return;
  }
  // (in front again - or us_bFreeMouse turned off with it let go: the client thinks it on, it won't turn it on itself)
  if (!_bLetGo) return;
  // back as the client would have it: not over the menu, console or Netricsa (it turns them off itself)
  CGameAPI *pGame = GetGameAPI();
  if (pGame->IsMenuOn() || pGame->GetConState() != 0 || pGame->GetCompState() != 0) return;
  HWND hwndMain = MainWindow();
  if (hwndMain == NULL) return;
  _pInput->EnableInput(hwndMain);
  _bLetGo = FALSE;
  US_LOG("[UltraSam] window: in front again - the mouse taken\n");
};

CTString Status(void) {
  const BOOL bInput = _pInput != NULL && _pInput->IsInputEnabled();
  return CTString(0, "window: in front %d, engine input %s%s; us_bFreeMouse %d; a test's game: %s (%u screen resets "
    "skipped, %u activations refused, %u windows made under the others)", InFront(), bInput ? "on" : "off",
    _bLetGo ? " (let go here)" : "", us_bFreeMouse, _bTestHooks ? "hooked" : "no", _ctResetsSkipped, _ctActivationsKept,
    _ctMadeUnder);
};

}; // namespace

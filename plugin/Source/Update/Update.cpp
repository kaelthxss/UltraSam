/* UltraSam - the mod updated from its own main menu. See Update.h. */
#include "StdH.h"
#include "Update.h"
#include "Release.h"
#include "SBridge.h"
#include "../Version.h"

namespace update {

INDEX us_bUpdateCheck = TRUE;

static const WCHAR *PAGE = L"https://github.com/kaelthxss/UltraSam/releases";
#define BY_HAND "github.com/kaelthxss/UltraSam"

enum { ST_NOTHING = 0, ST_OFFERED, ST_LOADING, ST_UNPACKING, ST_READY, ST_FAILED, ST_LEAVING };
static volatile LONG _iState = ST_NOTHING;
static release::Latest _latest;             // (the thread's until it is ST_OFFERED, nobody's to change after)
static release::Job _job;
static char _strWhy[200] = "";              // (why it failed: written before _iState says so)
static char _strAsked[200] = "not asked";   // (how the question went: our journal's)
static HANDLE _hThread = NULL, _hGo = NULL;
static HMODULE _hSelf = NULL;
static volatile LONG _bQuit = FALSE;
static WCHAR _strPage[256], _strExe[MAX_PATH], _strGame[MAX_PATH];
static WCHAR _astrFolder[2][MAX_PATH];      // where it's unpacked: in the mod's own folder - or, no room or no right there, in Windows' temporary one
static INDEX _iFolder = 0;
static CTimerValue _tvPressed;
static BOOL _bLeft = FALSE;                 // (the menu shut since the press: he's playing - the game isn't closed on him)
static BOOL _bTest = FALSE;                 // (the page is a test's, on this computer)

static void State(LONG i) { InterlockedExchange(&_iState, i); };

static void Failed(const char *strWhy) {
  strncpy_s(_strWhy, strWhy, _TRUNCATE);
  State(ST_FAILED);
};

// ---- the thread's

// (Press set all going, its stop cleared there - not here: one asked for since, by the game's end say, holds)
static void LoadIt(void) {
  // (the archive, what's in it, and something over)
  const unsigned __int64 ullNeed = (unsigned __int64)_latest.uSize + _latest.uUnpacked + (48u << 20);
  BOOL bFolder = FALSE, bRoom = FALSE;
  for (_iFolder = 0; _iFolder < 2; _iFolder++) {
    release::Remove(_astrFolder[_iFolder]);
    if (!release::MakeFolder(_astrFolder[_iFolder])) continue;
    bFolder = TRUE;
    ULARGE_INTEGER uli;
    uli.QuadPart = 0;
    if (GetDiskFreeSpaceExW(_astrFolder[_iFolder], &uli, NULL, NULL) && uli.QuadPart >= ullNeed) {
      bRoom = TRUE;
      break;
    }
    RemoveDirectoryW(_astrFolder[_iFolder]);
  }
  if (!bRoom) {
    char ach[200];
    sprintf_s(ach, bFolder ? "Not enough room on the disk: %lu MB needed." : "Can't write into the game's folder.",
      (ULONG)(ullNeed >> 20));
    Failed(ach);
    return;
  }
  const WCHAR *strFolder = _astrFolder[_iFolder];
  WCHAR strZip[MAX_PATH];
  _snwprintf_s(strZip, ARRAYSIZE(strZip), _TRUNCATE, L"%s\\%hs", strFolder, _latest.strFile);
  BOOL bOk = release::Load(_job, _strPage, _latest, strZip);
  if (bOk) {
    InterlockedExchange(&_job.iPercent, 0);
    State(ST_UNPACKING);
    bOk = release::Unpack(_job, strZip, strFolder);
    DeleteFileW(strZip);
  }
  if (bOk) {
    State(ST_READY);
    return;
  }
  release::Remove(strFolder);
  // (stopped: offered as before)
  if (_job.bStop) State(ST_OFFERED);
  else Failed(_job.strWhy);
};

static BOOL AskIt(void) {
  release::Latest l;
  if (!release::Ask(_job, _strPage, l)) {
    strncpy_s(_strAsked, _job.strWhy, _TRUNCATE);
    return FALSE;
  }
  const BOOL bNewer = release::Compare(l.strVersion, ULTRASAM_VERSION) > 0;
  sprintf_s(_strAsked, "%s is the newest%s", l.strVersion, bNewer ? "" : " - not newer than ours");
  if (bNewer) {
    _latest = l;
    State(ST_OFFERED);
  }
  return TRUE;
};

static DWORD WINAPI Work(LPVOID) {
  // (no frame of the game's waits on it, nor should it take from one)
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
  // (no answer: once more, a little later - a computer just woken has no network for a while)
  if (!AskIt() && !_bQuit && WaitForSingleObject(_hGo, 20000) == WAIT_TIMEOUT) AskIt();
  BOOL bCleaned = FALSE;
  while (!_bQuit) {
    const DWORD dw = WaitForSingleObject(_hGo, bCleaned ? INFINITE : 5000);
    if (_bQuit) break;
    if (dw == WAIT_TIMEOUT) {
      // (an update before this start: its setup, that started this game, has closed by now - what it lay in goes)
      for (INDEX i = 0; i < 2; i++) release::Remove(_astrFolder[i]);
      bCleaned = TRUE;
      if (_iState == ST_NOTHING) break;
      continue;
    }
    bCleaned = TRUE;
    LoadIt();
  }
  FreeLibraryAndExitThread(_hSelf, 0);
};

// ---- the game's thread

void Init(void) {
  if (!us_bUpdateCheck) return;
  wcscpy_s(_strPage, PAGE);
  // (a test's page on this very computer instead - what comes from it needs the key's signature all the same; any other word - "off" -
  // and nobody's asked: our tests start the game by the hundred)
  char ach[200];
  const DWORD ct = GetEnvironmentVariableA("ULTRASAM_RELEASES", ach, sizeof(ach));
  if (ct > 0 && ct < sizeof(ach)) {
    if (strncmp(ach, "http://127.0.0.1:", 17) != 0) return;
    _snwprintf_s(_strPage, ARRAYSIZE(_strPage), _TRUNCATE, L"%hs", ach);
    _bTest = TRUE;
  } else if (GetEnvironmentVariableA("ULTRASAM_BEHIND", NULL, 0) > 0) return;
  // the game's folder: its exe's, one up
  GetModuleFileNameW(NULL, _strExe, ARRAYSIZE(_strExe));
  wcscpy_s(_strGame, _strExe);
  for (INDEX i = 0; i < 2; i++) {
    WCHAR *pch = wcsrchr(_strGame, L'\\');
    if (pch == NULL) return;
    *pch = 0;
  }
  _snwprintf_s(_astrFolder[0], MAX_PATH, _TRUNCATE, L"%s\\Mods\\UltraSam\\Update", _strGame);
  WCHAR strTemp[MAX_PATH];
  GetTempPathW(ARRAYSIZE(strTemp), strTemp);
  _snwprintf_s(_astrFolder[1], MAX_PATH, _TRUNCATE, L"%sUltraSam_update", strTemp);
  release::Start(_job);
  _hGo = CreateEventA(NULL, FALSE, FALSE, NULL);
  // (our code stays in memory as long as its thread runs, whoever lets the plugin go)
  if (_hGo == NULL || !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCSTR)&Work, &_hSelf)) return;
  _hThread = CreateThread(NULL, 0, &Work, NULL, 0, NULL);
  if (_hThread == NULL) FreeLibrary(_hSelf);
};

void Shutdown(void) {
  if (_hThread == NULL) return;
  InterlockedExchange(&_bQuit, TRUE);
  release::Stop(_job);
  SetEvent(_hGo);
  WaitForSingleObject(_hThread, 2000);
  CloseHandle(_hThread);
  _hThread = NULL;
};

// The new version's setup started, the game closed. Its command line every version out there will use: never changed, only added to
// (installer/ultrasam_setup.py: update_args)
static void Go(void) {
  WCHAR strSetup[MAX_PATH], strIn[MAX_PATH], strLine[2048];
  _snwprintf_s(strSetup, ARRAYSIZE(strSetup), _TRUNCATE, L"%s\\%hs", _astrFolder[_iFolder], _latest.strRun);
  for (WCHAR *pch = strSetup; *pch != 0; pch++) if (*pch == L'/') *pch = L'\\';
  wcscpy_s(strIn, strSetup);
  *wcsrchr(strIn, L'\\') = 0;
  _snwprintf_s(strLine, ARRAYSIZE(strLine), _TRUNCATE, L"\"%s\" --update \"%s\" --wait %lu --start \"%s\"", strSetup, _strGame,
    GetCurrentProcessId(), _strExe);
  STARTUPINFOW si;
  memset(&si, 0, sizeof(si));
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi;
  if (!CreateProcessW(strSetup, strLine, NULL, NULL, FALSE, 0, NULL, strIn, &si, &pi)) {
    char ach[200];
    sprintf_s(ach, "Windows didn't start its setup (error %lu).", GetLastError());
    Failed(ach);
    return;
  }
  // (its window may come up in front: the game's is going)
  AllowSetForegroundWindow(pi.dwProcessId);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  State(ST_LEAVING);
  CPrintF(SB_TAG " update: the setup of %s started, the game closes\n", _latest.strVersion);
  // (Sam's own way out, without his last screen)
  _pShell->Execute("Quit();");
};

void OnFrame(BOOL bMainMenu) {
  if (_iState < ST_LOADING || _iState > ST_READY) return;
  if (!GetGameAPI()->IsMenuOn()) _bLeft = TRUE;
  if (_iState == ST_READY && bMainMenu && !_bLeft) Go();
};

void Press(void) {
  const CTimerValue tvNow = _pTimer->GetHighPrecisionTimer();
  switch (_iState) {
  case ST_OFFERED:
  case ST_FAILED:
    _tvPressed = tvNow;
    _bLeft = FALSE;
    _job.bStop = FALSE;
    _job.iPercent = 0;
    State(ST_LOADING);
    SetEvent(_hGo);
    break;
  case ST_LOADING:
  case ST_UNPACKING:
    // (not the second click of a double one)
    if ((tvNow - _tvPressed).GetSeconds() > 1.0) release::Stop(_job);
    break;
  case ST_READY:
    Go();
    break;
  }
};

BOOL Offered(void) { return _iState != ST_NOTHING; };

FLOAT Part(void) {
  return _iState == ST_LOADING || _iState == ST_UNPACKING ? Clamp(_job.iPercent / 100.0f, 0.0f, 1.0f) : -1.0f;
};

CTString Button(void) {
  switch (_iState) {
  case ST_OFFERED: return CTString("UPDATE ") + _latest.strVersion;
  case ST_LOADING: return _job.bStop ? CTString("STOPPING") : CTString(0, "LOADING %d%%", (INDEX)_job.iPercent);
  case ST_UNPACKING: return _job.bStop ? CTString("STOPPING") : CTString(0, "UNPACKING %d%%", (INDEX)_job.iPercent);
  case ST_READY: return "CLOSE AND UPDATE";
  case ST_FAILED: return "UPDATE: TRY AGAIN";
  case ST_LEAVING: return "UPDATING";
  }
  return "";
};

CTString Title(void) {
  return _iState == ST_FAILED ? CTString("NOT UPDATED") : CTString("ULTRASAM ") + _latest.strVersion;
};

CTString Text(void) {
  switch (_iState) {
  case ST_OFFERED: {
    CTString str = "";
    // (what's new, a line each)
    for (const char *pch = _latest.strNew; *pch != 0; ) {
      const char *pchEnd = strchr(pch, '\n');
      CTString strLine = pch;
      if (pchEnd != NULL) strLine.TrimRight((INDEX)(pchEnd - pch));
      str += "- " + strLine + "\n";
      if (pchEnd == NULL) break;
      pch = pchEnd + 1;
    }
    return str + CTString(0, "\nYou have " ULTRASAM_VERSION ". Press to update: %d MB to load, then the game closes, updates and starts again. "
      "Your records, checkpoints and settings stay.", (INDEX)((_latest.uSize + (1 << 19)) >> 20));
  }
  case ST_LOADING:
  case ST_UNPACKING:
    return "The game will close, update and start again by itself.\n\nYou can play meanwhile: the update will wait here.\n\nPress to stop it.";
  case ST_READY: return "All is loaded.\n\nPress to update: the game closes and starts again. Your records, checkpoints and settings stay.";
  case ST_FAILED: return CTString(_strWhy) + "\n\nPress to try again - or take the new version by hand:\n" BY_HAND;
  case ST_LEAVING: return "The setup puts the new version in and starts the game again.";
  }
  return "";
};

CTString Status(void) {
  static const char *astr[] = { "nothing to offer", "offered", "loading", "unpacking", "ready", "failed", "leaving" };
  return CTString(0, "update: %s (%s)%s%s%s", astr[_iState], _strAsked, _bTest ? ", a test's page" : "", _iState == ST_FAILED ? ": " : "",
    _iState == ST_FAILED ? _strWhy : "");
};

}; // namespace

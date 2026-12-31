/* UltraSam - our settings that aren't saved, with a line from an old save. See SavedSettings.h. */
#include "StdH.h"
#include "SavedSettings.h"
#include "SBridge.h"
#include "PixelLook.h"
#include "RawMouse.h"
#include "Blood.h"
#include "Hud.h"
#include <Engine/Base/Shell_internal.h>
#include <string.h>
#include <intrin.h>
#include <Engine/Templates/DynamicArray.cpp>

namespace savedsettings {

static INDEX _ctWatched = 0, _ctFixed = 0, _ctChanged = 0, _ctDeclared = 0;
static CTString _strChanged = "";

void Declare(const char *strDecl, void *pv) {
  _ctDeclared++;
  // (ours not saved, 4 bytes - "user FLOAT us_x;", "user INDEX us_x;": its code's value before the shell takes it)
  const BOOL bFloat = strstr(strDecl, " FLOAT ") != NULL;
  const BOOL bWatch = pv != NULL && strncmp(strDecl, "persistent", 10) != 0 && (bFloat || strstr(strDecl, " INDEX ") != NULL);
  const ULONG ulCode = bWatch ? *(const ULONG *)pv : 0;
  _pShell->DeclareSymbol(strDecl, pv);
  if (!bWatch) return;
  _ctWatched++;
  // (its name: the word before the ';')
  const char *pchEnd = strchr(strDecl, ';');
  if (pchEnd == NULL) return;
  const char *pchName = pchEnd;
  while (pchName > strDecl && pchName[-1] != ' ') pchName--;
  char strName[128] = "";
  const size_t ctName = (size_t)(pchEnd - pchName) < sizeof(strName) ? (size_t)(pchEnd - pchName) : sizeof(strName) - 1;
  strncpy(strName, pchName, ctName);
  strName[ctName] = 0;
  CShellSymbol *pss = _pShell->GetSymbol(strName, TRUE);
  if (pss == NULL || !(pss->ss_ulFlags & SSF_PERSISTENT)) return;
  // (the game's file declared it first - an old save's line: its value over the code's, saved again; ours again)
  ULONG *pul = (ULONG *)pv;
  if (*pul != ulCode) {
    const CTString strOld = bFloat ? CTString(0, "%g", *(const FLOAT *)pv) : CTString(0, "%d", *(const INDEX *)pv);
    *pul = ulCode;
    const CTString strNew = bFloat ? CTString(0, "%g", *(const FLOAT *)pv) : CTString(0, "%d", *(const INDEX *)pv);
    _strChanged += CTString(0, "%s%s %s -> %s", _ctChanged > 0 ? ", " : "", strName, strOld.str_String, strNew.str_String);
    _ctChanged++;
  }
  pss->ss_ulFlags &= ~SSF_PERSISTENT;
  _ctFixed++;
  CPrintF(SB_TAG " settings: %s had an old save's line - the code's value again, no longer saved\n", strName);
};

CTString Status(void) {
  return CTString(0, "settings: %d of ours declared; %d of ours not saved watched; %d had an old save's line - the code's"
    " again, no longer saved (%d of them other%s%s)", _ctDeclared, _ctWatched, _ctFixed, _ctChanged,
    _ctChanged > 0 ? ": " : "", _strChanged.str_String);
};

INDEX Declared(void) { return _ctDeclared; };

// --- Sam's own settings, written as the player's
typedef void (CShell::*CStoreSymbols)(const CTFileName &fnScript);
static CStoreSymbols _pStoreSymbols = NULL;

class CStoreHook : public CShell {
public:
  void P_StorePersistentSymbols(const CTFileName &fnScript);
};

void CStoreHook::P_StorePersistentSymbols(const CTFileName &fnScript) {
  // (these two take theirs again by themselves, at the next frame - if there is one)
  rawmouse::ForFile();
  hud::Shutdown();
  blood::ForFile(TRUE);
  pixellook::ForFile(TRUE);
  (this->*_pStoreSymbols)(fnScript);
  pixellook::ForFile(FALSE);
  blood::ForFile(FALSE);
};

void InitStore(void) {
  _pStoreSymbols = &CShell::StorePersistentSymbols;
  HFuncPatch hPatch = CreatePatch(_pStoreSymbols, &CStoreHook::P_StorePersistentSymbols, "UltraSam: CShell::StorePersistentSymbols()");
  if (hPatch == NULL || !hPatch->IsPatched()) {
    CPrintF(SB_TAG " settings: couldn't hook CShell::StorePersistentSymbols - Sam's own saved as ours hold them\n");
  }
};

// (the shell asks a symbol's pre-function before it sets it. The engine's parser asks for a console's line, a script's, a
// key's command: no. The menu asks from the game's exe, its own call - Classics Patch's CVarSetting::ApplyValue: yes)
static BOOL NotByConsole(void *) {
  MEMORY_BASIC_INFORMATION mbi;
  return VirtualQuery(_ReturnAddress(), &mbi, sizeof(mbi)) == 0
    || mbi.AllocationBase != (void *)GetModuleHandleA("Engine.dll");
};

INDEX CloseConsole(void) {
  INDEX ct = 0;
  CTSingleLock slShell(&_pShell->sh_csShell, TRUE);
  FOREACHINDYNAMICARRAY(_pShell->sh_assSymbols, CShellSymbol, itss) {
    CShellSymbol &ss = *itss;
    if (strncmp(ss.ss_strName, "us_", 3) != 0) continue;
    ss.ss_ulFlags &= ~SSF_USER;
    if (ss.ss_pPreFunc == NULL) ss.ss_pPreFunc = &NotByConsole;
    ct++;
  }
  return ct;
};

}; // namespace

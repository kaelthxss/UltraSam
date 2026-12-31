/* UltraSam - Sam's own saving under ULTRAKILL's rules. See Saves.h. */
#include "StdH.h"
#include "Saves.h"
#include "Checkpoints.h"
#include "SBridge.h"
#include <Engine/Base/Shell_internal.h>

namespace saves {

INDEX us_bQuickSaves = FALSE;

// (Sam's symbols guarded: the game's quick save and load, its client's save and load menus - each one's pre-function,
// called by the shell before an assignment to it goes through, ours; the one there before kept and asked too)
enum { SY_QUICKSAVE = 0, SY_QUICKLOAD, SY_MENUSAVE, SY_MENULOAD, SY_COUNT };
static const char *SYMBOLS[SY_COUNT] = { "gam_bQuickSave", "gam_bQuickLoad", "sam_bMenuSave", "sam_bMenuLoad" };
typedef BOOL (*CPreFunc)(void *);
static CShellSymbol *_apss[SY_COUNT];
static CPreFunc _apfnWas[SY_COUNT];
static ULONG _actRefused[SY_COUNT];
static ULONG _ctLevelStarts = 0;   // Sam's own of a level's start let through
static BOOL _bOurs = FALSE;        // the plugin's own quick load now
static INDEX _iCheck = 0;

BOOL UkRules(void) { return checkpoints::us_bCheckpoints && !us_bQuickSaves; };

static BOOL Was(INDEX i, void *pv) { return _apfnWas[i] == NULL || _apfnWas[i](pv); };

static BOOL Refuse(INDEX i) {
  _actRefused[i]++;
  // (ours alone: Sam asks for his own at each of his points too - the players' console would show it at each one;
  // ULTRAKILL's saves nothing and says nothing)
  US_LOG(SB_TAG " saves: %s refused - ULTRAKILL's rules, the checkpoints only (us_bQuickSaves 1: Sam's own)\n",
    SYMBOLS[i]);
  return FALSE;
};

static BOOL PreQuickSave(void *pv) {
  if (!UkRules()) return Was(SY_QUICKSAVE, pv);
  // (Sam's own of a level's start: asked as the player comes into it, before its first tick in his control)
  if (checkpoints::StartDue()) {
    _ctLevelStarts++;
    return Was(SY_QUICKSAVE, pv);
  }
  return Refuse(SY_QUICKSAVE);
};

static BOOL PreQuickLoad(void *pv) {
  if (!UkRules() || _bOurs) return Was(SY_QUICKLOAD, pv);
  return Refuse(SY_QUICKLOAD);
};

static BOOL PreMenuSave(void *pv) { return UkRules() ? Refuse(SY_MENUSAVE) : Was(SY_MENUSAVE, pv); };
static BOOL PreMenuLoad(void *pv) { return UkRules() ? Refuse(SY_MENULOAD) : Was(SY_MENULOAD, pv); };

static const CPreFunc PRE[SY_COUNT] = { &PreQuickSave, &PreQuickLoad, &PreMenuSave, &PreMenuLoad };

void SamQuickLoad(void) {
  _bOurs = TRUE;
  _pShell->Execute("gam_bQuickLoad=1;");
  _bOurs = FALSE;
};

void OnFrame(void) {
  // (about once a second: each symbol's pre-function ours - one not declared yet looked for again)
  if (_iCheck-- > 0) return;
  _iCheck = 60;
  for (INDEX i = 0; i < SY_COUNT; i++) {
    CShellSymbol *pss = _pShell->GetSymbol(SYMBOLS[i], TRUE);
    if (pss == NULL || pss->ss_pPreFunc == PRE[i]) continue;
    _apss[i] = pss;
    _apfnWas[i] = pss->ss_pPreFunc;
    pss->ss_pPreFunc = PRE[i];
  }
};

void Shutdown(void) {
  for (INDEX i = 0; i < SY_COUNT; i++) {
    if (_apss[i] != NULL && _apss[i]->ss_pPreFunc == PRE[i]) _apss[i]->ss_pPreFunc = _apfnWas[i];
    _apss[i] = NULL;
  }
};

CTString Status(void) {
  INDEX ctOn = 0;
  for (INDEX i = 0; i < SY_COUNT; i++) ctOn += _apss[i] != NULL && _apss[i]->ss_pPreFunc == PRE[i];
  return CTString(0, "saves: %s (us_bQuickSaves %d, checkpoints %d), %d of Sam's 4 guarded; refused: quick save %u, "
    "quick load %u, save menu %u, load menu %u; Sam's own of a level's start %u",
    UkRules() ? "ULTRAKILL's rules" : "Sam's own", us_bQuickSaves, checkpoints::us_bCheckpoints, ctOn,
    _actRefused[SY_QUICKSAVE], _actRefused[SY_QUICKLOAD], _actRefused[SY_MENUSAVE], _actRefused[SY_MENULOAD],
    _ctLevelStarts);
};

}; // namespace

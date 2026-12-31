/* UltraSam - a shell variable by its address, found by its name once. Sam's shell finds a name by going through all its
 * symbols - about twenty microseconds a look; a few of them every frame were a big part of ours (2026-10-22: the binds'
 * 22 a frame were 0.44 ms of every frame). Read through its address; written through the shell (its own functions on a
 * change - few writes). A symbol's value stays where it is: an engine's, a game's or ours - a C++ variable; a script's -
 * the shell's own, for as long as it's there. */
#ifndef ULTRASAM_SHELLVAR_H
#define ULTRASAM_SHELLVAR_H

#include "StdH.h"
#include <Engine/Base/Shell_internal.h>

template<class T> class ShellVar {
public:
  const char *sv_strName;
  T *sv_p;
  DWORD sv_ulLooked;   // (when it was looked for, not found: again a second on)
  BOOL sv_bLooked;

  ShellVar(const char *strName) : sv_strName(strName), sv_p(NULL), sv_ulLooked(0), sv_bLooked(FALSE) {}

  // (its value's address; NULL - not declared (yet: looked for again, at most once a second))
  T *Ptr(void) {
    if (sv_p != NULL) return sv_p;
    const DWORD ulNow = GetTickCount();
    if (sv_bLooked && ulNow - sv_ulLooked < 1000) return NULL;
    sv_bLooked = TRUE;
    sv_ulLooked = ulNow;
    CShellSymbol *pss = _pShell->GetSymbol(sv_strName, TRUE);
    if (pss != NULL) sv_p = (T *)pss->ss_pvValue;
    return sv_p;
  }
  BOOL Declared(void) { return Ptr() != NULL; }
  T Get(const T &tElse) {
    T *p = Ptr();
    return p != NULL ? *p : tElse;
  }
};

#endif

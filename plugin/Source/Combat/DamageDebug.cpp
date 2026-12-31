/* UltraSam - the damage on the screen. See DamageDebug.h. */
#include "StdH.h"
#include "Bosses.h"
#include "DamageDebug.h"
#include "UsWeapons.h"
#include "GameTime.h"
#include <vector>

namespace dmgdebug {

INDEX us_bDamageDebug = US_DEV_ON;   // (the players' build: off - D-050)

static const FLOAT SHOWN = 4.0f, FADE = 1.0f;   // s shown, then fading
static const FLOAT SERIES = 1.5f;               // s from the last hit on him: still one series
static const INDEX KEPT = 6;

struct Hit { CTString str; FLOAT tm; COLOR col; };
static std::vector<Hit> _ah;
// the series now: its enemy, its sum (ULTRAKILL's), its hits, its last hit's time
static ULONG _ulSeries = 0;
static FLOAT _fSeriesUk = 0.0f, _tmSeries = -100.0f;
static INDEX _ctSeries = 0;

static DOUBLE Now(void) { return gametime::Drawn(); };

void OnHit(CEntity *penE, FLOAT fDamage, FLOAT fBefore, FLOAT fAfter, BOOL bKilled) {
  if (!us_bDamageDebug || penE == NULL) return;
  const FLOAT fScale = bosses::Scale(penE);
  const FLOAT fUk = fDamage / fScale;
  const FLOAT tm = _pTimer->CurrentTick();
  Hit h;
  // (the dry damage only, in ULTRAKILL's numbers - to set against it; not whether he lived: the owner, 2026-10-21)
  h.str.PrintF("%.2f", fUk);
  h.tm = tm;
  h.col = 0xFFFFFFFF;
  _ah.insert(_ah.begin(), h);
  if ((INDEX)_ah.size() > KEPT) _ah.resize(KEPT);
  // (its series: him again within 1.5 s - added to it; else a new one)
  if (penE->en_ulID != _ulSeries || tm - _tmSeries > SERIES) {
    _ulSeries = penE->en_ulID;
    _fSeriesUk = 0.0f;
    _ctSeries = 0;
  }
  _fSeriesUk += fUk;
  _ctSeries++;
  _tmSeries = tm;
};

INDEX Lines(Line *al, INDEX ctMax) {
  if (!us_bDamageDebug || ctMax <= 0) return 0;
  const DOUBLE tm = Now();
  INDEX ct = 0;
  // (the series first, while it's on or just over - two hits or more)
  if (_ctSeries >= 2 && tm - _tmSeries < SHOWN + FADE) {
    al[ct].str.PrintF("COMBO %.2f  (%d hits)", _fSeriesUk, _ctSeries);
    al[ct].fAlpha = Clamp((FLOAT)(1.0 - (tm - _tmSeries - SHOWN) / FADE), 0.0f, 1.0f);
    al[ct].col = 0xFFD040FF;
    ct++;
  }
  for (size_t i = 0; i < _ah.size() && ct < ctMax; i++) {
    const FLOAT fA = Clamp((FLOAT)(1.0 - (tm - _ah[i].tm - SHOWN) / FADE), 0.0f, 1.0f);
    if (fA <= 0.0f) continue;
    al[ct].str = _ah[i].str;
    al[ct].fAlpha = fA;
    al[ct].col = _ah[i].col;
    ct++;
  }
  return ct;
};

void Reset(void) {
  _ah.clear();
  _ulSeries = 0;
  _ctSeries = 0;
  _tmSeries = -100.0f;
};

}; // namespace

/* UltraSam - the level's end window as ULTRAKILL's FinalRank. See EndWindow.h; the layout's numbers are its HUD
 * prefab's (FinishCanvas/Panel: its RectTransforms, canvas units; read from the player's copy, 2026-10-27). */
#include "StdH.h"
#include "EndWindow.h"
#include "Hud.h"
#include "Feel.h"
#include "SBridge.h"
#include "ShellVar.h"
#include <math.h>

namespace endwindow {

INDEX us_iTestFire = 0;

// (its code's numbers, D-024: FinalRank)
static const FLOAT GAP = 0.25f;             // s between two steps (its timeBetween)
static const FLOAT GAP_SKIP = 0.01f;        // ...once fire skips it
static const FLOAT COUNT_TIME = 20.0f;      // the time counted up: 20 s a second, + 1.5 x what's left
static const FLOAT COUNT_TIME_LEFT = 1.5f;
static const FLOAT COUNT_KILLS = 45.0f;     // kills a second
static const FLOAT COUNT_STYLE = 4500.0f;   // style points a second
static const FLOAT FLASH_FADE = 1.0f;       // a rank's box: its flash's alpha down a second
static const FLOAT FLASH_FADE_TOTAL = 0.5f; // the total's
static const FLOAT BOB = 0.15f;             // HUD units its canvas sinks and comes back up, 0.01 a second
static const FLOAT BOB_SPEED = 0.01f;

// (its panels: black, 0.627; the secrets' squares 0.392, lit white; its labels grey 0.5)
static const COLOR PANEL = 0x000000A0, SQUARE = 0x00000064, LABEL = 0x808080FF, WHITE = 0xFFFFFFFF;
static const COLOR GOLD = 0xFFAF00FF;   // the P's box (1, 0.686, 0)
static const COLOR RED = 0xFF0000FF, ORANGE = 0xFF8000FF, CHEATS = 0x44FF45FF;   // its extra lines' (TextMeshPro's orange)
static const COLOR RANK_COLOUR[5] = { 0x0094FFFF, 0x4CFF00FF, 0xFFD800FF, 0xFF6A00FF, 0xFF0000FF };
static const char *const RANK_LETTER[6] = { "D", "C", "B", "A", "S", "P" };

// The steps, in its toAppear's order (its challenge and leaderboard left out)
enum Step { ST_TITLE, ST_NAME, ST_DIFFICULTY,
  ST_TIME, ST_TIMEVALUE, ST_TIMEBOX, ST_TIMERANK,
  ST_KILLS, ST_KILLSVALUE, ST_KILLSBOX, ST_KILLSRANK,
  ST_STYLE, ST_STYLEVALUE, ST_STYLEBOX, ST_STYLERANK,
  ST_EXTRA, ST_EXTRATEXT, ST_TOTALBOX, ST_TOTAL,
  ST_SECRETS, ST_SECRETSBOX, ST_SECRETSVALUE, ST_COUNT };

// A panel on the canvas (from its bottom left, up is up) and its pivot - what it opens about
struct Box { FLOAT x0, y0, x1, y1, px, py; };
static const Box TITLE = { 0, 700, 880, 800, 440, 800 };
static const Box ROW[3] = { { 0, 600, 480, 680, 0, 680 }, { 0, 500, 480, 580, 0, 580 }, { 0, 400, 480, 480, 0, 480 } };
static const Box RANKBOX[3] = { { 500, 600, 580, 680, 500, 680 }, { 500, 500, 580, 580, 500, 580 },
  { 500, 400, 580, 480, 500, 480 } };
static const Box EXTRA = { 0, 200, 480, 380, 0, 200 };
static const Box TOTALBOX = { 600, 400, 880, 680, 880, 540 };
static const Box SECRETS = { 0, 100, 480, 180, 0, 100 };
static const Box SECRETSBOX = { 0, 0, 480, 80, 0, 0 };
static const char *const ROW_LABEL[3] = { "TIME:", "KILLS:", "STYLE:" };

static BOOL _bUp = FALSE;
static Result _r;
static INDEX _iStep = 0;            // the next to appear
static DOUBLE _tWin = 0.0;          // s it has been seen (not under the menu)
static DOUBLE _tNext = 0.0;         // ...the next step appears at
static CTimerValue _tvLast;         // the real moment of the last frame (its spans only: the timer's own seconds count
                                    // from the PC's start, and in Sam's 24-bit FPU a number that big goes in 1/16 s
                                    // steps - TimeStop.cpp)
static DOUBLE _atShown[ST_COUNT];   // ...each appeared at (-1: not yet; -100: at once - skipped)
static BOOL _bSkipping = FALSE, _bComplete = FALSE, _bWantsNext = FALSE;
static BOOL _bFireWas = TRUE;       // (fire held as it came up: a new press is needed)
static INDEX _iCounting = -1;       // the row being counted up (0 time, 1 kills, 2 style; -1 none)
static INDEX _iSecretsCounting = -1;   // lit so far while they're being lit (-1 not now)
static FLOAT _afShown[3];           // each row's number as shown
static INDEX _ctLit = 0;            // secrets' squares lit
static FLOAT _afFlash[4];           // the rank boxes' flashes (alpha), the total's last
static ULONG _ctOpened = 0, _ctSkipped = 0, _ctNexts = 0;

static ShellVar<INDEX> _svFire("ctl_bFire");

void Open(const Result &r) {
  _r = r;
  _bUp = TRUE;
  _iStep = 0;
  _tWin = 0.0;
  _tNext = 0.0;
  _tvLast = _pTimer->GetHighPrecisionTimer();
  for (INDEX i = 0; i < ST_COUNT; i++) _atShown[i] = -1.0;
  _bSkipping = _bComplete = _bWantsNext = FALSE;
  _bFireWas = TRUE;
  _iCounting = _iSecretsCounting = -1;
  for (INDEX i = 0; i < 3; i++) _afShown[i] = 0.0f;
  _ctLit = 0;
  for (INDEX i = 0; i < 4; i++) _afFlash[i] = 0.0f;
  _ctOpened++;
  US_LOG(SB_TAG " end window: %s (%s) - time %.3f %s, kills %d %s, style %d %s, total %s; restarts %d, %s%s, secrets %d "
    "of %d\n", r.strTitle.str_String, r.strDifficulty.str_String, r.tmTime, RANK_LETTER[Clamp(r.iTimeRank, 0L, 4L)],
    r.ctKills, RANK_LETTER[Clamp(r.iKillsRank, 0L, 4L)], r.ctStyle, RANK_LETTER[Clamp(r.iStyleRank, 0L, 4L)],
    RANK_LETTER[Clamp(r.iTotal, 0L, 5L)], r.ctRestarts, r.bNoDamage ? "no damage" : "hurt", r.bCheats ? ", cheats" : "",
    r.ctSecrets, r.ctSecretsAll);
};

void Close(void) {
  _bUp = FALSE;
  _bWantsNext = FALSE;
  feel::Loop(feel::SND_ENDCOUNT, FALSE);
};

BOOL Up(void) { return _bUp; };

BOOL WantsNext(void) { return _bUp && _bWantsNext; };

static FLOAT Gap(void) { return _bSkipping ? GAP_SKIP : GAP; };

static INDEX Saved(INDEX iRow) {
  return iRow == 0 ? 0 : iRow == 1 ? _r.ctKills : _r.ctStyle;
};

// A row's count done: its number whole, its clicking stopped, the next step 2 gaps on
static void CountDone(INDEX iRow) {
  _afShown[iRow] = iRow == 0 ? _r.tmTime : (FLOAT)Saved(iRow);
  _iCounting = -1;
  _tNext = _tWin + 2.0f * Gap();
  feel::Loop(feel::SND_ENDCOUNT, FALSE);
};

// A step's own sound as it comes up (its part's AudioSource, played on awake); skipped, its numbers' clicking and its
// ranks' letters are silent (its code sets them not to play), its panels and its total sound still
static void Sound(INDEX i) {
  switch (i) {
  case ST_TITLE: case ST_TIME: case ST_TIMEBOX: case ST_KILLS: case ST_KILLSBOX: case ST_STYLE: case ST_STYLEBOX:
  case ST_EXTRA: case ST_TOTALBOX: case ST_SECRETS: case ST_SECRETSBOX:
    feel::Play(feel::SND_ENDPANEL);
    break;
  case ST_NAME: case ST_DIFFICULTY:
    feel::Play(feel::SND_ENDTEXT);
    break;
  case ST_TIMEVALUE: case ST_KILLSVALUE: case ST_STYLEVALUE:
    if (!_bSkipping) feel::Loop(feel::SND_ENDCOUNT, TRUE);
    break;
  case ST_TIMERANK: case ST_KILLSRANK: case ST_STYLERANK:
    if (!_bSkipping) feel::Play(feel::SND_ENDRANK);
    break;
  case ST_TOTAL:
    feel::Play(feel::SND_ENDTOTAL);
    feel::Play(feel::SND_ENDTOTALBREAK);
    break;
  }
};

// The next step appears: when the one after it comes
static void Appear(void) {
  const INDEX i = _iStep++;
  _atShown[i] = _bSkipping ? -100.0 : _tWin;
  _tNext = _tWin + Gap();
  Sound(i);
  switch (i) {
  case ST_TIMEVALUE: case ST_KILLSVALUE: case ST_STYLEVALUE: {
    const INDEX iRow = (i - ST_TIMEVALUE) / 4;
    _iCounting = iRow;
    _tNext = 1e30;   // (once counted)
    if (_bSkipping) CountDone(iRow);
    break; }
  case ST_TIMERANK: case ST_KILLSRANK: case ST_STYLERANK:
    _afFlash[(i - ST_TIMERANK) / 4] = 1.0f;
    _tNext = _tWin + 2.0f * Gap();
    break;
  case ST_TOTAL:
    _afFlash[3] = 1.0f;
    _tNext = _tWin + 4.0f * Gap();
    break;
  case ST_SECRETSVALUE:
    // (its found ones lit one a gap, then a gap on; none found - a gap on)
    _iSecretsCounting = 0;
    _tNext = _tWin + Gap();
    break;
  }
};

static void Skip(void) {
  if (_bSkipping) return;
  _bSkipping = TRUE;
  _ctSkipped++;
  // (what's counting: done now; the next step a short gap on)
  if (_iCounting >= 0) CountDone(_iCounting);
  _tNext = Min(_tNext, _tWin + (DOUBLE)GAP_SKIP);
};

static void Step(FLOAT dt) {
  // the row being counted up
  if (_iCounting >= 0) {
    const INDEX iRow = _iCounting;
    if (iRow == 0) {
      const FLOAT fLeft = _r.tmTime - _afShown[0];
      _afShown[0] += dt * COUNT_TIME + dt * fLeft * COUNT_TIME_LEFT;
      if (_afShown[0] >= _r.tmTime) CountDone(0);
    } else {
      _afShown[iRow] += dt * (iRow == 1 ? COUNT_KILLS : COUNT_STYLE);
      if (_afShown[iRow] >= (FLOAT)Saved(iRow)) CountDone(iRow);
    }
  }
  // the flashes fading
  for (INDEX i = 0; i < 4; i++) _afFlash[i] = Max(_afFlash[i] - dt * (i == 3 ? FLASH_FADE_TOTAL : FLASH_FADE), 0.0f);
  // the steps due
  while (!_bComplete && _iCounting < 0 && _tWin >= _tNext) {
    // (the secrets being lit: one more, or done)
    if (_iSecretsCounting >= 0) {
      if (_ctLit < Min(_r.ctSecrets, _r.ctSecretsAll)) {
        _ctLit++;
        feel::Play(feel::SND_ENDSECRET);
        _tNext = _tWin + Gap();
        continue;
      }
      _iSecretsCounting = -1;
      _tNext = _tWin + Gap();
      continue;
    }
    if (_iStep >= ST_COUNT) {
      _bComplete = TRUE;
      break;
    }
    Appear();
  }
};

void OnFrame(void) {
  if (!_bUp) return;
  const CTimerValue tvNow = _pTimer->GetHighPrecisionTimer();
  const FLOAT dt = (FLOAT)Clamp(CTimerValue(tvNow - _tvLast).GetSeconds(), 0.0, 0.1);
  _tvLast = tvNow;
  // (under the menu or the console: its time stands, fire not read)
  if (GetGameAPI()->IsMenuOn() || GetGameAPI()->GetConState() != 0) return;
  _tWin += dt;
  // fire: a new press (its own key, Sam's control) - the rest at once, or once it's all there, the next level
  BOOL bPress = FALSE;
  const BOOL bFire = _svFire.Get(0) != 0;
  if (bFire && !_bFireWas) bPress = TRUE;
  _bFireWas = bFire;
  if (us_iTestFire > 0) {
    us_iTestFire--;
    bPress = TRUE;
  }
  if (bPress) {
    if (_bComplete) {
      _bWantsNext = TRUE;
      _ctNexts++;
    } else {
      Skip();
    }
  }
  Step(dt);
};

// ---- drawn
// (a panel opening - its HudOpenEffect, as the HUD's: from 0.05 across to 1, then up, each way's gap u easing as
// (u0 + 0.1) e^(-30 t) - 0.1 till it's none; skipped - open at once)
static void OpenScale(DOUBLE tShown, FLOAT &fX, FLOAT &fY) {
  fX = fY = 1.0f;
  if (tShown < -50.0) return;
  const FLOAT t = (FLOAT)(_tWin - tShown);
  const FLOAT u0 = 1.0f - 0.05f, tWay = logf((u0 + 0.1f) / 0.1f) / 30.0f;
  if (t >= 2.0f * tWay) return;
  if (t < tWay) {
    fX = 1.0f - ((u0 + 0.1f) * expf(-30.0f * t) - 0.1f);
    fY = 0.05f;
  } else {
    fY = 1.0f - ((u0 + 0.1f) * expf(-30.0f * (t - tWay)) - 0.1f);
  }
};

static BOOL Shown(INDEX iStep) { return _atShown[iStep] > -1.0 || _atShown[iStep] < -50.0; };

// (a panel's frame: drawn scaled about its pivot as it opens; FALSE - not there yet)
static BOOL PanelFrame(INDEX iStep, const Box &b) {
  if (!Shown(iStep)) return FALSE;
  FLOAT fX, fY;
  OpenScale(_atShown[iStep], fX, fY);
  hud::FScale(b.px, b.py, fX, fY);
  hud::FPanel(b.x0, b.y0, b.x1, b.y1, PANEL);
  return TRUE;
};

static CTString Clock(FLOAT tm) {
  const INDEX iMin = (INDEX)(tm / 60.0f);
  return CTString(0, "%d:%06.3f", iMin, tm - iMin * 60.0f);
};

// a line of coloured pieces from its left
struct Piece { const char *str; COLOR col; };
static void Pieces(const Piece *ap, INDEX ct, FLOAT x, FLOAT yBase, FLOAT fSize) {
  for (INDEX i = 0; i < ct; i++) {
    hud::FText(ap[i].str, x, yBase, fSize, 0, ap[i].col, TRUE);
    x += hud::FTextWidth(ap[i].str, fSize);
  }
};

void Draw(void) {
  if (!_bUp) return;
  // its canvas's bob: down 0.15 and back up, 0.01 a second
  const FLOAT fPhase = fmodf((FLOAT)_tWin * BOB_SPEED, 2.0f * BOB);
  hud::FDrop(fPhase < BOB ? fPhase : 2.0f * BOB - fPhase);
  // the title: the level's name (as big as fits, at most 48) and the difficulty under it
  if (PanelFrame(ST_TITLE, TITLE)) {
    if (Shown(ST_NAME)) {
      const FLOAT fW = hud::FTextWidth(_r.strTitle, 48.0f);
      const FLOAT fSize = fW > 840.0f ? 48.0f * 840.0f / fW : 48.0f;
      hud::FText(_r.strTitle, 440.0f, 750.0f, fSize, 1, WHITE);
    }
    if (Shown(ST_DIFFICULTY)) hud::FText(_r.strDifficulty, 440.0f, 705.0f, 36.0f, 1, WHITE);
  }
  // the three rows: the label, the number counted up; the rank's box, its letter, its flash
  const INDEX aiRank[3] = { _r.iTimeRank, _r.iKillsRank, _r.iStyleRank };
  for (INDEX iRow = 0; iRow < 3; iRow++) {
    const INDEX s0 = ST_TIME + iRow * 4;
    const Box &b = ROW[iRow];
    const FLOAT y = (b.y0 + b.y1) * 0.5f;
    if (PanelFrame(s0, b)) {
      hud::FText(ROW_LABEL[iRow], b.x0 + 32.0f, y, 32.0f, 0, LABEL);
      if (Shown(s0 + 1)) {
        const CTString str = iRow == 0 ? Clock(Min(_afShown[0], _r.tmTime)) :
          CTString(0, "%d", (INDEX)Min(_afShown[iRow], (FLOAT)Saved(iRow)));
        hud::FText(str, b.x1 - 32.0f, y, 32.0f, 2, WHITE);
      }
    }
    const Box &bb = RANKBOX[iRow];
    if (PanelFrame(s0 + 2, bb)) {
      if (Shown(s0 + 3)) {
        const INDEX iRank = Clamp(aiRank[iRow], 0L, 4L);
        hud::FText(RANK_LETTER[iRank], (bb.x0 + bb.x1) * 0.5f, (bb.y0 + bb.y1) * 0.5f, 62.0f, 1, RANK_COLOUR[iRank]);
      }
      if (_afFlash[iRow] > 0.0f) hud::FPanel(bb.x0, bb.y0, bb.x1, bb.y1, 0xFFFFFF00 | (UBYTE)(_afFlash[iRow] * 255.0f));
    }
  }
  // the extra lines: restarts, no damage, cheats (its order: cheats, restarts, no damage)
  if (PanelFrame(ST_EXTRA, EXTRA) && Shown(ST_EXTRATEXT)) {
    FLOAT fAscent, fLine;
    hud::FLines(32.0f, fAscent, fLine);
    FLOAT yBase = EXTRA.y1 - 32.0f - fAscent;
    const FLOAT x = EXTRA.x0 + 32.0f;
    if (_r.bCheats) {
      const Piece ap[2] = { { "- ", WHITE }, { "CHEATS USED", CHEATS } };
      Pieces(ap, 2, x, yBase, 32.0f);
      yBase -= fLine;
    }
    if (_r.ctRestarts == 0) {
      const Piece ap[1] = { { "+ NO RESTARTS", WHITE } };
      Pieces(ap, 1, x, yBase, 32.0f);
    } else {
      const CTString strN(0, "%d", _r.ctRestarts);
      const Piece ap[3] = { { "- ", WHITE }, { strN.str_String, RED }, { " RESTARTS", WHITE } };
      Pieces(ap, 3, x, yBase, 32.0f);
    }
    yBase -= fLine;
    if (_r.bNoDamage) {
      const Piece ap[2] = { { "+ ", WHITE }, { "NO DAMAGE", ORANGE } };
      Pieces(ap, 2, x, yBase, 32.0f);
    }
  }
  // the total rank: its letter big (P white on gold)
  if (Shown(ST_TOTALBOX)) {
    const INDEX iTotal = Clamp(_r.iTotal, 0L, 5L);
    const BOOL bP = iTotal == 5 && Shown(ST_TOTAL);
    FLOAT fX, fY;
    OpenScale(_atShown[ST_TOTALBOX], fX, fY);
    hud::FScale(TOTALBOX.px, TOTALBOX.py, fX, fY);
    hud::FPanel(TOTALBOX.x0, TOTALBOX.y0, TOTALBOX.x1, TOTALBOX.y1, bP ? GOLD : PANEL);
    if (Shown(ST_TOTAL)) {
      hud::FText(RANK_LETTER[iTotal], (TOTALBOX.x0 + TOTALBOX.x1) * 0.5f, (TOTALBOX.y0 + TOTALBOX.y1) * 0.5f, 288.0f, 1,
        iTotal == 5 ? WHITE : RANK_COLOUR[iTotal]);
    }
    if (_afFlash[3] > 0.0f) {
      hud::FPanel(TOTALBOX.x0, TOTALBOX.y0, TOTALBOX.x1, TOTALBOX.y1, 0xFFFFFF00 | (UBYTE)(_afFlash[3] * 255.0f));
    }
  }
  // the secrets: found of all, a square each (ULTRAKILL's five 80 wide, 100 apart; more - narrower)
  if (PanelFrame(ST_SECRETS, SECRETS)) {
    const FLOAT y = (SECRETS.y0 + SECRETS.y1) * 0.5f;
    hud::FText("SECRETS:", SECRETS.x0 + 32.0f, y, 32.0f, 0, LABEL);
    const CTString str(0, "%d / %d", Shown(ST_SECRETSVALUE) ? _ctLit : 0, _r.ctSecretsAll);
    hud::FText(str, SECRETS.x1 - 32.0f, y, 32.0f, 2, WHITE);
  }
  if (Shown(ST_SECRETSBOX) && _r.ctSecretsAll > 0) {
    FLOAT fX, fY;
    OpenScale(_atShown[ST_SECRETSBOX], fX, fY);
    hud::FScale(SECRETSBOX.px, SECRETSBOX.py, fX, fY);
    const INDEX ct = _r.ctSecretsAll;
    const FLOAT fPitch = Min(100.0f, 500.0f / ct), fSide = Min(80.0f, fPitch * 0.8f);
    for (INDEX i = 0; i < ct; i++) {
      const FLOAT x0 = SECRETSBOX.x0 + i * fPitch;
      hud::FPanel(x0, SECRETSBOX.y0, x0 + fSide, SECRETSBOX.y0 + fSide, i < _ctLit ? WHITE : SQUARE);
    }
  }
  hud::FScale(0.0f, 0.0f, 1.0f, 1.0f);
};

CTString Status(void) {
  return CTString(0, "end window %s: step %d of %d, %.2f s, %s%s%s, lit %d; opened %u, skipped %u, went on %u; game tick "
    "%.2f", _bUp ? "UP" : "down", _iStep, (INDEX)ST_COUNT, (FLOAT)_tWin, _bComplete ? "complete" : "coming",
    _bSkipping ? ", skipping" : "", _bWantsNext ? ", fire: next level" : "", _ctLit, _ctOpened, _ctSkipped, _ctNexts,
    _pTimer->CurrentTick());
};

}; // namespace

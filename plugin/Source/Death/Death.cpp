/* UltraSam - ULTRAKILL's death screen. See Death.h. */
#include "StdH.h"
#include "RealTime.h"
#include "Death.h"
#include "Feel.h"
#include "Keys.h"
#include "SBridge.h"
#include "Checkpoints.h"
#include "Saves.h"

#include <stdio.h>
#include <string>
#include <vector>

namespace death {

INDEX us_bDeathScreen = TRUE;
FLOAT us_fDiagLineTime = 0.05f;
FLOAT us_fDiagHold = 0.6f;
FLOAT us_fFlashTime = 0.15f;
FLOAT us_fLaughCycle = 1.0f;
INDEX us_iLaughs = 3;

enum Phase { PH_OFF, PH_DIAG, PH_BLACK };
static Phase _ph = PH_OFF;
static DOUBLE _tStart = 0.0, _tBlack = 0.0;
static INDEX _ctSounded = 0;       // diagnostic lines whose sound has played
static INDEX _ctLaughed = 0;       // the skull's laughs so far
static BOOL _bRestarting = FALSE;
static DOUBLE _tRestart = 0.0;
static ULONG _ctDeaths = 0, _ctRestarts = 0;
static BOOL _bWantRestart = FALSE; // tests (us_DeathRestart)
static BOOL _bWasAlive = FALSE;    // seen alive since the last start (a loaded player is at 0 for a moment)
static CTString _strWorld;         // the world he died in (a restart from its start, if no quick save loads)

// the text (ULTRAKILL's, from the player's copy)
static BOOL _bLoaded = FALSE, _bHaveData = FALSE;
static std::vector<std::string> _astrDiag;
static std::vector<BOOL> _abOrange;
static CTString _strTitle, _strRestart;

// the images
struct Image {
  const char *strFile;
  CTextureData *ptd;
  CTextureObject to;
  BOOL bTried;
};
static Image _aimg[4] = {
  { "Mods\\UltraSam\\Textures\\Death\\crtbg.tga", NULL },
  { "Mods\\UltraSam\\Textures\\Death\\SkullFrameDoubleA.tga", NULL },
  { "Mods\\UltraSam\\Textures\\Death\\SkullFrameDoubleB.tga", NULL },
  { "Mods\\UltraSam\\Textures\\Death\\ISeeYou.tga", NULL },
};
enum { IMG_BG, IMG_SKULL_A, IMG_SKULL_B, IMG_ISEEYOU };

static DOUBLE Now(void) { return realtime::Now(); };

static void LoadData(void) {
  if (_bLoaded) return;
  _bLoaded = TRUE;
  const CTString strFile = _fnmApplicationPath + "Mods\\UltraSam\\Text\\death.txt";
  FILE *f = fopen(strFile.str_String, "r");
  if (f == NULL) {
    CPrintF(SB_TAG " death screen: no %s (tools/extract_ultrakill_ui.py) - Sam's own death\n", strFile.str_String);
    return;
  }
  char str[512];
  BOOL bBlack = FALSE;
  std::vector<std::string> astrBlack;
  while (fgets(str, sizeof(str), f) != NULL) {
    std::string s(str);
    while (!s.empty() && (s[s.size() - 1] == '\n' || s[s.size() - 1] == '\r')) s.erase(s.size() - 1);
    if (s == "---") {
      bBlack = TRUE;
      continue;
    }
    if (bBlack) {
      astrBlack.push_back(s);
    } else {
      // ("O|" orange, "R|" the text's red - a line may start with "!" itself)
      const BOOL bOrange = s.compare(0, 2, "O|") == 0;
      _astrDiag.push_back(s.size() >= 2 && s[1] == '|' ? s.substr(2) : s);
      _abOrange.push_back(bOrange);
    }
  }
  fclose(f);
  // the black screen's first and last lines (the blank ones between them leave the skull its place)
  if (!astrBlack.empty()) {
    _strTitle = astrBlack.front().c_str();
    _strRestart = astrBlack.back().c_str();
  }
  _bHaveData = !_astrDiag.empty() && _strTitle != "";
  US_LOG(SB_TAG " death screen: %d diagnostic lines\n", (INDEX)_astrDiag.size());
};

static CTextureObject *Tex(INDEX i) {
  Image &img = _aimg[i];
  if (!img.bTried) {
    img.bTried = TRUE;
    // the engine's own texture file made from the TGA once, then loaded as any of Sam's (one made in memory and handed
    // over came out a plain white square)
    CTString strTex = img.strFile;
    strTex.TrimRight(strTex.Length() - 4);
    const CTFileName fnmTex = strTex + ".tex";
    try {
      if (!FileExists(fnmTex)) {
        CImageInfo ii;
        ii.LoadAnyGfxFormat_t(CTString(img.strFile));
        CTextureData td;
        td.Create_t(&ii, ii.ii_Width, 16, TRUE);
        td.Save_t(fnmTex);
        ii.Clear();
      }
      img.to.SetData_t(fnmTex);
      img.ptd = (CTextureData *)img.to.GetData();
    } catch (char *strError) {
      CPrintF(SB_TAG " death screen: %s: %s\n", fnmTex.str_String, strError);
      img.ptd = NULL;
    }
  }
  return img.ptd != NULL ? &img.to : NULL;
};

static void Stop(void) {
  feel::Loop(feel::SND_DEATHBUZZ, FALSE);
  _ph = PH_OFF;
  _bRestarting = FALSE;
  _bWantRestart = FALSE;
};

void OnStep(CEntity *pen, BOOL bOn) {
  if (pen == NULL) return;
  const BOOL bDead = ((CLiveEntity *)pen)->en_fHealth <= 0.0f;
  if (!bDead) {
    if (_ph != PH_OFF) Stop();
    _bWasAlive = TRUE;
    return;
  }
  // (a death: from alive - not a player only now coming into a loaded world)
  if (_ph != PH_OFF || !bOn || !us_bDeathScreen || !_bWasAlive) return;
  _bWasAlive = FALSE;
  LoadData();
  if (!_bHaveData) return;
  _ph = PH_DIAG;
  _tStart = Now();
  _ctSounded = 0;
  _ctDeaths++;
  _strWorld = pen->GetWorld()->wo_fnmFileName;
};

BOOL Showing(void) { return _ph != PH_OFF; };

void Restart(void) { _bWantRestart = TRUE; };

static void DoRestart(void) {
  _bRestarting = TRUE;
  _tRestart = Now();
  _ctRestarts++;
  feel::Loop(feel::SND_DEATHBUZZ, FALSE);
  // the last checkpoint's special save (D-018: the level's start if none reached); none - Sam's quick load (his
  // autosave at the level's start, or his last quicksave - ours: let through under ULTRAKILL's rules, Saves.h)
  if (!checkpoints::Restart()) saves::SamQuickLoad();
};

// the text's size: a font height in pixels for Sam's console font
static void TextSize(CDrawPort *pdp, FLOAT fPixHeight) {
  pdp->SetFont(_pfdConsoleFont);
  pdp->SetTextAspect(1.0f);
  pdp->SetTextScaling(fPixHeight / (FLOAT)Max(_pfdConsoleFont->GetHeight(), (PIX)1));
};

static void DrawDiag(CDrawPort *pdp, FLOAT t, FLOAT s) {
  const INDEX ct = (INDEX)_astrDiag.size();
  // a line each us_fDiagLineTime, from the first at once
  const INDEX ctShown = Min(ct, (INDEX)(t / Max(us_fDiagLineTime, 0.001f)) + 1);
  for (; _ctSounded < ctShown; _ctSounded++) feel::Play(_abOrange[_ctSounded] ? feel::SND_DIAGWARNING : feel::SND_DIAGERROR);
  // the view going dark under it [check: how dark, how fast]
  const FLOAT fDark = Clamp(t / Max(ct * us_fDiagLineTime, 0.1f), 0.0f, 1.0f) * 0.85f;
  pdp->Fill(C_BLACK | (UBYTE)(fDark * 255.0f));
  // TMP 16, bold, top-left with 50 px margins on a 1280 x 720 canvas; red, WARNING lines orange
  TextSize(pdp, 16.0f * s);
  const FLOAT fLine = 20.0f * s;
  for (INDEX i = 0; i < ctShown; i++) {
    const COLOR col = _abOrange[i] ? 0xFFA500FF : 0xFF0000FF;
    pdp->PutText(_astrDiag[i].c_str(), (PIX)(50.0f * s), (PIX)(50.0f * s + i * fLine), col);
  }
};

static void DrawBlack(CDrawPort *pdp, FLOAT tb, FLOAT s) {
  const PIX pixW = pdp->GetWidth(), pixH = pdp->GetHeight();
  // the CRT background, tinted 0.05 (its saved colour)
  CTextureObject *ptoBg = Tex(IMG_BG);
  pdp->Fill(0x0D0D0DFF);
  if (ptoBg != NULL) pdp->PutTexture(ptoBg, PIXaabbox2D(PIX2D(0, 0), PIX2D(pixW, pixH)), 0x0D0D0DFF);
  // the skull: the middle half of the height, as wide (1280 - 920 at 720); its two frames turning while it laughs
  const PIX pixSkull = (PIX)(360.0f * s);
  // its laugh: the mouth open the first half of each us_fLaughCycle, 8bitAhh as it opens, us_iLaughs times once the
  // screen is off (the owner: ULTRAKILL's is slower than a flicker, with its sound - the skull's source plays on its
  // animation, not on its own) [check: how many]
  const FLOAT tl = tb - us_fFlashTime;
  const FLOAT fCycle = Max(us_fLaughCycle, 0.05f);
  const INDEX iLaugh = tl >= 0.0f ? (INDEX)(tl / fCycle) : -1;
  const BOOL bB = iLaugh >= 0 && iLaugh < us_iLaughs && (tl - iLaugh * fCycle) < fCycle * 0.5f;
  if (iLaugh >= 0 && iLaugh < us_iLaughs && iLaugh >= _ctLaughed) {
    _ctLaughed = iLaugh + 1;
    feel::Play(feel::SND_LAUGH);
  }
  CTextureObject *ptoSkull = Tex(bB ? IMG_SKULL_B : IMG_SKULL_A);
  if (ptoSkull != NULL) {
    const PIX x0 = (pixW - pixSkull) / 2, y0 = (pixH - pixSkull) / 2;
    pdp->PutTexture(ptoSkull, PIXaabbox2D(PIX2D(x0, y0), PIX2D(x0 + pixSkull, y0 + pixSkull)), C_WHITE | CT_OPAQUE);
  }
  // the text: best fit of its 8 lines in the height less 40, the first at the top, the last at the bottom
  const FLOAT fLine = (pixH - 40.0f * s) / 8.0f;
  FLOAT fFont = fLine / 1.15f;
  TextSize(pdp, fFont);
  const FLOAT fWide = (FLOAT)pdp->GetTextWidth(_strRestart);
  if (fWide > pixW * 0.95f) {
    fFont *= pixW * 0.95f / fWide;
    TextSize(pdp, fFont);
  }
  pdp->PutTextC(_strTitle, pixW / 2, (PIX)(20.0f * s + (fLine - fFont) * 0.5f), C_WHITE | CT_OPAQUE);
  pdp->PutTextC(_strRestart, pixW / 2, (PIX)(20.0f * s + 7.0f * fLine + (fLine - fFont) * 0.5f), C_WHITE | CT_OPAQUE);
  // the screen going off over it: a red flash closing up (to a line), then across (to a dot), "I see you" in it
  if (tb < us_fFlashTime) {
    const FLOAT f = tb / Max(us_fFlashTime, 0.001f);
    const FLOAT fH = f < 0.5f ? 1.0f - f * 2.0f * 0.98f : 0.02f;
    const FLOAT fW = f < 0.5f ? 1.0f : 1.0f - (f - 0.5f) * 2.0f;
    const PIX w = (PIX)(pixW * fW), h = Max((PIX)(pixH * fH), (PIX)2);
    const PIXaabbox2D box(PIX2D((pixW - w) / 2, (pixH - h) / 2), PIX2D((pixW + w) / 2, (pixH + h) / 2));
    pdp->Fill(box.Min()(1), box.Min()(2), w, h, 0xFF0000FF);
    CTextureObject *ptoEye = Tex(IMG_ISEEYOU);
    if (ptoEye != NULL) pdp->PutTexture(ptoEye, box, C_WHITE | CT_OPAQUE);
  }
};

void OnFrame(CDrawPort *pdp) {
  if (_ph == PH_OFF || pdp == NULL) return;
  const FLOAT s = pdp->GetHeight() / 720.0f;
  const FLOAT t = (FLOAT)(Now() - _tStart);
  if (_ph == PH_DIAG) {
    DrawDiag(pdp, t, s);
    if (t > _astrDiag.size() * us_fDiagLineTime + us_fDiagHold) {
      _ph = PH_BLACK;
      _tBlack = Now();
      feel::Play(feel::SND_TVOFF);
      _ctLaughed = 0;
      feel::Loop(feel::SND_DEATHBUZZ, TRUE);
    }
    return;
  }
  DrawBlack(pdp, (FLOAT)(Now() - _tBlack), s);
  // R restarts (ULTRAKILL's key; tests: us_DeathRestart) - once the screen's gone off: pressed in its flash, the load froze
  // the game on that frame - ULTRAKILL's hidden "I see you" eye full screen for the whole load (the owner's "creepypasta")
  const BOOL bFlashOver = Now() - _tBlack > us_fFlashTime + 0.05f;
  if (!_bRestarting && bFlashOver && (_bWantRestart || keys::Down('R'))) DoRestart();
  // no quick save to load (nothing happened in a second): the level from its start [temporary until D-018]
  if (_bRestarting && Now() - _tRestart > 1.5 && _strWorld != "") {
    CTString strMap = _strWorld;
    strMap.RemovePrefix("Levels\\");
    if (strMap.Length() > 4) strMap.TrimRight(strMap.Length() - 4);
    US_LOG(SB_TAG " death screen: no quick save loaded - %s from its start\n", strMap.str_String);
    _pShell->Execute(CTString(0, "StartMap(\"%s\");", strMap.str_String));
    _strWorld = "";
  }
};

void Reset(void) {
  if (_ph != PH_OFF) Stop();
  _bWasAlive = FALSE;
};

CTString Status(void) {
  static const char *astr[] = { "off", "the diagnostic", "the black screen" };
  return CTString(0, "death screen %s (%s; %d lines), %u deaths, %u restarts", us_bDeathScreen ? "on" : "off",
    astr[_ph], (INDEX)_astrDiag.size(), _ctDeaths, _ctRestarts);
};

}; // namespace

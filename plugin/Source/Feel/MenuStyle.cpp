/* UltraSam - Sam's menu in ULTRAKILL's style. See MenuStyle.h. */
#include "StdH.h"
#include "RealTime.h"
#include "MenuStyle.h"
#include "SBridge.h"
#include "ShellVar.h"
#include "Saves.h"
#include "Checkpoints.h"
#include "Focus.h"
#include "Update.h"
#include <Engine/Sound/SoundData.h>
#include <Engine/Sound/SoundObject.h>
#include <Engine/Templates/Stock_CSoundData.h>
#include <set>
#include <vector>
#include <algorithm>

namespace menustyle {

INDEX us_bMenuStyle = TRUE;
CTString us_strMenuWasTheme = "";

static const char *THEME = "Mods\\UltraSam\\Menu\\UltraSam.ini";
static const char *BACKDROP = "Mods\\UltraSam\\Textures\\Menu\\Backdrop";
static const char *LOGO = "Mods\\UltraSam\\Textures\\Menu\\Logo";
// (ours: ULTRASAM in its logo's art - its ULTRA, our S and M drawn in its grid; tools/extract_menu.py)
static const char *LOGO_US = "Mods\\UltraSam\\Textures\\Menu\\LogoUS";
static const char *CIRCUIT = "Mods\\UltraSam\\Textures\\Menu\\Circuit";
static const char *FRAME = "Mods\\UltraSam\\Textures\\Menu\\Frame";
static const char *FILL = "Mods\\UltraSam\\Textures\\Menu\\Fill";
static const char *HATCH = "Mods\\UltraSam\\Textures\\Menu\\Hatch";
// the main menu alive (its layers - the plugin draws its backdrop's swapper): V1 on clear, the circuit's tile, the texts
static const char *V1TEX = "Mods\\UltraSam\\Textures\\Menu\\V1";
static const char *CIRCUIT_TILE = "Mods\\UltraSam\\Textures\\Menu\\CircuitTile";
static const char *TEXTS = "Mods\\UltraSam\\Menu\\MenuTexts.txt";
static const char *FONT_TEX = "Mods\\UltraSam\\Textures\\Menu\\Font";
static const char *FONT_FNT = "Mods\\UltraSam\\Menu\\Font.fnt";
static const char *FONT_ORDER = "Mods\\UltraSam\\Menu\\FontOrder.txt";

// Its theme: ULTRAKILL's backdrop alone, black, greys and white - the menu's text white when selected, light grey when not
// (ULTRAKILL's buttons: white; the selected one filled), disabled dark grey; its borders white. The computer's (NETRICSA's)
// colours left as Sam's.
static const char *THEME_TEXT =
  "; UltraSam: Sam's menu in ULTRAKILL's style - written by the plugin (UltraSam.dll), its own each start.\n"
  "[Textures]\n"
  "BackTex = \"Mods\\UltraSam\\Textures\\Menu\\Backdrop.tex\"\n"
  "CloudsTex = \"\"\n"
  "GridTex = \"\"\n"
  "PointerTex = \"TexturesMP\\General\\Pointer.tex\"\n"
  "\n"
  "[Flags]\n"
  "Column = 0\n"
  "Sam = 0\n"
  "TFEClouds1 = 0\n"
  "TFEClouds2 = 0\n"
  "TFEGrid = 0\n"
  "ConClouds = 0\n"
  "CompRawColor = 0\n"
  "\n"
  "[Colors]\n"
  "OrangeLight   = 0xFFFFFF\n"
  "OrangeNeutral = 0xC0C0C0\n"
  "OrangeDark    = 0x505058\n"
  "OrangeDarkLT  = 0x707078\n"
  "BlueDarkHV    = 0x0A0A0A\n"
  "BlueDark      = 0x000000\n"
  "BlueDarkLT    = 0x2A2A2A\n"
  "BlueNeutral   = 0x9A9A9A\n"
  "BlueLight     = 0xFFFFFF\n"
  "BlueGreenLT   = 0xFFFFFF\n"
  "\n"
  "Light      = 0xFFFFFF\n"
  "Neutral    = 0xC0C0C0\n"
  "Border     = 0xFFFFFF\n"
  "ConBorder  = 0x9A9A9A\n"
  "ConText    = 0xFFFFFF\n"
  "CompText   = 0x64B4FF\n"
  "CompClouds = 0x5C7A99\n"
  "CompFloor  = 0x5A8EC2\n";

static BOOL _bFilesReady = FALSE, _bFilesTried = FALSE;
static BOOL _bSet = FALSE;            // our theme set now
static BOOL _bPause = FALSE;          // the game's menu ULTRAKILL's pause menu now (PauseMenu)
static CTextureObject _toLogo, _toLogoUS, _toCircuit, _toFrame, _toFill, _toHatch, _toV1, _toCircuitTile;
static BOOL _bHatch = FALSE;
// (the new game's screen - its title drawn: the frame it was last; its buttons' focused one's name, its tip)
static INDEX _iNewGameFrame = -100;
static BOOL _bLogo = FALSE, _bLogoUS = FALSE, _bCircuit = FALSE, _bFrames = FALSE;
// ULTRAKILL's font, Sam's way (tools/extract_menu.py's grid: ASCII 32..126, 16 columns of 32x40 cells; its H 24 px high,
// its middle 22 px down a cell; fixed width, a letter ~21.6 px on)
static CFontData _fdVCR;
static CTextureObject _toFontTex;   // (its texture, to be put on the card before its letters are - see PutVCR)
static BOOL _bFont = FALSE;
static const FLOAT FONT_CAP = 24.0f, FONT_MID = 22.0f;
static const PIX FONT_SPACING = -10;
static INDEX _iFrame = 0, _iMainFrame = -100;   // (the frame's count; the last one the main menu was drawn in)
static ULONG _ctLogos = 0, _ctHidden = 0;
static BOOL _bLogoWasUS = FALSE;   // (the logo drawn last: ours or its; its box)
static PIXaabbox2D _boxLogo;

// (a file's time of change; 0 none)
static __int64 FileTime(const CTString &strRel) {
  WIN32_FILE_ATTRIBUTE_DATA fad;
  if (!GetFileAttributesExA((_fnmApplicationPath + strRel).str_String, GetFileExInfoStandard, &fad)) return 0;
  return ((__int64)fad.ftLastWriteTime.dwHighDateTime << 32) | fad.ftLastWriteTime.dwLowDateTime;
};

// (a TGA's engine texture made once - again when the TGA is newer, the installer's anew - as the death screen's, then
// loaded as any of Sam's)
static BOOL _bFontTexNew = FALSE;
static BOOL MakeTex(const CTString &strBase) {
  const CTFileName fnmTex = strBase + ".tex";
  try {
    const __int64 iTex = FileTime(fnmTex), iTga = FileTime(strBase + ".tga");
    if (iTex == 0 || (iTga != 0 && iTga > iTex)) {
      if (strBase == FONT_TEX) _bFontTexNew = TRUE;
      CImageInfo ii;
      ii.LoadAnyGfxFormat_t(strBase + ".tga");
      CTextureData td;
      td.Create_t(&ii, ii.ii_Width, 16, TRUE);
      td.Save_t(fnmTex);
      ii.Clear();
    }
    return TRUE;
  } catch (char *strError) {
    CPrintF(SB_TAG " menu style: %s: %s\n", fnmTex.str_String, strError);
    return FALSE;
  }
};

// (a picture of ours loaded - as the menu's own: never shrunk nor filtered by the texture settings, the pixel look's)
static BOOL LoadTex(CTextureObject &to, const char *strBase) {
  if (!MakeTex(strBase)) return FALSE;
  try {
    to.SetData_t(CTString(strBase) + ".tex");
    ((CTextureData *)to.GetData())->Force(TEX_CONSTANT);
    return TRUE;
  } catch (char *strError) {
    CPrintF(SB_TAG " menu style: %s: %s\n", strBase, strError);
    return FALSE;
  }
};

// (its font: made by the engine from the grid once - its order of letters written for it - then loaded)
static BOOL MakeFont(void) {
  if (!MakeTex(FONT_TEX)) return FALSE;
  try {
    if (_bFontTexNew || !FileExists(CTString(FONT_FNT))) {
      CTFileName fnmOrder = _fnmApplicationPath + FONT_ORDER;
      FILE *f = fopen(fnmOrder.str_String, "wb");
      if (f == NULL) return FALSE;
      // (a grid's row a line: the engine goes to its next row of cells at a line's end)
      for (INDEX i = 32; i < 127; i++) {
        fputc(i, f);
        if ((i - 32) % 16 == 15) fputc('\n', f);
      }
      fclose(f);
      CFontData fd;
      fd.Make_t(CTString(FONT_TEX) + ".tex", 32, 40, fnmOrder, TRUE);
      fd.SetFixedWidth();
      fd.Save_t(CTString(FONT_FNT));
    }
    _fdVCR.Load_t(CTString(FONT_FNT));
    // (its space as wide as a letter - a monospaced font's)
    _fdVCR.SetSpaceWidth(1.0f);
    _toFontTex.SetData(_fdVCR.fd_ptdTextureData);
    return TRUE;
  } catch (char *strError) {
    CPrintF(SB_TAG " menu style: its font: %s\n", strError);
    return FALSE;
  }
};

// The main menu's texts and places (tools/extract_menu.py, from the player's ULTRAKILL's scene): each a kind - its code
// (lines appearing), V1's statuses (letters typed), the left side's lines (on black) - its box's corner on its 1280x720
// canvas (y down), its alignment, its letters' size and its lines' step, its grey, its delay; V1's, the circuit's and its
// logo's (its Title's) rects; our logo's size
struct MenuText {
  CTString strKind;
  FLOAT fX, fY, fEm, fPitch, fGrey, fDelay;
  char chH, chV;
  BOOL bMark;
  std::vector<CTString> astrLines;
};
static std::vector<MenuText> _amt;
static FLOAT _afV1[4], _afCircuit[4], _afTitle[4];
static BOOL _bAlive = FALSE, _bTitle = FALSE;
static FLOAT _fLogoUSAspect = 0.0f;

static BOOL LoadTexts(void) {
  FILE *f = fopen((_fnmApplicationPath + TEXTS).str_String, "rb");
  if (f == NULL) return FALSE;
  _amt.clear();
  BOOL bV1 = FALSE, bCircuit = FALSE;
  char ach[8192];
  while (fgets(ach, sizeof(ach), f) != NULL) {
    if (ach[0] == '#') continue;
    char *apch[12];
    INDEX ct = 0;
    char *pch = ach;
    while (ct < 12) {
      apch[ct++] = pch;
      char *pchTab = strchr(pch, '\t');
      if (pchTab == NULL) break;
      *pchTab = 0;
      pch = pchTab + 1;
    }
    // (the last field's line end off)
    char *pchEnd = apch[ct - 1] + strlen(apch[ct - 1]);
    while (pchEnd > apch[ct - 1] && (pchEnd[-1] == '\n' || pchEnd[-1] == '\r')) *--pchEnd = 0;
    if ((strcmp(apch[0], "v1") == 0 || strcmp(apch[0], "circuit") == 0) && ct >= 5) {
      FLOAT *pf = strcmp(apch[0], "v1") == 0 ? _afV1 : _afCircuit;
      for (INDEX i = 0; i < 4; i++) pf[i] = (FLOAT)atof(apch[i + 1]);
      if (pf == _afV1) bV1 = TRUE;
      else bCircuit = TRUE;
      continue;
    }
    if (strcmp(apch[0], "title") == 0 && ct >= 5) {
      for (INDEX i = 0; i < 4; i++) _afTitle[i] = (FLOAT)atof(apch[i + 1]);
      _bTitle = _afTitle[2] > _afTitle[0] && _afTitle[3] > _afTitle[1];
      continue;
    }
    if (strcmp(apch[0], "logo") == 0 && ct >= 3) {
      const FLOAT fW = (FLOAT)atof(apch[1]), fH = (FLOAT)atof(apch[2]);
      _fLogoUSAspect = fW > 0 && fH > 0 ? fW / fH : 0.0f;
      continue;
    }
    if (ct < 11) continue;
    MenuText mt;
    mt.strKind = apch[0];
    mt.fX = (FLOAT)atof(apch[1]);
    mt.fY = (FLOAT)atof(apch[2]);
    mt.chH = apch[3][0];
    mt.chV = apch[4][0];
    mt.fEm = (FLOAT)atof(apch[5]);
    mt.fPitch = (FLOAT)atof(apch[6]);
    mt.fGrey = (FLOAT)atof(apch[7]);
    mt.bMark = atoi(apch[8]) != 0;
    mt.fDelay = (FLOAT)atof(apch[9]);
    // (its text: "\\n" a line's end, "\\\\" a backslash)
    CTString strLine = "";
    for (const char *pc = apch[10]; *pc != 0; pc++) {
      if (pc[0] == '\\' && pc[1] == 'n') {
        mt.astrLines.push_back(strLine);
        strLine = "";
        pc++;
      } else if (pc[0] == '\\' && pc[1] == '\\') {
        strLine += "\\";
        pc++;
      } else {
        const char achOne[2] = { *pc, 0 };
        strLine += achOne;
      }
    }
    mt.astrLines.push_back(strLine);
    _amt.push_back(mt);
  }
  fclose(f);
  return bV1 && bCircuit && !_amt.empty();
};

// (its files: its pictures' textures, its font, the theme's ini - the ini written each start, ours)
static void PrepareFiles(void) {
  _bFilesTried = TRUE;
  CreateDirectoryA((_fnmApplicationPath + "Mods\\UltraSam\\Menu").str_String, NULL);
  const BOOL bBackdrop = MakeTex(BACKDROP);
  _bLogo = LoadTex(_toLogo, LOGO);
  _bCircuit = LoadTex(_toCircuit, CIRCUIT);
  _bFrames = LoadTex(_toFrame, FRAME) && LoadTex(_toFill, FILL);
  _bHatch = LoadTex(_toHatch, HATCH);
  _bFont = MakeFont();
  const BOOL bTexts = LoadTexts();
  _bLogoUS = _fLogoUSAspect > 0.0f && LoadTex(_toLogoUS, LOGO_US);
  _bAlive = LoadTex(_toV1, V1TEX) && LoadTex(_toCircuitTile, CIRCUIT_TILE) && bTexts;
  if (!_bAlive) CPrintF(SB_TAG " menu style: its main menu's layers not there (tools/extract_menu.py) - its backdrop still\n");
  if (!bBackdrop) {
    CPrintF(SB_TAG " menu style: no backdrop (Mods\\UltraSam\\Textures\\Menu - the installer makes it from ULTRAKILL)\n");
    return;
  }
  const CTFileName fnmIni = CTString(THEME);
  FILE *f = fopen((_fnmApplicationPath + fnmIni).str_String, "wb");
  if (f == NULL) {
    CPrintF(SB_TAG " menu style: couldn't write %s\n", THEME);
    return;
  }
  fputs(THEME_TEXT, f);
  fclose(f);
  _bFilesReady = TRUE;
};

// The logos: the menu's own drawing of a texture in a box - Sam's logo (its two halves) drawn as ULTRAKILL's over both,
// Croteam's and Godgames' not drawn. Each texture looked at once.
typedef void (CDrawPort::*CPutTexture)(CTextureObject *pTO, const PIXaabbox2D &boxScreen, const COLOR colBlend) const;
static CPutTexture _pPutTexture = NULL;
static BOOL _bHooked = FALSE;
enum { TEX_OTHER = 0, TEX_SAM_A, TEX_SAM_B, TEX_HIDE, TEX_BACKDROP };
static std::set<CTextureData *> _aptdOther;
static CTextureData *_ptdSamA = NULL, *_ptdSamB = NULL, *_ptdCT = NULL, *_ptdODI = NULL, *_ptdBackdrop = NULL;

static INDEX KindOf(CTextureData *ptd) {
  if (ptd == NULL) return TEX_OTHER;
  if (ptd == _ptdSamA) return TEX_SAM_A;
  if (ptd == _ptdSamB) return TEX_SAM_B;
  if (ptd == _ptdCT || ptd == _ptdODI) return TEX_HIDE;
  if (ptd == _ptdBackdrop) return TEX_BACKDROP;
  if (_aptdOther.find(ptd) != _aptdOther.end()) return TEX_OTHER;
  char achName[256];
  strncpy(achName, ptd->GetName().str_String, sizeof(achName) - 1);
  achName[sizeof(achName) - 1] = 0;
  _strlwr(achName);
  CTString strName = achName;
  if (strName.FindSubstr("logo\\sam_menulogo256a") >= 0) { _ptdSamA = ptd; return TEX_SAM_A; }
  if (strName.FindSubstr("logo\\sam_menulogo256b") >= 0) { _ptdSamB = ptd; return TEX_SAM_B; }
  if (strName.FindSubstr("logo\\logoct.tex") >= 0) { _ptdCT = ptd; return TEX_HIDE; }
  if (strName.FindSubstr("logo\\godgameslogo.tex") >= 0) { _ptdODI = ptd; return TEX_HIDE; }
  if (strName.FindSubstr("menu\\backdrop.tex") >= 0) { _ptdBackdrop = ptd; return TEX_BACKDROP; }
  if (_aptdOther.size() > 4096) _aptdOther.clear();
  _aptdOther.insert(ptd);
  return TEX_OTHER;
};

// ULTRAKILL's menu's scale, 1 at 1920x1080: its canvas of 1280x720 whole on any screen (its CanvasScaler: Expand) - by its height,
// by its width on one narrower than 16:9 -, its middle the screen's
static FLOAT MenuScale(const CDrawPort *pdp) { return Min(pdp->GetHeight() / 1080.0f, pdp->GetWidth() / 1920.0f); };
static FLOAT MenuY(const CDrawPort *pdp, FLOAT f1080) {
  return pdp->GetHeight() * 0.5f + (f1080 - 540.0f) * MenuScale(pdp);
};

static BOOL DrawMainAlive(const CDrawPort *pdp);
static PIXaabbox2D LogoBox(const CDrawPort *pdp, FLOAT fAspect);
static void Draw9(const CDrawPort *pdp, CTextureObject &to, const PIXaabbox2D &box, FLOAT fC, FLOAT fCornerOf83, COLOR col);

// A popup (its question - "ARE YOU SERIOUS?" - Sam's: its own small drawport, black, his backdrop squeezed in, his sharp
// lines round it): black in ULTRAKILL's rounded frame, his lines along its edges left out; over the main menu, the main
// menu behind it as it was - alive, V1, our logo (Sam draws his logo only while the main menu's the menu up).
static const CDrawPort *_pdpPopup = NULL;
static INDEX _iPopupFrame = -100;
static BOOL _bPopupOverMain = FALSE;
static PIXaabbox2D _boxPopup;   // (its place on the screen)
static ULONG _ctPopups = 0, _ctPopupLines = 0;

static BOOL PopupPort(const CDrawPort *pdp) {
  return pdp->dp_SizeIOverRasterSizeI < 0.99 && pdp->dp_SizeJOverRasterSizeJ < 0.99;
};

class CDrawPortHook : public CDrawPort {
public:
  void P_PutTexture(CTextureObject *pTO, const PIXaabbox2D &boxScreen, const COLOR colBlend) const {
    if (_bSet && pTO != NULL) {
      const INDEX iKind = KindOf((CTextureData *)pTO->GetData());
      if (iKind == TEX_HIDE || iKind == TEX_SAM_B) {
        if (iKind == TEX_HIDE) _ctHidden++;
        return;
      }
      if (iKind == TEX_SAM_A && (_bLogoUS || _bLogo)) {
        // (the logo where its main menu has it: ours - ULTRASAM - or its own, as its Title's Image keeps it)
        _bLogoWasUS = _bLogoUS;
        _boxLogo = LogoBox(this, _bLogoUS ? _fLogoUSAspect : 2048.0f / 339.0f);
        (this->*_pPutTexture)(_bLogoUS ? &_toLogoUS : &_toLogo, _boxLogo, colBlend);
        _ctLogos++;
        _iMainFrame = _iFrame;
        return;
      }
      if (iKind == TEX_BACKDROP && _bFrames && PopupPort(this)) {
        // (a popup come up: over the main menu if that was drawn the frame before)
        if (_iPopupFrame < _iFrame - 1) _bPopupOverMain = _iMainFrame >= _iFrame - 1;
        _iPopupFrame = _iFrame;
        _boxPopup = PIXaabbox2D(PIX2D(dp_ScissorMinI, dp_ScissorMinJ),
          PIX2D(dp_ScissorMinI + GetWidth(), dp_ScissorMinJ + GetHeight()));
        _pdpPopup = this;
        _ctPopups++;
        const FLOAT s = FLOAT(GetHeight() / dp_SizeJOverRasterSizeJ) / 1080.0f;
        Draw9(this, _toFrame, PIXaabbox2D(PIX2D(0, 0), PIX2D(GetWidth(), GetHeight())), 24.0f * s, 41.0f,
          C_WHITE | 0xFF);
        return;
      }
      if (iKind == TEX_BACKDROP && _bPopupOverMain && _iPopupFrame >= _iFrame - 1 && _iNewGameFrame < _iFrame - 1
        && DrawMainAlive(this)) {
        if (_bLogoUS || _bLogo) {
          (this->*_pPutTexture)(_bLogoUS ? &_toLogoUS : &_toLogo, LogoBox(this, _bLogoUS ? _fLogoUSAspect : 2048.0f / 339.0f),
            C_WHITE | 0xFF);
        }
        return;
      }
      if (iKind == TEX_BACKDROP && _iNewGameFrame >= _iFrame - 1) {
        // (the new game's: V1 dim - ULTRAKILL's difficulty screen has it at its 0.25 grey)
        (this->*_pPutTexture)(pTO, boxScreen, 0x404040FF);
        return;
      }
      if (iKind == TEX_BACKDROP && _iMainFrame >= _iFrame - 1 && _iNewGameFrame < _iFrame - 1 && DrawMainAlive(this)) {
        return;
      }
      if (iKind == TEX_BACKDROP && _bCircuit && _iMainFrame < _iFrame - 1) {
        // (the other menus: the circuit alone, no V1 - as ULTRAKILL's options)
        (this->*_pPutTexture)(&_toCircuit, boxScreen, colBlend);
        return;
      }
    }
    (this->*_pPutTexture)(pTO, boxScreen, colBlend);
  };

  // The main menu's labels made at its start, before the plugin (its subtitle "- THE SECOND ENCOUNTER -" - Sam's
  // sam_strModName - centred, his version right-aligned) and the patch's "Serious Sam Classics Patch v..." line: not drawn.
  void P_PutTextC(const CTString &strText, PIX pixX0, PIX pixY0, const COLOR colBlend) const;
  void P_PutTextR(const CTString &strText, PIX pixX0, PIX pixY0, const COLOR colBlend) const;
  void P_PutText(const CTString &strText, PIX pixX0, PIX pixY0, const COLOR colBlend) const;
  void P_PutTextCXY(const CTString &strText, PIX pixX0, PIX pixY0, const COLOR colBlend) const;
  void P_Fill(PIX pixI, PIX pixJ, PIX pixWidth, PIX pixHeight, COLOR col) const;
  void P_DrawLine(PIX pixI0, PIX pixJ0, PIX pixI1, PIX pixJ1, COLOR col, ULONG typ) const;
  void P_FillAll(COLOR col) const;
};

typedef void (CDrawPort::*CDrawLine)(PIX pixI0, PIX pixJ0, PIX pixI1, PIX pixJ1, COLOR col, ULONG typ) const;
static CDrawLine _pDrawLine = NULL;
typedef void (CDrawPort::*CFillAll)(COLOR col) const;
static CFillAll _pFillAll = NULL;

// (a popup's black: its rounded shape, not its drawport's rectangle - its corners the menu behind it)
void CDrawPortHook::P_FillAll(COLOR col) const {
  if (_bSet && _bFrames && col == (C_BLACK | 0xFF) && PopupPort(this) && GetGameAPI()->IsMenuOn()) {
    const FLOAT s = FLOAT(GetHeight() / dp_SizeJOverRasterSizeJ) / 1080.0f;
    Draw9(this, _toFill, PIXaabbox2D(PIX2D(0, 0), PIX2D(GetWidth(), GetHeight())), 24.0f * s, 37.0f, C_BLACK | 0xFF);
    return;
  }
  (this->*_pFillAll)(col);
};

// (Sam's lines round a popup - along its drawport's edges - left out: its rounded frame's there)
void CDrawPortHook::P_DrawLine(PIX pixI0, PIX pixJ0, PIX pixI1, PIX pixJ1, COLOR col, ULONG typ) const {
  if (_bSet && this == _pdpPopup && _iPopupFrame == _iFrame) {
    const PIX w = GetWidth(), h = GetHeight();
    const BOOL bRow = pixJ0 == pixJ1 && (pixJ0 <= 0 || pixJ0 >= h - 1);
    const BOOL bColumn = pixI0 == pixI1 && (pixI0 <= 0 || pixI0 >= w - 1);
    if (bRow || bColumn) {
      _ctPopupLines++;
      return;
    }
  }
  (this->*_pDrawLine)(pixI0, pixJ0, pixI1, pixJ1, col, typ);
};

typedef void (CDrawPort::*CPutText)(const CTString &strText, PIX pixX0, PIX pixY0, const COLOR colBlend) const;
static CPutText _pPutTextC = NULL, _pPutTextR = NULL, _pPutText = NULL, _pPutTextCXY = NULL;
typedef void (CDrawPort::*CFill)(PIX pixI, PIX pixJ, PIX pixWidth, PIX pixHeight, COLOR col) const;
static CFill _pFill = NULL;
static const CDrawPort *_pdpFill = NULL;
static PIX _pixFillI = 0, _pixFillJ = 0, _pixFillW = 0, _pixFillH = 0;
static INDEX _iFillFrame = -1;

void CDrawPortHook::P_Fill(PIX pixI, PIX pixJ, PIX pixWidth, PIX pixHeight, COLOR col) const {
  _pdpFill = this;
  _pixFillI = pixI;
  _pixFillJ = pixJ;
  _pixFillW = pixWidth;
  _pixFillH = pixHeight;
  _iFillFrame = _iFrame;
  (this->*_pFill)(pixI, pixJ, pixWidth, pixHeight, col);
};
static BOOL _bTextHooked = FALSE;
static CTString _strModName = "", _strVersion = "";

static BOOL HiddenText(const CTString &str) {
  if (!_bSet || str == "") return FALSE;
  if (str == _strModName || str == _strVersion || strncmp(str.str_String, "Serious Sam Classics Patch v", 28) == 0) {
    _ctHidden++;
    return TRUE;
  }
  return FALSE;
};

static BOOL DrawButton(const CDrawPort *pdp, const CTString &strText, PIX pixX0, PIX pixY0);
static void PutVCR(const CDrawPort *pdp, const CTString &str, PIX pixX, PIX pixMidY, FLOAT fCap, COLOR col,
  INDEX iAlign, INDEX iMode, FLOAT fSpacing = FONT_SPACING);

// The menus' text in ULTRAKILL's font: Sam's menu fonts (his game client's - Display3's three, Title2; a modern look's
// Asap and Cabin) told by their files, each font looked at once; only while a menu's up (not his messages in a game).
static CFontData *_apfdMenu[8], *_apfdOther[8];
static CFontData *_pfdBig = NULL;   // (Sam's buttons' font - Display3-caps, a modern look's AsapBig)
static INDEX _ctMenuFonts = 0, _ctOtherFonts = 0;

static BOOL MenuFont(CFontData *pfd) {
  if (pfd == NULL || pfd == &_fdVCR) return FALSE;
  for (INDEX i = 0; i < _ctMenuFonts; i++) if (_apfdMenu[i] == pfd) return TRUE;
  for (INDEX i = 0; i < _ctOtherFonts; i++) if (_apfdOther[i] == pfd) return FALSE;
  char achName[256];
  strncpy(achName, pfd->GetName().str_String, sizeof(achName) - 1);
  achName[sizeof(achName) - 1] = 0;
  _strlwr(achName);
  CTString strName = achName;
  const BOOL bMenu = strName.FindSubstr("fonts\\display3-") >= 0 || strName.FindSubstr("fonts\\title2") >= 0
    || strName.FindSubstr("fonts\\asap") >= 0 || strName.FindSubstr("fonts\\modern\\cabin") >= 0;
  if (bMenu && _ctMenuFonts < 8) _apfdMenu[_ctMenuFonts++] = pfd;
  if (strName.FindSubstr("fonts\\display3-caps") >= 0 || strName.FindSubstr("fonts\\asapbig") >= 0) _pfdBig = pfd;
  if (!bMenu && _ctOtherFonts < 8) _apfdOther[_ctOtherFonts++] = pfd;
  return bMenu;
};

static void Draw9(const CDrawPort *pdp, CTextureObject &to, const PIXaabbox2D &box, FLOAT fC, FLOAT fCornerOf83, COLOR col);

// (a menu text's colour told: Sam's selected gadget blinks - its colour from half the unselected one's to white, so any
// grey but the unselected one's is it; a disabled one's - ours a little blue in the theme, its blue above its red - never)
static void Kind(COLOR col, BOOL &bSelected, BOOL &bDisabled) {
  const ULONG ulR = (col >> 24) & 0xFF, ulB = (col >> 8) & 0xFF;
  bDisabled = ulB != ulR;
  bSelected = !bDisabled && (col & 0xFFFFFF00) != 0xC0C0C000;
};

// (a box drawn as ULTRAKILL's: framed, the selected one filled; the text's colour for it given back)
static COLOR DrawBox(const CDrawPort *pdp, const PIXaabbox2D &box, FLOAT fCorner, COLOR col) {
  BOOL bSelected, bDisabled;
  Kind(col, bSelected, bDisabled);
  if (bSelected) Draw9(pdp, _toFill, box, fCorner, 37.0f, C_WHITE | 0xFF);
  else Draw9(pdp, _toFrame, box, fCorner, 41.0f, bDisabled ? (0x606060FF) : (C_WHITE | 0xFF));
  return bSelected ? (C_BLACK | 0xFF) : bDisabled ? (0x707070FF) : (C_WHITE | 0xFF);
};

// (VCR text's width: a monospaced cell each)
static FLOAT VCRWidth(const CTString &str, FLOAT fCap) {
  return str.Undecorated().Length() * (32.0f + FONT_SPACING) * (fCap / FONT_CAP);
};

// --- Each screen opening as ULTRAKILL's (its code - D-024): ObjectActivateInSequence turns a screen's boxes on one after
// another, 0.05 s apart, its Click1 with each; HudOpenEffect opens each from 0.05 of its size - its width first, then its
// height - each way by (what's left + 0.1) x 30 a second, 0.078 s; the text inside opening with it. A screen: Sam's
// menu's title (the text at its top) - a new one, or the menu come up, opens it again, its window's sound ("dark-ui power
// on off dark 01", a submenu's); a box drawn later on the same screen (a question's YES, NO) comes in its turn after the
// last one. The owner, 2026-10-22: "ULTRAKILL's menu is animated - can we do it? - right now". us_bMenuOpen.
INDEX us_bMenuOpen = TRUE;
static const double OPEN_DELAY = 0.05, OPEN_FROM = 0.05, OPEN_SPEED = 30.0;
static const double OPEN_WAY = 0.0784;   // ln((1 - 0.05 + 0.1) / 0.1) / 30: one way's time
static const INDEX CT_OPEN = 64;
static double _atmOpen[CT_OPEN];         // each box's turn on this screen (real time)
static BOOL _abClicked[CT_OPEN];
static INDEX _ctOpenKnown = 0;           // the boxes this screen has had
static double _tmOpenLast = -100.0;
static INDEX _iOpenFrame = -1, _iOpenNow = 0;
static CTString _strTitle = "\x01";       // the screen now: its title ("" the main menu's; \x01 none - the menu off)
static ULONG _ctOpened = 0, _ctScreens = 0;
static CSoundObject *_psoClickOpen = NULL, *_psoWindow = NULL;
static CSoundData *_psdClickOpen = NULL, *_psdWindow = NULL;
static CSoundData *OurSound(const char *strFile);

static double RealNow(void) { return realtime::Now(); };

// (a way's share open after t: r' = -(r + 0.1) x 30 from r 0.95 - r = 1.05 e^(-30 t) - 0.1)
static FLOAT OpenWay(double t) {
  if (t <= 0.0) return (FLOAT)OPEN_FROM;
  const double r = (1.0 - OPEN_FROM + 0.1) * exp(-OPEN_SPEED * t) - 0.1;
  return r <= 0.0 ? 1.0f : (FLOAT)(1.0 - r);
};

static void PlayOpen(CSoundObject *&pso, CSoundData *&psd, const char *strFile) {
  if (psd == NULL) psd = OurSound(strFile);
  if (psd == NULL) return;
  if (pso == NULL) pso = new CSoundObject;
  pso->Play(psd, SOF_NONGAME);
};

// A screen starting: its boxes in their turns from now; a submenu's window sound
static void StartScreen(BOOL bWindow) {
  _ctOpenKnown = 0;
  _tmOpenLast = RealNow() - OPEN_DELAY;
  _ctScreens++;
  if (bWindow && us_bMenuOpen) PlayOpen(_psoWindow, _psdWindow, "Sounds\\UltraSam\\MenuWindow.wav");
};

// The screen's name as it's drawn: a new one starts now
static void ScreenNamed(const CTString &strTitle) {
  if (strTitle == _strTitle) return;
  _strTitle = strTitle;
  StartScreen(strTitle != "");
  // (the main menu's: its buttons after its logo and its two lines - its LeftSide's turns, MenuTexts' "left")
  if (strTitle == "" && _bAlive) _tmOpenLast += 3.0 * OPEN_DELAY;
};

static BOOL OpenFrom(double t, BOOL &bClicked, PIXaabbox2D &box, FLOAT &fText);

// The next box drawn this frame: its place as it opens now (FALSE - not its turn yet), its text's share of its height.
// (One off the screen - Sam's main menu buttons put away - takes no turn)
static BOOL OpenBox(const CDrawPort *pdp, PIXaabbox2D &box, FLOAT &fText) {
  fText = 1.0f;
  if (box.Max()(1) < 0 || box.Max()(2) < 0 || box.Min()(1) > pdp->GetWidth() || box.Min()(2) > pdp->GetHeight()) {
    return TRUE;
  }
  if (_iOpenFrame != _iFrame) {
    _iOpenFrame = _iFrame;
    _iOpenNow = 0;
  }
  const INDEX k = _iOpenNow++;
  if (!us_bMenuOpen || k >= CT_OPEN) return TRUE;
  const double tmNow = RealNow();
  // (its first time on this screen: its turn after the last one's)
  for (; _ctOpenKnown <= k; _ctOpenKnown++) {
    _tmOpenLast = Max(tmNow, _tmOpenLast + OPEN_DELAY);
    _atmOpen[_ctOpenKnown] = _tmOpenLast;
    _abClicked[_ctOpenKnown] = FALSE;
  }
  return OpenFrom(tmNow - _atmOpen[k], _abClicked[k], box, fText);
};

// (...t after its turn came: FALSE - not yet)
static BOOL OpenFrom(double t, BOOL &bClicked, PIXaabbox2D &box, FLOAT &fText) {
  fText = 1.0f;
  if (t < 0.0) return FALSE;
  if (!bClicked) {
    bClicked = TRUE;
    _ctOpened++;
    PlayOpen(_psoClickOpen, _psdClickOpen, "Sounds\\UltraSam\\MenuClick.wav");
  }
  const FLOAT fx = OpenWay(t), fy = fx < 1.0f ? (FLOAT)OPEN_FROM : OpenWay(t - OPEN_WAY);
  if (fx >= 1.0f && fy >= 1.0f) return TRUE;
  const FLOAT cx = box.Center()(1), cy = box.Center()(2);
  const FLOAT hw = box.Size()(1) * 0.5f * fx, hh = box.Size()(2) * 0.5f * fy;
  box = PIXaabbox2D(PIX2D(PIX(cx - hw), PIX(cy - hh)), PIX2D(PIX(cx + hw + 1.0f), PIX(cy + hh + 1.0f)));
  fText = fx < 1.0f ? 0.0f : fy;
  return TRUE;
};

// Each frame (OnFrame): the menu off - its next screen, whichever, a new one
static void OpenScreens(void) {
  if (!GetGameAPI()->IsMenuOn()) _strTitle = "\x01";
};

// (a button of another menu - its text in the buttons' font, centred, from its left (BACK) or up to its right (APPLY,
// a question's YES): framed as ULTRAKILL's, the selected one filled, its text black; a disabled one's frame dim)
static BOOL FrameButton(const CDrawPort *pdp, const CTString &strText, PIX pixX0, PIX pixY0, COLOR col, INDEX iAlign) {
  if (!_bFrames || pdp->dp_FontData != _pfdBig || strText == "") return FALSE;
  // (the new game's difficulties on ULTRAKILL's canvas, where they're laid out; the rest by the screen's height, as Sam's rows)
  const FLOAT s = iAlign == 0 && _iNewGameFrame >= _iFrame - 1 ? MenuScale(pdp) : pdp->GetHeight() / 1080.0f;
  const FLOAT fLine = pdp->dp_FontData->fd_pixCharHeight * pdp->dp_fTextScaling;
  const FLOAT fMid = pixY0 + fLine * 0.5f;
  const FLOAT fCap = 22.0f * s;
  // (one at the screen's edge - BACK on the left, APPLY on the right: 40 px in, off the frame round the screen; the
  // owner, 2026-10-22. Drawn only - its place to click is Sam's, wider than ours that way: still under it)
  const FLOAT fW0 = (FLOAT)pdp->GetWidth();
  if (iAlign < 0 && pixX0 < fW0 * 0.1f) pixX0 += PIX(40.0f * s);
  else if (iAlign > 0 && pixX0 > fW0 * 0.9f) pixX0 -= PIX(40.0f * s);
  const FLOAT fTextW = VCRWidth(strText, fCap);
  const FLOAT fBoxH = 0.066f * 1080.0f * s * 0.82f;
  FLOAT fL, fR;
  if (iAlign == 0) {
    const FLOAT fW = Max(520.0f * s, fTextW + 90.0f * s);
    fL = pixX0 - fW * 0.5f;
    fR = pixX0 + fW * 0.5f;
  } else if (iAlign < 0) {
    fL = pixX0 - 24.0f * s;
    fR = pixX0 + fTextW + 24.0f * s;
  } else {
    fL = pixX0 - fTextW - 24.0f * s;
    fR = pixX0 + 24.0f * s;
  }
  PIXaabbox2D box(PIX2D(PIX(fL), PIX(fMid - fBoxH * 0.5f)), PIX2D(PIX(fR), PIX(fMid + fBoxH * 0.5f)));
  FLOAT fText;
  if (!OpenBox(pdp, box, fText)) return TRUE;
  const COLOR colText = DrawBox(pdp, box, 14.0f * s, col);
  if (fText > 0.0f) PutVCR(pdp, strText, pixX0, PIX(fMid), fCap * fText, colText, iAlign, pdp->dp_iTextMode);
  return TRUE;
};

// An option's row (a trigger, a variable's button - its name up to the middle, its value from it, on one line): its value
// in a box as ULTRAKILL's dropdowns - the name's line remembered, the value drawn on it right after framed.
static const CDrawPort *_pdpName = NULL;
static PIX _pixNameY = -1;
static INDEX _iNameFrame = -1;

static BOOL FrameValue(const CDrawPort *pdp, const CTString &strText, PIX pixX0, PIX pixY0, COLOR col) {
  if (!_bFrames || pdp != _pdpName || pixY0 != _pixNameY || _iNameFrame != _iFrame || strText == "") return FALSE;
  _pdpName = NULL;
  const FLOAT fH = (FLOAT)pdp->GetHeight(), s = fH / 1080.0f;
  const FLOAT fLine = pdp->dp_FontData->fd_pixCharHeight * pdp->dp_fTextScaling;
  const FLOAT fMid = pixY0 + fLine * 0.5f, fCap = fLine * 0.6f;
  const FLOAT fW = Max(360.0f * s, VCRWidth(strText, fCap) + 40.0f * s);
  const FLOAT fBoxH = fLine * 1.25f;
  PIXaabbox2D box(PIX2D(PIX(pixX0 - 14.0f * s), PIX(fMid - fBoxH * 0.5f)),
    PIX2D(PIX(pixX0 - 14.0f * s + fW), PIX(fMid + fBoxH * 0.5f)));
  FLOAT fText;
  if (!OpenBox(pdp, box, fText)) return TRUE;
  const COLOR colText = DrawBox(pdp, box, Min(10.0f * s, fBoxH * 0.45f), col);
  if (fText > 0.0f) PutVCR(pdp, strText, pixX0, PIX(fMid), fCap * fText, colText, -1, pdp->dp_iTextMode);
  return TRUE;
};

// (Sam's font is narrower than ULTRAKILL's: a text that would run out of its place is drawn smaller, so that its longest line
// fits - a popup's between the popup's margins (Classics Patch's holiday greeting: from 15 December on it's the first thing
// a new player sees), the tip at the bottom between BACK and APPLY)
static FLOAT TextFit(const CDrawPort *pdp, const CTString &strText, PIX pixX0, PIX pixY0, FLOAT fCap, INDEX iAlign) {
  FLOAT fRoom = 0.0f;
  if (iAlign < 0 && _iPopupFrame == _iFrame) {
    // (the popup's text is drawn over the whole screen, at its place in the popup: as much room left on its right)
    const PIX pixX = pdp->dp_ScissorMinI + pixX0, pixY = pdp->dp_ScissorMinJ + pixY0;
    if (pixX >= _boxPopup.Min()(1) && pixY >= _boxPopup.Min()(2) && pixY < _boxPopup.Max()(2)) {
      fRoom = FLOAT(_boxPopup.Max()(1) - (pixX - _boxPopup.Min()(1)) - pixX);
    }
  } else if (iAlign == 0 && pixY0 > pdp->GetHeight() * 0.88f) {
    fRoom = pdp->GetWidth() * 0.9f - pdp->GetHeight() * (360.0f / 1080.0f);   // (0.71 of a 16:9 screen, 0.63 of a 5:4 one)
  }
  if (fRoom <= 0.0f) return 1.0f;
  const CTString str = strText.Undecorated();
  INDEX ctLine = 0, ctLongest = 0;
  for (const char *pch = str.str_String; *pch != 0; pch++) {
    ctLine = *pch == '\n' ? 0 : ctLine + 1;
    ctLongest = Max(ctLongest, ctLine);
  }
  const FLOAT fWidth = ctLongest * (32.0f + FONT_SPACING) * (fCap / FONT_CAP);
  return fWidth > fRoom ? fRoom / fWidth : 1.0f;
};

static BOOL SwapFont(const CDrawPort *pdp, const CTString &strText, PIX pixX0, PIX pixY0, COLOR col, INDEX iAlign) {
  if (!_bSet || !_bFont || !MenuFont(pdp->dp_FontData)) return FALSE;
  CGameAPI *pGame = GetGameAPI();
  if (pGame->IsGameOn() && !pGame->IsMenuOn()) return FALSE;
  // (a text centred at the top: the screen's title - its name, for its opening; on the screen - the buttons put away
  // are above it and left of it)
  if (iAlign == 0 && pixY0 >= 0 && pixX0 >= 0 && pixY0 < pdp->GetHeight() * 0.17f) ScreenNamed(strText);
  if (FrameButton(pdp, strText, pixX0, pixY0, col, iAlign)) return TRUE;
  if (iAlign < 0 && FrameValue(pdp, strText, pixX0, pixY0, col)) return TRUE;
  // (a name up to a point: perhaps an option's - its value comes next on its line)
  if (iAlign > 0) {
    _pdpName = pdp;
    _pixNameY = pixY0;
    _iNameFrame = _iFrame;
  }
  // (the same line: its capitals ~0.6 of Sam's line, at its middle)
  const FLOAT fLine = pdp->dp_FontData->fd_pixCharHeight * pdp->dp_fTextScaling;
  const FLOAT fCap = fLine * 0.6f;
  PutVCR(pdp, strText, pixX0, PIX(pixY0 + fLine * 0.5f), fCap * TextFit(pdp, strText, pixX0, pixY0, fCap, iAlign), col, iAlign,
    pdp->dp_iTextMode);
  return TRUE;
};

static BOOL DrawSlider(const CDrawPort *pdp, const CTString &strText, PIX pixX0, PIX pixY0, COLOR col);
static BOOL NewGameText(const CDrawPort *pdp, const CTString &strText, PIX pixX0, PIX pixY0, COLOR col);

void CDrawPortHook::P_PutTextC(const CTString &strText, PIX pixX0, PIX pixY0, const COLOR colBlend) const {
  // (the game's menu as ULTRAKILL's pause menu: its title theirs - GAME is the game's menu's own)
  if (_bPause && strText == "GAME" && MenuFont(dp_FontData)) {
    P_PutTextC(CTString("PAUSED"), pixX0, pixY0, colBlend);
    return;
  }
  if (DrawSlider(this, strText, pixX0, pixY0, colBlend)) return;
  if (NewGameText(this, strText, pixX0, pixY0, colBlend)) return;
  if (HiddenText(strText)) return;
  if (DrawButton(this, strText, pixX0, pixY0)) return;
  if (SwapFont(this, strText, pixX0, pixY0, colBlend, 0)) return;
  (this->*_pPutTextC)(strText, pixX0, pixY0, colBlend);
};

void CDrawPortHook::P_PutTextR(const CTString &strText, PIX pixX0, PIX pixY0, const COLOR colBlend) const {
  if (HiddenText(strText)) return;
  if (SwapFont(this, strText, pixX0, pixY0, colBlend, +1)) return;
  (this->*_pPutTextR)(strText, pixX0, pixY0, colBlend);
};

void CDrawPortHook::P_PutText(const CTString &strText, PIX pixX0, PIX pixY0, const COLOR colBlend) const {
  // (the game's menu as ULTRAKILL's pause menu: Classics Patch's own RESUME at its bottom left not drawn - ULTRAKILL's is
  // its first button)
  if (_bPause && strText == "RESUME" && pixX0 < GetWidth() / 10 && GetGameAPI()->IsMenuOn()) return;
  if (SwapFont(this, strText, pixX0, pixY0, colBlend, -1)) return;
  (this->*_pPutText)(strText, pixX0, pixY0, colBlend);
};

// (Sam's "Paused" in the middle of the view, under the menu: ULTRAKILL's pause menu has its own title)
void CDrawPortHook::P_PutTextCXY(const CTString &strText, PIX pixX0, PIX pixY0, const COLOR colBlend) const {
  if (_bPause && strText == "Paused" && GetGameAPI()->IsMenuOn()) return;
  (this->*_pPutTextCXY)(strText, pixX0, pixY0, colBlend);
};

// The menu's sounds as ULTRAKILL's (the owner, 2026-10-20: "Sam's sound over the buttons away - ULTRAKILL's"): Sam's
// game client plays its two (Sounds\\Menu\\Select.wav over a button, Press.wav at one) on its own sound object - the
// engine's CSoundObject::Play hooked: those two played as ULTRAKILL's Click1 and Key Press In (tools/extract_ultrakill_audio.py,
// Sounds\\UltraSam). Its main menu coming up: its UI Startup.
typedef void (CSoundObject::*CSoundPlay)(CSoundData *psd, SLONG slFlags);
static CSoundPlay _pSoundPlay = NULL;
static BOOL _bSoundHooked = FALSE;
static CSoundData *_psdSamSelect = NULL, *_psdSamPress = NULL, *_psdClick = NULL, *_psdPress = NULL, *_psdStartup = NULL;
static std::set<CSoundData *> _apsdOther;
static ULONG _ctSounds = 0;

static CSoundData *OurSound(const char *strFile) {
  try {
    return _pSoundStock->Obtain_t(CTString(strFile));
  } catch (char *strError) {
    CPrintF(SB_TAG " menu style: %s\n", strError);
    return NULL;
  }
};

class CSoundObjectHook : public CSoundObject {
public:
  void P_Play(CSoundData *psd, SLONG slFlags) {
    if (_bSet && psd != NULL && psd != _psdSamSelect && psd != _psdSamPress && _apsdOther.find(psd) == _apsdOther.end()) {
      char achName[256];
      strncpy(achName, psd->GetName().str_String, sizeof(achName) - 1);
      achName[sizeof(achName) - 1] = 0;
      _strlwr(achName);
      CTString strName = achName;
      if (strName.FindSubstr("sounds\\menu\\select.wav") >= 0) _psdSamSelect = psd;
      else if (strName.FindSubstr("sounds\\menu\\press.wav") >= 0) _psdSamPress = psd;
      else {
        if (_apsdOther.size() > 4096) _apsdOther.clear();
        _apsdOther.insert(psd);
      }
    }
    if (_bSet && psd != NULL && (psd == _psdSamSelect || psd == _psdSamPress)) {
      if (_psdClick == NULL) {
        _psdClick = OurSound("Sounds\\UltraSam\\MenuClick.wav");
        _psdPress = OurSound("Sounds\\UltraSam\\MenuPress.wav");
      }
      CSoundData *psdOurs = psd == _psdSamSelect ? _psdClick : _psdPress;
      if (psdOurs != NULL) {
        _ctSounds++;
        (this->*_pSoundPlay)(psdOurs, slFlags);
        return;
      }
    }
    (this->*_pSoundPlay)(psd, slFlags);
  };
};

static CSoundObject *_psoStartup = NULL;
static INDEX _iMainShown = -100;   // (the frame the main menu was last seen in, for its coming up)

// (its main menu just come up - drawn this frame, not the one before: its startup sound)
static void StartupSound(void) {
  // (a popup over it: the main menu still up - not come up again when it goes)
  if (_bPopupOverMain && _iPopupFrame >= _iFrame - 2) _iMainShown = _iFrame;
  if (_iMainFrame != _iFrame - 1) return;   // (the logo's frame is the one before OnFrame's count went on)
  const BOOL bNew = _iMainShown < _iFrame - 2;
  _iMainShown = _iFrame;
  if (!bNew) return;
  if (_psdStartup == NULL) _psdStartup = OurSound("Sounds\\UltraSam\\MenuStartup.wav");
  if (_psdStartup == NULL) return;
  if (_psoStartup == NULL) _psoStartup = new CSoundObject;
  _psoStartup->Play(_psdStartup, SOF_NONGAME);
};

// (the plugin's end: our sound objects stopped and deleted - Music.h's Shutdown says why)
static void FreeSound(CSoundObject *&pso) {
  if (pso == NULL) return;
  pso->Stop();
  delete pso;
  pso = NULL;
};

static void PauseSet(BOOL bOn);
static void OptionsBack(void);
static void UpdateAway(void);

void Shutdown(void) {
  FreeSound(_psoClickOpen);
  FreeSound(_psoWindow);
  FreeSound(_psoStartup);
  // (Sam's game menu his own again: our functions go with the plugin)
  if (_bPause) PauseSet(FALSE);
  _bPause = FALSE;
  OptionsBack();
  UpdateAway();
};

void Init(void) {
  _pSoundPlay = &CSoundObject::Play;
  HFuncPatch hPatchS = CreatePatch(_pSoundPlay, &CSoundObjectHook::P_Play, "UltraSam: CSoundObject::Play()");
  _bSoundHooked = hPatchS != NULL && hPatchS->IsPatched();
  if (!_bSoundHooked) CPrintF(SB_TAG " menu style: couldn't hook CSoundObject::Play - Sam's menu sounds stay\n");
  _pPutTexture = &CDrawPort::PutTexture;
  HFuncPatch hPatch = CreatePatch(_pPutTexture, &CDrawPortHook::P_PutTexture, "UltraSam: CDrawPort::PutTexture()");
  _bHooked = hPatch != NULL && hPatch->IsPatched();
  if (!_bHooked) CPrintF(SB_TAG " menu style: couldn't hook CDrawPort::PutTexture - Sam's logos stay\n");
  _pPutTextC = &CDrawPort::PutTextC;
  _pPutTextR = &CDrawPort::PutTextR;
  _pPutText = &CDrawPort::PutText;
  _pFill = &CDrawPort::Fill;
  HFuncPatch hPatchF = CreatePatch(_pFill, &CDrawPortHook::P_Fill, "UltraSam: CDrawPort::Fill()");
  if (hPatchF == NULL || !hPatchF->IsPatched()) CPrintF(SB_TAG " menu style: couldn't hook CDrawPort::Fill - Sam's sliders stay\n");
  _pDrawLine = &CDrawPort::DrawLine;
  HFuncPatch hPatchD = CreatePatch(_pDrawLine, &CDrawPortHook::P_DrawLine, "UltraSam: CDrawPort::DrawLine()");
  if (hPatchD == NULL || !hPatchD->IsPatched()) CPrintF(SB_TAG " menu style: couldn't hook CDrawPort::DrawLine - Sam's popup lines stay\n");
  _pFillAll = &CDrawPort::Fill;
  HFuncPatch hPatchA = CreatePatch(_pFillAll, &CDrawPortHook::P_FillAll, "UltraSam: CDrawPort::Fill(col)");
  if (hPatchA == NULL || !hPatchA->IsPatched()) CPrintF(SB_TAG " menu style: couldn't hook CDrawPort::Fill(col) - popups stay square\n");
  HFuncPatch hPatchC = CreatePatch(_pPutTextC, &CDrawPortHook::P_PutTextC, "UltraSam: CDrawPort::PutTextC()");
  HFuncPatch hPatchR = CreatePatch(_pPutTextR, &CDrawPortHook::P_PutTextR, "UltraSam: CDrawPort::PutTextR()");
  HFuncPatch hPatchL = CreatePatch(_pPutText, &CDrawPortHook::P_PutText, "UltraSam: CDrawPort::PutText()");
  _bTextHooked = hPatchC != NULL && hPatchC->IsPatched() && hPatchR != NULL && hPatchR->IsPatched() && hPatchL != NULL
    && hPatchL->IsPatched();
  if (!_bTextHooked) CPrintF(SB_TAG " menu style: couldn't hook CDrawPort::PutTextC/R - Sam's menu labels stay\n");
  _pPutTextCXY = &CDrawPort::PutTextCXY;
  HFuncPatch hPatchXY = CreatePatch(_pPutTextCXY, &CDrawPortHook::P_PutTextCXY, "UltraSam: CDrawPort::PutTextCXY()");
  if (hPatchXY == NULL || !hPatchXY->IsPatched()) CPrintF(SB_TAG " menu style: couldn't hook CDrawPort::PutTextCXY - Sam's \"Paused\" stays\n");
};

// The main menu's buttons (the owner, 2026-10-20: NETWORK, SPLIT SCREEN, DEMO, EXTRAS, HIGH SCORES away - SINGLE PLAYER,
// OPTIONS, QUIT left, as ULTRAKILL's PLAY, OPTIONS, QUIT). They're the game client's (the exe's) - no way to them for a
// plugin: found in memory instead, once. Each a CMGButton (CustomGameClient/GUI/Components) - from its mg_boxOnScreen
// on: the box (16 bytes), mg_bVisible, mg_bEnabled, mg_bLabel, mg_bFocused, mg_iInList, mg_strTip, mg_pmgLeft, Right,
// Up, Down, then its mg_strLabel and mg_strText; the main menu's ten of them its members in a row (CMainMenu). So each
// one's text is looked for (its CTString's characters, then the pointer to them - its mg_strText), and the find is
// checked: all eight a button's size apart, and each one's up and down the buttons around it. Any doubt: nothing touched.
// Those away put off the screen and out of the up/down ring; OPTIONS and QUIT moved up under SINGLE PLAYER.
static const INDEX OFS_BOX = -60, OFS_ENABLED = -40, OFS_UP = -12, OFS_DOWN = -8;   // (from mg_strText)
static const INDEX OFS_TIP = -24, OFS_LEFT = -20, OFS_RIGHT = -16;
// (and after it: its two centrings, its text's scale, its font, five flags and three numbers - its mg_pActivatedFunction)
static const INDEX OFS_ACTIVATED = 52;
typedef void (*CActivated)(void);
enum { BTN_SINGLE = 0, BTN_NETWORK, BTN_SPLIT, BTN_DEMO, BTN_EXTRAS, BTN_HIGHSCORE, BTN_OPTIONS, BTN_QUIT, BTN_COUNT };
static const char *BUTTON_TEXTS[BTN_COUNT] = {
  "SINGLE PLAYER", "NETWORK", "SPLIT SCREEN", "DEMO", "EXTRAS", "HIGH SCORES", "OPTIONS", "QUIT" };
// The single player menu's (the owner, 2026-10-20: TECHNOLOGY TEST and PLAYERS AND CONTROLS away - the latter's in
// OPTIONS; QUICK LOAD and LOAD kept for debugging, gone with the first beta's checkpoints): its eight in a row too
// (CSinglePlayerMenu), its links re-made by its StartMenu each time it opens - so ours put on each frame.
enum { SP_NEW = 0, SP_CUSTOM, SP_QUICKLOAD, SP_LOAD, SP_TRAINING, SP_TECHTEST, SP_PLAYERS, SP_OPTIONS, SP_COUNT };
static const char *SP_TEXTS[SP_COUNT] = {
  "NEW GAME", "CUSTOM LEVEL", "QUICK LOAD", "LOAD", "TRAINING", "TECHNOLOGY TEST", "PLAYERS AND CONTROLS", "GAME OPTIONS" };
static UBYTE *_apubSP[SP_COUNT];
static BOOL _bSP = FALSE;
// The game's menu (the pause - CInGameMenu): RECORD DEMO and HIGH SCORES away as the main menu's; its saving kept under
// Sam's own rules (the owner's debugging - ULTRAKILL's: PauseMenu, Saves.h). Its demo button's text is set only as it
// opens - "" here: its place known by its neighbours.
// The new game's difficulties (Classics Patch's - a mod's names; Sam's own six here): a row, as ULTRAKILL's on the left
// of its difficulty screen; the focused one's tip in a panel on its right, typed out.
enum { DF_TOURIST = 0, DF_EASY, DF_NORMAL, DF_HARD, DF_SERIOUS, DF_MENTAL, DF_COUNT };
static const char *DF_TEXTS[DF_COUNT] = { "TOURIST", "EASY", "NORMAL", "HARD", "SERIOUS", "MENTAL" };
static UBYTE *_apubDF[DF_COUNT];
static BOOL _bDF = FALSE;
// (three of them kept - the owner, 2026-12-30; Sam's first three rows, for them with the style off)
static const INDEX DF_KEPT[3] = { DF_TOURIST, DF_NORMAL, DF_SERIOUS };
static FLOAT _afDFRow[3][4];
enum { IG_QUICKLOAD = 0, IG_QUICKSAVE, IG_LOAD, IG_SAVE, IG_DEMO, IG_HIGHSCORE, IG_OPTIONS, IG_STOP, IG_QUIT, IG_COUNT };
static const char *IG_TEXTS[IG_COUNT] = {
  "QUICK LOAD", "QUICK SAVE", "LOAD", "SAVE", "", "HIGH SCORES", "OPTIONS", "STOP GAME", "QUIT" };
static UBYTE *_apubIG[IG_COUNT];
static BOOL _bIG = FALSE;
// The options' menu (COptionsMenu): seven in a row, no start of its own to put them back
enum { OP_VIDEO = 0, OP_AUDIO, OP_PLAYERS, OP_NETWORK, OP_PATCH, OP_ADVANCED, OP_ADDON, OP_COUNT };
static const char *OP_TEXTS[OP_COUNT] = { "VIDEO OPTIONS", "AUDIO OPTIONS", "PLAYERS AND CONTROLS", "NETWORK CONNECTION",
  "CLASSICS PATCH", "ADVANCED OPTIONS", "EXECUTE ADDON" };
static UBYTE *_apubOP[OP_COUNT];
static BOOL _bOP = FALSE;
// Sam's question (CConfirmMenu - its label, YES and NO buttons in a row, then its two functions): YES and NO a button's
// size apart, each one's left and right the other
enum { CF_YES = 0, CF_NO, CF_COUNT };
static const char *CF_TEXTS[CF_COUNT] = { "YES", "NO" };
static UBYTE *_apubCF[CF_COUNT];
static BOOL _bCF = FALSE;
static INDEX _iButtonSize = 0;           // a button's size (CMGButton's)
static UBYTE *_apubText[BTN_COUNT];      // each button's mg_strText
static ULONG _ulBase = 0;                // a button's start from its mg_strText (its CLinkedNode's and vtable's bytes)
static BYTE _aubWas[BTN_COUNT][64];      // each one as it was (its box to its mg_strText), to put back
static INDEX _iButtons = 0;              // 0 not looked at yet, 1 changed, 2 put back (or never), -1 not found
static FLOAT _fButtonsMs = 0.0f;

template<class T> static T &At(UBYTE *pubText, INDEX iOfs) { return *(T *)(pubText + iOfs); };

// (every committed plain read-write private page of the process, each in turn - plain: the video driver's write-combined
// or uncached ones take ages to read; none past a time limit - then the search fails)
static CTimerValue _tvSearch;
static BOOL _bSearchLate = FALSE;
static ULONG _ctRegionsGone = 0;
// (a region read under a guard: another thread of the game's - its sound's, its driver's - may free or decommit it
// between its VirtualQuery and the read; its access violation took the game down at the menu, 2026-11-20 12:44 and
// 2026-11-21 04:28 - now the rest of that region is let go)
template<class F> static BOOL ReadRegion(F &fn, UBYTE *pub, SIZE_T sz) {
  __try {
    fn(pub, sz);
    return TRUE;
  } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
    return FALSE;
  }
};
template<class F> static void ForEachPage(F fn) {
  MEMORY_BASIC_INFORMATION mbi;
  UBYTE *pub = (UBYTE *)0x10000;
  while (VirtualQuery(pub, &mbi, sizeof(mbi)) == sizeof(mbi)) {
    if ((_pTimer->GetHighPrecisionTimer() - _tvSearch).GetSeconds() > 3.0) {
      _bSearchLate = TRUE;
      return;
    }
    if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE) {
      if (!ReadRegion(fn, (UBYTE *)mbi.BaseAddress, (SIZE_T)mbi.RegionSize)) _ctRegionsGone++;
    }
    UBYTE *pubNext = (UBYTE *)mbi.BaseAddress + mbi.RegionSize;
    if (pubNext <= pub) break;
    pub = pubNext;
  }
};

// (an address in Sam's exe - his game client's: its image's span)
static BOOL InExe(ULONG ul) {
  static ULONG ulLo = 0, ulHi = 0;
  if (ulLo == 0) {
    const UBYTE *pub = (const UBYTE *)GetModuleHandleA(NULL);
    const IMAGE_NT_HEADERS *pnt = (const IMAGE_NT_HEADERS *)(pub + ((const IMAGE_DOS_HEADER *)pub)->e_lfanew);
    ulLo = (ULONG)pub;
    ulHi = ulLo + pnt->OptionalHeader.SizeOfImage;
  }
  return ul >= ulLo && ul < ulHi;
};

static BOOL FindButtons(void) {
  _tvSearch = _pTimer->GetHighPrecisionTimer();
  _bSearchLate = FALSE;
  // (all the texts looked for at once: the main menu's, then the single player menu's, the rest)
  const INDEX IG0 = BTN_COUNT + SP_COUNT, DF0 = IG0 + IG_COUNT, CF0 = DF0 + DF_COUNT, OP0 = CF0 + CF_COUNT, CT = OP0 + OP_COUNT;
  const char *astr[CT];
  for (INDEX b = 0; b < BTN_COUNT; b++) astr[b] = BUTTON_TEXTS[b];
  for (INDEX b = 0; b < SP_COUNT; b++) astr[BTN_COUNT + b] = SP_TEXTS[b];
  for (INDEX b = 0; b < IG_COUNT; b++) astr[IG0 + b] = IG_TEXTS[b];
  for (INDEX b = 0; b < DF_COUNT; b++) astr[DF0 + b] = DF_TEXTS[b];
  for (INDEX b = 0; b < CF_COUNT; b++) astr[CF0 + b] = CF_TEXTS[b];
  for (INDEX b = 0; b < OP_COUNT; b++) astr[OP0 + b] = OP_TEXTS[b];
  // the texts: every place each one's characters stand
  std::vector<UBYTE *> aapubChars[CT];
  // (the words by their first letter - a byte looked at only if a word starts with it)
  unsigned __int64 aulFirst[256];
  SIZE_T actLen[CT];
  memset(aulFirst, 0, sizeof(aulFirst));
  for (INDEX b = 0; b < CT; b++) {
    actLen[b] = strlen(astr[b]);
    if (actLen[b] > 0) aulFirst[(UBYTE)astr[b][0]] |= (unsigned __int64)1 << b;
  }
  ForEachPage([&](UBYTE *pub, SIZE_T sz) {
    for (SIZE_T i = 1; i + 24 < sz; i++) {
      const unsigned __int64 ulMask = aulFirst[pub[i]];
      if (ulMask == 0) continue;
      // (a whole string only: no letter nor space just before it - "GAME OPTIONS" isn't OPTIONS)
      const UBYTE ubPrev = pub[i - 1];
      if ((ubPrev >= 'A' && ubPrev <= 'Z') || ubPrev == ' ') continue;
      for (INDEX b = 0; b < CT; b++) {
        if (!(ulMask & ((unsigned __int64)1 << b))) continue;
        if (i + actLen[b] < sz && memcmp(pub + i, astr[b], actLen[b] + 1) == 0 && aapubChars[b].size() < 1024) {
          aapubChars[b].push_back(pub + i);
        }
      }
    }
  });
  if (_bSearchLate) return FALSE;
  for (INDEX b = 0; b < BTN_COUNT; b++) if (aapubChars[b].empty()) return FALSE;
  // the pointers to them: candidates for each button's mg_strText (the texts' places sorted, each word looked up)
  std::vector<std::pair<ULONG, INDEX> > aChars;
  for (INDEX b = 0; b < CT; b++) {
    for (size_t k = 0; k < aapubChars[b].size(); k++) aChars.push_back(std::make_pair((ULONG)aapubChars[b][k], b));
  }
  std::sort(aChars.begin(), aChars.end());
  const ULONG ulMin = aChars.front().first, ulMax = aChars.back().first;
  std::vector<UBYTE *> aapubField[CT];
  ForEachPage([&](UBYTE *pub, SIZE_T sz) {
    ULONG *pul = (ULONG *)pub;
    const SIZE_T ct = sz / 4;
    for (SIZE_T i = 0; i < ct; i++) {
      const ULONG ul = pul[i];
      if (ul < ulMin || ul > ulMax) continue;
      std::vector<std::pair<ULONG, INDEX> >::iterator it = std::lower_bound(aChars.begin(), aChars.end(), std::make_pair(ul, (INDEX)-1));
      for (; it != aChars.end() && it->first == ul; ++it) {
        if (aapubField[it->second].size() < 1024) aapubField[it->second].push_back((UBYTE *)(pul + i));
      }
    }
  });
  if (_bSearchLate) return FALSE;
  // (a row of n texts a button's size apart from the field pub0 on - each one among its own candidates)
  struct Rows {
    static BOOL At(std::vector<UBYTE *> *aapub, INDEX n, UBYTE *pub0, INDEX iSize, UBYTE **apubOut, BOOL *abAny = NULL) {
      for (INDEX b = 0; b < n; b++) {
        UBYTE *pub = pub0 + b * iSize;
        apubOut[b] = pub;
        if (abAny != NULL && abAny[b]) continue;   // (one with no text to know it by: its place alone)
        BOOL bFound = FALSE;
        for (size_t k = 0; k < aapub[b].size() && !bFound; k++) bFound = aapub[b][k] == pub;
        if (!bFound) return FALSE;
        apubOut[b] = pub;
      }
      return TRUE;
    };
  };
  // the main menu's row: SINGLE PLAYER's field with each next one a button's size on, each one's up and down its
  // neighbours
  BOOL bMain = FALSE;
  INDEX iSize = 0;
  for (size_t s = 0; s < aapubField[BTN_SINGLE].size() && !bMain; s++) {
    UBYTE *pubS = aapubField[BTN_SINGLE][s];
    for (size_t n = 0; n < aapubField[BTN_NETWORK].size() && !bMain; n++) {
      iSize = (INDEX)(aapubField[BTN_NETWORK][n] - pubS);
      if (iSize < 80 || iSize > 400) continue;
      UBYTE *apub[BTN_COUNT];
      if (!Rows::At(aapubField, BTN_COUNT, pubS, iSize, apub)) continue;
      // (the up of NETWORK is SINGLE PLAYER's start: that gives a button's start from its text)
      const ULONG ulUp = ::menustyle::At<ULONG>(apub[BTN_NETWORK], OFS_UP);
      const ULONG ulBase = (ULONG)apub[BTN_SINGLE] - ulUp;
      if (ulBase > (ULONG)iSize) continue;
      BOOL bLinks = TRUE;
      for (INDEX b = 0; b < BTN_COUNT && bLinks; b++) {
        const INDEX bUp = (b + BTN_COUNT - 1) % BTN_COUNT, bDown = (b + 1) % BTN_COUNT;
        bLinks = ::menustyle::At<ULONG>(apub[b], OFS_UP) == (ULONG)apub[bUp] - ulBase
          && ::menustyle::At<ULONG>(apub[b], OFS_DOWN) == (ULONG)apub[bDown] - ulBase;
      }
      if (!bLinks) continue;
      for (INDEX b = 0; b < BTN_COUNT; b++) _apubText[b] = apub[b];
      _ulBase = ulBase;
      bMain = TRUE;
    }
  }
  if (!bMain) return FALSE;
  // the single player menu's row: the same buttons' size apart, its first two linked to each other
  _bSP = FALSE;
  for (size_t s = 0; s < aapubField[BTN_COUNT + SP_NEW].size() && !_bSP; s++) {
    UBYTE *apub[SP_COUNT];
    if (!Rows::At(aapubField + BTN_COUNT, SP_COUNT, aapubField[BTN_COUNT + SP_NEW][s], iSize, apub)) continue;
    if (::menustyle::At<ULONG>(apub[SP_NEW], OFS_DOWN) != (ULONG)apub[SP_CUSTOM] - _ulBase) continue;
    if (::menustyle::At<ULONG>(apub[SP_CUSTOM], OFS_UP) != (ULONG)apub[SP_NEW] - _ulBase) continue;
    if (::menustyle::At<ULONG>(apub[SP_CUSTOM], OFS_DOWN) != (ULONG)apub[SP_QUICKLOAD] - _ulBase) continue;
    for (INDEX b = 0; b < SP_COUNT; b++) _apubSP[b] = apub[b];
    _bSP = TRUE;
  }
  if (!_bSP) CPrintF(SB_TAG " menu style: the single player menu's buttons not found - left as they are\n");
  // the game's menu's row: the same buttons' size apart (its demo button's place taken), its first two linked
  _bIG = FALSE;
  BOOL abAny[IG_COUNT];
  for (INDEX b = 0; b < IG_COUNT; b++) abAny[b] = b == IG_DEMO;
  for (size_t s = 0; s < aapubField[IG0 + IG_QUICKLOAD].size() && !_bIG; s++) {
    UBYTE *apub[IG_COUNT];
    if (!Rows::At(aapubField + IG0, IG_COUNT, aapubField[IG0 + IG_QUICKLOAD][s], iSize, apub, abAny)) continue;
    if (::menustyle::At<ULONG>(apub[IG_QUICKLOAD], OFS_DOWN) != (ULONG)apub[IG_QUICKSAVE] - _ulBase) continue;
    if (::menustyle::At<ULONG>(apub[IG_QUICKSAVE], OFS_UP) != (ULONG)apub[IG_QUICKLOAD] - _ulBase) continue;
    if (::menustyle::At<ULONG>(apub[IG_SAVE], OFS_DOWN) != (ULONG)apub[IG_DEMO] - _ulBase) continue;
    for (INDEX b = 0; b < IG_COUNT; b++) _apubIG[b] = apub[b];
    _bIG = TRUE;
  }
  if (!_bIG) CPrintF(SB_TAG " menu style: the game's menu's buttons not found - left as they are\n");
  // the difficulties' row: in a stack array of buttons - the same size apart, each one's down the next
  _bDF = FALSE;
  for (size_t s = 0; s < aapubField[DF0 + DF_TOURIST].size() && !_bDF; s++) {
    UBYTE *apub[DF_COUNT];
    if (!Rows::At(aapubField + DF0, DF_COUNT, aapubField[DF0 + DF_TOURIST][s], iSize, apub)) continue;
    if (::menustyle::At<ULONG>(apub[DF_TOURIST], OFS_DOWN) != (ULONG)apub[DF_EASY] - _ulBase) continue;
    if (::menustyle::At<ULONG>(apub[DF_EASY], OFS_UP) != (ULONG)apub[DF_TOURIST] - _ulBase) continue;
    for (INDEX b = 0; b < DF_COUNT; b++) _apubDF[b] = apub[b];
    for (INDEX b = 0; b < 3; b++) memcpy(_afDFRow[b], &::menustyle::At<FLOAT>(apub[b], OFS_BOX), sizeof(_afDFRow[b]));
    _bDF = TRUE;
  }
  if (!_bDF) CPrintF(SB_TAG " menu style: the difficulties' buttons not found - left as they are\n");
  // the options' row: the same size apart, each one's up and down its neighbours
  _bOP = FALSE;
  for (size_t s = 0; s < aapubField[OP0 + OP_VIDEO].size() && !_bOP; s++) {
    UBYTE *apub[OP_COUNT];
    if (!Rows::At(aapubField + OP0, OP_COUNT, aapubField[OP0 + OP_VIDEO][s], iSize, apub)) continue;
    BOOL bLinks = TRUE;
    for (INDEX b = 0; b < OP_COUNT && bLinks; b++) {
      bLinks = ::menustyle::At<ULONG>(apub[b], OFS_UP) == (ULONG)apub[(b + OP_COUNT - 1) % OP_COUNT] - _ulBase
        && ::menustyle::At<ULONG>(apub[b], OFS_DOWN) == (ULONG)apub[(b + 1) % OP_COUNT] - _ulBase;
    }
    if (!bLinks) continue;
    for (INDEX b = 0; b < OP_COUNT; b++) _apubOP[b] = apub[b];
    _bOP = TRUE;
  }
  if (!_bOP) CPrintF(SB_TAG " menu style: the options' buttons not found - left as they are\n");
  _iButtonSize = iSize;
  // Sam's question: its YES's left and right NO, NO's YES; its two functions after NO - none yet, or Sam's
  _bCF = FALSE;
  for (size_t y = 0; y < aapubField[CF0 + CF_YES].size() && !_bCF; y++) {
    UBYTE *apub[CF_COUNT];
    if (!Rows::At(aapubField + CF0, CF_COUNT, aapubField[CF0 + CF_YES][y], iSize, apub)) continue;
    const ULONG ulYes = (ULONG)apub[CF_YES] - _ulBase, ulNo = (ULONG)apub[CF_NO] - _ulBase;
    if (::menustyle::At<ULONG>(apub[CF_YES], OFS_LEFT) != ulNo || ::menustyle::At<ULONG>(apub[CF_YES], OFS_RIGHT) != ulNo) continue;
    if (::menustyle::At<ULONG>(apub[CF_NO], OFS_LEFT) != ulYes || ::menustyle::At<ULONG>(apub[CF_NO], OFS_RIGHT) != ulYes) continue;
    // (its label a button's size before YES - nothing linked to it)
    UBYTE *pubLabel = apub[CF_YES] - iSize;
    if (::menustyle::At<ULONG>(pubLabel, OFS_LEFT) != 0 || ::menustyle::At<ULONG>(pubLabel, OFS_RIGHT) != 0) continue;
    const ULONG *pulAfter = (const ULONG *)(ulNo + iSize);
    if (!InExe(::menustyle::At<ULONG>(apub[CF_YES], OFS_ACTIVATED)) || !InExe(::menustyle::At<ULONG>(apub[CF_NO], OFS_ACTIVATED))) continue;
    if ((pulAfter[0] != 0 && !InExe(pulAfter[0])) || (pulAfter[1] != 0 && !InExe(pulAfter[1]))) continue;
    for (INDEX b = 0; b < CF_COUNT; b++) _apubCF[b] = apub[b];
    _bCF = TRUE;
  }
  if (!_bCF) CPrintF(SB_TAG " menu style: Sam's question's buttons not found - RESTART MISSION left out\n");
  return TRUE;
};

// The update's button (Update.h): a fourth row under QUIT, there as long as a newer version is - Sam's NETWORK, put away before. It may
// come while the menu's up, whenever GitHub answers: none of the others moves for it
static const INDEX BTN_UPDATE = BTN_NETWORK;
static BOOL _bUpdate = FALSE;
static CActivated _pfnWasNetwork = NULL;
static CTString _strWasText = "", _strWasTip = "";
static ULONG _ctUpdateScreen = 0;
static double _tmUpdateOpen = 0.0;
static BOOL _bUpdateClicked = FALSE;

static void UpdateAway(void) {
  if (!_bUpdate) return;
  _bUpdate = FALSE;
  UBYTE *pub = _apubText[BTN_UPDATE];
  At<CTString>(pub, 0) = _strWasText;
  At<CTString>(pub, OFS_TIP) = _strWasTip;
  At<CActivated>(pub, OFS_ACTIVATED) = _pfnWasNetwork;
};

// (every frame, the style on and the rest away: OPTIONS and QUIT where LayOut has them)
static void UpdateButton(void) {
  if (_iButtons != 1 || !update::Offered()) return;
  UBYTE *pub = _apubText[BTN_UPDATE];
  if (!_bUpdate) {
    _bUpdate = TRUE;
    _strWasText = At<CTString>(pub, 0);
    _strWasTip = At<CTString>(pub, OFS_TIP);
    _pfnWasNetwork = At<CActivated>(pub, OFS_ACTIVATED);
    At<CTString>(pub, OFS_TIP) = "";
    At<CActivated>(pub, OFS_ACTIVATED) = &update::Press;
    const ULONG ulOurs = (ULONG)pub - _ulBase;
    At<ULONG>(_apubText[BTN_QUIT], OFS_DOWN) = ulOurs;
    At<ULONG>(pub, OFS_UP) = (ULONG)_apubText[BTN_QUIT] - _ulBase;
    At<ULONG>(pub, OFS_DOWN) = (ULONG)_apubText[BTN_SINGLE] - _ulBase;
    At<ULONG>(_apubText[BTN_SINGLE], OFS_UP) = ulOurs;
    _ctUpdateScreen = (ULONG)-1;
  }
  At<BOOL>(pub, OFS_ENABLED) = TRUE;
  const CTString strNow = update::Button();
  if (At<CTString>(pub, 0) != strNow) At<CTString>(pub, 0) = strNow;
};

// (its box opens after the others', though Sam draws it second: a turn of its own)
static BOOL OpenUpdate(PIXaabbox2D &box, FLOAT &fText) {
  fText = 1.0f;
  if (!us_bMenuOpen) return TRUE;
  if (_ctUpdateScreen != _ctScreens) {
    _ctUpdateScreen = _ctScreens;
    _tmUpdateOpen = Max(RealNow(), _tmOpenLast + OPEN_DELAY * (1 + Max((INDEX)0, 3 - _ctOpenKnown)));
    _bUpdateClicked = FALSE;
  }
  return OpenFrom(RealNow() - _tmUpdateOpen, _bUpdateClicked, box, fText);
};

static void SetButtons(BOOL bAway) {
  if (bAway) {
    for (INDEX b = 0; b < BTN_COUNT; b++) memcpy(_aubWas[b], _apubText[b] + OFS_BOX, 64);
    const ULONG ulSingle = (ULONG)_apubText[BTN_SINGLE] - _ulBase, ulOptions = (ULONG)_apubText[BTN_OPTIONS] - _ulBase;
    const ULONG ulQuit = (ULONG)_apubText[BTN_QUIT] - _ulBase;
    // (OPTIONS and QUIT where NETWORK and SPLIT SCREEN stood)
    memcpy(_apubText[BTN_OPTIONS] + OFS_BOX, _aubWas[BTN_NETWORK], 16);
    memcpy(_apubText[BTN_QUIT] + OFS_BOX, _aubWas[BTN_SPLIT], 16);
    At<ULONG>(_apubText[BTN_SINGLE], OFS_DOWN) = ulOptions;
    At<ULONG>(_apubText[BTN_OPTIONS], OFS_UP) = ulSingle;
    At<ULONG>(_apubText[BTN_OPTIONS], OFS_DOWN) = ulQuit;
    At<ULONG>(_apubText[BTN_QUIT], OFS_UP) = ulOptions;
    At<ULONG>(_apubText[BTN_QUIT], OFS_DOWN) = ulSingle;
    At<ULONG>(_apubText[BTN_SINGLE], OFS_UP) = ulQuit;
    for (INDEX b = BTN_NETWORK; b <= BTN_HIGHSCORE; b++) {
      FLOAT *pf = &At<FLOAT>(_apubText[b], OFS_BOX);
      pf[0] = pf[2] = -2.0f;   // (off the screen - left of it)
      pf[1] = pf[3] = -2.0f;
      At<BOOL>(_apubText[b], OFS_ENABLED) = FALSE;
    }
  } else {
    // (all but their tip and their text - strings of Sam's own, the update's button's made anew since)
    UpdateAway();
    for (INDEX b = 0; b < BTN_COUNT; b++) {
      memcpy(_apubText[b] + OFS_BOX, _aubWas[b], OFS_TIP - OFS_BOX);
      memcpy(_apubText[b] + OFS_LEFT, _aubWas[b] + (OFS_LEFT - OFS_BOX), -4 - OFS_LEFT);
    }
  }
};

// (a picture 9-sliced into a box: its corners each a quarter of it - ULTRAKILL's rounded sprites - drawn fC px wide)
static void Draw9(const CDrawPort *pdp, CTextureObject &to, const PIXaabbox2D &box, FLOAT fC, FLOAT fCornerOf83, COLOR col) {
  CTextureData *ptd = (CTextureData *)to.GetData();
  if (ptd == NULL) return;
  const MEX mW = ptd->GetWidth(), mH = ptd->GetHeight();
  const MEX mCx = MEX(mW * fCornerOf83 / 83.0f), mCy = MEX(mH * fCornerOf83 / 83.0f);
  const PIX c = PIX(Min(fC, Min((FLOAT)box.Size()(1), (FLOAT)box.Size()(2)) * 0.5f));
  const PIX ax[4] = { box.Min()(1), box.Min()(1) + c, box.Max()(1) - c, box.Max()(1) };
  const PIX ay[4] = { box.Min()(2), box.Min()(2) + c, box.Max()(2) - c, box.Max()(2) };
  const MEX au[4] = { 0, mCx, mW - mCx, mW };
  const MEX av[4] = { 0, mCy, mH - mCy, mH };
  for (INDEX j = 0; j < 3; j++) {
    for (INDEX i = 0; i < 3; i++) {
      if (ax[i + 1] <= ax[i] || ay[j + 1] <= ay[j]) continue;
      pdp->PutTexture(&to, PIXaabbox2D(PIX2D(ax[i], ay[j]), PIX2D(ax[i + 1], ay[j + 1])),
        MEXaabbox2D(MEX2D(au[i], av[j]), MEX2D(au[i + 1], av[j + 1])), col);
    }
  }
};

// (text in ULTRAKILL's font at its middle pixMidY, fCap px high capitals - centred on pixX (iAlign 0), from it (-1) or
// up to it (+1); its decorations parsed as the drawport would (iMode -2: none) - the drawport's font put back)
static void PutVCR(const CDrawPort *pdp, const CTString &str, PIX pixX, PIX pixMidY, FLOAT fCap, COLOR col,
  INDEX iAlign = 0, INDEX iMode = 0, FLOAT fSpacing) {
  CDrawPort *pdpW = const_cast<CDrawPort *>(pdp);
  CFontData *pfdWas = pdpW->dp_FontData;
  const PIX pixSpacingWas = pdpW->dp_pixTextCharSpacing, pixLineWas = pdpW->dp_pixTextLineSpacing;
  const FLOAT fScalingWas = pdpW->dp_fTextScaling, fAspectWas = pdpW->dp_fTextAspect;
  const INDEX iModeWas = pdpW->dp_iTextMode;
  const FLOAT fScale = fCap / FONT_CAP;
  // (the engine's text binds a font's texture, but doesn't upload it - Sam's are by then, ours not: a clear dot of it
  // drawn first does - without it each letter came out a solid cell)
  pdp->PutTexture(&_toFontTex, PIXaabbox2D(PIX2D(0, 0), PIX2D(1, 1)), C_WHITE | 0x00);
  pdpW->dp_FontData = &_fdVCR;
  pdpW->dp_pixTextCharSpacing = PIX(floorf(fSpacing * fScale + 0.5f));
  pdpW->dp_pixTextLineSpacing = 0;
  pdpW->dp_fTextScaling = fScale;
  pdpW->dp_fTextAspect = 1.0f;
  pdpW->dp_iTextMode = iMode;
  const PIX pixY = PIX(pixMidY - FONT_MID * fScale);
  if (iAlign == 0) (pdp->*_pPutTextC)(str, pixX, pixY, col);
  else if (iAlign > 0) (pdp->*_pPutTextR)(str, pixX, pixY, col);
  else (pdp->*_pPutText)(str, pixX, pixY, col);
  pdpW->dp_FontData = pfdWas;
  pdpW->dp_pixTextCharSpacing = pixSpacingWas;
  pdpW->dp_pixTextLineSpacing = pixLineWas;
  pdpW->dp_fTextScaling = fScalingWas;
  pdpW->dp_fTextAspect = fAspectWas;
  pdpW->dp_iTextMode = iModeWas;
};


// --- The main menu alive, as ULTRAKILL's (its scene's data and its code's numbers - D-024; docs/notes/ultrakill-menu.md):
// its BackgroundSwapper - the circuit (0.25 grey, its tile a third of its rect each way, crawling up: its ScrollUIImage
// 0.1 of a tile a second) 5 s; nothing 0.1 s; its code (0.25 grey, a line more each 0.1 s - TextAppearByLines) with V1's
// statuses (0.5 grey, a letter each 0.015 s and its cursor - ScrollingText) 5 s; nothing 0.1 s; again. V1 over it; its
// left side's lines on black, each in its turn (its LeftSide's ObjectActivateInSequence: the logo, its two lines, then
// its buttons - 0.05 s apart). The owner, 2026-10-22: "ULTRAKILL's menu is animated - right now".
static const double ALIVE_CIRCUIT = 5.0, ALIVE_GAP = 0.1, ALIVE_TEXT = 5.0;
static const double ALIVE_CYCLE = ALIVE_CIRCUIT + ALIVE_GAP + ALIVE_TEXT + ALIVE_GAP;
static const FLOAT ALIVE_SPACING = -11.4f;   // (its texts' step: 0.86 of a capital - its live shot - ours 0.92)
static const FLOAT CAP_EM = 0.667f, MID_EM = 0.45f;   // (VCR's capitals 2/3 of its size; their middle under a line's top)
static double _tmMainAlive = -100.0;
static INDEX _iMainAliveFrame = -100;
static ULONG _ctAliveFrames = 0;

// (its canvas to the screen)
static FLOAT AX(const CDrawPort *pdp, FLOAT x) {
  return pdp->GetWidth() * 0.5f + (x - 640.0f) * 1.5f * MenuScale(pdp);
};
static FLOAT AY(const CDrawPort *pdp, FLOAT y) { return MenuY(pdp, y * 1.5f); };

// (the logo's box: its Title's rect - its Image keeps its picture's aspect, in its middle (preserveAspect); without its
// scene's data, its place seen at 1920x1080: 127.5 px right of the left, 105 down, 871 x 144)
static PIXaabbox2D LogoBox(const CDrawPort *pdp, FLOAT fAspect) {
  FLOAT fL, fT, fW, fH;
  if (_bTitle) {
    fL = AX(pdp, _afTitle[0]);
    fT = AY(pdp, _afTitle[1]);
    fW = AX(pdp, _afTitle[2]) - fL;
    fH = AY(pdp, _afTitle[3]) - fT;
  } else {
    const FLOAT s = MenuScale(pdp);
    fL = pdp->GetWidth() * 0.5f - 832.5f * s;
    fT = MenuY(pdp, 105.0f);
    fW = 871.2f * s;
    fH = 144.0f * s;
  }
  if (fW > fH * fAspect) {
    fL += (fW - fH * fAspect) * 0.5f;
    fW = fH * fAspect;
  } else {
    fT += (fH - fW / fAspect) * 0.5f;
    fH = fW / fAspect;
  }
  return PIXaabbox2D(PIX2D(PIX(fL + 0.5f), PIX(fT + 0.5f)), PIX2D(PIX(fL + fW + 0.5f), PIX(fT + fH + 0.5f)));
};

// (a line of its text at its place - its middle under its top; on black first, its <mark>; a cursor after it)
static void AliveLine(const CDrawPort *pdp, const MenuText &mt, const CTString &str, FLOAT fTop, BOOL bCursor) {
  const FLOAT s = MenuScale(pdp) * 1.5f;
  const FLOAT fCap = mt.fEm * CAP_EM * s, fScale = fCap / FONT_CAP;
  const FLOAT fAdvance = 32.0f * fScale + floorf(ALIVE_SPACING * fScale + 0.5f);
  const FLOAT fMid = AY(pdp, fTop + mt.fEm * MID_EM);
  const INDEX ctChars = str.Length() + (bCursor ? 1 : 0);
  const FLOAT fW = ctChars * fAdvance;
  FLOAT fL = AX(pdp, mt.fX);
  if (mt.chH == 'R') fL -= fW;
  else if (mt.chH == 'C') fL -= fW * 0.5f;
  const COLOR col = RGBToColor(UBYTE(mt.fGrey * 255.0f), UBYTE(mt.fGrey * 255.0f), UBYTE(mt.fGrey * 255.0f)) | 0xFF;
  if (mt.bMark && ctChars > 0) {
    const FLOAT fPad = 0.1f * mt.fEm * s, fHalf = mt.fPitch * s * 0.5f;
    (pdp->*_pFill)(PIX(fL - fPad), PIX(fMid - fHalf), PIX(fW + 2 * fPad), PIX(2 * fHalf), C_BLACK | 0xFF);
  }
  if (str != "") PutVCR(pdp, str, PIX(fL), PIX(fMid), fCap, col, -1, -2, ALIVE_SPACING);
  if (bCursor) {
    const FLOAT fX = fL + str.Length() * fAdvance;
    (pdp->*_pFill)(PIX(fX), PIX(fMid - fCap * 0.75f), PIX(fAdvance * 0.9f), PIX(fCap * 1.5f), col);
  }
};

// (its code: a line more each delay, the first at once)
static void AliveCode(const CDrawPort *pdp, const MenuText &mt, double t) {
  const INDEX ct = Min((INDEX)mt.astrLines.size(), (INDEX)floor(t / mt.fDelay) + 1);
  for (INDEX i = 0; i < ct; i++) AliveLine(pdp, mt, mt.astrLines[i], mt.fY + i * mt.fPitch, FALSE);
};

// (a status: a letter each delay - its line ends and spaces too - its cursor after them while it types)
static void AliveTyped(const CDrawPort *pdp, const MenuText &mt, double t) {
  INDEX ctLeft = (INDEX)floor(t / mt.fDelay);
  INDEX ctAll = 0;
  for (size_t i = 0; i < mt.astrLines.size(); i++) ctAll += mt.astrLines[i].Length() + 1;
  const BOOL bTyping = ctLeft < ctAll - 1;
  for (size_t i = 0; i < mt.astrLines.size() && ctLeft > 0; i++) {
    const CTString &strLine = mt.astrLines[i];
    const INDEX ct = Min(ctLeft, strLine.Length());
    CTString strPart = strLine;
    strPart.TrimRight(ct);
    ctLeft -= strLine.Length() + 1;
    const BOOL bHere = bTyping && (ctLeft < 0 || i + 1 == mt.astrLines.size());
    AliveLine(pdp, mt, strPart, mt.fY + i * mt.fPitch, bHere);
    if (bHere) break;
  }
};

static BOOL DrawMainAlive(const CDrawPort *pdp) {
  if (!_bAlive || !us_bMenuOpen) return FALSE;
  const double tmNow = RealNow();
  // (the main menu come up - not drawn the frame before: its backdrop from its start, the circuit first)
  if (_iMainAliveFrame < _iFrame - 1) _tmMainAlive = tmNow;
  _iMainAliveFrame = _iFrame;
  _ctAliveFrames++;
  const double t = tmNow - _tmMainAlive, tCycle = fmod(t, ALIVE_CYCLE);
  (pdp->*_pFill)(0, 0, pdp->GetWidth(), pdp->GetHeight(), C_BLACK | 0xFF);
  if (tCycle < ALIVE_CIRCUIT) {
    // (the circuit's tiles crawling up - as long as it's been shown, every cycle's)
    const double tShown = floor(t / ALIVE_CYCLE) * ALIVE_CIRCUIT + tCycle;
    const FLOAT fTW = (_afCircuit[2] - _afCircuit[0]) / 3.0f, fTH = (_afCircuit[3] - _afCircuit[1]) / 3.0f;
    const FLOAT fUp = (FLOAT)fmod(0.1 * tShown, 1.0) * fTH;
    for (INDEX j = -1; j <= 3; j++) {
      for (INDEX i = 0; i < 3; i++) {
        const FLOAT x = _afCircuit[0] + i * fTW, y = _afCircuit[1] + j * fTH - fUp;
        const PIXaabbox2D box(PIX2D(PIX(AX(pdp, x)), PIX(AY(pdp, y))), PIX2D(PIX(AX(pdp, x + fTW)), PIX(AY(pdp, y + fTH))));
        if (box.Max()(2) < 0 || box.Min()(2) > pdp->GetHeight()) continue;
        (pdp->*_pPutTexture)(&_toCircuitTile, box, 0x404040FF);
      }
    }
  } else if (tCycle >= ALIVE_CIRCUIT + ALIVE_GAP && tCycle < ALIVE_CYCLE - ALIVE_GAP) {
    const double tText = tCycle - ALIVE_CIRCUIT - ALIVE_GAP;
    for (size_t i = 0; i < _amt.size(); i++) {
      if (_amt[i].strKind == "code") AliveCode(pdp, _amt[i], tText);
      else if (_amt[i].strKind == "status") AliveTyped(pdp, _amt[i], tText);
    }
  }
  (pdp->*_pPutTexture)(&_toV1, PIXaabbox2D(PIX2D(PIX(AX(pdp, _afV1[0])), PIX(AY(pdp, _afV1[1]))),
    PIX2D(PIX(AX(pdp, _afV1[2])), PIX(AY(pdp, _afV1[3])))), C_WHITE | 0xFF);
  // (its left side's lines, each in its turn - bottom-aligned ones up from their box's foot)
  for (size_t i = 0; i < _amt.size(); i++) {
    const MenuText &mt = _amt[i];
    if (mt.strKind != "left" || t < mt.fDelay) continue;
    const INDEX ct = (INDEX)mt.astrLines.size();
    for (INDEX k = 0; k < ct; k++) {
      const FLOAT fTop = mt.chV == 'B' ? mt.fY - (ct - k) * mt.fPitch : mt.fY + k * mt.fPitch;
      AliveLine(pdp, mt, mt.astrLines[k], fTop, FALSE);
    }
  }
  return TRUE;
};

// A slider as ULTRAKILL's (Sam's: a box, its bar filled, its percentage in its middle - all drawn by then): its percentage's
// text tells its box (its middle; the last fill this frame, on its line, its start and height) - drawn over: black, a
// rounded frame, its part hatched, a handle at it, its percentage after it.
static BOOL DrawSlider(const CDrawPort *pdp, const CTString &strText, PIX pixX0, PIX pixY0, COLOR col) {
  if (!_bSet || !_bFrames || !_bHatch || !_bFont || pdp != _pdpFill || _iFillFrame != _iFrame) return FALSE;
  const INDEX ct = strText.Length();
  if (ct < 2 || ct > 4 || strText.str_String[ct - 1] != '%') return FALSE;
  for (INDEX i = 0; i < ct - 1; i++) if (strText.str_String[i] < '0' || strText.str_String[i] > '9') return FALSE;
  if (!MenuFont(pdp->dp_FontData)) return FALSE;
  const FLOAT fLine = pdp->dp_FontData->fd_pixCharHeight * pdp->dp_fTextScaling;
  const FLOAT fMid = pixY0 + fLine * 0.5f;
  if (Abs(fMid - (_pixFillJ + _pixFillH * 0.5f)) > _pixFillH + 4) return FALSE;
  const PIX pixW = 2 * (pixX0 - _pixFillI) + 2, pixH = _pixFillH + 2;
  if (pixW < 20) return FALSE;
  const PIX pixL = _pixFillI - 1, pixT = _pixFillJ - 1;
  const FLOAT fFactor = Clamp(atoi(strText.str_String) / 100.0f, 0.0f, 1.0f);
  const FLOAT s = pdp->GetHeight() / 1080.0f;
  // (Sam's drawn over)
  (pdp->*_pFill)(pixL - 3, pixT - 3, pixW + 6, pixH + 6, C_BLACK | 0xFF);
  BOOL bSelected, bDisabled;
  Kind(col, bSelected, bDisabled);
  const COLOR colLine = bDisabled ? (0x606060FF) : (C_WHITE | 0xFF);
  const PIXaabbox2D box(PIX2D(pixL, pixT), PIX2D(pixL + pixW, pixT + pixH));
  const FLOAT fC = Min(8.0f * s, pixH * 0.45f);
  Draw9(pdp, _toFrame, box, fC, 41.0f, colLine);
  // (its part: hatched, inside the frame)
  const PIX pixIn = PIX(Max(3.0f * s, 2.0f));
  const PIX pixFillR = pixL + pixIn + PIX((pixW - 2 * pixIn) * fFactor);
  if (pixFillR > pixL + pixIn) {
    CTextureData *ptd = (CTextureData *)_toHatch.GetData();
    const FLOAT fTexel = ptd != NULL ? ptd->GetWidth() / 32.0f : 1.0f;
    const PIXaabbox2D boxIn(PIX2D(pixL + pixIn, pixT + pixIn), PIX2D(pixFillR, pixT + pixH - pixIn));
    pdp->PutTexture(&_toHatch, boxIn, MEXaabbox2D(MEX2D(0, 0),
      MEX2D(MEX(boxIn.Size()(1) * fTexel), MEX(boxIn.Size()(2) * fTexel))), colLine);
  }
  // (its handle: a filled block at its value)
  const PIX pixHandleW = PIX(pixH * 0.9f);
  const PIX pixHL = Clamp(PIX(pixFillR - pixHandleW / 2), pixL, pixL + pixW - pixHandleW);
  Draw9(pdp, _toFill, PIXaabbox2D(PIX2D(pixHL, pixT), PIX2D(pixHL + pixHandleW, pixT + pixH)), fC, 37.0f,
    bSelected ? (C_WHITE | 0xFF) : colLine);
  // (its percentage at its right end, inside - Sam's slider reaches the screen's edge)
  PutVCR(pdp, strText, PIX(pixL + pixW - 14.0f * s), PIX(fMid), fLine * 0.6f, colLine, +1, 0);
  return TRUE;
};

// The new game's screen as ULTRAKILL's difficulty select: its title noted (the frame it was drawn in - the difficulties
// laid out, the backdrop's V1 dim) and, drawn with it, a framed panel on the right - the focused difficulty's
// "--NAME--" and its tip typed out, as ULTRAKILL's info panel. Its name and tip read off its button (its mg_strText and
// mg_strTip - Sam shows a tip only for a button under the mouse); his tip at the bottom not drawn there.
static CTString _strDiffName = "", _strDiffTip = "";
// (the panel's text now and since when: it's typed out)
static CTString _strPanelName = "", _strPanelText = "";
static CTimerValue _tvPanel;

// (ours instead of Sam's one-line tips: Mods\UltraSam\Text\Difficulties.txt - "[NAME]", then its lines, an empty one
// between paragraphs; read once)
static std::vector<std::pair<CTString, CTString> > _aDiffTexts;
static BOOL _bDiffTextsRead = FALSE;

static void ReadDiffTexts(void) {
  _bDiffTextsRead = TRUE;
  FILE *f = fopen((_fnmApplicationPath + "Mods\\UltraSam\\Text\\Difficulties.txt").str_String, "r");
  if (f == NULL) return;
  char achLine[512];
  while (fgets(achLine, sizeof(achLine), f) != NULL) {
    size_t ct = strlen(achLine);
    while (ct > 0 && (achLine[ct - 1] == '\n' || achLine[ct - 1] == '\r')) achLine[--ct] = 0;
    if (achLine[0] == ';') continue;
    if (achLine[0] == '[' && ct > 2 && achLine[ct - 1] == ']') {
      achLine[ct - 1] = 0;
      _aDiffTexts.push_back(std::make_pair(CTString(achLine + 1), CTString("")));
      continue;
    }
    if (_aDiffTexts.empty()) continue;
    CTString &str = _aDiffTexts.back().second;
    if (str == "" && ct == 0) continue;
    str += CTString(achLine) + "\n";
  }
  fclose(f);
  // (no paragraphs' ends left trailing)
  for (size_t i = 0; i < _aDiffTexts.size(); i++) {
    CTString &str = _aDiffTexts[i].second;
    while (str.Length() > 0 && str.str_String[str.Length() - 1] == '\n') str.TrimRight(str.Length() - 1);
  }
};

static CTString DiffText(const CTString &strName, const CTString &strSams) {
  if (!_bDiffTextsRead) ReadDiffTexts();
  for (size_t i = 0; i < _aDiffTexts.size(); i++) {
    if (_aDiffTexts[i].first == strName && _aDiffTexts[i].second != "") return _aDiffTexts[i].second;
  }
  return strSams;
};

// (a framed panel on the right, under the screen's title: a name, and a text typed out below it. bMain: the main menu's - V1 stands
// behind it: darker, and clear of the buttons beside it)
static void DrawPanel(const CDrawPort *pdp, const CTString &strName, const CTString &strText, BOOL bMain = FALSE);

static void DrawDifficultyPanel(const CDrawPort *pdp) {
  // (the focused one - none: the last one kept)
  for (INDEX b = 0; b < DF_COUNT && _bDF; b++) {
    if (!At<BOOL>(_apubDF[b], OFS_BOX + 28)) continue;
    const CTString strName = *(const char **)_apubDF[b];
    const CTString strTip = DiffText(strName, *(const char **)(_apubDF[b] + OFS_BOX + 36));
    _strDiffName = strName;
    _strDiffTip = strTip;
  }
  if (_strDiffName != "") DrawPanel(pdp, _strDiffName, _strDiffTip);
};

static void DrawPanel(const CDrawPort *pdp, const CTString &strName, const CTString &strText, BOOL bMain) {
  if (strName != _strPanelName || strText != _strPanelText) {
    _strPanelName = strName;
    _strPanelText = strText;
    _tvPanel = _pTimer->GetHighPrecisionTimer();
  }
  const FLOAT fW = (FLOAT)pdp->GetWidth(), s = MenuScale(pdp), fL = fW * 0.5f - (bMain ? 155.0f : 200.0f) * s;
  const PIXaabbox2D box(PIX2D(PIX(fL), PIX(MenuY(pdp, 300.0f))), PIX2D(PIX(fL + 1000.0f * s), PIX(MenuY(pdp, 800.0f))));
  (pdp->*_pFill)(box.Min()(1), box.Min()(2), box.Size()(1), box.Size()(2), bMain ? 0x000000F0 : 0x000000C0);
  Draw9(pdp, _toFrame, box, 17.0f * s, 41.0f, C_WHITE | 0xFF);
  PutVCR(pdp, CTString("--") + strName + "--", box.Center()(1), PIX(box.Min()(2) + 60.0f * s), 30.0f * s,
    C_WHITE | 0xFF, 0, 0);
  // (typed: a letter each 0.012 s - its writing cursor after; wrapped at the panel's width)
  const CTString strTip = strText.Undecorated();
  const FLOAT fCap = 18.0f * s;
  const INDEX ctShown = Min(strTip.Length(), (INDEX)((_pTimer->GetHighPrecisionTimer() - _tvPanel).GetSeconds() / 0.012));
  const INDEX ctPerLine = Max((INDEX)8, (INDEX)((box.Size()(1) - 80.0f * s) / ((32.0f + FONT_SPACING) * (fCap / FONT_CAP))));
  CTString strShown = strTip;
  strShown.TrimRight(ctShown);
  INDEX iLine = 0;
  const char *pch = strShown.str_String;
  while (*pch != 0 && iLine < 14) {
    // (a line: up to its width or its line's end, broken at its last space)
    INDEX ct = 0;
    while (pch[ct] != 0 && pch[ct] != '\n') ct++;
    if (ct == 0 && *pch == '\n') {
      pch++;
      iLine++;
      continue;
    }
    if (ct > ctPerLine) {
      ct = ctPerLine;
      while (ct > 0 && pch[ct] != ' ') ct--;
      if (ct == 0) ct = ctPerLine;
    }
    char achLine[256];
    strncpy(achLine, pch, Min(ct, (INDEX)255));
    achLine[Min(ct, (INDEX)255)] = 0;
    CTString strLine = achLine;
    const BOOL bLast = pch[ct] == 0 || pch[ct + 1] == 0;
    if (bLast && ctShown < strTip.Length()) strLine += "_";
    PutVCR(pdp, strLine, PIX(box.Min()(1) + 40.0f * s), PIX(box.Min()(2) + (130.0f + 30.0f * iLine) * s), fCap,
      C_WHITE | 0xFF, -1, 0);
    pch += ct;
    while (*pch == ' ') pch++;
    if (*pch == '\n') pch++;
    iLine++;
  }
};

static BOOL NewGameText(const CDrawPort *pdp, const CTString &strText, PIX pixX0, PIX pixY0, COLOR col) {
  if (!_bSet || !_bFont || !_bFrames) return FALSE;
  if (strText == "NEW GAME" && pdp->dp_FontData != _pfdBig && MenuFont(pdp->dp_FontData)) {
    _iNewGameFrame = _iFrame;
    if (_bDF) DrawDifficultyPanel(pdp);
    return FALSE;
  }
  // (its tips at the bottom: in the panel instead)
  if (_iNewGameFrame != _iFrame || pixY0 < pdp->GetHeight() * 0.85f || !_bDF) return FALSE;
  for (INDEX b = 0; b < DF_COUNT; b++) {
    if (strText == *(const char **)(_apubDF[b] + OFS_BOX + 36)) return TRUE;
  }
  return FALSE;
};

// (one of the main menu's buttons left - its text drawn now at its box: ULTRAKILL's button drawn instead; FALSE if not one)
static BOOL DrawButton(const CDrawPort *pdp, const CTString &strText, PIX pixX0, PIX pixY0) {
  if (!_bSet || _iButtons != 1 || !_bFrames || !_bFont) return FALSE;
  static const INDEX aiLeft[4] = { BTN_SINGLE, BTN_OPTIONS, BTN_QUIT, BTN_UPDATE };
  for (INDEX k = 0; k < (_bUpdate ? 4 : 3); k++) {
    UBYTE *pub = _apubText[aiLeft[k]];
    if (strText != At<CTString>(pub, 0)) continue;
    const FLOAT *pf = &At<FLOAT>(pub, OFS_BOX);
    const FLOAT fW = (FLOAT)pdp->GetWidth(), fH = (FLOAT)pdp->GetHeight();
    PIXaabbox2D box(PIX2D(PIX(pf[0] * fW), PIX(pf[1] * fH)), PIX2D(PIX(pf[2] * fW), PIX(pf[3] * fH)));
    // (its own: the text centred on the box, the box around its line - another menu's same word isn't)
    if (Abs(pixX0 - box.Center()(1)) > 2 || pixY0 < box.Min()(2) - 2 || pixY0 > box.Max()(2)) continue;
    const FLOAT s = MenuScale(pdp);
    const BOOL bFocused = At<BOOL>(pub, OFS_BOX + 28);
    // (its border 5 px at 1080p: the sprite's 12 of its 41-px corner; the selected one filled white, its text black)
    const PIX2D vMid = box.Center();
    ScreenNamed("");
    FLOAT fText;
    if (k == 3 ? !OpenUpdate(box, fText) : !OpenBox(pdp, box, fText)) return TRUE;
    const FLOAT fPart = k == 3 ? update::Part() : -1.0f;
    if (fPart >= 0.0f) {
      // (the update under way: as much of it filled as is done, lit or not)
      const PIX pixIn = PIX(9.0f * s), pixW = PIX((box.Size()(1) - 2 * pixIn) * fPart);
      (pdp->*_pFill)(box.Min()(1) + pixIn, box.Min()(2) + pixIn, box.Size()(1) - 2 * pixIn, box.Size()(2) - 2 * pixIn, 0x000000C0);
      if (pixW > 0) {
        Draw9(pdp, _toFill, PIXaabbox2D(PIX2D(box.Min()(1) + pixIn, box.Min()(2) + pixIn),
          PIX2D(box.Min()(1) + pixIn + pixW, box.Max()(2) - pixIn)), 11.0f * s, 37.0f, bFocused ? 0x707070FF : 0x404040FF);
      }
      Draw9(pdp, _toFrame, box, 17.0f * s, 41.0f, C_WHITE | 0xFF);
      if (fText > 0.0f) PutVCR(pdp, strText, PIX(vMid(1)), PIX(vMid(2)), 25.0f * s * fText, C_WHITE | 0xFF);
      if (bFocused) DrawPanel(pdp, update::Title(), update::Text(), TRUE);
      return TRUE;
    }
    if (bFocused) Draw9(pdp, _toFill, box, 17.0f * s, 37.0f, C_WHITE | 0xFF);
    else Draw9(pdp, _toFrame, box, 17.0f * s, 41.0f, C_WHITE | 0xFF);
    if (k == 3 && bFocused) DrawPanel(pdp, update::Title(), update::Text(), TRUE);
    if (fText > 0.0f) {
      PutVCR(pdp, strText, PIX(vMid(1)), PIX(vMid(2)), 25.0f * s * fText, bFocused ? (C_BLACK | 0xFF) : (C_WHITE | 0xFF));
    }
    return TRUE;
  }
  return FALSE;
};

// (ULTRAKILL's buttons, seen at 1920x1080: 630x104, from 127 px right of the left, the first 432 px down, 112 apart -
// kept from the screen's middle, sized by its canvas)
static void LayOut(CDrawPort *pdp) {
  if (pdp == NULL || _iButtons != 1) return;
  const FLOAT fW = (FLOAT)pdp->GetWidth(), fH = (FLOAT)pdp->GetHeight();
  if (fW <= 0 || fH <= 0) return;
  const FLOAT s = MenuScale(pdp);
  static const INDEX aiLeft[4] = { BTN_SINGLE, BTN_OPTIONS, BTN_QUIT, BTN_UPDATE };
  for (INDEX k = 0; k < (_bUpdate ? 4 : 3); k++) {
    FLOAT *pf = &At<FLOAT>(_apubText[aiLeft[k]], OFS_BOX);
    const FLOAT fL = fW * 0.5f - 833.0f * s, fT = MenuY(pdp, 432.0f + 112.0f * k);
    pf[0] = fL / fW;
    pf[1] = fT / fH;
    pf[2] = (fL + 630.0f * s) / fW;
    pf[3] = (fT + 104.0f * s) / fH;
  }
};

// (the single player menu: TECHNOLOGY TEST and PLAYERS AND CONTROLS off the screen and out of its ring, GAME OPTIONS
// right under LOAD - or under TRAINING, when that one's there)
static void SinglePlayer(void) {
  if (!_bSP) return;
  for (INDEX b = SP_TECHTEST; b <= SP_PLAYERS; b++) {
    FLOAT *pf = &At<FLOAT>(_apubSP[b], OFS_BOX);
    pf[0] = pf[1] = pf[2] = pf[3] = -2.0f;
    At<BOOL>(_apubSP[b], OFS_ENABLED) = FALSE;
  }
  const ULONG ulTraining = (ULONG)_apubSP[SP_TRAINING] - _ulBase, ulOptions = (ULONG)_apubSP[SP_OPTIONS] - _ulBase;
  const INDEX bAbove = At<ULONG>(_apubSP[SP_LOAD], OFS_DOWN) == ulTraining ? SP_TRAINING : SP_LOAD;
  At<ULONG>(_apubSP[bAbove], OFS_DOWN) = ulOptions;
  At<ULONG>(_apubSP[SP_OPTIONS], OFS_UP) = (ULONG)_apubSP[bAbove] - _ulBase;
  const FLOAT *pfA = &At<FLOAT>(_apubSP[bAbove], OFS_BOX);
  FLOAT *pfO = &At<FLOAT>(_apubSP[SP_OPTIONS], OFS_BOX);
  const FLOAT fRow = pfA[3] - pfA[1];
  pfO[0] = pfA[0];
  pfO[2] = pfA[2];
  pfO[1] = pfA[3];
  pfO[3] = pfA[3] + fRow;
};

// (the game's menu: RECORD DEMO and HIGH SCORES off the screen and out of its ring, OPTIONS, STOP GAME and QUIT moved up
// under SAVE)
static void InGame(void) {
  if (!_bIG) return;
  const FLOAT *pfS = &At<FLOAT>(_apubIG[IG_SAVE], OFS_BOX);
  const FLOAT fRow = pfS[3] - pfS[1];
  if (fRow <= 0.0f) return;
  for (INDEX b = IG_DEMO; b <= IG_HIGHSCORE; b++) {
    FLOAT *pf = &At<FLOAT>(_apubIG[b], OFS_BOX);
    pf[0] = pf[1] = pf[2] = pf[3] = -2.0f;
    At<BOOL>(_apubIG[b], OFS_ENABLED) = FALSE;
  }
  At<ULONG>(_apubIG[IG_SAVE], OFS_DOWN) = (ULONG)_apubIG[IG_OPTIONS] - _ulBase;
  At<ULONG>(_apubIG[IG_OPTIONS], OFS_UP) = (ULONG)_apubIG[IG_SAVE] - _ulBase;
  for (INDEX k = 0; k < 3; k++) {
    FLOAT *pf = &At<FLOAT>(_apubIG[IG_OPTIONS + k], OFS_BOX);
    pf[0] = pfS[0];
    pf[2] = pfS[2];
    pf[1] = pfS[3] + fRow * k;
    pf[3] = pfS[3] + fRow * (k + 1);
  }
};

// The new game's difficulties: three of Sam's six - TOURIST, NORMAL, SERIOUS -, the rest off the screen and out of their
// ring, the style on or not. Sam's screen shows and links all of his again each time it opens: done each frame.
// With the style, where ULTRAKILL's stand - its left side, under where its title would be: 520x70 at 1080p from 127 px
// right of the left, the first 300 px down, 86 apart; without it, Sam's first three rows
static void Difficulties(CDrawPort *pdp) {
  if (!_bDF || pdp == NULL) return;
  const FLOAT fW = (FLOAT)pdp->GetWidth(), fH = (FLOAT)pdp->GetHeight();
  if (fW <= 0 || fH <= 0) return;
  for (INDEX b = 0; b < DF_COUNT; b++) {
    if (b == DF_KEPT[0] || b == DF_KEPT[1] || b == DF_KEPT[2]) continue;
    FLOAT *pf = &At<FLOAT>(_apubDF[b], OFS_BOX);
    pf[0] = pf[1] = pf[2] = pf[3] = -2.0f;
    At<BOOL>(_apubDF[b], OFS_ENABLED) = FALSE;
  }
  const FLOAT s = MenuScale(pdp);
  for (INDEX k = 0; k < 3; k++) {
    UBYTE *pub = _apubDF[DF_KEPT[k]];
    At<ULONG>(pub, OFS_UP) = (ULONG)_apubDF[DF_KEPT[(k + 2) % 3]] - _ulBase;
    At<ULONG>(pub, OFS_DOWN) = (ULONG)_apubDF[DF_KEPT[(k + 1) % 3]] - _ulBase;
    FLOAT *pf = &At<FLOAT>(pub, OFS_BOX);
    if (!_bSet) {
      memcpy(pf, _afDFRow[k], sizeof(_afDFRow[k]));
      continue;
    }
    const FLOAT fL = fW * 0.5f - 833.0f * s, fT = MenuY(pdp, 300.0f + 86.0f * k);
    pf[0] = fL / fW;
    pf[1] = fT / fH;
    pf[2] = (fL + 520.0f * s) / fW;
    pf[3] = (fT + 70.0f * s) / fH;
  }
};

// The mod's settings a step nearer (the owner, 2027-01-01, a shot of OPTIONS: "can you bring UltraSam's panel nearer, into this
// menu?"): NETWORK CONNECTION - no network game in the mod, NETWORK away from the main menu on his word - is ULTRASAM, the
// first row, the one lit as OPTIONS opens; the three above it a row down. Our page at once (D-032), its title ours, BACK to
// OPTIONS; ADVANCED OPTIONS lists it as before. Sam opens a page by one function of his exe (CVarMenu::ChangeTo: its title,
// its file, its menu's name), which we have no name for; found by what ADVANCED OPTIONS does: its function sets the one to
// be called with a page chosen from its list (mov [esi+4Ch], imm32 - the only number in it that's a place in his code), and
// that one calls ChangeTo (the only call by a relative address in it). Any doubt - NETWORK CONNECTION stays.
typedef void (*CChangeToPage)(const CTString &strTitle, const CTFileName &fnmPage, const CTString &strMenu);
static CChangeToPage _pfnChangeToPage = NULL;
static CActivated _pfnNetwork = NULL;      // (NETWORK CONNECTION's own, put back as the plugin ends; NULL - not ours now)
static ULONG _ctPages = 0;

// (an address in his exe's code: its executable section)
static BOOL InCode(ULONG ul) {
  if (!InExe(ul)) return FALSE;
  const UBYTE *pub = (const UBYTE *)GetModuleHandleA(NULL);
  const IMAGE_NT_HEADERS *pnt = (const IMAGE_NT_HEADERS *)(pub + ((const IMAGE_DOS_HEADER *)pub)->e_lfanew);
  const IMAGE_SECTION_HEADER *psh = IMAGE_FIRST_SECTION(pnt);
  for (INDEX i = 0; i < pnt->FileHeader.NumberOfSections; i++) {
    const ULONG ulLo = (ULONG)pub + psh[i].VirtualAddress;
    if ((psh[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) && ul >= ulLo && ul < ulLo + psh[i].Misc.VirtualSize) return TRUE;
  }
  return FALSE;
};

// (the one place in his code a function names - by a call, or by a number it puts into an object; 0: none, or more than one)
static ULONG PlaceNamed(ULONG ulFunc, INDEX ctBytes, BOOL bCall) {
  if (!InCode(ulFunc) || !InCode(ulFunc + ctBytes + 16)) return 0;
  const UBYTE *pub = (const UBYTE *)ulFunc;
  ULONG ulFound = 0;
  for (INDEX i = 0; i < ctBytes; i++) {
    // (its end: a ret, and what fills the room up to the next one)
    if (pub[i] == 0xC3 && (pub[i + 1] == 0x90 || pub[i + 1] == 0xCC)) break;
    ULONG ul = 0;
    if (bCall) {
      if (pub[i] == 0xE8) ul = ulFunc + i + 5 + *(const ULONG *)(pub + i + 1);
    } else if (pub[i] == 0xC7 && (pub[i + 1] & 0x38) == 0 && (pub[i + 1] & 7) != 4) {
      // (mov dword ptr [register + 8 or 32 bits], imm32)
      const UBYTE ubMod = pub[i + 1] >> 6;
      if (ubMod == 1) ul = *(const ULONG *)(pub + i + 3);
      else if (ubMod == 2) ul = *(const ULONG *)(pub + i + 6);
    }
    if (ul == 0 || !InCode(ul)) continue;
    if (ulFound != 0 && ulFound != ul) return 0;
    ulFound = ul;
  }
  return ulFound;
};

static const char *OUR_PAGE = "Scripts\\CustomOptions\\UltraSam.cfg";

static void OpenOurPage(void) {
  _ctPages++;
  // (Sam's loading of a page ends the game if its file isn't there)
  const CTFileName fnmPage = CTString(OUR_PAGE);
  if (FileExists(fnmPage)) _pfnChangeToPage(CTString("ULTRASAM"), fnmPage, CTString("Var"));
  else At<CActivated>(_apubOP[OP_ADVANCED], OFS_ACTIVATED)();
};

static void SetOptions(BOOL bOurs) {
  UBYTE *pub = _apubOP[OP_NETWORK];
  static CTString strText, strTip;
  static FLOAT aaf[OP_COUNT][4];
  // (the menu's first lit: its gm_pmgSelectedByDefault - its first button's start, the dword after its name)
  ULONG &ulFirst = *(ULONG *)((ULONG)_apubOP[OP_VIDEO] - _ulBase - 0x78);
  const ULONG ulVideo = (ULONG)_apubOP[OP_VIDEO] - _ulBase, ulOurs = (ULONG)pub - _ulBase;
  if (bOurs) {
    for (INDEX b = 0; b < OP_COUNT; b++) memcpy(aaf[b], &At<FLOAT>(_apubOP[b], OFS_BOX), sizeof(aaf[b]));
    strText = At<CTString>(pub, 0);
    strTip = At<CTString>(pub, OFS_TIP);
    _pfnNetwork = At<CActivated>(pub, OFS_ACTIVATED);
    At<CTString>(pub, 0) = "ULTRASAM";
    At<CTString>(pub, OFS_TIP) = "the mod's settings: picture, HUD, gameplay, controls, weapons";
    At<CActivated>(pub, OFS_ACTIVATED) = &OpenOurPage;
    if (ulFirst == ulVideo) ulFirst = ulOurs;
  } else {
    At<CTString>(pub, 0) = strText;
    At<CTString>(pub, OFS_TIP) = strTip;
    At<CActivated>(pub, OFS_ACTIVATED) = _pfnNetwork;
    _pfnNetwork = NULL;
    if (ulFirst == ulOurs) ulFirst = ulVideo;
  }
  // (the rows from the top: theirs - or ours first, the three above it a row down)
  static const INDEX aiOurs[OP_COUNT] = { OP_NETWORK, OP_VIDEO, OP_AUDIO, OP_PLAYERS, OP_PATCH, OP_ADVANCED, OP_ADDON };
  for (INDEX k = 0; k < OP_COUNT; k++) {
    const INDEX b = bOurs ? aiOurs[k] : k;
    const INDEX bUp = bOurs ? aiOurs[(k + OP_COUNT - 1) % OP_COUNT] : (k + OP_COUNT - 1) % OP_COUNT;
    const INDEX bDown = bOurs ? aiOurs[(k + 1) % OP_COUNT] : (k + 1) % OP_COUNT;
    memcpy(&At<FLOAT>(_apubOP[b], OFS_BOX), aaf[k], sizeof(aaf[k]));
    At<ULONG>(_apubOP[b], OFS_UP) = (ULONG)_apubOP[bUp] - _ulBase;
    At<ULONG>(_apubOP[b], OFS_DOWN) = (ULONG)_apubOP[bDown] - _ulBase;
  }
};

// (once, the buttons found)
static void OptionsButton(void) {
  if (!_bOP || _pfnNetwork != NULL) return;
  const ULONG ulChosen = PlaceNamed(At<ULONG>(_apubOP[OP_ADVANCED], OFS_ACTIVATED), 0x200, FALSE);
  const ULONG ulChange = ulChosen != 0 ? PlaceNamed(ulChosen, 0x100, TRUE) : 0;
  if (ulChange == 0) {
    CPrintF(SB_TAG " menu style: no way to a page of settings as known - NETWORK CONNECTION stays\n");
    _bOP = FALSE;
    return;
  }
  _pfnChangeToPage = (CChangeToPage)ulChange;
  SetOptions(TRUE);
};

static void OptionsBack(void) {
  if (_pfnNetwork != NULL) SetOptions(FALSE);
};

static BOOL PauseCheck(void);

// (Sam's buttons looked for once - the style's need or the pause menu's, whichever's first: 1 found, -1 not)
static INDEX _iFound = 0;
static BOOL Found(void) {
  if (_iFound == 0) {
    const CTimerValue tv0 = _pTimer->GetHighPrecisionTimer();
    const BOOL bFound = FindButtons();
    _fButtonsMs = (FLOAT)((_pTimer->GetHighPrecisionTimer() - tv0).GetSeconds() * 1000.0);
    _iFound = bFound ? 1 : -1;
    US_LOG_PROBLEM(!bFound, SB_TAG " menu style: the main menu's buttons %s (%.0f ms)\n",
      bFound ? "found" : "not found - left as they are", _fButtonsMs);
    // (the game's menu's as Sam made them - before anything's changed)
    if (bFound) {
      PauseCheck();
      OptionsButton();
    }
  }
  return _iFound > 0;
};

static void UpdateButtons(void) {
  if (_bSet && _iButtons != 1) {
    if (!Found()) return;
    SetButtons(TRUE);
    _iButtons = 1;
  } else if (!_bSet && _iButtons == 1) {
    SetButtons(FALSE);
    _iButtons = 2;
  }
};

// The game's menu as ULTRAKILL's pause menu, under its rules (Saves.h: the checkpoints on, Sam's own saving off; D-018 -
// the owner, 2026-10-23: in Escape a restart instead of saving and loading). ULTRAKILL's PauseMenu (its levels' scenes,
// the player's copy): RESUME, CHECKPOINT, RESTART MISSION, OPTIONS, QUIT MISSION top to bottom, its title PAUSED - on
// Sam's own buttons: QUICK LOAD, QUICK SAVE and LOAD made the first three (their texts, tips, what they do: ours), STOP
// GAME QUIT MISSION (Sam's: back to the main menu), SAVE put away with RECORD DEMO and HIGH SCORES, his QUIT left last
// (Photo mode's right). CHECKPOINT dim till a checkpoint's reached (ULTRAKILL's: its PauseMenu - the level's start is
// RESTART MISSION's), RESTART MISSION with no level's start kept. Their
// functions Sam's - checked once, each somewhere in his exe - put back as the rules go off and as the plugin ends.
// RESTART MISSION and QUIT MISSION ask first, as ULTRAKILL's: Sam's own question (STOP GAME's), its words ULTRAKILL's and,
// for the restart, its YES ours. A button done - the menu closed by an Escape posted to Sam's window: his own way back.
static BOOL _bPauseOk = FALSE;      // Sam's game menu as known (checked once)
static CActivated _apfnIG[IG_COUNT];
static CTString _astrIGText[IG_COUNT], _astrIGTip[IG_COUNT];
static FLOAT _afIGBox[IG_COUNT][4];
static ULONG _aulIGUp[IG_COUNT], _aulIGDown[IG_COUNT];
static ULONG _ctResumes = 0, _ctCheckpoints = 0, _ctRestartAsks = 0, _ctRestarts = 0, _ctQuitAsks = 0;
static const INDEX PM_OURS[4] = { IG_QUICKLOAD, IG_QUICKSAVE, IG_LOAD, IG_STOP };

static BOOL PauseCheck(void) {
  if (!_bIG) return FALSE;
  static const INDEX aiSam[8] = { IG_QUICKLOAD, IG_QUICKSAVE, IG_LOAD, IG_SAVE, IG_HIGHSCORE, IG_OPTIONS, IG_STOP, IG_QUIT };
  for (INDEX k = 0; k < 8; k++) {
    if (InExe(At<ULONG>(_apubIG[aiSam[k]], OFS_ACTIVATED))) continue;
    CPrintF(SB_TAG " menu style: the game's menu's %s not as known - left as Sam's\n", IG_TEXTS[aiSam[k]]);
    return FALSE;
  }
  for (INDEX b = 0; b < IG_COUNT; b++) {
    UBYTE *pub = _apubIG[b];
    _apfnIG[b] = At<CActivated>(pub, OFS_ACTIVATED);
    _astrIGText[b] = At<CTString>(pub, 0);
    _astrIGTip[b] = At<CTString>(pub, OFS_TIP);
    memcpy(_afIGBox[b], &At<FLOAT>(pub, OFS_BOX), sizeof(_afIGBox[b]));
    _aulIGUp[b] = At<ULONG>(pub, OFS_UP);
    _aulIGDown[b] = At<ULONG>(pub, OFS_DOWN);
  }
  _bPauseOk = TRUE;
  return TRUE;
};

static void CloseMenu(void) { focus::PostKey(VK_ESCAPE); };

static void PauseResume(void) {
  _ctResumes++;
  CloseMenu();
};

static void PauseCheckpoint(void) {
  _ctCheckpoints++;
  checkpoints::Restart();
  CloseMenu();
};

static void RestartYes(void) {
  _ctRestarts++;
  checkpoints::RestartLevel();
  CloseMenu();
};

// (Sam's question - its YES's function there: right after NO)
static CActivated *QuestionYes(void) { return (CActivated *)(_apubCF[CF_NO] - _ulBase + _iButtonSize); };

// (Sam's question as STOP GAME asks it, then its words ULTRAKILL's - and its YES ours, if given)
static void Ask(const char *strLabel, const char *strYes, CActivated pfnYes) {
  _apfnIG[IG_STOP]();
  if (!_bCF) return;
  At<CTString>(_apubCF[CF_YES] - _iButtonSize, 0) = strLabel;
  At<CTString>(_apubCF[CF_YES], 0) = strYes;
  At<CTString>(_apubCF[CF_NO], 0) = "CANCEL";
  if (pfnYes != NULL) *QuestionYes() = pfnYes;
};

static void PauseRestart(void) {
  if (!_bCF) return;
  _ctRestartAsks++;
  Ask("RESTART THIS MISSION?", "RESTART", &RestartYes);
};

static void PauseQuit(void) {
  _ctQuitAsks++;
  Ask("QUIT THIS MISSION?", "QUIT", NULL);
};

static void PauseSet(BOOL bOn) {
  static const char *astrText[4] = { "RESUME", "CHECKPOINT", "RESTART MISSION", "QUIT MISSION" };
  static const char *astrTip[4] = { "back to the game", "back to the last checkpoint (the level's start if none reached)",
    "the level again from its start", "back to the main menu" };
  static const CActivated apfn[4] = { &PauseResume, &PauseCheckpoint, &PauseRestart, &PauseQuit };
  for (INDEX k = 0; k < 4; k++) {
    UBYTE *pub = _apubIG[PM_OURS[k]];
    At<CTString>(pub, 0) = bOn ? CTString(astrText[k]) : _astrIGText[PM_OURS[k]];
    At<CTString>(pub, OFS_TIP) = bOn ? CTString(astrTip[k]) : _astrIGTip[PM_OURS[k]];
    At<CActivated>(pub, OFS_ACTIVATED) = bOn ? apfn[k] : _apfnIG[PM_OURS[k]];
  }
  if (bOn) return;
  // (Sam's own places and ring again, all on - Sam's own menu sets them as it opens; the style lays its own over them
  // each frame while it's on)
  for (INDEX b = 0; b < IG_COUNT; b++) {
    memcpy(&At<FLOAT>(_apubIG[b], OFS_BOX), _afIGBox[b], sizeof(_afIGBox[b]));
    At<ULONG>(_apubIG[b], OFS_UP) = _aulIGUp[b];
    At<ULONG>(_apubIG[b], OFS_DOWN) = _aulIGDown[b];
    At<BOOL>(_apubIG[b], OFS_ENABLED) = TRUE;
  }
  if (_bCF && *QuestionYes() == &RestartYes) *QuestionYes() = NULL;
};

BOOL Press(const char *strText) {
  if (_iFound <= 0) return FALSE;
  UBYTE *apub[IG_COUNT + CF_COUNT];
  INDEX ct = 0;
  for (INDEX b = 0; b < IG_COUNT && _bIG; b++) apub[ct++] = _apubIG[b];
  for (INDEX b = 0; b < CF_COUNT && _bCF; b++) apub[ct++] = _apubCF[b];
  for (INDEX k = 0; k < ct; k++) {
    if (At<CTString>(apub[k], 0) != strText || !At<BOOL>(apub[k], OFS_ENABLED)) continue;
    const CActivated pfn = At<CActivated>(apub[k], OFS_ACTIVATED);
    if (pfn == NULL) return FALSE;
    pfn();
    return TRUE;
  }
  return FALSE;
};

// Every frame: on or off by the rules; on - its rows from Sam's first one's place, a row of his each; the ones away off
// the screen and out of its ring (the ones dim too - the keys go round the rest)
static void PauseMenu(void) {
  const BOOL bWant = saves::UkRules();
  if (bWant != _bPause) {
    if (bWant && (!Found() || !_bPauseOk)) return;
    PauseSet(bWant);
    _bPause = bWant;
  }
  if (!_bPause) return;
  At<BOOL>(_apubIG[IG_QUICKSAVE], OFS_ENABLED) = checkpoints::Reached();
  At<BOOL>(_apubIG[IG_LOAD], OFS_ENABLED) = checkpoints::HaveStart() && _bCF;
  static const INDEX aiRow[6] = { IG_QUICKLOAD, IG_QUICKSAVE, IG_LOAD, IG_OPTIONS, IG_STOP, IG_QUIT };
  const FLOAT *pf0 = _afIGBox[IG_QUICKLOAD];
  const FLOAT fRow = _afIGBox[IG_QUICKSAVE][1] - pf0[1];
  INDEX aiRing[6], ct = 0;
  for (INDEX k = 0; k < 6; k++) {
    FLOAT *pf = &At<FLOAT>(_apubIG[aiRow[k]], OFS_BOX);
    pf[0] = pf0[0];
    pf[2] = pf0[2];
    pf[1] = pf0[1] + fRow * k;
    pf[3] = pf0[3] + fRow * k;
    if (At<BOOL>(_apubIG[aiRow[k]], OFS_ENABLED)) aiRing[ct++] = aiRow[k];
  }
  for (INDEX k = 0; k < ct; k++) {
    At<ULONG>(_apubIG[aiRing[k]], OFS_UP) = (ULONG)_apubIG[aiRing[(k + ct - 1) % ct]] - _ulBase;
    At<ULONG>(_apubIG[aiRing[k]], OFS_DOWN) = (ULONG)_apubIG[aiRing[(k + 1) % ct]] - _ulBase;
  }
  static const INDEX aiAway[3] = { IG_SAVE, IG_DEMO, IG_HIGHSCORE };
  for (INDEX k = 0; k < 3; k++) {
    FLOAT *pf = &At<FLOAT>(_apubIG[aiAway[k]], OFS_BOX);
    pf[0] = pf[1] = pf[2] = pf[3] = -2.0f;
    At<BOOL>(_apubIG[aiAway[k]], OFS_ENABLED) = FALSE;
  }
};

// (Classics Patch's theme variable - its game library's; none: an older patch, nothing done)
// (by its address - looked up by its name each frame it cost 20 us twice: ShellVar.h)
static ShellVar<CTString> _svTheme("gam_strClassicsPatchTheme");
static BOOL ThemeVar(void) { return _svTheme.Declared(); };

void OnFrame(CDrawPort *pdp) {
  _iFrame++;
  // (the game's menu as ULTRAKILL's pause menu - its rules', the style on or not)
  PauseMenu();
  update::OnFrame(_iMainFrame == _iFrame - 1);
  if (!ThemeVar()) return;
  // (the labels' texts, as the menu took them at its start)
  static BOOL bLabels = FALSE;
  if (!bLabels) {
    bLabels = TRUE;
    if (_pShell->GetSymbol("sam_strModName", TRUE) != NULL) _strModName = _pShell->GetString("sam_strModName");
    if (_pShell->GetSymbol("sam_strVersion", TRUE) != NULL) _strVersion = _pShell->GetString("sam_strVersion");
  }
  const CTString strNow = *_svTheme.Ptr();
  const BOOL bOurs = strNow == THEME;
  if (us_bMenuStyle) {
    if (!_bFilesTried) PrepareFiles();
    if (!_bFilesReady) return;
    if (!bOurs) {
      // (the player's own kept - unless it's already ours: a game quit with it on saves ours as the theme)
      us_strMenuWasTheme = strNow;
      _pShell->SetString("gam_strClassicsPatchTheme", THEME);
    }
    _bSet = TRUE;
  } else {
    if (bOurs) {
      _pShell->SetString("gam_strClassicsPatchTheme",
        us_strMenuWasTheme != "" ? us_strMenuWasTheme : CTString("Scripts\\ClassicsPatch\\Themes\\03_TSE.ini"));
      us_strMenuWasTheme = "";
    }
    _bSet = FALSE;
  }
  UpdateButtons();
  // (three difficulties, the style on or not: Sam's buttons looked for here too, once)
  if (GetGameAPI()->IsMenuOn() && Found()) Difficulties(pdp);
  if (_bSet) {
    UpdateButton();
    LayOut(pdp);
    if (_iButtons == 1) {
      SinglePlayer();
      if (!_bPause) InGame();
    }
    StartupSound();
    OpenScreens();
  }
  // (ULTRAKILL's white frame round the whole screen - its Round_BorderLarge, as its live screen measures at 1080: 4 px
  // in, its line 7 px, its corner's line 14..18 px along the diagonal - over every screen of the menu; the owner,
  // 2026-10-22: "the white outline as in ULTRAKILL's menu")
  if (_bSet && _bFrames && pdp != NULL && GetGameAPI()->IsMenuOn()) {
    const FLOAT s = pdp->GetHeight() / 1080.0f;
    const PIX m = PIX(4.0f * s + 0.5f);
    Draw9(pdp, _toFrame, PIXaabbox2D(PIX2D(m, m), PIX2D(pdp->GetWidth() - m, pdp->GetHeight() - m)), 24.0f * s, 41.0f,
      C_WHITE | 0xFF);
  }
};

CTString Status(void) {
  return CTString(0, "menu style %s (theme \"%s\", the player's \"%s\"; files %s), logos hook %s, labels hook %s: %u logos drawn, %u hidden",
    us_bMenuStyle ? "on" : "off", ThemeVar() ? _pShell->GetString("gam_strClassicsPatchTheme").str_String : "?",
    us_strMenuWasTheme.str_String, _bFilesReady ? "ready" : _bFilesTried ? "missing" : "not yet", _bHooked ? "on" : "off",
    _bTextHooked ? "on" : "off",
    _ctLogos, _ctHidden) + CTString(0, "; %u memory regions gone mid-search", _ctRegionsGone) +
    CTString(0, "; logo %s, title %s, drawn last %s at %d %d %d %d",
    _bLogoUS ? "ULTRASAM" : _bLogo ? "ULTRAKILL" : "none", _bTitle ? "its scene's" : "seen", _bLogoWasUS ? "ULTRASAM" : "ULTRAKILL",
    _boxLogo.Min()(1), _boxLogo.Min()(2), _boxLogo.Max()(1), _boxLogo.Max()(2))
    + CTString(0, "; popups: %u frames framed (one up now %s, over the main menu %s, at %d %d %d %d), %u of Sam's lines left out",
    _ctPopups, _iPopupFrame >= _iFrame - 2 ? "yes" : "no", _bPopupOverMain ? "yes" : "no", _boxPopup.Min()(1),
    _boxPopup.Min()(2), _boxPopup.Max()(1), _boxPopup.Max()(2), _ctPopupLines)
    + CTString(0, "; sounds hook %s: %u played as ULTRAKILL's", _bSoundHooked ? "on" : "off", _ctSounds)
    + CTString(0, "; opening %s: %u screens, %u boxes opened; backdrop alive %s: %u frames, its cycle at %.2f of %.1f s",
    us_bMenuOpen ? "on" : "off", _ctScreens, _ctOpened, _bAlive ? "ready" : "missing", _ctAliveFrames,
    _iMainAliveFrame >= _iFrame - 2 ? (FLOAT)fmod(RealNow() - _tmMainAlive, ALIVE_CYCLE) : -1.0f, (FLOAT)ALIVE_CYCLE)
    + CTString(0, "; pause menu %s (Sam's game menu %s, his question %s): %u resumes, %u checkpoints, %u restarts asked "
    "(%u done), %u quits asked; a menu up now %s, its first button \"%s\", the question \"%s\" %s / %s",
    _bPause ? "ULTRAKILL's" : "Sam's", _bPauseOk ? "as known" : _iFound == 0 ? "not looked at" : "NOT as known",
    _bCF ? "found" : "not found", _ctResumes, _ctCheckpoints, _ctRestartAsks, _ctRestarts, _ctQuitAsks,
    GetGameAPI()->IsMenuOn() ? "yes" : "no", _bPauseOk ? At<CTString>(_apubIG[IG_QUICKLOAD], 0).str_String : "",
    _bCF ? At<CTString>(_apubCF[CF_YES] - _iButtonSize, 0).str_String : "",
    _bCF ? At<CTString>(_apubCF[CF_YES], 0).str_String : "", _bCF ? At<CTString>(_apubCF[CF_NO], 0).str_String : "")
    + CTString(0, "; the options' ULTRASAM %s, opened %u times", _pfnNetwork != NULL ? "there" : "NOT there", _ctPages);
};

}; // namespace

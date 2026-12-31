/* UltraSam - the pixel look. See PixelLook.h. */
#include "StdH.h"
#include "PixelLook.h"
#include "SBridge.h"
#include "VmDraw.h"
#include "Perf.h"
#include <vector>

namespace pixellook {

INDEX us_bPixelLook = TRUE;   // (on: as the owner played the campaign; no setting of a player's - his word, 2026-12-31, D-081)
INDEX us_iPixelSize = 6;   // (64 px - the owner, 2026-10-20: 32 px "too big", one step back)
INDEX us_iPixelFilter = 11;
INDEX us_iPixelWasSize = -1;
INDEX us_iPixelWasFilter = -1;

static INDEX _iApplied = -1;   // the look as set last (-1: not yet looked at)
static INDEX _iSize = -1, _iFilter = -1;
static ULONG _ctTurned = 0, _ctTakenBack = 0;   // (taken back: Sam's set by something else under it)
static INDEX _ctSinceCheck = 0;
INDEX us_bPixelSmoothShadows = TRUE;

// Its shadows smooth (the owner, 2026-10-20: "the light broken by the filter"): Sam's shadow maps - his levels' baked light,
// a texel about a metre - are textures too, drawn by the one filtering of all, so nearest they're squares. The engine sets
// a texture's filtering again as it binds it (its own gfxSetTexture - not exported - and hooking its exported
// CTextureData::SetAsCurrent crashed the game at its start; making them smooth after CShadowMap::SetAsCurrent was undone),
// so the hook is lower: OpenGL's own glTexParameteri - a filter set while a shadow map's texture is bound (their names
// gathered from his cache, CGfxLibrary's gl_lhCachedShadows, each frame) is made the smooth one.
typedef void (__stdcall *CTexParami)(unsigned int eTarget, unsigned int ePname, int iParam);
static CTexParami _pTexParami = NULL;
static BOOL _bHooked = FALSE;
static BOOL _bSmoothNow = FALSE;          // this frame's: the look on, nearest when near, OpenGL
static std::vector<UBYTE> _aubShadow;     // by texture name: 1 a shadow map's, 2 a stretched texture's
// (the frame each name was last seen one's: Sam frees cached shadow maps and gives their names to other textures - a
// mark left on a freed name smoothed whatever got it next (the owner, 2026-10-21: the rocket launcher in hand half
// smooth; Sand Canyon's and the Valley's odd smooth textures): marks not seen this frame dropped)
static std::vector<ULONG> _aulSeen;
static ULONG _ulMarkFrame = 0, _ctStaleDropped = 0;

static void Seen(ULONG ul) {
  if (ul >= _aubShadow.size()) _aubShadow.resize(ul + 256, 0);
  if (ul >= _aulSeen.size()) _aulSeen.resize(_aubShadow.size(), 0);
  _aulSeen[ul] = _ulMarkFrame;
};
// (the names marked now, each once: marks dropped from these alone. The whole table by name was swept each frame - its
// size the highest name the driver has given, and names aren't given back over a session: the owner's stream,
// 2026-11-15 - the Great Pyramid stuttering after 3.5 h and ~40 worlds)
static std::vector<ULONG> _aulMarked;
INDEX us_bPixelSweepAll = FALSE;

void TestTable(INDEX ctNames) {
  if (ctNames <= 0 || ctNames > 1000256) return;
  if ((size_t)ctNames > _aubShadow.size()) _aubShadow.resize(ctNames, 0);
  if (_aulSeen.size() < _aubShadow.size()) _aulSeen.resize(_aubShadow.size(), 0);
};

static void Mark(ULONG ul, UBYTE ub) {
  if (_aubShadow[ul] == 0) _aulMarked.push_back(ul);
  _aubShadow[ul] = ub;
};

// (marks dropped: the stale ones - not seen this frame -, or else every one of the kind given)
static void Unmark(BOOL bStale, UBYTE ubKind) {
  for (size_t i = 0; i < _aulMarked.size();) {
    const ULONG ul = _aulMarked[i];
    if (bStale ? (ul < _aulSeen.size() && _aulSeen[ul] == _ulMarkFrame) : _aubShadow[ul] != ubKind) {
      i++;
      continue;
    }
    _aubShadow[ul] = 0;
    if (bStale) _ctStaleDropped++;
    _aulMarked[i] = _aulMarked.back();
    _aulMarked.pop_back();
  }
};
static ULONG _ctSmoothed = 0, _ctShadowsSeen = 0;

// Its stretched textures smooth too (the owner, 2026-10-20: "squares on the textures, but the shading not cut into
// squares"): a level's texture laid over a whole slope - TFE's mountains: one small picture tens of metres wide, its texels
// metres big - is its colour and shading, not a surface; nearest it's the big squares. A surface's tile is a few metres
// (its texels centimetres - ULTRAKILL's 32..128 px textures). So a texture whose every use on the world's polygons tiles
// at us_fPixelSmoothTile metres or more is kept smooth by the same hook; the rest stay square. Gathered once a world is
// loaded (their names taken each frame - one's uploaded at its first drawing).
INDEX us_bPixelSmoothShade = TRUE;
FLOAT us_fPixelSmoothTile = 400.0f;
// (a level's TopMap - Sam's shading over its terrain: Hatshepsut's SunnyTopMap, the Valley's TopMap01 (256..537 m, cut
// into squares under 400 - the owner, 2026-10-21), Sand Canyon's IntroValleyTopMap01 - kept smooth however far it's
// stretched; by the tile alone it can't be told from a stone's picture: Hatshepsut's Rocks01, 192 m, his mountain's
// squares - went smooth at 100)
static BOOL IsTopMap(CTextureData *ptd) {
  char str[256];
  strncpy(str, ptd->GetName().FileName().str_String, sizeof(str) - 1);
  str[sizeof(str) - 1] = 0;
  _strlwr(str);
  return strstr(str, "topmap") != NULL;
};
static std::vector<CTextureData *> _aptdShade;
static BOOL _bGatherDue = TRUE, _bShadeWas = FALSE;
static ULONG _ctShadeLayers = 0, _ctShadeNames = 0;
static FLOAT _fGatherMs = 0.0f, _fGatheredTile = -1.0f;

static void __stdcall P_TexParami(unsigned int eTarget, unsigned int ePname, int iParam) {
  // (GL_TEXTURE_2D; GL_TEXTURE_MAG_FILTER, GL_TEXTURE_MIN_FILTER)
  if (_bSmoothNow && eTarget == 0x0DE1 && (ePname == 0x2800 || ePname == 0x2801)) {
    const unsigned int uBound = vmdraw::BoundTexture();
    if (uBound < _aubShadow.size() && _aubShadow[uBound]) {
      // (nearest -> linear; nearest's mipmaps -> linear, trilinear)
      if (iParam == 0x2600) iParam = 0x2601;
      else if (iParam == 0x2700 || iParam == 0x2702 || iParam == 0x2701) iParam = 0x2703;
      _ctSmoothed++;
    }
  }
  _pTexParami(eTarget, ePname, iParam);
};

void Init(void) {
  HMODULE hGL = GetModuleHandleA("opengl32.dll");
  if (hGL == NULL) hGL = LoadLibraryA("opengl32.dll");
  _pTexParami = hGL != NULL ? (CTexParami)GetProcAddress(hGL, "glTexParameteri") : NULL;
  if (_pTexParami == NULL) {
    CPrintF(SB_TAG " pixel look: no glTexParameteri - its shadows stay as the filtering has them\n");
    return;
  }
  HFuncPatch hPatch = CreatePatch(_pTexParami, &P_TexParami, "UltraSam: glTexParameteri()");
  _bHooked = hPatch != NULL && hPatch->IsPatched();
  if (!_bHooked) CPrintF(SB_TAG " pixel look: couldn't hook glTexParameteri - its shadows stay as the filtering has them\n");
};

// Its sky never shrunk (the owner, 2026-10-20: "the sky never cut down - always Small, at every size"): the background's
// textures (the world's brushes on a background entity - Sam's sky boxes) kept out of his size (TEX_CONSTANT, as his
// menu's logos are - their mipmaps all reloaded): their own size, drawn nearest as the rest. Once a world, while the
// look's on; given back to his size as it's turned off. (Not cut to Small's 256 px by hand: a first mipmap set smaller
// than the one it was loaded from is read from its picture's start - the driver read past its end, a crash, 2026-10-20)
INDEX us_bPixelSkyHold = TRUE;
static std::vector<CTextureData *> _aptdSky;   // the ones we made so (not ones already constant)
static BOOL _bSkyDue = TRUE;
static ULONG _ctSkyHeld = 0;
static CTString _strSky = "none";

static void HoldSky(void) {
  _bSkyDue = FALSE;
  CWorld *pwo = IWorld::GetWorld();
  if (pwo == NULL) return;
  std::vector<CTextureData *> aptd;
  FOREACHINDYNAMICARRAY(pwo->wo_baBrushes.ba_abrBrushes, CBrush3D, itbr) {
    if (itbr->br_penEntity == NULL || !(itbr->br_penEntity->GetFlags() & ENF_BACKGROUND)) continue;
    FOREACHINLIST(CBrushMip, bm_lnInBrush, itbr->br_lhBrushMips, itbm) {
      FOREACHINDYNAMICARRAY(itbm->bm_abscSectors, CBrushSector, itbsc) {
        FOREACHINSTATICARRAY(itbsc->bsc_abpoPolygons, CBrushPolygon, itbpo) {
          for (INDEX iLayer = 0; iLayer < 3; iLayer++) {
            CTextureData *ptd = (CTextureData *)itbpo->bpo_abptTextures[iLayer].bpt_toTexture.GetData();
            if (ptd == NULL) continue;
            size_t i = 0;
            while (i < aptd.size() && aptd[i] != ptd) i++;
            if (i == aptd.size()) aptd.push_back(ptd);
          }
        }
      }
    }
  }
  _strSky = "";
  for (size_t i = 0; i < aptd.size(); i++) {
    CTextureData *ptd = aptd[i];
    const PIX pixWas = ptd->GetPixWidth();
    if (!(ptd->td_ulFlags & TEX_CONSTANT)) {
      ptd->Force(TEX_CONSTANT);
      _aptdSky.push_back(ptd);
    }
    _ctSkyHeld++;
    if (i < 6) _strSky += CTString(0, "%s%s %d -> %d px", i > 0 ? ", " : "", (const char *)ptd->GetName().FileName(),
      pixWas, ptd->GetPixWidth());
  }
  if (aptd.empty()) _strSky = "none";
  US_LOG(SB_TAG " pixel look: the sky's %u textures held at their own size: %s\n", (ULONG)aptd.size(), (const char *)_strSky);
};

// Its narrow textures held at their own size too (the level pass, 2026-10-21: Hatshepsut's obelisks - a tall narrow
// picture cut by its long side to the look's 64 px is 8 px across: white bars, not its hieroglyphs): a texture of the
// world's or a model's four times as long as it's wide, or more, is held as the sky's are (TEX_CONSTANT) - its pixels
// as they are drawn, nearest, square.
static std::vector<CTextureData *> _aptdNarrow;
static BOOL _bNarrowDue = TRUE;
static CTString _strNarrow = "none";

static void HoldOne(CTextureData *ptd, std::vector<CTextureData *> &aptdSeen, BOOL bDecor = FALSE) {
  if (ptd == NULL) return;
  for (size_t i = 0; i < aptdSeen.size(); i++) if (aptdSeen[i] == ptd) return;
  aptdSeen.push_back(ptd);
  const PIX w = ptd->GetPixWidth(), h = ptd->GetPixHeight();
  if (w <= 0 || h <= 0 || (!bDecor && w < 4 * h && h < 4 * w) || (ptd->td_ulFlags & TEX_CONSTANT)) return;
  ptd->Force(TEX_CONSTANT);
  _aptdNarrow.push_back(ptd);
  if (_aptdNarrow.size() <= 6) {
    _strNarrow += CTString(0, "%s%s %dx%d", _aptdNarrow.size() > 1 ? ", " : "", (const char *)ptd->GetName().FileName(), w, h);
  }
};

static void HoldNarrow(void) {
  _bNarrowDue = FALSE;
  CWorld *pwo = IWorld::GetWorld();
  if (pwo == NULL) return;
  _strNarrow = "";
  std::vector<CTextureData *> aptdSeen;
  FOREACHINDYNAMICARRAY(pwo->wo_baBrushes.ba_abrBrushes, CBrush3D, itbr) {
    FOREACHINLIST(CBrushMip, bm_lnInBrush, itbr->br_lhBrushMips, itbm) {
      FOREACHINDYNAMICARRAY(itbm->bm_abscSectors, CBrushSector, itbsc) {
        FOREACHINSTATICARRAY(itbsc->bsc_abpoPolygons, CBrushPolygon, itbpo) {
          for (INDEX iLayer = 0; iLayer < 3; iLayer++) {
            HoldOne((CTextureData *)itbpo->bpo_abptTextures[iLayer].bpt_toTexture.GetData(), aptdSeen);
          }
        }
      }
    }
  }
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    if (iten->GetRenderType() != CEntity::RT_MODEL || iten->en_pmoModelObject == NULL) continue;
    // (a level's decor - its model holders: Hatshepsut's light pylons, their lit slots cut to white bars - held whatever
    // its shape; the enemies' cut as the world's)
    const BOOL bDecor = IsOfClass(&*iten, "ModelHolder2") || IsOfClass(&*iten, "ModelHolder");
    HoldOne((CTextureData *)iten->en_pmoModelObject->mo_toTexture.GetData(), aptdSeen, bDecor);
  }
  if (_aptdNarrow.empty()) _strNarrow = "none";
  US_LOG(SB_TAG " pixel look: %u narrow textures held at their own size: %s\n", (ULONG)_aptdNarrow.size(),
    (const char *)_strNarrow);
};

static void FreeNarrow(void) {
  for (size_t i = 0; i < _aptdNarrow.size(); i++) _aptdNarrow[i]->td_ulFlags &= ~TEX_CONSTANT;
  _aptdNarrow.clear();
  _bNarrowDue = TRUE;
};

// (the look off: the ones we held given back to his size - at the textures' refresh that follows)
static void FreeSky(void) {
  for (size_t i = 0; i < _aptdSky.size(); i++) _aptdSky[i]->td_ulFlags &= ~TEX_CONSTANT;
  _aptdSky.clear();
  _bSkyDue = TRUE;
};

static INDEX FilterOn(void) { return us_iPixelFilter; };

static void Set(INDEX iSize, INDEX iFilter) {
  _pShell->SetINDEX("tex_iNormalSize", iSize);
  _pShell->SetINDEX("gap_iTextureFiltering", iFilter);
  _pShell->Execute("RefreshTextures();");
  _iSize = iSize;
  _iFilter = iFilter;
};

void OnFrame(void) {
  const INDEX iWant = us_bPixelLook ? 1 : 0;
  // (Sam's own least size 32 px: below it his textures stay there - the variable held to it, not set again each frame)
  us_iPixelSize = Clamp(us_iPixelSize, (INDEX)5, (INDEX)10);
  // (on: its numbers changed - set again)
  const BOOL bRetune = iWant == 1 && _iApplied == 1 && (us_iPixelSize != _iSize || FilterOn() != _iFilter);
  // (on: Sam's own two set by something else - his menu's sliders, a preset, his board's settings after a mode change.
  // The owner, 2026-10-20: Sand Canyon smooth near and squares far, the guns smooth - his filtering 21, bilinear, under
  // the look. Looked at every 30 frames: taken as his own (back when it's off), ours set again)
  if (iWant == 1 && _iApplied == 1 && !bRetune) {
    if (++_ctSinceCheck < 30) return;
    _ctSinceCheck = 0;
    const INDEX iSize = _pShell->GetINDEX("tex_iNormalSize"), iFilter = _pShell->GetINDEX("gap_iTextureFiltering");
    if (iSize == _iSize && iFilter == _iFilter) return;
    if (iSize != _iSize) us_iPixelWasSize = iSize;
    if (iFilter != _iFilter) us_iPixelWasFilter = iFilter;
    _ctTakenBack++;
    US_LOG(SB_TAG " pixel look: Sam's textures set to %d, filtering %d by something else - kept as his own, ours again\n",
      iSize, iFilter);
    Set(us_iPixelSize, FilterOn());
    return;
  }
  if (iWant == _iApplied && !bRetune) return;
  if (iWant == 1) {
    // his own kept, unless they already are (a game quit with it on: his kept from before)
    if (us_iPixelWasSize < 0 || us_iPixelWasFilter < 0) {
      us_iPixelWasSize = _pShell->GetINDEX("tex_iNormalSize");
      us_iPixelWasFilter = _pShell->GetINDEX("gap_iTextureFiltering");
    }
    Set(us_iPixelSize, FilterOn());
    _bSkyDue = TRUE;
    _bNarrowDue = TRUE;
  } else if (_iApplied == 1 || us_iPixelWasSize >= 0) {
    FreeSky();
    FreeNarrow();
    // off: his own back (also at a start after a game quit with it on and then turned off in the INI)
    if (us_iPixelWasSize >= 0 && us_iPixelWasFilter >= 0) Set(us_iPixelWasSize, us_iPixelWasFilter);
    us_iPixelWasSize = us_iPixelWasFilter = -1;
  }
  if (_iApplied >= 0) _ctTurned++;
  _iApplied = iWant;
};

// (no refresh: the variables alone, for the file)
void ForFile(BOOL bHis) {
  static INDEX iSizeWas = -1, iFilterWas = -1;
  if (bHis) {
    iSizeWas = us_iPixelWasSize;
    iFilterWas = us_iPixelWasFilter;
    if (iSizeWas < 0 || iFilterWas < 0) return;
    _pShell->SetINDEX("tex_iNormalSize", iSizeWas);
    _pShell->SetINDEX("gap_iTextureFiltering", iFilterWas);
    us_iPixelWasSize = us_iPixelWasFilter = -1;
  } else if (iSizeWas >= 0 && iFilterWas >= 0) {
    us_iPixelWasSize = iSizeWas;
    us_iPixelWasFilter = iFilterWas;
    if (_iApplied != 1) return;
    _pShell->SetINDEX("tex_iNormalSize", _iSize);
    _pShell->SetINDEX("gap_iTextureFiltering", _iFilter);
  }
};

// (the world's textures, each once: how big its tile is on each polygon - its width in metres along the mapping; the
// ones never laid smaller than us_fPixelSmoothTile kept; the biggest ones logged)
struct TileUse {
  CTextureData *ptd;
  FLOAT fMin, fMax;
  ULONG ct;
  UBYTE ubLayers;
};

static void GatherShade(void) {
  _bGatherDue = FALSE;
  _aptdShade.clear();
  _ctShadeLayers = 0;
  _fGatheredTile = us_fPixelSmoothTile;
  CWorld *pwo = IWorld::GetWorld();
  if (pwo == NULL) return;
  const CTimerValue tv0 = _pTimer->GetHighPrecisionTimer();
  std::vector<TileUse> aUses;
  FOREACHINDYNAMICARRAY(pwo->wo_baBrushes.ba_abrBrushes, CBrush3D, itbr) {
    FOREACHINLIST(CBrushMip, bm_lnInBrush, itbr->br_lhBrushMips, itbm) {
      FOREACHINDYNAMICARRAY(itbm->bm_abscSectors, CBrushSector, itbsc) {
        FOREACHINSTATICARRAY(itbsc->bsc_abpoPolygons, CBrushPolygon, itbpo) {
          for (INDEX iLayer = 0; iLayer < 3; iLayer++) {
            CBrushPolygonTexture &bpt = itbpo->bpo_abptTextures[iLayer];
            CTextureData *ptd = (CTextureData *)bpt.bpt_toTexture.GetData();
            if (ptd == NULL) continue;
            // (a mex a millimetre: the mapping's u and v per metre of the polygon's own default axes)
            const CMappingDefinition &md = bpt.bpt_mdMapping;
            const FLOAT fU = Sqrt(md.md_fUoS * md.md_fUoS + md.md_fUoT * md.md_fUoT);
            const FLOAT fV = Sqrt(md.md_fVoS * md.md_fVoS + md.md_fVoT * md.md_fVoT);
            if (fU < 1e-6f || fV < 1e-6f) continue;
            const FLOAT fTile = Min(ptd->GetWidth() / 1024.0f / fU, ptd->GetHeight() / 1024.0f / fV);
            size_t i = 0;
            while (i < aUses.size() && aUses[i].ptd != ptd) i++;
            if (i == aUses.size()) {
              TileUse tu = { ptd, fTile, fTile, 0, 0 };
              aUses.push_back(tu);
            }
            TileUse &tu = aUses[i];
            tu.fMin = Min(tu.fMin, fTile);
            tu.fMax = Max(tu.fMax, fTile);
            tu.ct++;
            tu.ubLayers |= 1 << iLayer;
          }
        }
      }
    }
  }
  for (size_t i = 0; i < aUses.size(); i++) {
    if (aUses[i].fMin < us_fPixelSmoothTile && !IsTopMap(aUses[i].ptd)) continue;
    _aptdShade.push_back(aUses[i].ptd);
    _ctShadeLayers += aUses[i].ct;
  }
  _fGatherMs = (FLOAT)((_pTimer->GetHighPrecisionTimer() - tv0).GetSeconds() * 1000.0);
  US_LOG(SB_TAG " pixel look: %u textures on the world, %u kept smooth (tiles %g m or more; %u layers) - gathered in %.2f ms\n",
    (ULONG)aUses.size(), (ULONG)_aptdShade.size(), us_fPixelSmoothTile, _ctShadeLayers, _fGatherMs);
  // (the biggest tiles first - a few)
  for (INDEX iLog = 0; iLog < 20; iLog++) {
    INDEX iBest = -1;
    for (size_t i = 0; i < aUses.size(); i++) {
      if (aUses[i].ct == 0) continue;
      if (iBest < 0 || aUses[i].fMax > aUses[iBest].fMax) iBest = (INDEX)i;
    }
    if (iBest < 0) break;
    TileUse &tu = aUses[iBest];
    US_LOG(SB_TAG "   tile %.1f..%.1f m: %s %dx%d px, layers %d, %u uses%s\n", tu.fMin, tu.fMax,
      (const char *)tu.ptd->GetName().str_String, tu.ptd->GetPixWidth(), tu.ptd->GetPixHeight(), tu.ubLayers, tu.ct,
      tu.fMin >= us_fPixelSmoothTile || IsTopMap(tu.ptd) ? " - smooth" : "");
    tu.ct = 0;
  }
};

// (one shade texture's names this frame marked smooth: new ones made so now)
static void MarkShade(CTextureData *ptd, BOOL &bKept) {
  const INDEX ctFrames = ptd->td_ctFrames;
  if (ctFrames > 1 && ptd->td_pulObjects == NULL) return;
  for (INDEX iFrame = 0; iFrame < Max(ctFrames, (INDEX)1); iFrame++) {
    const ULONG ul = ctFrames > 1 ? ptd->td_pulObjects[iFrame] : ptd->td_ulObject;
    if (ul == 0 || ul > 1000000) continue;
    _ctShadeNames++;
    Seen(ul);
    if (_aubShadow[ul]) continue;
    Mark(ul, 2);
    if (!bKept) { vmdraw::KeepBinding(true); bKept = TRUE; }
    vmdraw::SmoothTexture(ul, ptd->td_tpLocal.tp_bSingleMipmap == FALSE);
  }
};

static void PreDraw(void) {
  // (its sky's switch turned (the menu's Pixel sky): off - given back to his size now; on - held now)
  static INDEX bSkyHoldWas = us_bPixelSkyHold;
  if (us_bPixelSkyHold != bSkyHoldWas) {
    bSkyHoldWas = us_bPixelSkyHold;
    if (!us_bPixelSkyHold && !_aptdSky.empty()) {
      FreeSky();
      _pShell->Execute("RefreshTextures();");
    }
    _bSkyDue = TRUE;
  }
  if (us_bPixelLook && us_bPixelSkyHold && _bSkyDue) HoldSky();
  if (us_bPixelLook && _bNarrowDue) HoldNarrow();
  // (only with the look on, its filtering nearest when near - its first digit 1 - and OpenGL)
  const INDEX iGlobal = _tpGlobal[0].tp_iFilter;
  const BOOL bNearest = (iGlobal >= 100 ? iGlobal / 100 : iGlobal / 10) == 1;
  const BOOL bWas = _bSmoothNow;
  _bSmoothNow = _bHooked && us_bPixelLook && us_bPixelSmoothShadows && bNearest && _pGfx != NULL && _pGfx->GetCurrentAPI() == GAT_OGL;
  if (_pGfx == NULL) return;
  ULONG ct = 0;
  BOOL bKept = FALSE;
  _ulMarkFrame++;
  FOREACHINLIST(CShadowMap, sm_lnInGfx, _pGfx->gl_lhCachedShadows, itsm) {
    CShadowMap &sm = *itsm;
    ct++;
    const ULONG ul = sm.sm_ulObject;
    if (ul == 0 || ul > 1000000) continue;
    if (_bSmoothNow) {
      Seen(ul);
      // (a new one: made smooth now - after this, the hook keeps it so)
      if (!_aubShadow[ul] || !bWas) {
        Mark(ul, 1);
        if (!bKept) { vmdraw::KeepBinding(true); bKept = TRUE; }
        vmdraw::SmoothTexture(ul, sm.sm_tpLocal.tp_bSingleMipmap == FALSE);
      }
    } else if (bWas) {
      // (off now: theirs given back - a stale record, the engine sets its own filtering at the next binding)
      sm.sm_tpLocal.tp_iFilter = -1;
    }
  }
  // the shade layers' textures (gathered once a world - only while the look's on)
  _ctShadeNames = 0;
  const BOOL bShadeNow = _bSmoothNow && us_bPixelSmoothShade;
  if (bShadeNow) {
    if (_bGatherDue || _fGatheredTile != us_fPixelSmoothTile) {
      Unmark(FALSE, 2);
      for (size_t i = 0; i < _aptdShade.size(); i++) _aptdShade[i]->td_tpLocal.tp_iFilter = -1;
      GatherShade();
    }
    for (size_t i = 0; i < _aptdShade.size(); i++) MarkShade(_aptdShade[i], bKept);
  } else if (_bShadeWas) {
    // (off now: theirs given back at their next binding; the list kept - gathered again only for another world)
    for (size_t i = 0; i < _aptdShade.size(); i++) _aptdShade[i]->td_tpLocal.tp_iFilter = -1;
    Unmark(FALSE, 2);
  }
  _bShadeWas = bShadeNow;
  // (a mark on a name no shadow map or stretched texture holds now: dropped - its next owner its own filtering)
  if (_bSmoothNow) Unmark(TRUE, 0);
  // (dev: the whole table swept as well, as it was - its cost to compare; it finds nothing stale now)
  if (_bSmoothNow && us_bPixelSweepAll) {
    for (size_t i = 0; i < _aubShadow.size(); i++) {
      if (_aubShadow[i] && (i >= _aulSeen.size() || _aulSeen[i] != _ulMarkFrame)) {
        _aubShadow[i] = 0;
        _ctStaleDropped++;
      }
    }
  }
  if (bKept) vmdraw::KeepBinding(false);
  if (!_bSmoothNow) {
    _aubShadow.clear();
    _aulMarked.clear();
  }
  _ctShadowsSeen = ct;
};

// (its work a frame - the last 512 frames': the owner's stream, 2026-11-15 - the Great Pyramid stuttering after 3.5 h)
static double _dWin = 0.0, _dWinMax = 0.0;
static ULONG _ctWin = 0;
static FLOAT _fWorkMs = 0.0f, _fWorkMaxMs = 0.0f;

void OnPreDraw(void) {
  const double d0 = perf::Now();
  PreDraw();
  const double d = perf::Now() - d0;
  _dWin += d;
  if (d > _dWinMax) _dWinMax = d;
  if (++_ctWin >= 512) {
    _fWorkMs = (FLOAT)(_dWin / _ctWin * 1000.0);
    _fWorkMaxMs = (FLOAT)(_dWinMax * 1000.0);
    _dWin = _dWinMax = 0.0;
    _ctWin = 0;
  }
};

void Reset(void) {
  // (a new world: its shade layers gathered again; the old marks gone - names may be another texture's now)
  _bGatherDue = TRUE;
  _aptdShade.clear();
  _aptdSky.clear();   // (the old world's - not touched: they may be gone)
  _aptdNarrow.clear();
  _bNarrowDue = TRUE;
  _bSkyDue = TRUE;
  Unmark(FALSE, 2);
};

CTString Status(void) {
  return CTString(0, "pixel look %s (textures %d, filtering %d; Sam's kept %d / %d), turned %u times, taken back %u times; sky held %u (%s); smooth shadows %s: %u "
    "filters made smooth, %u shadow maps cached, %u stale marks dropped, names marked up to %u; smooth stretched (%g m) %s: %u layers, %u textures, %u names (gathered in %.2f ms); "
    "its work a frame %.3f ms (max %.3f), %u names marked now",
    us_bPixelLook ? "on" : "off", _pShell->GetINDEX("tex_iNormalSize"),
    _pShell->GetINDEX("gap_iTextureFiltering"), us_iPixelWasSize, us_iPixelWasFilter, _ctTurned, _ctTakenBack, _ctSkyHeld, (const char *)_strSky,
    _bHooked ? (us_bPixelSmoothShadows ? "on" : "off") : "not hooked", _ctSmoothed, _ctShadowsSeen, _ctStaleDropped,
    (ULONG)_aubShadow.size(), us_fPixelSmoothTile, us_bPixelSmoothShade ? "on" : "off", _ctShadeLayers,
    (ULONG)_aptdShade.size(), _ctShadeNames, _fGatherMs, _fWorkMs, _fWorkMaxMs, (ULONG)_aulMarked.size());
};

}; // namespace

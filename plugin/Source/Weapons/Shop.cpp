/* UltraSam - ULTRAKILL's shop. See Shop.h. */
#include "StdH.h"
#include "Aim.h"
#include "Shop.h"
#include "Usmd.h"
#include "VmDraw.h"
#include "Tga.h"
#include "Hud.h"
#include "Particles.h"
#include "Player.h"
#include "Physics.h"
#include "Feel.h"
#include "UsMove.h"
#include "RayGrid.h"
#include "UsWeapons.h"
#include "Viewmodel.h"
#include "FirstRoom.h"
#include "Music.h"
#include "SamGame.h"
#include "SBridge.h"
#include "Perf.h"
#include <Engine/Sound/SoundData.h>
#include <Engine/Sound/SoundObject.h>
#include "ShellVar.h"
#include <vector>
#include <stdio.h>

namespace shop {

INDEX us_bShop = TRUE;
INDEX us_iTestShopClick = 0;

// its file (Shop.txt, ULTRAKILL's units, Sam's axes, from the prefab's root; its screen faces -z)
struct Part { usmd::Model md; FLOAT afCol[4]; CTString strFile; };
static std::vector<Part> _aParts;
static BOOL _bRead = FALSE, _bReadOk = FALSE;
static FLOAT3D _vScreen(0, 0, 0);       // its screen's middle
static FLOAT _fScreenW = 0.0f, _fScreenH = 0.0f;
static FLOAT3D _vSolid0(0, 0, 0), _vSolid1(0, 0, 0);
static FLOAT3D _vZone(0, 0, 0), _vZoneSize(0, 0, 0);
static FLOAT _fFloor = 0.0f;
// its glow (the STORE sign lit): its emissive texture over its parts, added, unlit (a model of no vertices holds it)
static usmd::Model _mdGlow;

// where it stands this world
static BOOL _bPlaced = FALSE, _bPlaceTried = FALSE;
// (the levels' starts - Mods\UltraSam\LevelStarts.txt: where the player stands as a level's begun, its intro over -
// the shop stood by them on a save's load too; this level's name)
struct Start {
  CTString strName;
  CPlacement3D pl;
  BOOL bPut;            // (plPut: V1 put there as the level's begun - PutAt)
  CPlacement3D plPut;
};
static std::vector<Start> _aStarts;
static BOOL _bStartsRead = FALSE;
static CTString _strLevel;
static CTString _strBy;
static FLOAT3D _vRoot(0, 0, 0);
static FLOATmatrix3D _m;
static FLOAT _fHeading = 0.0f;
static ULONG _ulMarker = 0;

// its use
static BOOL _bIn = FALSE, _bPoint = FALSE, _bFireWas = FALSE;
static FLOAT _fPX = 0.0f, _fPY = 0.0f;   // the pointer on its canvas
static INDEX _iHover = 0;
static ULONG _ctClicks = 0, _ctPushes = 0, _ctIn = 0;
static CTString _strLast = "none";

// its own music and its jingle (the owner, 2026-11-29: ULTRAKILL's shop plays its own, ours had none) - ULTRAKILL's
// ScreenZone, muteMusic on: its "Music" source (shopmusic, looped, 0.6, its pitch 0 till played) and "Jingle Music"
// (0.5), both at one point of it - Shop.txt's "music", under its screen -, 3D: the AudioSource's logarithmic rolloff from
// 1 u (its min distance over the distance: 0.4..0.7 in its booth); on the SFX mixer (AllAudio's Master: Sam's sound
// volume, not his music's), silent while the options' music is at 0 (its Update):
// - in: the first time its jingle, the music after the jingle's 2.5 s (its jingleEndTime); later at once - played if not
//   yet, its pitch up to 1 at 1 a second (PlayMusicRoutine);
// - out: the jingle stopped, the music's pitch down to 0 at 1 a second and kept there, playing - the next time in goes on
//   from where it stood (StopMusicRoutine).
// (Sam's pitch can't be 0 - the engine's "> 0": at the bottom ours is paused; its time the game's - its coroutine's
// Time.deltaTime, still while the game's paused)
INDEX us_bShopMusic = TRUE;
static FLOAT3D _vMusic(0.0f, 1.15f, -0.8625f);   // (Shop.txt without it: its "Music", 0 -1 0.75 under the Shop's 1.15)
static const FLOAT MUSIC_VOLUME = 0.6f, JINGLE_END = 2.5f, ROLLOFF_MIN = 1.0f;
static CSoundObject *_psoMusic = NULL;
static BOOL _bMusicOn = FALSE;       // played (ULTRAKILL's isPlaying: from its first time in to the level's end)
static BOOL _bMusicHeld = FALSE;     // ...paused by us, its pitch at 0 (a TrueStop's own pause is the stop's)
static BOOL _bMusicMissing = FALSE;  // no file: not tried again this level
static BOOL _bMusicPitchOk = TRUE;   // its speed ours to change (not a stereo stream: see StartMusic)
static FLOAT _fMusicPitch = 0.0f;
static FLOAT _fJingleWait = -1.0f;   // s left of the jingle before the music (0: none to wait; -1: out of the zone)
static FLOAT _fGain = 1.0f;          // the rolloff for the eyes now
static FLOAT _tmFrameLast = -1.0f;
static ULONG _ctMusicStarts = 0;
static ShellVar<FLOAT> _svMusicVolume("snd_fMusicVolume");

// (ULTRAKILL's optionsMusicVolume at 0: Sam's music volume, or ours)
static BOOL MusicOff(void) { return _svMusicVolume.Get(1.0f) <= 0.0f || music::us_fMusicVolume <= 0.0f; };

static void StopMusic(void) {
  if (_psoMusic != NULL) _psoMusic->Stop();
  _bMusicOn = _bMusicHeld = FALSE;
  _fMusicPitch = 0.0f;
};

static void StartMusic(void) {
  const CTString strBase = "Sounds\\UltraSam\\Music\\Shop";
  const CTFileName fnm = FileExists(CTFileName(strBase + ".ogg")) ? CTFileName(strBase + ".ogg") :
    CTFileName(strBase + ".wav");
  if (!FileExists(fnm)) {
    _bMusicMissing = TRUE;
    US_LOG(SB_TAG " shop: no music of its own (%s.ogg - tools/extract_ultrakill_music.py)\n", strBase.str_String);
    return;
  }
  if (_psoMusic == NULL) _psoMusic = new CSoundObject;
  try {
    // (a game sound: paused with the game and a TrueStop, as ULTRAKILL's SFX mixer is)
    _psoMusic->Play_t(fnm, SOF_LOOP);
  } catch (char *strError) {
    CPrintF(SB_TAG " shop's music: %s\n", strError);
    _bMusicMissing = TRUE;
    return;
  }
  // (Sam's mixer hangs on a stereo stream off its own speed - its decoder asked for half a frame, a looped one's "decode
  // it again and again" for ever (SoundMixer.cpp; the game hung as this came on, 2026-11-29): ours is mono (MONO in
  // tools/extract_ultrakill_music.py); a stereo one kept at its own speed)
  const CSoundData *psd = _psoMusic->so_pCsdLink;
  _bMusicPitchOk = psd == NULL || !(psd->sd_ulFlags & SDF_ENCODED) || psd->sd_wfeFormat.nChannels == 1;
  if (!_bMusicPitchOk) US_LOG(SB_TAG " shop: its music a stereo stream - kept at its own speed, Sam's mixer hangs on one "
    "off it (tools/extract_ultrakill_music.py --only Shop: mono)\n");
  _psoMusic->SetVolume(0.0f, 0.0f);
  _psoMusic->SetPitch(_bMusicPitchOk ? 0.01f : 1.0f);
  _bMusicOn = TRUE;
  _bMusicHeld = FALSE;
  _fMusicPitch = 0.0f;
  _ctMusicStarts++;
  US_LOG(SB_TAG " shop: its music on (%s)\n", fnm.str_String);
};

// its canvas (ULTRAKILL's shop screen's 4:3)
static const FLOAT CW = 800.0f, CH = 600.0f;
// its pages (ULTRAKILL's SmileOS 2.0, its Cyber Grind and Sandbox left out - the owner): 0 the main one (Weapons, the
// Tip of the Day), 1 the weapons' (a tab a slot - the revolver's, the shotgun's -, each variant's row: its equip status
// between < > - ULTRAKILL's VariationInfo: Equipped, Alternate, Unequipped - and its place in its slot between up and
// down - its WeaponOrderController)
static INDEX _iPage = 0, _iTab = 0;
static const FLOAT ROW_Y[3] = { 420.0f, 290.0f, 160.0f };
static const char *const VAR_NAME[5][3] = { { "PIERCER", "MARKSMAN", "SHARPSHOOTER" },
  { "CORE EJECT", "PUMP CHARGE", "SAWED-ON" },
  { "ATTRACTOR", "OVERHEAT", "JUMPSTART" },
  { "ELECTRIC", "SCREWDRIVER", "MALICIOUS" },
  { "FREEZEFRAME", "S.R.S. CANNON", "FIREBREATHER" } };
static const COLOR VAR_COL[3] = { 0x40E7FFFF, 0x44FF45FF, 0xFF3C3CFF };   // its variationColors: blue, green, red
static const INDEX VAR_GUN[5][3] = { { 1, 2, 7 }, { 4, 8, 9 }, { 10, 11, 12 }, { 13, 14, 15 }, { 5, 3, 6 } };   // their icons (weapons::InHand's numbers)
// its colours: SmileOS's grey windows, red title bars
static const COLOR C_WIN = 0x262626FF, C_PANEL = 0x161616FF, C_BAR = 0x8C1A1AFF, C_BAR_EDGE = 0xC23434FF;
static const COLOR C_BTN = 0x3A3A3AFF, C_BTN_EDGE = 0x5C5C5CFF, C_BTN_HOVER = 0x6E6E6EFF, C_TEXT = 0xFFFFFFFF;

// its buttons: an id, a box on the canvas (y up)
enum { B_WEAPONS = 1, B_BACK = 2, B_TAB_REV = 3, B_TAB_SHOT = 4, B_TAB_NAIL = 5, B_TAB_RAIL = 6, B_TAB_ROCKET = 7, B_PREV = 10, B_NEXT = 20, B_UP = 30,
  B_DOWN = 40 };
struct Btn { INDEX id; FLOAT x0, y0, x1, y1; };

// (a tab's variants' unequipped bits in us_iGunsOff - the revolver's 1, the shotgun's 8, the nailgun's 64, the
// railcannon's 512 - each variant one further)
static INDEX OffBit(INDEX iTab) { return iTab == 0 ? 1 : iTab == 1 ? 8 : iTab == 2 ? 64 : iTab == 3 ? 512 : 4096; };

// (a variant's equip status: 0 unequipped, 1 equipped, 2 its alternative - the railcannon's have none)
static INDEX EquipOf(INDEX iTab, INDEX v) {
  if (weapons::us_iGunsOff & (OffBit(iTab) << v)) return 0;
  if (iTab >= 3) return 1;
  if (iTab == 0) return (weapons::us_iRevolverAlt & (1 << v)) ? 2 : 1;
  if (iTab == 1) return (weapons::us_iShotgunAlt & (1 << v)) ? 2 : 1;
  return (weapons::us_iNailgunAlt & (1 << v)) ? 2 : 1;
};

// the page's buttons now (as ULTRAKILL's SmileOS lays them - its frames, 2026-10-21: the left column's list under its
// title; each variant's row - its place in the slot between up and down at its left, its status's button at its right,
// << >> under it)
static INDEX Buttons(Btn *ab) {
  INDEX ct = 0;
  if (_iPage == 0) {
    Btn b = { B_WEAPONS, 30, 405, 262, 445 };
    ab[ct++] = b;
    return ct;
  }
  Btn bR = { B_TAB_REV, 30, 390, 262, 428 }, bS = { B_TAB_SHOT, 30, 346, 262, 384 }, bN = { B_TAB_NAIL, 30, 302, 262, 340 };
  // (the railcannon - the owner's Ballista, on X: its tab too, 2026-10-21)
  Btn bRl = { B_TAB_RAIL, 30, 258, 262, 296 };
  // (slot 4 - Sam's guns of ours, the rocket launcher's variants (D-033): their order too, the owner's)
  Btn bRk = { B_TAB_ROCKET, 30, 214, 262, 252 };
  Btn bB = { B_BACK, 30, 30, 262, 68 };
  ab[ct++] = bR;
  ab[ct++] = bS;
  ab[ct++] = bN;
  ab[ct++] = bRl;
  ab[ct++] = bRk;
  ab[ct++] = bB;
  for (INDEX v = 0; v < 3; v++) {
    const FLOAT y = ROW_Y[v];
    Btn bP = { B_PREV + v, 626, y - 46, 690, y - 8 }, bN = { B_NEXT + v, 698, y - 46, 762, y - 8 };
    ab[ct++] = bP;
    ab[ct++] = bN;
    if (EquipOf(_iTab, v) != 0) {
      Btn bU = { B_UP + v, 292, y + 18, 330, y + 52 }, bD = { B_DOWN + v, 292, y - 52, 330, y - 18 };
      ab[ct++] = bU;
      ab[ct++] = bD;
    }
  }
  return ct;
};

static INDEX HitAt(FLOAT x, FLOAT y) {
  Btn ab[32];
  const INDEX ct = Buttons(ab);
  for (INDEX i = 0; i < ct; i++) if (x >= ab[i].x0 && x <= ab[i].x1 && y >= ab[i].y0 && y <= ab[i].y1) return ab[i].id;
  return 0;
};

// Tips of the Day (one a level, by its name)
static const char *const TIPS[][3] = {
  { "Parry a monster's shot with the", "Feedbacker: it flies back", "at its master." },
  { "Shoot a coin with the Marksman:", "the beam ricochets into", "the nearest head." },
  { "Slide, then jump:", "the slide's speed", "goes with you." },
  { "Blood heals.", "Stay close to", "what you kill." },
  { "Aim the Piercer's charged beam", "through a line of", "Sam's monsters." },
  { "Change a slot's order below:", "WEAPONS, then the arrows", "by each variant." },
};

// its text in SmileOS's font: Tahoma 8px's capitals are half its em (VCR's two thirds) - 2 times the size asked to
// stand as ULTRAKILL's; bold (its titles, its names) once more a hair to the right
static const FLOAT TXT = 2.0f;
static void T(const hud::WorldCanvas &wc, const char *str, FLOAT x, FLOAT y, FLOAT fSize, INDEX iAlign, COLOR col,
  BOOL bBold = FALSE) {
  hud::WText(wc, str, x, y, fSize * TXT, iAlign, col);
  if (bBold) hud::WText(wc, str, x + 1.4f, y, fSize * TXT, iAlign, col);
};
static FLOAT TW(const char *str, FLOAT fSize) { return hud::WTextWidth(str, fSize * TXT); };

// a window's title bar: red, its title (none - the left column's), its three little boxes at the right with their
// signs - minimize, maximize, close as SmileOS draws them (- + and a square)
static void Bar(const hud::WorldCanvas &wc, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, const char *strTitle) {
  hud::WQuad(wc, x0, y0, x1, y1, C_BAR);
  hud::WFrame(wc, x0, y0, x1, y1, 2, C_BAR_EDGE);
  if (strTitle != NULL && strTitle[0] != 0) T(wc, strTitle, x0 + 14, (y0 + y1) * 0.5f, 18, 0, C_TEXT, TRUE);
  const FLOAT h = y1 - y0 - 14;
  for (INDEX i = 0; i < 3; i++) {
    const FLOAT bx1 = x1 - 8 - i * (h + 6), bx0 = bx1 - h, by0 = y0 + 7, by1 = y1 - 7;
    hud::WQuad(wc, bx0, by0, bx1, by1, 0x6A1010FF);
    hud::WFrame(wc, bx0, by0, bx1, by1, 2, C_BAR_EDGE);
    const FLOAT cx = (bx0 + bx1) * 0.5f, cy = (by0 + by1) * 0.5f, r = h * 0.25f;
    if (i == 2) hud::WQuad(wc, cx - r, cy - 1.5f, cx + r, cy + 1.5f, 0xE0C0C0FF);
    if (i == 1) {
      hud::WQuad(wc, cx - r, cy - 1.5f, cx + r, cy + 1.5f, 0xE0C0C0FF);
      hud::WQuad(wc, cx - 1.5f, cy - r, cx + 1.5f, cy + r, 0xE0C0C0FF);
    }
    if (i == 0) hud::WFrame(wc, cx - r, cy - r, cx + r, cy + r, 2, 0xE0C0C0FF);
  }
};

static void Button(const hud::WorldCanvas &wc, const Btn &b, const char *str, BOOL bOn) {
  const BOOL bHover = _iHover == b.id;
  hud::WQuad(wc, b.x0, b.y0, b.x1, b.y1, bHover ? C_BTN_HOVER : bOn ? 0x1E1E1EFF : C_BTN);
  hud::WFrame(wc, b.x0, b.y0, b.x1, b.y1, 2, bOn ? 0x8C8C8CFF : C_BTN_EDGE);
  if (str != NULL) T(wc, str, (b.x0 + b.x1) * 0.5f, (b.y0 + b.y1) * 0.5f, 15, 1, C_TEXT);
};

// (an arrow in a button: its point that way - 0 left, 1 right, 2 up, 3 down - in pixel rows; bDouble: SmileOS's << >>)
static void Arrow(const hud::WorldCanvas &wc, const Btn &b, INDEX iWay, BOOL bDouble = FALSE) {
  const FLOAT cx0 = (b.x0 + b.x1) * 0.5f, cy = (b.y0 + b.y1) * 0.5f;
  for (INDEX n = 0; n < (bDouble ? 2 : 1); n++) {
    const FLOAT cx = cx0 + (bDouble ? (n == 0 ? -6.0f : 6.0f) : 0.0f);
    for (INDEX k = 0; k < 5; k++) {
      const FLOAT h = 9.0f - k * 2.0f, a = 6.0f - k * 3.0f;
      if (iWay == 0) hud::WQuad(wc, cx + a, cy - h, cx + a + 3, cy + h, C_TEXT);
      if (iWay == 1) hud::WQuad(wc, cx - a - 3, cy - h, cx - a, cy + h, C_TEXT);
      if (iWay == 2) hud::WQuad(wc, cx - h, cy - a - 3, cx + h, cy - a, C_TEXT);
      if (iWay == 3) hud::WQuad(wc, cx - h, cy + a, cx + h, cy + a + 3, C_TEXT);
    }
  }
};

static void DrawScreen(const hud::WorldCanvas &wc, const char *strLevel) {
  // (SmileOS's font - Tahoma 8px - for all of it; the HUD's back after)
  hud::WFont(1);
  // the window: SmileOS 2.0
  hud::WQuad(wc, 0, 0, CW, CH, 0x0A0A0AFF);
  hud::WQuad(wc, 10, 10, CW - 10, CH - 10, C_WIN);
  Bar(wc, 10, 552, CW - 10, 590, "SmileOS 2.0");
  Btn ab[32];
  const INDEX ct = Buttons(ab);
  // (its right: a window of its own - its bar, its black inside)
  hud::WQuad(wc, 280, 22, 778, 538, C_PANEL);
  hud::WFrame(wc, 280, 22, 778, 538, 2, 0x3C3C3CFF);
  if (_iPage == 0) {
    // (its left: the Smile logo - OS 2.0 small beside it, a rainbow under - over the buttons)
    T(wc, "Smile", 34, 498, 30, 0, C_TEXT, TRUE);
    const FLOAT xOS = 34 + TW("Smile", 30) + 4;
    T(wc, "OS", xOS, 486, 13, 0, 0xFF8A3CFF);
    T(wc, "2.0", xOS + TW("OS", 13) + 3, 486, 9, 0, 0x5AE05AFF);
    static const COLOR acolRainbow[6] = { 0xFF3C3CFF, 0xFF8A3CFF, 0xFFE03CFF, 0x5AE05AFF, 0x40A0FFFF, 0xB060FFFF };
    for (INDEX k = 0; k < 6; k++) hud::WQuad(wc, 120 + k * 22, 466, 142 + k * 22, 470, acolRainbow[k]);
    Button(wc, ab[0], "Weapons", FALSE);
    Bar(wc, 280, 498, 778, 538, "Tip of the Day");
    ULONG ulHash = 0;
    for (const char *pch = strLevel; *pch != 0; pch++) ulHash = ulHash * 31 + (UBYTE)*pch;
    const char *const *astr = TIPS[ulHash % (sizeof(TIPS) / sizeof(TIPS[0]))];
    hud::WQuad(wc, 296, 40, 762, 484, 0x0E0E0EFF);
    hud::WFrame(wc, 296, 40, 762, 484, 2, 0x2E2E2EFF);
    for (INDEX l = 0; l < 3; l++) T(wc, astr[l], 529, 300 - l * 34, 16, 1, l == 1 ? 0xFF4D4DFF : C_TEXT);
    hud::WFont(0);
    return;
  }
  // (its left: a column of its own - its little bar, the page's title, its list, Back at its foot)
  hud::WQuad(wc, 20, 22, 272, 538, 0x1E1E1EFF);
  hud::WFrame(wc, 20, 22, 272, 538, 2, 0x3C3C3CFF);
  Bar(wc, 20, 506, 272, 538, "");
  T(wc, "Weapons", 34, 466, 24, 0, C_TEXT, TRUE);
  Bar(wc, 280, 498, 778, 538, _iTab == 0 ? "Revolver" : _iTab == 1 ? "Shotgun" : _iTab == 2 ? "Nailgun" : _iTab == 3 ? "Railcannon" :
    "Rocket Launcher");
  for (INDEX i = 0; i < ct; i++) {
    const Btn &b = ab[i];
    if (b.id == B_TAB_REV) Button(wc, b, "Revolver", _iTab == 0);
    else if (b.id == B_TAB_SHOT) Button(wc, b, "Shotgun", _iTab == 1);
    else if (b.id == B_TAB_NAIL) Button(wc, b, "Nailgun", _iTab == 2);
    else if (b.id == B_TAB_RAIL) Button(wc, b, "Railcannon", _iTab == 3);
    else if (b.id == B_TAB_ROCKET) Button(wc, b, "Rocket Launcher", _iTab == 4);
    else if (b.id == B_BACK) Button(wc, b, "Back", FALSE);
  }
  // each variant's row: its frame; its place - up, its number, down; its icon; its name and "Already Owned"; its status's
  // button, << >> under it
  for (INDEX v = 0; v < 3; v++) {
    const FLOAT y = ROW_Y[v];
    const INDEX iEquip = EquipOf(_iTab, v);
    const COLOR col = iEquip == 0 ? 0x808080FF : VAR_COL[v];
    hud::WQuad(wc, 288, y - 58, 770, y + 58, 0x202020FF);
    hud::WFrame(wc, 288, y - 58, 770, y + 58, 2, 0x3A3A3AFF);
    if (iEquip != 0) {
      T(wc, CTString(0, "%d", weapons::VariantPlace(_iTab, v)).str_String, 311, y, 18, 1, C_TEXT, TRUE);
    }
    hud::WIcon(wc, VAR_GUN[_iTab][v], iEquip == 2, 338, y - 38, 452, y + 38, col);
    T(wc, VAR_NAME[_iTab][v], 462, y + 14, 15, 0, C_TEXT, TRUE);
    T(wc, "Already Owned", 462, y - 14, 11, 0, 0x9A9A9AFF);
    static const char *const astrEquip[3] = { "Unequipped", "Equipped", "Alternate" };
    static const COLOR acolEquip[3] = { 0x9A9A9AFF, 0x5AE05AFF, 0xFF4D4DFF };
    const Btn bStatus = { -1, 626, y + 4, 762, y + 48 };
    Button(wc, bStatus, NULL, FALSE);
    T(wc, astrEquip[iEquip], 694, y + 26, 14, 1, acolEquip[iEquip]);
  }
  for (INDEX i = 0; i < ct; i++) {
    const Btn &b = ab[i];
    if (b.id < B_PREV) continue;
    Button(wc, b, NULL, FALSE);
    Arrow(wc, b, b.id >= B_DOWN ? 3 : b.id >= B_UP ? 2 : b.id >= B_NEXT ? 1 : 0, b.id < B_UP);
  }
  hud::WFont(0);
};

static FLOAT U(void) { return usmove::_settings.fUnit; };

static void Read(void) {
  _bRead = TRUE;
  FILE *f = fopen((_fnmApplicationPath + "Mods\\UltraSam\\Models\\Shop\\Shop.txt").str_String, "r");
  if (f == NULL) {
    _strLast = "no Mods\\UltraSam\\Models\\Shop\\Shop.txt (tools/convert_shop.py, tools/deploy.ps1)";
    return;
  }
  char achLine[512];
  while (fgets(achLine, sizeof(achLine), f) != NULL) {
    char achFile[256];
    float a[9];
    if (sscanf(achLine, "part %255s %f %f %f %f", achFile, &a[0], &a[1], &a[2], &a[3]) == 5) {
      Part p;
      p.strFile = CTString("Shop\\") + achFile;
      for (INDEX k = 0; k < 4; k++) p.afCol[k] = a[k];
      _aParts.push_back(p);
    } else if (sscanf(achLine, "screen %f %f %f %f %f %f %f %f", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6], &a[7]) == 8) {
      _vScreen = FLOAT3D(a[0], a[1], a[2]);
      _fScreenW = a[6];
      _fScreenH = a[7];
    } else if (sscanf(achLine, "solid %f %f %f %f %f %f", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5]) == 6) {
      _vSolid0 = FLOAT3D(a[0], a[1], a[2]);
      _vSolid1 = FLOAT3D(a[3], a[4], a[5]);
    } else if (sscanf(achLine, "zone %f %f %f %f %f %f", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5]) == 6) {
      _vZone = FLOAT3D(a[0], a[1], a[2]);
      _vZoneSize = FLOAT3D(a[3], a[4], a[5]);
    } else if (sscanf(achLine, "glow %255s", achFile) == 1) {
      _mdGlow.bOk = tga::Read(_fnmApplicationPath + "Mods\\UltraSam\\Models\\Shop\\" + achFile, _mdGlow.w, _mdGlow.h,
        _mdGlow.aubRGBA);
    } else if (sscanf(achLine, "floor %f", &a[0]) == 1) {
      _fFloor = a[0];
    } else if (sscanf(achLine, "music %f %f %f", &a[0], &a[1], &a[2]) == 3) {
      _vMusic = FLOAT3D(a[0], a[1], a[2]);
    }
  }
  fclose(f);
  for (size_t i = 0; i < _aParts.size(); i++) usmd::Load(_aParts[i].md, _aParts[i].strFile.str_String, "shop");
  _bReadOk = !_aParts.empty() && _fScreenW > 0.0f;
};

static FLOAT3D ToWorld(const FLOAT3D &vLocal) { return _vRoot + (vLocal * U()) * _m; };
static FLOAT3D ToLocal(const FLOAT3D &vWorld) { return ((vWorld - _vRoot) * !_m) / U(); };

// (the world alone between two points)
static BOOL Clear(CWorld *pwo, const FLOAT3D &v0, const FLOAT3D &v1, FLOAT3D *pvHit = NULL, CEntity **ppenHit = NULL) {
  CCastRay cr(NULL, v0, v1);
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitTranslucentPortals = FALSE;
  raygrid::Cast(pwo, cr);
  if (pvHit != NULL) *pvHit = cr.cr_vHit;
  if (ppenHit != NULL) *ppenHit = cr.cr_penHit;
  return cr.cr_penHit == NULL;
};

// (a wall to stand it against: the level's own brushes - not a door, a gate, a lift: those are their own brush entities)
static BOOL StaticWall(CEntity *pen) { return pen != NULL && IsOfClass(pen, "WorldBase"); };

// (water down there: the first surface met, portals too, of a sector one swims in)
static BOOL WaterOn(CWorld *pwo, const FLOAT3D &v0, const FLOAT3D &v1) {
  CCastRay cr(NULL, v0, v1);
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitPortals = TRUE;
  cr.cr_bHitTranslucentPortals = TRUE;
  raygrid::Cast(pwo, cr);
  CBrushPolygon *pbpo = cr.cr_pbpoBrushPolygon;
  if (cr.cr_penHit == NULL || pbpo == NULL || pbpo->bpo_pbscSector == NULL) return FALSE;
  const INDEX iCt = pbpo->bpo_pbscSector->GetContentType();
  return iCt >= 0 && iCt < pwo->wo_actContentTypes.Count() &&
    (pwo->wo_actContentTypes[iCt].ct_ulFlags & CTF_SWIMABLE);
};

// (in a sector one swims in: within its box. The Oasis begins on the bottom of a pool far deeper than 2 m - a ray from
// 2 m over a floor there starts in the water and never meets its surface: the booth stood on the bottom, the owner,
// 2026-10-23 "you like to troll")
static std::vector<FLOATaabbox3D> _aboxWater;
static void FindWater(CWorld *pwo) {
  _aboxWater.clear();
  FOREACHINDYNAMICARRAY(pwo->wo_baBrushes.ba_abrBrushes, CBrush3D, itbr) {
    FOREACHINLIST(CBrushMip, bm_lnInBrush, itbr->br_lhBrushMips, itbm) {
      FOREACHINDYNAMICARRAY(itbm->bm_abscSectors, CBrushSector, itbsc) {
        const INDEX iCt = itbsc->GetContentType();
        if (iCt < 0 || iCt >= pwo->wo_actContentTypes.Count() || !(pwo->wo_actContentTypes[iCt].ct_ulFlags & CTF_SWIMABLE)) continue;
        _aboxWater.push_back(itbsc->bsc_boxBoundingBox);
      }
    }
  }
};
static BOOL InWater(const FLOAT3D &v) {
  for (size_t i = 0; i < _aboxWater.size(); i++) {
    const FLOATaabbox3D &box = _aboxWater[i];
    BOOL bIn = TRUE;
    for (INDEX a = 1; a <= 3 && bIn; a++) bIn = v(a) >= box.Min()(a) - 0.05f && v(a) <= box.Max()(a) + 0.05f;
    if (bIn) return TRUE;
  }
  return FALSE;
};

// the floor under a point (from 2 m above it to 8 m below), dry; FALSE: none (or under water - its surface met on the
// way down, or the floor's in a sector one swims in)
static BOOL FloorAt(CWorld *pwo, const FLOAT3D &v, FLOAT3D &vFloor) {
  if (Clear(pwo, v + FLOAT3D(0, 2, 0), v - FLOAT3D(0, 8, 0), &vFloor)) return FALSE;
  if (InWater(vFloor + FLOAT3D(0, 0.3f, 0))) return FALSE;
  return !WaterOn(pwo, v + FLOAT3D(0, 2, 0), vFloor + FLOAT3D(0, 0.05f, 0));
};

// Its root for its back on vBack (its middle there), its screen out along the heading's way, on the floor at fFloorY
static void StandAt(const FLOAT3D &vBack, FLOAT fFloorY, FLOAT fHeading) {
  _fHeading = fHeading;
  MakeRotationMatrixFast(_m, ANGLE3D(_fHeading, 0, 0));
  const FLOAT fXMid = (_vSolid0(1) + _vSolid1(1)) * 0.5f;
  _vRoot = FLOAT3D(vBack(1), fFloorY - _fFloor * U(), vBack(3)) - (FLOAT3D(fXMid, 0, 0) * U()) * _m;
  _bPlaced = TRUE;
};

static void ReadStarts(void) {
  _bStartsRead = TRUE;
  _aStarts.clear();
  FILE *f = fopen((_fnmApplicationPath + "Mods\\UltraSam\\LevelStarts.txt").str_String, "r");
  if (f == NULL) return;
  char achLine[512];
  while (fgets(achLine, sizeof(achLine), f) != NULL) {
    char achName[256];
    float x, y, z, h, x2 = 0.0f, y2 = 0.0f, z2 = 0.0f, h2 = 0.0f;
    if (achLine[0] == '#' || achLine[0] == '/') continue;
    const int ct = sscanf(achLine, "%255s %f %f %f %f %f %f %f %f", achName, &x, &y, &z, &h, &x2, &y2, &z2, &h2);
    if (ct != 5 && ct != 9) continue;
    Start st;
    st.strName = achName;
    st.pl = CPlacement3D(FLOAT3D(x, y, z), ANGLE3D(h, 0, 0));
    st.bPut = ct == 9;
    st.plPut = CPlacement3D(FLOAT3D(x2, y2, z2), ANGLE3D(h2, 0, 0));
    _aStarts.push_back(st);
  }
  fclose(f);
};

BOOL PutAt(const CTString &strLevel, CPlacement3D &pl) {
  if (!_bStartsRead) ReadStarts();
  for (size_t i = 0; i < _aStarts.size(); i++) {
    if (!_aStarts[i].bPut || _aStarts[i].strName != strLevel) continue;
    pl = _aStarts[i].plPut;
    return TRUE;
  }
  return FALSE;
};

// Near the level's start (plBase), as ULTRAKILL stands its terminals: its back to a wall to a side of the start or
// behind it - never ahead, in the view - 3 to 12 m off, its screen out from the wall, on the start's floor; of the walls
// found around, the most to the side, nearest 6 m off, its screen the most to the start. No such wall (an open start):
// 6 m to a side - the right, else the left, else behind - its screen to the start.
static void Place(CEntity *penPlayer, const CPlacement3D &plBase) {
  _bPlaceTried = TRUE;
  CWorld *pwo = penPlayer->GetWorld();
  FindWater(pwo);
  const CPlacement3D plM = plBase;
  FLOAT3D vF;
  AnglesToDirectionVector(ANGLE3D(plM.pl_OrientationAngle(1), 0, 0), vF);
  FLOAT3D vR = vF * FLOAT3D(0, 1, 0);
  vR.SafeNormalize();
  const FLOAT3D vUp(0, 1, 0);
  // (where it's looked for from: the start's floor; a start in water - or over nothing - the dry floors in sight round it,
  // 4 to 40 m, within 8 m of its height (looked for from its height and 6 m over it), the nearest first: each tried)
  std::vector<FLOAT3D> avFrom;
  FLOAT3D vStartFloor;
  if (FloorAt(pwo, plM.pl_PositionVector, vStartFloor)) {
    avFrom.push_back(vStartFloor);
  } else {
    const FLOAT3D vFrom = plM.pl_PositionVector + vUp * 1.0f;
    for (FLOAT r = 4.0f; r <= 40.0f && avFrom.size() < 12; r += 3.0f) {
      for (INDEX iA = 0; iA < 16 && avFrom.size() < 12; iA++) {
        FLOAT3D vD;
        AnglesToDirectionVector(ANGLE3D(plM.pl_OrientationAngle(1) + iA * 22.5f, 0, 0), vD);
        for (INDEX iH = 0; iH < 2; iH++) {
          const FLOAT3D vT = plM.pl_PositionVector + vD * r + vUp * (iH == 0 ? 1.5f : 6.0f);
          FLOAT3D vFl;
          if (!Clear(pwo, vFrom, vT) || !FloorAt(pwo, vT, vFl) || Abs(vFl(2) - plM.pl_PositionVector(2)) > 8.0f) continue;
          avFrom.push_back(vFl);
          break;
        }
      }
    }
    _strBy += CTString(0, " (in water: %d dry floors round)", (INDEX)avFrom.size());
  }
  for (size_t iFrom = 0; iFrom < avFrom.size(); iFrom++) {
    const FLOAT3D vMFloor = avFrom[iFrom];
    const FLOAT3D vEye = vMFloor + vUp * 1.2f;
    const FLOAT fHalfW = (_vSolid1(1) - _vSolid0(1)) * 0.5f * U();
    const FLOAT fTall = (_vSolid1(2) - _vSolid0(2)) * U();
    FLOAT fBest = 1e9f, fBestFloor = 0.0f, fBestH = 0.0f, fBestA = 0.0f;
    FLOAT3D vBest(0, 0, 0);
    for (INDEX iA = 0; iA < 24; iA++) {
      const FLOAT fA = iA * 15.0f - 180.0f;
      if (Abs(fA) < 60.0f) continue;
      FLOAT3D vD;
      AnglesToDirectionVector(ANGLE3D(plM.pl_OrientationAngle(1) + fA, 0, 0), vD);
      FLOAT3D vHit;
      CEntity *penW = NULL, *penL = NULL, *penR = NULL;
      if (Clear(pwo, vEye, vEye + vD * 12.0f, &vHit, &penW) || !StaticWall(penW)) continue;
      const FLOAT fD = (vHit - vEye).Length();
      if (fD < 3.0f) continue;
      // the wall's run: two rays beside it, 0.6 m each way - its face out to the start
      FLOAT3D vS = vD * vUp;
      vS.SafeNormalize();
      FLOAT3D vHL, vHR;
      if (Clear(pwo, vEye + vS * 0.6f, vEye + vS * 0.6f + vD * 14.0f, &vHL, &penL) ||
        Clear(pwo, vEye - vS * 0.6f, vEye - vS * 0.6f + vD * 14.0f, &vHR, &penR) || !StaticWall(penL) || !StaticWall(penR)) continue;
      FLOAT3D vAlong = vHL - vHR;
      vAlong(2) = 0.0f;
      if (vAlong.Length() < 0.01f) continue;
      vAlong.SafeNormalize();
      FLOAT3D vN = vAlong * vUp;
      if (vN % vD > 0.0f) vN = -vN;
      if (-(vN % vD) < 0.5f) continue;
      // on the start's floor, flat under its width; room beside it and before its screen; seen from the start
      const FLOAT3D vBack = vHit + vN * 0.12f;
      const FLOAT3D vMid = vBack + vN * 0.8f;
      FLOAT3D vFl, vFlL, vFlR;
      if (!FloorAt(pwo, vMid, vFl) || Abs(vFl(2) - vMFloor(2)) > 1.0f) continue;
      if (!FloorAt(pwo, vMid + vAlong * fHalfW, vFlL) || !FloorAt(pwo, vMid - vAlong * fHalfW, vFlR) ||
        Abs(vFlL(2) - vFl(2)) > 0.3f || Abs(vFlR(2) - vFl(2)) > 0.3f) continue;
      const FLOAT3D vMidUp = FLOAT3D(vMid(1), vFl(2) + 1.0f, vMid(3));
      if (!Clear(pwo, vMidUp, vMidUp + vAlong * (fHalfW + 0.2f)) || !Clear(pwo, vMidUp, vMidUp - vAlong * (fHalfW + 0.2f))) continue;
      if (!Clear(pwo, vMidUp, vMidUp + vN * 3.0f) || !Clear(pwo, vEye, vMidUp + vUp * 0.2f)) continue;
      // (the wall behind it as tall as it is; its back's whole width on the level's own wall, a metre past it each side -
      // no door, gate or lift by it)
      const FLOAT3D vTop = FLOAT3D(vMid(1), vFl(2) + fTall, vMid(3));
      if (Clear(pwo, vTop, vTop - vN * 1.5f)) continue;
      BOOL bWall = TRUE;
      for (INDEX k = -1; k <= 1 && bWall; k += 2) {
        for (INDEX j = 0; j < 2 && bWall; j++) {
          const FLOAT3D vE = vMidUp + vAlong * (k * (fHalfW + 1.0f)) + vUp * (j * 1.2f);
          CEntity *penE = NULL;
          bWall = !Clear(pwo, vE, vE - vN * 1.5f, NULL, &penE) && StaticWall(penE);
        }
      }
      if (!bWall) continue;
      FLOAT3D vToStart = vEye - vMidUp;
      vToStart(2) = 0.0f;
      vToStart.SafeNormalize();
      const FLOAT fScore = Abs(Abs(fA) - 90.0f) / 90.0f + Abs(fD - 6.0f) / 6.0f - 0.5f * (vN % vToStart);
      if (fScore >= fBest) continue;
      ANGLE3D a;
      DirectionVectorToAngles(vN, a);
      fBest = fScore;
      vBest = vBack;
      fBestFloor = vFl(2);
      fBestH = a(1);
      fBestA = fA;
    }
    if (fBest < 1e8f) {
      StandAt(vBest, fBestFloor, fBestH);
      US_LOG(SB_TAG " shop: stood at %.1f %.1f %.1f, heading %.0f (by %s: its back to a wall %.0f deg off its view)\n",
        _vRoot(1), _vRoot(2), _vRoot(3), _fHeading, _strBy.str_String, fBestA);
      return;
    }
    // (its tries: the right, the left, then round towards behind; 6 m off, then 9)
    static const FLOAT afA[9] = { 90.0f, -90.0f, 115.0f, -115.0f, 140.0f, -140.0f, 165.0f, -165.0f, 180.0f };
    for (INDEX i = 0; i < 18; i++) {
      const FLOAT fA = afA[i % 9];
      const FLOAT fSide = (i / 9) == 0 ? 6.0f : 9.0f;
      FLOAT3D vTry;
      AnglesToDirectionVector(ANGLE3D(plM.pl_OrientationAngle(1) - fA, 0, 0), vTry);
      const FLOAT3D vT = vMFloor + vUp * 0.1f + vTry * fSide;
      if (!Clear(pwo, vEye, vT + vUp * 1.0f)) continue;
      // (room for it: its half width each way clear)
      if (!Clear(pwo, vT + vUp * 1.0f, vT + vUp * 1.0f + vR * 1.4f) || !Clear(pwo, vT + vUp * 1.0f, vT + vUp * 1.0f - vR * 1.4f)) continue;
      FLOAT3D vFloor;
      if (!FloorAt(pwo, vT, vFloor)) continue;
      // (its screen to the marker)
      FLOAT3D vTo = plM.pl_PositionVector - vT;
      vTo(2) = 0.0f;
      if (vTo.Length() < 0.01f) vTo = -vF;
      vTo.SafeNormalize();
      ANGLE3D a;
      DirectionVectorToAngles(vTo, a);
      _fHeading = a(1);
      MakeRotationMatrixFast(_m, ANGLE3D(_fHeading, 0, 0));
      _vRoot = FLOAT3D(vT(1), vFloor(2) - _fFloor * U(), vT(3));
      _bPlaced = TRUE;
      US_LOG(SB_TAG " shop: stood at %.1f %.1f %.1f, heading %.0f (by %s, in the open, try %d)\n", _vRoot(1), _vRoot(2),
        _vRoot(3), _fHeading, _strBy.str_String, i);
      return;
    }
  }
  US_LOG(SB_TAG " shop: no room by %s\n", _strBy.str_String);
};

// the view: its eyes and where it looks
static void View(CEntity *pen, FLOAT3D &vEyes, FLOAT3D &vDir) {
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  vEyes = plView.pl_PositionVector;
  AnglesToDirectionVector(plView.pl_OrientationAngle, vDir);
};

void OnStep(CEntity *pen) {
  if (!us_bShop || pen == NULL || !(pen->GetFlags() & ENF_ALIVE)) {
    // (out of its zone so: its jingle stopped, its music going down - OnFrame)
    if (_bIn) feel::Stop(feel::SND_SHOPJINGLE);
    _fJingleWait = -1.0f;
    _bIn = _bPoint = FALSE;
    viewmodel::SetShop(FALSE);
    music::Duck(FALSE);
    return;
  }
  if (!_bRead) Read();
  if (!_bReadOk) return;
  if (!_bPlaced && !_bPlaceTried) {
    // (its start: the list's; else - the level just begun - where the player stands as its intro's over (an intro may
    // carry him far from any marker: Hatshepsut's); else the marker a new game starts at - Player.es: "Player Start - "
    // of no group -, else the lowest-ID one)
    if (player::PropEntity(pen, player::PROP_CAMERA) != NULL || player::PropEntity(pen, player::PROP_ACTION_MARKER) != NULL) return;
    if (!_bStartsRead) ReadStarts();
    CPlacement3D plBase = pen->GetPlacement();
    _strBy = "the player, the level just begun";
    BOOL bFound = FALSE;
    for (size_t i = 0; i < _aStarts.size() && !bFound; i++) {
      if (_aStarts[i].strName != _strLevel) continue;
      plBase = _aStarts[i].pl;
      _strBy = "its start in LevelStarts.txt";
      bFound = TRUE;
    }
    if (!bFound && _pTimer->CurrentTick() >= 90.0f) {
      CEntity *penM = NULL, *penStart = NULL;
      FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
        if ((iten->GetFlags() & ENF_DELETED) || !IsOfClass(iten, "Player Marker")) continue;
        if (penM == NULL || iten->en_ulID < penM->en_ulID) penM = iten;
        if (penStart == NULL && iten->GetName() == "Player Start - ") penStart = iten;
      }
      if (penStart != NULL) penM = penStart;
      if (penM != NULL) {
        plBase = penM->GetPlacement();
        _strBy.PrintF("the player marker %u", penM->en_ulID);
      }
    }
    const double dPlace0 = perf::Now();
    Place(pen, plBase);
    US_LOG(SB_TAG " shop: its stand looked for in %.1f ms\n", (perf::Now() - dPlace0) * 1000.0);
  }
  if (!_bPlaced) return;
  const FLOAT u = U();
  // kept out of it: its solid box and the player's half width (0.55 m)
  {
    const FLOAT3D vP = pen->GetPlacement().pl_PositionVector;
    FLOAT3D vL = ToLocal(vP);
    const FLOAT r = 0.55f / u;
    const FLOAT x0 = _vSolid0(1) - r, x1 = _vSolid1(1) + r, z0 = _vSolid0(3) - r, z1 = _vSolid1(3) + r;
    if (vL(1) > x0 && vL(1) < x1 && vL(3) > z0 && vL(3) < z1 && vL(2) < _vSolid1(2) && vL(2) + 2.8f / u > _vSolid0(2)) {
      const FLOAT afIn[4] = { vL(1) - x0, x1 - vL(1), vL(3) - z0, z1 - vL(3) };
      INDEX iMin = 0;
      for (INDEX k = 1; k < 4; k++) if (afIn[k] < afIn[iMin]) iMin = k;
      FLOAT3D vN(0, 0, 0);
      if (iMin == 0) { vL(1) = x0; vN = FLOAT3D(-1, 0, 0); }
      else if (iMin == 1) { vL(1) = x1; vN = FLOAT3D(1, 0, 0); }
      else if (iMin == 2) { vL(3) = z0; vN = FLOAT3D(0, 0, -1); }
      else { vL(3) = z1; vN = FLOAT3D(0, 0, 1); }
      CPlacement3D pl = pen->GetPlacement();
      pl.pl_PositionVector = ToWorld(vL);
      pen->SetPlacement(pl);
      // (its speed into it gone)
      CMovableEntity *pmen = (CMovableEntity *)pen;
      const FLOAT3D vNW = vN * _m;
      const FLOAT fInto = pmen->en_vCurrentTranslationAbsolute % vNW;
      if (fInto < 0.0f) pmen->en_vCurrentTranslationAbsolute -= vNW * fInto;
      _ctPushes++;
    }
  }
  // its zone: the eyes in its box
  FLOAT3D vEyes, vDir;
  View(pen, vEyes, vDir);
  const FLOAT3D vLE = ToLocal(vEyes);
  const BOOL bWasIn = _bIn;
  _bIn = Abs(vLE(1) - _vZone(1)) <= _vZoneSize(1) * 0.5f && Abs(vLE(2) - _vZone(2)) <= _vZoneSize(2) * 0.5f + 1.5f / u &&
    Abs(vLE(3) - _vZone(3)) <= _vZoneSize(3) * 0.5f;
  // (its zone's sounds - ScreenZone's: the level's music down in it; its jingle the first time in, its own music after
  // it - OnFrame; both heard from their point, by its rolloff)
  music::Duck(_bIn);
  const FLOAT fDist = (vEyes - ToWorld(_vMusic)).Length() / u;
  _fGain = fDist > ROLLOFF_MIN ? ROLLOFF_MIN / fDist : 1.0f;
  const FLOAT fJingle = MusicOff() ? 0.0f : _fGain;
  if (_bIn && !bWasIn) {
    if (_ctIn == 0) feel::PlayAt(feel::SND_SHOPJINGLE, fJingle, 1.0f);
    _fJingleWait = _ctIn == 0 ? JINGLE_END : 0.0f;
    _ctIn++;
    _iPage = 0;
  }
  if (!_bIn && bWasIn) {
    feel::Stop(feel::SND_SHOPJINGLE);
    _fJingleWait = -1.0f;
  }
  if (_bIn) feel::Volume(feel::SND_SHOPJINGLE, fJingle);
  viewmodel::SetShop(_bIn);
  // the pointer: the view's line on its screen's plane
  _bPoint = FALSE;
  _iHover = 0;
  if (_bIn) {
    const FLOAT3D vLD = vDir * !_m;
    if (Abs(vLD(3)) > 1e-4f) {
      const FLOAT t = (_vScreen(3) - vLE(3)) / vLD(3);
      if (t > 0.0f) {
        const FLOAT3D vH = vLE + vLD * t;
        // (the screen seen from -z: its left at +x)
        _fPX = (_vScreen(1) + _fScreenW * 0.5f - vH(1)) / _fScreenW * CW;
        _fPY = (vH(2) - (_vScreen(2) - _fScreenH * 0.5f)) / _fScreenH * CH;
        _bPoint = _fPX >= 0.0f && _fPX <= CW && _fPY >= 0.0f && _fPY <= CH;
        if (_bPoint) _iHover = HitAt(_fPX, _fPY);
      }
    }
  }
};

// a button pressed (its id; tests' us_iTestShopClick the same - a button not on the page does nothing)
static void Click(INDEX id) {
  if (id <= 0) return;
  Btn ab[32];
  const INDEX ct = Buttons(ab);
  BOOL bOnPage = FALSE;
  for (INDEX i = 0; i < ct; i++) if (ab[i].id == id) bOnPage = TRUE;
  if (!bOnPage) return;
  feel::Play(feel::SND_WEAPONSWITCH);
  _ctClicks++;
  if (id == B_WEAPONS) { _iPage = 1; _iTab = 0; _strLast = "the weapons' page"; }
  else if (id == B_BACK) { _iPage = 0; _strLast = "the main page"; }
  else if (id == B_TAB_REV || id == B_TAB_SHOT || id == B_TAB_NAIL || id == B_TAB_RAIL || id == B_TAB_ROCKET) {
    _iTab = id == B_TAB_REV ? 0 : id == B_TAB_SHOT ? 1 : id == B_TAB_NAIL ? 2 : id == B_TAB_RAIL ? 3 : 4;
    _strLast = _iTab == 0 ? "the revolver's tab" : _iTab == 1 ? "the shotgun's tab" : _iTab == 2 ? "the nailgun's tab" :
      _iTab == 3 ? "the railcannon's tab" : "slot 4's tab";
  } else if (id >= B_PREV && id < B_UP) {
    // (its equip status one on or back - ULTRAKILL's ChangeEquipment: round Equipped, Alternate, Unequipped; no
    // Alternate where it has none)
    const INDEX v = (id - B_PREV) % 10;
    const BOOL bHasAlt = _iTab < 3;
    INDEX iNew = EquipOf(_iTab, v) + (id >= B_NEXT ? 1 : -1);
    if (iNew < 0) iNew = bHasAlt ? 2 : 1;
    else if (iNew == 2 && !bHasAlt) iNew = 0;
    else if (iNew > 2) iNew = 0;
    const INDEX iOff = OffBit(_iTab) << v;
    if (iNew == 0) weapons::us_iGunsOff |= iOff;
    else weapons::us_iGunsOff &= ~iOff;
    INDEX iNoAlts = 0;
    INDEX &iAlts = _iTab == 0 ? weapons::us_iRevolverAlt : _iTab == 1 ? weapons::us_iShotgunAlt : _iTab == 2 ?
      weapons::us_iNailgunAlt : iNoAlts;
    {
      if (iNew == 2) iAlts |= 1 << v;
      else iAlts &= ~(1 << v);
    }
    static const char *const astr[3] = { "Unequipped", "Equipped", "Alternate" };
    _strLast.PrintF("%s %s", VAR_NAME[_iTab][v], astr[iNew]);
  } else if (id >= B_UP) {
    // (its place in its slot: up one more, down one less - the one there takes its old place)
    const INDEX v = (id - B_UP) % 10;
    weapons::MoveVariant(_iTab, v, id >= B_DOWN ? -1 : 1);
    _strLast.PrintF("%s at %d", VAR_NAME[_iTab][v], weapons::VariantPlace(_iTab, v));
  }
  US_LOG(SB_TAG " shop: %s\n", _strLast.str_String);
};

BOOL OnAction(CEntity *pen, CPlayerAction &pa) {
  if (us_iTestShopClick > 0) {
    if (_bIn) {
      viewmodel::ShopTap();
      Click(us_iTestShopClick);
    }
    us_iTestShopClick = 0;
  }
  const BOOL bFire = (pa.pa_ulButtons & game::PLACT_FIRE) != 0;
  if (!_bIn) {
    _bFireWas = bFire;
    return FALSE;
  }
  // (in its zone the gun's away: fire is the finger's tap (its Punch's ShopTap), a click where it points)
  if (bFire && !_bFireWas) {
    viewmodel::ShopTap();
    if (_bPoint) Click(_iHover);
  }
  _bFireWas = bFire;
  pa.pa_ulButtons &= ~game::PLACT_FIRE;
  return TRUE;
};

static std::vector<float> _afV;
static std::vector<UBYTE> _aubC;

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (!us_bShop || !_bPlaced || !_bReadOk || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL ||
    _pGfx->GetCurrentAPI() != GAT_OGL || !apr.IsPerspective()) return;
  // (too far off to be seen: not drawn)
  const FLOAT3D vEye = apr->pr_ViewerPlacement.pl_PositionVector;
  if ((vEye - _vRoot).Length() > 150.0f) return;
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  // (inside the first room: in its slice of depth, over Sam's world - FirstRoom.h)
  if (firstroom::Inside()) {
    afRange[0] = firstroom::InsideRange()[0];
    afRange[1] = firstroom::InsideRange()[1];
  }
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  // its light: Sam's picture by its screen (D-025)
  static particles::LightCache lc;
  FLOAT afL[3] = { 1, 1, 1 };
  particles::CachedLight(pdp, apr, ToWorld(_vScreen), lc, afL);
  for (size_t i = 0; i < _aParts.size(); i++) {
    usmd::Model &md = _aParts[i].md;
    if (!md.bOk) continue;
    const INDEX ctV = (INDEX)md.afPos.size() / 3;
    _afV.resize(ctV * 3);
    _aubC.resize(ctV * 4);
    for (INDEX v = 0; v < ctV; v++) {
      FLOAT3D vView;
      aprC->PreClip(ToWorld(FLOAT3D(md.afPos[v * 3], md.afPos[v * 3 + 1], md.afPos[v * 3 + 2])), vView);
      _afV[v * 3] = vView(1);
      _afV[v * 3 + 1] = vView(2);
      _afV[v * 3 + 2] = vView(3);
      for (INDEX k = 0; k < 3; k++) _aubC[v * 4 + k] = (UBYTE)Clamp(afL[k] * _aParts[i].afCol[k] * 255.0f, 0.0f, 255.0f);
      _aubC[v * 4 + 3] = 255;
    }
    vmdraw::DrawWorld(afProj, afRange, usmd::Texture(md), &_afV[0], &md.afUV[0], &_aubC[0], ctV, &md.auIdx[0],
      (int)md.auIdx.size());
    if (_mdGlow.bOk) {
      for (INDEX v = 0; v < ctV * 4; v++) _aubC[v] = 255;
      vmdraw::DrawWorld(afProj, afRange, usmd::Texture(_mdGlow), &_afV[0], &md.afUV[0], &_aubC[0], ctV, &md.auIdx[0],
        (int)md.auIdx.size(), 1);
    }
  }
  // its screen, on in its zone: a canvas on it, a hair before it (seen from -z: its left at +x)
  if (_bIn) {
    const FLOAT3D vO(_vScreen(1) + _fScreenW * 0.5f, _vScreen(2) - _fScreenH * 0.5f, _vScreen(3) - 0.03f);
    FLOAT3D vO_, vX_, vY_;
    aprC->PreClip(ToWorld(vO), vO_);
    aprC->PreClip(ToWorld(vO + FLOAT3D(-_fScreenW / CW, 0, 0)), vX_);
    aprC->PreClip(ToWorld(vO + FLOAT3D(0, _fScreenH / CH, 0)), vY_);
    hud::WorldCanvas wc;
    wc.o = vO_;
    wc.ux = vX_ - vO_;
    wc.uy = vY_ - vO_;
    wc.afProj = afProj;
    wc.afRange = afRange;
    DrawScreen(wc, wo.wo_strName.str_String);
  }
  vmdraw::End();
};

BOOL InZone(void) { return us_bShop && _bIn; };

void OnFrame(void) {
  // (the game's time - none while it's paused or held by a TrueStop)
  const FLOAT tmNow = _pTimer->GetLerpedCurrentTick();
  const FLOAT fDt = _tmFrameLast < 0.0f ? 0.0f : Clamp(tmNow - _tmFrameLast, 0.0f, 0.25f);
  _tmFrameLast = tmNow;
  if (!us_bShop || !us_bShopMusic) {
    if (_bMusicOn) StopMusic();
    return;
  }
  // in its zone - past the jingle's wait the first time -: played, if not yet, and up; out of it: down, held at the bottom
  if (_bIn && _fJingleWait > 0.0f) _fJingleWait = Max(_fJingleWait - fDt, 0.0f);
  const BOOL bUp = _bIn && _fJingleWait == 0.0f;
  if (bUp && !_bMusicOn && !_bMusicMissing) StartMusic();
  if (!_bMusicOn || _psoMusic == NULL) return;
  _fMusicPitch = bUp ? Min(_fMusicPitch + fDt, 1.0f) : Max(_fMusicPitch - fDt, 0.0f);
  if (_fMusicPitch <= 0.0f) {
    if (!_bMusicHeld) {
      _psoMusic->Pause();
      _bMusicHeld = TRUE;
    }
  } else {
    if (_bMusicHeld) {
      _psoMusic->Resume();
      _bMusicHeld = FALSE;
    }
    if (_bMusicPitchOk) _psoMusic->SetPitch(Max(_fMusicPitch, 0.01f));
  }
  // (a stereo stream kept at its own speed: its volume alone comes and goes as the pitch would)
  const FLOAT fVol = MusicOff() ? 0.0f : Clamp(MUSIC_VOLUME * feel::us_fSoundVolume * _fGain *
    (_bMusicPitchOk ? 1.0f : _fMusicPitch), 0.0f, 4.0f);
  _psoMusic->SetVolume(fVol, fVol);
};

void Shutdown(void) {
  StopMusic();
  delete _psoMusic;
  _psoMusic = NULL;
};

void PlaceAt(const FLOAT3D &vFloor, FLOAT fHeading) {
  if (!_bRead) Read();
  _bPlaceTried = TRUE;
  _fHeading = fHeading;
  MakeRotationMatrixFast(_m, ANGLE3D(_fHeading, 0, 0));
  _vRoot = vFloor - FLOAT3D(0, _fFloor * U(), 0);
  _bPlaced = TRUE;
  US_LOG(SB_TAG " shop: stood in the first room at %.1f %.1f %.1f, heading %.0f\n", _vRoot(1), _vRoot(2), _vRoot(3),
    _fHeading);
};

void Reset(const CTString &strLevel) {
  _strLevel = strLevel;
  _ctIn = 0;
  music::Duck(FALSE);
  _bPlaced = _bPlaceTried = FALSE;
  _bIn = _bPoint = FALSE;
  _iHover = 0;
  // (a new level's shop - or none, the game stopped: its music not played yet, its jingle to come)
  StopMusic();
  feel::Stop(feel::SND_SHOPJINGLE);
  _bMusicMissing = FALSE;
  _fJingleWait = -1.0f;
  _tmFrameLast = -1.0f;
};

void PutBefore(CEntity *pen) {
  if (pen == NULL || !_bPlaced) {
    US_LOG(SB_TAG " shop: not stood\n");
    return;
  }
  // (on its floor at its zone's middle, looking at its screen's middle)
  const FLOAT3D vFeet = ToWorld(FLOAT3D(_vZone(1), _fFloor, _vZone(3) - _vZoneSize(3) * 0.25f));
  const FLOAT3D vEyes = vFeet + FLOAT3D(0, 1.6f, 0);
  FLOAT3D vTo = ToWorld(_vScreen) - vEyes;
  vTo.SafeNormalize();
  ANGLE3D a;
  DirectionVectorToAngles(vTo, a);
  pen->Teleport(CPlacement3D(vFeet + FLOAT3D(0, 0.05f, 0), ANGLE3D(a(1), a(2), 0)), FALSE);
  US_LOG(SB_TAG " shop: the player put before its screen\n");
};

CTString Status(void) {
  return CTString(0, "shop %s: %s; in its zone %d (%u times), arm %.2f, pointing %d at %.0f,%.0f, row %d; %u clicks, %u pushes; "
    "page %d tab %d; the revolvers' alternatives %d, unequipped %d, order %d %d, rail %d, slot 4 %d; its music %s, pitch %.2f, "
    "heard %.2f, jingle's wait %.2f, started %u; last: %s", us_bShop ? "on" : "off", !_bReadOk ? "not read" : !_bPlaced ? "not stood" :
    CTString(0, "stood at %.1f %.1f %.1f heading %.0f", _vRoot(1), _vRoot(2), _vRoot(3), _fHeading).str_String, _bIn,
    _ctIn, viewmodel::ShopWeight(), _bPoint, _fPX, _fPY, _iHover, _ctClicks, _ctPushes, _iPage, _iTab, weapons::us_iRevolverAlt, weapons::us_iGunsOff,
    weapons::us_iRevolverOrder, weapons::us_iShotgunOrder, weapons::us_iRailOrder, weapons::us_iRocketsOrder,
    !us_bShopMusic ? "off" : _bMusicMissing ? "missing" : !_bMusicOn ? "not played" : _bMusicHeld ? "held" : "playing",
    _fMusicPitch, _fGain, _fJingleWait, _ctMusicStarts, _strLast.str_String);
};

}; // namespace

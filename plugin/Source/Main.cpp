/* UltraSam - ULTRAKILL's movement and arsenal in Serious Sam Classic (TSE 1.07), Classics Patch plugin.
 *
 * Sam's player moves by V1's rules (Movement/UsRules.cpp, Movement/UsMove.cpp) on the SeriousBridge core's movement
 * takeover (core/sam/Movement.h); test commands come through the core's dev hook. Part of SeriousBridge: mechanics of
 * other games in Serious Sam.
 */
#include "StdH.h"
#include "SamGame.h"
#include "UsMove.h"
#include "Keys.h"
#include "Perf.h"
#include "Focus.h"
#include "Damage.h"
#include "Feel.h"
#include "Death.h"
#include "Doll.h"
#include "UsWeapons.h"
#include "Coins.h"
#include "Fist.h"
#include "Hook.h"
#include "Knockback.h"
#include "Enemies.h"
#include "TimeStop.h"
#include "EvenLerp.h"
#include "ShadowsAhead.h"
#include "Helper.h"
#include "RayGrid.h"
#include "Strazh.h"
#include "GameTime.h"
#include "Blood.h"
#include "Style.h"
#include "Hud.h"
#include "Particles.h"
#include "Chunks.h"
#include "Crit.h"
#include "Lights.h"
#include "Music.h"
#include "PixelLook.h"
#include "MenuStyle.h"
#include "Pickups.h"
#include "Shop.h"
#include "Nailgun.h"
#include "Rail.h"
#include "Drill.h"
#include "LevelName.h"
#include "DamageDebug.h"
#include "HitLog.h"
#include "RawMouse.h"
#include "DepthReads.h"
#include "SamProfile.h"
#include "Aim.h"
#include "Hammer.h"
#include "Flamer.h"
#include "Binds.h"
#include "Items.h"
#include "DualWield.h"
#include "Switches.h"
#include "Skips.h"
#include "LevelStats.h"
#include "V1Body.h"
#include "EndWindow.h"
#include "Checkpoints.h"
#include "Saves.h"
#include "OutOfBounds.h"
#include "Breakables.h"
#include "Bosses.h"
#include "Sweep.h"
#include "SavedSettings.h"
#include "FirstRoom.h"
#include "TubeFall.h"
#include "Shotgun.h"
#include "Rockets.h"
#include "Gasoline.h"
#include "Sharp.h"
#include "Saw.h"
#include "Clock.h"
#include "Blast.h"
#include "EnemyShots.h"
#include "SeriousCoop.h"
#include "Heat.h"
#include "Water.h"
#include "Cannon.h"
#include "Viewmodel.h"
#include "VmDraw.h"
#include "Beams.h"
#include "Movement.h"
#include "Player.h"
#include "SBridge.h"
#include "Finite.h"

// (the installer's too - installer/ultrasam_setup.py VERSION)
#define ULTRASAM_VERSION "1.0.0"

CLASSICSPATCH_DEFINE_PLUGIN(k_EPluginFlagGame, MakeVersion(1, 0, 0),
  "UltraSam", "UltraSam", "ULTRAKILL's movement and weapons for Serious Sam's player.");

// 1: UltraSam's mechanics on; 0: Sam's own
static INDEX us_bEnable = TRUE;
// dev: the version mark in the bottom left corner, the movement's state with it (off, not saved - the owner, 2026-11-03:
// "the debug at the bottom left, UltraSam's version and the stamina - take it away")
static INDEX us_bShowVersion = FALSE;
// dev: the speed (u/s) next to it
static INDEX us_bShowFps = FALSE;   // the frame rate under the speedometer

static ULONG _ctFrames = 0, _ctTicks = 0;
static BOOL _bHooked = FALSE;

// --- test hooks (tools/test_*.py): fire pressed for this many ticks (skips a level's intro); a weapon to select
// (Player.es WeaponType: 1 knife, 2 colt, 6 tommygun); keys held for the next ticks and the view turned every tick
static INDEX us_iTestFire = 0;
static INDEX us_iTestFireIn = 0;  // (tests) fire this many ticks on - with keys pressed by the tick (us_TestPress)
static INDEX us_iGLCost = 0;      // (tests) N: GL calls' costs measured N times in a row in a view (vmdraw::CostOf)
static INDEX us_iDepthProbe = 0;   // (tests) 1: Sam's depth at the view's middle, its range, the wall's distance there
static INDEX us_bTestFireOnPickUp = 0;   // tests: fire as the gun's PickUp starts (a quickdraw)
static INDEX us_iTestSelect = 0;
// (tests) Sam's own buttons (Player.es PLACT_* bits) held while it's set - the player's as they come from his keys
static INDEX us_iTestButtons = 0;
// (tests) Sam's third-person view's button: a press (an action with it, the next without) each one - V1's body seen
static INDEX us_iTestView = 0;
static BOOL _bViewSent = FALSE;
// (tests) coinadding by ticks, no console delivery between them - k: fire now, the revolver's key k ticks on, its
// alternate fire (a coin) the tick after (the owner, 2026-10-23: "coins thrown on while the beam goes - seen?")
static INDEX us_iTestCoinAdd = 0;
static INDEX _iCoinAddTick = -1, _iCoinAddAt = 0;
static INDEX us_iTestTicks = 0;
static FLOAT us_fTestForward = 0.0f;
static FLOAT us_fTestSide = 0.0f;
static INDEX us_bTestJump = FALSE;
static INDEX us_bTestDash = FALSE;
static INDEX us_bTestDashOnCharge = FALSE;   // tests: a dash sideways as a charging Werebull comes within 6 m (OLE!)
static INDEX us_bTestSlide = FALSE;
static FLOAT us_fTestTurn = 0.0f;
// damage of this much to the player on the given tick from now (1: the next one) - us_TestDamage at a tick's precision
static FLOAT us_fTestDamage = 10.0f;
static INDEX us_iTestDamageAt = 0;
// the stamina set to this (bars) on the next tick (-1: leave it)
static FLOAT us_fTestStamina = -1.0f;
// a tap of the dash key at this fraction of the next tick (-1: none) - sub-tick input (D-017)
static FLOAT us_fTestDashAt = -1.0f;
static BOOL _bFireSent = FALSE, _bKeysSent = FALSE;

// keys by the tick (as SeriousHL's hl_TestKeys): "s2,-3,j1,-1,j1" - f b l r (forward, back, left, right), j jump,
// s slide/slam, h dash, c Sam's crouch, x fire, a the alternate fire, - nothing; the number is how many ticks they're held
struct TestKeys { FLOAT fForward, fSide; BOOL bJump, bSlide, bDash, bDuck, bFire, bAlt; INDEX ctTicks; };
static TestKeys _atkScript[64];
static INDEX _ctScript = 0, _iScript = 0;
static BOOL _bScriptSent = FALSE;

// ------------------------------------------------------------------
// Console
// ------------------------------------------------------------------
static ULONG _ctSamGunSeen = 0;   // frames the gun seen wasn't the one Sam holds (us_Status)

// Tests: a save of their own, never among the player's (Mods\UltraSam\ - CLAUDE.md rule 5): saved once the level is up,
// each check loads it instead of starting the level again past its intro and Netricsa (the owner's idea, 2026-10-18)
static const char *TEST_SAVE = "Mods\\UltraSam\\TestStart.sav";

// Debugging: the next frame grabbed into Mods\UltraSam\Shots\<name>.tga (from inside the game: its window may be
// behind others)
static CTString _strShot = "";
// tests: the screen shot this many seconds of the game on (Shots/later.tga) - a moment the console's delay would miss
static FLOAT us_fTestShotIn = 0.0f;
static DOUBLE _tmShotAt = -1.0;   // (as drawn - gametime::Drawn)
// tests: this many frames in a row (Shots/burst_NNN.tga) - an animation looked at frame by frame (the audit, 2026-10-20)
static INDEX us_iShotBurst = 0;
static INDEX _iBurstWas = 0, _iBurstAt = 0;

static void GrabShot(CDrawPort *pdp) {
  const FLOAT fOnSpawn = particles::ShotRequest();
  if (fOnSpawn > 0.0f) us_fTestShotIn = fOnSpawn;
  if (us_fTestShotIn > 0.0f) {
    _tmShotAt = gametime::Drawn() + us_fTestShotIn;
    us_fTestShotIn = 0.0f;
  }
  if (_tmShotAt > 0.0 && gametime::Drawn() >= _tmShotAt) {
    _tmShotAt = -1.0;
    _strShot = "later";
  }
  // (a burst: frames in a row - burst_000.tga on, each one's game time logged; as tools/ukprobe's "burst")
  if (_strShot == "" && us_iShotBurst > 0) {
    if (_iBurstWas <= 0) _iBurstAt = 0;   // (a new burst)
    _strShot.PrintF("burst_%03d", _iBurstAt);
    US_LOG(SB_TAG " burst %d at %.4f\n", _iBurstAt, gametime::Drawn());
    _iBurstAt++;
    us_iShotBurst--;
  }
  _iBurstWas = us_iShotBurst;
  if (_strShot == "" || pdp == NULL) return;
  CreateDirectoryA((_fnmApplicationPath + "Mods\\UltraSam\\Shots").str_String, NULL);
  const CTFileName fnm = CTString("Mods\\UltraSam\\Shots\\") + _strShot + ".tga";
  _strShot = "";
  try {
    CImageInfo ii;
    pdp->GrabScreen(ii, 0);
    ii.SaveTGA_t(fnm);
    US_LOG(SB_TAG " shot saved: %s\n", fnm.str_String);
  } catch (char *strError) {
    CPrintF(SB_TAG " shot: %s\n", strError);
  }
};

// Right after Sam's world is drawn from a view (the doll's picture, depth tested).
static void US_OnPreDraw(CDrawPort *pdp) {
  perf::Marked(perf::MARK_PREDRAW);
  perf::GameClock();
  pixellook::OnPreDraw();
  feel::ShakeFrameOn(us_bEnable ? player::Local() : NULL);
  // (the eyes out of the map, the shake's place counted: Sam's whole level not drawn from there - OutOfBounds.h)
  oob::OnPreDraw(pdp, us_bEnable);
  // (the world's shadow maps made ahead, a few a frame, before Sam draws: ShadowsAhead.h)
  shadows::OnPreDraw();
  // (Sam's body never drawn - V1 in its place: V1Body.h)
  v1body::OnPreDraw();
  // (last: the effects' build asked of the helper thread, beside Sam's drawing of his world - joined at the view's start)
  CEntity *penMe = player::Local();
  particles::Kick(penMe != NULL ? penMe->GetWorld() : NULL);
  // (and the gun's skinning: the other worker - Viewmodel.h)
  viewmodel::Kick();
};

static void US_OnPostDraw(CDrawPort *pdp) {
  perf::Marked(perf::MARK_POSTDRAW);
  feel::ShakeFrameOff(player::Local());
  v1body::OnPostDraw();
};

static void US_OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp) {
  perf::Marked(perf::MARK_VIEW_IN);
  // (first: the effects' build on the helper thread done - built while Sam drew; nothing of ours touches them before)
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_PARTICLES); particles::Join(); }
  strazh::NoteView(apr);
  // (D-025's screen reads without the stall: the answers whose fences have passed read back first; the view's asks
  // fenced as it ends)
  if (particles::us_bLightAsync) vmdraw::AsyncPoll();
  // (Sam's world drawn, his flares' depth reads in it: fenced, the come ones taken)
  depthreads::OnView();
  struct ViewOut { ~ViewOut() { vmdraw::AsyncClose(); perf::Marked(perf::MARK_VIEW_OUT); } } viewOut;
  // (each timed: Perf.h)
  if (us_iGLCost > 0 && vmdraw::Ready()) {
    const INDEX ct = us_iGLCost;
    us_iGLCost = 0;
    static const char *astr[] = { "glGetIntegerv", "glGetFloatv(projection)", "glPushAttrib(all)+pop",
      "glPushClientAttrib(all)+pop", "vmdraw Begin+End", "glGetError" };
    CTString str = "gl cost (us each):";
    for (INDEX i = 0; i < 6; i++) str += CTString(0, " %s %.2f;", astr[i], vmdraw::CostOf(i, ct) * 1e6);
    const double d0 = perf::Now();
    for (INDEX i = 0; i < ct; i++) { BeginModelRenderingView(apr, pdp); EndModelRenderingView(); }
    str += CTString(0, " BeginModelRenderingView+End %.2f", (perf::Now() - d0) / ct * 1e6);
    US_LOG(SB_TAG " %s\n", str.str_String);
  }
  if (us_iDepthProbe != 0 && penViewer != NULL) {
    us_iDepthProbe = 0;
    float afRange[2];
    const PIX x = pdp->dp_MinI + pdp->GetWidth() / 2, y = pdp->dp_MinJ + pdp->GetHeight() / 2;
    const float fDepth = vmdraw::ReadDepthAt(x, pdp->dp_Raster->ra_Height - 1 - y, afRange);
    const CPlacement3D plV = apr->pr_ViewerPlacement;
    FLOATmatrix3D m;
    MakeRotationMatrixFast(m, plV.pl_OrientationAngle);
    CCastRay cr(penViewer, plV.pl_PositionVector, plV.pl_PositionVector + FLOAT3D(0, 0, -1000.0f) * m);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    wo.CastRay(cr);
    US_LOG(SB_TAG " depth probe: %.6f at the middle, range now %g..%g; the wall %.2f m off; near %g far %g, buffer %g..%g; "
      "background viewer %s\n", fDepth, afRange[0], afRange[1], cr.cr_penHit != NULL ? cr.cr_fHitDistance : -1.0f,
      apr->pr_NearClipDistance, apr->pr_FarClipDistance, apr->pr_fDepthBufferNear, apr->pr_fDepthBufferFar,
      wo.GetBackgroundViewer() != NULL ? "set" : "none");
  }
  { perf::Scope s(perf::RV_DOLL); doll::OnRenderView(wo, penViewer, apr, pdp); }
  // (the coins into the world's depth, before the gun clears it)
  { perf::Scope s(perf::RV_COINS); coins::OnRenderView(wo, penViewer, apr, pdp); }
  // (V1 where Sam's body would be - a view not his own eyes': into the world's depth, before the gun clears it)
  { perf::Scope s(perf::RV_V1BODY); v1body::OnRenderView(wo, penViewer, apr, pdp); }
  // (ULTRAKILL's effects too - the gasoline's at the muzzle placed by this frame's view first)
  gasoline::PlaceMuzzle(apr->pr_ViewerPlacement);
  // (the checkpoints' banners first: their read of what's behind them (one each 8 frames) before the frame's two reads
  // are taken - the pickups' took them all, the banners never read, 2026-10-27)
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_CHECKPOINTS); checkpoints::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_PARTICLES); particles::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_CHUNKS); chunks::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_CANNON); cannon::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_SHOTGUN); shotgun::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_ROCKETS); rockets::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_ENEMYSHOTS); enemyshots::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_PICKUPS); pickups::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_FIRSTROOM); firstroom::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_NAILGUN); nailgun::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_RAIL); rail::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_DRILL); drill::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_SHOP); shop::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_SAW); saw::OnRenderView(wo, penViewer, apr, pdp); }
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_GASOLINE); gasoline::OnRenderView(wo, apr, pdp); }
  { perf::Scope s(perf::RV_CRIT); crit::OnRenderView(wo, apr, pdp); }
  // (the Whiplash's line and hook: in the world's depth)
  { perf::Scope s(perf::RV_FIST); hook::OnRenderView(wo, apr, pdp); }
  // (the slam's ring by ULTRAKILL's shader: after all the rest, its depth written)
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_PARTICLES); particles::DrawLast(); }
  // (the tube's fall at a level's start: over all of the world and our effects in it, under the gun and the HUD)
  { perf::Scope s(perf::RV_PARTICLES); perf::SubScope ss(perf::SUB_FIRSTROOM); tubefall::OnRenderView(wo, apr, pdp); }
  // (last: it clears the depth for the gun)
  { perf::Scope s(perf::RV_VIEWMODEL); if (penViewer == player::Local()) weapons::SyncView(penViewer);
    if (penViewer == player::Local()) timestop::OnRenderView(apr);
    { const unsigned long ulD = vmdraw::Draws(); viewmodel::OnRenderView(wo, penViewer, apr, pdp);
      perf::AddDraws(perf::DRAWS_VM, vmdraw::Draws() - ulD); }
    // (a self-check: frames the gun seen wasn't the one Sam holds - his own model of a gun of ours left to be seen, or
    // ours of another: his shotgun drawn in the cannon's place after a switch, the owner saw)
    if (penViewer == player::Local() && apr.IsPerspective()) {
      const INDEX iWant = weapons::ViewNow(penViewer);
      // (none while V1's not activated - the tube's fall: no gun at all, Sam's hidden)
      if (iWant > 0 && !viewmodel::Off() && (viewmodel::DrawnNow() != iWant || !viewmodel::SamWeaponHidden())) _ctSamGunSeen++;
    }
  }
  { perf::Scope s(perf::RV_FIST); fist::OnRenderView(wo, penViewer, apr, pdp); }
  { perf::Scope s(perf::RV_BLOOD); blood::OnRenderView(pdp); }
  { perf::Scope s(perf::RV_HUD); const unsigned long ulD = vmdraw::Draws(); hud::OnRenderView(pdp);
    perf::AddDraws(perf::DRAWS_HUD, vmdraw::Draws() - ulD); }
  { perf::Scope s(perf::RV_VIEWMODEL); const unsigned long ulD = vmdraw::Draws(); viewmodel::DrawArmLate(pdp);
    perf::AddDraws(perf::DRAWS_VM, vmdraw::Draws() - ulD); }
  { perf::Scope s(perf::RV_HUD); hud::DrawLate(pdp); }
};

// (a polygon's kind by how much its plane faces up: a wall, a slope too steep to walk, a floor)
enum ClipKind { CK_OTHER, CK_WALL, CK_SLOPE, CK_FLOOR };

// Dev: the paper clip's flight recorder - with us_bRecord on, every tick of the local player kept in a ring of the last
// minute (UltraSam on or off): its time, place, speed, view, ground under him, sectors it's in; us_RecDump("seconds")
// prints them ("rec: ...") - the owner's real clip, tick by tick, for the robot to repeat
INDEX us_bRecord = FALSE;
struct RecTick {
  FLOAT tm;
  FLOAT3D v, vSpeed, vGround, vStandOn;  // vStandOn: the stood-on polygon's own plane (0: none) - not vGround: an edge's
  FLOAT3D vGravity;                      // its gravity's direction (MovableEntity's test: gravity . plane < gravity . ref)
  FLOAT fHeading, fPitch;
  INDEX ctSectors;
  BOOL bGround;
};
static const INDEX REC_TICKS = 1200;
static RecTick _arecTicks[REC_TICKS];
static INDEX _ctRec = 0;

static void RecordTick(CEntity *pen) {
  if (!us_bRecord) return;
  CMovableEntity *pmen = (CMovableEntity *)pen;
  RecTick &rt = _arecTicks[_ctRec % REC_TICKS];
  rt.tm = _pTimer->CurrentTick();
  rt.v = pen->GetPlacement().pl_PositionVector;
  rt.vSpeed = pmen->en_vCurrentTranslationAbsolute;
  rt.bGround = pmen->en_penReference != NULL;
  rt.vGround = rt.bGround ? pmen->en_vReferencePlane : FLOAT3D(0, 0, 0);
  rt.vStandOn = pmen->en_pbpoStandOn != NULL ? (FLOAT3D &)pmen->en_pbpoStandOn->bpo_pbplPlane->bpl_plAbsolute
                                             : FLOAT3D(0, 0, 0);
  rt.vGravity = pmen->en_vGravityDir;
  rt.fHeading = pen->GetPlacement().pl_OrientationAngle(1);
  rt.fPitch = ((CPlayerEntity *)pen)->en_plViewpoint.pl_OrientationAngle(2);
  rt.ctSectors = 0;
  {FOREACHSRCOFDST(pen->en_rdSectors, CBrushSector, bsc_rsEntities, pbsc)
    rt.ctSectors++;
  ENDFOR}
  _ctRec++;
};

// ------------------------------------------------------------------
// Events
// ------------------------------------------------------------------
static void TestTick(CEntity *pen) {
  // (a tick counts once an action with the keys has gone: the client sends actions more often than the game ticks)
  if (us_iTestFire > 0 && _bFireSent) us_iTestFire--;
  _bFireSent = FALSE;
  if (us_iTestFireIn > 0 && --us_iTestFireIn == 0) us_iTestFire = 1;
  if (us_iTestCoinAdd > 0) {
    _iCoinAddAt = us_iTestCoinAdd;
    _iCoinAddTick = 0;
    us_iTestCoinAdd = 0;
    us_iTestFire = 1;
    US_LOG(SB_TAG " coinadd: fire at %.2f\n", _pTimer->CurrentTick());
  } else if (_iCoinAddTick >= 0) {
    _iCoinAddTick++;
    if (_iCoinAddTick == _iCoinAddAt) {
      weapons::us_iTestSlot = 1;
      US_LOG(SB_TAG " coinadd: the revolver's key at %.2f\n", _pTimer->CurrentTick());
    } else if (_iCoinAddTick == _iCoinAddAt + 1) {
      weapons::us_iTestAlt = 1;
      _iCoinAddTick = -1;
      US_LOG(SB_TAG " coinadd: a coin thrown at %.2f\n", _pTimer->CurrentTick());
    }
  }
  // (held from its start, as a player's finger: the revolver's PickUp before it's ready - 0.364 s - swallowed a tick's tap)
  if (us_bTestFireOnPickUp && viewmodel::GunClip() == "PickUp") {
    us_bTestFireOnPickUp = 0;
    us_iTestFire = 12;
  }
  if (us_iTestTicks > 0 && _bKeysSent) {
    us_iTestTicks--;
    if (us_fTestTurn != 0.0f) ((CPlayerEntity *)pen)->en_plViewpoint.pl_OrientationAngle(1) += us_fTestTurn;
  }
  if (_iScript < _ctScript && _bScriptSent && --_atkScript[_iScript].ctTicks <= 0) {
    if (++_iScript >= _ctScript) US_LOG(SB_TAG " test keys done\n");
  }
  _bScriptSent = FALSE;
  _bKeysSent = FALSE;
};

// Every world's shadows brought up to date at its first tick (Classics Patch's UpdateShadows): Sam's TFE levels in TSE
// come with their shadow maps unfit - floors and walls black until they're redone; the patch's own gam_bAutoUpdateShadows
// does it on a save's load only, and may be off
INDEX us_bUpdateShadows = TRUE;
// The guns', the effects' models, the HUD's pictures, our sounds read at a world's load - its screen up already (each
// one's first use read it then: a 10-40 ms frame, its first read from the disk far more - a 476 ms one, 2026-10-27).
// 0: at their first use, as before
INDEX us_bPreload = TRUE;
static BOOL _bShadowsDue = FALSE;

static void US_OnStep(void) {
  perf::Scope sPerf(perf::STEP_HOOK);
  CEntity *pen = GetGameAPI()->IsGameOn() ? player::Local() : NULL;
  if (pen == NULL) {
    movement::Track(NULL);
    return;
  }
  _ctTicks++;
  if (_bShadowsDue) {
    _bShadowsDue = FALSE;
    if (us_bUpdateShadows) {
      _pShell->Execute("UpdateShadows();");
      US_LOG("[UltraSam] the world's shadows updated\n");
    }
  }
  { perf::TickScope ts(perf::TS_TESTS); TestTick(pen);
  RecordTick(pen); }
  if (us_fTestStamina >= 0.0f) {
    usmove::SetStamina(us_fTestStamina);
    us_fTestStamina = -1.0f;
  }
  if (us_iTestDamageAt > 0 && --us_iTestDamageAt == 0) {
    damage::TestDamage(pen, CTString(0, "%f", us_fTestDamage).str_String);
  }
  movement::Track(us_bEnable ? pen : NULL);
  // (ULTRAKILL's water: Sam's swim state off him - UsMove.h)
  if (us_bEnable) usmove::NoSwim(pen);
  // Sam's voice and body sounds stopped as they start (this tick's), V1's hurt and death (Feel.h)
  { perf::TickScope ts(perf::TS_FEEL); feel::SilenceSam(pen, us_bEnable && usmove::us_bMove);
  // (the camera's rules at rest the ticks our movement doesn't take - Sam's swimming: Feel.h)
  if (us_bEnable) feel::CameraAtRest(pen); }
  // ULTRAKILL's death screen (Death.h)
  { perf::TickScope ts(perf::TS_DEATH); death::OnStep(pen, us_bEnable && usmove::us_bMove); }
  { perf::TickScope ts(perf::TS_DOLL); doll::OnStep(); }
  // Dual Wield's copies' shots due now, before the shots' and the blasts' own steps - as the gun's own, made in this tick's
  // action before them: each one's first step this tick, not the next (a copy's overpump blast came on him a tick late,
  // 0.1 s after the gun's - out of a dash that had dodged the gun's own; ULTRAKILL's, its Invoke 0.05 s on, inside it -
  // the owner, 2026-11-20: "with Dual Wield the green shotgun's blast can't be dodged: the first yes, the second hurts")
  { perf::TickScope ts(perf::TS_DUALWIELD); dualwield::OnStep(pen); }
  { perf::TickScope ts(perf::TS_COINS); coins::OnStep(pen); }
  { perf::TickScope ts(perf::TS_SHOTGUN); shotgun::OnStep(pen); }
  { perf::TickScope ts(perf::TS_ROCKETS); rockets::OnStep(pen); }
  { perf::TickScope ts(perf::TS_CHUNKS); chunks::OnStep(pen); }
  { perf::TickScope ts(perf::TS_GASOLINE); gasoline::OnStep(pen); }
  { perf::TickScope ts(perf::TS_FIRSTROOM); firstroom::OnStep(pen); tubefall::OnStep(pen); }
  { perf::TickScope ts(perf::TS_NAILGUN); nailgun::OnStep(pen); }
  { perf::TickScope ts(perf::TS_RAIL); rail::OnStep(pen); }
  { perf::TickScope ts(perf::TS_DRILL); drill::OnStep(pen); }
  { perf::TickScope ts(perf::TS_LEVELNAME); levelname::OnStep(pen); }
  { perf::TickScope ts(perf::TS_HAMMER); hammer::OnStep(pen);
  flamer::OnStep(pen); }
  { perf::TickScope ts(perf::TS_SHOP); shop::OnStep(pen); }
  { perf::TickScope ts(perf::TS_SHARP); sharp::OnStep(pen); }
  { perf::TickScope ts(perf::TS_HITS); weapons::FlushHits(pen); }
  { perf::TickScope ts(perf::TS_TIMESTOP); timestop::OnStep(); }
  { perf::TickScope ts(perf::TS_SAW); saw::OnStep(pen); }
  { perf::TickScope ts(perf::TS_BLAST); blast::OnStep(pen); }
  { perf::TickScope ts(perf::TS_CANNON); cannon::OnStep(pen); }
  { perf::TickScope ts(perf::TS_ITEMS); items::OnStep(pen); }
  { perf::TickScope ts(perf::TS_FIST); fist::OnStep(pen); }
  // (the scorpions' shots of ours fly after the punch has looked along their way this tick - D-068: each step of theirs
  // in its look, their first too. They flew before it till 2026-12-02: at 300 m/s a step is 15 m, and a scorpion nearer
  // than that had each shot on him in its first step, gone before the punch saw it - none parried from 7-11 m, however
  // the punch was timed)
  { perf::TickScope ts(perf::TS_ENEMYSHOTS); enemyshots::OnStep(pen); }
  { perf::TickScope ts(perf::TS_HOOK); hook::OnStep(pen); }
  { perf::TickScope ts(perf::TS_KNOCKBACK); knockback::OnStep(); }
  // (UltraSam off: Sam's own health - V1's line of 100 doesn't cut his items)
  { perf::TickScope ts(perf::TS_DAMAGE); damage::OnStep(us_bEnable ? pen : NULL); }
  damage::HookLarva();
  { perf::TickScope ts(perf::TS_BLOOD); blood::OnStep(pen); }
  { perf::TickScope ts(perf::TS_STYLE); style::OnStep(pen); }
  { perf::TickScope ts(perf::TS_LEVELSTATS); levelstats::OnStep(pen); }
  v1body::OnStep(pen);
  // out of the map: back to the safe ground (OutOfBounds.h)
  if (us_bEnable) { perf::TickScope ts(perf::TS_OOB); oob::OnStep(pen); }
  // the checkpoints: the respawn put through, the level's start and each one reached saved (Checkpoints.h)
  if (us_bEnable) { perf::TickScope ts(perf::TS_LEVELSTATS); checkpoints::OnStep(pen); }
};

// the look as it was when the real input began to be ignored (Sam's action carries it summed up: held, it doesn't turn)
static BOOL _bLookHeld = FALSE;
static ANGLE3D _aHeldRotation, _aHeldViewRotation;

static void US_OnPlayerAction(INDEX iClient, INDEX iPlayer, CPlayerAction &pa, INDEX iResent) {
  perf::Scope sPerf(perf::ACTION_HOOK);
  const BOOL bFresh = iResent < 0;
  // tests (us_bIgnoreKeys): none of the real input gets in - mouse, movement keys, jump, buttons; only the test hooks
  // below move him, so someone at the PC can't spoil a run
  if (keys::us_bIgnoreKeys) {
    if (!_bLookHeld) {
      _aHeldRotation = pa.pa_aRotation;
      _aHeldViewRotation = pa.pa_aViewRotation;
      _bLookHeld = TRUE;
    }
    pa.pa_vTranslation = FLOAT3D(0, 0, 0);
    pa.pa_aRotation = _aHeldRotation;
    pa.pa_aViewRotation = _aHeldViewRotation;
    pa.pa_ulButtons = 0;
  } else {
    _bLookHeld = FALSE;
  }
  // (the tube's fall - V1 not activated yet: his moves and buttons none; the look free - TubeFall.h)
  if (keys::Locked()) {
    pa.pa_vTranslation = FLOAT3D(0, 0, 0);
    pa.pa_ulButtons = 0;
  }
  // (tests: Sam's own buttons held as the player's would be - Player.es PLACT_*, its bits)
  if (us_iTestButtons != 0) pa.pa_ulButtons |= (ULONG)us_iTestButtons;
  // (a switch under his aim: not by USE - by a punch, Switches.h)
  switches::OnAction(player::Local(), pa);
  // (a level's intro: skipped by his fire - Skips.h)
  skips::OnAction(player::Local(), pa, bFresh);
  if (us_iTestFire > 0) {
    pa.pa_ulButtons |= game::PLACT_FIRE;
    _bFireSent = TRUE;
  }
  if (bFresh && us_iTestView > 0) {
    if (!_bViewSent) pa.pa_ulButtons |= game::PLACT_3RD_PERSON_VIEW;
    else us_iTestView--;
    _bViewSent = !_bViewSent;
  }
  if (bFresh && us_iTestSelect != 0) {
    const INDEX iShift = game::PLACT_SELECT_WEAPON_SHIFT;
    pa.pa_ulButtons = (pa.pa_ulButtons & ~(0x1FUL << iShift)) | ((ULONG)(Abs(us_iTestSelect) & 0x1F) << iShift);
    // (over 0: a test's selection, let through; under 0: as the player's own key of his - kept out as his are)
    if (us_iTestSelect > 0) weapons::TestSelects();
    us_iTestSelect = 0;
  }
  CEntity *pen = us_bTestDashOnCharge ? (CEntity *)player::Local() : NULL;
  if (us_bTestDashOnCharge && bFresh && pen != NULL) {
    FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, itenB) {
      CEntity *penE = itenB;
      if (!(penE->GetFlags() & ENF_ALIVE) || !(penE->GetPhysicsFlags() & EPF_MOVABLE) ||
        !IsDerivedFromClass(penE, "Enemy Run Into")) continue;
      const FLOAT3D vTo = pen->GetPlacement().pl_PositionVector - penE->GetPlacement().pl_PositionVector;
      if (vTo.Length() > 6.0f || (((CMovableEntity *)penE)->en_vCurrentTranslationAbsolute % FLOAT3D(vTo).SafeNormalize()) < 5.0f) continue;
      us_bTestDashOnCharge = FALSE;
      us_fTestForward = 0.0f;
      us_fTestSide = 1.0f;
      us_bTestDash = TRUE;
      us_iTestTicks = 4;
      break;
    }
  }
  if (us_iTestTicks > 0) {
    // the keys as Sam's controls put them into an action (as SeriousHL's test hooks do)
    pa.pa_vTranslation = FLOAT3D(us_fTestSide * 10.0f, us_bTestJump ? 11.0f : 0.0f, -us_fTestForward * 10.0f);
    _bKeysSent = TRUE;
  }
  BOOL bScriptDash = FALSE, bScriptSlide = FALSE;
  if (_iScript < _ctScript) {
    const TestKeys &tk = _atkScript[_iScript];
    pa.pa_vTranslation = FLOAT3D(tk.fSide * 10.0f, tk.bJump ? 11.0f : tk.bDuck ? -11.0f : 0.0f, -tk.fForward * 10.0f);
    bScriptDash = tk.bDash;
    bScriptSlide = tk.bSlide;
    if (tk.bFire) pa.pa_ulButtons |= game::PLACT_FIRE;
    if (tk.bAlt) weapons::us_iTestAlt = Max(weapons::us_iTestAlt, (INDEX)1);
    _bScriptSent = TRUE;
  }
  // the test hooks' V1 keys, for the rules' next tick (the real ones are read every frame: keys::SampleFrame)
  if (bFresh) {
    usmove::SetKeys((us_iTestTicks > 0 && us_bTestDash) || bScriptDash, (us_iTestTicks > 0 && us_bTestSlide) || bScriptSlide);
  }
  // (the death screen up: Sam's fire to respawn kept out - R restarts, as in ULTRAKILL; the level's end window: its fire
  // is the window's, not a shot as the game goes on)
  if (death::Showing() || levelstats::Holding()) pa.pa_ulButtons &= ~game::PLACT_FIRE;
  movement::OnAction(pa, bFresh);
};

static void US_OnWorldLoad(CWorld *pwo, const CTFileName &fnmWorld) {
  strazh::OnWorldLoad(fnmWorld);
  // (Sam's desert heat: its damage taken away before the world's first tick - Heat.h)
  heat::OnWorldLoad(pwo);
  // (its bodies of water - the current's "same water", Water.h)
  water::OnWorldLoad(pwo);
  _bShadowsDue = TRUE;
  usmove::Release(TRUE); // a new player entity: the next tick takes him from scratch (the old one gone with its world)
  // (tests' held look - us_bIgnoreKeys: taken again from the new player's first action, not the one before the load -
  // 02.12: after stopseries' turn held, the views drawn after each load turned 240 degrees from where he looked)
  _bLookHeld = FALSE;
  death::Reset();
  doll::Reset();
  hud::Open();
  weapons::Reset();
  // (a level's own file - a save's load gives the save's)
  if (pwo != NULL && fnmWorld.FileExt() == ".wld") weapons::NewLevel();
  coins::Reset();
  shotgun::Reset();
  rockets::Reset();
  gasoline::Reset();
  blast::Reset();
  enemyshots::Reset();
  fist::Reset();
  hook::Reset();
  rclock::Reset();
  knockback::Reset();
  timestop::Reset();
  damage::Reset();
  blood::Reset();
  style::Reset();
  levelstats::OnWorldLoad(pwo, fnmWorld);
  checkpoints::OnWorldLoad(pwo, fnmWorld);
  oob::Reset();
  oob::ViewReset();
  shadows::Reset();
  breakables::Reset();
  particles::Reset();
  chunks::Reset();
  particles::Preload();
  lights::Reset();
  pixellook::Reset();
  pickups::Reset();
  shop::Reset(pwo != NULL ? pwo->wo_fnmFileName.FileName() : fnmWorld.FileName());
  nailgun::Reset();
  rail::Reset();
  beams::Reset();
  sweep::Reset();
  raygrid::Reset();
  drill::Reset();
  hammer::Reset();
  flamer::Reset();
  // (the world's own file: on a save's load fnmWorld is the save - its level then "not in the table", the default track)
  music::Reset(pwo != NULL && pwo->wo_fnmFileName != "" ? pwo->wo_fnmFileName : fnmWorld);
  bosses::OnWorldLoad(pwo != NULL && pwo->wo_fnmFileName != "" ? pwo->wo_fnmFileName : fnmWorld);
  // (the level's name: a level's own start only - a save's load gives the save's file)
  levelname::Reset(pwo, fnmWorld);
  dmgdebug::Reset();
  hitlog::Reset(pwo != NULL ? pwo->wo_fnmFileName : fnmWorld, fnmWorld);
  firstroom::Reset(pwo != NULL ? pwo->wo_fnmFileName.FileName() : fnmWorld.FileName());
  // (after the first room's: a level of its plays its own pit instead; the music's hold set again by it first)
  tubefall::Reset(pwo, fnmWorld);
  cannon::Reset();
  items::Reset();
  dualwield::Reset();
  feel::ForgetHealth();
  feel::FindSpeakers(pwo);
  if (us_bPreload) {
    const double d0 = perf::Now();
    viewmodel::Preload();
    const double d1 = perf::Now();
    hud::Preload();
    const double d2 = perf::Now();
    nailgun::Preload();
    rockets::Preload();
    saw::Preload();
    coins::Preload();
    drill::Preload();
    shotgun::Preload();
    chunks::Preload();
    pickups::Preload();
    v1body::Preload();
    const double d3 = perf::Now();
    feel::Preload();
    const double d4 = perf::Now();
    if (d4 - d0 >= 0.001) {
      US_LOG(SB_TAG " preload: read ahead in %.0f ms - the guns %.0f, the HUD's pictures %.0f, the models %.0f, the sounds "
        "%.0f\n", (d4 - d0) * 1000.0, (d1 - d0) * 1000.0, (d2 - d1) * 1000.0, (d3 - d2) * 1000.0, (d4 - d3) * 1000.0);
    }
  }
};

// A save loaded (a quick load - the respawn's - may be the same world: no world load comes) - all as on a world's load
static void US_OnGameLoad(const CTFileName &fnmSave) {
  US_OnWorldLoad(IWorld::GetWorld(), fnmSave);
};

// A game saved: the level's run keeps its numbers with it (loaded again - back to them, LevelStats.h)
static void US_OnGameSave(const CTFileName &fnmSave) {
  levelstats::OnGameSave(fnmSave);
};

static void US_OnGameStop(void) {
  timestop::Reset();
  death::Reset();
  doll::Reset();
  usmove::Release();
  music::Stop();
  // (the shop's own music a game sound with no entity: not left playing over the title menu)
  shop::Reset("");
  levelstats::OnGameStop();
};

// Every entity event sent: the level's run counts deaths, stopped spawners, secrets, its end (LevelStats.h)
static void US_OnSendEvent(CEntity *pen, const CEntityEvent &ee) {
  levelstats::OnSendEvent(pen, ee);
};

// After everything is drawn (over the menu and the console too): the dev hook, the version mark (and the speed).

static void US_OnFrame(CDrawPort *pdp) {
  perf::FrameBegins();
  perf::Scope sPerf(perf::FRAME_HOOK);
  _ctFrames++;
  focus::OnFrame();
  viewmodel::OnFrame();
  feel::OnFrame();
  weapons::OnFrame();
  nailgun::OnFrame();
  lights::OnFrame();
  music::OnFrame();
  shop::OnFrame();
  pixellook::OnFrame();
  menustyle::OnFrame(pdp);
  skips::OnFrame();
  // (the level's end window: its steps and fire; done - the level's change let go)
  endwindow::OnFrame();
  levelstats::OnFrame();
  // (a checkpoint's special save: made between the ticks)
  checkpoints::OnFrame();
  saves::OnFrame();
  timestop::OnFrame();
  fist::OnFrame();
  hook::OnFrame();
  // (a test bot's keys first: read by the frame's sampling as real ones)
  usmove::BotFrame();
  // V1's keys, with the time in the tick they came (D-017)
  binds::Sync();
  keys::SampleFrame();
  // (and every frame: one started between ticks mustn't reach the mixer either)
  if (us_bEnable && usmove::us_bMove && GetGameAPI()->IsGameOn()) {
    CEntity *penSilence = player::Local();
    if (penSilence != NULL) feel::SilenceSam(penSilence, TRUE);
  }
  if (us_fTestDashAt >= 0.0f) {
    keys::InjectTap(keys::KEY_DASH, us_fTestDashAt);
    us_fTestDashAt = -1.0f;
  }
  death::OnFrame(pdp);
  // (the level's end window over all of Sam's picture - his camera's fade-out at a level's end too: Hud.h)
  hud::DrawEndWindow(pdp);
  // (the checkpoint candidates' numbers over the picture - placing checkpoints; found by this frame's view)
  checkpoints::DrawLabels(pdp);
  rawmouse::OnFrame();
  samprofile::OnFrame();
  // (the guard: what each second of play cost, to Mods\UltraSam\Strazh.txt - Strazh.h)
  strazh::OnFrame(pdp);
  hitlog::OnFrame(pdp);
  GrabShot(pdp);
  if (pdp == NULL || death::Showing()) return;
  const FLOAT fScale = pdp->GetHeight() / 720.0f;
  const BOOL bMoving = _bHooked && GetGameAPI()->IsGameOn() && movement::Active();
  if (bMoving) {
    // (the speedometer is the HUD's now, over the gun's panel as ULTRAKILL's: hud::us_bShowSpeed)
    pdp->SetFont(_pfdConsoleFont);
    pdp->SetTextAspect(1.0f);
    pdp->SetTextScaling(fScale * 1.5f);
    const PIX pixCX = pdp->GetWidth() / 2, pixCY = pdp->GetHeight() / 2 + (PIX)(40 * fScale);
    // (the frame rate under the crosshair - the owner's; us_bShowFps)
    if (us_bShowFps) {
      pdp->SetTextScaling(fScale * 1.0f);
      const CTString strFps(0, "%.0f fps", perf::Fps());
      const PIX pixFY = pixCY + (PIX)(20 * fScale);
      pdp->PutTextC(strFps, pixCX + 1, pixFY + 1, 0x000000C0);
      pdp->PutTextC(strFps, pixCX, pixFY, 0xC0FFC0F0);
      pdp->SetTextScaling(fScale * 1.5f);
    }
    // the debug line under it (P4): the keys' times from the landing, what the rules made of them
    if (usmove::us_bMoveDebug && usmove::DebugLine() != "") {
      pdp->SetTextScaling(fScale * 0.75f);
      const PIX pixDY = pixCY + (PIX)(42 * fScale);   // (under the frame rate)
      pdp->PutTextC(usmove::DebugLine(), pixCX + 1, pixDY + 1, 0x000000C0);
      pdp->PutTextC(usmove::DebugLine(), pixCX, pixDY, 0xFFE070F0);
    }
  }
  if (!us_bShowVersion) return;
  CTString str = "UltraSam " ULTRASAM_VERSION;
  if (bMoving) {
    str += CTString(0, "  %s  stamina %.2f%s", usmove::Ground() ? "ground" : "air",
      usmove::Stamina(), usmove::Dashing() ? "  DASH" : usmove::Sliding() ? "  SLIDE" : usmove::Slamming() ? "  SLAM" : "");
  }
  pdp->SetFont(_pfdConsoleFont);
  pdp->SetTextAspect(1.0f);
  pdp->SetTextScaling(fScale);
  const PIX pixX = (PIX)(8 * fScale);
  const PIX pixY = pdp->GetHeight() - (PIX)(20 * fScale);
  pdp->PutText(str, pixX + 1, pixY + 1, 0x000000A0);
  pdp->PutText(str, pixX, pixY, us_bEnable ? 0xFF4040E0 : 0x909090E0);
};

static void DeclareMovement(void) {
  rules::Settings &s = usmove::_settings;
  savedsettings::Declare("persistent user INDEX us_iOobMode;", &oob::us_iOobMode);
  // (the player's: ULTRAKILL's own screen shake option - the mod's options page, 0..100 %; the owner, 2026-11-28)
  savedsettings::Declare("persistent user FLOAT us_fScreenShake;", &feel::us_fScreenShake);
  savedsettings::Declare("persistent user INDEX us_iKeyPunch;", &fist::us_iKeyPunch);
  savedsettings::Declare("persistent user INDEX us_iArm;", &fist::us_iArm);
  savedsettings::Declare("persistent user INDEX us_iKeyArm;", &fist::us_iKeyArm);
  savedsettings::Declare("persistent user INDEX us_iKeyFeedbacker;", &fist::us_iKeyFeedbacker);
  savedsettings::Declare("persistent user INDEX us_iKeyKnuckleblaster;", &fist::us_iKeyKnuckleblaster);
  savedsettings::Declare("persistent user INDEX us_iKeyHook;", &hook::us_iKeyHook);
  // (the player's: ULTRAKILL's own hit particles option - its SceneHelper's environmentalHitParticles: no enviro gibs; the
  // mod's options page. Its impact dust stays, as there - no option of its turns that off; the owner, 2026-11-28)
  savedsettings::Declare("persistent user INDEX us_bEnviroGibs;", &chunks::us_bEnviroGibs);
  savedsettings::Declare("persistent user FLOAT us_fStainDist;", &particles::us_fStainDist);
  savedsettings::Declare("persistent user INDEX us_bPixelLook;", &pixellook::us_bPixelLook);
  savedsettings::Declare("persistent user INDEX us_iPixelSize;", &pixellook::us_iPixelSize);
  savedsettings::Declare("persistent user INDEX us_iPixelWasSize;", &pixellook::us_iPixelWasSize);
  savedsettings::Declare("persistent user INDEX us_iPixelWasFilter;", &pixellook::us_iPixelWasFilter);
  savedsettings::Declare("persistent user INDEX us_bPixelSkyHold;", &pixellook::us_bPixelSkyHold);
  savedsettings::Declare("persistent user CTString us_strMenuWasTheme;", &menustyle::us_strMenuWasTheme);
  savedsettings::Declare("persistent user INDEX us_iKeyDash;", &keys::us_iKeyDash);
  savedsettings::Declare("persistent user INDEX us_iKeySlide;", &keys::us_iKeySlide);
  savedsettings::Declare("persistent user INDEX us_iKeyJump;", &keys::us_iKeyJump);
  binds::Declare();
  savedsettings::Declare("persistent user INDEX us_bShowSpeed;", &hud::us_bShowSpeed);
  savedsettings::Declare("persistent user INDEX us_iSpeedType;", &hud::us_iSpeedType);
  savedsettings::Declare("persistent user INDEX us_bShowFps;", &us_bShowFps);
};

CLASSICSPATCH_PLUGIN_STARTUP(HIniConfig props, PluginEvents_t &events) {
  events.m_processing->OnStep = &US_OnStep;
  events.m_processing->OnFrame = &US_OnFrame;
  events.m_packet->OnPlayerAction = &US_OnPlayerAction;
  events.m_world->OnWorldLoad = &US_OnWorldLoad;
  events.m_game->OnGameLoad = &US_OnGameLoad;
  events.m_game->OnGameSave = &US_OnGameSave;
  events.m_game->OnGameStop = &US_OnGameStop;
  events.m_listener->OnSendEvent = &US_OnSendEvent;
  events.m_rendering->OnRenderView = &US_OnRenderView;
  events.m_rendering->OnPreDraw = &US_OnPreDraw;
  events.m_rendering->OnPostDraw = &US_OnPostDraw;

  savedsettings::Declare("persistent user INDEX us_iKeyAlt;", &weapons::us_iKeyAlt);
  savedsettings::Declare("persistent user INDEX us_iKeyRevolver;", &keys::us_iKeyRevolver);
  savedsettings::Declare("persistent user INDEX us_iKeyRockets;", &keys::us_iKeyRockets);
  savedsettings::Declare("persistent user INDEX us_iKeyShotgun;", &keys::us_iKeyShotgun);
  savedsettings::Declare("persistent user INDEX us_iKeyNailgun;", &keys::us_iKeyNailgun);
  savedsettings::Declare("persistent user INDEX us_iRevolverAlt;", &weapons::us_iRevolverAlt);
  savedsettings::Declare("persistent user INDEX us_iShotgunAlt;", &weapons::us_iShotgunAlt);
  savedsettings::Declare("persistent user INDEX us_iNailgunAlt;", &weapons::us_iNailgunAlt);
  // (D-069: Serious co-op's enemies on every difficulty - the player's, on)
  savedsettings::Declare("persistent user INDEX us_bSeriousCoopSpawns;", &seriouscoop::us_bSeriousCoopSpawns);
  savedsettings::Declare("persistent user INDEX us_iRevolverOrder;", &weapons::us_iRevolverOrder);
  savedsettings::Declare("persistent user INDEX us_iShotgunOrder;", &weapons::us_iShotgunOrder);
  savedsettings::Declare("persistent user INDEX us_iNailgunOrder;", &weapons::us_iNailgunOrder);
  // (Croteam's markers checkpoints: off in a test run - the dev hook on - its checks place their own)
  const char *strDevRun = getenv("SERIOUSBRIDGE_DEV");
  checkpoints::us_bCheckpointMarkers = !(strDevRun != NULL && strDevRun[0] == '1');
  savedsettings::Declare("persistent user INDEX us_bRawMouse;", &rawmouse::us_bRawMouse);
  savedsettings::Declare("persistent user INDEX us_iRailOrder;", &weapons::us_iRailOrder);
  savedsettings::Declare("persistent user INDEX us_iRocketsOrder;", &weapons::us_iRocketsOrder);
  savedsettings::Declare("persistent user INDEX us_iKeyRail;", &keys::us_iKeyRail);
  savedsettings::Declare("persistent user INDEX us_iGunsOff;", &weapons::us_iGunsOff);
  savedsettings::Declare("persistent user INDEX us_iKeyVariant;", &keys::us_iKeyVariant);
  savedsettings::Declare("persistent user INDEX us_iKeyVariant1;", &keys::us_iKeyVariant1);
  savedsettings::Declare("persistent user INDEX us_iKeyVariant2;", &keys::us_iKeyVariant2);
  savedsettings::Declare("persistent user INDEX us_iKeyVariant3;", &keys::us_iKeyVariant3);
  savedsettings::Declare("persistent user INDEX us_bTwirlSprite;", &viewmodel::us_bTwirlSprite);
  DeclareMovement();
  // (the dev hook - our tests' commands - and the M0.9 spike: our PC's build alone, D-050)
  _bHooked = usmove::Init();
  oob::Init();
  const BOOL bDamage = damage::Init();
  enemyshots::Init();
  seriouscoop::Init();
  hitlog::Init();
  focus::Init();
  rawmouse::Init();
  depthreads::Init();
  weapons::Init();
  pixellook::Init();
  savedsettings::InitStore();
  menustyle::Init();
  timestop::Init();
  evenlerp::Init();
  shadows::Init();
  levelstats::Init();
  hud::Init();
  strazh::Init(ULTRASAM_VERSION);
  const char *strMove = !_bHooked ? "unavailable" : usmove::us_bMove ? "on" : "off";
  const char *strDamage = bDamage ? "on" : "unavailable";
  savedsettings::CloseConsole();
  CPrintF("^cff4040" SB_TAG "^r %s loaded: V1 movement %s, dash invulnerability %s; the players' build - %d settings, the "
    "menu's\n", ULTRASAM_VERSION, strMove, strDamage, savedsettings::Declared());
};

CLASSICSPATCH_PLUGIN_SHUTDOWN(HIniConfig props) {
  // (first: no build of ours left running on the helper thread)
  particles::Join();
  helper::Shutdown();
  oob::Shutdown();
  strazh::Shutdown();
  viewmodel::Shutdown();
  hud::Shutdown();
  hitlog::Close();
  rawmouse::Shutdown();
  blood::Shutdown();
  usmove::Release();
  music::Shutdown();
  shop::Shutdown();
  menustyle::Shutdown();
  saves::Shutdown();
  feel::Free();
  levelstats::Shutdown();
};

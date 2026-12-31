/* UltraSam - V1's HUD: ULTRAKILL's standard one (its hudType 1 - HudController, HealthBar, StaminaMeter, WeaponHUD,
 * StyleHUD's canvas; D-026: how and why, rewritten here), in place of Sam's (his hud_bShowInfo off while it's on).
 *
 * As there, its panels are flat canvases seen by a HUD camera of its own (90 deg high, at the eyes; narrower than 16:9 -
 * squeezed across) over everything drawn: GunCanvas 1 u ahead, 1.06 left and 0.53 down, turned 30 deg (0.0007 x 0.001 a
 * canvas unit) - the stats panel (health, its hard damage, stamina, the arm's punches) and the gun's panel (its icon in
 * the variant's colour) at the bottom left, its speedometer on top of them; StyleCanvas 1.3 right and 0.3 up, turned -30 deg the other way (0.001 x
 * 0.002) - the style meter (Style.h) top right, only while a combo's on.
 *
 * And its crosshair in Sam's (his hud_fCrosshairOpacity 0 while ours is on, as it was after): a dot and four strokes,
 * and its crosshair HUD - the health's arc on the left, the stamina's on the right, fading out when nothing changes.
 *
 * Its pictures and font are the player's ULTRAKILL's (tools/extract_hud.py -> Mods/UltraSam/Hud: the ranks, the icons,
 * VCR OSD Mono). The UI shines by itself (D-025 is the world's). */
#ifndef ULTRASAM_HUD_H
#define ULTRASAM_HUD_H

#include "StdH.h"

namespace hud {

extern FLOAT us_fHudSway;   // its canvases' sway (lagging the camera): 1 as tuned, 0 none
extern INDEX us_bHudSwayUk; // its sway ULTRAKILL's own (its code - 1), or ours as tuned by the eye (0)
extern INDEX us_bHud;   // 1: ULTRAKILL's HUD, Sam's hidden
extern INDEX us_bShowSpeed;   // its speedometer over the gun's panel
extern INDEX us_iSpeedType;   // ...its kind (ULTRAKILL's "speedometer"): 1 u/s whole, 2 hu/s along the floor, 3 vu/s
extern INDEX us_iHudDump;   // tests: the next frame's quads into the log (their screen corners)
extern INDEX us_bTestHudBlack;   // tests: the view black under the HUD (its pixels alone in a shot)
extern INDEX us_bHudBatch;  // its draws gathered: those in a row with one picture as one draw (0: each its own - tests)
extern INDEX us_bBossBar;   // ULTRAKILL's boss bar at the top for Sam's boss (and his wave fight's counter)
extern INDEX us_iBossBarTest;   // tests: an entity's id shown as the boss (0: Sam's own say)

// After the view (the gun drawn): the HUD.
void OnRenderView(CDrawPort *pdp);
// Last of the view, after the gun's arm: the view's drawing over.
void DrawLate(CDrawPort *pdp);
// Each frame, over all of Sam's picture (his camera's fading too): the level's end window.
void DrawEndWindow(CDrawPort *pdp);
// A world in (a level's start, a load): its panels open again on its next frame (ULTRAKILL's HudOpenEffect).
void Open(void);
// V1 not activated yet (the tube's fall - TubeFall.h: ULTRAKILL's HUD pieces are off till its PlayerActivator): none drawn.
void SetOff(BOOL bOff);
// ...then on piece by piece, as its PlayerActivatorRelay turns them on 0.2 s apart: the stats panel, its health, its
// stamina, the gun's panel, the railcannon's, the gun's icon, the crosshair, the speedometer - each panel opening
// (HudOpenEffect) as it comes.
void Boot(void);
// Plugin start: Sam's crosshair not drawn while ours is on (his RenderCrosshair patched).
void Init(void);
// Plugin end: Sam's HUD as it was.
void Shutdown(void);
CTString Status(void);
// tests: its sway's numbers made not numbers (Finite.h) - its next frame must put them right
void TestPoison(void);
// Its pictures read ahead - a world's load (Main's US_OnWorldLoad): each one's first show read it then
void Preload(void);

// A canvas in the world (the shop's screen): its bottom left and a unit along its x and its y, in the view's space,
// drawn through the world's projection, in its depth, blended by alpha. Its pictures and font are the HUD's.
struct WorldCanvas { FLOAT3D o, ux, uy; const float *afProj, *afRange; };
void WQuad(const WorldCanvas &wc, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col);
// a frame of lines fW wide inside the rect
void WFrame(const WorldCanvas &wc, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT fW, COLOR col);
// a line of text: x its left (iAlign 0), middle (1) or right (2); y its capitals' middle
void WText(const WorldCanvas &wc, const char *str, FLOAT x, FLOAT y, FLOAT fSize, INDEX iAlign, COLOR col);
// The font of the W text from now: 0 the HUD's (VCR OSD Mono), 1 SmileOS's (Tahoma 8px - the shop's screens).
void WFont(INDEX iFont);
FLOAT WTextWidth(const char *str, FLOAT fSize);
// a weapon's icon (InHand's numbers: 1 the Piercer, 2 the Marksman, 4 the shotgun, 7 the Sharpshooter, 8 Pump Charge,
// 9 Sawed-On; bAlt the alternative revolvers'), in its rect, tinted
void WIcon(const WorldCanvas &wc, INDEX iGun, BOOL bAlt, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col);
// the JumpStart's screen: its warning X (bX), or its recharge timer filled round to fFill - from its origin (Unity's
// Origin360: 0 the bottom, 1 the right, 2 the top, 3 the left), clockwise or not (its Image's fillClockwise)
void WZap(const WorldCanvas &wc, BOOL bX, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT fFill, COLOR col, INDEX iOrigin = 2,
  BOOL bClockwise = FALSE);

// ULTRAKILL's FinishCanvas - the level's end window (EndWindow.h): 880 x 800 of its units a unit ahead of the HUD camera,
// 0.002 a unit; drawn by the window in the HUD's pass, over the rest (the crosshair hidden while it's up). Its units from
// its bottom left, up is up.
// Ours drawable now (on, OpenGL): a window would be seen.
BOOL CanDraw(void);
// The canvas this many HUD units down (its bob).
void FDrop(FLOAT fDrop);
// What's drawn next scaled by sx, sy about (px, py) - a panel's HudOpenEffect; 1, 1 - as it is.
void FScale(FLOAT px, FLOAT py, FLOAT sx, FLOAT sy);
// a panel (ULTRAKILL's rounded sprite, 9-sliced), a flat rect, a line of text (x its left 0, middle 1, right 2; y its
// capitals' middle, or bBaseline its baseline)
void FPanel(FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col);
void FRect(FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col);
void FText(const char *str, FLOAT x, FLOAT y, FLOAT fSize, INDEX iAlign, COLOR col, BOOL bBaseline = FALSE);
FLOAT FTextWidth(const char *str, FLOAT fSize);
// the font's ascent and line height at a size (a block of lines set from its top)
void FLines(FLOAT fSize, FLOAT &fAscent, FLOAT &fLine);

}; // namespace

#endif

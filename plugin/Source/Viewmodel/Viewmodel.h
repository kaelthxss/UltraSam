/* UltraSam - ULTRAKILL's gun in V1's hand, drawn by the plugin (D-006 variant B; the first: the Revolver).
 *
 * The arm and the gun come from the player's own ULTRAKILL (tools/convert_viewmodel.py: D-002, never in git or a
 * release) as Mods\UltraSam\Viewmodels\<name>.usvm: meshes with one bone a vertex, and every animation frame's skin
 * matrices already in the gun camera's space. Here: the clip and its frame (Idle looping; Shoot, Shoot2, PickUp once,
 * then Idle), the vertices moved by their bones and lit, drawn right after Sam's world (OnRenderView) with ULTRAKILL's
 * gun camera (its HUD Camera: vertical fov 90) over a cleared depth buffer - never into a wall. Sam's own gun model is
 * hidden meanwhile (hud_bShowWeapon set to 0 only between our drawing and the frame's end). OpenGL only (VmDraw.h). */
#ifndef ULTRASAM_VIEWMODEL_H
#define ULTRASAM_VIEWMODEL_H

#include "StdH.h"

namespace viewmodel {

extern INDEX us_bTestMatte;   // tests: Sam's gun looked at on flat magenta
extern FLOAT us_fVmSamRight;   // m: Sam's guns we draw, this much right of his place (0.06, D-033)
extern FLOAT us_fTestCannonLook;
extern INDEX us_bViewmodel;     // 1: ULTRAKILL's gun drawn (when its file is there); 0: Sam's
extern INDEX us_bGunThread;     // the gun skinned on the helper thread beside Sam's world (1; with us_bEffectsThread)
extern INDEX us_iTestGunThread; // tests: 1 - each skinning taken from the helper skinned here again, compared to the bit
extern FLOAT us_fVmFOV;         // degrees, vertical (ULTRAKILL's HUD Camera: 90)
extern FLOAT us_fVmLight;       // the light on it: 0 flat, 1 a light from above ahead [check by eye]
extern INDEX us_bVmLightMatch;  // D-025: 1 - lit by Sam's picture around it (dark in the dark); 0 as bright everywhere
extern FLOAT us_fVmBob;         // the walking bob's swing to a side (ULTRAKILL's code: 0.08, D-024)
extern FLOAT us_fVmBobRate;     // its full swings a second at 15 u/s and over (from its code's speed, ~1.4)
extern INDEX us_bTwirlSprite;   // 1: the Sharpshooter's twirl sprite drawn (the owner, 2026-10-20: "where is it")
extern INDEX us_bVmSharp;       // 1: textures' pixels sharp, as ULTRAKILL draws them (point filtering); 0 smoothed
extern INDEX us_iVmClip;        // debugging: >= 0 - this clip held at us_fVmTime, -1 the game's
extern FLOAT us_fVmTime;        // debugging: s into the held clip

// Every frame: which of ULTRAKILL's guns is in hand - 0 none (Sam's own back), 1 the Piercer, 2 the Marksman, 4 the
// shotgun (Core Eject; 3 is the arm's), 5 the Sharpshooter, 6 Pump Charge, 7 Sawed-On; 8, 9, 10 the alternative Piercer,
// Marksman, Sharpshooter.
void SetInHand(INDEX iGun);
// The gun in hand drawn again (a variant key on it - ULTRAKILL's SetActive off and on): its PickUp at the next SetInHand.
void Redraw(void);
// Sam's own gun hidden this frame (hud_bShowWeapon 0 till his HUD).
BOOL SamWeaponHidden(void);
// This frame's gun drawn by us: SetInHand's number, 100 Sam's cannon, 0 none.
INDEX DrawnNow(void);
// The Feedbacker's arm (the punch): drawn or not (it stays drawn with Sam's own guns too).
void SetFist(BOOL bShown);
// Which arm: 0 the Feedbacker's (Arm Blue), 1 the Knuckleblaster's (Arm Red).
void SetArm(INDEX iArm);
// The Whiplash's arm (Hook Arm) drawn in the fist's place; bOut: its hook out in the world (its own mesh of it hidden).
void SetHook(BOOL bArm, BOOL bOut);
// One of its clips ("Throw", "Pull", "Catch") from fFrom (0..1 of it) on.
void PlayHook(const char *strClip, FLOAT fFrom);
// Its wire's start now (HookArm.hand - the Wire Start on its hand's bone, the arm's frame now, moved as it's drawn) through
// the arm's own projection: x, y on the screen (-1..1 from the middle, right and up) and how far ahead of the eye
// (ULTRAKILL's units). FALSE: the arm not loaded, or its file without the wire.
BOOL WireStart(FLOAT fAspect, FLOAT &fX, FLOAT &fY, FLOAT &fDepth);
// The cable's or the chain's start on the gun in hand now (the gun's frame now, moved as it's drawn) - the JumpStart's
// zapper's (its Nailgun's zapperAttachTransform: ZapperPosition on the nailgun, ZapperAttach on the sawblade launcher),
// Sawed-On's and its Jackhammer's saw's (their chainsawAttachPoint): in the gun camera's space (ULTRAKILL's units, Sam's
// axes - x right, y up, ahead along -z) - ULTRAKILL's lineStartTransform.position, the gun hanging under the camera.
// FALSE: not our gun drawn, or its file without the node (made before 2026-11-28; a saw's before 2026-12-03).
BOOL CableStart(FLOAT3D &vAt);
// Inside a pass: the wire's texture (WhiplashWire - made if it isn't yet in this context); 0: none.
unsigned int WireTexture(void);
// D-025: the light of Sam's picture where the guns hang now (eased) - what our guns are lit by.
void Light(FLOAT afLight[3]);
// A clip of the arm's from its start ("Jab", "Jab2", "Hook"); its Idle comes back after it.
void PlayFist(const char *strClip);
// ULTRAKILL's shop (its ScreenZone): in it, the gun put away (GunControl.NoWeapon) and the arm's Shop Layer weighed in
// - its finger up (ShopIdle); out of it, the gun drawn again (its PickUp). ShopTap: the finger's tap (fire in it).
void SetShop(BOOL bIn);
// V1 not activated yet (the tube's fall - TubeFall.h: ULTRAKILL's GunControl.NoWeapon and FistControl.NoFist till its
// PlayerActivator): no gun, no arm, Sam's own hidden; on again: the gun drawn (its PickUp), as out of the shop.
void SetOff(BOOL bOff);
BOOL Off(void);
// The arm, after the HUD (it's over it, as ULTRAKILL's): what OnRenderView left to draw this frame.
void DrawArmLate(CDrawPort *pdp);
// Debugging: the arm last drawn - where, by which pass, its clip - into the log (the hit journal's mark asks it).
void LogArm(void);
void ShopTap(void);
FLOAT ShopWeight(void);
// Sam's gun of slot 4 in hand (his weapon's model - CPlayerWeapons.m_moWeapon), drawn by us where he holds it: its
// weapons entity's id (0 none); iKind 1 the cannon, 2 the rocket launcher, 3 the flamer (D-033).
void SetCannon(ULONG ulWeapons, INDEX iKind = 1);
// Tests: the arm's clip now.
CTString FistClip(void);
// The gun in hand's clip now ("PickUp" as it's drawn - ULTRAKILL's quickdraw; "-" none).
CTString GunClip(void);
// A clip from its start ("Shoot", "Shoot2", "PickUp"...); Idle comes back after it. FALSE: the gun hasn't it.
// fFrom: the share of it it starts at; fSpeed: its animator state's speed; fBlendIn: the clip it leaves blended out under
// it over so long (s - its controller's transition into it; 0: at once).
BOOL Play(const char *strClip, FLOAT fFrom = 0.0f, FLOAT fSpeed = 1.0f, FLOAT fBlendIn = 0.0f);
// The share of its clip the gun in hand is at (0 at its start, 1 at its end - more if it loops on).
FLOAT GunClipShare(void);
// A revolver's charged shot (its Shoot(2) - the ChargeShoot trigger: Shoot3) with the turn of its cylinder a shot makes.
// FALSE: the gun has no Shoot3.
BOOL PlayChargedShot(void);
// Every tick: the Piercer's charge (0..1, -1 not charging) - the glow at the muzzle - and its battery screen (0 full,
// 1 mid, 2 low).
void SetCharge(FLOAT fCharge01, INDEX iBattery);
// ...this frame's (0..1): between the ticks'.
FLOAT ChargeNow(void);
// Every tick: the Sharpshooter's twirl - its gun's spin now (degrees about its bone's forward axis; 0 none), going on at
// fPerSecond till the next; bToRest: slowing - it stops as it comes round to 0.
void SetTwirl(FLOAT fDegrees, FLOAT fPerSecond, BOOL bToRest);
// The clip playing on at this speed from where it is (the Twirl's: its TwirlSpeed).
void SetClipSpeed(FLOAT fSpeed);
// The shotgun's heat sinks glowing: full from tmFrom, fading from tmRelease (its ReleaseHeat); SetHeat(0, 0) none.
void SetHeat(FLOAT tmFrom, FLOAT tmRelease);
// Every tick: the nailgun's screen (its Nailgun's: UpdateZapHud and the rest) - iMode 0 the Attractor's (fNumber its
// nails, or saws), 1 the Overheat's (fBar its heat, fBar2 1 with a heat sink left), 2 the JumpStart's (fBar its
// distance meter, fBar2 its zap meter - 0 hidden, fNumber its recharge 0..1, strText its status in its colour). Its
// magnets' and heat sinks' pictures fill by SetCoins.
void SetNailScreen(INDEX iMode, FLOAT fNumber, FLOAT fBar, FLOAT fBar2, const char *strText, UBYTE r, UBYTE g, UBYTE b);
// ...the JumpStart's warning X over it (its cable too long or out of sight): 0 none, 1 red, 2 white (it flashes).
void SetZapX(INDEX iX);
// Every tick: the shotgun's charge meter on its screen - how full (0..1), its fill's colour.
void SetMeter(FLOAT fFull01, UBYTE r, UBYTE g, UBYTE b);
// Every tick: the gun in hand shaken this much each way (u; the shotgun's core held - its force/3000), 0 not.
void SetShake(FLOAT fUnits);
// Every tick: Sawed-On's saw on its gun shown (its charge full) or not.
void SetSawShown(BOOL bShown);
// The alternative revolvers: drawn again before their cocking - their slow pick-up, PickUpWithReload (its animator's
// SlowPickup); their cocking's turn of the cylinder (RevolverAnimationReceiver.Click), their InstaClick's ShootTwirl.
void SetSlowPickup(BOOL bSlow);
void CylinderClick(void);
// Every tick: the bones the gun's code moves over its clips (the file's DRV1 - the Jackhammer's: 0 its hammer slid along
// its parent's up, u; 1 its meter's hand turned, degrees; 2 its motor spun): set to fValue, or (bRate) going on by fValue
// a second, frame by frame.
void SetDrive(INDEX iDrive, FLOAT fValue, BOOL bRate = FALSE);
// The gun's second animator layer (the nailgun's Shoot): its clip from its start tmAhead before the tick's time (a shot's
// own moment within the tick) - over the base layer as an override while it plays, by its weight (every tick).
void PlayLayer(const char *strClip, FLOAT tmAhead = 0.0f);
void SetLayerWeight(FLOAT fWeight);
// Its clip no further in than this (s) - while the gun fires; 0 - as it plays.
void SetLayerCap(FLOAT fMaxAge);
// (a check: its starts, its clip's oldest age drawn since the last call)
CTString LayerStatus(void);
// Every tick: the nailgun's heat (its heatUp, 0..1) - its barrels' heat glow (its barrelHeats' alpha).
void SetNailHeat(FLOAT fHeat);
// The gun's idle clip from now (its animator's bools: the Jackhammer's IdleCooldown overheated, IdleSawing sawing);
// "Idle" back. A clip it hasn't: Idle.
void SetIdle(const char *strClip);
// Every tick: the Sharpshooter's twirl sprite - its alpha (0 none).
void SetTwirlSprite(FLOAT fAlpha);
// Every tick: the Jackhammer's look (its ShotgunHammer's UpdateMeter and LateUpdate): its dial's glow by the speed's tier
// (0..2), lit or not (blinking as the tier drops, dark overheated); its second meter - a dial filled round (0..1, as
// its secondaryMeterFill) in its colour; its motor's swirl's alpha.
void SetHammer(INDEX iTier, BOOL bDialLit, FLOAT fFill, UBYTE r, UBYTE g, UBYTE b, FLOAT fSwirl);
// Every tick: its screen's charges - the Marksman's coins (0..4), the Sharpshooter's charges (0..3).
void SetCoins(FLOAT fCharges);
// A shot: one of ULTRAKILL's three Shoot clips at random (its animator's RandomChance).
void PlayShot(void);
// Every tick: the railcannon's - its gun camera's FOV times fZoom (its alternate fire: with the view's), its charge
// (0..5: its body's glow the charge / 5, its pips lit one by one; full - all lit).
void SetZoom(FLOAT fZoom);
void SetRailCharge(FLOAT fCharge);
// Every frame (OnFrame, after the HUD): Sam's own gun variable back.
void OnFrame(void);
// Right after Sam's world is drawn from a view.
// The frame's start (Sam's OnPreDraw, before his world): the gun's frame made as its view will make it, its skinning
// asked of the helper thread (PERF.md item 16) - taken in the view where its pose is the same to the bit
void Kick(void);
void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp);
// Inside the GL pass: one of the file's textures by its file name ("muzzleflash.tga"); 0 if none.
unsigned int TextureGL(const char *strFile);
// Plugin shutdown: Sam's own gun back.
void Shutdown(void);
CTString Status(void);
// tests: the gun's lag and bob made not numbers (Finite.h) - its next frame must put them right
void TestPoison(void);

// The guns' models read ahead - a world's load (Main's US_OnWorldLoad): each one's first time in hand read it then
void Preload(void);

}; // namespace

#endif

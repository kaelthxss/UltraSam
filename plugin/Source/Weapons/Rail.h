/* UltraSam - ULTRAKILL's railcannon (slot X - the owner, 2026-10-21; on Sam's laser or sniper, either), its three variants
 * by its own code (Railcannon.cs, RailCannonPip.cs, RevolverBeam.cs, WeaponCharges - numbers read, D-024):
 *   its charge (WeaponCharges' raicharge, one for all three): 0..5, back at 0.25 a second - full (5) the moment it's 4:
 *     16 s; its full-charge sound then (railCannonFullChargeSound). Fire (a press) only while full - the charge to 0.
 *   in hand: its body's glow the charge / 5, its pips lit one by one (pip i full over i + 1, filling before - its BigPip
 *     the fifth: the full charge); full - all lit, the gun shaking +-0.005 u, its FullCharge's loop (the Malicious'
 *     rising to pitch 2 at 4 a second from 0 as it's shown); each pip's click as its level's reached (pitch 1, 1.5, 2,
 *     2.5). Its alternate fire held: zoomed - the view's FOV to half, at 300 degrees a second (CameraController.Zoom),
 *     the gun's camera with it.
 *   Electric (blue, variation 0): its beam (Railcannon Beam: RevolverBeam, Railgun) from the view on to the first wall,
 *     a sphere of 1.2 u along it - every enemy in it, nearest first: hit up to 4 times (its maxHitsPerTarget), 2 each
 *     (x us_fDamageScale; a railgun's crits none), a hit a tick - its HitStop 0.05 s and 0.025 s after (here 0.025 s
 *     of stop and the tick's 0.05 s: the same 0.075 s a hit); a dead one passed at once. Its look: white to (0, 0.83, 1),
 *     1 u wide, thinning 1.5 a second; its light (0.27, 0.88, 1) 10 u; each hit's SuperLaserHitParticle.
 *   Screwdriver (green, 1), Malicious (red, 2): next slices - their shot falls back to the Electric's for now.
 * Style: its "railcannon" - 15 a hit (unnamed), a kill 45. */
#ifndef ULTRASAM_RAIL_H
#define ULTRASAM_RAIL_H

#include "StdH.h"

namespace rail {

extern INDEX us_bRail;     // 1: ULTRAKILL's railcannons on Sam's laser and sniper
extern INDEX us_bTestRailFull;   // tests: 1 - its charge full at once (then 0 again)
extern FLOAT us_fRailLook;   // the Electric beam's glow and arcs widths x this (0.25, by eye)
enum Variant { V_ELECTRIC = 0, V_SCREW = 1, V_MALICE = 2 };

// A tick with a railcannon in hand: bFire its trigger held (and the gun ready - drawn), bAlt its alternate fire held.
void Tick(CEntity *penPlayer, INDEX iVariant, BOOL bFire, BOOL bAlt, const FLOAT3D &vEyes, const FLOAT3D &vDir);
// Not in hand (another gun, switching, the shop): its loops off, the zoom let go.
// Not in hand (each tick): bFireHeld - the fire key held now (held into its draw it's no press: its Fire1's
// WasPerformedThisFrame - let go and pressed again)
void Away(BOOL bFireHeld = FALSE);
// Every tick (the player's): its charge back; its hits going on.
void OnStep(CEntity *penPlayer);
// Right after Sam's world is drawn from a view: its beams' arcs and glow (in his depth).
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// A rail beam going on from a coin (Coins.h): the Electric's (V_ELECTRIC) or the Malicious' (V_MALICE) from vFrom along vDir,
// its damage + fBonus (the coin's power / 4) - the Electric's 4 hits each on the way, the Malicious' hit and explosion.
void BeamFrom(CEntity *penPlayer, INDEX iVariant, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fBonus);
// ...the Electric's from a coin to the next (railcoining): its 4 hits each on the enemies on the way, there it ends - how
// many enemies it met (their hits queued).
INDEX BeamTo(CEntity *penPlayer, const FLOAT3D &vFrom, const FLOAT3D &vTo, FLOAT fBonus);
// pfn(iArg, vAt) once the hits queued before it are done - what a beam meets behind its enemies (ULTRAKILL's
// PiercingShotCheck goes down its hitList in order): a coin.
void QueueAfter(void (*pfn)(INDEX iArg, const FLOAT3D &vAt), INDEX iArg, const FLOAT3D &vAt);
// Its charge, 0..5 (the HUD's meter: full over 4).
FLOAT Charge(void);
void Reset(void);
ULONG Shots(void);
ULONG Hits(void);
CTString Status(void);

}; // namespace

#endif

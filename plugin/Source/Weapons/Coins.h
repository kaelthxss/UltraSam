/* UltraSam - the Marksman's coins (M2 Marksman; MECHANICS 3.1a): thrown with the alternate fire, shot with the revolver,
 * they turn the shot on - to another coin, else the nearest enemy, else away. As ULTRAKILL's code has them (Coin,
 * Revolver, WeaponCharges - D-026: how and why, rewritten here).
 *
 * A coin is ours alone: its flight (gravity, the player's speed added), its end on the first wall or floor it touches
 * after its first 0.1 s, its windows (two hits 0.35..0.417 s and from 1 s on), its ricochet 0.1 s after a hit (another
 * 0.05 s later for a second hit). Drawn by the plugin right after Sam's world (Sam's own projection and depth buffer:
 * his walls hide it), lit by Sam's picture around it (D-025). The damage: ours (InflictDirectDamage). */
#ifndef ULTRASAM_COINS_H
#define ULTRASAM_COINS_H

#include "StdH.h"

namespace coins {

extern FLOAT us_fCoinReach;        // a coin's ricochet reach for an enemy, m (500 - ours, D-034; ULTRAKILL's Vision: 120 u, 79 m)
extern FLOAT us_fCoinChainReach;   // ...for the next coin, m (as for an enemy - ULTRAKILL's one reach for both, D-034)
extern INDEX us_bCoins;        // 1: coins drawn and alive
extern INDEX us_bInfiniteCoins; // tests: 1 - the coins never run out (the throw's pace kept)
extern INDEX us_iCoinDebug;    // debugging: 1 - the next coin drawn logs its numbers; 2 - drawn over everything

// The charges: 4 coins, one back every 4 s (WeaponCharges: 400, 25 a second, a coin 100).
FLOAT Charges(void);
// The alternate fire's press with the Marksman in hand, at its own game time (Keys.h): a coin thrown if there's a charge
// and the last throw's 0.21 s are over by then (its "pierceReady": 100 at 480 a second). TRUE: thrown.
BOOL Throw(CEntity *penPlayer, FLOAT tmPressed);
// The Marksman drawn - a swap to it, or drawn again by a variant key: its throw ready at once (its Revolver.OnEnable:
// pierceCharge 100, pierceReady), the charges kept.
void Drawn(void);
// A revolver shot from vFrom along vDir (unit) that would stop at fMax (m): the nearest live coin whose 1 u sphere it
// passes, if any (its index, and the distance to it); -1: none. fBeamRadius (u): the beam's own (RevolverBeam's
// SphereCast: 0.4 a plain one, 0.6 a piercing one, 1.2 a piercing railcannon's).
INDEX HitTest(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, FLOAT &fAt, FLOAT fBeamRadius = 0.4f);
// That coin hit there: its ricochet 0.1 s later.
void Shoot(INDEX iCoin, const FLOAT3D &vHit, BOOL bQuickdraw = FALSE);
// ...by a railcannon's beam (Rail.h's V_ELECTRIC, V_MALICE): it goes on from the coin (its altBeam) - to another coin, or
// from the last one at the nearest enemy's head, its damage + the coin's power / 4 (Rail's BeamFrom).
void ShootRail(INDEX iCoin, const FLOAT3D &vHit, INDEX iVariant);
// ...by a core's or rocket's beam - the Jackhammer's (Grenade.GrenadeBeam, a RevolverBeam - not the revolver's): its copy
// goes on from the coin (its altBeam) - to another coin, or at the nearest enemy's head for 2 and the coin's power / 4,
// its explosion where it ends (Explosion Big; Super - bSuper - a rocket levelled up) with the power's share in it.
void ShootNade(INDEX iCoin, const FLOAT3D &vHit, BOOL bSuper);
// A punch from vFrom along vDir (unit) reaching fReach (m), as wide as fRadius: the nearest live coin it meets that's
// past its first window (0.35 s) - ULTRAKILL lets the fist knock only those; -1: none.
INDEX PunchTest(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fReach, FLOAT fRadius);
// That coin punched (ULTRAKILL's Punchflection): at once into the nearest enemy in sight - through its crit point, its
// power x 2 - else on along the view, the eyes' ray (vEyes, vAhead) to the first wall; there again (1 u back from the
// wall), its power one more (to 5, unless it hit), tossed up at 25 u/s, a new coin - none if that ray met nothing (the
// sky: ULTRAKILL destroys it).
void Punch(INDEX iCoin, CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vAhead);
// That coin hit by the Piercer's charged beam: its ricochet a piercing beam (3 hits - 4 in its windows - of 1 and a
// quarter of its power, x2.5 through a head).
// (bAlt: the alternative revolver's charged beam - its own damage, hits and coin bonus)
void ShootSuper(INDEX iCoin, const FLOAT3D &vHit, BOOL bQuickdraw = FALSE, BOOL bAlt = FALSE);
// ...by the alternative revolver's plain beam (Revolver Beam Alternative - it pierces: a copy of it on, 1.25 and a
// quarter of the power, 2 hits - 3 in its windows - no crit bonus).
void ShootAlt(INDEX iCoin, const FLOAT3D &vHit, BOOL bQuickdraw = FALSE);
// ...by the Sharpshooter's beam: a copy of it on (Sharp's BeamFrom) - its ricochets left, two more hits on one enemy (to
// 3, the alternative's 4), no damage added (it has ricocheters).
void ShootSharp(INDEX iCoin, const FLOAT3D &vHit, INDEX ctRicochetsLeft, INDEX iPerTarget, BOOL bAlt);
// Every tick: the flights, the windows, the ricochets due, the charges coming back.
void OnStep(CEntity *penPlayer);
// Right after Sam's world is drawn from a view: the coins, depth tested, lit by the picture around them.
void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp);
// A world loaded or the game stopped: no coins, charges full.
void Reset(void);
void Preload(void);   // its models read ahead - a world's load (Main's US_OnWorldLoad)
// Tests: "<m ahead> <s old>" - a coin held still that far ahead of the eyes, as old as that (its windows too).
void TestPlace(CEntity *penPlayer, const char *strArgs);
// Tests: where the newest live coin is (FALSE: none).
BOOL Newest(FLOAT3D &vPos);
// A live coin (not shot, not broken) within fR (m) of the line a..b - a rocket's way or its trigger (a = b): TRUE and
// where it is. Its BoxCollider is on the enemies' layer 10 with no enemy in it: a rocket's Collision with it - its
// harmless explosion.
BOOL Touching(const FLOAT3D &a, const FLOAT3D &b, FLOAT fR, FLOAT3D &vAt);
// A zap's coins (its Zappable - EnemyIdentifier.Zap zaps the zappables within 30 u in sight): the live ones within fR (m)
// of vFrom not zapped in the last 1.25 s (its 0.25 s and its beenZapped's 1 s) - their places (ctMax at most), each
// marked zapped now.
INDEX Zappable(const FLOAT3D &vFrom, FLOAT fR, FLOAT3D *avAt, INDEX ctMax);
// A coin's hits it takes now (2 in its windows - ULTRAKILL's hitTimes), 0 none.
INDEX HitsNow(INDEX iCoin);
// A ricochet's aim assist (RevolverBeam.RicochetAimAssist): the coin not yet shot nearest along vDir from vFrom whose
// sphere comes within fRadius (m) of the way, in sight - TRUE and where it is; FALSE: none.
BOOL AimAssist(CEntity *penPlayer, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fRadius, FLOAT3D &vPos);
CTString Status(void);

// The Whiplash's throw on coins (its HookArm, a coin's Bounce): each unshot coin within fR (m) of its way from vFrom
// along vDir for fLen m put on that line and sent up at 25 u/s, its windows from now - once a throw (ulThrow).
// How many.
INDEX HookBounce(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fLen, FLOAT fR, ULONG ulThrow);

}; // namespace

#endif

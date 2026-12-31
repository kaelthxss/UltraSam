/* UltraSam - ULTRAKILL's nailgun (slot 2 - the owner, 2026-10-21: "key 2 for the nailgun"; on Sam's tommygun and minigun,
 * either), its three variants by its own code (Nailgun.cs, Nail.cs, Magnet.cs, WeaponCharges - numbers read, D-024):
 *   Attractor (blue, its variation 1): 100 nails (one a shot; +5 a second not firing), fired at 25 a second (its fireRate
 *     4 - its FixedUpdate takes 100 a second off its cooldown), spread 10; its nails NailFodder's (0.205). Alternate fire:
 *     a magnet (its Harpoon - 100 u/s, gravity; three charges, +3 a second up to 3 less those out): 12 s; a nail in its
 *     25 u turns its way, 85 degrees aside - round it - and bounces off walls there.
 *   Overheat (green, variation 0): its heat up 0.55 a second firing, down 0.3; its rate 25 a second up to half heat,
 *     slower over it (4 + (heat - 0.5) x 7 hundredths), spread 20. Alternate fire (heat 0.1 at least, a heat sink of
 *     its two - back 0.125 a second): burning out - heated nails at 66 a second (1.5), spread 40, till its heat's gone (1
 *     a second); its steam.
 *   JumpStart (red, variation 2): heat 0.33 firing - 16 a second (6.35), spread 10 - 25 a second while its zapper's on
 *     an enemy. Alternate fire (charged: 5 s back after a zap): its zapper (Zapper.cs) - 100 u/s, caught in an enemy,
 *     its charge 5 s, then 10 to him; its cable 20 u (over it or out of sight: broken in 1 s, 0.5 s).
 * A nail: 200 u/s, gravity 40 u/s^2 (its Rigidbody, ULTRAKILL's gravity); in a live enemy: its damage (x us_fDamageScale),
 * stuck in it; in the world: stuck there, gone 5 s after it was fired; through corpses and items. Drawn by us: its trail,
 * stuck ones, the magnets; the gun's screen - Viewmodel's meter - the Attractor's nails, the Overheat's heat sinks. */
#ifndef ULTRASAM_NAILGUN_H
#define ULTRASAM_NAILGUN_H

#include "StdH.h"
#include <vector>

namespace nailgun {

extern INDEX us_bTestNailLog;   // tests: each nail's shot logged - its game time and the real time
extern INDEX us_bNailgun;   // 1: ULTRAKILL's nailguns on Sam's tommygun and minigun
extern INDEX us_bNailBatch; // 1: nails out of the view not built, each kind of model in one draw (0: one draw each, all)
enum Variant { V_MAGNET = 0, V_HEAT = 1, V_ZAP = 2 };

// A tick with a nailgun in hand: bFire its trigger held (and the gun ready - drawn), bAltPress its alternate fire's press.
// bSaw: its alternative - its sawblade launcher (the shop's ALTERNATE): saws at 4 a second (fireRate 24), through
// enemies (one off a saw's count each - 2.9, the Attractor's 3.9; the Overheat's 3 cold to 1 hot, 0.125 heat a saw) and
// off walls (0.25 each); no gravity; the Attractor's 10 saws (+0.5 a second); the Overheat's alternate fire its super
// saw (its one heat sink: 1.0, 20.9, its heat x 3 hits at once).
void Tick(CEntity *penPlayer, INDEX iVariant, BOOL bSaw, BOOL bFire, BOOL bAltPress, const FLOAT3D &vEyes, const FLOAT3D &vDir);
// Every tick (the player's): the nails and magnets fly; its charges come back; not in hand - its spin and heat down.
void OnStep(CEntity *penPlayer);
// Every frame: the super saws' lights carried along where they're drawn.
void OnFrame(void);
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
void Reset(void);
void Preload(void);   // its models read ahead - a world's load (Main's US_OnWorldLoad)
// (tests) a magnet stuck in the world, its field "<m ahead> [m up]" along the view, armed now
void TestMagnet(CEntity *penPlayer, const char *strArgs);
// ULTRAKILL's Zap through the same water (EnemyIdentifier.Zap - D-074; the Electric railcannon's beam into water, an
// aftershock): from vAt, in body iBody (Water.h) - V1 if he touches it (50, all of it hard; his dash, and 0.8 s after the
// last such zap, keep it off); every live enemy touching it, at any distance, but ulSource - max(0.5 if zapped within 5 s,
// else 2; fUk) x us_fDamageScale, no knockback, no style of its own; a water-only zap (bWaterOnly) not on one zapped
// within 1 s. Each zapped: his own aftershock 0.5 s on (Electrify). Those in aulDone (if given) left out, the zapped added
// to it. How many enemies it zapped.
ULONG ZapWater(CEntity *penPlayer, const FLOAT3D &vAt, INDEX iBody, FLOAT fUk, ULONG ulSource, BOOL bWaterOnly,
  std::vector<ULONG> *paulDone = NULL);
// Electricity on an enemy (the zapper's zap, the Electric railcannon's beam, a zap through water): nails or magnets in
// him, or water he touches - his aftershock 0.5 s on (see Nailgun.cpp's). TRUE: one's coming. Told after its damage,
// that hit killing him (bJustKilled): its Death's 0.1 s one too (OnEnemyDeath) - ULTRAKILL lights him before the hurt.
BOOL Electrify(CEntity *penPlayer, CEntity *penEnemy, BOOL bJustKilled = FALSE);
// An enemy dead, by anything (Damage.cpp): his aftershock still coming - another 0.1 s on, as EnemyIdentifier.Death's
// "beingZapped" one (the 0.5 s one comes too).
void OnEnemyDeath(CEntity *penEnemy);
// Our rockets' homing (Grenade's magnets): a magnet in an enemy - the nearest whose field vFrom's in (bInField), else
// the newest in sight; FALSE none.
BOOL EnemyMagnet(CEntity *penPlayer, const FLOAT3D &vFrom, FLOAT3D &vAt, BOOL &bInField);
// A rocket's blast on an enemy (its DamageMagnet): his magnets worn - 3 and broken (their nailbomb).
void WearMagnets(CEntity *penEnemy, FLOAT fWear);
// A hitscan beam's line (a revolver's, a coin's, a railcannon's): the magnets on it broken - their Cube's Breakable,
// weak and precision only (RevolverBeam breaks the weak; shotgun pellets, nails, blasts can't), destroys the magnet: its
// OnDestroy's Launch - the nailbomb, as its end. Met as ULTRAKILL's beam meets its Cube: the beam's radius fBeamR (u)
// about its line, the Cube a box 0.6 u wide along its shaft.
void ShootMagnets(const FLOAT3D &vFrom, const FLOAT3D &vTo, FLOAT fBeamR);
// The Feedbacker's punch that met nothing else: the punchable saws before him - or a magnet's, 6 to 12 u ahead - sent on
// where he looks (Punch's sawblades). TRUE - one was.
BOOL PunchSaws(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead);
// The slam's sweep this tick (UsMove's - its GroundCheck while heavyFall: from v0 down to v1, fR across): each magnet
// stuck in the world it meets broken - at its end its saws sent through it, its nails burst (ULTRAKILL itself, the
// owner's, 2026-10-26: slammed onto, it goes in black smoke). How many.
ULONG SlamMagnets(const FLOAT3D &v0, const FLOAT3D &v1, FLOAT fR);
// The Knuckleblaster on Sawed-On's thrown saw (Saw.h): its chain snapped, the saw a sawblade of its own, flying from
// vAt at vVel (m/s) - its TurnIntoSawblade: NailAltChainsaw, 1.5 a hit, 5.9 hits, off walls, its weight 5 on a magnet.
void ChainsawBlade(CEntity *penPlayer, const FLOAT3D &vAt, const FLOAT3D &vVel);
// Tests: nails fired, hits on enemies, nails stuck in the world, magnets out.
ULONG Fired(void);
ULONG Hits(void);
CTString Status(void);

}; // namespace

#endif

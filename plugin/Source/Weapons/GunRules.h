/* UltraSam - ULTRAKILL's guns' rules, pure: a tick's input to its output, nothing read or written in the game (the game
 * side is UsWeapons.cpp). Numbers are ULTRAKILL's (its units, its damage): the wiki's weapon pages and the saved data
 * read-only (D-012) - docs/MECHANICS.md §3. What neither gives is marked [check].
 *
 * M2 slice 1: the Revolver's primary fire (a hitscan beam, a 0.5 s cooldown, held fire keeps that rate) and the crit
 * point (MECHANICS §2.5): a sphere at an enemy's head - the beam passing through it is a headshot.
 * M2 slice 3: the Piercer's alternate fire - held 0.5 s to charge, let go charged: a beam of 3 hits that goes on
 * through an enemy it killed; a 2.5 s cooldown. */
#ifndef ULTRASAM_GUNRULES_H
#define ULTRASAM_GUNRULES_H

#include "StdH.h"

namespace gunrules {

// One fire of a gun.
struct Fire {
  FLOAT fDamage;     // per hit (wiki: the Revolver's 1)
  FLOAT fCooldown;   // s between shots, held or tapped (wiki: 0.5)
  FLOAT fHeadMul;    // a headshot's damage over a body hit (wiki: 2)
  FLOAT fLimbMul;    // a limb's (wiki: 1.5; Sam's monsters have no limbs to tell yet - unused)
};
extern const Fire REVOLVER;
// The alternative revolver's (its prefab's Revolver Beam Alternative: damage 1.25, strongAlt - no crit bonus, its
// critDamageOverride 0; its Revolver2 animator's Shoot: ReadyGun at 1.19 s, speed 1)
extern const Fire REVOLVER_ALT;

// A gun's trigger between ticks.
struct Trigger {
  FLOAT fNext;       // s: the time it can fire again
};

// This tick (at fNow, s) with the fire held or not: TRUE - a shot now; the trigger's next time moved on.
BOOL Pull(Trigger &tr, const Fire &fi, BOOL bHeld, FLOAT fNow);

// A beam from vFrom along vDir (a unit vector) that stops at fHit (m): does it pass through the sphere (vCentre,
// fRadius) before it stops (the sphere's front within the hit, so a head behind the body it hit doesn't count)?
BOOL Through(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fHit, const FLOAT3D &vCentre, FLOAT fRadius);

// A charged fire (the Piercer's alternate).
struct ChargedFire {
  FLOAT fCharge;     // s held to be charged (code: 100 at 175 a second - 0.571 s; the wiki says half a second)
  FLOAT fCooldown;   // s after a shot (wiki: 2.5)
  INDEX ctHits;      // hits a shot has (wiki: 3; data: Revolver Beam Super hitAmount 3)
  INDEX ctPerTarget; // ...on one target at most (data: maxHitsPerTarget 3)
  FLOAT fDamage;     // per hit (wiki: 1)
  FLOAT fHeadMul;    // a headshot's (wiki: 2.5)
};
extern const ChargedFire PIERCER;
// ...and its Piercer's (Revolver Beam Super Alternative: 6 hits, 4 on one, 1.25, no crit bonus; its charge back at half
// the rate - 5 s)
extern const ChargedFire PIERCER_ALT;

// Its state between ticks.
struct Charge {
  INDEX bCharging;   // its chargingPierce: the key held, charging, as of the last tick
  INDEX bReady;      // charged (told once)
  FLOAT fStart;      // s: the charge began
  FLOAT fNext;       // s: it can charge again (the cooldown - its battery)
  FLOAT fValue;      // its pierceShotCharge, 0..100: up 175 a second held, down as fast let go
};
enum ChargeEvent { CH_NONE, CH_START, CH_READY, CH_FIRE, CH_CANCEL };

// This tick (at fNow, dt long) with the key held or not, the left button held or not, the gun ready or not (its
// gunReady and shootReady - frozen while it isn't): what happened - began charging, charged, fired (full: let go, or the
// left button - the cooldown begins), let go before it was charged (nothing fired; the charge kept, falling).
ChargeEvent Hold(Charge &ch, const ChargedFire &cf, BOOL bHeld, BOOL bFire, BOOL bReady, FLOAT fNow, FLOAT dt);

// A piercing shot's hits handed out along its beam: targets in its order with their health and the damage a hit does
// them; each takes hits until it's dead or has its most, the rest go on to the next. aiHits gets each one's hits.
void Pierce(const ChargedFire &cf, const FLOAT *afHealth, const FLOAT *afPerHit, INDEX ctTargets, INDEX *aiHits);
// ...one target's of them, as the beam meets it: ctLeft the hits it has left (its hitAmount less its bodiesPierced) -
// taken down by them. 0: none left (what's behind - an explosive, a coin - isn't touched either).
INDEX PierceHits(const ChargedFire &cf, FLOAT fHealth, FLOAT fPerHit, INDEX &ctLeft);

// The crit point of an enemy whose box (absolute, m) is this: the sphere at the top of it [check: a table per enemy -
// the owner's idea (OWNER_IDEAS 8), Sam's monsters measured in the game].
void CritPoint(const FLOATaabbox3D &box, FLOAT3D &vCentre, FLOAT &fRadius);

}; // namespace

#endif

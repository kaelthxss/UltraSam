/* UltraSam - ULTRAKILL's style meter (M4.3; its StyleHUD and StyleCalculator - D-026: how and why, rewritten here).
 *
 * Points fill the meter of the rank (D 200, C 300, B 400, A 500, S 700, SS 850, SSS 1000, ULTRAKILL 1500); full - the next
 * rank, a quarter of its meter in; the meter drains (the rank's 1 .. 8, x15 a second); empty - the rank below, three
 * quarters in; below D - the combo's over. A hit taken: a rank down.
 * Points: a hit's (by the weapon and where: StyleCalculator's table) times the air's multiplier (1 .. 3: up 2 a second in
 * the air or sliding, down 10 a second on the ground); a kill's names it (KILL, HEADSHOT, LIMB HIT, CRITICAL PUNCH...);
 * more kills within 0.5 s - DOUBLE KILL, TRIPLE KILL, MULTIKILL; PARRY 100; RICOSHOT 50 (+15 a coin past the first);
 * HEADSHOT COMBO, QUICKDRAW, FISTFUL OF DOLLAR (a punched coin into an enemy: 50), ARSENAL; the slam's: GROUND SLAM 60
 * killing, 20 a hit.
 * The time going back (a save loaded) - all of it anew, as a new try there.
 * Freshness: each gun's points times FRESH 1.5 / USED 1 / STALE 0.5 / DULL 0 by how much it's been used (each scoring
 * use -0.7 x the move's factor, the other slots' guns +0.5; not below what the number of guns allows: 2 - USED).
 * The rank sets how fast hard damage goes (Damage.h).
 *
 * Drawn by the HUD (Hud.h) on ULTRAKILL's StyleCanvas: the rank's picture over its meter, the feed of names (3 s each),
 * the multiplier, the gun's freshness. Only while a combo's on, as there. */
#ifndef ULTRASAM_STYLE_H
#define ULTRASAM_STYLE_H

#include "StdH.h"

namespace style {

extern INDEX us_bStyle;       // 1: the style meter
extern INDEX us_bWelcomeParty; // 1: WELCOME PARTY (ours: an enemy killed in his first second; tests turn it off)

// The rank (0 D .. 6 SSS - ours top, in ULTRAKILL's place: the ranks Devil May Cry 4's seven), the meter's points in it.
INDEX Rank(void);
// The top rank (ULTRAKILL's rankIndex 7 - its ULTRAKILL rank; ours SSS, 6)
INDEX TopRank(void);
FLOAT Meter(void);
// All the points given since the world's load (ULTRAKILL's StatsManager.stylePoints - its level's style).
ULONG Total(void);
// Points as ULTRAKILL's StyleHUD.AddPoints: strId its name ("" none shown); iGun the gun that scored (its freshness: 1 the
// Piercer, 2 the Marksman; 0 none - a fist, a parry); ctCount a count shown ("x3"; -1 none); strPrefix before the name.
void AddPoints(INDEX iPoints, const char *strId, INDEX iGun = 0, INDEX ctCount = -1, const char *strPrefix = "");
// A hit on an enemy by the player (Damage.cpp's CEnemyBase::ReceiveDamage): its points by the weapon and the zone.
void OnEnemyHurt(CEntity *penEnemy, enum DamageType dmt, INDEX iZone, BOOL bKilled);
// An enemy killed by the blast of a bomb of the player's (ours, Damage.h): CHAIN REACTION, or SPECIAL DELIVERY for one
// punched back - each 60, a multikill's.
void OnBombKill(CEntity *penEnemy, BOOL bDelivered);
// A revolver's beam into a live enemy (ours, not a coin's): its HEADSHOT COMBO (headshots in a row, 3 s apart at most:
// 20 each from the second - its RevolverBeam/GunControl), its QUICKDRAW (50: fired as the gun's drawn - its PickUp).
void OnRevolverHit(BOOL bHead, BOOL bQuickdraw, INDEX iGun);
// What hits next, for ARSENAL (an enemy killed after hits by more than one weapon: 50 - its EnemyIdentifier's
// hitterWeapons): 0 - the gun in hand's bullets (the Piercer, the Marksman), 3 - a punched coin; the fists aren't weapons.
INDEX Hitter(void);           // (what SetHitter set now)
void SetHitter(INDEX iKind);   // (0 by the damage's type; 1 the Piercer, 2 the Marksman, 3 the cannon, 4 the shotgun's
                               // pellets, 5 its point-blank zone, 6 a nail, 7 the Jackhammer, 8 the zapper, 9 the
                               // railcannon's beam, 10 its drill drilling, 11 the drill punched, 12 the drill's first hit,
                               // 13 the cannonball, 15-17 Sawed-On's saw, 18 the Whiplash, 19 electricity - a zap through
                               // water, an aftershock's: no points but a kill's AIRSHOT and multikill)
// The player hurt: a rank down (ULTRAKILL's GetHurt: RemovePoints(0), DescendRank).
void OnPlayerHurt(void);
// An enemy in the air as its style asks it (off the ground, not a flier or a swimmer) - a rocket's airshot too.
BOOL IsAirborne(CEntity *penEnemy);
// Every tick (the player's): the meter drains, the air multiplier, the freshness, the feed.
void OnStep(CEntity *penPlayer);
// What the HUD draws of it (Hud.cpp: on ULTRAKILL's StyleCanvas).
struct View {
  BOOL bCombo;            // shown only while a combo's on
  INDEX iRank;            // its picture
  FLOAT fFill;            // its meter, 0..1
  FLOAT fAir;             // the multiplier
  FLOAT fScale, fShake;   // the picture's pop and shake
  BOOL bFresh;            // a gun of ours in hand: its freshness
  FLOAT fFresh;           // 0..10 (its four states: DULL from 0, STALE 1, USED 5, FRESH 7.5)
  const char *strFresh;
  COLOR colFresh;
  INDEX ctFeed;           // the feed, the newest first
  CTString astrFeed[8];
  COLOR acolFeed[8];
};
void GetView(View &v);
void Reset(void);
CTString Status(void);
// tests: "all <f>" or "<gun> <f>" - the freshness set (0..10); "score <gun>" - a move of 10 points by it; always its
// guns' freshness into the log ("fresh: 1=...")
void TestFresh(const char *strArgs);

}; // namespace

#endif

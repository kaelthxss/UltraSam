/* UltraSam - Sam's enemies' shots we fly instead of his hitscan (D-068 - Sam's side: ours, the owner's design).
 * The Arachnoids' (Scorpman) minigun: Sam's FireBullet - every other 0.1 s (5 a second), its bullet of 3 (jitter 10,
 * 250 m) cast at once from its gun (CBullet::LaunchBullet: a ray, its hit's damage) - now a shot of ours from the same
 * gun along the bullet's own way (its jitter us_fScorpShotSpread of Sam's - the owner's narrower fan), its damage Sam's:
 * flying us_fScorpShotSpeed (the owner: about twice the blue Biomech's laser, 60 m/s, then 300 - "25% faster still");
 * seen as a yellow beam, "not thin, not fat"); a punch parries it - back at the scorpion that fired it,
 * as every shot. The owner, 2026-11-28: "they're unfair - hitscan, so many of them, they just erase us".
 * Ours, not Sam's entities - no models, no lights, no sounds of their own: each a point moving a tick at a time, its way
 * through the world tested by the empty-space grid (raygrid::Cast - the owner: "not every one checking all 5000 objects
 * on the map"), the player's box alone met (an enemy's shot passes the other enemies, as ULTRAKILL's enemies' do; Sam's
 * hitscan stopped on them); parried - the player's: the enemies' boxes met, ULTRAKILL's parried Projectile's damage (its
 * damage / 4 on a hit; its parried explosion where it ends - 35, Blast.h), the world as before. 250 m their way at most
 * (Sam's bullet's). Drawn in the world's depth as the nails are (Nailgun's pass): a streak back along its way, added. */
#ifndef ULTRASAM_ENEMYSHOTS_H
#define ULTRASAM_ENEMYSHOTS_H

#include "StdH.h"

namespace enemyshots {

extern INDEX us_bScorpShots;       // 1: the scorpions' bullets flying shots; 0: Sam's hitscan, as before
extern FLOAT us_fScorpShotSpeed;   // m/s
extern FLOAT us_fScorpShotSpread;  // Sam's jitter scaled: 1 his own (up to 2.3 degrees off), 0 all at the player's body
extern FLOAT us_fScorpShotWidth;   // m: its old streak's glow (its core a third of it)
extern FLOAT us_fScorpShotLength;  // m: its old streak back along its way
extern FLOAT us_fScorpShotTip;     // m: its red-hot tip's radius (a glow facing the eye)
extern INDEX us_bScorpShotStreak;  // 1: the old yellow-to-orange streak drawn too (its look before the tip and trail)

// CBullet::LaunchBullet patched (FALSE: not - Sam's hitscan stays)
BOOL Init(void);
// Every tick: they fly, meet what's on their way.
void OnStep(CEntity *penPlayer);
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// For the punch (Fist.cpp): the shots now; an enemy's one flying - its place and its way this tick (FALSE: none, or the
// player's already)
INDEX Count(void);
BOOL Flying(INDEX i, FLOAT3D &vAt, FLOAT3D &vStep);
CEntity *Sender(INDEX i);   // the enemy that fired it (NULL: gone from the world)
FLOAT Speed(INDEX i);       // m/s
FLOAT Damage(INDEX i);      // Sam's, on the player
ULONG Id(INDEX i);          // ours, for the logs
// Sent back by a punch: the player's now - at vVel (m/s), on an enemy it hits fDirect (Sam's health), where it ends
// its parried explosion of fBlast (ULTRAKILL's damage, blast::StartParried); vBy - the punching player's eyes (counted:
// its gun within a step of him - a shot on him in its first step). Its gun's distance from him back (m).
FLOAT Parry(INDEX i, const FLOAT3D &vVel, FLOAT fDirect, FLOAT fBlast, const FLOAT3D &vBy);
// A parried one about vAt - flying, or burst this tick or the last (the style's FRIENDLY FIRE: Fist's SentNear)
BOOL ParriedNear(const FLOAT3D &vAt, FLOAT fRadius);
// (dev) one fired by the enemy ulID from its middle at the player - "id"
void Test(CEntity *penPlayer, const char *strArgs);
void Reset(void);
CTString Status(void);

}; // namespace

#endif

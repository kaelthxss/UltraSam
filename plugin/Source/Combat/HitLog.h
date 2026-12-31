/* UltraSam - the hit journal (the owner, 2026-10-22: "do it, sounds reasonable" - the damage is hard to check by eye even
 * with the debug on): every hit of the player's on an enemy, a line in a file in the mod's folder -
 * Mods\UltraSam\HitLog\<the day and time of its first hit>.txt: what hit it (its source, named around each of our hits by
 * From; the gun in hand), whom (his class, id, weight, the zone), the damage asked (ULTRAKILL's: ours / us_fDamageScale),
 * his health before and after and what it took (ULTRAKILL's too), killed, his knockback, how far. Caught where the hit is
 * dealt (CEntity::InflictDirectDamage), so a hit his own ReceiveDamage swallows (an invulnerable moment) is there too -
 * "reached 0". tools/check_hitlog.py sets "asked" against "taken" and lists each source's damages.
 * His marks - a key (us_iKeyMark, M) or us_HitMark(): "MARK n" in it, the screen beside it (<file>_markNN.tga), "MARK n"
 * on the screen - a moment he wants looked at ("sister, check this one").
 * Tab-separated, a line each:
 *   WORLD  clock  world  loaded                     (a world or a save loaded - written with the next line)
 *   HIT    n  clock  time  from  hand  class  id  weight  zone  dmt  asked  before  after  taken  killed  knock  dist  reached
 *          scale    (from: the source named; "by <class>" one not ours - a parried projectile; "range" Sam's range damage)
 *   MARK   n  clock  time  shot */
#ifndef ULTRASAM_HITLOG_H
#define ULTRASAM_HITLOG_H

#include "StdH.h"

namespace hitlog {

extern INDEX us_bHitLog;    // 1: the journal written
extern INDEX us_iKeyMark;   // the mark's key (a Windows key code; 0 none) - 'M'

// What hits next - a source's name (a string that lives on), around each of our hits as knockback::Next; the one before
// it back when it goes. The innermost named wins.
struct From {
  From(const char *strFrom);
  ~From();
  const char *strWas;
};
// The source named now (strElse: none named).
const char *Current(const char *strElse);

// CEntity::InflictDirectDamage hooked (the hits caught where they're dealt).
BOOL Init(void);
// An enemy's ReceiveDamage reached by a hit of the player's (Damage.cpp's hook): inside a hit caught here - its knockback
// and zone noted for its line; else (Sam's range damage - his rockets, his grenades) its line written now.
void Reached(CEntity *penEnemy, INDEX iDmt, FLOAT fDamage, FLOAT fBefore, FLOAT fAfter, BOOL bKilled, INDEX iZone,
  FLOAT fKnock, const FLOAT3D &vHit);
// A mark: "MARK n", the screen beside it, shown.
void Mark(void);
// Every frame (before the debug shot's grab): the mark's key, the screen grabbed for a mark, the file flushed now and then.
void OnFrame(CDrawPort *pdp);
// A world or a save loaded: its line (with the next one written).
void Reset(const CTFileName &fnmWorld, const CTFileName &fnmLoaded);
// What the HUD shows of a mark (FALSE: none now): its text, its alpha.
BOOL Toast(CTString &str, FLOAT &fAlpha);
// The game closing: the file closed.
void Close(void);
CTString Status(void);

}; // namespace

#endif

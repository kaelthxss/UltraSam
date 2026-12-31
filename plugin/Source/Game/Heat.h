/* UltraSam - Sam's desert heat off (the owner, 2026-12-01: "on the Alley of Sphinxes, over its last arena, a trigger of
 * heat damage; the same on the Dunes if you go far out of the map - switch them off. Taking its damage away alone won't
 * do: it tosses you up too, that can get in the way - remove it or ignore the mechanic whole").
 * It's no entity but a sector's content: WorldBase.es's content type 5, "Desert heat" - 10 s in it, then 10 of health
 * every 2 s (the engine's MovableEntity.es TestContentDamage: DMT_HEAT, its direction straight up - each hit Player.es's
 * DamageImpact turned into a kick up, "stood in the sun for too long" its death). At a world's load every content type
 * that hurts by heat gets no damage (its amount 0): the engine inflicts nothing then - no hit, no kick, no red screen, no
 * yell; on the enemies in it as well. The sectors stay as they were (their content's name, the rest of it Air's). */
#ifndef ULTRASAM_HEAT_H
#define ULTRASAM_HEAT_H

#include "StdH.h"

namespace heat {

extern INDEX us_bNoHeat;   // 1: Sam's desert heat off (dev - 0: kept, from the next world's load)

// A world loaded (a level's start, a save's load): its heat's damage taken away; its sectors of heat counted.
void OnWorldLoad(CWorld *pwo);
// Tests: the player put inside the nearest sector of heat, on its floor (none: nothing).
void GoHeat(CEntity *pen);
CTString Status(void);

}; // namespace

#endif

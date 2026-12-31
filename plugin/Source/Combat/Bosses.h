/* UltraSam - Sam's bosses fought as their ULTRAKILL twins. Each boss of Sam's has a twin of ULTRAKILL's - the one whose
 * fight's track plays over his bar (Music.txt) - and holds out as long as it does against our guns: his health in
 * ULTRAKILL's points (Sam's / us_fDamageScale) brought to the twin's by the player's hits on him, x (his / the twin's).
 * The Lava Golem of the Alley of Sphinxes: 10000 / 20 = 500 points, Leviathan 240 - x2.08: a revolver's shot 1 point of
 * his 240, as on Leviathan. Not his health itself: what else hurts him stays as Sam made it - the pyramid's beam on
 * Ugh-Zan III (no twin: his fight is the beam's), the scripts, his phases by his health's share (the owner, 2026-10-26:
 * "the final boss dies mostly of the saucer's beam - less health, and the beam wipes him out in a tick").
 * The twins' health: Mods\UltraSam\Bosses.txt ("boss:<level>:<class> <health>", "boss:<level> <health>"), read off the
 * player's ULTRAKILL (its prefabs' Machine / Statue health). */
#ifndef ULTRASAM_BOSSES_H
#define ULTRASAM_BOSSES_H

#include "StdH.h"

namespace bosses {

extern INDEX us_bBossTwins;   // 0: Sam's bosses as he made them - our hits on them as on anyone

// A new world: its level's twins out of the table.
void OnWorldLoad(const CTFileName &fnmWorld);
// Its twin's health (ULTRAKILL's points): 0 - none (not a boss, or no twin in this level).
FLOAT Twin(CEntity *pen);
// The player's hits on it x this: its health in ULTRAKILL's points over its twin's (1: none).
FLOAT Mul(CEntity *pen);
// Sam's health a point of ULTRAKILL's on it: us_fDamageScale x Mul - its bar, the damage shown, the hit journal.
FLOAT Scale(CEntity *pen);
// Sam's Air Elemental growing holds its health (AirElemental.es ReceiveDamage): no hit takes it under the next growth's
// share while it grows (60%, 40%), nor under 1 in its last - a hit that would is taken back. Its guard judges the hit by
// what it's dealt, before our twin's x (Damage.cpp's), so ours went past it: through the next share - its growth begun
// over at its first's speed, 44 s for its last - and to the death, lost while it grew (its ElementalLoop resumes all it
// doesn't know); then each hit taken back (the owner, 2026-11-03: "0 hp, and it can't be finished" - the hit journal: 80
// to -445, then -445 to -445). The line it holds now, -1 none (not growing, not it); HoldBack: its health as before a hit
// that passed it.
extern INDEX us_bGrowHold;   // 0: as before
FLOAT GrowHold(CEntity *pen);
void HoldBack(CEntity *pen, FLOAT fHealthBefore);
// Tests: "boss <id>" - that enemy made a boss (Sam's m_bBoss), its twin and multiplier said.
void Test(const char *strArgs);
CTString Status(void);

}; // namespace

#endif

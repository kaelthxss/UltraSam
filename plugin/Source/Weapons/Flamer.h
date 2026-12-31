/* UltraSam - Sam's flamethrower overheating (slot 4's third variant, D-033: its fire Sam's own - his damage, "mega huge",
 * the owner, 2026-11-03): 2 s of its flames and it overheats as ULTRAKILL's Jackhammer does hit at full speed - lowered,
 * its fire held off, steam out of its barrel, its hiss; the Jackhammer's cooldown of 7 s. Its heat is its flames: each
 * one Sam's flamer puts out is 0.1 s of it (a flame every 0.1 s held - PlayerWeapons.es FlamerFire; a tap two, its
 * start's and its stop's), and it cools at the rate it came only after a rest with none - tapped, it heats as held (the
 * owner, 2026-12-02 (D-074): "2 seconds, not 3; tapping it never overheats - you fire on and on, losing no firepower"). */
#ifndef ULTRASAM_FLAMER_H
#define ULTRASAM_FLAMER_H

#include "StdH.h"

namespace flamer {

extern INDEX us_bFlamerHeat;       // 1: it overheats
extern FLOAT us_fFlamerHeatTime;   // s of its flames to overheat (the owner's 2)
extern FLOAT us_fFlamerRest;       // s with no flame before its heat cools
extern FLOAT us_fFlamerCooldown;   // s it stays overheated (the Jackhammer's 7)
extern FLOAT us_fFlamerLowerDown;  // m lower overheated [check by eye]
extern FLOAT us_fFlamerLowerPitch; // degrees its barrel down overheated [check by eye]

// Every player action with the flamethrower in hand: his weapons' last flame (PlayerWeapons.es m_penFlame - a new one,
// or none after one: a flame out); overheated - his fire held off (Sam's flamer doesn't burn).
void OnAction(CEntity *penPlayer, CPlayerAction &pa, CEntity *penFlame);
// Every tick: the cooldown going on (in hand or not), the heat cooling after its rest; overheated in hand - the
// Jackhammer's steam heard, steam out of its barrel.
void OnStep(CEntity *penPlayer);
// How far it's lowered now, 0..1, eased by the frame's time (Viewmodel draws Sam's flamer by it).
FLOAT Lowered(void);
void Reset(void);
CTString Status(void);

}; // namespace

#endif

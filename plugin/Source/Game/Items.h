/* UltraSam - Sam's supplies away (the owner, 2026-10-20: "the ammo, health and armour pickups all removed; the artefacts
 * that open doors - Sam's keys - stay"): V1 heals by blood and ULTRAKILL's guns need no ammo. A level's Health Item,
 * Armor Item, Ammo Item and Ammo Pack entities removed as it loads (and one made later the tick it's made); its
 * KeyItems, weapon items, powerups and messages kept. Sam's ammo kept full meanwhile - his choosing skips an empty gun,
 * and slot 4's flamer burns his napalm.
 * The story's ones kept (the owner, 2026-10-22: "what to do next was built on pickups" - he was soft-locked): one with a
 * target (Item.es: its target triggered when it's crossed over - doors, waves) stays, drawn as an ULTRAKILL skull
 * (Pickups.h) and giving nothing ("it moves things on, but we mustn't heal"): Sam's touch of it off (it collides with
 * brushes alone - his EPass never comes; its physics his: one falling falls on to the floor), ours instead - the player's
 * box on its box: its target triggered, ULTRAKILL's
 * pick-up sound (a skull's ItemPickUpBubble), the item gone.
 * Sam's guns on the floor (the owner, 2026-10-22): all three revolvers from the start - the Marksman (his double colt)
 * given with the colt, his colts' items away; his grenade launchers' items his rocket launchers' (slot 4's explosive),
 * his chainsaws' away. A story's one of those away kept as a skull too.
 * Sam's power-ups (the owner, 2026-10-22): ULTRAKILL's Dual Wield (DualWield.h) - each kept so, taken by our touch. */
#ifndef ULTRASAM_ITEMS_H
#define ULTRASAM_ITEMS_H

#include "StdH.h"

namespace items {

extern INDEX us_bNoSupplies;   // 1: no health, armour or ammo to pick up; Sam's ammo always full
extern INDEX us_bAllRevolvers; // 1: the colt and the Marksman (his double colt) always - all three revolvers; no colts
                               // on the floor
extern INDEX us_bGunItems;     // 1: the grenade launchers on the floor rocket launchers, no chainsaws
extern INDEX us_bTestNoTouch;  // tests: 1 - the story's items not taken (the camera put by them)

// Every tick, with the player.
void OnStep(CEntity *pen);
// A new world: looked through again.
void Reset(void);
// A story's item kept (a supply, or a gun's away, with a target) - drawn as a skull (Pickups.h): 0 not one, 1 a health
// one (the red skull), 2 another (the blue one); 3 a power-up - ULTRAKILL's Dual Wield (DualWield.h), kept and taken so
// too, its target or none.
INDEX StoryKind(CEntity *pen);
CTString Status(void);

}; // namespace

#endif

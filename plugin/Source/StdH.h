/* UltraSam plugin precompiled header */
#ifndef ULTRASAM_STDH_H
#define ULTRASAM_STDH_H

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <Core/Core.h>

#include <Engine/Brushes/Brush.h>
#include <Engine/World/WorldRayCasting.h>

// this port to the SeriousBridge core (core/sam/SBridge.h): its log tag and temp folder (dev hook commands, test trace)
#define SB_NAME "UltraSam"

// a line of our journal in the console: off (define it as CPrintF(__VA_ARGS__) to read it); of a problem - said
#define US_DEV_ON FALSE
#define US_LOG(...) ((void)0)
#define US_LOG_PROBLEM(bProblem, ...) do { if (bProblem) CPrintF(__VA_ARGS__); } while (0)

// An enemy of Sam's in the game: of "Enemy Base" and not a spawner's template (Combat/Enemies.cpp). Every enemy of ours
// is looked for by it - not by its class alone.
BOOL UsEnemy(CEntity *pen);
// A body our guns meet: a model drawn as one, or an enemy of Sam's that stays an editor model with a solid body - his Air
// Elemental (an invisible model, its body drawn by particles: Croteam left its SwitchToModel out), met by Sam's projectiles
// by its collision box, never by the engine's rays (sweep::Cast meets it).
BOOL UsBody(CEntity *pen);
// Alive as ULTRAKILL's EnemyIdentifier.dead has it right after a hit: by its health too. Sam's ENF_ALIVE comes off only
// as its EDeath is handled - after the step of whoever hit it (CLiveEntity::ReceiveDamage sends it); its health falls at
// once. Every "did this hit kill it" of ours asks this (Combat/Enemies.cpp).
BOOL UsAlive(CEntity *pen);

#endif

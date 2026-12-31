/* UltraSam - everything that depends on which Serious Sam it runs in (D-014: TSE 1.07 first, TFE 1.05 from M2), in one
 * place: Entities functions by their mangled names, entity property ids, Sam's effects, the player action's bits, Sam's
 * weapon numbers.
 * The rest of the plugin takes them from here. Numbers: the SDK's generated tables (Includes/Engine10x/EntitiesV/*_tables.h)
 * and SeriousHL's Weapons.cpp, which runs on both games. */
#ifndef ULTRASAM_SAMGAME_H
#define ULTRASAM_SAMGAME_H

#include "StdH.h"

namespace game {

// --- Entities functions (ClassicsCore_GetEntitiesSymbol), the same names in TFE and TSE
static const char *const SYM_RECEIVE_DAMAGE = "?ReceiveDamage@CPlayer@@UAEXPAVCEntity@@W4DamageType@@MABV?$Vector@M$02@@2@Z";
static const char *const SYM_FIRE_GRENADE = "?FireGrenade@CPlayerWeapons@@QAEXJ@Z";
static const char *const SYM_KICK_ENTITY = "?KickEntity@@YAXPAVCEntity@@V?$Vector@M$02@@@Z";
static const char *const SYM_ENEMY_RECEIVE_DAMAGE =
  "?ReceiveDamage@CEnemyBase@@UAEXPAVCEntity@@W4DamageType@@MABV?$Vector@M$02@@2@Z";
static const char *const SYM_RENDER_CROSSHAIR =
  "?RenderCrosshair@CPlayerWeapons@@QAEXAAVCProjection3D@@PAVCDrawPort@@AAVCPlacement3D@@@Z";

// --- entity properties: (class << 8) | number - Player.es 401, PlayerWeapons.es 402, Projectile.es 501, the same in both
static const ULONG PROP_WEAPONS = (401UL << 8) | 16;   // CPlayer::m_penWeapons
static const ULONG PW_CURRENT = (402UL << 8) | 4;      // CPlayerWeapons::m_iCurrentWeapon
static const ULONG PW_MODEL = (402UL << 8) | 25;       // CPlayerWeapons::m_moWeapon
static const ULONG PROP_SO_MOUTH = (401UL << 8) | 70; // CPlayer's sound objects: the mouth (jump, pain, death),
static const ULONG PROP_SO_FOOTL = (401UL << 8) | 71; //   the feet (steps, landing, swimming),
static const ULONG PROP_SO_FOOTR = (401UL << 8) | 72;
static const ULONG PROP_SO_BODY = (401UL << 8) | 73;  //   the body (water in and out),
static const ULONG PROP_SO_SPEECH = (401UL << 8) | 78; //   the speech (his quotes: a VoiceHolder's EVoiceMessage)
static const ULONG PROP_CENTER_MESSAGE = (401UL << 8) | 41;      // CPlayer::m_strCenterMessage (a trigger's message,
static const ULONG PROP_CENTER_MESSAGE_END = (401UL << 8) | 42;  //   centred low) and m_tmCenterMessageEnd (shown till then)
static const ULONG PJ_DAMAGE = (501UL << 8) | 14;      // CProjectile::m_fDamageAmount
static const ULONG PJ_RANGEDAMAGE = (501UL << 8) | 15; // CProjectile::m_fRangeDamageAmount

// Sam's debris (Flags.h ECF_DEBRIS): only brushes stop it, nothing goes off on touching it
static const ULONG ECF_DEBRIS = ((1UL << 0) << ECB_TEST) | ((1UL << 5) << ECB_IS);

// --- Sam's effects: Classes\BasicEffect.ecl started by an ESpawnEffect (BasicEffects.es; event 601 << 16 in both games).
// The bullet hits ("...NOSOUND") are the spray Sam's bullets kick up; TFE has no grass, wood or snow hits and no dust.
static const ULONG EVENTCODE_SPAWNEFFECT = 0x02590000;
enum Effect { BET_SHOCKWAVE = 6, BET_CANNONSHOCKWAVE = 16, BET_BULLETTRAIL = 20, BET_HIT_STONE = 34, BET_HIT_SAND = 35,
  BET_HIT_REDSAND = 39,
#if SE1_GAME == SS_TFE
  BET_HIT_GRASS = BET_HIT_STONE, BET_HIT_WOOD = BET_HIT_STONE, BET_HIT_SNOW = BET_HIT_STONE, BET_DUST_FALL = -1 };
#else
  BET_HIT_GRASS = 44, BET_HIT_WOOD = 45, BET_HIT_SNOW = 55, BET_DUST_FALL = 53 };
#endif
// the floor's surface (WorldBase.es) [check TFE's]
enum Surface { SURFACE_SAND = 9, SURFACE_WATER = 12, SURFACE_RED_SAND = 13, SURFACE_GRASS = 17, SURFACE_WOOD = 18,
  SURFACE_GRASS_SLIDING = 19, SURFACE_GRASS_NOIMPACT = 20, SURFACE_SNOW = 21 };

// --- the player's action (Player.es buttons)
static const ULONG PLACT_FIRE = 1UL << 0;
static const ULONG PLACT_3RD_PERSON_VIEW = 1UL << 7;
#if SE1_GAME == SS_TFE
static const INDEX PLACT_SELECT_WEAPON_SHIFT = 9;
#else
static const INDEX PLACT_SELECT_WEAPON_SHIFT = 14;
#endif

// --- Sam's weapons (Player.es WeaponType); TFE has no chainsaw, flamer or sniper rifle (D-014)
#if SE1_GAME == SS_TFE
enum Weapon { W_KNIFE = 1, W_COLT = 2, W_DOUBLECOLT = 3, W_SINGLESHOTGUN = 4, W_DOUBLESHOTGUN = 5, W_TOMMYGUN = 6,
  W_MINIGUN = 7, W_ROCKETLAUNCHER = 8, W_GRENADELAUNCHER = 9, W_LASER = 14, W_IRONCANNON = 16,
  W_CHAINSAW = -100, W_FLAMER = -101, W_SNIPER = -102 };
#else
enum Weapon { W_KNIFE = 1, W_COLT = 2, W_DOUBLECOLT = 3, W_SINGLESHOTGUN = 4, W_DOUBLESHOTGUN = 5, W_TOMMYGUN = 6,
  W_MINIGUN = 7, W_ROCKETLAUNCHER = 8, W_GRENADELAUNCHER = 9, W_CHAINSAW = 10, W_FLAMER = 11, W_LASER = 12, W_SNIPER = 13,
  W_IRONCANNON = 14 };
#endif

}; // namespace

#endif

/* UltraSam - damage to Sam's player by V1's rules. See Damage.h. */
#include "StdH.h"
#include "GameTime.h"
#include "Gasoline.h"
#include "Damage.h"
#include "Bosses.h"
#include "Crit.h"
#include "ShellVar.h"
#include "SamGame.h"
#include "UsMove.h"
#include "Movement.h"
#include "Fist.h"
#include "Blood.h"
#include "GunRules.h"
#include "Style.h"
#include "DamageDebug.h"
#include "Knockback.h"
#include "HitLog.h"
#include "LevelStats.h"
#include "Nailgun.h"
#include "Player.h"
#include "SBridge.h"
#include "Feel.h"

#include <Extras/XGizmo/Objects/StructPtr.h>
#include <CustomMod/Game/SessionProperties.h>
#include <stdio.h>

namespace damage {

typedef void (CEntity::*CReceiveDamage)(CEntity *, enum DamageType, FLOAT, const FLOAT3D &, const FLOAT3D &);
static CReceiveDamage _pReceiveDamage = NULL;
static CReceiveDamage _pEnemyReceiveDamage = NULL;
static CReceiveDamage _pLarvaReceiveDamage = NULL;   // (the Exotech Larva's own - HookLarva)
static BOOL _bLarvaHooked = FALSE, _bLarvaFailed = FALSE, _bLarvaLooked = FALSE;
static INDEX _iDamageSlot = -1;   // (ReceiveDamage's slot in an entity's vtable)
// Sam's KickEntity (an enemy's blow pushing what it hit - the Werebull's ram): none on the player right after a parry
typedef void (*CKickEntity)(CEntity *, FLOAT3D);
static CKickEntity _pKickEntity = NULL;
static BOOL _bKickHooked = FALSE;
static ULONG _ctKicksOff = 0;

static void P_KickEntity(CEntity *penTarget, FLOAT3D vSpeed) {
  if (penTarget != NULL && penTarget == movement::Tracked() && fist::KicksOff()) {
    _ctKicksOff++;
    return;
  }
  _pKickEntity(penTarget, vSpeed);
};
static BOOL _bHooked = FALSE, _bEnemyHooked = FALSE;
static ULONG _ctBlocked = 0, _ctTaken = 0, _ctEnemyHits = 0, _ctDrowning = 0, _ctOwnShots = 0;
static ULONG _ctPushesUndone = 0;   // Sam's pushes of a hit on V1 taken back (D-067: ULTRAKILL's GetHurt pushes none)
static ULONG _ctOwnNormal = 0;   // his own hits on Tourist and Easy taken by Normal's rule (his blasts not spared)
static ULONG _ctOwnFree = 0;     // his own blasts and fire's hurts: no style lost, no hard damage
static CTString _strTaken = "none";   // the last hit taken: by what, its type, how much

INDEX us_bHardDamage = TRUE;
INDEX us_iDifficulty = -1;
INDEX us_iTestDummy = 0;

static FLOAT _fAntiHp = 0.0f;       // ULTRAKILL's antiHp
static FLOAT _fAntiCooldown = 0.0f; // its antiHpCooldown (s)
static FLOAT _fHealthLast = -1.0f;  // the player's health the tick before (healing above the line taken back)

// (the game's, by address - asked each tick and each hit: ShellVar.h)
static ShellVar<INDEX> _svDifficulty("gam_iStartDifficulty");

INDEX Difficulty(void) {
  if (us_iDifficulty >= 0) return Clamp(us_iDifficulty, (INDEX)0, (INDEX)4);
  return Clamp(_svDifficulty.Get(0) + 1, (INDEX)0, (INDEX)4);
};

FLOAT HardDamage(void) { return _fAntiHp; };
FLOAT HardCooldown(void) { return _fAntiCooldown; };

static FLOAT Line(void) { return 100.0f - _fAntiHp; };

void AddHardDamage(CEntity *pen, FLOAT fAmount, FLOAT fCap) {
  if (!us_bHardDamage || pen == NULL || !(pen->GetFlags() & ENF_ALIVE)) return;
  const FLOAT fHealth = ((CLiveEntity *)pen)->en_fHealth;
  if (fHealth > 100.0f) return;
  // (ForceAddAntiHP under its cap, or up to the cap once)
  FLOAT fWant = _fAntiHp + fAmount;
  if (fWant > fCap) {
    if (_fAntiHp > fCap) return;
    fWant = fCap;
  }
  fWant = Clamp(fWant, 0.0f, 99.0f);
  // (its health kept: dontOverwriteHp)
  if (fHealth > 100.0f - fWant) fWant = 100.0f - fHealth;
  const FLOAT fWas = _fAntiHp;
  _fAntiHp = Max(fWant, 0.0f);
  const FLOAT fBase = Difficulty() < 3 ? 1.0f : 2.0f;
  if (_fAntiCooldown < fBase) _fAntiCooldown = fBase;
  _fAntiCooldown += _fAntiHp - fWas < 50.0f ? (_fAntiHp - fWas) / 20.0f : 2.5f;
};

void AddHardOnly(CEntity *pen, FLOAT fAmount) {
  if (!us_bHardDamage || pen == NULL || !(pen->GetFlags() & ENF_ALIVE)) return;
  const FLOAT fHealth = ((CLiveEntity *)pen)->en_fHealth;
  if (fHealth > 100.0f) return;
  // (its GetHurt: antiHp += damage x its multiplier, once, under 99 and the health kept - its cooldown set by the hit)
  _fAntiHp = Clamp(Min(_fAntiHp + fAmount, 100.0f - fHealth), 0.0f, 99.0f);
};

FLOAT Heal(CEntity *pen, FLOAT fHealth) {
  if (pen == NULL || !(pen->GetFlags() & ENF_ALIVE)) return 0.0f;
  CLiveEntity *plen = (CLiveEntity *)pen;
  const FLOAT fBefore = plen->en_fHealth;
  // (at the line already: none)
  if (fBefore >= Line()) return 0.0f;
  plen->en_fHealth = Min(fBefore + Max(fHealth, 1.0f), Line());
  _fHealthLast = plen->en_fHealth;
  return plen->en_fHealth - fBefore;
};

// ULTRAKILL's GetHurt: the hit's hard part
static void Hurt(FLOAT fTaken, FLOAT fHealthAfter) {
  if (!us_bHardDamage || fTaken <= 0.0f || Difficulty() < 2 || fHealthAfter > 100.0f) return;
  _fAntiHp = Min(_fAntiHp + fTaken * 0.35f, 99.0f);
  if (_fAntiCooldown == 0.0f) _fAntiCooldown += 1.0f;
  if (Difficulty() >= 3) _fAntiCooldown += 1.0f;
  _fAntiCooldown += (FLOAT)((INDEX)fTaken / 20);
};

void OnStep(CEntity *pen) {
  const FLOAT dt = _pTimer->TickQuantum;
  // (the style's rank: from 4 on its cooldown goes rank/2 a second and it goes rank x 10; its top - ULTRAKILL's rank,
  // ours SSS - none at all. The owner, 2026-11-28: at our top rank its line stayed - it waited for a rank 7 we don't have)
  const INDEX iRank = style::Rank();
  if (!us_bHardDamage || Difficulty() < 2 || iRank >= style::TopRank()) {
    _fAntiHp = _fAntiCooldown = 0.0f;
  } else if (_fAntiCooldown > 0.0f) {
    _fAntiCooldown = Max(_fAntiCooldown - dt * (iRank >= 4 ? (FLOAT)(iRank / 2) : 1.0f), 0.0f);
  } else if (_fAntiHp > 0.0f) {
    _fAntiHp = Max(_fAntiHp - dt * (iRank >= 4 ? iRank * 10.0f : 15.0f), 0.0f);
  }
  if (pen == NULL || !(pen->GetFlags() & ENF_ALIVE)) {
    _fHealthLast = -1.0f;
    return;
  }
  CLiveEntity *plen = (CLiveEntity *)pen;
  // V1's health 100 at most on every difficulty (ULTRAKILL's hp: its GetHealth up to 100 - its hard damage). Sam's
  // Tourist and Easy put his top at 200 (TopHealth: a level's start - the marker's health of it -, a respawn, his items,
  // the Tourist's healing), and a level begun at 200 stayed so - "Sam's own extra health". The owner, 2026-11-28: "on
  // Tourist and Easy make the max health 100, not 200"
  if (plen->en_fHealth > 100.0f) {
    plen->en_fHealth = 100.0f;
    feel::NoteHealth(pen);
  }
  // (healed above the line some other way - Sam's items: back to it)
  if (_fHealthLast >= 0.0f && plen->en_fHealth > _fHealthLast && plen->en_fHealth > Line() && _fHealthLast <= 100.0f) {
    plen->en_fHealth = Max(_fHealthLast, Line());
    // (no hit: its drop no hurt sound - Sam's Tourist heals a point a second up to his 200, taken back to 100 every tick:
    // V1's impact 20 times a second - the tester, 2026-11-21: "on Tourist, the health creeping up to 100 - a sound as if
    // hurt fast and endlessly")
    feel::NoteHealth(pen);
  }
  _fHealthLast = plen->en_fHealth;
};

HitZone Zone(CEntity *penE, const FLOAT3D &vHit, const FLOAT3D &vDirection) {
  FLOATaabbox3D box;
  penE->GetBoundingBox(box);
  FLOAT3D vCrit;
  FLOAT fCrit;
  crit::Point(penE, vCrit, fCrit);
  // (the line through the hit: how near it passes the crit point)
  FLOAT3D vDir = vDirection;
  if (vDir.Length() > 0.001f) {
    vDir.SafeNormalize();
    const FLOAT3D vTo = vCrit - vHit;
    const FLOAT3D vOff = vTo - vDir * (vTo % vDir);
    if (vOff.Length() <= fCrit * 1.1f) return HZ_HEAD;
  } else if ((vHit - vCrit).Length() <= fCrit * 1.2f) {
    return HZ_HEAD;
  }
  if (vHit(2) < box.Min()(2) + box.Size()(2) * 0.35f) return HZ_LIMB;
  return HZ_BODY;
};

void Reset(void) {
  _fAntiHp = _fAntiCooldown = 0.0f;
  _fHealthLast = -1.0f;
  _bLarvaLooked = FALSE;
};

// The player's bombs (ours - the owner's list, 2026-10-21): a Kamikaze or a Bomberman killed by the player blows up
// (Sam's Headman: always, its Explode a moment on - its death an event), its blast its own; the enemies it kills are
// the player's - CHAIN REACTION (SPECIAL DELIVERY: one punched back at them - Fist.h). Each kept a second.
struct Bomb { ULONG ulID; FLOAT tmUntil; BOOL bDelivered; };
static Bomb _abomb[16];
static INDEX _iBombNext = 0;
static ULONG _ctBombKills = 0, _ctBombSpared = 0;
static BOOL _bDeliveringNow = FALSE;

static BOOL IsBomb(CEntity *pen) {
  if (pen == NULL || strcmp(pen->GetClass()->ec_pdecDLLClass->dec_strName, "Headman") != 0) return FALSE;
  CEntityProperty *pep = pen->PropertyForName("Type");
  const INDEX iType = pep != NULL ? ENTITYPROPERTY(pen, pep->ep_slOffset, INDEX) : -1;
  return iType == 2 || iType == 3;   // its Bomberman, its Kamikaze
};

static Bomb *BombOf(CEntity *pen) {
  if (pen == NULL) return NULL;
  for (INDEX i = 0; i < 16; i++) {
    if (_abomb[i].ulID == pen->en_ulID && _pTimer->CurrentTick() <= _abomb[i].tmUntil) return &_abomb[i];
  }
  return NULL;
};

static void KeepBomb(CEntity *penBomb, FLOAT fFor, BOOL bDelivered) {
  Bomb *pb = BombOf(penBomb);
  if (pb == NULL) {
    pb = &_abomb[_iBombNext];
    _iBombNext = (_iBombNext + 1) % 16;
    pb->bDelivered = FALSE;
  }
  pb->ulID = penBomb->en_ulID;
  pb->tmUntil = gametime::After(_pTimer->CurrentTick(), fFor);
  pb->bDelivered = pb->bDelivered || bDelivered;
};

void MarkDelivered(CEntity *penBomb) {
  if (penBomb != NULL) KeepBomb(penBomb, 3.0f, TRUE);
};

void Deliver(CEntity *pen, CEntity *penBomb, FLOAT fDamage) {
  _bDeliveringNow = TRUE;
  pen->InflictDirectDamage(penBomb, pen, DMT_CLOSERANGE, fDamage, penBomb->GetPlacement().pl_PositionVector, FLOAT3D(0, 1, 0));
  _bDeliveringNow = FALSE;
};

ULONG BombKills(void) { return _ctBombKills; };

class CPlayerHook : public CEntity {
public:
  void P_ReceiveDamage(CEntity *penInflictor, enum DamageType dmt, FLOAT fDamage, const FLOAT3D &vHit, const FLOAT3D &vDirection) {
    if (this == movement::Tracked() && movement::Active() && usmove::Invulnerable() && dmt != DMT_ABYSS) {
      _ctBlocked++;
      return;
    }
    // (V1 doesn't drown - ULTRAKILL has no air under water; ours walks in it now, ULTRAKILL's way: Sam's breath held out
    // took his health)
    if (this == movement::Tracked() && usmove::us_bMove && usmove::Uk() && dmt == DMT_DROWNING) {
      _ctDrowning++;
      return;
    }
    // (a shot of his own hitting him - an enemy's his explosion or his punch sent back, its launcher him now (Fist's
    // Deflect): ULTRAKILL's sent-back Projectile is friendly, and a friendly one never hurts the player (its Collided:
    // !friendly && the Player). Sam's hits its launcher once its ignore time's out, and Player.es spares a shot of his
    // own only on Easy and Tourist - an enemy's rocket sent back his way hurt him. Its blast as it was: ULTRAKILL's
    // friendly one's explosion is the player's, his own blasts hurt him.)
    if (this == movement::Tracked() && penInflictor == this && dmt == DMT_PROJECTILE) {
      _ctOwnShots++;
      return;
    }
    _ctTaken++;
    _strTaken.PrintF("%s (%u) type %d, %.1f", penInflictor != NULL ? penInflictor->GetClass()->ec_pdecDLLClass->dec_strName : "none",
      penInflictor != NULL ? penInflictor->en_ulID : 0, (int)dmt, fDamage);
    // (an enemy's blow parried by V1's punch: not landing - Fist.h; nothing from it a moment after)
    if (this == movement::Tracked() && fist::Immune(penInflictor)) return;
    // (a bomb he punched back - his now, as a parried projectile: its blast spares him)
    if (this == movement::Tracked()) {
      const Bomb *pb = BombOf(penInflictor);
      if (pb != NULL && pb->bDelivered) {
        _ctBombSpared++;
        return;
      }
    }
    if (this == movement::Tracked() && (dmt == DMT_CLOSERANGE || dmt == DMT_IMPACT) && fist::OnMeleeDamage(this, penInflictor)) {
      return;
    }
    const FLOAT fBefore = ((CLiveEntity *)this)->en_fHealth;
    // (V1 isn't pushed by a hit - ULTRAKILL's NewMovement.GetHurt never touches his velocity (D-067). Sam's DamageImpact
    // gave each hit its push along its way, a stream's adding up - a scorpion's bullets held him back: "they slow you
    // down", the owner, 2026-11-28. An explosion's push stays Sam's for now: ULTRAKILL launches V1 by an explosion its own
    // way, Sam's enemies' blasts aren't ours)
    const BOOL bNoPush = this == movement::Tracked() && movement::Active() && dmt != DMT_EXPLOSION &&
      dmt != DMT_CANNONBALL_EXPLOSION;
    const FLOAT3D vVelBefore = ((CMovableEntity *)this)->en_vCurrentTranslationAbsolute;
    // (his own hit on Tourist and Easy - his blast, his gasoline's fire, his rail's zap in the water he's in: Player.es
    // spares his blasts there - "don't harm yourself ... with rocket in easy/tourist mode" - and scales the rest by their
    // 0.25 / 0.5 of damage. ULTRAKILL's GetHurt scales none by difficulty - its Explosion's, its FireZone's, its Zap's
    // (only its HurtZones, a level's hazards, are - Sam's own here: theirs are a brush's hits, MiscDamageInflictor) -, as
    // Sam's own from Normal on (on Hard and Serious his own isn't scaled up): Normal's rule for this call. The owner,
    // 2026-11-28: a tester on Tourist riding a rocket wasn't hurt by it - "carry over the rules of hurting yourself from
    // Normal and up")
    CSessionProperties *psp = NULL;
    CSessionProperties::GameDifficulty gdWas = CSessionProperties::GD_NORMAL;
    FLOAT fStrengthWas = 1.0f;
    if (this == movement::Tracked() && movement::Active() && penInflictor == this) {
      psp = (CSessionProperties *)_pNetwork->GetSessionProperties();
      if (psp != NULL && psp->sp_gdGameDifficulty <= CSessionProperties::GD_EASY) {
        gdWas = psp->sp_gdGameDifficulty;
        fStrengthWas = psp->sp_fDamageStrength;
        psp->sp_gdGameDifficulty = CSessionProperties::GD_NORMAL;
        psp->sp_fDamageStrength = 1.0f;
        _ctOwnNormal++;
      } else {
        psp = NULL;
      }
    }
    (this->*_pReceiveDamage)(penInflictor, dmt, fDamage, vHit, vDirection);
    if (psp != NULL) {
      psp->sp_gdGameDifficulty = gdWas;
      psp->sp_fDamageStrength = fStrengthWas;
    }
    if (bNoPush && ((CMovableEntity *)this)->en_vCurrentTranslationAbsolute != vVelBefore) {
      ((CMovableEntity *)this)->en_vCurrentTranslationAbsolute = vVelBefore;
      _ctPushesUndone++;
    }
    if (this == movement::Tracked()) {
      const FLOAT fAfter = ((CLiveEntity *)this)->en_fHealth;
      // (his own blast and his gasoline's fire: ULTRAKILL's GetHurt with no style to lose - its Explosion's
      // scoreLossMultiplier enemy ? 1 : 0, its FireZone's 0 for napalm (its hard part 0 too) - and its hard damage only
      // for a hit that costs style (scoreLossMultiplier != 0): a rocket jump costs neither. His rail's zap: 1 - both, as
      // any hit's (and the rest of its hard part, Rail.cpp))
      const BOOL bOwnFree = penInflictor == this && (dmt == DMT_EXPLOSION || dmt == DMT_CANNONBALL_EXPLOSION ||
        dmt == DMT_BURNING);
      if (bOwnFree) {
        if (fBefore - fAfter > 0.0f) _ctOwnFree++;
      } else {
        Hurt(fBefore - fAfter, fAfter);
        if (fBefore - fAfter > 0.0f) style::OnPlayerHurt();
      }
      _fHealthLast = fAfter;
    }
  };
};

// A hit on an enemy, Sam's part of it by pSam - his CEnemyBase::ReceiveDamage, or one of its own that never calls it (the
// Exotech Larva's): the twin's x and the holds first, all ours of it after.
static void OnEnemyHit(CEntity *pen, CReceiveDamage pSam, CEntity *penInflictor, enum DamageType dmt, FLOAT fDamage,
  const FLOAT3D &vHit, const FLOAT3D &vDirection) {
  // (a spawner's template: Sam's own - nothing - and none of ours: our knockback after it pushed it through the walls
  // into the arenas, the owner's "ghosts" - UsEnemy)
  if (!UsEnemy(pen)) {
    (pen->*pSam)(penInflictor, dmt, fDamage, vHit, vDirection);
    return;
  }
  // (Sam's damage of what it meets fast, flying from our knockback: none - Knockback.h)
  if (dmt == DMT_IMPACT && penInflictor != movement::Tracked() && knockback::SpareImpact(pen, fDamage)) return;
  const BOOL bAlive = (pen->GetFlags() & ENF_ALIVE) != 0;
  const FLOAT fHealthBefore = ((CLiveEntity *)pen)->en_fHealth;
  const FLOAT3D vVelBefore = (pen->GetPhysicsFlags() & EPF_MOVABLE) ?
    ((CMovableEntity *)pen)->en_vCurrentTranslationAbsolute : FLOAT3D(0, 0, 0);
  // (a boss of Sam's with an ULTRAKILL twin: the player's hits x his health's points over the twin's - Bosses.h; what
  // else hurts him as it did)
  FLOAT fDealt = penInflictor != NULL && penInflictor == movement::Tracked() ? fDamage * bosses::Mul(pen) : fDamage;
  // (one burning - our gasoline's fire on it: the player's hits x1.5 but fire and explosions - EnemyIdentifier.
  // DeliverDamage's getFireDamageMultiplier with burners)
  // (the electricity's hits dealt as explosions are ordinary hitters there - x1.5 too)
  if (penInflictor != NULL && penInflictor == movement::Tracked() && dmt != DMT_BURNING &&
    (dmt != DMT_EXPLOSION || blood::ElectricNow()) && gasoline::IsBurning(pen)) {
    fDealt *= 1.5f;
  }
  // (the Larva's "heavy bullets" - over 100, a sniper's - take 0.66 of it: judged by the shot as it was, not by the
  // twin's x of it - a revolver's 20 is no sniper's 300)
  if (pSam == _pLarvaReceiveDamage && dmt == DMT_BULLET && fDamage <= 100.0f && fDealt > 100.0f) fDealt /= 0.66f;
  // (Sam's Air Elemental growing: a hit past the line its growth holds taken back, as its own guard has it - the hit as
  // it was really taken, x the twin's - Bosses.h)
  const FLOAT fHold = bosses::GrowHold(pen);
  // (a showcase's dummy: none of Sam's part - its health kept, it doesn't wake to the hit)
  if (us_iTestDummy == 0 || pen->en_ulID != (ULONG)us_iTestDummy) {
    (pen->*pSam)(penInflictor, dmt, fDealt, vHit, vDirection);
  }
  if (fHold >= 0.0f && ((CLiveEntity *)pen)->en_fHealth < fHold) bosses::HoldBack(pen, fHealthBefore);
  // (ULTRAKILL's knockback in place of Sam's push: a hit of the player's that names its force - Knockback.h)
  FLOAT fKnock = -1.0f;
  if (bAlive && penInflictor != NULL && penInflictor == movement::Tracked()) {
    // (a parried shot of Sam's - his own Projectile, its launcher the player now - on the scorpions or the blue Biomech:
    // no push of it at all, Sam's undone - fist::ParryUnmoved, the owner's)
    if (dmt == DMT_PROJECTILE && fist::ParryUnmoved(pen) && fist::SentNear(vHit, 4.0f)) {
      knockback::Next kb(0.0f);
      fKnock = knockback::OnHit(pen, vVelBefore, vDirection);
    } else if (dmt == DMT_PROJECTILE && fist::SentNear(vHit, 4.0f)) {
      // (a parried shot's own hit: 10 u/s along its flight - Projectile.Collided's friendly DeliverDamage, force 10000;
      // ours pushed by Sam's damage)
      knockback::Next kb(10000.0f);
      fKnock = knockback::OnHit(pen, vVelBefore, vDirection);
    } else {
      fKnock = knockback::OnHit(pen, vVelBefore, vDirection);
    }
  }
  const BOOL bDeadNow = !(pen->GetFlags() & ENF_ALIVE) || ((CLiveEntity *)pen)->en_fHealth <= 0.0f;
  // (the level's run: an enemy dead - anything's kill; its death event the engine's own, not to be listened to)
  if (bAlive && bDeadNow) levelstats::OnEnemyDeath(pen);
  // (dead with his aftershock coming: another 0.1 s on - EnemyIdentifier.Death's, whatever killed him)
  if (bAlive && bDeadNow) nailgun::OnEnemyDeath(pen);
  // (a bomb of the player's: killed by him - kept; one's blast killing another - his)
  if (bAlive && bDeadNow && penInflictor != NULL && penInflictor == movement::Tracked() && IsBomb(pen)) {
    KeepBomb(pen, 1.0f, _bDeliveringNow);
  }
  if (bAlive && bDeadNow && penInflictor != NULL && penInflictor != pen && penInflictor != movement::Tracked()) {
    const Bomb *pb = BombOf(penInflictor);
    if (pb != NULL) {
      _ctBombKills++;
      style::OnBombKill(pen, pb->bDelivered);
    }
  }
  // (Sam's fire on one gasolined: ours burns it - ULTRAKILL's Flammable)
  if (bAlive && dmt == DMT_BURNING && penInflictor != NULL && penInflictor == movement::Tracked()) gasoline::OnEnemyBurnt(pen);
  // (a hit by the player: its blood)
  if (bAlive && penInflictor != NULL && penInflictor == movement::Tracked() && fDamage > 0.0f) {
    _ctEnemyHits++;
    const BOOL bKilled = !(pen->GetFlags() & ENF_ALIVE) || ((CLiveEntity *)pen)->en_fHealth <= 0.0f;
    const HitZone hz = Zone(pen, vHit, vDirection);
    blood::OnEnemyHurt(pen, dmt, fDamage, vHit, hz, bKilled);
    style::OnEnemyHurt(pen, dmt, hz, bKilled);
    dmgdebug::OnHit(pen, fDealt, fHealthBefore, ((CLiveEntity *)pen)->en_fHealth, bKilled);
    hitlog::Reached(pen, dmt, fDealt, fHealthBefore, ((CLiveEntity *)pen)->en_fHealth, bKilled, hz, fKnock, vHit);
  }
};

class CEnemyHook : public CEntity {
public:
  void P_EnemyReceiveDamage(CEntity *penInflictor, enum DamageType dmt, FLOAT fDamage, const FLOAT3D &vHit,
    const FLOAT3D &vDirection) {
    OnEnemyHit(this, _pEnemyReceiveDamage, penInflictor, dmt, fDamage, vHit, vDirection);
  };
};

// --- Sam's Exotech Larva takes its hits in a ReceiveDamage of its own (ExotechLarva.es: its own spray, its health taken
// straight - "we don't want an event posted each time we're damaged"), never his CEnemyBase's: none of ours reached it -
// its twin's x (7.5: the Tower of Babylon's 15000 over Gabriel's 100 points), its blood, style, the journal; and its health
// back at 400 a second at its charger outran our raw hits. Its function isn't among the library's exports: its address
// is in the vtable of a live one, at the slot the player's exported CPlayer::ReceiveDamage holds in his - patched there
// once, the first world with one in it (the vtable's function is the class's, every Larva's).
class CLarvaHook : public CEntity {
public:
  void P_LarvaReceiveDamage(CEntity *penInflictor, enum DamageType dmt, FLOAT fDamage, const FLOAT3D &vHit,
    const FLOAT3D &vDirection) {
    OnEnemyHit(this, _pLarvaReceiveDamage, penInflictor, dmt, fDamage, vHit, vDirection);
  };
};

void HookLarva(void) {
  if (_bLarvaHooked || _bLarvaFailed || _bLarvaLooked) return;
  CEntity *penPlayer = player::Local();
  if (penPlayer == NULL) return;
  _bLarvaLooked = TRUE;
  CEntity *penLarva = NULL;
  FOREACHINDYNAMICCONTAINER(penPlayer->GetWorld()->wo_cenEntities, CEntity, iten) {
    if (!(iten->GetFlags() & ENF_DELETED) && IsOfClass(iten, "ExotechLarva")) {
      penLarva = iten;
      break;
    }
  }
  if (penLarva == NULL) return;
  // (the slot: the export's address - patched in place, still its own - among the player's vtable's)
  StructPtr ptr(ClassicsCore_GetEntitiesSymbol(game::SYM_RECEIVE_DAMAGE));
  void **apvPlayer = *(void ***)penPlayer;
  for (INDEX i = 0; i < 256 && _iDamageSlot < 0 && ptr.iAddress != NULL; i++) {
    if ((size_t)apvPlayer[i] == ptr.iAddress) _iDamageSlot = i;
  }
  if (_iDamageSlot < 0) {
    _bLarvaFailed = TRUE;
    CPrintF(SB_TAG " (the Exotech Larva's ReceiveDamage: no slot of it in the player's vtable - its hits as Sam's)\n");
    return;
  }
  StructPtr ptrL((size_t)(*(void ***)penLarva)[_iDamageSlot]);
  _pLarvaReceiveDamage = ptrL(CReceiveDamage());
  HFuncPatch hPatch = CreatePatch(_pLarvaReceiveDamage, &CLarvaHook::P_LarvaReceiveDamage,
    "UltraSam: CExotechLarva::ReceiveDamage()");
  _bLarvaHooked = hPatch != NULL && hPatch->IsPatched();
  _bLarvaFailed = !_bLarvaHooked;
  US_LOG_PROBLEM(!_bLarvaHooked, SB_TAG " the Exotech Larva's ReceiveDamage (its vtable's slot %d, %08X): %s\n",
    _iDamageSlot, ptrL.iAddress, _bLarvaHooked ? "patched" : "NOT patched - its hits as Sam's");
};

BOOL Init(void) {
  StructPtr ptr(ClassicsCore_GetEntitiesSymbol(game::SYM_RECEIVE_DAMAGE));
  if (ptr.iAddress == NULL) {
    CPrintF(SB_TAG " (CPlayer::ReceiveDamage isn't in the Entities library: no dash invulnerability)\n");
    return FALSE;
  }
  _pReceiveDamage = ptr(CReceiveDamage());
  HFuncPatch hPatch = CreatePatch(_pReceiveDamage, &CPlayerHook::P_ReceiveDamage, "UltraSam: CPlayer::ReceiveDamage()");
  _bHooked = hPatch != NULL && hPatch->IsPatched();
  // the enemies' (their blood)
  StructPtr ptrE(ClassicsCore_GetEntitiesSymbol(game::SYM_ENEMY_RECEIVE_DAMAGE));
  if (ptrE.iAddress == NULL) {
    CPrintF(SB_TAG " (CEnemyBase::ReceiveDamage isn't in the Entities library: no healing by blood)\n");
  } else {
    _pEnemyReceiveDamage = ptrE(CReceiveDamage());
    HFuncPatch hPatchE = CreatePatch(_pEnemyReceiveDamage, &CEnemyHook::P_EnemyReceiveDamage,
      "UltraSam: CEnemyBase::ReceiveDamage()");
    _bEnemyHooked = hPatchE != NULL && hPatchE->IsPatched();
  }
  // (the kick)
  StructPtr ptrK(ClassicsCore_GetEntitiesSymbol(game::SYM_KICK_ENTITY));
  if (ptrK.iAddress == NULL) {
    CPrintF(SB_TAG " (KickEntity isn't in the Entities library: a parried ram still pushes)\n");
  } else {
    _pKickEntity = ptrK(CKickEntity());
    HFuncPatch hPatchK = CreatePatch(_pKickEntity, &P_KickEntity, "UltraSam: KickEntity()");
    _bKickHooked = hPatchK != NULL && hPatchK->IsPatched();
  }
  return _bHooked;
};

CTString Status(void) {
  CTString str;
  str.PrintF("damage %s; %u hits blocked by a dash, %u taken, %u drownings ignored, %u shots of his own spared, %u of "
    "his own hits by Normal's rule, %u of his own blasts and fire's free of style and hard damage; hard damage %s: %.1f, "
    "cooldown %.2f s (difficulty %d); enemies' %s, %u hits by the "
    "player", _bHooked ? "patched" : "Sam's (unpatched)", _ctBlocked, _ctTaken, _ctDrowning, _ctOwnShots,
    _ctOwnNormal, _ctOwnFree, us_bHardDamage ? "on" : "off", _fAntiHp,
    _fAntiCooldown, Difficulty(), _bEnemyHooked ? "patched" : "unpatched", _ctEnemyHits);
  str += CTString(0, "; kicks %s, %u on the player stopped by a parry; %u hits' pushes taken back; last taken: %s",
    _bKickHooked ? "patched" : "unpatched", _ctKicksOff, _ctPushesUndone, _strTaken.str_String);
  str += CTString(0, "; the Exotech Larva's %s", _bLarvaHooked ? "patched" : _bLarvaFailed ? "NOT patched (failed)" :
    "not met yet");
  return str;
};

void TestDamage(CEntity *pen, const char *strArgs) {
  FLOAT fDamage = 0;
  if (pen == NULL || sscanf(strArgs, "%f", &fDamage) < 1) return;
  // someone else to do it: the world's first brush
  CEntity *penFrom = NULL;
  FOREACHINDYNAMICCONTAINER(IWorld::GetWorld()->wo_cenEntities, CEntity, iten) {
    if (iten->GetRenderType() == CEntity::RT_BRUSH) {
      penFrom = &*iten;
      break;
    }
  }
  if (penFrom == NULL) return;
  CLiveEntity *plen = (CLiveEntity *)pen;
  const FLOAT fBefore = plen->en_fHealth;
  const BOOL bDashing = usmove::Invulnerable();
  penFrom->InflictDirectDamage(pen, penFrom, DMT_BULLET, fDamage, pen->GetPlacement().pl_PositionVector, FLOAT3D(0, 0, -1));
  US_LOG(SB_TAG " test damage %.1f: health %.2f -> %.2f, dashing %d\n", fDamage, fBefore, plen->en_fHealth, bDashing);
};

}; // namespace

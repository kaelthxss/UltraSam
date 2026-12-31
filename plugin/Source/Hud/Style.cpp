/* UltraSam - ULTRAKILL's style meter. See Style.h. */
#include "StdH.h"
#include "GameTime.h"
#include "Style.h"
#include "Damage.h"
#include "UsMove.h"
#include "UsWeapons.h"
#include "Gasoline.h"
#include "Fist.h"
#include "Player.h"
#include "Enemies.h"
#include "DualWield.h"
#include "Bosses.h"
#include "SBridge.h"
#include <vector>
#include <deque>

namespace style {

INDEX us_bStyle = TRUE;
INDEX us_bWelcomeParty = TRUE;

// its StyleHUD's ranks: the meter, the drain
struct RankData { INDEX iMax; FLOAT fDrain; };
static const RankData RANKS[8] = { { 200, 1.0f }, { 300, 1.25f }, { 400, 1.5f }, { 500, 2.0f }, { 700, 3.0f },
  { 850, 4.0f }, { 1000, 6.0f }, { 1500, 8.0f } };
// (its top rank - ULTRAKILL's own, the 8th, gave way to SSS: the ranks Devil May Cry 4's words, the owner 2026-10-21)
static const INDEX ULTRAKILL = 6;

// its freshness states: from, the points' factor, the text, the slider's colour
struct Fresh { FLOAT fMin; FLOAT fMul; const char *str; COLOR col; };
static const Fresh FRESH[4] = { { 0.0f, 0.0f, "DULL: 0.00x", 0x1F1212FF }, { 1.0f, 0.5f, "STALE: 0.50x", 0x4D3D3DFF },
  { 5.0f, 1.0f, "USED: 1.00x", 0xFF0000FF }, { 7.5f, 1.5f, "FRESH: 1.50x", 0xFFBA00FF } };
static const FLOAT FRESH_DECAY = 0.7f, FRESH_REGEN = 0.5f, FRESH_REGEN_SEC = 0.1f;
// its floor by how many guns he has (UpdateMinFreshnessCache): one - always FRESH; two - just over USED's start; three or
// four - over STALE's; more - over DULL's (the audit, 2026-10-20: ours stayed at two guns' floor with nine of them)
static FLOAT FreshFloor(void) {
  const INDEX ct = weapons::Owned(player::Local());
  return ct <= 1 ? 10.0f : ct == 2 ? 5.0001f : ct <= 4 ? 1.0001f : 0.0001f;
};
static const INDEX FRESH_GUNS = 22;   // by our gun (weapons::InHand: 1..21)

// its points' names (idNameDict) and colours; the freshness factors of some (freshnessDecayMultiplierDict)
struct Name { const char *strId; const char *strName; COLOR col; FLOAT fDecay; };
static const Name NAMES[] = {
  { "kill", "KILL", 0xFFFFFFFF, 0.3f }, { "doublekill", "DOUBLE KILL", 0xFFA500FF, 0.1f },
  { "triplekill", "TRIPLE KILL", 0xFFA500FF, 0.1f }, { "multikill", "MULTIKILL", 0xFFA500FF, 0.1f },
  { "headshot", "HEADSHOT", 0xFFFFFFFF, -1.0f }, { "limbhit", "LIMB HIT", 0xFFFFFFFF, -1.0f },
  { "criticalpunch", "CRITICAL PUNCH", 0xFFFFFFFF, -1.0f }, { "ricoshot", "RICOSHOT", 0x00FFFFFF, -1.0f },
  { "parry", "PARRY", 0x00FF00FF, -1.0f }, { "exploded", "EXPLODED", 0xFFFFFFFF, 1.25f },
  { "explosionhit", "", 0xFFFFFFFF, 0.75f },
  { "shotgunhit", "", 0xFFFFFFFF, 0.15f }, { "overkill", "OVERKILL", 0xFFFFFFFF, -1.0f },
  { "projectileboost", "PROJECTILE BOOST", 0x00FF00FF, 0.0f },
  { "headshotcombo", "HEADSHOT COMBO", 0x00FFFFFF, -1.0f }, { "quickdraw", "QUICKDRAW", 0x00FFFFFF, 0.0f },
  { "fistfullofdollar", "FISTFUL OF DOLLAR", 0x00FFFFFF, -1.0f }, { "arsenal", "ARSENAL", 0x00FFFFFF, 0.0f },
  { "groundslam", "GROUND SLAM", 0xFFFFFFFF, -1.0f },
  { "airshot", "AIRSHOT", 0x00FFFFFF, -1.0f }, { "airslam", "AIR SLAM", 0x00FFFFFF, -1.0f },
  { "fireworks", "FIREWORKS", 0x00FFFFFF, -1.0f }, { "fireworksweak", "JUGGLE", 0x00FFFFFF, -1.0f },
  { "cannonballed", "CANNONBALLED", 0xFFFFFFFF, -1.0f }, { "cannonboost", "CANNONBOOST", 0x00FF00FF, -1.0f },
  { "cannonballedfrombounce", "DUNKED", 0x00FF00FF, -1.0f },
  // (ours, past ULTRAKILL - the owner's, 2026-10-21: the blue Biomech's laser chain - each one after the first, and its
  // whole barrage of 8)
  { "returntosender", "RETURN TO SENDER", 0x00FF00FF, -1.0f }, { "lasershow", "LASER SHOW", 0x00FFFFFF, -1.0f },
  // (ours - the owner's list, 2026-10-21: an enemy killed in his first second - as Sam's waves teleport in)
  { "welcomeparty", "WELCOME PARTY", 0x00FFFFFF, -1.0f },
  // (ours: an enemy killed by the blast of a Kamikaze or a Bomberman the player killed - or punched back at them)
  { "chainreaction", "CHAIN REACTION", 0x00FFFFFF, -1.0f }, { "specialdelivery", "SPECIAL DELIVERY", 0x00FF00FF, -1.0f },
  // (ours: a charging Werebull dodged by a dash - the bullfight)
  { "ole", "OLE!", 0x00FFFFFF, -1.0f },
  // (ours: the zapper's zap run through the water to another enemy in it)
  { "conductor", "CONDUCTOR", 0x00FFFFFF, -1.0f },
  // (ours: an enemy's rocket ridden)
  { "hitchhiker", "HITCHHIKER", 0x00FFFFFF, -1.0f },
  // (ours: an enemy's rocket ridden back into its sender - the owner's, 2026-10-21; his pick of the names)
  { "firstclass", "FIRST CLASS DELIVERY", 0x00FF00FF, -1.0f },
  // (a magnet's nailbomb - its StyleHUD's ultrakill.nailbombed / nailbombedalive)
  { "nailbombed", "NAILBOMBED", 0x00FFFFFF, -1.0f }, { "nailbombedalive", "", 0xFFFFFFFF, -1.0f },
  // (the nailgun's and the Jackhammer's - ULTRAKILL's StyleHUD)
  { "nailhit", "", 0xFFFFFFFF, 0.1f }, { "zapperhit", "", 0xFFFFFFFF, -1.0f }, { "hammerhit", "", 0xFFFFFFFF, 3.0f },
  { "hammerhitheavy", "BLASTING AWAY", 0xFFFFFFFF, 6.0f }, { "hammerhitred", "FULL IMPACT", 0xFFFFFFFF, 8.0f },
  { "hammerhityellow", "HEAVY HITTER", 0xFFFFFFFF, 5.0f }, { "hammerhitgreen", "BLUNT FORCE", 0xFFFFFFFF, 3.0f },
  // (the Screwdriver's drill - its StyleCalculator's "drill", "drillpunch": SCREWED its own word)
  { "drillhit", "", 0xFFFFFFFF, 0.025f }, { "screwed", "SCREWED", 0xFFFFFFFF, -1.0f },
  { "drillpunch", "CORKSCREW BLOW", 0x00FF00FF, 1.0f }, { "drillpunchkill", "GIGA DRILL BREAK", 0x00FF00FF, 1.0f },
  // (its big ones' - "spider": its statues, spiders and big machines; Sam's - Big())
  { "bigkill", "BIG KILL", 0xFFFFFFFF, -1.0f }, { "bigheadshot", "BIG HEADSHOT", 0xFFFFFFFF, -1.0f },
  { "bigfistkill", "BIG FISTKILL", 0xFFFFFFFF, -1.0f }, { "disrespect", "DISRESPECT", 0xFFFFFFFF, -1.0f },
  // (its fire's: "fire" - FRIED a kill, a burn unnamed and never stale)
  { "fried", "FRIED", 0xFFFFFFFF, -1.0f }, { "firehit", "", 0xFFFFFFFF, 0.0f },
  // (Sawed-On's saw - its own words for them, not ids: "chainsawprojectile", "chainsawbounce", "chainsaw zone")
  { "unchainedsaw", "UNCHAINEDSAW", 0xFFFFFFFF, -1.0f }, { "renono", "RE-NO-NO", 0xFFFFFFFF, -1.0f },
  { "groovy", "GROOVY", 0xFFFFFFFF, -1.0f },
  // (a burning one killed by anything but its fire - its Enemy's finishedoff)
  { "finishedoff", "FINISHED OFF", 0x00FFFFFF, -1.0f },
  // (an enemy's shot he parried into one: its "projectile" and "ffexplosion")
  { "friendlyfire", "FRIENDLY FIRE", 0x00FF00FF, -1.0f },
};

// a hit by a shot he parried (one of them flying or bursting about its box)
static BOOL FriendlyFire(CEntity *penE) {
  FLOATaabbox3D box;
  penE->GetBoundingBox(box);
  return fist::SentNear(box.Center(), box.Size().Length() * 0.5f + 4.0f);
};

// ULTRAKILL's big enemies for the style ("spider": its statues - Cerberus, the Hideous Mass -, its Malicious Face, its
// machines marked bigKill): Sam's by D-039's table (Enemies.h)
static BOOL Big(CEntity *penE) {
  return penE != NULL && enemies::WeightOf(penE) == enemies::W_BIG;
};

// In the air as its Enemy's style asks (its GroundCheck off the ground; not a flier - its eid.flying): standing on
// nothing, not one of Sam's fliers or swimmers
static BOOL Airborne(CEntity *penE) {
  if (penE == NULL || !(penE->GetPhysicsFlags() & EPF_MOVABLE)) return FALSE;
  if (IsDerivedFromClass(penE, "Enemy Fly") || IsDerivedFromClass(penE, "Enemy Dive")) return FALSE;
  return ((CMovableEntity *)penE)->en_penReference == NULL;
};

BOOL IsAirborne(CEntity *penE) { return Airborne(penE); };

static INDEX _iRank = 0;
static FLOAT _fMeter = 0.0f;
static BOOL _bCombo = FALSE;
static INDEX _iMaxRank = 0;
static ULONG _ulTotal = 0;
static FLOAT _fRankScale = 0.0f, _fRankShake = 0.0f;
static FLOAT _fAir = 1.0f;                   // its StyleCalculator's airTime
static FLOAT _fMultiTimer = 0.0f;            // its multikillTimer (5, down 10 a second)
static INDEX _ctMulti = 0;
static FLOAT _afFresh[FRESH_GUNS] = { 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10,
  10 };   // by gun (weapons::InHand's)
static FLOAT _tmFreshReset = -1.0f;          // the combo over: all fresh again 10 s on
struct Item { CTString str; COLOR col; FLOAT tmShown; };
static std::deque<Item> _aqWaiting;          // its hudItemsQueue
static std::vector<Item> _aFeed;             // shown, the newest first
static FLOAT _tmNextItem = 0.0f;
static CTString _strLast = "none";
static INDEX _ctHeadshots = 0;             // its GunControl's headshots in a row
static FLOAT _tmHeadshotsEnd = -1.0f;      // and their headShotComboTime (3 s)
static INDEX _iHitter = 0;                 // SetHitter's
struct Hits { ULONG ulID; ULONG ubWeapons; };   // an enemy's hitterWeapons (bits: 1 the Piercer, 2 the Marksman, 3 a coin)
static std::vector<Hits> _ahits;
static FLOAT _tmLastStep = -1.0f;
// WELCOME PARTY (ours): an enemy killed within a second of his coming into the world. Every entity made takes the
// world's next number (its wo_ulNextEntityID), so that number a second ago tells the newcomers - no looking through
// the world's entities: the last second's numbers, a tick each
static const INDEX ARRIVAL_TICKS = 20;   // 1 s of Sam's 20 ticks a second
static ULONG _aulNextID[ARRIVAL_TICKS];
static INDEX _iNextID = 0, _ctNextID = 0;
static ULONG _ctWelcomes = 0;
static const FLOAT WELCOME_POINTS = 50.0f;

static FLOAT Now(void) { return _pTimer->CurrentTick(); };

// (he came into the world in the last second: his number at or past the world's next one a second ago)
static BOOL Newcomer(CEntity *penE) {
  if (!us_bWelcomeParty || _ctNextID < ARRIVAL_TICKS) return FALSE;
  return penE->en_ulID >= _aulNextID[_iNextID];
};

// OLE! (ours - the owner's list, 2026-10-21: the bullfight): a Werebull (or any of Sam's that run into the player -
// Enemy Run Into) charging at him, within 5 m, while he dashes or a moment after - his dodge at the last moment (the
// dash's invulnerability: it can't land). Looked for only then; each bull once in 2 s
static const FLOAT OLE_NEAR = 5.0f, OLE_AFTER = 0.3f, OLE_POINTS = 80.0f;
static FLOAT _tmDashEnd = -100.0f;
struct Bull { ULONG ulID; FLOAT tm; };
static std::vector<Bull> _abull;
static ULONG _ctOles = 0;

static void Bullfight(CEntity *pen) {
  const FLOAT tmNow = Now();
  if (usmove::Dashing()) _tmDashEnd = tmNow;
  if (gametime::Since(tmNow, _tmDashEnd) > OLE_AFTER || pen == NULL) return;
  const FLOAT3D vMe = pen->GetPlacement().pl_PositionVector;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!(penE->GetFlags() & ENF_ALIVE) || !(penE->GetPhysicsFlags() & EPF_MOVABLE) ||
      !IsDerivedFromClass(penE, "Enemy Run Into")) continue;
    const FLOAT3D vRun = ((CMovableEntity *)penE)->en_vCurrentTranslationAbsolute;
    const FLOAT3D vTo = vMe - penE->GetPlacement().pl_PositionVector;
    if (vTo.Length() > OLE_NEAR || (vRun % FLOAT3D(vTo).SafeNormalize()) < 5.0f) continue;
    BOOL bLately = FALSE;
    for (size_t i = 0; i < _abull.size(); i++) bLately |= _abull[i].ulID == penE->en_ulID && gametime::Since(tmNow, _abull[i].tm) < 2.0f;
    if (bLately) continue;
    if (_abull.size() >= 16) _abull.erase(_abull.begin());
    Bull b = { penE->en_ulID, tmNow };
    _abull.push_back(b);
    AddPoints((INDEX)OLE_POINTS, "ole", 0);
    _ctOles++;
  }
};

static const Name *NameOf(const char *strId) {
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(NAMES); i++) if (strcmp(NAMES[i].strId, strId) == 0) return &NAMES[i];
  return NULL;
};

static INDEX FreshState(INDEX iGun) {
  INDEX iState = 0;
  for (INDEX i = 0; i < 4; i++) if (_afFresh[iGun] >= FRESH[i].fMin) iState = i;
  return iState;
};

static void SetFresh(INDEX iGun, FLOAT f) { _afFresh[iGun] = Clamp(f, FreshFloor(), 10.0f); };
static void AllFresh(void) { for (INDEX g = 0; g < FRESH_GUNS; g++) _afFresh[g] = 10.0f; };
// The arsenal changed - a new gun picked up, a variant equipped or unequipped in the shop, a slot's order changed: every
// gun fresh again (GunControl.UpdateWeaponList -> StyleHUD.ResetFreshness; called by WeaponPickUp for a gun he hadn't
// and GunSetter.ResetWeapons - the shop's VariationInfo and WeaponOrderController; the audit, 2026-12-01)
static const INDEX ARSENAL_N = 10;
static INDEX _aiArsenal[ARSENAL_N];
static BOOL _bArsenalKnown = FALSE;
static ULONG _ctArsenalResets = 0;
static void CheckArsenal(void) {
  const INDEX ai[ARSENAL_N] = { weapons::Owned(player::Local()), weapons::us_iRevolverAlt, weapons::us_iShotgunAlt,
    weapons::us_iNailgunAlt, weapons::us_iRevolverOrder, weapons::us_iShotgunOrder, weapons::us_iNailgunOrder,
    weapons::us_iRailOrder, weapons::us_iRocketsOrder, weapons::us_iGunsOff };
  BOOL bSame = _bArsenalKnown;
  for (INDEX i = 0; i < ARSENAL_N && bSame; i++) bSame = ai[i] == _aiArsenal[i];
  if (bSame) return;
  if (_bArsenalKnown) {
    AllFresh();
    _ctArsenalResets++;
  }
  for (INDEX i = 0; i < ARSENAL_N; i++) _aiArsenal[i] = ai[i];
  _bArsenalKnown = TRUE;
};
// A gun's slot (weapons::InHand's number): the revolvers 1, the shotguns and their hammers 2, the nailguns and their
// sawblade launchers 3, the railcannons 4, the rocket launcher's three (D-033) 5 - GunControl.slotDict's
static INDEX FreshSlot(INDEX iGun) {
  switch (iGun) {
    case 1: case 2: case 7: return 1;
    case 4: case 8: case 9: case 13: case 14: case 15: return 2;
    case 10: case 11: case 12: case 16: case 17: case 18: return 3;
    case 19: case 20: case 21: return 4;
    case 3: case 5: case 6: return 5;
  }
  return 0;
};
// Every change of freshness while Dual Wield's copies are out, divided by them and one (its dualWieldScale 1 - StyleHUD's
// AddFreshness and DecayFreshness)
static FLOAT FreshDual(void) { return 1.0f / (FLOAT)(dualwield::Copies() + 1); };
// The enemy hurt now a boss: its points x1.5 and its freshness's decay x1.5 (StyleHUD.AddPoints' eid.isBoss -
// bossStyleGainMultiplier, bossFreshnessDecayMultiplier; ours - a boss with its ULTRAKILL twin, D-047)
static BOOL _bBossNow = FALSE;
struct BossNow {
  BossNow(CEntity *pen) { _bBossNow = pen != NULL && bosses::Twin(pen) > 0.0f; };
  ~BossNow(void) { _bBossNow = FALSE; };
};

INDEX Rank(void) { return _iRank; };
INDEX TopRank(void) { return ULTRAKILL; };
FLOAT Meter(void) { return _fMeter; };
ULONG Total(void) { return _ulTotal; };

static void ComboStart(void) {
  _tmFreshReset = -1.0f;
  _fMeter = Max(_fMeter, (FLOAT)(RANKS[_iRank].iMax / 4));
  _bCombo = TRUE;
};

static void ComboOver(void) {
  _fMeter = 0.0f;
  _iRank = 0;
  _tmFreshReset = Now() + 10.0f;
  _bCombo = FALSE;
};

static void AscendRank(void) {
  while (_fMeter >= (FLOAT)RANKS[_iRank].iMax) {
    _fMeter -= RANKS[_iRank].iMax;
    _iRank++;
    // (its break a rank below its top; a jump past it in one go read past its ranks - ours stops at the top)
    if (_iRank + 1 == ULTRAKILL || _iRank >= ULTRAKILL) break;
  }
  _fMeter = Max(_fMeter, (FLOAT)(RANKS[_iRank].iMax / 4));
  _iMaxRank = Max(_iMaxRank, _iRank);
};

static void DescendRank(void) {
  if (!_bCombo) return;
  if (_iRank > 0) {
    _iRank--;
    _fMeter = (FLOAT)(RANKS[_iRank].iMax - RANKS[_iRank].iMax / 4);
  } else {
    ComboOver();
  }
};

void AddPoints(INDEX iPoints, const char *strId, INDEX iGun, INDEX ctCount, const char *strPrefix) {
  if (!us_bStyle) return;
  const Name *pn = NameOf(strId);
  if (iPoints > 0) {
    FLOAT f = (FLOAT)iPoints;
    if (iGun >= 1 && iGun < FRESH_GUNS) {
      f *= FRESH[FreshState(iGun)].fMul;
      // (its DecayFreshness: this gun less fresh by the move's factor; every gun in another slot fresher by 0.5 - by the
      // move's factor too when it has one above 0)
      FLOAT fDecay = FRESH_DECAY * FreshDual();
      if (pn != NULL && pn->fDecay >= 0.0f) fDecay *= pn->fDecay;
      if (_bBossNow) fDecay *= 1.5f;
      SetFresh(iGun, _afFresh[iGun] - fDecay);
      const INDEX iSlot = FreshSlot(iGun);
      const FLOAT fRegen = FRESH_REGEN * (pn != NULL && pn->fDecay > 0.0f ? pn->fDecay : 1.0f) * FreshDual();
      for (INDEX g = 1; g < FRESH_GUNS; g++) {
        if (g != iGun && FreshSlot(g) != iSlot) SetFresh(g, _afFresh[g] + fRegen);
      }
    }
    if (_bBossNow) f *= 1.5f;
    _ulTotal += (ULONG)(f + 0.5f);
    _fMeter += f;
    _fRankScale = 0.2f;
  }
  if (pn != NULL && pn->strName[0] != 0) {
    Item it;
    it.str = CTString("+ ") + strPrefix + pn->strName;
    if (ctCount >= 0) it.str += CTString(0, " x%d", ctCount);
    it.col = pn->col;
    it.tmShown = -1.0f;
    _aqWaiting.push_back(it);
  }
  if (_fMeter >= (FLOAT)RANKS[_iRank].iMax && _iRank < ULTRAKILL) {
    AscendRank();
  } else if (_fMeter > (FLOAT)RANKS[_iRank].iMax) {
    _fMeter = (FLOAT)RANKS[_iRank].iMax;
  }
  _strLast.PrintF("%s%s %d -> rank %d, meter %.1f", strPrefix, strId[0] != 0 ? strId : "hit", iPoints, _iRank, _fMeter);
};

// its StyleCalculator.AddPoints: times the air's multiplier
static void HitPoints(INDEX iPoints, const char *strId, INDEX iGun) {
  const INDEX iMore = (INDEX)floorf(iPoints * _fAir - iPoints + 0.5f);
  AddPoints(iPoints + iMore, strId, iGun);
};

static void AddToMultiKill(INDEX iGun) {
  _ctMulti++;
  _fMultiTimer = 5.0f;
  if (_ctMulti == 2) AddPoints(25, "doublekill", iGun);
  else if (_ctMulti == 3) AddPoints(50, "triplekill", iGun);
  else if (_ctMulti > 3) AddPoints(100, "multikill", iGun, _ctMulti);
};

void SetHitter(INDEX iKind) { _iHitter = iKind; };
INDEX Hitter(void) { return _iHitter; };

void OnRevolverHit(BOOL bHead, BOOL bQuickdraw, INDEX iGun) {
  if (!us_bStyle) return;
  if (bQuickdraw) AddPoints(50, "quickdraw", iGun);
  if (bHead) {
    _ctHeadshots++;
    _tmHeadshotsEnd = gametime::After(_pTimer->CurrentTick(), 3.0f);
  } else {
    _ctHeadshots = 0;
  }
  if (_ctHeadshots > 1) AddPoints(_ctHeadshots * 20, "headshotcombo", iGun, _ctHeadshots);
};

// ARSENAL: the weapon this hit was by, kept for that enemy; killed after more than one - its 50
static void Arsenal(CEntity *penE, enum DamageType dmt, BOOL bKilled) {
  INDEX iKind = _iHitter;
  if (iKind == 0 && dmt == DMT_BULLET) iKind = weapons::InHand();
  if (iKind == 5) iKind = 4;
  Hits *ph = NULL;
  for (size_t i = 0; i < _ahits.size(); i++) if (_ahits[i].ulID == penE->en_ulID) ph = &_ahits[i];
  if (ph == NULL && iKind > 0) {
    if (_ahits.size() >= 256) _ahits.erase(_ahits.begin());
    Hits h = { penE->en_ulID, 0 };
    _ahits.push_back(h);
    ph = &_ahits.back();
  }
  if (ph == NULL) return;
  if (iKind > 0 && iKind < 32) ph->ubWeapons |= 1UL << iKind;
  if (!bKilled) return;
  INDEX ct = 0;
  for (INDEX b = 0; b < 32; b++) ct += (ph->ubWeapons >> b) & 1;
  for (size_t i = 0; i < _ahits.size(); i++) {
    if (_ahits[i].ulID == penE->en_ulID) { _ahits.erase(_ahits.begin() + i); break; }
  }
  if (ct > 1) AddPoints(50, "arsenal", 0);
};

void OnEnemyHurt(CEntity *penE, enum DamageType dmt, INDEX iZone, BOOL bKilled) {
  const BossNow bn(penE);
  if (!us_bStyle) return;
  // (the Whiplash's catch - its "hook": nothing in its HitCalculator)
  if (_iHitter == 18) return;
  // (electricity through water and an aftershock's - its "zap", "aftershock": nothing in its HitCalculator either; a kill
  // still counts - AIRSHOT, FINISHED OFF, the multikill; out of ARSENAL. Ours scored the zapper's 60 a hit, 80 a kill, and
  // CONDUCTOR 60 each - the audit's item 8, D-074)
  if (_iHitter == 19) {
    if (bKilled) {
      if (Airborne(penE)) AddPoints(50, "airshot", 0);
      if (gasoline::IsBurning(penE)) AddPoints(50, "finishedoff", 0);
      AddToMultiKill(0);
      if (Newcomer(penE)) {
        AddPoints((INDEX)WELCOME_POINTS, "welcomeparty", 0);
        _ctWelcomes++;
      }
    }
    return;
  }
  Arsenal(penE, dmt, bKilled);
  const BOOL bHead = iZone == damage::HZ_HEAD, bLimb = iZone == damage::HZ_LIMB;
  // (a kill of a big one: its own - "spider")
  const BOOL bBig = Big(penE);
  INDEX iGun = 0;
  if (_iHitter == 7) {
    // the Jackhammer's: its own points (Hammer.cpp)
  } else if (_iHitter >= 15 && _iHitter <= 17) {
    // Sawed-On's saw: thrown "chainsawprojectile" (8 a hit, UNCHAINEDSAW 80), punched on "chainsawbounce" (6, RE-NO-NO
    // 100), its zone "chainsawzone" (4 - drillhit, GROOVY 60)
    iGun = weapons::InHand();
    static const INDEX aiHit[3] = { 8, 6, 4 }, aiKill[3] = { 80, 100, 60 };
    static const char *const astrHit[3] = { "nailhit", "nailhit", "drillhit" };
    static const char *const astrKill[3] = { "unchainedsaw", "renono", "groovy" };
    const INDEX k = _iHitter - 15;
    if (bKilled) HitPoints(aiKill[k], astrKill[k], iGun);
    else HitPoints(aiHit[k], astrHit[k], iGun);
  } else if (dmt == DMT_CLOSERANGE) {
    // its "punch" / "heavypunch" (a big one: BIG FISTKILL 150, alive DISRESPECT 60)
    if (bKilled) HitPoints(bHead || bLimb ? 60 : bBig ? 150 : 30, bHead || bLimb ? "criticalpunch" : bBig ? "bigfistkill" : "kill", 0);
    else HitPoints(bBig ? 60 : 20, bBig ? "disrespect" : "", 0);
  } else if (dmt == DMT_BURNING) {
    // its "fire" (FRIED 20 a kill; 2 a burn)
    if (bKilled) HitPoints(20, "fried", 0);
    else HitPoints(2, "firehit", 0);
  } else if (dmt == DMT_BULLET && (_iHitter == 4 || _iHitter == 5)) {
    // its "shotgun" (a pellet: 4 a hit, a kill 45) and "shotgunzone" (the point-blank ray: a kill OVERKILL 100)
    iGun = 4;
    if (_iHitter == 4) {
      if (bKilled) HitPoints(bBig ? 100 : 45, bBig ? "bigkill" : "kill", iGun);
      else HitPoints(4, "shotgunhit", iGun);
    } else if (bKilled) {
      HitPoints(bBig ? 125 : 100, bBig ? "bigkill" : "overkill", iGun);
    }
  } else if (_iHitter == 10) {
    // its "drill" (a drill hit: 4; a kill SCREWED 120)
    iGun = weapons::InHand();
    if (bKilled) HitPoints(120, "screwed", iGun);
    else HitPoints(4, "drillhit", iGun);
  } else if (_iHitter == 11) {
    // its "drillpunch" (CORKSCREW BLOW 60; a kill GIGA DRILL BREAK 120)
    if (bKilled) HitPoints(120, "drillpunchkill", 0);
    else HitPoints(60, "drillpunch", 0);
  } else if (_iHitter == 12) {
    // its "harpoon" (the drill's first hit: a kill 45 - a big one's BIG KILL 100, a hit nothing)
    iGun = weapons::InHand();
    if (bKilled) HitPoints(bBig ? 100 : 45, bBig ? "bigkill" : "kill", iGun);
    else return;
  } else if (_iHitter == 9) {
    // its "railcannon" (15 a hit - unnamed; a kill 45, a big one's 100)
    iGun = weapons::InHand();
    if (bKilled) HitPoints(bBig ? 100 : 45, bBig ? "bigkill" : "kill", iGun);
    else HitPoints(15, "", iGun);
  } else if (_iHitter == 8) {
    // its "zapper" (the JumpStart's zap: 60 a hit, 80 a kill, a big one's 175)
    iGun = weapons::InHand();
    if (bKilled) HitPoints(bBig ? 175 : 80, bBig ? "bigkill" : "kill", iGun);
    else HitPoints(60, "zapperhit", iGun);
  } else if (dmt == DMT_BULLET && _iHitter == 6) {
    // its "nail" (a nail: 2 a hit - unnamed, there are many; a kill 45, a big one's 100)
    iGun = weapons::InHand();
    if (bKilled) HitPoints(bBig ? 100 : 45, bBig ? "bigkill" : "kill", iGun);
    else HitPoints(2, "nailhit", iGun);
  } else if (dmt == DMT_BULLET) {
    // its "revolver" (a big one: its head BIG HEADSHOT 150, else BIG KILL 100)
    iGun = weapons::InHand();
    if (iGun < 1 || iGun > 2) iGun = 0;
    if (bKilled) {
      if (bHead && bBig) HitPoints(150, "bigheadshot", iGun);
      else if (bHead) HitPoints(80, "headshot", iGun);
      else if (bLimb) HitPoints(60, "limbhit", iGun);
      else if (bBig) HitPoints(100, "bigkill", iGun);
      else HitPoints(30, "kill", iGun);
    } else {
      HitPoints(bHead ? 25 : bLimb ? 15 : 10, "", iGun);
    }
  } else if (dmt == DMT_IMPACT) {
    // its "ground slam" (the slam's impact on an enemy - UsMove's)
    if (bKilled) HitPoints(60, "groundslam", 0);
    else HitPoints(20, "", 0);
  } else if ((dmt == DMT_PROJECTILE || dmt == DMT_EXPLOSION) && _iHitter == 0 && FriendlyFire(penE)) {
    // an enemy's shot he parried, its hit or its blast: its "projectile" / "ffexplosion" (FRIENDLY FIRE 250 a kill, 200
    // a hit - its blast's kill EXPLODED for nothing more)
    if (bKilled) {
      HitPoints(250, "friendlyfire", 0);
      if (dmt == DMT_EXPLOSION) HitPoints(0, "exploded", 0);
    } else {
      HitPoints(200, "friendlyfire", 0);
    }
  } else if (dmt == DMT_PROJECTILE && _iHitter == 13) {
    // its "cannonball" (the cannon's ball - Cannon.h)
    iGun = 3;
    if (bKilled) HitPoints(75, "cannonballed", 0);
    else HitPoints(25, "", 0);
  } else if (dmt == DMT_EXPLOSION || dmt == DMT_PROJECTILE) {
    // (a projectile of Sam's his - an enemy's rocket he rode (Rockets.h): its hit as its blast's - it was CANNONBALLED,
    // the owner, 2026-10-21)
    if (bKilled) HitPoints(45, "exploded", 0);
    else HitPoints(15, "explosionhit", 0);
  } else {
    return;
  }
  // (in the air - its SendStyleInformation: killed, by an explosion FIREWORKS, by the slam AIR SLAM, else AIRSHOT; hit
  // by an explosion and living, JUGGLE)
  if (Airborne(penE)) {
    if (bKilled) {
      // (the railcannon's too - its GetHurt's hitter "railcannon" with "explosion" and "ffexplosion"; ours gave AIRSHOT)
      if (dmt == DMT_EXPLOSION || _iHitter == 9) AddPoints(120, "fireworks", 0);
      else if (dmt == DMT_IMPACT) AddPoints(160, "airslam", 0);
      else AddPoints(50, "airshot", iGun);
    } else if (dmt == DMT_EXPLOSION || _iHitter == 9) {
      // (and the railcannon's - its Machine.GetHurt: explosion, ffexplosion, railcannon)
      AddPoints(20, "fireworksweak", 0);
    }
  }
  if (bKilled && dmt != DMT_BURNING && gasoline::IsBurning(penE)) AddPoints(50, "finishedoff", iGun);
  if (bKilled) AddToMultiKill(iGun);
  if (bKilled && Newcomer(penE)) {
    AddPoints((INDEX)WELCOME_POINTS, "welcomeparty", iGun);
    _ctWelcomes++;
  }
};

void OnBombKill(CEntity *penE, BOOL bDelivered) {
  if (!us_bStyle) return;
  AddPoints(60, bDelivered ? "specialdelivery" : "chainreaction", 0);
  AddToMultiKill(0);
  if (Newcomer(penE)) {
    AddPoints((INDEX)WELCOME_POINTS, "welcomeparty", 0);
    _ctWelcomes++;
  }
};

void OnPlayerHurt(void) {
  if (!us_bStyle) return;
  _fRankShake = 5.0f;
  DescendRank();
};

void OnStep(CEntity *pen) {
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT tmNow = Now();
  // (the time went back - a save loaded: anew, as a new try there)
  if (tmNow < _tmLastStep - 0.001f) Reset();
  _tmLastStep = tmNow;
  if (_ctHeadshots > 0 && tmNow > _tmHeadshotsEnd) _ctHeadshots = 0;
  // (the world's next entity number this tick - the oldest of the last second's goes)
  if (pen != NULL && pen->GetWorld() != NULL) {
    _aulNextID[_iNextID] = pen->GetWorld()->wo_ulNextEntityID;
    _iNextID = (_iNextID + 1) % ARRIVAL_TICKS;
    if (_ctNextID < ARRIVAL_TICKS) _ctNextID++;
  }
  if (us_bStyle && pen != NULL && pen->GetWorld() != NULL) Bullfight(pen);
  // the air's multiplier
  if (!usmove::Ground() || usmove::Sliding()) _fAir = Min(_fAir + dt * 2.0f, 3.0f);
  // (on the ground: back to 1 - not while dashing, its "else if (!nmov.boost)")
  else if (!usmove::Dashing()) _fAir = Max(_fAir - dt * 10.0f, 1.0f);
  // multikills
  if (_fMultiTimer > 0.0f) _fMultiTimer -= dt * 10.0f;
  else _ctMulti = 0;
  // the meter
  if (_fMeter > 0.0f && !_bCombo) ComboStart();
  if (_fMeter < 0.0f) DescendRank();
  else _fMeter -= dt * RANKS[_iRank].fDrain * 15.0f;
  // freshness: all of it anew when the arsenal changes; the guns not in hand fresher while a combo's on
  CheckArsenal();
  if (_bCombo) {
    const INDEX iInHand = weapons::InHand();
    const FLOAT fRegen = FRESH_REGEN_SEC * dt * FreshDual();
    for (INDEX g = 1; g < FRESH_GUNS; g++) if (g != iInHand) SetFresh(g, _afFresh[g] + fRegen);
  }
  if (_tmFreshReset > 0.0f && tmNow >= _tmFreshReset) {
    AllFresh();
    _tmFreshReset = -1.0f;
  }
  // the feed: one more shown every 0.05 s, each for 3 s
  if (!_aqWaiting.empty() && tmNow >= _tmNextItem) {
    Item it = _aqWaiting.front();
    _aqWaiting.pop_front();
    it.tmShown = tmNow;
    _aFeed.insert(_aFeed.begin(), it);
    _tmNextItem = gametime::After(tmNow, 0.05f);
  }
  for (INDEX i = (INDEX)_aFeed.size() - 1; i >= 0; i--) {
    if (tmNow - _aFeed[i].tmShown > 3.0f || _aFeed[i].tmShown > tmNow + 0.001f) _aFeed.erase(_aFeed.begin() + i);
  }
  if (_fRankShake > 0.0f) _fRankShake -= dt * 5.0f;
  if (_fRankScale > 0.0f) _fRankScale -= dt;
  (void)pen;
};

// ---- what the HUD draws (Hud.cpp)
void GetView(View &v) {
  v.bCombo = us_bStyle && _bCombo;
  v.iRank = _iRank;
  v.fFill = Clamp(_fMeter / (FLOAT)RANKS[_iRank].iMax, 0.0f, 1.0f);
  v.fAir = _fAir;
  v.fScale = 1.0f + Max(_fRankScale, 0.0f);
  v.fShake = Max(_fRankShake, 0.0f);
  const INDEX iGun = weapons::InHand();
  v.bFresh = iGun >= 1 && iGun < FRESH_GUNS;
  if (v.bFresh) {
    const Fresh &fr = FRESH[FreshState(iGun)];
    v.fFresh = _afFresh[iGun];
    v.strFresh = fr.str;
    v.colFresh = fr.col;
  } else {
    v.fFresh = 0.0f;
    v.strFresh = "";
    v.colFresh = 0;
  }
  v.ctFeed = 0;
  for (INDEX i = 0; i < (INDEX)_aFeed.size() && v.ctFeed < (INDEX)ARRAYCOUNT(v.astrFeed); i++) {
    v.astrFeed[v.ctFeed] = _aFeed[i].str;
    v.acolFeed[v.ctFeed] = _aFeed[i].col;
    v.ctFeed++;
  }
};

void Reset(void) {
  // (the points since the world's load, as Total() says - kept on, a level's run summed all the game's before it: the
  // owner's 1-4 with 4 kills had 78811)
  _ulTotal = 0;
  _iRank = 0;
  _fMeter = 0.0f;
  _bCombo = FALSE;
  _fAir = 1.0f;
  _ctMulti = 0;
  _fMultiTimer = 0.0f;
  AllFresh();
  _tmFreshReset = -1.0f;
  _aqWaiting.clear();
  _aFeed.clear();
  _tmNextItem = 0.0f;
  _ctHeadshots = 0;
  _iHitter = 0;
  _ahits.clear();
  _tmLastStep = -1.0f;
  _iNextID = _ctNextID = 0;
  _abull.clear();
  _tmDashEnd = -100.0f;
};

CTString Status(void) {
  static const char *astrRank[8] = { "D", "C", "B", "A", "S", "SS", "SSS", "SSS" };
  CTString strFeed = "";
  for (INDEX i = 0; i < (INDEX)_aFeed.size(); i++) {
    if (i > 0) strFeed += ", ";
    strFeed += _aFeed[i].str;
  }
  return CTString(0, "style %s: rank %d (%s), meter %.1f of %d, combo %s, air x%.2f, freshness %.2f / %.2f, total %u, "
    "best rank %d, %u welcome parties, %u oles, %u arsenal changes (all fresh); feed: [%s]; last: %s",
    us_bStyle ? "on" : "off", _iRank, astrRank[_iRank], _fMeter, RANKS[_iRank].iMax, _bCombo ? "on" : "off", _fAir,
    _afFresh[1], _afFresh[2], _ulTotal, _iMaxRank, _ctWelcomes, _ctOles, _ctArsenalResets, strFeed.str_String,
    _strLast.str_String);
};

void TestFresh(const char *strArgs) {
  char achWhat[16] = "";
  float f = -1.0f;
  if (sscanf(strArgs, "%15s %f", achWhat, &f) == 2 && strcmp(achWhat, "score") == 0) {
    // (a scoring move of 10 points by that gun, as a body hit's)
    AddPoints(10, "", (INDEX)f);
  } else if (sscanf(strArgs, "%15s %f", achWhat, &f) == 2 && f >= 0.0f) {
    if (strcmp(achWhat, "all") == 0) {
      for (INDEX g = 1; g < FRESH_GUNS; g++) _afFresh[g] = Clamp((FLOAT)f, 0.0f, 10.0f);
    } else {
      const INDEX g = atoi(achWhat);
      if (g >= 1 && g < FRESH_GUNS) _afFresh[g] = Clamp((FLOAT)f, 0.0f, 10.0f);
    }
  }
  CTString str = "";
  for (INDEX g = 1; g < FRESH_GUNS; g++) str += CTString(0, "%s%d=%.3f", g > 1 ? " " : "", g, _afFresh[g]);
  US_LOG(SB_TAG " fresh: %s (floor %.4f, in hand %d)\n", str.str_String, FreshFloor(), weapons::InHand());
};

}; // namespace

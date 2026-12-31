/* UltraSam - the Marksman's coins. See Coins.h; MECHANICS 3.1a tells the why of each part. */
#include "StdH.h"
#include "GameTime.h"
#include "Sweep.h"
#include "Aim.h"
#include "HitLog.h"
#include "Fist.h"
#include "TimeStop.h"
#include "Usmd.h"
#include "Coins.h"
#include "Rail.h"
#include "Crit.h"
#include "Lights.h"
#include "Tga.h"
#include "Style.h"
#include "GunRules.h"
#include "UsWeapons.h"
#include "Beams.h"
#include "Feel.h"
#include "UsMove.h"
#include "Physics.h"
#include "VmDraw.h"
#include "Viewmodel.h"
#include "SBridge.h"

#include <stdio.h>
#include <vector>
#include <string>
#include "Particles.h"
#include "Knockback.h"
#include "Shotgun.h"
#include "Rockets.h"
#include "DualWield.h"
#include "Cannon.h"
#include "Sharp.h"
#include "Blast.h"

namespace coins {

INDEX us_bCoins = TRUE;
INDEX us_bInfiniteCoins = FALSE;   // tests: the coins never run out, its throw's own pace kept (the owner's, 2026-10-26)
INDEX us_iCoinDebug = 0;   // debugging: 1 - the next coin drawn logs its numbers; 2 - drawn with no depth test; 3 - a
                           // ricochet's coins looked at; 4 - a punch's enemies in reach turned down, what's in the way

static const FLOAT U = 1.9f / 2.9f;      // m in a unit (D-013)
static const INDEX MAX_COINS = 16;
static const FLOAT LIFE = 5.0f;          // s a coin flies at most; a dead one lies this long too
static const FLOAT SOLID_AFTER = 0.1f;   // s: before that it goes through walls and can't be shot
static const FLOAT RADIUS = 1.2f;        // u: the sphere a punch takes it by (1; the owner: "a touch bigger")
static const FLOAT SPHERE = 1.0f;        // u: its trigger sphere (a beam's: this and the beam's radius - HitTest)
static const FLOAT REFLECT = 0.1f;       // s from the hit to its ricochet
static const FLOAT SECOND = 0.05f;       // s to a second ricochet (two hits)
// its TrailRenderer (the prefab's): 0.5 s long, 0.2 u wide at the coin narrowing to nothing, white at 0.49 fading out,
// a point every 0.1 u
static const FLOAT TRAIL_TIME = 0.5f, TRAIL_WIDTH = 0.2f, TRAIL_ALPHA = 0.49f, TRAIL_STEP = 0.1f;
static const INDEX TRAIL_MAX = 48;   // points kept (a faster coin's trail a little shorter)

// how far a coin's ricochet (shot or punched) reaches, m (D-034): ULTRAKILL's Vision sees both the next coin and an enemy
// to its maxDistance, 120 u, 79 m; for an enemy 500 m, ours on purpose - its arenas are small, Sam's fields huge (the
// owner, 2026-10-21: first "I hit enemies at the other end of the map" at no limit, then "at the boss fight I didn't reach
// the boss" at 100 m; at 200 m "I still can't reach" - 500 m). The next coin as far, one reach as there: a coin punched
// comes back as a new one at the enemy it hit (Punchflection) - at 79 m for the next coin, one punched at an enemy past it
// was out of sight, the next shot's ricochet went at an enemy (the owner, 2026-11-22: "the punched coin isn't the
// priority" - his log: on to it within 79 m, past it at the enemy straight, 87..193 m off)
FLOAT us_fCoinReach = 500.0f;
FLOAT us_fCoinChainReach = 500.0f;

struct Coin {
  BOOL bUsed;
  BOOL bDead;          // broken on a wall: lies there, dull, then goes
  BOOL bShot;          // hit: its ricochets coming
  FLOAT3D vPos, vVel;  // m, m/s
  FLOAT3D vPosLast;    // m, where it was as this tick began (drawn between the two, every frame)
  FLOATmatrix3D mRot;  // as the view was when thrown
  FLOAT afLight[3];    // its light last read (D-025): kept when the frame's reads are spent
  BOOL bLit;
  ULONG ulAsk;         // its read asked without the stall, the answer not come yet (0: none)
  ULONG ulHookThrow;   // the Whiplash's throw that bounced it (one bounce a throw)
  FLOAT tmBorn, tmDead;
  FLOAT fPower;        // 2; +1 each coin before it in a chain
  INDEX iHits;         // 1, or 2 in its windows
  BOOL bSplitSeen, bSplitOver, bCharged;
  FLOAT tmNext;        // its next ricochet
  FLOAT3D vHit;        // where it was hit (the beam goes on from there)
  FLOAT fDamage;       // the beam that hit it (ULTRAKILL's damage)
  INDEX iChain;
  BOOL bSuper;         // hit by the Piercer's charged beam: it goes on piercing
  BOOL bAltSuper;      // ...the alternative revolver's (Revolver Beam Super Alternative: 1.25, 6 hits, 4 on one)
  INDEX iRail;         // hit by a railcannon's beam (its variant; -1 none): that beam goes on from it
  BOOL bAltBeam;       // hit by the alternative revolver's plain beam (Revolver Beam Alternative): it pierces, goes on
  INDEX iSharp;        // hit by the Sharpshooter's beam: its ricochets left (-1: not)
  INDEX iSharpPerTarget;   // ...its hits on one enemy
  BOOL bSharpAlt;      // ...the alternative's
  INDEX iNade;         // hit by a core's or rocket's beam - the Jackhammer's (Grenade Beam): its explosion where it ends,
                       // 0 its Explosion Big, 1 Super (a rocket levelled up); -1: not
  BOOL bHeld;          // tests: held still in the air (no flight, no end)
  BOOL bQuick;         // shot by a quickdraw (its QUICKDRAW as it hits an enemy, passed down its chain)
  BOOL bComing;        // a chain's Electric beam on its way to it through enemies (Reflect): not to be taken by another
  FLOAT tmZapped;      // a zap through it (its Zappable) last - 0 none
  FLOAT3D avTrail[TRAIL_MAX];   // its trail's points (m), every frame where it was drawn, and when (the game's time)
  DOUBLE atmTrail[TRAIL_MAX];   // (as drawn - gametime::Drawn)
  INDEX ctTrail, iTrailNext;
  particles::RibbonTrail trUk;  // ...by its TrailRenderer's way (us_iUkLooks)
  FLOAT fStarTurn;              // degrees: its CoinFlash's star's own turn (0: none drawn yet)
};
static Coin _ac[MAX_COINS];

// a chain of coins and the enemies its beams hit (each one once)
struct Chain {
  BOOL bUsed;
  FLOAT tmLast;
  FLOAT tmStart;   // its first coin shot: a coin thrown after it is one added on the way (Reflect)
  std::vector<ULONG> aulHit;
};
static Chain _ach[8];

static FLOAT _fCharge = 400.0f;   // 100 a coin
// the throw's own readiness: its pierceCharge back to 100 at 480 a second, by the frame - a press before then lost, one
// after it thrown at once. Kept by the presses' own moments (as drawn), not the ticks': by the ticks (20 a second, 24
// a tick) it was ready only at the 5th, 0.25 s, and a press in the 4th was lost - ULTRAKILL's 0.21 s beat half lost (the
// owner, 2026-10-26: "in ULTRAKILL, in the right beat, the coins fly SUPER fast")
static const FLOAT COIN_READY = 100.0f / 480.0f;
static FLOAT _tmThrown = -1.0f;   // the last throw's press, game time (-1: none)
static ULONG _ctPunched = 0;
static ULONG _ctThrown = 0, _ctShot = 0, _ctToCoin = 0, _ctToEnemy = 0, _ctAway = 0, _ctBroken = 0, _ctDead = 0, _ctToBoom = 0;
static ULONG _ctAdded = 0;   // coins taken by a chain they were thrown into on its way (coinadding)
static FLOAT _fLastDamage = 0.0f;
static CTString _strLast = "none";

FLOAT Charges(void) { return _fCharge / 100.0f; };

static FLOAT Now(void) { return _pTimer->CurrentTick(); };

static void Break(Coin &c) {
  c.bDead = TRUE;
  c.tmDead = Now();
  c.vVel = FLOAT3D(0, 0, 0);
  _ctBroken++;
  // (its CoinBreak: a flip sound at 0.5)
  feel::Play(feel::SND_COINBREAK);
};

// a coin out: half a unit under the eyes; ahead at 20 u/s and up at 15, with all the player's speed (its ThrowCoin)
static void Toss(CEntity *pen) {
  INDEX iFree = -1;
  for (INDEX i = 0; i < MAX_COINS && iFree < 0; i++) if (!_ac[i].bUsed) iFree = i;
  // (all in use: the oldest dead one, else the oldest)
  if (iFree < 0) {
    FLOAT tmOld = 1e9f;
    for (INDEX i = 0; i < MAX_COINS; i++) {
      if (_ac[i].tmBorn < tmOld) {
        tmOld = _ac[i].tmBorn;
        iFree = i;
      }
    }
  }
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  const FLOAT3D vAhead = FLOAT3D(0, 0, -1) * m, vViewUp = FLOAT3D(0, 1, 0) * m;
  const FLOAT3D vUp = -((CMovableEntity *)pen)->en_vGravityDir;
  Coin &c = _ac[iFree];
  memset(&c, 0, sizeof(c));
  c.bUsed = TRUE;
  // (half a unit under the eyes; ahead at 20 u/s and up at 15, with all the player's speed - ULTRAKILL's
  // GetPlayerVelocity(trueVelocity): the rocket's he rides added - his own none on it, the coins thrown from one were
  // left behind, the owner, 2026-11-28)
  c.vPos = plView.pl_PositionVector - vViewUp * (0.5f * U);
  c.vVel = vAhead * (20.0f * U) + vUp * (15.0f * U) + usmove::PlayerVelocity(TRUE);
  c.vPosLast = c.vPos;
  c.mRot = m;
  c.tmBorn = Now();
  c.fPower = 2.0f;
  c.iHits = 1;
  c.iChain = -1;
  _ctThrown++;
  feel::PlayAt(feel::SND_COINFLIP, 1.0f, 0.9f + (rand() % 1000) * 0.0002f);
  US_LOG(SB_TAG " coin thrown%s: %.1f coins left (at %.2f), at %.1f u/s (his %.1f)\n", dualwield::CopyNow() >= 0 ?
    " by a copy" : "", _fCharge / 100.0f, Now(), c.vVel.Length() / U, usmove::PlayerVelocity(TRUE).Length() / U);
};

// (Dual Wield's copies' coins: each copy's own throw as the gun's, its delay on - free, the gun's charge spent alone; the
// Marksman still in hand - ULTRAKILL's Revolver: Invoke(ThrowCoin, delay), its rev1charge taken by the gun alone)
static void EchoCoin(CEntity *pen, INDEX iGun, INDEX iUnused) {
  if (pen == NULL || !us_bCoins || weapons::InHand() != iGun) return;
  Toss(pen);
};

BOOL Throw(CEntity *pen, FLOAT tmPressed) {
  if (!us_bCoins || pen == NULL || _fCharge < 100.0f) return FALSE;
  // (the time gone back - a save loaded: ready)
  if (_tmThrown >= 0.0f && tmPressed >= _tmThrown && tmPressed < _tmThrown + COIN_READY) return FALSE;
  _fCharge -= 100.0f;
  _tmThrown = tmPressed;
  Toss(pen);
  dualwield::Echo(EchoCoin, weapons::InHand());
  return TRUE;
};

void Drawn(void) { _tmThrown = -1.0f; };

static ULONG _ctHookBounced = 0;

INDEX HookBounce(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fLen, FLOAT fR, ULONG ulThrow) {
  INDEX ct = 0;
  const FLOAT3D vUp(0, 1, 0);
  for (INDEX i = 0; i < MAX_COINS; i++) {
    Coin &c = _ac[i];
    if (!c.bUsed || c.bShot || c.bDead || c.ulHookThrow == ulThrow) continue;
    // (anywhere on its way this tick - where it was, half way, where it is: its sphere cast there is 125 times a second,
    // a coin goes a unit a tick of ours)
    FLOAT fAlong = -1.0f;
    for (INDEX k = 0; k <= 2 && fAlong < 0.0f; k++) {
      const FLOAT3D v = Lerp(c.vPosLast, c.vPos, k * 0.5f);
      const FLOAT f = (v - vFrom) % vDir;
      if (f < 0.0f || f > fLen || (v - (vFrom + vDir * f)).Length() > fR) continue;
      fAlong = f;
    }
    if (fAlong < 0.0f) continue;
    // (its Bounce: a new coin where the hook met it, still, then 25 u/s up - its windows from now)
    c.vPos = c.vPosLast = vFrom + vDir * fAlong;
    c.vVel = vUp * (25.0f * U);
    c.tmBorn = Now();
    c.iHits = 1;
    c.bSplitSeen = c.bSplitOver = c.bCharged = FALSE;
    c.bHeld = FALSE;
    c.ulHookThrow = ulThrow;
    _ctHookBounced++;
    ct++;
    US_LOG(SB_TAG " coin bounced by the Whiplash: up at 25 u/s (power %.0f)\n", c.fPower);
  }
  return ct;
};

INDEX HitTest(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, FLOAT &fAt, FLOAT fBeamRadius) {
  INDEX iBest = -1;
  fAt = fMax;
  const FLOAT tmNow = Now();
  // (its trigger sphere's 1 u and the beam's own radius - its SphereCast's: 0.4 a plain one, 0.6 piercing, 1.2 a
  // railcannon's piercing one; ours was 1.2 for all, the owner's "a touch bigger" than 1, the beam's own not counted)
  const FLOAT r = (SPHERE + fBeamRadius) * U;
  for (INDEX i = 0; i < MAX_COINS; i++) {
    const Coin &c = _ac[i];
    if (!c.bUsed || c.bDead || c.bShot || gametime::Since(tmNow, c.tmBorn) < SOLID_AFTER) continue;
    // the ray against its sphere anywhere on its way this tick (where it was as the tick began to where it is: it's
    // seen between the two - the owner, "hard to hit, the ticks?"): the nearest point along it, how far off that is
    for (INDEX k = 0; k <= 4; k++) {
      const FLOAT3D vAt = Lerp(c.vPosLast, c.vPos, k / 4.0f);
      const FLOAT3D vTo = vAt - vFrom;
      const FLOAT fAlong = vTo % vDir;
      if (fAlong < 0.0f) continue;
      const FLOAT fOff2 = (vTo - vDir * fAlong).Length();
      if (fOff2 > r) continue;
      const FLOAT fIn = fAlong - Sqrt(r * r - fOff2 * fOff2);
      if (fIn < fAt) {
        fAt = Max(fIn, 0.0f);
        iBest = i;
      }
    }
  }
  return iBest;
};

static INDEX NewChain(void) {
  INDEX iFree = 0;
  FLOAT tmOld = 1e9f;
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(_ach); i++) {
    if (!_ach[i].bUsed) {
      iFree = i;
      break;
    }
    if (_ach[i].tmLast < tmOld) {
      tmOld = _ach[i].tmLast;
      iFree = i;
    }
  }
  _ach[iFree].bUsed = TRUE;
  _ach[iFree].tmLast = _ach[iFree].tmStart = Now();
  _ach[iFree].aulHit.clear();
  return iFree;
};

static void HitBy(INDEX iCoin, const FLOAT3D &vHit, FLOAT fDamage, INDEX iChain, BOOL bSuper = FALSE, BOOL bQuick = FALSE,
  INDEX iRail = -1) {
  Coin &c = _ac[iCoin];
  c.bSuper = bSuper;
  c.bAltSuper = FALSE;   // (ShootSuper or the coin before it sets it after - and the beams below)
  c.bAltBeam = FALSE;
  c.iSharp = -1;
  c.iSharpPerTarget = 1;
  c.bSharpAlt = FALSE;
  c.iNade = -1;
  c.iRail = iRail;
  c.bQuick = bQuick;
  c.bShot = TRUE;
  c.vHit = vHit;
  c.fDamage = fDamage;
  c.tmNext = Now() + REFLECT;
  c.iChain = iChain >= 0 ? iChain : NewChain();
  c.vVel = FLOAT3D(0, 0, 0);
};

void Shoot(INDEX iCoin, const FLOAT3D &vHit, BOOL bQuickdraw) {
  if (iCoin < 0 || iCoin >= MAX_COINS || !_ac[iCoin].bUsed) return;
  _ctShot++;
  HitBy(iCoin, vHit, gunrules::REVOLVER.fDamage, -1, FALSE, bQuickdraw);
};

void ShootSuper(INDEX iCoin, const FLOAT3D &vHit, BOOL bQuickdraw, BOOL bAlt) {
  if (iCoin < 0 || iCoin >= MAX_COINS || !_ac[iCoin].bUsed) return;
  _ctShot++;
  HitBy(iCoin, vHit, bAlt ? gunrules::PIERCER_ALT.fDamage : gunrules::PIERCER.fDamage, -1, TRUE, bQuickdraw);
  _ac[iCoin].bAltSuper = bAlt;
};

void ShootAlt(INDEX iCoin, const FLOAT3D &vHit, BOOL bQuickdraw) {
  if (iCoin < 0 || iCoin >= MAX_COINS || !_ac[iCoin].bUsed) return;
  _ctShot++;
  HitBy(iCoin, vHit, gunrules::REVOLVER_ALT.fDamage, -1, FALSE, bQuickdraw);
  _ac[iCoin].bAltBeam = TRUE;
};

void ShootSharp(INDEX iCoin, const FLOAT3D &vHit, INDEX ctRicochetsLeft, INDEX iPerTarget, BOOL bAlt) {
  if (iCoin < 0 || iCoin >= MAX_COINS || !_ac[iCoin].bUsed) return;
  _ctShot++;
  HitBy(iCoin, vHit, bAlt ? gunrules::REVOLVER_ALT.fDamage : gunrules::REVOLVER.fDamage, -1);
  Coin &c = _ac[iCoin];
  c.iSharp = Max(ctRicochetsLeft, (INDEX)0);
  c.iSharpPerTarget = Max(iPerTarget, (INDEX)1);
  c.bSharpAlt = bAlt;
};

// the beam a coin's ricochet is drawn as (Beams.h)
static INDEX BeamKind(const Coin &c) {
  if (c.iRail >= 0) return c.iRail == rail::V_MALICE ? beams::BEAM_MALICE : beams::BEAM_RAIL;
  if (c.iSharp >= 0) return beams::BEAM_SHARP;
  return c.bSuper ? beams::BEAM_SUPER : beams::BEAM_PLAIN;
};

void ShootRail(INDEX iCoin, const FLOAT3D &vHit, INDEX iVariant) {
  if (iCoin < 0 || iCoin >= MAX_COINS || !_ac[iCoin].bUsed) return;
  _ctShot++;
  // (the beam's damage: the railcannons' 2)
  HitBy(iCoin, vHit, 2.0f, -1, FALSE, FALSE, iVariant);
};

void ShootNade(INDEX iCoin, const FLOAT3D &vHit, BOOL bSuper) {
  if (iCoin < 0 || iCoin >= MAX_COINS || !_ac[iCoin].bUsed) return;
  _ctShot++;
  // (the Grenade Beam's damage: 2)
  HitBy(iCoin, vHit, 2.0f, -1);
  _ac[iCoin].iNade = bSuper ? 1 : 0;
};

// The Grenade Beam's end (its hitParticle - Explosion Big, Super a rocket levelled up): its explosion there, its damage +
// round(the coin's power / 4 x 20) - x 2 the super one's enemyDamageMultiplier (RevolverBeam.ExecuteHits: addedDamage)
static void NadeBlast(const Coin &c, const FLOAT3D &vAt) {
  const FLOAT fAdded = floorf(c.fPower / 4.0f * 20.0f + 0.5f) / 10.0f;
  blast::Start(vAt, c.iNade == 1 ? blast::SUPER : blast::BIG, 1.0f, blast::F_NONE, c.iNade == 1 ? fAdded * 2.0f : fAdded);
};

// the world between two points (brushes only): TRUE - nothing in the way
static BOOL Clear(CEntity *pen, const FLOAT3D &v0, const FLOAT3D &v1) {
  CCastRay cr(sweep::CastFrom(v0), v0, v1);   // (from the sectors it starts in, not the player's - Sweep.h)
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
  cr.cr_bPhysical = TRUE;
  raygrid::Cast(pen->GetWorld(), cr);
  return cr.cr_penHit == NULL;
};

// (too young to be hit - ULTRAKILL's checkingSpeed not yet; to the tick: 0.1 s summed of ticks came out 0.0999, young -
// a coin of just that age as the beam came ended the chain, till the 0.001)
static BOOL Young(const Coin &o, FLOAT tmNow) { return gametime::Since(tmNow, o.tmBorn) < SOLID_AFTER - 0.001f; };

static BOOL InChain(INDEX iChain, ULONG ulID) {
  if (iChain < 0) return FALSE;
  const std::vector<ULONG> &a = _ach[iChain].aulHit;
  for (size_t i = 0; i < a.size(); i++) if (a[i] == ulID) return TRUE;
  return FALSE;
};

// its sound as a beam goes on from it - its coinHitSound (CoinHit) or, punched, the beam it makes (ReflectedBeamPoint):
// each its two sources on at once - Ricochet 0.35 at 0.65, its child's coinflip 1 at 1.1; its power over 2, the first
// played again at 1 + (power - 2) / 5 (its code pitches the root's sources only: the coinflip stays 1.1). Ours took the
// rise as a share of each's pitch, and a punch played them only over power 2 - a fresh coin punched was silent (the
// owner, 2026-10-26: "no sound of the fist on a coin")
static void HitSound(FLOAT fPower) {
  feel::PlayAt(feel::SND_COINHIT, 1.0f, fPower > 2.0f ? (1.0f + (fPower - 2.0f) / 5.0f) / 0.65f : 1.0f);
  feel::PlayAt(feel::SND_COINFLIP, 1.0f, 1.1f);
};

// The coin's ricochet (ULTRAKILL's ReflectRevolver): the beam on to another coin if any is in sight (its power one
// more), else the nearest enemy in sight not yet hit by this chain - through its crit point (the beam's damage and a
// quarter of the coin's power, x2 for the head) - else off anywhere.
// its RicoshotPointsCheck: 50, and 15 a coin in the chain when more than one (the coins: its power - 1)
// (a beam it sends on a copy of - its altBeam - whose ultraRicocheter is set: ULTRARICOSHOT, 50 more - the charged
// beams, the Sharpshooter's, the railcannon's; the alternative's plain beam not: tools/uk_numbers.py)
static void Ricoshot(const Coin &c) {
  const INDEX ctCoins = Max((INDEX)(c.fPower - 1.0f + 0.5f), (INDEX)1);
  const BOOL bUltra = c.bSuper || c.iRail >= 0 || c.iSharp >= 0;
  style::AddPoints(50 + (bUltra ? 50 : 0) + (ctCoins > 1 ? ctCoins * 15 : 0), "ricoshot", 2, ctCoins, bUltra ? "ULTRA" : "");
  if (c.bQuick) style::AddPoints(50, "quickdraw", 2);
};

// A ricochet's beam on its way to the next coin (Reflect): the coin, and what the beam brings - the chain, its kind and
// damage (the coin sending it is gone by the time a beam through enemies comes)
struct Arrival {
  BOOL bUsed;
  INDEX iCoin;
  FLOAT tmBorn;   // (that coin's: the place not taken meanwhile by another thrown)
  FLOAT fDamage;
  INDEX iChain;
  BOOL bSuper, bQuick;
  INDEX iRail;
  BOOL bAltSuper, bAltBeam;
  INDEX iSharp, iSharpPerTarget;
  BOOL bSharpAlt;
  INDEX iNade;
};
static Arrival _aarr[16];

// The beam come to the coin - at once, or an Electric's through enemies after their hits: too young (its age as the beam
// comes - DelayedReflectRevolver's checkingSpeed) - dead, the chain ends in it, its power kept for the next shot (shot,
// thrown, shot... - the power stacks); else hit, its ricochet coming
static void Arrive(const Arrival &a, CTString &strWhat) {
  Coin &o = _ac[a.iCoin];
  // (one thrown after this chain began, taken alive: added on the way - counted)
  const BOOL bAdded = a.iChain >= 0 && o.tmBorn > _ach[a.iChain].tmStart;
  if (Young(o, Now())) {
    _ctDead++;
    strWhat.PrintF("on to a young coin - dead, the chain ends (its power %.0f kept)", o.fPower);
    return;
  }
  HitBy(a.iCoin, o.vPos, a.fDamage, a.iChain, a.bSuper, a.bQuick, a.iRail);
  o.bAltSuper = a.bAltSuper;
  o.bAltBeam = a.bAltBeam;
  o.iSharp = a.iSharp;
  o.iSharpPerTarget = a.iSharpPerTarget;
  o.bSharpAlt = a.bSharpAlt;
  o.iNade = a.iNade;
  strWhat.PrintF("on to another coin (its power %.0f)%s", o.fPower, bAdded ? " - one added on the way" : "");
  if (bAdded) _ctAdded++;
};

static void ArriveLater(INDEX iArr, const FLOAT3D &vAt) {
  const Arrival a = _aarr[iArr];
  _aarr[iArr].bUsed = FALSE;
  Coin &o = _ac[a.iCoin];
  if (!o.bUsed || o.tmBorn != a.tmBorn) return;
  o.bComing = FALSE;
  if (o.bShot || o.bDead) {
    US_LOG(SB_TAG " coin ricochet: the coin it went to is gone (at %.2f)\n", Now());
    return;
  }
  CTString strWhat;
  Arrive(a, strWhat);
  US_LOG(SB_TAG " coin ricochet %s - its enemies' hits done (at %.2f)\n", strWhat.str_String, Now());
};

static void Reflect(INDEX iCoin, CEntity *pen) {
  // (the hit journal's: all its beam does a coin's - the beams on to another coin among them; its kinds named below)
  hitlog::From fromCoin("coin beam");
  Coin &c = _ac[iCoin];
  CWorld *pwo = pen->GetWorld();
  const FLOAT3D vFrom = c.vHit;
  // another coin: the nearest old enough to be hit, else the nearest young one (ours, past ULTRAKILL - its coinQuery takes
  // the nearest of any age, a young one ending the chain: a coin thrown on in a chain is the nearest, near the hand, and
  // always young as the beam comes - the chain died in it, "the beam doesn't see what I throw on", the owner 2026-10-23.
  // With the old ones first it ripens while they're gone through and is taken alive - coinadding. One young coin alone in
  // sight still ends the chain with its power kept: deadcoining - shot, thrown, shot - stays)
  INDEX iNext = -1, iYoung = -1;
  FLOAT fNear = 1e9f, fNearYoung = 1e9f;
  const FLOAT tmNow = Now();
  for (INDEX i = 0; i < MAX_COINS; i++) {
    const Coin &o = _ac[i];
    if (us_iCoinDebug == 3 && i != iCoin && o.bUsed) {
      US_LOG(SB_TAG " coin %d -> %d: dead %d, shot %d, age %.3f, %.2f m, clear %d (at %.2f)\n", iCoin, i, o.bDead, o.bShot,
        tmNow - o.tmBorn, (o.vPos - c.vPos).Length(), Clear(pen, c.vPos, o.vPos), tmNow);
    }
    if (i == iCoin || !o.bUsed || o.bDead || o.bShot || o.bComing) continue;
    const FLOAT f = (o.vPos - c.vPos).Length();
    const BOOL bYoung = Young(o, tmNow);
    if (f < (bYoung ? fNearYoung : fNear) && f <= us_fCoinChainReach && Clear(pen, c.vPos, o.vPos)) {
      (bYoung ? fNearYoung : fNear) = f;
      (bYoung ? iYoung : iNext) = i;
    }
  }
  if (iNext < 0) iNext = iYoung;
  // (no coin: its explosives - a core, a rocket not ridden, a cannonball within reach in sight, the nearest: its
  // explosiveQuery, before any enemy)
  INDEX iBoom = -1, iBoomKind = -1;
  FLOAT3D vBoom(0, 0, 0);
  if (iNext < 0) {
    // (ULTRAKILL's explosiveQuery: one its vision sees - 120 u from the coin, D-034's Vision.maxDistance - within 100 u
    // of the PLAYER (t.DistanceTo(cachedPlayerPos) < 100f: NewMovement.Position - blast::Middle), not blocked from the
    // coin. Ours had the enemies' 500 m from the coin (D-034's): coins went off into a rocket far up in the sky - the
    // testers, via the owner, 2026-11-28)
    FLOAT fReach = 120.0f * U;
    const FLOAT3D vMe = blast::Middle(pen);
    const FLOAT fNearMe = 100.0f * U;
    FLOAT3D v;
    for (INDEX k = 0; k < 3; k++) {
      const INDEX i = k == 0 ? shotgun::NearestCore(c.vPos, fReach, v, &vMe, fNearMe) :
        k == 1 ? rockets::Nearest(c.vPos, fReach, v, &vMe, fNearMe) : cannon::Nearest(c.vPos, fReach, v, &vMe, fNearMe);
      if (i < 0 || !Clear(pen, c.vPos, v)) continue;
      fReach = (v - c.vPos).Length();
      iBoom = i;
      iBoomKind = k;
      vBoom = v;
    }
  }
  CTString strWhat;
  if (iBoom >= 0) {
    beams::FireFrom(vFrom, vBoom, BeamKind(c));
    static const char *astrKind[3] = { "a core - its big red explosion", "a rocket", "a cannonball" };
    // (a plain shot's coin blows it up itself - Grenade.Explode, Cannonball.Explode: no flash; a beam's copy sent on
    // at it hits it - its flash)
    const BOOL bFlash = c.bSuper || c.iRail >= 0 || c.iSharp >= 0 || c.bAltBeam || c.iNade >= 0;
    if (iBoomKind == 0) shotgun::ExplodeCore(iBoom, TRUE, 1.0f, 0, bFlash);
    else if (iBoomKind == 1) rockets::ShotByBeam(iBoom, bFlash);
    else cannon::Explode(pen, iBoom, bFlash);
    // (the grenade beam's copy hitting it: its own explosion there too - its hitParticle after its hit)
    if (c.iNade >= 0) NadeBlast(c, vBoom);
    _ctToBoom++;
    strWhat.PrintF("on at %s", astrKind[iBoomKind]);
  } else if (iNext >= 0) {
    Coin &o = _ac[iNext];
    o.fPower = c.fPower + 1.0f;
    // (railcoining - a piercing beam's (its altBeam): on at the next coin a real beam, the enemies on its way hit again (its
    // copy's hits cleared) - at its own damage: its power / 4 only added by the coin sending it at a target not a coin (its
    // "if (!flag)") - the last one's, its power grown down the chain (the wiki: "pierced mid-reflection, only the base 8";
    // we'd kept each coin's - 4 coins 5.5 a hit, its 3.25: the owner, 2026-10-21); a plain shot's only a line)
    const FLOAT fOnDamage = c.fDamage;
    INDEX ctThrough = 0;
    if (c.iRail == rail::V_ELECTRIC) {
      ctThrough = rail::BeamTo(pen, c.vPos, o.vPos, c.fDamage - 2.0f);
    } else if (c.iRail < 0 && c.bSuper) {
      FLOAT fEnd;
      CTString strLog;
      const FLOAT3D vWay = (o.vPos - c.vPos).SafeNormalize();
      weapons::SetPierceAlt(c.bAltSuper);
      weapons::PierceAlong(pen, c.vPos, vWay, c.fDamage, (c.bAltSuper ? gunrules::PIERCER_ALT : gunrules::PIERCER).ctHits,
        fEnd, strLog, (o.vPos - c.vPos).Length(), FALSE);
      weapons::SetPierceAlt(FALSE);
      beams::FireFrom(vFrom, o.vPos, TRUE);
      if (strLog != "no monster") US_LOG(SB_TAG " coin to coin through: %s\n", strLog.str_String);
    } else if (c.iRail < 0 && c.iSharp >= 0) {
      // (the Sharpshooter's copy: the enemies on its way its hits on one)
      sharp::Along(pen, c.vPos, (o.vPos - c.vPos).SafeNormalize(), (o.vPos - c.vPos).Length(), c.iSharpPerTarget,
        c.bSharpAlt);
      beams::FireFrom(vFrom, o.vPos, beams::BEAM_SHARP);
    } else if (c.iRail < 0 && c.bAltBeam) {
      // (the alternative's plain beam's copy: its 2 hits - 3 in the coin's windows)
      FLOAT fEnd;
      CTString strLog;
      weapons::SetPierceAlt(TRUE, TRUE);
      weapons::PierceAlong(pen, c.vPos, (o.vPos - c.vPos).SafeNormalize(), c.fDamage, c.iHits > 1 ? 3 : 2, fEnd, strLog,
        (o.vPos - c.vPos).Length(), FALSE);
      weapons::SetPierceAlt(FALSE);
      beams::FireFrom(vFrom, o.vPos, FALSE);
      if (strLog != "no monster") US_LOG(SB_TAG " coin to coin through: %s\n", strLog.str_String);
    } else {
      beams::FireFrom(vFrom, o.vPos, BeamKind(c));
    }
    _ctToCoin++;
    const Arrival a = { TRUE, iNext, o.tmBorn, fOnDamage, c.iChain, c.bSuper, c.bQuick, c.iRail, c.bAltSuper, c.bAltBeam,
      c.iSharp, c.iSharpPerTarget, c.bSharpAlt, c.iNade };
    if (ctThrough > 0) {
      // (an Electric's beam through enemies: the coin's turn after their hits - its copy's PiercingShotCheck goes down its
      // hitList in order, 4 hits an enemy 0.025 s apart with a HitStop of 0.05 each, the coin's DelayedReflectRevolver
      // after; its age looked at then. Ours went on at once: a hop through a Reptiloid 0.1 s - too quick for coins thrown
      // on, the owner 2026-10-24 "can I add 3 to one behind?")
      INDEX iArr = 0;
      for (INDEX k = 0; k < (INDEX)ARRAYCOUNT(_aarr); k++) if (!_aarr[k].bUsed) { iArr = k; break; }
      _aarr[iArr] = a;
      o.bComing = TRUE;
      rail::QueueAfter(&ArriveLater, iArr, o.vPos);
      strWhat.PrintF("on its way to another coin through %d enemies - their hits first", ctThrough);
    } else {
      Arrive(a, strWhat);
    }
  } else {
    // the nearest enemy in sight, through its crit point
    CEntity *penBest = NULL;
    FLOAT3D vBest(0, 0, 0);
    FLOAT fBest = 1e9f;
    FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
      CEntity *penE = iten;
      if (!(penE->GetFlags() & ENF_ALIVE) || !UsBody(penE)) continue;
      if (!UsEnemy(penE) || InChain(c.iChain, penE->en_ulID)) continue;
      FLOATaabbox3D box;
      penE->GetBoundingBox(box);
      FLOAT3D vCrit;
      FLOAT fRadius;
      crit::Point(penE, vCrit, fRadius);
      const FLOAT f = (vCrit - c.vPos).Length();
      if (f >= fBest || f > us_fCoinReach || !Clear(pen, c.vPos, vCrit)) continue;
      fBest = f;
      penBest = penE;
      vBest = vCrit;
    }
    if (penBest != NULL && c.iRail >= 0) {
      // a railcannon's beam on at that head from the coin: its damage + this (the last) coin's power / 4 (BeamFrom)
      const FLOAT3D vDir = (vBest - c.vPos).SafeNormalize();
      if (c.iChain >= 0) _ach[c.iChain].aulHit.push_back(penBest->en_ulID);
      Ricoshot(c);
      rail::BeamFrom(pen, c.iRail, c.vPos, vDir, c.fDamage - 2.0f + c.fPower / 4.0f);
      c.iHits = 1;
      _ctToEnemy++;
      _fLastDamage = c.fDamage + c.fPower / 4.0f;
      strWhat.PrintF("a railcannon's beam on at %s (%u), ULTRAKILL's %.2f a hit",
        penBest->GetClass()->ec_pdecDLLClass->dec_strName, penBest->en_ulID, _fLastDamage);
    } else if (penBest != NULL && c.iSharp >= 0) {
      // the Sharpshooter's beam's copy on at that head: two more hits on one (to 3, the alternative's 4) - no damage
      // added, it has ricocheters (ReflectRevolver: hasBeenRicocheter); its ricochets left, piercing on to the walls
      const FLOAT3D vDir = (vBest - c.vPos).SafeNormalize();
      const INDEX iPer = Min(c.iSharpPerTarget + 2, c.bSharpAlt ? (INDEX)4 : (INDEX)3);
      if (c.iChain >= 0) _ach[c.iChain].aulHit.push_back(penBest->en_ulID);
      Ricoshot(c);
      hitlog::From from("coin sharpshooter beam");
      sharp::BeamFrom(pen, c.vPos, vDir, c.iSharp, iPer, c.bSharpAlt);
      c.iHits = 1;   // (not splitcoinable: one beam)
      _ctToEnemy++;
      _fLastDamage = c.fDamage;
      strWhat.PrintF("the sharp beam on at %s (%u), %d hits on one of ULTRAKILL's %.2f, %d ricochets left",
        penBest->GetClass()->ec_pdecDLLClass->dec_strName, penBest->en_ulID, iPer, c.fDamage, c.iSharp);
    } else if (penBest != NULL && c.bAltBeam) {
      // the alternative's plain beam's copy on at him: its 1.25 and the coin's power / 4 (coinDamageBonusMultiplier 1), no
      // crit bonus (strongAlt), 2 hits - 3 in the coin's windows (its hitAmount one more, maxHitsPerTarget with it)
      const FLOAT3D vDir = (vBest - c.vPos).SafeNormalize();
      const FLOAT fUk = c.fDamage + c.fPower / 4.0f;
      const INDEX ctHits = c.iHits > 1 ? 3 : 2;
      FLOAT fEnd;
      CTString strLog;
      if (c.iChain >= 0) _ach[c.iChain].aulHit.push_back(penBest->en_ulID);
      Ricoshot(c);
      hitlog::From from("coin alt beam");
      weapons::SetPierceAlt(TRUE, TRUE);
      weapons::PierceAlong(pen, c.vPos, vDir, fUk, ctHits, fEnd, strLog);
      weapons::SetPierceAlt(FALSE);
      beams::FireFrom(vFrom, c.vPos + vDir * fEnd, FALSE);
      c.iHits = 1;
      _ctToEnemy++;
      _fLastDamage = fUk;
      strWhat.PrintF("the alternative's beam on, %d hits of ULTRAKILL's %.2f: %s; its beam %.1f m", ctHits, fUk,
        strLog.str_String, fEnd);
    } else if (penBest != NULL && c.bSuper) {
      // the charged beam goes on piercing towards that head. In the coin's windows the Piercer's splits (Revolver Beam
      // Super: splitcoinable) - a second beam 0.05 s on, at another enemy (its ccc.beenHit) - the alternative's takes one
      // more hit instead, as many on one (ours gave both one more hit, no second beam)
      const FLOAT3D vDir = (vBest - c.vPos).SafeNormalize();
      // (its coin bonus: power / 4 x its beam's coinDamageBonusMultiplier - the Piercer's Revolver Beam Super 0.5, the
      // alternative's 1 (tools/uk_numbers.py); ours was a whole power / 4 for both)
      const gunrules::ChargedFire &cfs = c.bAltSuper ? gunrules::PIERCER_ALT : gunrules::PIERCER;
      const FLOAT fBonus = c.fPower / 4.0f * (c.bAltSuper ? 1.0f : 0.5f);
      const BOOL bSplit = !c.bAltSuper && c.iHits > 1;
      const INDEX ctHits = cfs.ctHits + (c.bAltSuper && c.iHits > 1 ? 1 : 0);
      FLOAT fEnd;
      CTString strLog;
      if (bSplit && c.iChain >= 0) _ach[c.iChain].aulHit.push_back(penBest->en_ulID);
      Ricoshot(c);   // (before its beam hits, as there)
      hitlog::From from(c.bAltSuper ? "coin charged alt beam" : "coin charged beam");
      weapons::SetPierceAlt(c.bAltSuper);
      weapons::PierceAlong(pen, c.vPos, vDir, c.fDamage + fBonus, ctHits, fEnd, strLog);
      weapons::SetPierceAlt(FALSE);
      beams::FireFrom(vFrom, c.vPos + vDir * fEnd, TRUE);
      if (!bSplit) c.iHits = 1;
      _ctToEnemy++;
      _fLastDamage = (c.fDamage + fBonus) * cfs.fHeadMul;
      strWhat.PrintF("piercing%s%s, %d hits of ULTRAKILL's %.2f: %s; its beam %.1f m",
        c.bAltSuper ? " (the alternative's)" : "", bSplit ? " (split: a second beam to come)" : "", ctHits,
        c.fDamage + fBonus, strLog.str_String, fEnd);
    } else if (penBest != NULL && c.iNade >= 0) {
      // the Jackhammer's Grenade Beam's copy on at that head (its altBeam - not splitcoinable, one hit): 2 and the coin's
      // power / 4 (coinDamageBonusMultiplier 1), its explosion there with the power's share in it (NadeBlast) - the owner,
      // 2026-11-22: "a core hammered into a coin ricochets in ULTRAKILL, ours flies past it"
      const FLOAT3D vDir = (vBest - c.vPos).SafeNormalize();
      const FLOAT fUk = c.fDamage + c.fPower / 4.0f;
      if (c.iChain >= 0) _ach[c.iChain].aulHit.push_back(penBest->en_ulID);
      Ricoshot(c);
      {
        hitlog::From from("coin grenade beam");
        pen->InflictDirectDamage(penBest, pen, DMT_BULLET, fUk * weapons::us_fDamageScale, vBest, vDir);
      }
      beams::FireFrom(vFrom, vBest, FALSE);
      NadeBlast(c, vBest);
      c.iHits = 1;
      _ctToEnemy++;
      _fLastDamage = fUk;
      strWhat.PrintF("the grenade beam on at %s (%u), ULTRAKILL's %.2f, its %s explosion there",
        penBest->GetClass()->ec_pdecDLLClass->dec_strName, penBest->en_ulID, fUk, c.iNade == 1 ? "super" : "big");
    } else if (penBest != NULL) {
      // (a plain shot's: its power itself into his weak point, its crit 1 - x2 for the head: ULTRAKILL's ReflectRevolver
      // DeliverDamage(weakPoint, power, critMultiplier 1), its enemies' GetHurt on a head; 4 a coin's power 2, 6 at 3...
      // the shot's own damage not in it - the "+ power / 4" is a charged or rail beam's, its altBeam's. Checked in its
      // code, 2026-10-21: ours was 3 for one coin)
      const FLOAT fUk = c.fPower * gunrules::REVOLVER.fHeadMul;
      const FLOAT fDamage = fUk * weapons::us_fDamageScale;
      const FLOAT fBefore = ((CLiveEntity *)penBest)->en_fHealth;
      const FLOAT3D vDir = (vBest - c.vPos).SafeNormalize();
      if (c.iChain >= 0) _ach[c.iChain].aulHit.push_back(penBest->en_ulID);
      Ricoshot(c);   // (before its beam hits, as there)
      {
        hitlog::From from("coin ricoshot");
        knockback::Next kb(10000.0f);
        pen->InflictDirectDamage(penBest, pen, DMT_BULLET, fDamage, vBest, vDir);
      }
      beams::FireFrom(vFrom, vBest, FALSE);
      feel::Play(feel::SND_REVOLVERHIT);
      // (the camera: a plain shot's ricochet not shaken - its damage dealt by the coin, its beam a fake one for the look
      // (refBeam: ReflectedBeamPoint, fake - no Shoot, no ExecuteHits); the alternative's goes on as the beam itself (its
      // altBeam), on an enemy 1 - its hitAmount over 1)
      if (c.bAltBeam) feel::ShakeUk(1.0f);
      // (no parry flash, no stop: ULTRAKILL's coin calls its ParryFlash only on an interruption - a weak point's
      // Breakable - and a beam's copy at a core, a rocket or a cannonball; the stop of every ricochet into an enemy was
      // the owner's of 2026-10-20, taken back 2026-10-26: "everything as in ULTRAKILL". A piercing copy's own hit stops,
      // 0.05 a hit, stay its beam's - PierceAlong, the rail's, the Sharpshooter's)
      _ctToEnemy++;
      _fLastDamage = fUk;
      CEntity *penAfter = physics::FindEntity(penBest->en_ulID);
      const FLOAT fAfter = penAfter != NULL && (penAfter->GetFlags() & ENF_ALIVE) ? ((CLiveEntity *)penAfter)->en_fHealth : 0.0f;
      strWhat.PrintF("at %s (%u) HEAD, %.2f m off, damage %.2f (ULTRAKILL's %.2f), health %.2f -> %.2f",
        penBest->GetClass()->ec_pdecDLLClass->dec_strName, penBest->en_ulID, fBest, fDamage, fUk, fBefore, fAfter);
    } else {
      // off anywhere: to the first wall that way
      FLOAT3D vDir((FLOAT)rand() / RAND_MAX - 0.5f, (FLOAT)rand() / RAND_MAX - 0.5f, (FLOAT)rand() / RAND_MAX - 0.5f);
      if (vDir.Length() < 0.01f) vDir = FLOAT3D(0, 1, 0);
      vDir.SafeNormalize();
      CCastRay cr(sweep::CastFrom(c.vPos), c.vPos, c.vPos + vDir * 1000.0f);
      cr.cr_ttHitModels = CCastRay::TT_NONE;
      cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
      raygrid::Cast(pwo, cr);
      if (c.iRail >= 0) rail::BeamFrom(pen, c.iRail, c.vPos, vDir, c.fDamage - 2.0f + c.fPower / 4.0f);
      else if (c.iSharp >= 0) {
        // (its copy that way all the same - its two more hits on one, its ricochets left)
        sharp::BeamFrom(pen, c.vPos, vDir, c.iSharp, Min(c.iSharpPerTarget + 2, c.bSharpAlt ? (INDEX)4 : (INDEX)3),
          c.bSharpAlt);
        c.iHits = 1;
      } else beams::FireFrom(vFrom, cr.cr_penHit != NULL ? cr.cr_vHit : c.vPos + vDir * 1000.0f, BeamKind(c));
      // (the grenade beam's copy: its explosion where it meets the world - none in the air)
      if (c.iNade >= 0 && cr.cr_penHit != NULL) NadeBlast(c, cr.cr_vHit - vDir * (0.5f * U));
      _ctAway++;
      strWhat = "off anywhere (nothing in sight)";
    }
  }
  HitSound(c.fPower);
  if (c.iChain >= 0) _ach[c.iChain].tmLast = tmNow;
  _strLast.PrintF("coin ricochet %s", strWhat.str_String);
  US_LOG(SB_TAG " %s\n", _strLast.str_String);
  // a second hit (its windows): again shortly, the same beam - else the coin is spent. Only a plain shot's (no beam of
  // its own sent on) and the Piercer's charged one's (Revolver Beam Super, splitcoinable): its ReflectRevolver's "hitTimes
  // > 0 && (altBeam == null | split)" - the alternative's beams, the Sharpshooter's, a railcannon's one hit more instead,
  // never two (the tester, 2026-11-21: "the alt Marksman splits the coins - it should make them piercing": ours split
  // them shot off with nothing in sight, or into a core). Its second whatever its first went at - another coin too (its
  // hitTimes taken down and looked at after the target, coin or not): four coins in their windows, one shot - three
  // beams on to the others, five off them (the owner, 2026-11-28: "they split into 2, they should into 5" - ours gave a
  // coin that sent its first on at a coin no second, so only the last one split)
  const BOOL bSplits = c.iRail < 0 && c.iSharp < 0 && !c.bAltBeam && !c.bAltSuper && c.iNade < 0;
  c.iHits--;
  if (c.iHits > 0 && bSplits) {
    c.tmNext = gametime::After(tmNow, SECOND);
    c.vHit = c.vPos;
    return;
  }
  c.bUsed = FALSE;
};

INDEX PunchTest(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fReach, FLOAT fRadius) {
  INDEX iBest = -1;
  FLOAT fBest = 1e9f;
  const FLOAT tmNow = Now();
  for (INDEX i = 0; i < MAX_COINS; i++) {
    const Coin &c = _ac[i];
    if (!c.bUsed || c.bDead || c.bShot || gametime::Since(tmNow, c.tmBorn) < 0.35f) continue;
    const FLOAT3D vTo = c.vPos - vFrom;
    const FLOAT fAlong = vTo % vDir;
    // (its sphere's near side within the reach)
    if (fAlong < 0.0f || fAlong > fReach + RADIUS * U) continue;
    // (its own sphere of 1 u and the punch's width)
    if ((vTo - vDir * fAlong).Length() > fRadius + RADIUS * U || fAlong >= fBest) continue;
    fBest = fAlong;
    iBest = i;
  }
  return iBest;
};

void Punch(INDEX iCoin, CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead) {
  if (iCoin < 0 || iCoin >= MAX_COINS || !_ac[iCoin].bUsed) return;
  Coin &c = _ac[iCoin];
  CWorld *pwo = pen->GetWorld();
  // the nearest enemy in sight, through its crit point (ULTRAKILL: no chain to keep out of here)
  CEntity *penBest = NULL;
  FLOAT3D vBest(0, 0, 0);
  FLOAT fBest = 1e9f;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (!(penE->GetFlags() & ENF_ALIVE) || !UsBody(penE)) continue;
    if (!UsEnemy(penE)) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    FLOAT3D vCrit;
    FLOAT fRadius;
    crit::Point(penE, vCrit, fRadius);
    const FLOAT f = (vCrit - c.vPos).Length();
    if (us_iCoinDebug == 4 && f <= us_fCoinReach) {
      CCastRay cr(NULL, c.vPos, vCrit);
      cr.cr_ttHitModels = CCastRay::TT_NONE;
      cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
      cr.cr_bPhysical = TRUE;
      pwo->CastRay(cr);
      US_LOG(SB_TAG " coin punch: %s (%u) %.1f m, its crit %.1f %.1f %.1f (its box %.1f..%.1f up)%s%s%s\n",
        penE->GetClass()->ec_pdecDLLClass->dec_strName, penE->en_ulID, f, vCrit(1), vCrit(2), vCrit(3), box.Min()(2),
        box.Max()(2), cr.cr_penHit != NULL ? " - in the way: " : " - clear",
        cr.cr_penHit != NULL ? cr.cr_penHit->GetClass()->ec_pdecDLLClass->dec_strName : "",
        cr.cr_penHit != NULL ? CTString(0, " %.1f m off the coin", cr.cr_fHitDistance).str_String : "");
    }
    if (f >= fBest || f > us_fCoinReach || !Clear(pen, c.vPos, vCrit)) continue;
    fBest = f;
    penBest = penE;
    vBest = vCrit;
  }
  FLOAT3D vTo, vBeam;   // the new coin's place, the beam's end
  BOOL bHit = FALSE, bAgain = TRUE;
  CTString strWhat;
  if (penBest != NULL) {
    const FLOAT fUk = c.fPower * gunrules::REVOLVER.fHeadMul;
    const FLOAT fDamage = fUk * weapons::us_fDamageScale;
    const FLOAT fBefore = ((CLiveEntity *)penBest)->en_fHealth;
    // (its Punchflection: FISTFUL OF DOLLAR 50, the coin a weapon of its own for ARSENAL)
    style::AddPoints(50, "fistfullofdollar", 2);
    style::SetHitter(3);
    {
      hitlog::From from("coin punched");
      knockback::Next kb(10000.0f);
      pen->InflictDirectDamage(penBest, pen, DMT_BULLET, fDamage, vBest, (vBest - c.vPos).SafeNormalize());
    }
    style::SetHitter(0);
    feel::Play(feel::SND_REVOLVERHIT);
    vTo = vBest;
    vBeam = vBest;
    bHit = TRUE;
    _fLastDamage = fUk;
    CEntity *penAfter = physics::FindEntity(penBest->en_ulID);
    const FLOAT fAfter = penAfter != NULL && (penAfter->GetFlags() & ENF_ALIVE) ? ((CLiveEntity *)penAfter)->en_fHealth : 0.0f;
    strWhat.PrintF("at %s (%u) HEAD, damage %.2f (ULTRAKILL's %.2f), health %.2f -> %.2f",
      penBest->GetClass()->ec_pdecDLLClass->dec_strName, penBest->en_ulID, fDamage, fUk, fBefore, fAfter);
  } else {
    // on along the view: the eyes' ray (ULTRAKILL's camera's, its reach infinite - ours as far as the world goes) to the
    // first wall, the new coin 1 u back from it along the view (its hit point less the way); none met - the sky: no new
    // coin, ULTRAKILL destroys it (Coin.Punchflection). Ours put one 1 km off along the view from the coin - over the
    // map: its flight's rays from no origin each tested against all the level's entities for its 5 s (the owner, 01.12:
    // "a coin punched into the sky drops the fps, as our rockets did"; PERF.md item 20)
    const FLOAT fFar = Max(1000.0f, sweep::WorldSpan(pwo));
    CCastRay cr(sweep::CastFrom(vEyes), vEyes, vEyes + vAhead * fFar);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
    raygrid::Cast(pwo, cr);
    if (cr.cr_penHit != NULL) {
      vBeam = cr.cr_vHit;
      vTo = cr.cr_vHit - vAhead * (1.0f * U);
      strWhat.PrintF("on along the view (no enemy in sight) to a wall %.2f m off the eyes", cr.cr_fHitDistance);
    } else {
      vBeam = c.vPos + vAhead * 1000.0f;
      bAgain = FALSE;
      strWhat = "on along the view (no enemy in sight) into the sky";
    }
  }
  beams::FireFrom(c.vPos, vBeam, FALSE);
  HitSound(c.fPower);
  _ctPunched++;
  if (!bAgain) {
    c.bUsed = FALSE;
    _strLast.PrintF("coin punched %s: no new coin, as ULTRAKILL's", strWhat.str_String);
    US_LOG(SB_TAG " %s\n", _strLast.str_String);
    return;
  }
  // there again: a new coin, a power more (to 5 unless it hit), tossed up
  const FLOAT fPower = c.fPower < 5.0f || bHit ? c.fPower + 1.0f : c.fPower;
  const FLOATmatrix3D mRot = c.mRot;
  memset(&c, 0, sizeof(c));
  c.bUsed = TRUE;
  c.vPos = vTo;
  c.vPosLast = vTo;
  c.vVel = -((CMovableEntity *)pen)->en_vGravityDir * (25.0f * U);
  c.mRot = mRot;
  c.tmBorn = Now();
  c.fPower = fPower;
  c.iHits = 1;
  c.iChain = -1;
  _strLast.PrintF("coin punched %s; a new coin there (%.2f %.2f %.2f), its power %.0f", strWhat.str_String, vTo(1),
    vTo(2), vTo(3), fPower);
  US_LOG(SB_TAG " %s\n", _strLast.str_String);
};

// its loops' loudness now (eased: Coins' OnStep)
static FLOAT _fSpinVol = 0.0f, _fChargeVol = 0.0f;

void OnStep(CEntity *pen) {
  const FLOAT dt = _pTimer->TickQuantum;
  // the charges come back (not while firing? - always: WeaponCharges charges every frame)
  _fCharge = Min(_fCharge + 25.0f * dt, 400.0f);
  if (us_bInfiniteCoins) _fCharge = 400.0f;
  if (pen == NULL) return;
  const FLOAT tmNow = Now();
  const FLOAT3D vUp = -((CMovableEntity *)pen)->en_vGravityDir;
  BOOL bSpinning = FALSE, bCharged = FALSE;
  const FLOAT3D vEar = aim::Seen(pen, FALSE).pl_PositionVector;
  FLOAT fSpinNear = 1e9f, fChargeNear = 1e9f;
  for (INDEX i = 0; i < MAX_COINS; i++) {
    Coin &c = _ac[i];
    if (!c.bUsed) continue;
    // (the time went back: a save loaded - gone; a test coin held may be born a moment ahead: its age below 0)
    if (tmNow < c.tmBorn - (c.bHeld ? 1.0f : 0.0f)) {
      c.bUsed = FALSE;
      continue;
    }
    if (c.bDead) {
      c.vPosLast = c.vPos;
      if (tmNow - c.tmDead > LIFE) c.bUsed = FALSE;
      continue;
    }
    c.vPosLast = c.vPos;
    if (c.bShot) {
      if (tmNow >= c.tmNext - 0.001f) Reflect(i, pen);
      continue;
    }
    if (c.bHeld) continue;
    const FLOAT fAge = tmNow - c.tmBorn;
    // its windows: two hits from 0.35 s (a flash) to 0.417 s, and from 1 s on (charged)
    if (fAge >= 0.35f && !c.bSplitSeen) {
      c.bSplitSeen = TRUE;
      c.iHits = 2;
      lights::Flash(c.vPos, 1.0f, 0.936f, 0.665f, 3.0f, 20.0f, lights::F_NONE, 0.0f, 0.5f);
      feel::PlayAt(feel::SND_COINFLIP, 0.5f, 1.25f);
    }
    if (fAge >= 0.417f && !c.bSplitOver) {
      c.bSplitOver = TRUE;
      c.iHits = 1;
    }
    if (fAge >= 1.0f && !c.bCharged) {
      c.bCharged = TRUE;
      c.iHits = 2;
    }
    if (fAge >= LIFE) {
      Break(c);
      continue;
    }
    // the flight: our gravity (V1's world's), a few steps a tick; after its first 0.1 s the first wall or floor breaks it
    const INDEX ctSteps = 4;
    const FLOAT h = dt / ctSteps;
    for (INDEX s = 0; s < ctSteps && !c.bDead; s++) {
      c.vVel -= vUp * (40.0f * U * h);
      const FLOAT3D vTo = c.vPos + c.vVel * h;
      if (gametime::Since(tmNow, c.tmBorn) + s * h >= SOLID_AFTER) {
        // (from the sectors it starts in - Sweep.h; none at all with both its ends out of the world, as the rockets' sweeps
        // (PERF.md item 17): a coin thrown off over the map at 100 u/s - its 4 rays a tick from no origin, each tested
        // against all the level's entities, 0.5-0.6 ms a tick for its 5 s on our PC, the Valley of the Kings' 2235 of them
        // - the owner's guard, 01.12; a laptop's 10-40 times that)
        BOOL bOut = FALSE;
        CEntity *penFrom = sweep::CastFromTo(c.vPos, vTo, bOut);
        if (!bOut) {
          CCastRay cr(penFrom, c.vPos, vTo);
          cr.cr_ttHitModels = CCastRay::TT_NONE;
          cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
          cr.cr_bPhysical = TRUE;
          raygrid::Cast(pen->GetWorld(), cr);
          if (cr.cr_penHit != NULL) {
            c.vPos = c.vPos + (vTo - c.vPos).SafeNormalize() * Max(cr.cr_fHitDistance - 0.02f, 0.0f);
            Break(c);
            break;
          }
        }
      }
      c.vPos = vTo;
    }
    if (!c.bDead) {
      bSpinning = TRUE;
      if (c.bCharged) bCharged = TRUE;
      // (the nearest one's distance: its sounds are on it, there - quieter as it goes off)
      const FLOAT fD = (c.vPos - vEar).Length();
      fSpinNear = Min(fSpinNear, fD);
      if (c.bCharged) fChargeNear = Min(fChargeNear, fD);
    }
  }
  // its sounds while it flies: the spin (0.1, looping), the charge's hum (0.25, pitch 2) once charged - on the coin in
  // ULTRAKILL, so ours by the nearest one's distance (full to 3 m, none by 35), in fast and out over a third of a second
  // (the owner: "the coin's sound loops at its end - cuts the ears; a fade at its end")
  const FLOAT fWantSpin = bSpinning ? Clamp(1.0f - (fSpinNear - 3.0f) / 32.0f, 0.0f, 1.0f) : 0.0f;
  const FLOAT fWantCharge = bCharged ? Clamp(1.0f - (fChargeNear - 3.0f) / 32.0f, 0.0f, 1.0f) : 0.0f;
  _fSpinVol = fWantSpin > _fSpinVol ? Min(_fSpinVol + dt * 10.0f, fWantSpin) : Max(_fSpinVol - dt * 3.0f, fWantSpin);
  _fChargeVol = fWantCharge > _fChargeVol ? Min(_fChargeVol + dt * 10.0f, fWantCharge) : Max(_fChargeVol - dt * 3.0f, fWantCharge);
  feel::Loop(feel::SND_COINSPIN, _fSpinVol > 0.01f);
  feel::Loop(feel::SND_COINCHARGE, _fChargeVol > 0.01f);
  feel::Tune(feel::SND_COINSPIN, _fSpinVol, 1.0f);
  feel::Tune(feel::SND_COINCHARGE, _fChargeVol, 1.0f);
};

// --- the picture
static usmd::Model _mdl;

// D-025: the square of Sam's picture round a point on the screen read for its light - GL's place of it (from the bottom
// left); FALSE - too near the edge
static const INDEX SIDE = 15;
static BOOL SquareAround(CDrawPort *pdp, FLOAT fX, FLOAT fY, int &iX, int &iY) {
  if (fX < SIDE || fY < SIDE || fX >= pdp->GetWidth() - SIDE || fY >= pdp->GetHeight() - SIDE) return FALSE;
  iX = pdp->dp_MinI + (int)fX - SIDE / 2;
  iY = pdp->dp_Raster->ra_Height - 1 - (pdp->dp_MinJ + pdp->GetHeight() - (int)fY) - SIDE / 2;
  return TRUE;
};

// D-025: the light of Sam's picture around a point on the screen (the world just drawn): a gain and a tint
static BOOL LightAround(CDrawPort *pdp, FLOAT fX, FLOAT fY, FLOAT afLight[3]) {
  int iX, iY;
  if (!SquareAround(pdp, fX, fY, iX, iY)) return FALSE;
  unsigned char aub[SIDE * SIDE * 4];
  if (!vmdraw::ReadRGBA(iX, iY, SIDE, SIDE, aub)) return FALSE;
  FLOAT af[3] = { 0, 0, 0 };
  for (INDEX i = 0; i < SIDE * SIDE; i++) for (INDEX k = 0; k < 3; k++) af[k] += aub[i * 4 + k];
  for (INDEX k = 0; k < 3; k++) af[k] /= 255.0f * SIDE * SIDE;
  const FLOAT fLum = (af[0] + af[1] + af[2]) / 3.0f;
  // (SeriousBridge GlDraw's way: a gain clamp(lum / 0.40, 0.22, 1.25), half the tint)
  const FLOAT fGain = Clamp(fLum / 0.40f, 0.22f, 1.25f);
  for (INDEX k = 0; k < 3; k++) afLight[k] = fGain * (0.5f + 0.5f * (fLum > 0.001f ? af[k] / fLum : 1.0f));
  return TRUE;
};

static ULONG _ctDrawn = 0;
static FLOAT _fLastGain = -1.0f;

// Its trail: a point where it's drawn every 0.1 u it goes, each fading over 0.5 s - a ribbon facing the view, narrowing
// and fading from the coin back, blended over the world in its depth, lit as the coin is (D-025). us_iUkLooks: its
// TrailRenderer's own - the shared Additive (particles::TrailAdded), its width's curve smooth (its keys' slopes 0).
static ULONG _ctTrailDrawn = 0;

static void Trail(Coin &c, CAnyProjection3D &aprC, const float *afProj, const float *afRange, const FLOAT3D &vAt,
  const FLOAT *afLight) {
  const DOUBLE tmNow = gametime::Drawn();
  // (us_iUkLooks: its width's curve smooth, its alpha straight, both along its way from the coin to its oldest point - not by
  // age: measured on ULTRAKILL's own frames 2026-12-03, 0.10 and 0.15 s after the throw)
  if (particles::us_iUkLooks) {
    static const FLOAT afHead[4] = { 1.0f, 1.0f, 1.0f, 0.4902f }, afTail[4] = { 1.0f, 1.0f, 1.0f, 0.0f };
    c.trUk.Draw(aprC, afProj, afRange, vAt, tmNow, TRAIL_TIME, TRAIL_WIDTH, TRUE, afHead, afTail);
    _ctTrailDrawn++;
    return;
  }
  // (the time went back: a save loaded - none)
  if (c.ctTrail > 0 && c.atmTrail[(c.iTrailNext + TRAIL_MAX - 1) % TRAIL_MAX] > tmNow + 0.001) c.ctTrail = 0;
  const FLOAT3D *pvLast = c.ctTrail > 0 ? &c.avTrail[(c.iTrailNext + TRAIL_MAX - 1) % TRAIL_MAX] : NULL;
  if (pvLast == NULL || (vAt - *pvLast).Length() >= TRAIL_STEP * U) {
    c.avTrail[c.iTrailNext] = vAt;
    c.atmTrail[c.iTrailNext] = tmNow;
    c.iTrailNext = (c.iTrailNext + 1) % TRAIL_MAX;
    c.ctTrail = Min(c.ctTrail + 1, TRAIL_MAX);
  }
  // the points still alive, the oldest first, the coin itself last
  FLOAT3D av[TRAIL_MAX + 1];
  FLOAT af[TRAIL_MAX + 1];
  INDEX ct = 0;
  for (INDEX k = c.ctTrail; k >= 1; k--) {
    const INDEX j = (c.iTrailNext + TRAIL_MAX - k) % TRAIL_MAX;
    const FLOAT fAge = (FLOAT)((tmNow - c.atmTrail[j]) / TRAIL_TIME);
    if (fAge >= 1.0f) continue;
    aprC->PreClip(c.avTrail[j], av[ct]);
    af[ct] = Clamp(fAge, 0.0f, 1.0f);
    ct++;
  }
  aprC->PreClip(vAt, av[ct]);
  af[ct] = 0.0f;
  ct++;
  if (ct < 2) return;
  float afPos[(TRAIL_MAX + 1) * 2 * 3];
  float afUV[(TRAIL_MAX + 1) * 2 * 2];
  UBYTE aubCol[(TRAIL_MAX + 1) * 2 * 4];
  unsigned int auIdx[TRAIL_MAX * 6];
  for (INDEX k = 0; k < ct; k++) {
    // (across the way it goes and the line of sight)
    const FLOAT3D vAlong = av[Min(k + 1, ct - 1)] - av[Max(k - 1, (INDEX)0)];
    FLOAT3D vSide = vAlong * av[k];
    if (vSide.Length() < 1e-6f) vSide = FLOAT3D(1, 0, 0);
    vSide.SafeNormalize();
    const FLOAT fLeft = 1.0f - af[k];
    vSide *= TRAIL_WIDTH * 0.5f * U * fLeft;
    for (INDEX s = 0; s < 2; s++) {
      const FLOAT3D v = s == 0 ? av[k] - vSide : av[k] + vSide;
      const INDEX n = k * 2 + s;
      afPos[n * 3] = v(1);
      afPos[n * 3 + 1] = v(2);
      afPos[n * 3 + 2] = v(3);
      afUV[n * 2] = afUV[n * 2 + 1] = 0.0f;
      for (INDEX q = 0; q < 3; q++) aubCol[n * 4 + q] = (UBYTE)Clamp(afLight[q] * 255.0f, 0.0f, 255.0f);
      aubCol[n * 4 + 3] = (UBYTE)Clamp(TRAIL_ALPHA * fLeft * 255.0f, 0.0f, 255.0f);
    }
  }
  INDEX ctI = 0;
  for (INDEX k = 0; k + 1 < ct; k++) {
    const unsigned int a = k * 2, b = a + 1, c2 = a + 2, d = a + 3;
    auIdx[ctI++] = a; auIdx[ctI++] = c2; auIdx[ctI++] = b;
    auIdx[ctI++] = b; auIdx[ctI++] = c2; auIdx[ctI++] = d;
  }
  vmdraw::DrawWorld(afProj, afRange, 0, afPos, afUV, aubCol, ct * 2, auIdx, ctI, 2);
  _ctTrailDrawn++;
};

void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (!us_bCoins || pdp == NULL || penViewer == NULL) return;
  BOOL bAny = FALSE;
  for (INDEX i = 0; i < MAX_COINS && !bAny; i++) bAny = _ac[i].bUsed;
  if (!bAny) return;
  if (!_mdl.bTried) usmd::Load(_mdl, "Coin.usmd", "coin");
  if (!_mdl.bOk || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL || !apr.IsPerspective()) return;
  // the view as Sam's world was drawn in (its object at the origin), the depth as the world's
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  // (the depth as the world's: Sam draws it in the buffer's first 0.9 with a sky or without - measured 2026-10-19 in Sand
  // Canyon and the Tomb of Ramses, no sky: 0.823 for a floor 2.19 m off - the Tomb's coins and stains were behind it all)
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  // Sam's own projection for his models in this view: what our triangles go through, so his depth buffer hides them
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  usmd::Texture(_mdl);
  const INDEX ctV = (INDEX)_mdl.afPos.size() / 3;
  const FLOAT fLerp = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  std::vector<float> afView(ctV * 3);
  std::vector<UBYTE> aubCol(ctV * 4);
  for (INDEX i = 0; i < MAX_COINS; i++) {
    Coin &c = _ac[i];
    if (!c.bUsed || (c.bShot && c.iHits <= 0)) continue;
    // (lit by what's around it on the screen; off the screen: as it was last)
    // (between where it was as the tick began and where it is: smooth at any frame rate)
    const FLOAT3D vAt = Lerp(c.vPosLast, c.vPos, fLerp);
    FLOAT3D vScreen;
    aprC->ProjectCoordinate(vAt, vScreen);
    FLOAT afLight[3] = { 1, 1, 1 };
    if (vScreen(3) < 0.0f && particles::Async()) {
      // (without the stall: its last ask's answer once come; asked again as the frame's reads allow - its first at once)
      if (c.ulAsk != 0) {
        UBYTE aub[SIDE * SIDE * 4];
        const int iAnswer = vmdraw::AsyncResult(c.ulAsk, aub, sizeof(aub));
        if (iAnswer != 0) c.ulAsk = 0;
        if (iAnswer > 0) {
          particles::LightOfPixels(aub, SIDE * SIDE, c.afLight);
          c.bLit = TRUE;
        }
      }
      int iX, iY;
      if (c.ulAsk == 0 && (!c.bLit || particles::TakeRead()) && SquareAround(pdp, vScreen(1), vScreen(2), iX, iY)) {
        c.ulAsk = vmdraw::AsyncRead(iX, iY, SIDE, SIDE);
      }
      if (c.bLit) for (INDEX k = 0; k < 3; k++) afLight[k] = c.afLight[k];
      else afLight[0] = afLight[1] = afLight[2] = Max(_fLastGain, 0.22f);
    } else if (vScreen(3) < 0.0f && c.bLit && !particles::TakeRead()) {
      for (INDEX k = 0; k < 3; k++) afLight[k] = c.afLight[k];
    } else if (vScreen(3) < 0.0f && !LightAround(pdp, vScreen(1), vScreen(2), afLight)) {
      afLight[0] = afLight[1] = afLight[2] = Max(_fLastGain, 0.22f);
    } else if (vScreen(3) < 0.0f) {
      for (INDEX k = 0; k < 3; k++) c.afLight[k] = afLight[k];
      c.bLit = TRUE;
    }
    _fLastGain = (afLight[0] + afLight[1] + afLight[2]) / 3.0f;
    // (a broken one dull)
    const FLOAT fDull = c.bDead ? 0.45f : 1.0f;
    for (INDEX v = 0; v < ctV; v++) {
      const FLOAT3D vLocal(_mdl.afPos[v * 3], _mdl.afPos[v * 3 + 1], _mdl.afPos[v * 3 + 2]);
      const FLOAT3D vWorld = vAt + (vLocal * U) * c.mRot;
      FLOAT3D vView;
      aprC->PreClip(vWorld, vView);
      afView[v * 3] = vView(1);
      afView[v * 3 + 1] = vView(2);
      afView[v * 3 + 2] = vView(3);
      for (INDEX k = 0; k < 3; k++) aubCol[v * 4 + k] = (UBYTE)Clamp(afLight[k] * fDull * 255.0f, 0.0f, 255.0f);
      aubCol[v * 4 + 3] = 255;
    }
    if (us_iCoinDebug == 1) {
      us_iCoinDebug = 0;
      FLOAT3D vC;
      aprC->PreClip(c.vPos, vC);
      US_LOG(SB_TAG " coin draw: at %.2f %.2f %.2f m, view %.3f %.3f %.3f, screen %.1f %.1f %.3f; proj %g %g %g %g / %g %g %g %g / "
        "%g %g %g %g / %g %g %g %g; depth range %g..%g; viewport %dx%d\n", c.vPos(1), c.vPos(2), c.vPos(3), vC(1), vC(2), vC(3),
        vScreen(1), vScreen(2), vScreen(3), afProj[0], afProj[1], afProj[2], afProj[3], afProj[4], afProj[5], afProj[6],
        afProj[7], afProj[8], afProj[9], afProj[10], afProj[11], afProj[12], afProj[13], afProj[14], afProj[15], afRange[0],
        afRange[1], pdp->GetWidth(), pdp->GetHeight());
    }
    const float afNoDepth[2] = { 0.0f, 0.0f };
    vmdraw::DrawWorld(afProj, us_iCoinDebug == 2 ? afNoDepth : afRange, _mdl.uGL, &afView[0], &_mdl.afUV[0], &aubCol[0], ctV,
      &_mdl.auIdx[0], (int)_mdl.auIdx.size());
    _ctDrawn++;
    if (!c.bDead) Trail(c, aprC, afProj, afRange, vAt, afLight);
    const FLOAT fAge = Now() - c.tmBorn;
    const unsigned int uGlow = viewmodel::TextureGL("muzzleflash.tga");
    // its CoinFlash (us_iUkLooks), from 0.35 s for 0.5 s (its RemoveOnTime): the star 0.32 x 2 x 2 = 1.28 u, turned any way,
    // shrinking and fading 1 a second, blended by its alpha (Sprites/Default). Its CoinCharge from 1 s on shows nothing - its
    // sprite and particles are off in the prefab, its sound alone; ULTRAKILL's frames the same (2026-12-03)
    if (particles::us_iUkLooks) {
      // (as drawn, between the ticks: it shrinks every frame)
      const FLOAT fUk = gametime::Age(c.tmBorn);
      if (!c.bDead && !c.bShot && uGlow != 0 && fUk >= 0.35f && fUk < 0.85f) {
        if (c.fStarTurn == 0.0f) c.fStarTurn = 1.0f + 359.0f * rand() / (FLOAT)RAND_MAX;
        const FLOAT fLeft = 1.0f - (fUk - 0.35f);
        const FLOAT r = 0.32f * 2.0f * 2.0f * 0.5f * U * fLeft;
        const FLOAT fC = Cos(c.fStarTurn) * r, fS = Sin(c.fStarTurn) * r;
        FLOAT3D vC;
        aprC->PreClip(vAt, vC);
        static const FLOAT afX[4] = { -1, 1, -1, 1 }, afY[4] = { -1, -1, 1, 1 };
        float afG[12];
        for (INDEX k = 0; k < 4; k++) {
          afG[k * 3] = vC(1) + afX[k] * fC - afY[k] * fS;
          afG[k * 3 + 1] = vC(2) + afX[k] * fS + afY[k] * fC;
          afG[k * 3 + 2] = vC(3);
        }
        const float afGUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
        const UBYTE a = (UBYTE)Clamp(fLeft * 255.0f, 0.0f, 255.0f);
        const UBYTE aubG[16] = { 255, 255, 255, a,  255, 255, 255, a,  255, 255, 255, a,  255, 255, 255, a };
        const unsigned int auG[6] = { 0, 1, 2, 2, 1, 3 };
        vmdraw::DrawWorld(afProj, afRange, uGlow, afG, afGUV, aubG, 4, auG, 6, 2);
      }
      continue;
    }
    // (as it was: the flash of its split window (0.35..0.417 s, white, 1.5 u, fading), a glow from 1 s on (yellow, pulsing) -
    // shining by itself, the gun's muzzle flash sprite)
    if (!c.bDead && !c.bShot && uGlow != 0 && (fAge >= 0.35f && fAge < 0.417f || fAge >= 1.0f)) {
      const BOOL bSplit = fAge < 0.417f;
      const FLOAT fSize = (bSplit ? 1.5f * (1.0f - (fAge - 0.35f) / 0.067f * 0.5f) : 0.6f + 0.15f * Sin(fAge * 720.0f)) * U * 0.5f;
      FLOAT3D vC;
      aprC->PreClip(vAt, vC);
      const float afG[12] = { vC(1) - fSize, vC(2) - fSize, vC(3),  vC(1) + fSize, vC(2) - fSize, vC(3),
        vC(1) - fSize, vC(2) + fSize, vC(3),  vC(1) + fSize, vC(2) + fSize, vC(3) };
      const float afGUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
      const UBYTE r = 255, g = bSplit ? 255 : 220, b = bSplit ? 255 : 90, a = bSplit ? 255 : 160;
      const UBYTE aubG[16] = { r, g, b, a,  r, g, b, a,  r, g, b, a,  r, g, b, a };
      const unsigned int auG[6] = { 0, 1, 2, 2, 1, 3 };
      vmdraw::DrawWorld(afProj, afRange, uGlow, afG, afGUV, aubG, 4, auG, 6, 1);
    }
  }
  vmdraw::End();
};

// (its models read ahead - a world's load, Main's US_OnWorldLoad: their first use read them then, a hitch)
void Preload(void) {
  if (!_mdl.bTried) usmd::Load(_mdl, "Coin.usmd", "coin");
};

void Reset(void) {
  for (INDEX i = 0; i < MAX_COINS; i++) _ac[i].bUsed = FALSE;
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(_ach); i++) _ach[i].bUsed = FALSE;
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(_aarr); i++) _aarr[i].bUsed = FALSE;
  _fCharge = 400.0f;
  _tmThrown = -1.0f;
  feel::Loop(feel::SND_COINSPIN, FALSE);
  feel::Loop(feel::SND_COINCHARGE, FALSE);
  _fSpinVol = _fChargeVol = 0.0f;
};

void TestPlace(CEntity *pen, const char *strArgs) {
  FLOAT fDist = 3.0f, fAge = 0.5f, fUp = 0.0f;
  char strHold[16] = "";
  if (pen == NULL) return;
  // ("clear": none left - a held one hangs on for good)
  if (strcmp(strArgs, "clear") == 0) {
    for (INDEX i = 0; i < MAX_COINS; i++) _ac[i].bUsed = FALSE;
    US_LOG(SB_TAG " test coin: all cleared\n");
    return;
  }
  // ("<m ahead> <s old> [hold|free] [m up]" - up: off the view's line, a railcoin's coin before the face)
  sscanf(strArgs, "%f %f %15s %f", &fDist, &fAge, strHold, &fUp);
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  INDEX iFree = 0;
  for (INDEX i = 0; i < MAX_COINS; i++) if (!_ac[i].bUsed) { iFree = i; break; }
  Coin &c = _ac[iFree];
  memset(&c, 0, sizeof(c));
  c.bUsed = TRUE;
  c.vPos = plView.pl_PositionVector + FLOAT3D(0, 0, -1) * m * fDist + FLOAT3D(0, fUp, 0);
  c.vPosLast = c.vPos;
  c.mRot = m;
  c.tmBorn = Now() - fAge;
  c.fPower = 2.0f;
  c.iHits = 1;
  c.iChain = -1;
  // (its windows as at that age)
  c.bSplitSeen = fAge >= 0.35f;
  c.bSplitOver = fAge >= 0.417f;
  c.bCharged = fAge >= 1.0f;
  if (c.bCharged || (c.bSplitSeen && !c.bSplitOver)) c.iHits = 2;
  c.bHeld = strcmp(strHold, "hold") == 0;
  US_LOG(SB_TAG " test coin: %.1f m ahead, %.2f s old%s\n", fDist, fAge, c.bHeld ? ", held" : "");
};

INDEX HitsNow(INDEX iCoin) {
  return iCoin >= 0 && iCoin < MAX_COINS && _ac[iCoin].bUsed ? _ac[iCoin].iHits : 0;
};

BOOL AimAssist(CEntity *pen, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fRadius, FLOAT3D &vPos) {
  FLOAT fBest = 1e9f;
  BOOL bFound = FALSE;
  const FLOAT tmNow = Now();
  for (INDEX i = 0; i < MAX_COINS; i++) {
    const Coin &c = _ac[i];
    // (one its colliders are on for - its first 0.1 s they're off, its SphereCastAll doesn't see it)
    if (!c.bUsed || c.bDead || c.bShot || gametime::Since(tmNow, c.tmBorn) < SOLID_AFTER) continue;
    const FLOAT3D vTo = c.vPos - vFrom;
    const FLOAT fAlong = vTo % vDir;
    if (fAlong <= 0.0f || fAlong >= fBest) continue;
    if ((vTo - vDir * fAlong).Length() > fRadius + SPHERE * U || !Clear(pen, vFrom, c.vPos)) continue;
    fBest = fAlong;
    vPos = c.vPos;
    bFound = TRUE;
  }
  return bFound;
};

INDEX Zappable(const FLOAT3D &vFrom, FLOAT fR, FLOAT3D *avAt, INDEX ctMax) {
  const FLOAT tmNow = _pTimer->CurrentTick();
  INDEX ct = 0;
  for (INDEX i = 0; i < MAX_COINS && ct < ctMax; i++) {
    Coin &c = _ac[i];
    if (!c.bUsed || c.bDead || c.bShot) continue;
    if (c.tmZapped > 0.0f && tmNow >= c.tmZapped && tmNow - c.tmZapped < 1.25f) continue;
    if ((c.vPos - vFrom).Length() > fR) continue;
    c.tmZapped = tmNow;
    avAt[ct++] = c.vPos;
  }
  return ct;
};

BOOL Touching(const FLOAT3D &a, const FLOAT3D &b, FLOAT fR, FLOAT3D &vAt) {
  FLOAT3D vDir = b - a;
  const FLOAT fLen = vDir.Length();
  if (fLen > 1e-5f) vDir /= fLen;
  for (INDEX i = 0; i < MAX_COINS; i++) {
    const Coin &c = _ac[i];
    if (!c.bUsed || c.bDead || c.bShot) continue;
    const FLOAT fAlong = fLen > 1e-5f ? Clamp((c.vPos - a) % vDir, 0.0f, fLen) : 0.0f;
    if ((a + vDir * fAlong - c.vPos).Length() <= fR) {
      vAt = c.vPos;
      return TRUE;
    }
  }
  return FALSE;
};

BOOL Newest(FLOAT3D &vPos) {
  FLOAT tmBest = -1.0f;
  for (INDEX i = 0; i < MAX_COINS; i++) {
    const Coin &c = _ac[i];
    if (!c.bUsed || c.bDead || c.bShot || c.tmBorn < tmBest) continue;
    tmBest = c.tmBorn;
    // (where it'll be by the shot: a tick on)
    vPos = c.vPos + c.vVel * _pTimer->TickQuantum;
  }
  return tmBest >= 0.0f;
};

CTString Status(void) {
  INDEX ctLive = 0, ctDead = 0;
  for (INDEX i = 0; i < MAX_COINS; i++) {
    if (!_ac[i].bUsed) continue;
    if (_ac[i].bDead) ctDead++; else ctLive++;
  }
  return CTString(0, "coins %s: %.2f charges, %d flying, %d broken lying; %u thrown, %u shot, ricochets %u to coins (%u dead, %u added "
    "on the way) %u to explosives %u to enemies %u away, %u broken; last damage %.2f; drawn %u (light %.2f), trails %u; model %s; "
    "last: %s", us_bCoins ? "on" : "off",
    _fCharge / 100.0f, ctLive, ctDead, _ctThrown, _ctShot, _ctToCoin, _ctDead, _ctAdded, _ctToBoom, _ctToEnemy, _ctAway, _ctBroken, _fLastDamage,
    _ctDrawn, _fLastGain, _ctTrailDrawn, !_mdl.bTried ? "not loaded yet" : _mdl.bOk ? "loaded" : "MISSING", _strLast.str_String);
};

}; // namespace

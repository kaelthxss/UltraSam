/* UltraSam - Sam's enemies' shots we fly. See EnemyShots.h. */
#include "StdH.h"
#include "EnemyShots.h"
#include "RayGrid.h"
#include "Player.h"
#include "Physics.h"
#include "HitLog.h"
#include "Knockback.h"
#include "Fist.h"
#include "Blast.h"
#include "Particles.h"
#include "VmDraw.h"
#include "UsMove.h"
#include "SBridge.h"
#include <Extras/XGizmo/Objects/StructPtr.h>
#include <vector>

namespace enemyshots {

INDEX us_bScorpShots = TRUE;
// (the owner, 2026-11-28, trying them: "the speed twice more" - 120 at first, twice the blue Biomech's laser's 60; then
// 2026-11-29: "25% faster still" - 240 dodged by walking from afar)
FLOAT us_fScorpShotSpeed = 300.0f;
// (the owner, 2026-11-29: "a smaller fan" - with Sam's own, a point within 10 m of his body at 250 m, up to 2.3 degrees
// off, they missed him standing still from afar: Sam's jitter scaled, 1 his own, 0 all at his body)
FLOAT us_fScorpShotSpread = 0.4f;
// (the owner, 2026-11-28: "a bit thicker, a longer tail, yellow to orange" - the players' eyes know the usual shots, this
// one's new: 0.18 m and 3 m were hard to see)
FLOAT us_fScorpShotWidth = 0.26f;
FLOAT us_fScorpShotLength = 5.0f;
// (its tip red-hot and a coin's trail behind it since - the owner's: "from the front you can't tell what flies at you")
FLOAT us_fScorpShotTip = 0.3f;
INDEX us_bScorpShotStreak = FALSE;
// a thrown coin's TrailRenderer (Coins.cpp, its prefab's): 0.5 s long, 0.2 u wide at it narrowing to nothing, white at
// 0.49 fading out
static const FLOAT TRAIL_TIME = 0.5f, TRAIL_WIDTH = 0.2f, TRAIL_ALPHA = 0.49f;

// Sam's CBullet (Bullet.es, class 502): its owner, its damage, the point it's cast at (its jitter in it)
static const ULONG BULLET_OWNER = (502UL << 8) | 1;
static const ULONG BULLET_DAMAGE = (502UL << 8) | 2;
static const ULONG BULLET_TARGET = (502UL << 8) | 3;
static const ULONG BULLET_TARGET_COPY = (502UL << 8) | 4;   // the point before the jitter: his body's line at 250 m
static const FLOAT BULLET_RANGE = 250.0f;   // m: the Scorpman's FireBullet - CalcTarget(m_penEnemy, 250)
static const FLOAT SHOT_R = 0.1f;           // m: the boxes it meets grown by this (its streak's half-width or so)
static const INDEX SHOTS_MAX = 512;

struct Shot {
  ULONG ulID;
  CEntityPointer penSender;
  FLOAT3D vPos, vPrev, vVel, vStart;
  FLOAT fDamage;          // Sam's, on the player
  FLOAT tmEnd;            // its way's end (250 m)
  BOOL bParried;
  FLOAT fDirect, fBlast;  // parried: on an enemy it hits (Sam's health); its explosion where it ends (ULTRAKILL's)
  BOOL bFlewOn;           // through a whole step once, met nothing (counted)
};
static std::vector<Shot> _ash;
static ULONG _ulNext = 1;
static ULONG _ctFired = 0, _ctHitHim = 0, _ctWorld = 0, _ctGone = 0, _ctParried = 0, _ctHitEnemies = 0, _ctBlasts = 0;
// (shots that flew a whole step and on - a flying thing's, never a hitscan's: at 300 m/s one's two ticks in the air from
// 30 m, too short to be seen flying by a look every 0.5 s - 02.12's scorpshots, "flying at most 0")
static ULONG _ctFlewOn = 0;
static ULONG _ctParriedNear = 0;     // parried, its gun within its step of him (Parry)
static FLOAT _fParriedGunOff = -1.0f;
static CTString _strLast = "none";
// (where parried ones burst lately - the style's FRIENDLY FIRE: their hits and blasts)
struct Mark { FLOAT3D v; FLOAT tm; };
static std::vector<Mark> _amk;

static FLOAT Now(void) { return _pTimer->CurrentTick(); };

// ---- Sam's bullet, the scorpion's: ours instead

typedef void (CEntity::*CLaunchBullet)(BOOL, BOOL, BOOL);
static CLaunchBullet _pLaunchBullet = NULL;
static BOOL _bHooked = FALSE;
static const char *const SYM_LAUNCH_BULLET = "?LaunchBullet@CBullet@@QAEXHHH@Z";

static void Add(CEntity *penSender, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fDamage) {
  Shot s;
  s.ulID = _ulNext++;
  s.penSender = penSender;
  s.vPos = s.vPrev = s.vStart = vFrom;
  const FLOAT fSpeed = Max(us_fScorpShotSpeed, 1.0f);
  s.vVel = vDir * fSpeed;
  s.fDamage = fDamage;
  s.tmEnd = Now() + BULLET_RANGE / fSpeed;
  s.bParried = FALSE;
  s.fDirect = s.fBlast = 0.0f;
  s.bFlewOn = FALSE;
  if ((INDEX)_ash.size() >= SHOTS_MAX) _ash.erase(_ash.begin());
  _ash.push_back(s);
  _ctFired++;
};

// A bullet about to be cast: a scorpion's - ours flies instead (TRUE: taken, Sam's ray not cast)
static BOOL Take(CEntity *penBullet) {
  if (!us_bScorpShots || penBullet == NULL) return FALSE;
  CEntity *penOwner = player::PropEntity(penBullet, BULLET_OWNER);
  if (penOwner == NULL || !IsOfClass(penOwner, "Scorpman")) return FALSE;
  const FLOAT *pfDamage = (const FLOAT *)player::Prop(penBullet, BULLET_DAMAGE);
  const FLOAT3D *pvTarget = (const FLOAT3D *)player::Prop(penBullet, BULLET_TARGET);
  if (pfDamage == NULL || pvTarget == NULL) return FALSE;
  const FLOAT3D vFrom = penBullet->GetPlacement().pl_PositionVector;
  // (Sam's jitter - CalcJitterTarget(10) off CalcTarget's point - scaled by us_fScorpShotSpread: the fan narrower, its
  // randomness Sam's)
  const FLOAT3D *pvAim = (const FLOAT3D *)player::Prop(penBullet, BULLET_TARGET_COPY);
  FLOAT3D vTarget = *pvTarget;
  if (pvAim != NULL) vTarget = *pvAim + (*pvTarget - *pvAim) * Max(us_fScorpShotSpread, 0.0f);
  FLOAT3D vDir = vTarget - vFrom;
  if (vDir.Length() < 0.001f) return FALSE;
  vDir.SafeNormalize();
  // (its damage Sam's: his GetSeriousDamageMultiplier of an enemy is 1 - a player's Serious Damage alone)
  Add(penOwner, vFrom, vDir, *pfDamage);
  return TRUE;
};

class CBulletHook : public CEntity {
public:
  void P_LaunchBullet(BOOL bSound, BOOL bTrail, BOOL bHitFX) {
    if (Take(this)) return;
    (this->*_pLaunchBullet)(bSound, bTrail, bHitFX);
  };
};

BOOL Init(void) {
  StructPtr ptr(ClassicsCore_GetEntitiesSymbol(SYM_LAUNCH_BULLET));
  if (ptr.iAddress == NULL) {
    CPrintF(SB_TAG " (CBullet::LaunchBullet isn't in the Entities library: the scorpions keep Sam's hitscan)\n");
    return FALSE;
  }
  _pLaunchBullet = ptr(CLaunchBullet());
  HFuncPatch hPatch = CreatePatch(_pLaunchBullet, &CBulletHook::P_LaunchBullet, "UltraSam: CBullet::LaunchBullet()");
  _bHooked = hPatch != NULL && hPatch->IsPatched();
  US_LOG_PROBLEM(!_bHooked, SB_TAG " CBullet::LaunchBullet: %s\n", _bHooked ? "patched - the scorpions' shots fly" :
    "NOT patched - the scorpions keep Sam's hitscan");
  return _bHooked;
};

// ---- their flight

// Where the line from vFrom along vDir (a unit) first meets the box of pen grown by fR, within fMax: TRUE and its distance
// (0 from inside it).
static BOOL BoxAlong(CEntity *pen, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fMax, FLOAT fR, FLOAT &fAt) {
  FLOATaabbox3D box;
  pen->GetBoundingBox(box);
  FLOAT fIn = 0.0f, fOut = fMax;
  for (INDEX k = 1; k <= 3; k++) {
    const FLOAT fLo = box.Min()(k) - fR, fHi = box.Max()(k) + fR;
    if (Abs(vDir(k)) < 1e-6f) {
      if (vFrom(k) < fLo || vFrom(k) > fHi) return FALSE;
      continue;
    }
    FLOAT t0 = (fLo - vFrom(k)) / vDir(k), t1 = (fHi - vFrom(k)) / vDir(k);
    if (t0 > t1) Swap(t0, t1);
    fIn = Max(fIn, t0);
    fOut = Min(fOut, t1);
    if (fIn > fOut) return FALSE;
  }
  fAt = fIn;
  return TRUE;
};

static void MarkParried(const FLOAT3D &v) {
  if (_amk.size() >= 64) _amk.erase(_amk.begin());
  Mark mk = { v, Now() };
  _amk.push_back(mk);
};

void OnStep(CEntity *penPlayer) {
  for (INDEX k = (INDEX)_amk.size() - 1; k >= 0; k--) {
    if (Now() - _amk[k].tm > _pTimer->TickQuantum * 1.5f || Now() < _amk[k].tm) _amk.erase(_amk.begin() + k);
  }
  if (_ash.empty() || penPlayer == NULL) return;
  CWorld *pwo = penPlayer->GetWorld();
  const FLOAT dt = _pTimer->TickQuantum;
  for (INDEX i = (INDEX)_ash.size() - 1; i >= 0; i--) {
    Shot &s = _ash[i];
    s.vPrev = s.vPos;
    // (its way's end; the time gone back - a save loaded: gone)
    if (Now() >= s.tmEnd || s.tmEnd - Now() > BULLET_RANGE) {
      _ctGone++;
      _ash.erase(_ash.begin() + i);
      continue;
    }
    const FLOAT3D vTo = s.vPos + s.vVel * dt;
    FLOAT3D vDir = vTo - s.vPos;
    const FLOAT fStep = vDir.Length();
    if (fStep < 1e-6f) continue;
    vDir /= fStep;
    // the world - what a flying thing meets (physical: its walls and floors, not the portals between the sectors - the
    // owner, 2026-11-28: "they fly a couple of metres and hit something": Sam's bullet's portals had them burst on the
    // sectors' unseen bounds, 5 and 19 m from the gun; his bullet casts on past them), the grid's way
    CCastRay cr(NULL, s.vPos, vTo);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitPortals = FALSE;
    cr.cr_bHitTranslucentPortals = FALSE;
    cr.cr_bPhysical = TRUE;
    raygrid::Cast(pwo, cr);
    FLOAT fHit = cr.cr_penHit != NULL ? Min(cr.cr_fHitDistance, fStep) : fStep;
    const BOOL bWorld = cr.cr_penHit != NULL && cr.cr_fHitDistance <= fStep;
    // an enemy's: the player's box; a parried one: the enemies'
    CEntity *penHit = NULL;
    if (!s.bParried) {
      FLOAT f;
      if ((penPlayer->GetFlags() & ENF_ALIVE) && BoxAlong(penPlayer, s.vPos, vDir, fHit, SHOT_R, f)) {
        fHit = f;
        penHit = penPlayer;
      }
    } else {
      FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
        CEntity *penE = iten;
        if (!UsEnemy(penE) || !(penE->GetFlags() & ENF_ALIVE) || (penE->GetFlags() & ENF_DELETED)) continue;
        FLOAT f;
        if (BoxAlong(penE, s.vPos, vDir, fHit, SHOT_R, f) && f < fHit) {
          fHit = f;
          penHit = penE;
        }
      }
    }
    if (penHit == NULL && !bWorld) {
      s.vPos = vTo;
      if (!s.bFlewOn) {
        s.bFlewOn = TRUE;
        _ctFlewOn++;
      }
      continue;
    }
    const FLOAT3D vHit = s.vPos + vDir * fHit;
    CEntity *penSender = s.penSender;
    if (penHit == penPlayer) {
      // (as Sam's bullet hit him: its damage, its type, from the scorpion - gone from the world: none)
      if (penSender != NULL && !(penSender->GetFlags() & ENF_DELETED)) {
        penPlayer->InflictDirectDamage(penPlayer, penSender, DMT_BULLET, s.fDamage, vHit, vDir);
      }
      _ctHitHim++;
      _strLast.PrintF("#%u hit the player %.1f m from its gun: %.1f", s.ulID, (vHit - s.vStart).Length(), s.fDamage);
    } else if (penHit != NULL) {
      // (a parried one on an enemy: ULTRAKILL's parried Projectile - its damage / 4, then its explosion there)
      MarkParried(vHit);
      {
        hitlog::From from("parried shot");
        // (the scorpions and the blue Biomech: no push of it at all - fist::ParryUnmoved; the rest Sam's own)
        if (fist::ParryUnmoved(penHit)) {
          knockback::Next kb(0.0f);
          penPlayer->InflictDirectDamage(penHit, penPlayer, DMT_PROJECTILE, s.fDirect, vHit, vDir);
        } else {
          penPlayer->InflictDirectDamage(penHit, penPlayer, DMT_PROJECTILE, s.fDirect, vHit, vDir);
        }
      }
      _ctHitEnemies++;
      if (s.fBlast > 0.0f) {
        blast::StartParried(vHit, s.fBlast);
        _ctBlasts++;
      }
      _strLast.PrintF("#%u parried hit %s (%u): %.1f, its explosion %.0f", s.ulID,
        penHit->GetClass()->ec_pdecDLLClass->dec_strName, penHit->en_ulID, s.fDirect, s.fBlast);
    } else {
      // the world: a spark - a parried one's explosion (backed off the wall a little, as its point meets it)
      if (s.bParried && s.fBlast > 0.0f) {
        MarkParried(vHit);
        blast::StartParried(vHit - vDir * 0.1f, s.fBlast);
        _ctBlasts++;
      } else if (particles::Have("BulletSpark")) {
        particles::Spawn("BulletSpark", vHit - vDir * 0.05f, -vDir, FLOAT3D(0, 1, 0));
      }
      _ctWorld++;
    }
    US_LOG(SB_TAG " enemy shot: %s\n", penHit != NULL ? _strLast.str_String :
      CTString(0, "#%u met the world %.1f m from its gun%s", s.ulID, (vHit - s.vStart).Length(),
        s.bParried ? " (parried)" : "").str_String);
    _ash.erase(_ash.begin() + i);
  }
};

// ---- for the punch

INDEX Count(void) { return (INDEX)_ash.size(); };

BOOL Flying(INDEX i, FLOAT3D &vAt, FLOAT3D &vStep) {
  if (i < 0 || i >= (INDEX)_ash.size() || _ash[i].bParried) return FALSE;
  vAt = _ash[i].vPos;
  vStep = _ash[i].vVel * _pTimer->TickQuantum;
  return TRUE;
};

CEntity *Sender(INDEX i) {
  if (i < 0 || i >= (INDEX)_ash.size()) return NULL;
  CEntity *pen = _ash[i].penSender;
  return pen != NULL && !(pen->GetFlags() & ENF_DELETED) ? pen : NULL;
};

FLOAT Speed(INDEX i) { return i >= 0 && i < (INDEX)_ash.size() ? _ash[i].vVel.Length() : 0.0f; };
FLOAT Damage(INDEX i) { return i >= 0 && i < (INDEX)_ash.size() ? _ash[i].fDamage : 0.0f; };
ULONG Id(INDEX i) { return i >= 0 && i < (INDEX)_ash.size() ? _ash[i].ulID : 0; };

FLOAT Parry(INDEX i, const FLOAT3D &vVel, FLOAT fDirect, FLOAT fBlast, const FLOAT3D &vBy) {
  if (i < 0 || i >= (INDEX)_ash.size()) return 0.0f;
  Shot &s = _ash[i];
  // (its gun within its step of him: before 2026-12-02 never parried - Main.cpp's step order)
  const FLOAT fGunOff = (s.vStart - vBy).Length();
  if (fGunOff <= s.vVel.Length() * _pTimer->TickQuantum) _ctParriedNear++;
  _fParriedGunOff = fGunOff;
  s.bParried = TRUE;
  s.vVel = vVel;
  s.fDirect = fDirect;
  s.fBlast = fBlast;
  // (its way from here: the 250 m again at its new speed; its streak from here on)
  s.vStart = s.vPos;
  s.tmEnd = Now() + BULLET_RANGE / Max(vVel.Length(), 1.0f);
  _ctParried++;
  return fGunOff;
};

BOOL ParriedNear(const FLOAT3D &vAt, FLOAT fRadius) {
  for (size_t i = 0; i < _ash.size(); i++) {
    if (_ash[i].bParried && (_ash[i].vPos - vAt).Length() <= fRadius) return TRUE;
  }
  for (size_t k = 0; k < _amk.size(); k++) {
    if ((_amk[k].v - vAt).Length() <= fRadius) return TRUE;
  }
  return FALSE;
};

// ---- seen: a streak back along its way, added - a yellow glow, its core near white; both fading to its tail

static void Ribbon(CAnyProjection3D &apr, const FLOAT3D &a, const FLOAT3D &b, FLOAT fW0, FLOAT fW1, const UBYTE *aub0,
  const UBYTE *aub1, std::vector<float> &afPos, std::vector<float> &afUV, std::vector<UBYTE> &aubCol,
  std::vector<unsigned int> &auIdx) {
  FLOAT3D v0, v1;
  apr->PreClip(a, v0);
  apr->PreClip(b, v1);
  if (v0(3) > -0.05f && v1(3) > -0.05f) return;
  FLOAT3D vSide = (v1 - v0) * v0;
  if (vSide.Length() < 1e-6f) return;
  vSide.SafeNormalize();
  const unsigned int n = (unsigned int)(afPos.size() / 3);
  const FLOAT3D av[4] = { v0 - vSide * (fW0 * 0.5f), v0 + vSide * (fW0 * 0.5f), v1 - vSide * (fW1 * 0.5f),
    v1 + vSide * (fW1 * 0.5f) };
  for (INDEX k = 0; k < 4; k++) {
    afPos.push_back(av[k](1)); afPos.push_back(av[k](2)); afPos.push_back(av[k](3));
    afUV.push_back(0.0f); afUV.push_back(0.0f);
    const UBYTE *aub = k < 2 ? aub0 : aub1;
    for (INDEX c = 0; c < 4; c++) aubCol.push_back(aub[c]);
  }
  auIdx.push_back(n); auIdx.push_back(n + 2); auIdx.push_back(n + 1);
  auIdx.push_back(n + 1); auIdx.push_back(n + 2); auIdx.push_back(n + 3);
};

// A fan facing the eye at vC (the view's space): its middle aub0, a ring at fR1 aub1, its edge at fR2 aub2 - 8 a ring.
static void Fan(const FLOAT3D &vC, FLOAT fR1, FLOAT fR2, const UBYTE *aub0, const UBYTE *aub1, const UBYTE *aub2,
  std::vector<float> &afPos, std::vector<float> &afUV, std::vector<UBYTE> &aubCol, std::vector<unsigned int> &auIdx) {
  const unsigned int n = (unsigned int)(afPos.size() / 3);
  afPos.push_back(vC(1)); afPos.push_back(vC(2)); afPos.push_back(vC(3));
  afUV.push_back(0.0f); afUV.push_back(0.0f);
  for (INDEX c = 0; c < 4; c++) aubCol.push_back(aub0[c]);
  const FLOAT afR[2] = { fR1, fR2 };
  for (INDEX r = 0; r < 2; r++) {
    for (INDEX k = 0; k < 8; k++) {
      const FLOAT a = k * (2.0f * 3.14159265f / 8.0f);
      afPos.push_back(vC(1) + cosf(a) * afR[r]); afPos.push_back(vC(2) + sinf(a) * afR[r]); afPos.push_back(vC(3));
      afUV.push_back(0.0f); afUV.push_back(0.0f);
      const UBYTE *aub = r == 0 ? aub1 : aub2;
      for (INDEX c = 0; c < 4; c++) aubCol.push_back(aub[c]);
    }
  }
  for (unsigned int k = 0; k < 8; k++) {
    const unsigned int k1 = (k + 1) % 8;
    auIdx.push_back(n); auIdx.push_back(n + 1 + k); auIdx.push_back(n + 1 + k1);
    auIdx.push_back(n + 1 + k); auIdx.push_back(n + 9 + k); auIdx.push_back(n + 9 + k1);
    auIdx.push_back(n + 1 + k); auIdx.push_back(n + 9 + k1); auIdx.push_back(n + 1 + k1);
  }
};

static ULONG _ctDrawn = 0;

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (_ash.empty() || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL ||
    !apr.IsPerspective()) return;
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT fLerp = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  static std::vector<float> afPos, afUV;
  static std::vector<UBYTE> aubCol;
  static std::vector<unsigned int> auIdx;
  static std::vector<float> afTPos, afTUV;
  static std::vector<UBYTE> aubTCol;
  static std::vector<unsigned int> auTIdx;
  static std::vector<float> afRPos, afRUV;
  static std::vector<UBYTE> aubRCol;
  static std::vector<unsigned int> auRIdx;
  afPos.clear(); afUV.clear(); aubCol.clear(); auIdx.clear();
  afTPos.clear(); afTUV.clear(); aubTCol.clear(); auTIdx.clear();
  afRPos.clear(); afRUV.clear(); aubRCol.clear(); auRIdx.clear();
  // (the old look, us_bScorpShotStreak: its glow yellow at its head to orange along it, its core a pale yellow)
  static const UBYTE aubGlow0[4] = { 255, 228, 40, 200 }, aubGlowMid[4] = { 255, 140, 10, 150 },
    aubGlow1[4] = { 255, 95, 0, 0 };
  static const UBYTE aubCore0[4] = { 255, 250, 170, 255 }, aubCore1[4] = { 255, 190, 40, 0 };
  // (its tip red-hot - the owner, 2026-11-28: "from the front you can't tell what flies at you; the tip, the part that
  // flies at us, red-hot": a glow facing the eye, white-hot in its middle, red, out to nothing - added; then, seeing it
  // yellow over the bright ground, "leave it all as it is, but something red right in its middle": a red dot over it,
  // blended, drawn last)
  static const UBYTE aubTip0[4] = { 255, 238, 200, 255 }, aubTip1[4] = { 255, 80, 16, 235 }, aubTip2[4] = { 190, 18, 0, 0 };
  static const UBYTE aubRed0[4] = { 235, 0, 0, 255 }, aubRed1[4] = { 220, 0, 0, 255 }, aubRed2[4] = { 200, 0, 0, 0 };
  // (its trail as a thrown coin's - "the trail like a thrown coin's": its TrailRenderer, 0.2 u wide at it narrowing to
  // nothing, white at 0.49 fading out over 0.5 s - a straight flight's: a ribbon back along its way, fading with the
  // time each bit of it was flown)
  const FLOAT fW = Max(us_fScorpShotWidth, 0.0f);
  const FLOAT fTip = Max(us_fScorpShotTip, 0.0f);
  const FLOAT fTrailW = TRAIL_WIDTH * usmove::_settings.fUnit;
  for (size_t i = 0; i < _ash.size(); i++) {
    const Shot &s = _ash[i];
    const FLOAT3D vHead = Lerp(s.vPrev, s.vPos, fLerp);
    FLOAT3D vDir = s.vVel;
    const FLOAT fSpeed = vDir.Length();
    if (fSpeed < 1e-6f) continue;
    vDir /= fSpeed;
    const FLOAT fFlown = (vHead - s.vStart).Length();
    // the trail: as long as the last 0.5 s of its way (from its gun on - not behind it)
    const FLOAT fFull = fSpeed * TRAIL_TIME;
    const FLOAT fTrail = Min(fFull, fFlown);
    if (fTrail > 0.01f) {
      const FLOAT fLeft = 1.0f - fTrail / fFull;
      const UBYTE aubT0[4] = { 255, 255, 255, (UBYTE)(TRAIL_ALPHA * 255.0f) };
      const UBYTE aubT1[4] = { 255, 255, 255, (UBYTE)Clamp(TRAIL_ALPHA * fLeft * 255.0f, 0.0f, 255.0f) };
      Ribbon(aprC, vHead, vHead - vDir * fTrail, fTrailW, fTrailW * fLeft, aubT0, aubT1, afTPos, afTUV, aubTCol, auTIdx);
    }
    // (the old streak, if asked for)
    const FLOAT fBack = Min(us_fScorpShotLength, fFlown);
    if (us_bScorpShotStreak && fBack > 0.01f) {
      const FLOAT3D vMid = vHead - vDir * (fBack * 0.4f);
      const FLOAT3D vTail = vHead - vDir * fBack;
      Ribbon(aprC, vHead, vMid, fW, fW * 0.85f, aubGlow0, aubGlowMid, afPos, afUV, aubCol, auIdx);
      Ribbon(aprC, vMid, vTail, fW * 0.85f, fW * 0.5f, aubGlowMid, aubGlow1, afPos, afUV, aubCol, auIdx);
      Ribbon(aprC, vHead, vHead - vDir * (fBack / 3.0f), fW / 3.0f, fW / 6.0f, aubCore0, aubCore1, afPos, afUV, aubCol,
        auIdx);
    }
    // the tip: fans facing the eye - its glow (added: its middle, a ring at 0.4 of it, its edge) and the red dot in its
    // middle (blended over it: solid to 0.25 of the tip, gone at 0.4)
    FLOAT3D vC;
    aprC->PreClip(vHead, vC);
    if (fTip > 0.0f && vC(3) < -0.05f) {
      Fan(vC, fTip * 0.4f, fTip, aubTip0, aubTip1, aubTip2, afPos, afUV, aubCol, auIdx);
      Fan(vC, fTip * 0.25f, fTip * 0.4f, aubRed0, aubRed1, aubRed2, afRPos, afRUV, aubRCol, auRIdx);
    }
    _ctDrawn++;
  }
  if (auIdx.empty() && auTIdx.empty() && auRIdx.empty()) return;
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  // (the trails blended as a coin's; the tips - and the old streak - added over them)
  if (!auTIdx.empty()) {
    vmdraw::DrawWorld(afProj, afRange, 0, &afTPos[0], &afTUV[0], &aubTCol[0], (int)(afTPos.size() / 3), &auTIdx[0],
      (int)auTIdx.size(), 2);
  }
  if (!auIdx.empty()) {
    vmdraw::DrawWorld(afProj, afRange, 0, &afPos[0], &afUV[0], &aubCol[0], (int)(afPos.size() / 3), &auIdx[0],
      (int)auIdx.size(), 1);
  }
  // (the red dots last, blended over the glows)
  if (!auRIdx.empty()) {
    vmdraw::DrawWorld(afProj, afRange, 0, &afRPos[0], &afRUV[0], &aubRCol[0], (int)(afRPos.size() / 3), &auRIdx[0],
      (int)auRIdx.size(), 2);
  }
  vmdraw::End();
};

// ---- tests

void Test(CEntity *penPlayer, const char *strArgs) {
  if (penPlayer == NULL || strArgs == NULL) return;
  const ULONG ulID = (ULONG)atol(strArgs);
  CEntity *penE = physics::FindEntity(ulID);
  if (penE == NULL) {
    US_LOG(SB_TAG " enemy shot test: no entity %lu\n", ulID);
    return;
  }
  FLOATaabbox3D boxE, boxP;
  penE->GetBoundingBox(boxE);
  penPlayer->GetBoundingBox(boxP);
  FLOAT3D vDir = boxP.Center() - boxE.Center();
  if (vDir.Length() < 0.001f) return;
  vDir.SafeNormalize();
  Add(penE, boxE.Center(), vDir, 3.0f);
  US_LOG(SB_TAG " enemy shot test: #%u from %s (%u), %.1f m off\n", _ulNext - 1,
    penE->GetClass()->ec_pdecDLLClass->dec_strName, penE->en_ulID, (boxP.Center() - boxE.Center()).Length());
};

void Reset(void) {
  _ash.clear();
  _amk.clear();
};

CTString Status(void) {
  ULONG ctParriedNow = 0;
  for (size_t i = 0; i < _ash.size(); i++) ctParriedNow += _ash[i].bParried ? 1 : 0;
  return CTString(0, "enemy shots: the scorpions' %s (%s), %.0f m/s, their fan %.2f of Sam's; %u flying (%u parried); %u "
    "fired (%u flew a whole step on), %u hit him, %u met the world, %u gone at their way's end; %u parried - %u enemies "
    "hit, %u explosions; %u parried from guns within a step of him (the last parried's gun %.1f m off); %u drawn; last: %s",
    us_bScorpShots ? "flying" : "Sam's hitscan", _bHooked ? "patched" : "NOT patched", us_fScorpShotSpeed,
    us_fScorpShotSpread, (ULONG)_ash.size(), ctParriedNow, _ctFired, _ctFlewOn, _ctHitHim, _ctWorld, _ctGone, _ctParried,
    _ctHitEnemies, _ctBlasts, _ctParriedNear, _fParriedGunOff, _ctDrawn, _strLast.str_String);
};

}; // namespace

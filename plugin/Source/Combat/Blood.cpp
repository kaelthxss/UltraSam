/* UltraSam - ULTRAKILL's healing by blood. See Blood.h. */
#include "StdH.h"
#include "Blood.h"
#include "Style.h"
#include "Damage.h"
#include "GunRules.h"
#include "UsWeapons.h"
#include "VmDraw.h"
#include "Player.h"
#include "SBridge.h"
#include "Particles.h"
#include "GameTime.h"
#include "Enemies.h"
#include "Blast.h"
#include <CustomMod/Game/SessionProperties.h>

namespace blood {

INDEX us_bBlood = TRUE;

static const FLOAT U = 1.9f / 2.9f;   // m in a unit (D-013)
static const FLOAT WET = 0.25f;       // s a splash heals (its DisableCollider)
static const FLOAT WET_UNDER = 2.5f;  // ...an enemy's under water (Bloodsplatter.OnEnable: underwater - 2.5 s)
static const FLOAT FLASH = 0.2f;      // s the green flash

struct Splash {
  BOOL bUsed;
  FLOAT3D vAt;     // m
  FLOAT fRadius;   // m
  INDEX iHp;
  FLOAT tmDry;
  FLOAT fLife;     // s it heals for
  BOOL bBlast;     // an explosion's (its fromExplosion: no heal while he's "exploded")
  const char *strKind;
};
static Splash _asp[32];
static ULONG _ctSplashes = 0, _ctHeals = 0, _ctUnder = 0, _ctBlastNoHeal = 0, _ctNailBleeds = 0;
static FLOAT _fHealed = 0.0f;
static DOUBLE _tmFlash = -1000.0;   // (as drawn - gametime::Drawn)
static CTString _strLast = "none";

static FLOAT Now(void) { return _pTimer->CurrentTick(); };

static INDEX _ctHeadGore = 0;
HeadGore::HeadGore(void) { _ctHeadGore++; };
HeadGore::~HeadGore(void) { _ctHeadGore--; };
static INDEX _ctElectric = 0;
Electric::Electric(void) { _ctElectric++; };
Electric::~Electric(void) { _ctElectric--; };
BOOL ElectricNow(void) { return _ctElectric > 0; };

// A splash put (the oldest gives way): fRadius u, on WET (an enemy's under water - WET_UNDER)
static void Put(const FLOAT3D &vAt, FLOAT fRadius, INDEX iHp, const char *strKind, BOOL bUnder, BOOL bBlast) {
  INDEX iFree = 0;
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(_asp); i++) {
    if (!_asp[i].bUsed) { iFree = i; break; }
    if (_asp[i].tmDry < _asp[iFree].tmDry) iFree = i;
  }
  Splash &s = _asp[iFree];
  s.bUsed = TRUE;
  s.vAt = vAt;
  s.fRadius = fRadius * U;
  s.iHp = iHp;
  s.fLife = bUnder ? WET_UNDER : WET;
  s.tmDry = Now() + s.fLife;
  s.bBlast = bBlast;
  s.strKind = strKind;
  _ctSplashes++;
  if (bUnder) {
    _ctUnder++;
    US_LOG(SB_TAG " blood: an underwater %s splash (%d hp, r %.2f u, on %.1f s)\n", strKind, iHp, fRadius, s.fLife);
  }
};

void OnEnemyHurt(CEntity *penE, enum DamageType dmt, FLOAT fDamage, const FLOAT3D &vHit, INDEX iZone, BOOL bKilled) {
  if (!us_bBlood || penE == NULL) return;
  // (fire: no gore at all - Enemy.HandleBloodSelection's hitter "fire"; ours healed 10 a burn's tick, 20-40 HP a second
  // beside burning enemies)
  if (dmt == DMT_BURNING) return;
  const FLOAT fUk = fDamage / Max(weapons::us_fDamageScale, 0.001f);
  FLOATaabbox3D box;
  penE->GetBoundingBox(box);
  INDEX iHp = 0;
  FLOAT fRadius = 0.0f;
  const char *strKind = "";
  // (the electricity's hits - the zapper, its zap's chain, the aftershock, a conducting water: dealt as explosions to
  // Sam, ordinary hitters to ULTRAKILL - its gore by the collider, as any hit's; ours healed only killing, 3 HP. The
  // audit, 2026-12-01)
  const BOOL bBlast = dmt == DMT_EXPLOSION && _ctElectric == 0;
  if (bBlast) {
    // (ULTRAKILL's explosion: gore only off a limb - here, killing; its hpAmount 3)
    if (!bKilled) return;
    iHp = 3; fRadius = 6.0f; strKind = "explosion";
  } else {
    const BOOL bHead = iZone == damage::HZ_HEAD;
    const BOOL bLow = iZone == damage::HZ_LIMB;
    // (the head's too off the Knuckleblaster's punch and the Jackhammer's hit, any damage - their hitters)
    if ((_ctHeadGore > 0 && fDamage > 0.0f) || (bHead && (fUk >= 1.0f || bKilled))) {
      iHp = 30; fRadius = 7.0f; strKind = "head";
    } else if (fUk >= 1.0f || bKilled) {
      if (bLow) { iHp = 20; fRadius = 6.0f; strKind = "limb"; } else { iHp = 10; fRadius = 5.0f; strKind = "body"; }
    } else {
      iHp = 10; fRadius = 5.0f; strKind = "small";
    }
    // (by the weapon - Enemy.GetHurt: the shotgun's pellets and its point-blank zone 3 HP, and half of them none (their
    // particles' collision off); a nail 1 HP)
    const INDEX iHitter = style::Hitter();
    if (iHitter == 4 || iHitter == 5) {
      if (rand() % 2 == 0) return;
      iHp = 3;
    } else if (iHitter == 6) {
      iHp = 1;
    } else if (iHitter == 10) {
      // (the Screwdriver drilling: its gore twice as big - Enemy.ProcessBloodEffects' hitter "drill", localScale x2)
      fRadius *= 2.0f;
    }
  }
  // an enemy under water: its gore the underwater kind - smaller, on for 2.5 s (BloodsplatterManager.GetGore: BS
  // Underwater, r 5 u x1 a head's, x0.75 a limb's, x0.5 a body's, x0.25 a small one's; its HP theirs; an explosion's off a
  // limb - x0.75)
  const BOOL bUnder = enemies::Submerged(penE);
  if (bUnder) {
    const FLOAT fScale = strcmp(strKind, "head") == 0 ? 1.0f : strcmp(strKind, "body") == 0 ? 0.5f :
      strcmp(strKind, "small") == 0 ? 0.25f : 0.75f;
    fRadius = 5.0f * fScale * (style::Hitter() == 10 ? 2.0f : 1.0f);
  }
  // (its gore: the splash's own particles - head, limb, body, small; a kill's splatter)
  {
    const char *strFx = strcmp(strKind, "head") == 0 ? "BloodHead" : strcmp(strKind, "limb") == 0 ? "BloodLimb" :
      strcmp(strKind, "small") == 0 ? "BloodSmall" : strcmp(strKind, "explosion") == 0 ? "BloodSmallest" : "BloodBody";
    particles::Spawn(strFx, vHit, FLOAT3D(0, 0, -1), FLOAT3D(0, 1, 0));
    if (bKilled) particles::Spawn("BloodSplatter", box.Center(), FLOAT3D(0, 0, -1), FLOAT3D(0, 1, 0));
  }
  Put(vHit, fRadius, iHp, strKind, bUnder, bBlast);
  if (_ctElectric > 0) US_LOG(SB_TAG " blood: an electric hit's %s splash (%d hp)\n", strKind, iHp);
};

void NailBleed(CEntity *penE, const FLOAT3D &vAt) {
  if (!us_bBlood || penE == NULL || !(penE->GetFlags() & ENF_ALIVE)) return;
  // (its BS Body Small: 10 HP, r 5 u - an enemy under water its underwater kind, x0.25)
  const BOOL bUnder = enemies::Submerged(penE);
  Put(vAt, bUnder ? 1.25f : 5.0f, 10, "nail", bUnder, FALSE);
  _ctNailBleeds++;
};

// Sam's own blood on enemies: his session's sp_iBlood (gam_iBlood copied at the game's start) 0 while ours is on
static INDEX _iSamBlood = -1;   // as it was (-1: not touched)
// ...and the Classics Patch's blood theme: its sprays (BloodSpray's Particles_BloodSpray) are drawn whatever sp_iBlood
// says, in the theme's colour - by the season (orange at Halloween); a colour with no alpha hides them
static BOOL _bThemeSaved = FALSE;
static INDEX _iThemeWas = 0, _iColourWas = 0;

static void Theme(BOOL bOurs) {
  if (_pShell->GetSymbol("gam_iCustomBloodTheme", TRUE) == NULL) return;
  if (bOurs && !_bThemeSaved) {
    _iThemeWas = _pShell->GetINDEX("gam_iCustomBloodTheme");
    _iColourWas = _pShell->GetINDEX("gam_iCustomBloodColor");
    // (ours, left in the file by a build from before 2026-12-31 - all blood without a colour: Classics Patch's own then)
    if (_iThemeWas == 2 && _iColourWas == 0) {
      _iThemeWas = 0;
      _iColourWas = 0xFF0000FF;
    }
    _bThemeSaved = TRUE;
  }
  if (bOurs) {
    // E_FORCED with no colour: every spray's colour times it - none (E_COLOR, 1, left the slime green and the goo
    // orange: the Reptiloid's green blood, the owner saw it)
    _pShell->SetINDEX("gam_iCustomBloodTheme", 2);
    _pShell->SetINDEX("gam_iCustomBloodColor", 0);
  } else if (_bThemeSaved) {
    _pShell->SetINDEX("gam_iCustomBloodTheme", _iThemeWas);
    _pShell->SetINDEX("gam_iCustomBloodColor", _iColourWas);
    _bThemeSaved = FALSE;
  }
};

void ForFile(BOOL bHis) {
  if (!_bThemeSaved) return;
  _pShell->SetINDEX("gam_iCustomBloodTheme", bHis ? _iThemeWas : 2);
  _pShell->SetINDEX("gam_iCustomBloodColor", bHis ? _iColourWas : 0);
};

static void SamBlood(void) {
  CSessionProperties *psp = (CSessionProperties *)_pNetwork->GetSessionProperties();
  if (psp == NULL) return;
  const BOOL bOurs = us_bBlood && particles::us_bParticles && particles::Have("BloodBody");
  if (bOurs) {
    if (_iSamBlood < 0) _iSamBlood = psp->sp_iBlood;
    psp->sp_iBlood = 0;
  } else if (_iSamBlood >= 0) {
    psp->sp_iBlood = _iSamBlood;
    _iSamBlood = -1;
  }
  Theme(bOurs);
};

void Shutdown(void) {
  CSessionProperties *psp = (CSessionProperties *)_pNetwork->GetSessionProperties();
  if (psp != NULL && _iSamBlood >= 0) psp->sp_iBlood = _iSamBlood;
  _iSamBlood = -1;
  Theme(FALSE);
};

void OnStep(CEntity *pen) {
  SamBlood();
  if (pen == NULL || !(pen->GetFlags() & ENF_ALIVE)) return;
  const FLOAT tmNow = Now();
  FLOATaabbox3D boxMe;
  pen->GetBoundingBox(boxMe);
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(_asp); i++) {
    Splash &s = _asp[i];
    if (!s.bUsed) continue;
    // (the time went back: a save loaded)
    if (tmNow > s.tmDry || s.tmDry - tmNow > s.fLife + 0.001f) {
      s.bUsed = FALSE;
      continue;
    }
    // the player's box touching its sphere: healed once (its collider off)
    FLOAT3D vNear;
    for (INDEX k = 1; k <= 3; k++) vNear(k) = Clamp(s.vAt(k), boxMe.Min()(k), boxMe.Max()(k));
    if ((vNear - s.vAt).Length() > s.fRadius) continue;
    s.bUsed = FALSE;
    // (an explosion's while an explosion hurt him lately: gone, no heal - its GetHealth returns, the splash used)
    if (s.bBlast && blast::Exploded()) {
      _ctBlastNoHeal++;
      _strLast.PrintF("a %s splash (%d hp) touched while exploded - no heal", s.strKind, s.iHp);
      US_LOG(SB_TAG " blood: %s\n", _strLast.str_String);
      continue;
    }
    const FLOAT fBefore = ((CLiveEntity *)pen)->en_fHealth;
    const FLOAT fHealed = damage::Heal(pen, (FLOAT)s.iHp);
    _ctHeals++;
    _fHealed += fHealed;
    if (fHealed > 0.0f) _tmFlash = gametime::Drawn();
    _strLast.PrintF("a %s splash (%d hp, %.1f m) healed %.1f: health %.1f -> %.1f (hard damage %.1f)", s.strKind, s.iHp,
      s.fRadius, fHealed, fBefore, ((CLiveEntity *)pen)->en_fHealth, damage::HardDamage());
    US_LOG(SB_TAG " blood: %s\n", _strLast.str_String);
  }
};

void OnRenderView(CDrawPort *pdp) {
  const FLOAT fAge = gametime::Age(_tmFlash) / FLASH;
  if (fAge < 0.0f || fAge > 1.0f || pdp == NULL || !vmdraw::Ready()) return;
  vmdraw::Begin();
  int aiVp[4];
  vmdraw::GetViewport(aiVp);
  const float w = (float)aiVp[2], h = (float)aiVp[3];
  const float afOrtho[16] = { 2.0f / w, 0, 0, 0,  0, 2.0f / h, 0, 0,  0, 0, -1, 0,  -1, -1, 0, 1 };
  const float afPos[12] = { 0, 0, 0,  w, 0, 0,  0, h, 0,  w, h, 0 };
  const float afUV[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
  const unsigned char a = (unsigned char)(40.0f * (1.0f - fAge));
  const unsigned char aub[16] = { 40, 255, 60, a,  40, 255, 60, a,  40, 255, 60, a,  40, 255, 60, a };
  const unsigned int auIdx[6] = { 0, 1, 2, 2, 1, 3 };
  vmdraw::Draw(afOrtho, 0, afPos, afUV, aub, 4, auIdx, 6, 3);
  vmdraw::End();
};

void Reset(void) {
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(_asp); i++) _asp[i].bUsed = FALSE;
  _tmFlash = -1000.0f;
};

CTString Status(void) {
  const CSessionProperties *psp = (const CSessionProperties *)_pNetwork->GetSessionProperties();
  return CTString(0, "blood %s: %u splashes (%u under water, %u off nails by an aftershock), %u heals, %.1f healed, %u "
    "explosions' not while exploded; Sam's blood %d (%s), his sprays' theme %s; last: %s",
    us_bBlood ? "on" : "off", _ctSplashes, _ctUnder, _ctNailBleeds, _ctHeals, _fHealed, _ctBlastNoHeal,
    psp != NULL ? psp->sp_iBlood : -1,
    _iSamBlood >= 0 ? "ours instead" : "his", _bThemeSaved ? "hidden" : "his",
    _strLast.str_String);
};

}; // namespace

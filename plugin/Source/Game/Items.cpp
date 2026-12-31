/* UltraSam - Sam's supplies away. See Items.h. */
#include "StdH.h"
#include "Items.h"
#include "SBridge.h"
#include "Player.h"
#include "SamGame.h"
#include "Switches.h"
#include "Feel.h"
#include "DualWield.h"
#include <vector>

namespace items {

INDEX us_bNoSupplies = TRUE;
INDEX us_bAllRevolvers = TRUE;
INDEX us_bGunItems = TRUE;
INDEX us_bTestNoTouch = FALSE;

static const char *SUPPLIES[] = { "Health Item", "Armor Item", "Ammo Item", "Ammo Pack" };
static const INDEX CT_SUPPLIES = 4;
// CItem (800): m_penTarget (8) - triggered when it's crossed over
static const ULONG IT_TARGET = (800UL << 8) | 8;
// CWeaponItem (802): m_EwitType (1) - WIT_COLT 1, WIT_ROCKETLAUNCHER 6, WIT_GRENADELAUNCHER 7, WIT_CHAINSAW 11 (TSE's;
// TFE's 11 an obsolete one)
static const ULONG WI_TYPE = (802UL << 8) | 1;
enum { WIT_COLT = 1, WIT_ROCKETLAUNCHER = 6, WIT_GRENADELAUNCHER = 7, WIT_CHAINSAW = 11 };
// a story's item's collision: brushes' alone - it tests brushes (Flags.h: ECBI_BRUSH, ECB_TEST 10) and is an item (ECBI_ITEM
// 1 << 4, ECB_IS 0), so brushes hold it up (two entities meet only if each tests what the other is - WorldCollision.cpp
// cm_ulTestMask1/2); it tests no models, so the player neither stopped by it nor passing it. (Till 2026-10-26 it was an
// item of nothing: the floor let it through, so its physics went - and one looked at falling stopped in the air, the
// owner's skull over the Dunes.)
static const ULONG ECF_STORY = (1UL << 10) | (1UL << 4);
// CPlayerWeapons (402): its ammo and each one's most - m_iBullets 40 / m_iMaxBullets 41, shells 42/43, rockets 44/45,
// grenades 46/47, napalm 48/49, electricity 50/51, iron balls 52/53, sniper bullets 54/55
static const INDEX AMMO_FIRST = 40, AMMO_LAST = 54;
static const ULONG PL_WEAPONS = (401UL << 8) | 16;   // CPlayer.m_penWeapons
static const ULONG PW_AVAILABLE = (402UL << 8) | 11; // CPlayerWeapons.m_iAvailableWeapons

static INDEX _iTicks = 0, _iLooked = -1000;
static ULONG _ulNextSeen = 0;   // the world's next entity ID when last looked (a new one made since: looked at at once)
static ULONG _ctRemoved = 0, _ctKept = 0, _ctTaken = 0, _ctSwapped = 0, _ctGiven = 0;
static CTString _strLast = "", _strTaken = "";
static CTString _strNearest = "";   // (tests: the nearest story's item's box and the player's, this tick)
static FLOAT _fHealth = 0.0f;   // (the player's, this tick - tests: none given by a story's item)

static BOOL _bTellSwitches = TRUE;

// (a story's item kept by its ID and where it was found - never by a CEntityPointer: Pickups.cpp's Item says why)
struct Story { ULONG ulID; CEntity *pen; };
static std::vector<Story> _aStory;
static std::vector<CEntity *> _apenNow;

void Reset(void) {
  _iLooked = -1000;
  _ulNextSeen = 0;
  _bTellSwitches = TRUE;
  _aStory.clear();
};

static const char *ClassName(CEntity *pen) {
  return pen != NULL ? pen->GetClass()->ec_pdecDLLClass->dec_strName : "nothing";
};

// (an item away from the floor: 0 not, 1 a supply, 2 a gun's, 3 a power-up - ULTRAKILL's Dual Wield's)
static INDEX Away(CEntity *pen) {
  for (INDEX i = 0; i < CT_SUPPLIES; i++) if (IsOfClass(pen, SUPPLIES[i])) return us_bNoSupplies ? 1 : 0;
  if (IsOfClass(pen, "PowerUp Item")) return dualwield::us_bDualWield ? 3 : 0;
  if (!IsOfClass(pen, "Weapon Item")) return 0;
  const INDEX iType = player::PropIndex(pen, WI_TYPE, 0);
  if (iType == WIT_COLT && us_bAllRevolvers) return 2;
#if SE1_GAME != SS_TFE
  if (iType == WIT_CHAINSAW && us_bGunItems) return 2;
#endif
  return 0;
};

INDEX StoryKind(CEntity *pen) {
  if (pen == NULL) return 0;
  const INDEX iAway = Away(pen);
  if (iAway == 3) return 3;
  if (iAway == 0 || player::PropEntity(pen, IT_TARGET) == NULL) return 0;
  return IsOfClass(pen, "Health Item") ? 1 : 2;
};

// (one kept: Sam's touch of it off, once)
static void Keep(CEntity *pen) {
  for (size_t i = 0; i < _aStory.size(); i++) {
    if (_aStory[i].ulID == pen->en_ulID) {
      _aStory[i].pen = pen;
      return;
    }
  }
  // (its physics as Sam's: one falling falls on, held up by the floor)
  if (pen->GetCollisionFlags() != ECF_STORY) pen->SetCollisionFlags(ECF_STORY);
  Story s = { pen->en_ulID, pen };
  _aStory.push_back(s);
  _ctKept++;
  CEntity *penT = player::PropEntity(pen, IT_TARGET);
  const FLOAT3D v = pen->GetPlacement().pl_PositionVector;
  US_LOG(SB_TAG " items: a story's %s kept at %.1f %.1f %.1f (its target: %s \"%s\")\n", ClassName(pen), v(1), v(2),
    v(3), ClassName(penT), penT != NULL ? penT->GetName().str_String : "");
};

// (the level's items looked through - all of them, or (ulFrom) only the ones made since: their IDs from it - the ones
// away destroyed - gathered first, then each one, the world's container not changed while gone through - the story's
// kept, the grenade launchers made rocket launchers)
static void LookThrough(CWorld &wo, ULONG ulFrom) {
  _ulNextSeen = wo.wo_ulNextEntityID;
  std::vector<CEntity *> apenGone, apenSwap;
  // (its switches told once a world - where to punch one, for tests)
  const BOOL bTell = _bTellSwitches && ulFrom == 0;
  if (bTell) _bTellSwitches = FALSE;
  INDEX ctSwitches = 0;
  CTString strSwitches = "";
  FOREACHINDYNAMICCONTAINER(wo.wo_cenEntities, CEntity, iten) {
    CEntity *pen = &*iten;
    if (pen->en_ulID < ulFrom || (pen->GetFlags() & ENF_DELETED)) continue;
    if (bTell && IsOfClass(pen, "Switch")) {
      if (ctSwitches < 4) {
        const FLOAT3D v = pen->GetPlacement().pl_PositionVector;
        strSwitches += CTString(0, " (%.1f %.1f %.1f)", v(1), v(2), v(3));
      }
      ctSwitches++;
    }
    if (us_bGunItems && IsOfClass(pen, "Weapon Item") && player::PropIndex(pen, WI_TYPE, 0) == WIT_GRENADELAUNCHER) {
      apenSwap.push_back(pen);
      continue;
    }
    const INDEX iAway = Away(pen);
    if (iAway == 0) continue;
    // (a power-up always: taken by us, its target as a story's)
    if (iAway == 3 || player::PropEntity(pen, IT_TARGET) != NULL) Keep(pen);
    else apenGone.push_back(pen);
  }
  if (bTell) US_LOG(SB_TAG " items: %d switches in the level%s\n", ctSwitches, strSwitches.str_String);
  // (health, armour, ammo, ammo packs, colts, chainsaws)
  INDEX actKind[CT_SUPPLIES + 2] = { 0, 0, 0, 0, 0, 0 };
  for (size_t k = 0; k < apenGone.size(); k++) {
    CEntity *pen = apenGone[k];
    INDEX iKind = CT_SUPPLIES + (player::PropIndex(pen, WI_TYPE, 0) == WIT_COLT ? 0 : 1);
    for (INDEX i = 0; i < CT_SUPPLIES; i++) if (IsOfClass(pen, SUPPLIES[i])) iKind = i;
    actKind[iKind]++;
    pen->Destroy();
    _ctRemoved++;
  }
  if (!apenGone.empty()) {
    _strLast.PrintF("%d health, %d armour, %d ammo, %d ammo packs, %d colts, %d chainsaws removed", actKind[0],
      actKind[1], actKind[2], actKind[3], actKind[4], actKind[5]);
    US_LOG(SB_TAG " items: %s\n", _strLast.str_String);
  }
  // (its type changed and it begun again - its model, its ammo the rocket launcher's; its target, its place kept)
  for (size_t k = 0; k < apenSwap.size(); k++) {
    CEntity *pen = apenSwap[k];
    INDEX *piType = (INDEX *)player::Prop(pen, WI_TYPE);
    if (piType == NULL) continue;
    *piType = WIT_ROCKETLAUNCHER;
    pen->Reinitialize();
    _ctSwapped++;
    const FLOAT3D v = pen->GetPlacement().pl_PositionVector;
    US_LOG(SB_TAG " items: a grenade launcher's item at %.1f %.1f %.1f made a rocket launcher's\n", v(1), v(2), v(3));
  }
};

// (one touched: its target triggered as Sam's touch did - once, its pointer let go first - and it gone)
static void Take(CEntity *pen, CEntity *penPlayer) {
  CEntityPointer *pepTarget = (CEntityPointer *)player::Prop(pen, IT_TARGET);
  CEntityPointer penTarget = pepTarget != NULL ? (CEntity *)*pepTarget : NULL;
  if (pepTarget != NULL) *pepTarget = (CEntity *)NULL;
  const FLOAT3D v = pen->GetPlacement().pl_PositionVector;
  _strTaken.PrintF("a story's %s at %.1f %.1f %.1f - its target %s \"%s\" triggered", ClassName(pen), v(1), v(2), v(3),
    ClassName(penTarget), penTarget != NULL ? penTarget->GetName().str_String : "");
  US_LOG(SB_TAG " items: %s\n", _strTaken.str_String);
  switches::SendTrigger(penTarget, penPlayer);
  const BOOL bPowerUp = Away(pen) == 3;
  pen->Destroy();
  _ctTaken++;
  // (a power-up: Dual Wield's effect; a skull: ItemPickUpBubble - its RandomPitch: 1.5 +-0.2)
  if (bPowerUp) dualwield::Give(penPlayer, v);
  else feel::PlayAt(feel::SND_ITEMPICKUP, 1.0f, (1.5f + ((rand() % 1001) - 500) * 0.0004f) / 1.5f);
};

// (where it's touched: about where it stands - 1.5 m wide, from a little under its foot to 1.5 m over it; the engine's own
// box of it (GetBoundingBox) lay under the floor, 2026-10-22: never reached)
static FLOATaabbox3D TouchBox(CEntity *pen) {
  const FLOAT3D v = pen->GetPlacement().pl_PositionVector;
  return FLOATaabbox3D(v + FLOAT3D(-0.75f, -0.25f, -0.75f), v + FLOAT3D(0.75f, 1.5f, 0.75f));
};

// (the story's items this tick - each one's pointer as it was found looked for among the world's (none read before
// it's found there), then its ID checked - and each one the player's box reaches taken)
static void Touch(CWorld &wo, CEntity *penPlayer) {
  if (_aStory.empty() || us_bTestNoTouch) return;
  _apenNow.assign(_aStory.size(), (CEntity *)NULL);
  INDEX ctLeft = (INDEX)_aStory.size();
  const INDEX ct = wo.wo_cenEntities.Count();
  for (INDEX e = 0; e < ct && ctLeft > 0; e++) {
    CEntity *pen = wo.wo_cenEntities.Pointer(e);
    for (size_t i = 0; i < _aStory.size(); i++) {
      if (_aStory[i].pen != pen || _apenNow[i] != NULL) continue;
      ctLeft--;
      if (!(pen->GetFlags() & ENF_DELETED) && pen->en_ulID == _aStory[i].ulID) _apenNow[i] = pen;
      break;
    }
  }
  FLOATaabbox3D boxPlayer;
  penPlayer->GetBoundingBox(boxPlayer);
  size_t iKept = 0;
  FLOAT fNearest = 1e9f;
  for (size_t i = 0; i < _aStory.size(); i++) {
    CEntity *pen = _apenNow[i];
    // (gone - destroyed by the level, or its world's)
    if (pen == NULL) continue;
    // (its collision ours again if Sam's put back his - an item shown by its level, say)
    if (pen->GetCollisionFlags() != ECF_STORY) pen->SetCollisionFlags(ECF_STORY);
    if (pen->GetRenderType() == CEntity::RT_MODEL) {
      const FLOATaabbox3D box = TouchBox(pen);
      const FLOAT fDist = (box.Center() - boxPlayer.Center()).Length();
      if (fDist < fNearest) {
        fNearest = fDist;
        _strNearest.PrintF("%.1f m: its box %.1f %.1f %.1f .. %.1f %.1f %.1f, the player's %.1f %.1f %.1f .. %.1f %.1f %.1f",
          fDist, box.Min()(1), box.Min()(2), box.Min()(3), box.Max()(1), box.Max()(2), box.Max()(3), boxPlayer.Min()(1),
          boxPlayer.Min()(2), boxPlayer.Min()(3), boxPlayer.Max()(1), boxPlayer.Max()(2), boxPlayer.Max()(3));
      }
      if (boxPlayer.HasContactWith(box)) {
        Take(pen, penPlayer);
        continue;
      }
    }
    _aStory[iKept++] = _aStory[i];
  }
  _aStory.resize(iKept);
};

void OnStep(CEntity *pen) {
  _iTicks++;
  if (pen == NULL) return;
  _fHealth = ((CLiveEntity *)pen)->en_fHealth;
  // (single player only: a server's own items, not a client's copy)
  if (!_pNetwork->IsServer()) return;
  CWorld *pwo = pen->GetWorld();
  if (pwo != NULL && _iTicks - _iLooked >= 40) {
    _iLooked = _iTicks;
    LookThrough(*pwo, 0);
  } else if (pwo != NULL && pwo->wo_ulNextEntityID != _ulNextSeen) {
    // (one made since: at once - a heart dropped from the sky seen as one for 2 s, then a skull, 2026-10-25)
    LookThrough(*pwo, _ulNextSeen);
  }
  if (pwo != NULL) Touch(*pwo, pen);
  CEntity *pw = player::PropEntity(pen, PL_WEAPONS);
  if (pw == NULL) return;
  // all three revolvers: the colt (the Piercer, the Sharpshooter) and the double colt (the Marksman)
  INDEX *piAvail = (INDEX *)player::Prop(pw, PW_AVAILABLE);
  const INDEX iColts = (1 << (game::W_COLT - 1)) | (1 << (game::W_DOUBLECOLT - 1));
  if (us_bAllRevolvers && piAvail != NULL && (*piAvail & iColts) != iColts) {
    *piAvail |= iColts;
    _ctGiven++;
    US_LOG(SB_TAG " items: all three revolvers given (Sam's colt and double colt)\n");
  }
  if (!us_bNoSupplies) return;
  // Sam's ammo: each kind at its most
  for (INDEX id = AMMO_FIRST; id <= AMMO_LAST; id += 2) {
    INDEX *piAmmo = (INDEX *)player::Prop(pw, (402UL << 8) | id);
    const INDEX *piMax = (const INDEX *)player::Prop(pw, (402UL << 8) | (id + 1));
    if (piAmmo != NULL && piMax != NULL && *piAmmo < *piMax) *piAmmo = *piMax;
  }
};

CTString Status(void) {
  return CTString(0, "items %s: %u removed (last: %s); the story's %u kept, %d now, %u taken (last: %s); %u grenade "
    "launchers made rocket launchers; all three revolvers given %u times; the player's health %.1f; the nearest "
    "story's item %s",
    us_bNoSupplies ? "on" : "off", _ctRemoved, _strLast == "" ? "none" : _strLast.str_String, _ctKept,
    (INDEX)_aStory.size(), _ctTaken, _strTaken == "" ? "none" : _strTaken.str_String, _ctSwapped, _ctGiven, _fHealth,
    _strNearest == "" ? "none" : _strNearest.str_String);
};

}; // namespace

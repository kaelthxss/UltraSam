/* UltraSam - Sam's enemies' weights. See Enemies.h. */
#include "StdH.h"
#include "Enemies.h"
#include "SBridge.h"
#include "Player.h"
#include <map>

#include <string.h>

namespace enemies {

static const char *ClassOf(CEntity *pen) {
  return pen->GetClass()->ec_pdecDLLClass->dec_strName;
};

// a whole-number property by its name (its kind: "Character", "Type"); 0 if it has none
static INDEX Prop(CEntity *pen, const char *strName) {
  CEntityProperty *pep = pen->PropertyForName(strName);
  return pep != NULL ? ENTITYPROPERTY(pen, pep->ep_slOffset, INDEX) : 0;
};

static BOOL In(const char *str, const char *const *astr, INDEX ct) {
  for (INDEX i = 0; i < ct; i++) if (strcmp(str, astr[i]) == 0) return TRUE;
  return FALSE;
};

// (the night's rule, for a class not in the table: light - not over 2.3 m tall nor 1.6 m wide; big - 3.5 m either way)
static Weight ByBox(CEntity *pen) {
  FLOATaabbox3D box;
  pen->GetBoundingBox(box);
  const FLOAT3D v = box.Size();
  if (v(2) <= 2.3f && Max(v(1), v(3)) <= 1.6f) return W_LIGHT;
  if (v(2) >= 3.5f || Max(v(1), v(3)) >= 3.5f) return W_BIG;
  return W_HEAVY;
};

Weight WeightOf(CEntity *pen) {
  if (pen == NULL) return W_HEAVY;
  const char *str = ClassOf(pen);
  // light: a man's size or less - the Beheaded (all four), the Kleer, the Gnaars, the Harpies, the Marsh Hoppers, the
  // fish, the Zorg grunts (soldiers and commanders), the big heads, the crate riders, Santa
  static const char *const astrLight[] = { "Headman", "Boneman", "Eyeman", "Woman", "Gizmo", "Fish", "Grunt", "GruntSka",
    "BigHead", "CrateRider", "Santa" };
  if (In(str, astrLight, sizeof(astrLight) / sizeof(astrLight[0]))) return W_LIGHT;
  // big: the Reptiloid Demon, the bosses - the Air Elemental, Ugh-Zan, the Exotech Larva, the Summoner
  static const char *const astrBig[] = { "Demon", "AirElemental", "Devil", "ExotechLarva", "Summoner" };
  if (In(str, astrBig, sizeof(astrBig) / sizeof(astrBig[0]))) return W_BIG;
  // by kind: the Biomechanoid's sergeant, the Arachnoid's general (and its old monster), the Lava Golem's big and large,
  // the Reptiloid's big and huge - big; their small ones heavy
  if (strcmp(str, "Walker") == 0) return Prop(pen, "Character") >= 1 ? W_BIG : W_HEAVY;
  if (strcmp(str, "Scorpman") == 0) return Prop(pen, "Type") >= 1 ? W_BIG : W_HEAVY;
  if (strcmp(str, "Elemental") == 0) return Prop(pen, "Character") >= 1 ? W_BIG : W_HEAVY;
  if (strcmp(str, "Beast") == 0) return Prop(pen, "Character") >= 1 ? W_BIG : W_HEAVY;
  // heavy: the Werebull, Cucurbito, the Guffy, the cannons
  static const char *const astrHeavy[] = { "Werebull", "ChainsawFreak", "Guffy", "CannonStatic", "CannonRotating" };
  if (In(str, astrHeavy, sizeof(astrHeavy) / sizeof(astrHeavy[0]))) return W_HEAVY;
  return ByBox(pen);
};

BOOL Fixed(CEntity *pen) {
  if (pen == NULL) return TRUE;
  const char *str = ClassOf(pen);
  return strcmp(str, "CannonStatic") == 0 || strcmp(str, "CannonRotating") == 0;
};

const char *WeightName(Weight w) {
  return w == W_LIGHT ? "light" : w == W_BIG ? "big" : "heavy";
};

// (Sam's engine's contents at its lowest and highest point - TestFields over its collision's height - and the share of
// that height in the lower one when they differ)
static BOOL Swimmable(CEntity *pen, INDEX iContent) {
  const CStaticArray<CContentType> &act = pen->GetWorld()->wo_actContentTypes;
  return iContent >= 0 && iContent < act.Count() && (act[iContent].ct_ulFlags & CTF_SWIMABLE) != 0;
};

BOOL TouchingWater(CEntity *pen) {
  if (pen == NULL || pen->GetWorld() == NULL || !(pen->GetPhysicsFlags() & EPF_MOVABLE)) return FALSE;
  const CMovableEntity *pm = (const CMovableEntity *)pen;
  return Swimmable(pen, pm->en_iDnContent) || Swimmable(pen, pm->en_iUpContent);
};

BOOL Submerged(CEntity *pen) {
  if (pen == NULL || pen->GetWorld() == NULL || !(pen->GetPhysicsFlags() & EPF_MOVABLE)) return FALSE;
  const CMovableEntity *pm = (const CMovableEntity *)pen;
  if (!Swimmable(pen, pm->en_iDnContent)) return FALSE;
  return Swimmable(pen, pm->en_iUpContent) || pm->en_fImmersionFactor >= 2.0f / 3.0f;
};

void TestWeights(void) {
  CWorld *pwo = IWorld::GetWorld();
  if (pwo == NULL) return;
  INDEX ct = 0;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    CEntity *pen = iten;
    if (!IsDerivedFromClass(pen, "Enemy Base") || !(pen->GetFlags() & ENF_ALIVE)) continue;
    const INDEX iKind = Max(Prop(pen, "Character"), Prop(pen, "Type"));
    US_LOG(SB_TAG " weight: %s (%u) kind %d - %s%s\n", ClassOf(pen), pen->en_ulID, iKind, WeightName(WeightOf(pen)),
      Fixed(pen) ? ", fixed" : "");
    ct++;
  }
  US_LOG(SB_TAG " weights: %d enemies\n", ct);
};

}; // namespace

// (a spawner's template - CEnemyBase.m_bTemplate: the enemy its copies are made from, standing out of the world, no AI,
// no damage taken. Our blasts, knockbacks and pulls moved them too - immaterial, they went through the walls into the
// arenas and stood there, shot through, undying: the owner's "ghosts", 2026-10-23 (a green Kamikaze where none can be,
// the Oasis' frogs stacked). Its property's place found once a class)
static const ULONG PROP_TEMPLATE = (310UL << 8) | 86;
BOOL UsEnemy(CEntity *pen) {
  if (pen == NULL || !IsDerivedFromClass(pen, "Enemy Base")) return FALSE;
  static std::map<const void *, SLONG> mapAt;
  const void *pClass = pen->GetClass()->ec_pdecDLLClass;
  std::map<const void *, SLONG>::const_iterator it = mapAt.find(pClass);
  SLONG slAt = -1;
  if (it == mapAt.end()) {
    const void *pv = player::Prop(pen, PROP_TEMPLATE);
    slAt = pv != NULL ? (SLONG)((const UBYTE *)pv - (const UBYTE *)pen) : -1;
    mapAt[pClass] = slAt;
  } else {
    slAt = it->second;
  }
  return slAt < 0 || *(const BOOL *)((const UBYTE *)pen + slAt) == 0;
};

// (its collision: it is a model - Flags.h ECBI_MODEL; Sam's Summoner and Devil, editor models a while, are bodiless then)
static const ULONG ECF_IS_MODEL = (1UL << 1) << ECB_IS;
BOOL UsBody(CEntity *pen) {
  if (pen == NULL) return FALSE;
  if (pen->GetRenderType() == CEntity::RT_MODEL) return TRUE;
  return pen->GetRenderType() == CEntity::RT_EDITORMODEL && pen->en_pciCollisionInfo != NULL &&
    (pen->GetCollisionFlags() & ECF_IS_MODEL) != 0 && !(pen->GetFlags() & ENF_HIDDEN) && UsEnemy(pen);
};

// (ENF_ALIVE alone, read right after a hit: a punched cannonball broke "off a live one" on the Kleer it had just killed,
// the alternative revolver hit the dead one again instead of the next, no hammer's or nailbomb's kill counted -
// 2026-12-01)
BOOL UsAlive(CEntity *pen) {
  return pen != NULL && !(pen->GetFlags() & ENF_DELETED) && (pen->GetFlags() & ENF_ALIVE) &&
    ((CLiveEntity *)pen)->en_fHealth > 0.0f;
};

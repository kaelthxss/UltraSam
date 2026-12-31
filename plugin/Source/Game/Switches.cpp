/* UltraSam - a level's switches pressed by a punch. See Switches.h. */
#include "StdH.h"
#include "Switches.h"
#include "SBridge.h"
#include "Player.h"

namespace switches {

INDEX us_bPunchSwitches = TRUE;

// CSwitch (209): m_bUseable (22); CPlayerWeapons (402): m_penRayHit (30), m_fRayHitDistance (31) - what his aim's ray
// hits and how far; CMovingBrush (101): m_penSwitch (15) - the switch it relays; CPlayer (401): m_penWeapons (16)
static const ULONG SW_USEABLE = (209UL << 8) | 22;
static const ULONG PW_RAYHIT = (402UL << 8) | 30;
static const ULONG PW_RAYDIST = (402UL << 8) | 31;
static const ULONG MB_SWITCH = (101UL << 8) | 15;
static const ULONG PL_WEAPONS = (401UL << 8) | 16;
static const ULONG PLACT_USE = 1UL << 5;   // Player.es
static const FLOAT USE_REACH = 2.0f;       // m: his USE's (UsePressed)

// Global.es's ETrigger (its class 0, its 7th event): who caused it
struct Trigger : public CEntityEvent {
  CEntityPointer penCaused;
  Trigger() : CEntityEvent(0x00000007) {};
  CEntityEvent *MakeCopy(void) { return new Trigger(*this); };
};

static ULONG _ctPressed = 0, _ctUseTaken = 0;
static CTString _strLast = "";

// (the switch under his aim within fReach m - a moving brush's relayed one too; useable now only, if asked)
static CEntity *SwitchAhead(CEntity *pen, FLOAT fReach, BOOL bUseable) {
  if (pen == NULL) return NULL;
  CEntity *pw = player::PropEntity(pen, PL_WEAPONS);
  if (pw == NULL) return NULL;
  CEntity *penHit = player::PropEntity(pw, PW_RAYHIT);
  if (penHit == NULL || player::PropFloat(pw, PW_RAYDIST, 100.0f) > fReach) return NULL;
  if (IsOfClass(penHit, "Moving Brush")) {
    CEntity *penSwitch = player::PropEntity(penHit, MB_SWITCH);
    if (penSwitch != NULL) penHit = penSwitch;
  }
  if (!IsOfClass(penHit, "Switch")) return NULL;
  if (bUseable && !player::PropIndex(penHit, SW_USEABLE, 0)) return NULL;
  return penHit;
};

// CMessageHolder (226): m_fDistance (4), m_bActive (5) - a message USE analyses within its distance, while it's active
static const ULONG MH_DISTANCE = (226UL << 8) | 4;
static const ULONG MH_ACTIVE = (226UL << 8) | 5;

BOOL UsableAhead(CEntity *pen) {
  if (SwitchAhead(pen, USE_REACH, TRUE) != NULL) return TRUE;
  CEntity *pw = pen != NULL ? player::PropEntity(pen, PL_WEAPONS) : NULL;
  CEntity *penHit = pw != NULL ? player::PropEntity(pw, PW_RAYHIT) : NULL;
  if (penHit != NULL && IsOfClass(penHit, "Moving Brush")) {
    CEntity *penRelayed = player::PropEntity(penHit, MB_SWITCH);
    if (penRelayed != NULL) penHit = penRelayed;
  }
  if (penHit == NULL || !IsOfClass(penHit, "MessageHolder")) return FALSE;
  return player::PropFloat(pw, PW_RAYDIST, 100.0f) < player::PropFloat(penHit, MH_DISTANCE, 2.0f) &&
    player::PropIndex(penHit, MH_ACTIVE, 0) != 0;
};

// (its model's middle in the world: its placement and its model's box's middle, turned)
static FLOAT3D Middle(CEntity *pen, FLOAT &fRadius) {
  const CPlacement3D pl = pen->GetPlacement();
  fRadius = 0.3f;
  CModelObject *pmo = pen->GetRenderType() == CEntity::RT_MODEL ? pen->GetModelObject() : NULL;
  if (pmo == NULL) return pl.pl_PositionVector;
  FLOATaabbox3D box;
  pmo->GetCurrentFrameBBox(box);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, pl.pl_OrientationAngle);
  fRadius = box.Size().Length() * 0.5f;
  return pl.pl_PositionVector + box.Center() * m;
};

// (the nearest useable switch a punch from vEyes along vAhead reaches: its middle within fReach (and its own size),
// within 30 degrees of the view - Sam's aim's ray, his USE's way, often misses a switch's small model)
static CEntity *SwitchReached(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead, FLOAT fReach) {
  CWorld *pwo = pen->GetWorld();
  if (pwo == NULL) return NULL;
  CEntity *penBest = NULL;
  FLOAT fBest = 1e9f;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    CEntity *penS = &*iten;
    if ((penS->GetFlags() & ENF_DELETED) || !IsOfClass(penS, "Switch")) continue;
    if (!player::PropIndex(penS, SW_USEABLE, 0)) continue;
    FLOAT fRadius;
    const FLOAT3D vTo = Middle(penS, fRadius) - vEyes;
    const FLOAT fDist = vTo.Length();
    if (fDist > fReach + Min(fRadius, 1.0f) || fDist < 0.01f) continue;
    if ((vTo / fDist) % vAhead < 0.866f) continue;
    if (fDist < fBest) {
      fBest = fDist;
      penBest = penS;
    }
  }
  return penBest;
};

void SendTrigger(CEntity *penTarget, CEntity *penCaused) {
  if (penTarget == NULL) return;
  Trigger e;
  e.penCaused = penCaused;
  penTarget->SendEvent(e);
};

BOOL Punch(CEntity *pen, const FLOAT3D &vEyes, const FLOAT3D &vAhead, FLOAT fReach) {
  if (!us_bPunchSwitches || pen == NULL) return FALSE;
  CEntity *penSwitch = SwitchAhead(pen, fReach, TRUE);
  if (penSwitch == NULL) penSwitch = SwitchReached(pen, vEyes, vAhead, fReach);
  if (penSwitch == NULL) return FALSE;
  Trigger e;
  e.penCaused = pen;
  penSwitch->SendEvent(e);
  _ctPressed++;
  const FLOAT3D v = penSwitch->GetPlacement().pl_PositionVector;
  _strLast.PrintF("switch %u at %.1f %.1f %.1f punched", penSwitch->en_ulID, v(1), v(2), v(3));
  US_LOG(SB_TAG " switches: %s\n", _strLast.str_String);
  return TRUE;
};

void OnAction(CEntity *pen, CPlayerAction &pa) {
  if (!us_bPunchSwitches || !(pa.pa_ulButtons & PLACT_USE)) return;
  if (SwitchAhead(pen, USE_REACH, TRUE) == NULL) return;
  pa.pa_ulButtons &= ~PLACT_USE;
  _ctUseTaken++;
};

CTString Status(void) {
  // (what his aim's ray hits now, and how far - where a punch would look)
  CTString strAim = "nothing";
  CEntity *pen = player::Local();
  CEntity *pw = pen != NULL ? player::PropEntity(pen, PL_WEAPONS) : NULL;
  CEntity *penHit = pw != NULL ? player::PropEntity(pw, PW_RAYHIT) : NULL;
  if (penHit != NULL) {
    strAim.PrintF("%s %u at %.2f m", penHit->GetClass()->ec_pdecDLLClass->dec_strName, penHit->en_ulID,
      player::PropFloat(pw, PW_RAYDIST, -1.0f));
  }
  return CTString(0, "switches by punch %s: %u punched, %u USEs at one taken out (last: %s); aim on %s",
    us_bPunchSwitches ? "on" : "off", _ctPressed, _ctUseTaken, _strLast == "" ? "none" : _strLast.str_String,
    strAim.str_String);
};

}; // namespace

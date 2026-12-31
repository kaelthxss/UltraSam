/* UltraSam - ULTRAKILL's first room at a level's start. See FirstRoom.h. */
#include "StdH.h"
#include "FirstRoom.h"
#include "Usmd.h"
#include "VmDraw.h"
#include "Particles.h"
#include "Player.h"
#include "Physics.h"
#include "Feel.h"
#include "Music.h"
#include "Shop.h"
#include "UsMove.h"
#include "SBridge.h"
#include <vector>
#include <stdio.h>

namespace firstroom {

INDEX us_bFirstRoomOn = FALSE;

// its file (FirstRoom.txt: ULTRAKILL's units, Sam's axes, from the prefab's root)
struct Part { usmd::Model md; FLOAT afCol[4]; INDEX iDoor; };   // iDoor: -1 a static piece, else its door's
struct Door { FLOAT3D vMove; FLOAT fSpeed; };
struct Box { FLOAT3D v0, v1; INDEX iDoor; };
static std::vector<Part> _aParts;
static std::vector<Door> _aDoors;
static std::vector<Box> _aDoorBoxes;
static BOOL _bRead = FALSE, _bReadOk = FALSE;
static FLOAT3D _vTrig0(0, 0, 0), _vTrig1(0, 0, 0), _vSpawn(0, 0, 0), _vShop(0, 0, 0), _vExit(0, 0, 0);
static FLOAT _afShopN[2] = { 0, 1 };
// (its insides, read off its geometry - the floor at -2, the ceilings at 8: the hallway, the room, the pit)
static const FLOAT FLOOR = -2.0f;
static const FLOAT INSIDES[3][6] = { { -4.6f, -10.5f, 0.0f, 4.6f, 8.0f, 30.0f }, { -15.6f, -2.0f, 30.0f, 15.6f, 8.0f, 53.6f },
  { -5.1f, -2.0f, 41.9f, 5.1f, 118.0f, 53.6f } };

// the levels (FirstRooms.txt): a world's name, its start spot and heading
struct Level { CTString strName; FLOAT3D vSpot; FLOAT fHeading; };
static std::vector<Level> _aLevels;
static INDEX _iLevel = -1;

// where it stands this world
static BOOL _bPlaced = FALSE;
static FLOAT3D _vRoot(0, 0, 0);
static FLOATmatrix3D _m;
static FLOAT _fHeading = 0.0f;
// its walls: triangles in the world, each with its normal and bounds (the floor-like ones left to Sam's ground)
struct Tri { FLOAT3D v0, v1, v2, n, vMin, vMax; };
static std::vector<Tri> _aTris;
static std::vector<Tri> _aFloors;   // (its floors: the room's, the pit's pad, the hallway's way down to the door)

// its start: 0 none, 1 falling, 2 in it (the door shut), 3 the door's alarm (a second), 4 open(ing)
enum { S_NONE, S_FALL, S_ROOM, S_ALARM, S_OPEN };
static INDEX _iState = S_NONE;
static FLOAT _tmAlarm = 0.0f, _tmOpen = -1000.0f;
static BOOL _bInside = FALSE, _bLooked = FALSE;
static ULONG _ctPushes = 0, _ctClamps = 0;
// (his feet the last tick: a fall faster than a floor's thickness a tick - the pit's 100 u/s - crossed it between two)
static FLOAT3D _vLastFeet(0, 0, 0);
static BOOL _bLastFeet = FALSE;
static CTString _strLast = "none";
static const float INSIDE_RANGE[2] = { 0.02f, 0.05f };

static FLOAT U(void) { return usmove::_settings.fUnit; };
static FLOAT Now(void) { return _pTimer->CurrentTick(); };

static void ReadLevels(void) {
  _aLevels.clear();
  FILE *f = fopen((_fnmApplicationPath + "Mods\\UltraSam\\FirstRooms.txt").str_String, "r");
  if (f == NULL) return;
  char achLine[512];
  while (fgets(achLine, sizeof(achLine), f) != NULL) {
    char achName[256];
    float x, y, z, h;
    if (achLine[0] == '#' || sscanf(achLine, "%255s %f %f %f %f", achName, &x, &y, &z, &h) != 5) continue;
    Level l;
    l.strName = achName;
    l.vSpot = FLOAT3D(x, y, z);
    l.fHeading = h;
    _aLevels.push_back(l);
  }
  fclose(f);
};

static void Read(void) {
  _bRead = TRUE;
  FILE *f = fopen((_fnmApplicationPath + "Mods\\UltraSam\\Models\\FirstRoom\\FirstRoom.txt").str_String, "r");
  if (f == NULL) {
    _strLast = "no Mods\\UltraSam\\Models\\FirstRoom\\FirstRoom.txt (tools/convert_firstroom.py, tools/deploy.ps1)";
    return;
  }
  char achLine[512];
  while (fgets(achLine, sizeof(achLine), f) != NULL) {
    char achFile[256];
    float a[8];
    INDEX iDoor = -1;
    if (sscanf(achLine, "part %255s %f %f %f %f", achFile, &a[0], &a[1], &a[2], &a[3]) == 5) {
      Part p;
      for (INDEX k = 0; k < 4; k++) p.afCol[k] = a[k];
      p.iDoor = -1;
      usmd::Load(p.md, (CTString("FirstRoom\\") + achFile).str_String, "first room");
      _aParts.push_back(p);
    } else if (sscanf(achLine, "door %255s %f %f %f %f", achFile, &a[0], &a[1], &a[2], &a[3]) == 5) {
      Part p;
      for (INDEX k = 0; k < 4; k++) p.afCol[k] = 1.0f;
      p.iDoor = (INDEX)_aDoors.size();
      usmd::Load(p.md, (CTString("FirstRoom\\") + achFile).str_String, "first room door");
      _aParts.push_back(p);
      Door d;
      d.vMove = FLOAT3D(a[0], a[1], a[2]);
      d.fSpeed = a[3];
      _aDoors.push_back(d);
    } else if (sscanf(achLine, "solid %f %f %f %f %f %f door %d", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &iDoor) == 7) {
      Box b;
      b.v0 = FLOAT3D(a[0], a[1], a[2]);
      b.v1 = FLOAT3D(a[3], a[4], a[5]);
      b.iDoor = iDoor;
      _aDoorBoxes.push_back(b);
    } else if (sscanf(achLine, "trigger %f %f %f %f %f %f", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5]) == 6) {
      _vTrig0 = FLOAT3D(a[0], a[1], a[2]);
      _vTrig1 = FLOAT3D(a[3], a[4], a[5]);
    } else if (sscanf(achLine, "spawn %f %f %f", &a[0], &a[1], &a[2]) == 3) {
      _vSpawn = FLOAT3D(a[0], a[1], a[2]);
    } else if (sscanf(achLine, "shop %f %f %f %f %f", &a[0], &a[1], &a[2], &a[3], &a[4]) == 5) {
      _vShop = FLOAT3D(a[0], a[1], a[2]);
      _afShopN[0] = a[3];
      _afShopN[1] = a[4];
    } else if (sscanf(achLine, "exit %f %f %f", &a[0], &a[1], &a[2]) == 3) {
      _vExit = FLOAT3D(a[0], a[1], a[2]);
    }
  }
  fclose(f);
  INDEX ctOk = 0;
  for (size_t i = 0; i < _aParts.size(); i++) if (_aParts[i].md.bOk) ctOk++;
  _bReadOk = ctOk > 0;
  _strLast.PrintF("read: %d of %d parts, %d doors", ctOk, (INDEX)_aParts.size(), (INDEX)_aDoors.size());
};

static FLOAT3D ToWorld(const FLOAT3D &vLocal) { return _vRoot + (vLocal * U()) * _m; };
static FLOAT3D ToLocal(const FLOAT3D &vWorld) { return ((vWorld - _vRoot) * !_m) / U(); };

// (a door's share open now: its halves at their speed, no easing - Door's MoveTowards)
static FLOAT DoorOpen(INDEX iDoor) {
  if (_iState != S_OPEN) return 0.0f;
  const Door &d = _aDoors[iDoor];
  const FLOAT fLen = d.vMove.Length();
  return fLen > 0.0f ? Clamp((Now() - _tmOpen) * d.fSpeed / fLen, 0.0f, 1.0f) : 1.0f;
};

static BOOL InsideLocal(const FLOAT3D &v, FLOAT fGrow) {
  for (INDEX i = 0; i < 3; i++) {
    const FLOAT *b = INSIDES[i];
    if (v(1) > b[0] - fGrow && v(1) < b[3] + fGrow && v(2) > b[1] - fGrow && v(2) < b[4] + fGrow && v(3) > b[2] - fGrow &&
      v(3) < b[5] + fGrow) return TRUE;
  }
  return FALSE;
};

// its walls in the world, once stood
static void BuildTris(void) {
  _aTris.clear();
  _aFloors.clear();
  for (size_t i = 0; i < _aParts.size(); i++) {
    const usmd::Model &md = _aParts[i].md;
    if (!md.bOk || _aParts[i].iDoor >= 0) continue;
    for (size_t k = 0; k + 2 < md.auIdx.size(); k += 3) {
      Tri t;
      const float *p0 = &md.afPos[md.auIdx[k] * 3], *p1 = &md.afPos[md.auIdx[k + 1] * 3], *p2 = &md.afPos[md.auIdx[k + 2] * 3];
      t.v0 = ToWorld(FLOAT3D(p0[0], p0[1], p0[2]));
      t.v1 = ToWorld(FLOAT3D(p1[0], p1[1], p1[2]));
      t.v2 = ToWorld(FLOAT3D(p2[0], p2[1], p2[2]));
      t.n = (t.v1 - t.v0) * (t.v2 - t.v0);
      if (t.n.Length() < 1e-6f) continue;
      t.n.SafeNormalize();
      for (INDEX a = 1; a <= 3; a++) {
        t.vMin(a) = Min(t.v0(a), Min(t.v1(a), t.v2(a)));
        t.vMax(a) = Max(t.v0(a), Max(t.v1(a), t.v2(a)));
      }
      // (the floor-like ones: its floors - stood on, not pushed out of)
      if (t.n(2) > 0.7f) _aFloors.push_back(t);
      else _aTris.push_back(t);
    }
  }
};

static void Place(const FLOAT3D &vSpot, FLOAT fHeading) {
  _fHeading = fHeading;
  MakeRotationMatrixFast(_m, ANGLE3D(fHeading, 0, 0));
  // (its final door's middle, on its floor, at the spot; its way out - its -z - the way he looks)
  _vRoot = vSpot - (_vExit * U()) * _m;
  _bPlaced = TRUE;
  BuildTris();
  // (its shop where ULTRAKILL's stands: its screen's way - (nx, nz) - as a heading: forward is (-sin h, 0, -cos h))
  FLOAT3D vN = FLOAT3D(_afShopN[0], 0, _afShopN[1]) * _m;
  ANGLE3D aShop;
  DirectionVectorToAngles(vN.SafeNormalize(), aShop);
  shop::PlaceAt(ToWorld(_vShop), aShop(1));
  US_LOG(SB_TAG " first room: stood at %.1f %.1f %.1f, heading %.0f (%d walls' triangles)\n", _vRoot(1), _vRoot(2),
    _vRoot(3), _fHeading, (INDEX)_aTris.size());
};

// (its floor under a point: the highest of its floors' triangles there at most fUp over it; FALSE - none)
static BOOL FloorUnder(const FLOAT3D &vAt, FLOAT fUp, FLOAT &fY, FLOAT3D &vN) {
  BOOL bAny = FALSE;
  for (size_t i = 0; i < _aFloors.size(); i++) {
    const Tri &t = _aFloors[i];
    if (vAt(1) < t.vMin(1) || vAt(1) > t.vMax(1) || vAt(3) < t.vMin(3) || vAt(3) > t.vMax(3)) continue;
    // (inside it seen from above: the same side of its three edges)
    const FLOAT3D a = t.v0, b = t.v1, c = t.v2;
    const FLOAT e0 = (b(1) - a(1)) * (vAt(3) - a(3)) - (b(3) - a(3)) * (vAt(1) - a(1));
    const FLOAT e1 = (c(1) - b(1)) * (vAt(3) - b(3)) - (c(3) - b(3)) * (vAt(1) - b(1));
    const FLOAT e2 = (a(1) - c(1)) * (vAt(3) - c(3)) - (a(3) - c(3)) * (vAt(1) - c(1));
    if (!((e0 >= 0 && e1 >= 0 && e2 >= 0) || (e0 <= 0 && e1 <= 0 && e2 <= 0))) continue;
    // (its height there: its plane's)
    const FLOAT y = a(2) - (t.n(1) * (vAt(1) - a(1)) + t.n(3) * (vAt(3) - a(3))) / t.n(2);
    if (y > vAt(2) + fUp || (bAny && y <= fY)) continue;
    fY = y;
    vN = t.n;
    bAny = TRUE;
  }
  return bAny;
};

// UsMove's floor hook: its floor within reach under his feet
static BOOL FloorHook(CEntity *pen, FLOAT fReach, FLOAT3D &vNormal, FLOAT &fGap) {
  if (!us_bFirstRoomOn || !_bPlaced || pen == NULL) return FALSE;
  const FLOAT3D vFeet = pen->GetPlacement().pl_PositionVector;
  FLOAT fY = 0.0f;
  if (!FloorUnder(vFeet, 0.3f, fY, vNormal)) return FALSE;
  const FLOAT fDown = vFeet(2) - fY;
  if (fDown > fReach) return FALSE;
  fGap = Max(fDown, 0.0f);
  return TRUE;
};

// the closest point of a triangle to a point (Ericson's)
static FLOAT3D Closest(const FLOAT3D &p, const FLOAT3D &a, const FLOAT3D &b, const FLOAT3D &c) {
  const FLOAT3D ab = b - a, ac = c - a, ap = p - a;
  const FLOAT d1 = ab % ap, d2 = ac % ap;
  if (d1 <= 0.0f && d2 <= 0.0f) return a;
  const FLOAT3D bp = p - b;
  const FLOAT d3 = ab % bp, d4 = ac % bp;
  if (d3 >= 0.0f && d4 <= d3) return b;
  const FLOAT vc = d1 * d4 - d3 * d2;
  if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) return a + ab * (d1 / (d1 - d3));
  const FLOAT3D cp = p - c;
  const FLOAT d5 = ab % cp, d6 = ac % cp;
  if (d6 >= 0.0f && d5 <= d6) return c;
  const FLOAT vb = d5 * d2 - d1 * d6;
  if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) return a + ac * (d2 / (d2 - d6));
  const FLOAT va = d3 * d6 - d5 * d4;
  if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
  const FLOAT denom = 1.0f / (va + vb + vc);
  return a + ab * (vb * denom) + ac * (vc * denom);
};

// the player kept in: his body's spheres out of its walls, out of its shut door's halves; not below its floor inside it
static void KeepIn(CEntity *pen) {
  CMovableEntity *pmen = (CMovableEntity *)pen;
  CPlacement3D pl = pen->GetPlacement();
  FLOAT3D vP = pl.pl_PositionVector;
  const FLOAT3D vUp(0, 1, 0);
  const FLOAT R = 0.45f;
  static const FLOAT afH[3] = { 0.5f, 1.1f, 1.65f };
  FLOAT3D vPushAll(0, 0, 0);
  for (INDEX it = 0; it < 2; it++) {
    for (INDEX s = 0; s < 3; s++) {
      const FLOAT3D c = vP + vUp * afH[s];
      for (size_t i = 0; i < _aTris.size(); i++) {
        const Tri &t = _aTris[i];
        if (c(1) < t.vMin(1) - R || c(1) > t.vMax(1) + R || c(2) < t.vMin(2) - R || c(2) > t.vMax(2) + R ||
          c(3) < t.vMin(3) - R || c(3) > t.vMax(3) + R) continue;
        const FLOAT3D q = Closest(c, t.v0, t.v1, t.v2);
        FLOAT3D d = c - q;
        const FLOAT fD = d.Length();
        if (fD >= R) continue;
        // (on it exactly: out along its face)
        const FLOAT3D vOut = fD > 1e-4f ? d / fD : t.n;
        const FLOAT3D vPush = vOut * (R - fD);
        vP += vPush;
        vPushAll += vPush;
      }
    }
  }
  // (the door's halves while shut or sliding: boxes, moved by their share open)
  const FLOAT3D vL = ToLocal(vP);
  const FLOAT r = R / U();
  for (size_t i = 0; i < _aDoorBoxes.size(); i++) {
    const Box &b = _aDoorBoxes[i];
    const FLOAT3D vOff = b.iDoor >= 0 && b.iDoor < (INDEX)_aDoors.size() ? _aDoors[b.iDoor].vMove * DoorOpen(b.iDoor) : FLOAT3D(0, 0, 0);
    const FLOAT x0 = b.v0(1) + vOff(1) - r, x1 = b.v1(1) + vOff(1) + r, z0 = b.v0(3) + vOff(3) - r, z1 = b.v1(3) + vOff(3) + r;
    if (vL(1) <= x0 || vL(1) >= x1 || vL(3) <= z0 || vL(3) >= z1 || vL(2) > b.v1(2) || vL(2) + 1.9f / U() < b.v0(2)) continue;
    // (out the nearest way along z - the door's thin way)
    FLOAT3D vNew = vL;
    vNew(3) = (vL(3) - z0 < z1 - vL(3)) ? z0 : z1;
    const FLOAT3D vW = ToWorld(vNew);
    vPushAll += vW - vP;
    vP = vW;
  }
  // (on its floor: not through it - where Sam's ground there is lower)
  BOOL bClamped = FALSE;
  {
    FLOAT fY = 0.0f;
    FLOAT3D vFN;
    const BOOL bFell = _bLastFeet && _vLastFeet(2) > vP(2);
    const FLOAT fReachUp = bFell ? Max(0.6f, _vLastFeet(2) - vP(2) + 0.05f) : 0.6f;
    if (FloorUnder(vP, fReachUp, fY, vFN) && vP(2) < fY - 0.02f &&
      (vP(2) > fY - 0.6f || (bFell && _vLastFeet(2) >= fY - 0.05f))) {
      vPushAll += FLOAT3D(0, fY - vP(2), 0);
      vP(2) = fY;
      bClamped = TRUE;
      _ctClamps++;
    }
  }
  _vLastFeet = vP;
  _bLastFeet = TRUE;
  if (vPushAll.Length() < 1e-4f) return;
  pl.pl_PositionVector = vP;
  pen->SetPlacement(pl);
  // (its speed into what pushed him gone)
  FLOAT3D vN = vPushAll;
  vN.SafeNormalize();
  const FLOAT fInto = pmen->en_vCurrentTranslationAbsolute % vN;
  if (fInto < 0.0f) pmen->en_vCurrentTranslationAbsolute -= vN * fInto;
  if (bClamped && pmen->en_vCurrentTranslationAbsolute(2) < 0.0f) pmen->en_vCurrentTranslationAbsolute(2) = 0.0f;
  _ctPushes++;
};

// (the start: V1 at the pit's top, falling as ULTRAKILL's does - 100 u/s down -, the music held)
static void StartFall(CEntity *pen) {
  const FLOAT3D vTop = ToWorld(FLOAT3D(_vSpawn(1), Min(_vSpawn(2), 110.0f), _vSpawn(3)));
  const FLOAT3D vDown(0, -100.0f * U(), 0);
  physics::PlaceNow(pen, CPlacement3D(vTop, ANGLE3D(_fHeading, 0, 0)), &vDown);
  _vLastFeet = vTop;
  _bLastFeet = TRUE;
  _iState = S_FALL;
  music::Hold(TRUE);
  _strLast = "falling down its pit";
  US_LOG(SB_TAG " first room: %s\n", _strLast.str_String);
};

void OnStep(CEntity *pen) {
  static BOOL bHooked = FALSE;
  if (!bHooked) {
    bHooked = TRUE;
    usmove::SetFloorHook(&FloorHook);
  }
  if (!us_bFirstRoomOn || pen == NULL || !(pen->GetFlags() & ENF_ALIVE)) {
    _bInside = FALSE;
    return;
  }
  if (!_bRead) Read();
  if (!_bReadOk) {
    music::Hold(FALSE);
    return;
  }
  // (a level of ours, the first look after its load - its intro over: during it the player isn't at the start yet -:
  // stood; a start there - he's at its spot - its fall; else open)
  if (!_bLooked && _iLevel >= 0 && (player::PropEntity(pen, player::PROP_CAMERA) != NULL ||
    player::PropEntity(pen, player::PROP_ACTION_MARKER) != NULL)) return;
  if (!_bLooked) {
    _bLooked = TRUE;
    if (_iLevel >= 0) {
      const Level &l = _aLevels[_iLevel];
      Place(l.vSpot, l.fHeading);
      const FLOAT3D vAt = pen->GetPlacement().pl_PositionVector;
      FLOAT3D vFlat = vAt - l.vSpot;
      const FLOAT fUpDown = Abs(vFlat(2));
      vFlat(2) = 0.0f;
      // (the level just begun - its intro may have walked him off its spot (the Dunes') - or he's at the spot)
      const BOOL bFresh = Now() < 90.0f;
      US_LOG(SB_TAG " first room: the first look at %.1f s, %.1f m from its spot\n", Now(), vFlat.Length());
      if (bFresh || (vFlat.Length() < 4.0f && fUpDown < 3.0f)) {
        StartFall(pen);
      } else {
        _iState = S_OPEN;
        _tmOpen = Now() - 100.0f;
        music::Hold(FALSE);
        _strLast = "stood open (a save elsewhere in the level)";
      }
    }
  }
  if (!_bPlaced) return;
  KeepIn(pen);
  const FLOAT3D vL = ToLocal(pen->GetPlacement().pl_PositionVector);
  if (_iState == S_FALL && vL(2) < FLOOR + 2.0f) {
    _iState = S_ROOM;
    _strLast = "landed in it";
  }
  // (its FinalDoorOpener: in its trigger - the alarm; a second later the halves slide and the music starts)
  const BOOL bInTrig = vL(1) > _vTrig0(1) && vL(1) < _vTrig1(1) && vL(3) > _vTrig0(3) && vL(3) < _vTrig1(3) &&
    vL(2) > _vTrig0(2) && vL(2) < _vTrig1(2);
  if ((_iState == S_ROOM || _iState == S_FALL) && bInTrig) {
    _iState = S_ALARM;
    _tmAlarm = Now();
    feel::Play(feel::SND_DOORALARM);
    _strLast = "the door's alarm";
    US_LOG(SB_TAG " first room: %s\n", _strLast.str_String);
  }
  if (_iState == S_ALARM && Now() - _tmAlarm >= 1.0f) {
    _iState = S_OPEN;
    _tmOpen = Now();
    feel::Play(feel::SND_DOOROPEN);
    feel::Play(feel::SND_DOORDRONE);
    music::Hold(FALSE);
    _strLast = "the door opening, the music on";
    US_LOG(SB_TAG " first room: %s\n", _strLast.str_String);
  }
};

static std::vector<float> _afV;
static std::vector<UBYTE> _aubC;

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  _bInside = FALSE;
  if (!us_bFirstRoomOn || !_bPlaced || !_bReadOk || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL ||
    _pGfx->GetCurrentAPI() != GAT_OGL || !apr.IsPerspective()) return;
  const FLOAT3D vEye = apr->pr_ViewerPlacement.pl_PositionVector;
  if ((vEye - _vRoot).Length() > 400.0f) return;
  _bInside = InsideLocal(ToLocal(vEye), 0.3f);
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  // (from inside: over Sam's world, in a slice of depth of its own - behind the gun's)
  const float *pfRange = _bInside ? INSIDE_RANGE : afRange;
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  // its light: inside, its own (ULTRAKILL's room is lit); outside, Sam's picture by its door (D-025)
  static particles::LightCache lc;
  FLOAT afL[3] = { 0.9f, 0.9f, 0.9f };
  if (!_bInside) particles::CachedLight(pdp, apr, ToWorld(FLOAT3D(_vExit(1), FLOOR + 2.0f, _vExit(3))), lc, afL);
  for (size_t i = 0; i < _aParts.size(); i++) {
    usmd::Model &md = _aParts[i].md;
    if (!md.bOk) continue;
    const FLOAT3D vOff = _aParts[i].iDoor >= 0 ? _aDoors[_aParts[i].iDoor].vMove * DoorOpen(_aParts[i].iDoor) : FLOAT3D(0, 0, 0);
    const INDEX ctV = (INDEX)md.afPos.size() / 3;
    _afV.resize(ctV * 3);
    _aubC.resize(ctV * 4);
    for (INDEX v = 0; v < ctV; v++) {
      FLOAT3D vView;
      aprC->PreClip(ToWorld(FLOAT3D(md.afPos[v * 3], md.afPos[v * 3 + 1], md.afPos[v * 3 + 2]) + vOff), vView);
      _afV[v * 3] = vView(1);
      _afV[v * 3 + 1] = vView(2);
      _afV[v * 3 + 2] = vView(3);
      for (INDEX k = 0; k < 3; k++) _aubC[v * 4 + k] = (UBYTE)Clamp(afL[k] * _aParts[i].afCol[k] * 255.0f, 0.0f, 255.0f);
      _aubC[v * 4 + 3] = 255;
    }
    vmdraw::DrawWorld(afProj, pfRange, usmd::Texture(md), &_afV[0], &md.afUV[0], &_aubC[0], ctV, &md.auIdx[0],
      (int)md.auIdx.size());
  }
  vmdraw::End();
};

void Reset(const CTString &strLevel) {
  if (_aLevels.empty()) ReadLevels();
  _iLevel = -1;
  for (size_t i = 0; i < _aLevels.size(); i++) if (_aLevels[i].strName == strLevel) _iLevel = (INDEX)i;
  _bPlaced = FALSE;
  _bLooked = FALSE;
  _bInside = FALSE;
  _iState = S_NONE;
  _aTris.clear();
  _aFloors.clear();
  _bLastFeet = FALSE;
  // (its music held from the load on: let go at the first look if it's not a start)
  music::Hold(us_bFirstRoomOn && _iLevel >= 0);
};

BOOL Inside(void) { return _bInside; };

BOOL Here(void) { return us_bFirstRoomOn && _iLevel >= 0; };

const float *InsideRange(void) { return INSIDE_RANGE; };

void StartHere(CEntity *pen) {
  if (pen == NULL) return;
  if (!_bRead) Read();
  if (!_bReadOk) {
    US_LOG(SB_TAG " first room: %s\n", _strLast.str_String);
    return;
  }
  _bLooked = TRUE;
  const CPlacement3D pl = pen->GetPlacement();
  Place(pl.pl_PositionVector, pl.pl_OrientationAngle(1));
  StartFall(pen);
};

void GoLocal(CEntity *pen, const char *strArgs) {
  FLOAT x = 0, y = 0, z = 0, h = 0;
  if (pen == NULL || !_bPlaced || sscanf(strArgs, "%f %f %f %f", &x, &y, &z, &h) < 3) return;
  const FLOAT3D vStill(0, 0, 0);
  physics::PlaceNow(pen, CPlacement3D(ToWorld(FLOAT3D(x, y, z)), ANGLE3D(_fHeading + h, 0, 0)), &vStill);
  _vLastFeet = ToWorld(FLOAT3D(x, y, z));
  _bLastFeet = TRUE;
};

CTString Status(void) {
  static const char *astr[] = { "none", "falling", "in it", "the alarm", "open" };
  CTString strWhere = "not stood";
  if (_bPlaced) strWhere.PrintF("stood at %.1f %.1f %.1f heading %.0f", _vRoot(1), _vRoot(2), _vRoot(3), _fHeading);
  return CTString(0, "first room %s: %s, level %d; %s (door %.2f), inside %d; %u pushes, %u floor holds; last: %s",
    us_bFirstRoomOn ? "on" : "off", strWhere.str_String, _iLevel, astr[Clamp(_iState, 0L, 4L)],
    _aDoors.empty() ? 0.0f : DoorOpen(0), _bInside, _ctPushes, _ctClamps, _strLast.str_String);
};

}; // namespace

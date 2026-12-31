/* UltraSam - the view as it's drawn. See Aim.h. */
#include "StdH.h"
#include "Aim.h"
#include "Keys.h"
#include "Player.h"
#include "SBridge.h"

namespace aim {

INDEX us_bAimAsSeen = TRUE;

static const INDEX PS_FLAGS = 20;           // Game's CPlayerSettings: its flags (RawMouse.cpp)
static const ULONG PSF_SHARP = 1UL << 5;    // PSF_SHARPTURNING
static FLOAT _fAheadMax = 0.0f, _fAheadLast = 0.0f;
static ULONG _ctSeen = 0;

static BOOL Sharp(CEntity *pen) {
  return (*(ULONG *)(((CPlayerEntity *)pen)->en_pcCharacter.pc_aubAppearance + PS_FLAGS) & PSF_SHARP) != 0;
};

ANGLE3D Ahead(CEntity *pen) {
  // (tests ignoring the real input hold the action's turn: none of it drawn)
  if (pen == NULL || keys::us_bIgnoreKeys) return ANGLE3D(0, 0, 0);
  const ANGLE3D *paLast = (const ANGLE3D *)player::Prop(pen, player::PROP_LAST_ROTATION);
  const ANGLE3D *paLocal = (const ANGLE3D *)player::Prop(pen, player::PROP_LOCAL_ROTATION);
  if (paLast == NULL || paLocal == NULL) return ANGLE3D(0, 0, 0);
  return ANGLE3D((*paLocal)(1) - (*paLast)(1), (*paLocal)(2) - (*paLast)(2), 0);
};

CPlacement3D Seen(CEntity *pen, BOOL bLerped) {
  CPlayerEntity *ppl = (CPlayerEntity *)pen;
  if (!us_bAimAsSeen || !Sharp(pen)) return IWorld::GetViewpoint(ppl, bLerped);
  // (its turn as drawn: the view the tick left and the mouse since - the pitch kept in its 90 degrees, as there)
  CPlacement3D plView = ppl->en_plViewpoint;
  const ANGLE3D aAhead = Ahead(pen);
  plView.pl_OrientationAngle += aAhead;
  plView.pl_OrientationAngle(2) = Clamp(plView.pl_OrientationAngle(2), -90.0f, 90.0f);
  CPlacement3D plBody = pen->GetPlacement();
  if (bLerped) {
    // (its place between the ticks, as the frame draws it; the body turned as far as the last action took it)
    const FLOAT f = _pTimer->GetLerpFactor();
    plView.pl_PositionVector = Lerp(ppl->en_plLastViewpoint.pl_PositionVector, ppl->en_plViewpoint.pl_PositionVector, f);
    plBody.pl_PositionVector = pen->GetLerpedPlacement().pl_PositionVector;
  }
  plView.RelativeToAbsoluteSmooth(plBody);
  _ctSeen++;
  _fAheadLast = Max(Abs(aAhead(1)), Abs(aAhead(2)));
  _fAheadMax = Max(_fAheadMax, _fAheadLast);
  return plView;
};

CTString Status(void) {
  CEntity *pen = player::Local();
  return CTString(0, "aim %s (view %s): %lu views as drawn; ahead of the tick's %.2f deg last, %.2f at most",
    us_bAimAsSeen ? "as seen" : "the tick's", pen == NULL ? "-" : Sharp(pen) ? "sharp" : "lerped", _ctSeen, _fAheadLast,
    _fAheadMax);
};

}; // namespace

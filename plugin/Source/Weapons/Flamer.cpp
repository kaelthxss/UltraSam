/* UltraSam - Sam's flamethrower overheating. See Flamer.h. */
#include "StdH.h"
#include "Flamer.h"
#include "SamGame.h"
#include "Feel.h"
#include "Particles.h"
#include "Aim.h"
#include "GameTime.h"

namespace flamer {

INDEX us_bFlamerHeat = TRUE;
FLOAT us_fFlamerHeatTime = 2.0f;
// (a second: taps 0.4 s apart came out as two flames every 0.8 s - Sam's flamer swallows a press in its fire-end clip -
// and half a second's rest cooled them all off between; 2026-12-02)
FLOAT us_fFlamerRest = 1.0f;
FLOAT us_fFlamerCooldown = 7.0f;
FLOAT us_fFlamerLowerDown = 0.10f;
FLOAT us_fFlamerLowerPitch = 15.0f;

static const FLOAT U = 1.9f / 2.9f;
// its barrel's end in the view (u: right, up, ahead) - the gasoline's muzzle (Gasoline.cpp), ULTRAKILL's Shootpoint
static const FLOAT3D BARREL(0.5f, -0.42f, -1.61f);
static const FLOAT BARREL_REACH = 0.48f;   // m from where it's held to its barrel's end
static const FLOAT STEAM_EVERY = 0.3f;     // s: a puff of the shotgun's heat sinks' steam (ShotgunHeat1)
static const FLOAT LOWER_IN = 0.25f, LOWER_OUT = 0.4f;   // s lowering it, raising it again
static const FLOAT FLAME_TIME = 0.1f;      // s of fire one of its flames is (held: one every 0.1 s - FlamerFire)

static FLOAT _fHeat = 0.0f;      // s of its flames, cooling after a rest with none
static FLOAT _fQuiet = 1000.0f;  // s since its last flame
static FLOAT _fHot = 0.0f;       // s of its cooldown left
static ULONG _ulFlame = 0;       // his weapons' last flame as last seen (its id), 0 none
static FLOAT _tmDown = -1000.0f, _tmUp = -1000.0f;   // ticks it began going down, up again
static FLOAT _fSteam = 0.0f;
static BOOL _bInHand = FALSE, _bTicked = FALSE, _bSteaming = FALSE, _bDown = FALSE;
static ULONG _ctOverheats = 0, _ctHeldOff = 0, _ctPuffs = 0, _ctFlames = 0;

void OnAction(CEntity *pen, CPlayerAction &pa, CEntity *penFlame) {
  _bInHand = TRUE;
  _bTicked = TRUE;
  // a flame out since the last action: a new last flame, or none after one - its stop's (FlamerStop fires one and lets
  // go of it in the same tick)
  const ULONG ulFlame = penFlame != NULL ? penFlame->en_ulID : 0;
  const BOOL bFlame = ulFlame != _ulFlame;
  _ulFlame = ulFlame;
  if (!us_bFlamerHeat) {
    _fHeat = _fHot = 0.0f;
    return;
  }
  // (overheated: his fire off - nothing of it burns till it's cool; its stop's flame no heat)
  if (_fHot > 0.0f) {
    if (pa.pa_ulButtons & game::PLACT_FIRE) _ctHeldOff++;
    pa.pa_ulButtons &= ~game::PLACT_FIRE;
    return;
  }
  if (!bFlame) return;
  _ctFlames++;
  _fHeat += FLAME_TIME;
  _fQuiet = 0.0f;
  if (_fHeat < Max(us_fFlamerHeatTime, 0.1f) - 0.001f) return;
  // overheated: the Jackhammer's cooldown, the heat sinks' hiss
  _fHeat = 0.0f;
  _fHot = Max(us_fFlamerCooldown, 0.1f);
  _ctOverheats++;
  _fSteam = 0.0f;
  pa.pa_ulButtons &= ~game::PLACT_FIRE;
  feel::Play(feel::SND_SHOTGUNHISS);
};

FLOAT Lowered(void) {
  const DOUBLE tm = gametime::Drawn();
  FLOAT f = _bDown ? Clamp((FLOAT)((tm - _tmDown) / LOWER_IN), 0.0f, 1.0f) :
    1.0f - Clamp((FLOAT)((tm - _tmUp) / LOWER_OUT), 0.0f, 1.0f);
  return f * f * (3.0f - 2.0f * f);
};

void OnStep(CEntity *pen) {
  const FLOAT dt = _pTimer->TickQuantum;
  if (_fHot > 0.0f) {
    _fHot = Max(_fHot - dt, 0.0f);
  } else {
    // its heat cools at the rate it came, but only after a rest with no flame: tapped, it heats as held
    _fQuiet = Min(_fQuiet + dt, 1000.0f);
    if (_fQuiet > us_fFlamerRest + 0.001f) _fHeat = Max(_fHeat - dt, 0.0f);
  }
  // (out of his hand: none of its flames watched - back in it, none of them burning)
  if (!_bTicked) {
    _bInHand = FALSE;
    _ulFlame = 0;
  }
  _bTicked = FALSE;
  // its look: down while it's hot in hand, up again as it cools (or is put away)
  const BOOL bDown = _bInHand && _fHot > 0.0f;
  if (bDown != _bDown) {
    const FLOAT tm = _pTimer->CurrentTick();
    const FLOAT fNow = Lowered();
    // (from where it is: a turn midway starts from there)
    if (bDown) _tmDown = tm - fNow * LOWER_IN;
    else _tmUp = tm - (1.0f - fNow) * LOWER_OUT;
    _bDown = bDown;
  }
  // the Jackhammer's steam heard while it cools in hand (its loop ours on the turns only - the Jackhammer's own between)
  if (bDown != _bSteaming) {
    feel::Loop(feel::SND_HAMMERSTEAM, bDown);
    _bSteaming = bDown;
  }
  if (!bDown || pen == NULL) return;
  _fSteam -= dt;
  if (_fSteam > 0.0f) return;
  _fSteam = STEAM_EVERY;
  // (out of its barrel's end, lowered: down by its drop and its turn)
  const FLOAT fLow = Lowered();
  const FLOAT fPitch = us_fFlamerLowerPitch * fLow;
  const FLOAT3D vIn = BARREL * U + FLOAT3D(0.0f, -us_fFlamerLowerDown * fLow - BARREL_REACH * Sin(fPitch),
    BARREL_REACH * (1.0f - Cos(fPitch)));
  const CPlacement3D plView = aim::Seen(pen, FALSE);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  particles::Spawn("ShotgunHeat1", plView.pl_PositionVector + vIn * m, FLOAT3D(0, 0, -1) * m, FLOAT3D(0, 1, 0) * m);
  _ctPuffs++;
};

void Reset(void) {
  _fHeat = _fHot = _fSteam = 0.0f;
  _fQuiet = 1000.0f;
  _ulFlame = 0;
  _tmDown = _tmUp = -1000.0f;
  _bInHand = _bTicked = _bDown = FALSE;
  if (_bSteaming) feel::Loop(feel::SND_HAMMERSTEAM, FALSE);
  _bSteaming = FALSE;
};

CTString Status(void) {
  return CTString(0, "flamer: overheating %s (%.1f s of flames, cooling after %.2f s with none, %.1f s overheated); heat "
    "%.2f s, %.2f s since a flame, overheated %.2f s left, lowered %.2f%s; %u flames, %u overheats, %u fires held off, %u "
    "steam puffs", us_bFlamerHeat ? "on" : "off", us_fFlamerHeatTime, us_fFlamerRest, us_fFlamerCooldown, _fHeat,
    Min(_fQuiet, 999.0f), _fHot, Lowered(), _bInHand ? ", in hand" : "", _ctFlames, _ctOverheats, _ctHeldOff, _ctPuffs);
};

}; // namespace

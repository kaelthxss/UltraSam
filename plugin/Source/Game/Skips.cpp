/* UltraSam - no level intros, no Netricsa. See Skips.h. */
#include "StdH.h"
#include "Skips.h"
#include "SamGame.h"
#include "SBridge.h"
#include "Player.h"
#include "Movement.h"
#include "LevelStats.h"

namespace skips {

INDEX us_bSkipIntros = TRUE;
INDEX us_bNoNetricsa = TRUE;

static ULONG _ctIntros = 0, _ctNetricsa = 0;
static BOOL _bFirePressed = FALSE, _bInIntro = FALSE;

void OnAction(CEntity *pen, CPlayerAction &pa, BOOL bFresh) {
  // (the game's ending - its last boss dead: played as Sam made it, his own fire cutting its cameras if he likes)
  if (!us_bSkipIntros || pen == NULL || levelstats::GameEnding()) return;
  // (CPlayer's m_penCamera: set while an intro plays)
  const BOOL bIntro = player::PropEntity(pen, player::PROP_CAMERA) != NULL;
  if (bIntro && !_bInIntro) _ctIntros++;
  _bInIntro = bIntro;
  if (!bIntro) {
    _bFirePressed = FALSE;
    return;
  }
  // (a press, then a let go - his fire skips it on a press)
  if (bFresh) _bFirePressed = !_bFirePressed;
  if (_bFirePressed) pa.pa_ulButtons |= game::PLACT_FIRE;
  else pa.pa_ulButtons &= ~game::PLACT_FIRE;
};

// (CPlayer's m_bEndOfLevel - its stats shown at a level's end, its action marker waiting till they're closed - and
// m_bEndOfGame)
static const ULONG PROP_END_OF_LEVEL = (401UL << 8) | 96;
static const ULONG PROP_END_OF_GAME = (401UL << 8) | 97;
static ULONG _ctLevelEnds = 0;

void OnFrame(void) {
  if (!us_bNoNetricsa || GetGameAPI() == NULL) return;
  // (its state: 1 on, 2 turning on - closed its own way, 3 turning off)
  // (the game's end: its stats left on - closing them is what ends the game, its high score)
  CEntity *pen = movement::Tracked();
  if (pen != NULL && player::PropIndex(pen, PROP_END_OF_GAME, 0) != 0) return;
  const int iComp = GetGameAPI()->GetCompState();
  if (iComp == 1 || iComp == 2) {
    GetGameAPI()->SetCompState(3);
    _ctNetricsa++;
  }
  // (a level's end: let go at once - what closing its stats does (Computer.cpp's ExitRequested): his marker goes on to
  // the next level. Netricsa only closed, he waited there for good - the owner stuck at Hatshepsut's end, 2026-10-21;
  // a save made there loads waiting with its stats never opened - let go the same)
  INDEX *piEnd = pen != NULL ? (INDEX *)player::Prop(pen, PROP_END_OF_LEVEL) : NULL;
  if (piEnd != NULL && *piEnd != 0) {
    *piEnd = 0;
    _ctLevelEnds++;
    US_LOG(SB_TAG " skips: a level's end - its stats skipped, on to the next level\n");
  }
};

CTString Status(void) {
  return CTString(0, "skips: intros %s (%u skipped), Netricsa %s (%u closed, %u level ends let go)",
    us_bSkipIntros ? "skipped" : "kept",
    _ctIntros, us_bNoNetricsa ? "closed" : "kept", _ctNetricsa, _ctLevelEnds);
};

}; // namespace

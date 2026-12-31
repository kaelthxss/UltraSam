/* UltraSam - Sam's shadow maps made ahead and kept for the level (the owner's TSE stream, 2026-11-18: "frames drop when
 * you jump in open places... even on my hardware" - docs/PERF.md 12).
 * Sam makes a polygon's shadow map the first time it's drawn and lets maps go (CGfxLibrary::ReduceShadows): ones not
 * drawn for 3x shd_tmFlushDelay (60-300 s), and - once they take more than shd_fCacheSize (the owner's 16 MB) - the
 * oldest, the wait for them cut down to 2 s at twice that size. An open level holds more: a jump onto a new view makes
 * ~200 at once (the Citadel: frames to 26 ms), a turn back makes them again. His own cure, shd_bCacheAll (all made at
 * the level's load, none let go), is the player's persistent setting - not ours to change.
 * Ours, the same with the player's settings untouched: ReduceShadows run as with shd_bCacheAll on (it set for that call
 * only), and a new world's shadow maps made a few a frame until all are (a frame's budget of time) - Sam's own way
 * (CBrushArchive::CacheAllShadowmaps: CheckLayersUpToDate, Prepare, SetAsCurrent each). Kept till the next world.
 *   us_bShadowsAhead - 1 (default): ours; 0: Sam's own (what's made is let go by his rules from then on)
 *   us_fShadowsAheadMs - the making's time a frame (ms, default 2) */
#ifndef ULTRASAM_SHADOWSAHEAD_H
#define ULTRASAM_SHADOWSAHEAD_H

namespace shadows {

extern INDEX us_bShadowsAhead;
extern FLOAT us_fShadowsAheadMs;

// The patch of Sam's ReduceShadows.
void Init(void);
// A new world (or a save loaded): its maps made from the first.
void Reset(void);
// Before Sam draws a frame: a few more of the world's maps made, within the budget.
void OnPreDraw(void);
// Ours on: Sam's cache kept whole (nothing to let go of - OutOfBounds' flush skipped).
BOOL Keeping(void);
CTString Status(void);

}; // namespace

#endif

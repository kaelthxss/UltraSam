/* UltraSam - the pixel look (the owner's idea, 2026-10-20: "ULTRAKILL's pixels on everything"): Sam's world textures
 * small (us_iPixelSize - his tex_iNormalSize: 5, 32 px) and drawn nearest, no smoothing (us_iPixelFilter - his
 * gap_iTextureFiltering: 11, nearest with mipmaps) - ULTRAKILL's low-res point-filtered look.
 *
 * His own two settings kept while it's on (us_iPixelWasSize, us_iPixelWasFilter - persistent: a game quit with it on
 * saves his settings as ours, so they're put back from these) and put back when it's turned off. Turned by the variable
 * in our build alone: a player has the look as it is (D-081). */
#ifndef ULTRASAM_PIXELLOOK_H
#define ULTRASAM_PIXELLOOK_H

#include "StdH.h"

namespace pixellook {

extern INDEX us_bPixelLook;      // 1: the pixel look
extern INDEX us_iPixelSize;      // its textures' size (Sam's tex_iNormalSize: 5 = 32 px - his least - .. 9 = 512)
extern INDEX us_iPixelFilter;    // its filtering (Sam's gap_iTextureFiltering: 11 nearest with mipmaps, 10 none)
extern INDEX us_iPixelWasSize;   // (Sam's own while it's on; -1 none kept)
extern INDEX us_iPixelWasFilter;

// Every frame: turned on or off - Sam's settings set or put back, his textures refreshed.
void OnFrame(void);
// The game's settings' file being written (SavedSettings.h, InitStore): the player's own textures and filtering put in for it, as if the
// look had never been on; then ours again.
void ForFile(BOOL bHis);
// Before the world is drawn: his shadow maps smooth while it's on (us_bPixelSmoothShadows).
extern INDEX us_bPixelSmoothShadows;
// ...and his levels' stretched textures (laid on the world tiling us_fPixelSmoothTile metres or more - a slope's colour and
// shading, not a surface) the same way.
extern INDEX us_bPixelSmoothShade;
// ...and its sky never cut down (us_bPixelSkyHold): its own size, drawn nearest.
extern INDEX us_bPixelSkyHold;
extern FLOAT us_fPixelSmoothTile;
void OnPreDraw(void);
// (dev, 2026-11-15: the whole table by texture name swept each frame as well, as before - its cost to compare; and the
// table grown to so many names, as a long session's driver names grow it)
extern INDEX us_bPixelSweepAll;
void TestTable(INDEX ctNames);
// At the start: its hook on Sam's shadow maps' binding.
void Init(void);
// A new world: the shadow maps known forgotten.
void Reset(void);
CTString Status(void);

}; // namespace

#endif

/* UltraSam - our own pictures' files (assets_build: converted from the player's ULTRAKILL, D-002): TGA read as RGBA. */
#ifndef ULTRASAM_TGA_H
#define ULTRASAM_TGA_H

#include "StdH.h"
#include <vector>

namespace tga {

// A TGA (uncompressed or RLE, 24/32 bits) as RGBA rows top-down. FALSE: no such file, or not one of those.
BOOL Read(const CTString &strPath, INDEX &w, INDEX &h, std::vector<UBYTE> &aub);

}; // namespace

#endif

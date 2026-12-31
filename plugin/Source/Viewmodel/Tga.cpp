/* UltraSam - our own pictures' files. See Tga.h. */
#include "StdH.h"
#include "Tga.h"
#include <stdio.h>
#include <string.h>

namespace tga {

BOOL Read(const CTString &strPath, INDEX &w, INDEX &h, std::vector<UBYTE> &aub) {
  FILE *f = fopen(strPath.str_String, "rb");
  if (f == NULL) return FALSE;
  // (the whole file in one read, then its pixels from memory - a read a pixel was 95 MB a second: the HUD's pictures
  // took 0.8 s, 2026-10-27)
  fseek(f, 0, SEEK_END);
  const long lSize = ftell(f);
  fseek(f, 0, SEEK_SET);
  std::vector<UBYTE> aubFile(lSize > 0 ? (size_t)lSize : 0);
  const BOOL bRead = lSize >= 18 && fread(&aubFile[0], 1, (size_t)lSize, f) == (size_t)lSize;
  fclose(f);
  if (!bRead) return FALSE;
  const UBYTE *aubH = &aubFile[0];
  const INDEX iType = aubH[2], iBits = aubH[16];
  w = aubH[12] | (aubH[13] << 8);
  h = aubH[14] | (aubH[15] << 8);
  const BOOL bTop = (aubH[17] & 0x20) != 0;
  if (!((iType == 2 || iType == 10) && (iBits == 24 || iBits == 32) && w > 0 && h > 0 && w <= 4096 && h <= 4096)) {
    return FALSE;
  }
  const INDEX iBytes = iBits / 8;
  const size_t ctFile = aubFile.size();
  size_t i = 18 + aubH[0];
  std::vector<UBYTE> aubRaw(w * h * 4);
  for (INDEX p = 0; p < w * h;) {
    UBYTE aubPix[4] = { 0, 0, 0, 255 };
    INDEX ct = 1;
    BOOL bRepeat = FALSE;
    if (iType == 10) {
      if (i >= ctFile) return FALSE;
      const UBYTE ubHead = aubFile[i++];
      ct = (ubHead & 0x7F) + 1;
      bRepeat = (ubHead & 0x80) != 0;
      if (bRepeat) {
        if (i + iBytes > ctFile) return FALSE;
        memcpy(aubPix, &aubFile[i], iBytes);
        i += iBytes;
      }
    }
    for (INDEX k = 0; k < ct && p < w * h; k++, p++) {
      if (!bRepeat) {
        if (i + iBytes > ctFile) return FALSE;
        memcpy(aubPix, &aubFile[i], iBytes);
        i += iBytes;
      }
      UBYTE *d = &aubRaw[p * 4];
      d[0] = aubPix[2];
      d[1] = aubPix[1];
      d[2] = aubPix[0];
      d[3] = iBytes == 4 ? aubPix[3] : 255;
    }
  }
  aub.resize(w * h * 4);
  for (INDEX y = 0; y < h; y++) memcpy(&aub[y * w * 4], &aubRaw[(bTop ? y : h - 1 - y) * w * 4], w * 4);
  return TRUE;
};

}; // namespace

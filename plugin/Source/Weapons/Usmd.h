/* UltraSam - our small model files (Mods\UltraSam\Models\<name>.usmd, made by tools/convert_coin.py and
 * tools/convert_projectile.py out of the player's own ULTRAKILL - D-002): a mesh in ULTRAKILL's units on Sam's axes and its
 * texture, drawn by the plugin itself (VmDraw.h) and lit by Sam's picture around it (D-025). */
#pragma once
#include <vector>
#include <string>

namespace usmd {

struct Model {
  BOOL bTried, bOk;
  std::vector<float> afPos, afUV;   // u, Sam's axes
  std::vector<unsigned int> auIdx;
  FLOAT fReach;                     // u: its farthest point from its origin (a sphere about it holds all of it)
  std::string strTexture;
  INDEX w, h;
  std::vector<UBYTE> aubRGBA;
  unsigned int uGL;
  unsigned long ulGeneration;
  Model() : bTried(FALSE), bOk(FALSE), fReach(0.0f), w(0), h(0), uGL(0), ulGeneration(0) {}
};

// Read once (bTried after): Mods\UltraSam\Models\<strFile> and its texture beside it; logged as "<strWhat> model: ...".
BOOL Load(Model &m, const char *strFile, const char *strWhat);
// Its texture in the current GL context (made again when Sam's context is new); call between vmdraw::Begin and End.
unsigned int Texture(Model &m);

}

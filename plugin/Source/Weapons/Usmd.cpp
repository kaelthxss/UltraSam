/* UltraSam - our small model files. See Usmd.h. */
#include "StdH.h"
#include "Usmd.h"
#include "VmDraw.h"
#include "Tga.h"
#include "SBridge.h"
#include "Perf.h"
#include <stdio.h>
#include <string.h>

namespace usmd {

template<class T> static BOOL Get(FILE *f, T &t) { return fread(&t, sizeof(T), 1, f) == 1; };

// The file (little-endian): "USMD", version 1, the texture's 64-byte file name, the vertex and index counts; vertices
// (position, normal, uv - 8 floats); indices (uint32, triangles)
BOOL Load(Model &m, const char *strFile, const char *strWhat) {
  m.bTried = TRUE;
  const double dFrom = perf::Now();
  const CTString strDir = _fnmApplicationPath + "Mods\\UltraSam\\Models\\";
  FILE *f = fopen((strDir + strFile).str_String, "rb");
  if (f == NULL) {
    CPrintF(SB_TAG " %s model: missing (%s)\n", strWhat, strFile);
    return FALSE;
  }
  char achMagic[4], achTex[64];
  INDEX iVersion = 0, ctVerts = 0, ctIdx = 0;
  BOOL bOk = fread(achMagic, 1, 4, f) == 4 && memcmp(achMagic, "USMD", 4) == 0 && Get(f, iVersion) && iVersion == 1
    && fread(achTex, 1, 64, f) == 64 && Get(f, ctVerts) && Get(f, ctIdx) && ctVerts > 0 && ctVerts < 10000
    && ctIdx > 0 && ctIdx < 60000;
  achTex[63] = 0;
  if (bOk) {
    m.afPos.resize(ctVerts * 3);
    m.afUV.resize(ctVerts * 2);
    for (INDEX v = 0; bOk && v < ctVerts; v++) {
      float af[8];
      bOk = fread(af, sizeof(float), 8, f) == 8;
      memcpy(&m.afPos[v * 3], &af[0], 12);
      memcpy(&m.afUV[v * 2], &af[6], 8);
      m.fReach = Max(m.fReach, FLOAT3D(af[0], af[1], af[2]).Length());
    }
    m.auIdx.resize(ctIdx);
    bOk = bOk && fread(&m.auIdx[0], sizeof(unsigned int), ctIdx, f) == (size_t)ctIdx;
    for (INDEX k = 0; bOk && k < ctIdx; k++) bOk = m.auIdx[k] < (unsigned int)ctVerts;
  }
  fclose(f);
  m.strTexture = achTex;
  // (its texture beside it: a model in a folder of Models has its texture there)
  CTString strTexDir = strDir;
  const char *pchSlash = strrchr(strFile, '\\');
  if (pchSlash != NULL) {
    char achSub[256];
    const size_t ct = Min((size_t)(pchSlash - strFile + 1), sizeof(achSub) - 1);
    memcpy(achSub, strFile, ct);
    achSub[ct] = 0;
    strTexDir += achSub;
  }
  bOk = bOk && tga::Read(strTexDir + achTex, m.w, m.h, m.aubRGBA);
  m.bOk = bOk;
  US_LOG_PROBLEM(!bOk, SB_TAG " %s model: %s (%s, %.1f ms)\n", strWhat,
    bOk ? "loaded" : "unreadable (tools/convert_*.py, tools/deploy.ps1)", strFile, (perf::Now() - dFrom) * 1000.0);
  return bOk;
};

unsigned int Texture(Model &m) {
  if (m.ulGeneration != vmdraw::Generation()) {
    const double dFrom = perf::Now();
    m.uGL = vmdraw::MakeTexture(m.w, m.h, &m.aubRGBA[0], true);
    m.ulGeneration = vmdraw::Generation();
    US_LOG(SB_TAG " model texture %s: %dx%d sent to the card (%.1f ms)\n", m.strTexture.c_str(), m.w, m.h,
      (perf::Now() - dFrom) * 1000.0);
  }
  return m.uGL;
};

}

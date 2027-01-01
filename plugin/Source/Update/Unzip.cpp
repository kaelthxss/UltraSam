/* UltraSam - an archive unpacked: the release's zip into a folder (Release.h). The setup can't unpack itself, and Windows has no call
 * for it that's on every PC and shows how far it is. Deflate by RFC 1951, the zip's own tables by PKWARE's APPNOTE - what Python's
 * zipfile writes (installer/build_release.py): no encryption, no parts, no zip64 (the release is under 4 GB). Each file's length and
 * CRC are checked against the archive's. */
#include "Release.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace release {

static unsigned int U16(const BYTE *p) { return p[0] | (p[1] << 8); };
static unsigned int U32(const BYTE *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int)p[3] << 24); };

static unsigned int _auCrc[256];
static void MakeCrc(void) {
  for (unsigned int i = 0; i < 256; i++) {
    unsigned int u = i;
    for (int k = 0; k < 8; k++) u = (u & 1) ? 0xEDB88320u ^ (u >> 1) : u >> 1;
    _auCrc[i] = u;
  }
};

// A code of lengths 1..15: how many codes of each length and their symbols in order - and, for the codes of up to 10 bits (most of what
// comes), the symbol by the next 10 bits at once: length << 9 | symbol, 0 - a longer one
struct Code {
  enum { FAST = 10 };
  unsigned short aCount[16], aSymbol[288], aFast[1 << FAST];

  // (FALSE: more codes than there can be - not one)
  BOOL Make(const BYTE *pubLength, int ct) {
    memset(aCount, 0, sizeof(aCount));
    memset(aFast, 0, sizeof(aFast));
    for (int i = 0; i < ct; i++) aCount[pubLength[i]]++;
    aCount[0] = 0;
    int ctLeft = 1;
    for (int n = 1; n <= 15; n++) {
      ctLeft = (ctLeft << 1) - aCount[n];
      if (ctLeft < 0) return FALSE;
    }
    unsigned short aAt[16], aNext[16];
    aAt[0] = aAt[1] = 0;
    unsigned int uCode = 0;
    for (int n = 1; n <= 15; n++) {
      if (n < 15) aAt[n + 1] = aAt[n] + aCount[n];
      uCode = (uCode + (n > 1 ? aCount[n - 1] : 0)) << 1;
      aNext[n] = (unsigned short)uCode;
    }
    for (int i = 0; i < ct; i++) {
      const int n = pubLength[i];
      if (n == 0) continue;
      aSymbol[aAt[n]++] = (unsigned short)i;
      const unsigned int u = aNext[n]++;
      if (n > FAST) continue;
      // (its bits come highest first, the stream's lowest first: turned round)
      unsigned int uBack = 0;
      for (int k = 0; k < n; k++) uBack |= ((u >> k) & 1) << (n - 1 - k);
      for (unsigned int k = uBack; k < (1u << FAST); k += 1u << n) aFast[k] = (unsigned short)((n << 9) | i);
    }
    return TRUE;
  };
};

struct Inflate {
  Job *pjob;
  HANDLE hIn, hOut;
  unsigned int uLeft;          // the file's packed bytes not read yet
  unsigned int iIn, ctIn;      // the piece read, the place in it
  unsigned int uBits;          // the bits taken and not used, the lowest first
  int ctBits, ctPast;          // (how many; bytes given past the end - a code's look ahead)
  unsigned int iOut, uWritten, uCrc;
  unsigned __int64 ullIn, ullInAll;   // (the archive's: for the percents)
  BOOL bBad;
  Code codeL, codeD;
  BYTE abIn[65536], abOut[65536];     // (the last 64 KB written: what a copy looks back into - 32 KB at most)

  BYTE Byte(void) {
    if (iIn == ctIn) {
      DWORD ct = 0;
      if (uLeft == 0 || !ReadFile(hIn, abIn, uLeft < sizeof(abIn) ? uLeft : sizeof(abIn), &ct, NULL) || ct == 0) {
        if (++ctPast > 4) bBad = TRUE;
        return 0;
      }
      uLeft -= ct;
      iIn = 0;
      ctIn = ct;
      ullIn += ct;
      InterlockedExchange(&pjob->iPercent, (LONG)(ullInAll > 0 ? ullIn * 100 / ullInAll : 0));
    }
    return abIn[iIn++];
  };
  void Need(int ct) {
    while (ctBits < ct) {
      uBits |= (unsigned int)Byte() << ctBits;
      ctBits += 8;
    }
  };
  unsigned int Bits(int ct) {
    if (ct == 0) return 0;
    Need(ct);
    const unsigned int u = uBits & ((1u << ct) - 1);
    uBits >>= ct;
    ctBits -= ct;
    return u;
  };
  int Symbol(const Code &c) {
    Need(15);
    const unsigned int uFast = c.aFast[uBits & ((1 << Code::FAST) - 1)];
    if (uFast != 0) {
      uBits >>= uFast >> 9;
      ctBits -= uFast >> 9;
      return uFast & 511;
    }
    int iCode = 0, iFirst = 0, iAt = 0;
    for (int n = 1; n <= 15; n++) {
      iCode |= (uBits >> (n - 1)) & 1;
      const int ct = c.aCount[n];
      if (iCode - ct < iFirst) {
        uBits >>= n;
        ctBits -= n;
        return c.aSymbol[iAt + (iCode - iFirst)];
      }
      iAt += ct;
      iFirst = (iFirst + ct) << 1;
      iCode <<= 1;
    }
    bBad = TRUE;
    return 256;
  };
  void Flush(void) {
    unsigned int u = ~uCrc;
    for (unsigned int i = 0; i < iOut; i++) u = _auCrc[(u ^ abOut[i]) & 0xFF] ^ (u >> 8);
    uCrc = ~u;
    DWORD ct = 0;
    if (iOut > 0 && (!WriteFile(hOut, abOut, iOut, &ct, NULL) || ct != iOut)) bBad = TRUE;
    uWritten += iOut;
    iOut = 0;
  };
  void Put(BYTE ub) {
    abOut[iOut++] = ub;
    if (iOut == sizeof(abOut)) Flush();
  };
  void Stored(void) {
    Bits(ctBits & 7);
    const unsigned int ct = Bits(16), ctNot = Bits(16);
    if (ct != (ctNot ^ 0xFFFF)) bBad = TRUE;
    for (unsigned int i = 0; i < ct && !bBad; i++) Put((BYTE)Bits(8));
  };
  void Packed(void) {
    static const unsigned short aLen[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const BYTE aLenBits[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static const unsigned short aDist[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static const BYTE aDistBits[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    while (!bBad) {
      int i = Symbol(codeL);
      if (i < 256) {
        Put((BYTE)i);
        continue;
      }
      if (i == 256) return;
      i -= 257;
      if (i >= 29) { bBad = TRUE; return; }
      int ct = aLen[i] + (int)Bits(aLenBits[i]);
      const int d = Symbol(codeD);
      if (d >= 30) { bBad = TRUE; return; }
      const unsigned int uDist = aDist[d] + Bits(aDistBits[d]);
      if (uDist > uWritten + iOut) { bBad = TRUE; return; }   // (before the file's start)
      while (ct-- > 0) Put(abOut[(iOut - uDist) & 0xFFFF]);
      if (pjob->bStop) return;
    }
  };
  BOOL Codes(void) {
    static const BYTE aOrder[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    BYTE ab[320];
    const int ctL = (int)Bits(5) + 257, ctD = (int)Bits(5) + 1, ct = (int)Bits(4) + 4;
    if (ctL > 286 || ctD > 30) return FALSE;
    memset(ab, 0, sizeof(ab));
    for (int i = 0; i < ct; i++) ab[aOrder[i]] = (BYTE)Bits(3);
    if (!codeL.Make(ab, 19)) return FALSE;
    for (int i = 0; i < ctL + ctD && !bBad; ) {
      const int s = Symbol(codeL);
      if (s < 16) {
        ab[i++] = (BYTE)s;
        continue;
      }
      if ((s == 16 && i == 0) || s > 18) return FALSE;
      const BYTE ub = s == 16 ? ab[i - 1] : 0;
      int n = s == 16 ? 3 + (int)Bits(2) : s == 17 ? 3 + (int)Bits(3) : 11 + (int)Bits(7);
      if (i + n > ctL + ctD) return FALSE;
      while (n-- > 0) ab[i++] = ub;
    }
    if (bBad || ab[256] == 0) return FALSE;
    return codeD.Make(ab + ctL, ctD) && codeL.Make(ab, ctL);
  };
  void Plain(void) {
    BYTE ab[288];
    for (int i = 0; i < 288; i++) ab[i] = (BYTE)(i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
    codeL.Make(ab, 288);
    for (int i = 0; i < 30; i++) ab[i] = 5;
    codeD.Make(ab, 30);
  };
  // one file's packed bytes into its file (iMethod: 8 deflated, 0 as it is)
  void Run(unsigned int uPacked, int iMethod) {
    uLeft = uPacked;
    iIn = ctIn = uBits = iOut = uWritten = uCrc = 0;
    ctBits = ctPast = 0;
    bBad = FALSE;
    if (iMethod == 0) {
      for (unsigned int i = 0; i < uPacked && !bBad && !pjob->bStop; i++) Put(Byte());
    } else {
      for (BOOL bLast = FALSE; !bLast && !bBad && !pjob->bStop; ) {
        bLast = Bits(1);
        const unsigned int uKind = Bits(2);
        if (uKind == 0) Stored();
        else if (uKind == 1) {
          Plain();
          Packed();
        } else if (uKind == 2 && Codes()) Packed();
        else bBad = TRUE;
      }
    }
    Flush();
  };
};

// (a name of the archive's a file of ours may have: under the folder, whatever it says)
static BOOL Under(const char *pch, unsigned int ct) {
  if (ct == 0 || pch[0] == '/' || pch[0] == '\\') return FALSE;
  for (unsigned int i = 0; i < ct; i++) {
    if ((BYTE)pch[i] < 32 || strchr("\\:*?\"<>|", pch[i]) != NULL) return FALSE;
    if (pch[i] == '.' && (i == 0 || pch[i - 1] == '/') && (i + 1 == ct || pch[i + 1] == '/' || pch[i + 1] == '.')) return FALSE;
  }
  return TRUE;
};

static BOOL No(Job &job, const char *strFormat, ...) {
  va_list va;
  va_start(va, strFormat);
  _vsnprintf_s(job.strWhy, sizeof(job.strWhy), _TRUNCATE, strFormat, va);
  va_end(va);
  return FALSE;
};

static BOOL ReadAt(HANDLE h, unsigned int uAt, void *pv, DWORD ct) {
  DWORD ctRead = 0;
  LARGE_INTEGER li;
  li.QuadPart = uAt;
  return SetFilePointerEx(h, li, NULL, FILE_BEGIN) && ReadFile(h, pv, ct, &ctRead, NULL) && ctRead == ct;
};

static BOOL UnpackAll(Job &job, HANDLE h, const WCHAR *strFolder, Inflate &inf, BYTE *&pubList) {
  // its end: where its list of files is
  const DWORD dwSize = GetFileSize(h, NULL);
  if (dwSize == INVALID_FILE_SIZE || dwSize < 22) return No(job, "What was loaded isn't an archive.");
  BYTE abEnd[22];
  unsigned int uEnd = 0;
  BOOL bEnd = FALSE;
  // (its very end, or before a remark: 64 KB at most)
  for (unsigned int u = dwSize - 22; !bEnd && u + 65557 > dwSize; u--) {
    if (!ReadAt(h, u, abEnd, 22)) break;
    bEnd = U32(abEnd) == 0x06054b50 && u + 22 + U16(abEnd + 20) == dwSize;
    uEnd = u;
    if (u == 0) break;
  }
  if (!bEnd) return No(job, "What was loaded isn't an archive.");
  const unsigned int ctFiles = U16(abEnd + 10), ctList = U32(abEnd + 12), uList = U32(abEnd + 16);
  if (ctList > (8u << 20) || uList > uEnd || ctList > uEnd - uList) return No(job, "What was loaded isn't an archive.");
  pubList = (BYTE *)malloc(ctList + 1);
  if (pubList == NULL || !ReadAt(h, uList, pubList, ctList)) return No(job, "Can't read what was loaded (error %lu).", GetLastError());
  inf.ullIn = 0;
  inf.ullInAll = 0;
  WCHAR strLast[MAX_PATH] = L"";
  for (int iPass = 0; iPass < 2; iPass++) {
    unsigned int i = 0;
    for (unsigned int k = 0; k < ctFiles; k++) {
      if (job.bStop) return FALSE;
      const BYTE *p = pubList + i;
      if (i + 46 > ctList || U32(p) != 0x02014b50) return No(job, "The archive's list is broken.");
      const unsigned int uFlags = U16(p + 8), uMethod = U16(p + 10), uCrc = U32(p + 16), uPacked = U32(p + 20), uWhole = U32(p + 24);
      const unsigned int ctName = U16(p + 28), uAt = U32(p + 42);
      const char *pchName = (const char *)(p + 46);
      i += 46 + ctName + U16(p + 30) + U16(p + 32);
      if (i > ctList || !Under(pchName, ctName) || (uFlags & 1) || (uMethod != 0 && uMethod != 8)) return No(job, "The archive's list is broken.");
      if (iPass == 0) {
        inf.ullInAll += uPacked;
        continue;
      }
      // its place under the folder
      WCHAR strName[MAX_PATH], strTo[MAX_PATH];
      const int ctWide = MultiByteToWideChar(CP_UTF8, 0, pchName, ctName, strName, MAX_PATH - 1);
      if (ctWide <= 0) return No(job, "The archive has a name too long.");
      strName[ctWide] = 0;
      for (int c = 0; c < ctWide; c++) if (strName[c] == L'/') strName[c] = L'\\';
      if (_snwprintf_s(strTo, ARRAYSIZE(strTo), _TRUNCATE, L"%s\\%s", strFolder, strName) < 0) {
        return No(job, "The game's folder has too long a path for it.");
      }
      const BOOL bFolder = strName[ctWide - 1] == L'\\';
      WCHAR *pchSlash = wcsrchr(strTo, L'\\');
      *pchSlash = 0;
      if (wcscmp(strTo, strLast) != 0) {
        if (!MakeFolder(strTo)) return No(job, "Can't write into the game's folder (error %lu).", GetLastError());
        wcscpy_s(strLast, strTo);
      }
      *pchSlash = L'\\';
      if (bFolder) continue;
      // its bytes: after its own head, whose name and extra may be longer than the list's
      BYTE abHead[30];
      if (!ReadAt(h, uAt, abHead, 30) || U32(abHead) != 0x04034b50) return No(job, "The archive is broken.");
      LARGE_INTEGER li;
      li.QuadPart = (__int64)uAt + 30 + U16(abHead + 26) + U16(abHead + 28);
      SetFilePointerEx(h, li, NULL, FILE_BEGIN);
      inf.hOut = CreateFileW(strTo, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
      if (inf.hOut == INVALID_HANDLE_VALUE) return No(job, "Can't write into the game's folder (error %lu).", GetLastError());
      inf.Run(uPacked, (int)uMethod);
      const DWORD dwError = GetLastError();
      CloseHandle(inf.hOut);
      if (job.bStop) return FALSE;
      if (inf.bBad || inf.uWritten != uWhole || inf.uCrc != uCrc) {
        return dwError == ERROR_DISK_FULL ? No(job, "No room left on the disk.") : No(job, "The archive is broken.");
      }
    }
  }
  return TRUE;
};

BOOL Unpack(Job &job, const WCHAR *strZip, const WCHAR *strFolder) {
  job.strWhy[0] = 0;
  InterlockedExchange(&job.iPercent, 0);
  MakeCrc();
  Inflate *pinf = (Inflate *)calloc(1, sizeof(Inflate));
  if (pinf == NULL) return No(job, "No memory.");
  HANDLE h = CreateFileW(strZip, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
  BOOL bOk = FALSE;
  BYTE *pubList = NULL;
  if (h == INVALID_HANDLE_VALUE) No(job, "Can't read what was loaded (error %lu).", GetLastError());
  else {
    pinf->pjob = &job;
    pinf->hIn = h;
    SetLastError(0);
    bOk = UnpackAll(job, h, strFolder, *pinf, pubList);
    CloseHandle(h);
  }
  free(pubList);
  free(pinf);
  return bOk;
};

}; // namespace

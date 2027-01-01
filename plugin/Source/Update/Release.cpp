/* UltraSam - the mod's newest release: asked for, loaded, checked. See Release.h. */
#include "Release.h"
#include "Key.h"
#include "../Version.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// (both loaded with the first question, on its thread - not with the plugin: UltraSam.vcxproj's DelayLoadDLLs)
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "delayimp.lib")

namespace release {

static const DWORD CT_LATEST = 16384;   // (latest.txt's most)
static const INT CT_TRIES = 6;          // (a broken connection picked up again: after 1, 2, 4, 8, 16 s)

void Start(Job &job) {
  InitializeCriticalSection(&job.cs);
  job.hRequest = NULL;
  job.bStop = FALSE;
  job.iPercent = 0;
  job.strWhy[0] = 0;
};

static void Close(Job &job) {
  EnterCriticalSection(&job.cs);
  void *h = job.hRequest;
  job.hRequest = NULL;
  LeaveCriticalSection(&job.cs);
  if (h != NULL) WinHttpCloseHandle((HINTERNET)h);
};

void Stop(Job &job) {
  InterlockedExchange(&job.bStop, TRUE);
  Close(job);
};

static BOOL Fail(Job &job, const char *strFormat, ...) {
  va_list va;
  va_start(va, strFormat);
  _vsnprintf_s(job.strWhy, sizeof(job.strWhy), _TRUNCATE, strFormat, va);
  va_end(va);
  return FALSE;
};

// (a pause a stop ends)
static BOOL Pause(Job &job, DWORD ms) {
  for (DWORD i = 0; i < ms && !job.bStop; i += 50) Sleep(50);
  return !job.bStop;
};

// ---- SHA-256 (Windows' own)

struct Hash {
  BCRYPT_ALG_HANDLE hAlg;
  BCRYPT_HASH_HANDLE hHash;
  BOOL bOk;
  Hash(void) : hAlg(NULL), hHash(NULL), bOk(FALSE) { Again(); };
  ~Hash(void) { End(); };
  void End(void) {
    if (hHash != NULL) BCryptDestroyHash(hHash);
    if (hAlg != NULL) BCryptCloseAlgorithmProvider(hAlg, 0);
    hHash = NULL;
    hAlg = NULL;
  };
  void Again(void) {
    End();
    bOk = BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, NULL, 0) >= 0
      && BCryptCreateHash(hAlg, &hHash, NULL, 0, NULL, 0, 0) >= 0;
  };
  void Add(const void *pv, DWORD ct) {
    if (bOk) bOk = BCryptHashData(hHash, (PUCHAR)pv, ct, 0) >= 0;
  };
  BOOL Done(BYTE ab[32]) { return bOk && BCryptFinishHash(hHash, ab, 32, 0) >= 0; };
};

// ---- the signature: RSA, PKCS #1 v1.5 over SHA-256, by the key whose public half Key.h keeps

static BOOL SignedByUs(const void *pv, DWORD ct, const BYTE *pubSign, DWORD ctSign) {
  BYTE abHash[32];
  Hash h;
  h.Add(pv, ct);
  if (ctSign != sizeof(KEY_MODULUS) || !h.Done(abHash)) return FALSE;
  // (the key as Windows takes it: its header, the exponent, the modulus)
  static const BYTE abExponent[3] = { 0x01, 0x00, 0x01 };
  BYTE abKey[sizeof(BCRYPT_RSAKEY_BLOB) + sizeof(abExponent) + sizeof(KEY_MODULUS)];
  BCRYPT_RSAKEY_BLOB *pKey = (BCRYPT_RSAKEY_BLOB *)abKey;
  memset(pKey, 0, sizeof(*pKey));
  pKey->Magic = BCRYPT_RSAPUBLIC_MAGIC;
  pKey->BitLength = sizeof(KEY_MODULUS) * 8;
  pKey->cbPublicExp = sizeof(abExponent);
  pKey->cbModulus = sizeof(KEY_MODULUS);
  memcpy(pKey + 1, abExponent, sizeof(abExponent));
  memcpy((BYTE *)(pKey + 1) + sizeof(abExponent), KEY_MODULUS, sizeof(KEY_MODULUS));
  BCRYPT_ALG_HANDLE hAlg = NULL;
  BCRYPT_KEY_HANDLE hKey = NULL;
  BOOL bRight = FALSE;
  if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_RSA_ALGORITHM, NULL, 0) >= 0
    && BCryptImportKeyPair(hAlg, NULL, BCRYPT_RSAPUBLIC_BLOB, &hKey, abKey, sizeof(abKey), 0) >= 0) {
    BCRYPT_PKCS1_PADDING_INFO pad = { BCRYPT_SHA256_ALGORITHM };
    bRight = BCryptVerifySignature(hKey, &pad, abHash, sizeof(abHash), (PUCHAR)pubSign, ctSign, BCRYPT_PAD_PKCS1) == 0;
  }
  if (hKey != NULL) BCryptDestroyKey(hKey);
  if (hAlg != NULL) BCryptCloseAlgorithmProvider(hAlg, 0);
  return bRight;
};

// (base 64, nothing but its letters: how many bytes, or -1)
static int FromBase64(const char *pch, size_t ct, BYTE *pub, int ctMost) {
  unsigned int u = 0;
  int ctBits = 0, ctOut = 0;
  while (ct > 0 && pch[ct - 1] == '=') ct--;
  for (size_t i = 0; i < ct; i++) {
    const char c = pch[i];
    const int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52
      : c == '+' ? 62 : c == '/' ? 63 : -1;
    if (v < 0) return -1;
    u = (u << 6) | (unsigned int)v;
    ctBits += 6;
    if (ctBits < 8) continue;
    ctBits -= 8;
    if (ctOut >= ctMost) return -1;
    pub[ctOut++] = (BYTE)(u >> ctBits);
  }
  return ctOut;
};

// ---- latest.txt: "UltraSam latest 1", then a word and its value on each line, "sign" the last - over every byte before it. A word
// not known is passed by: a later version may say more

static BOOL Word(const char *pch, size_t ct, const char *strWord, const char *&pchValue, size_t &ctValue) {
  const size_t n = strlen(strWord);
  if (ct <= n + 1 || memcmp(pch, strWord, n) != 0 || pch[n] != ' ') return FALSE;
  pchValue = pch + n + 1;
  ctValue = ct - n - 1;
  return TRUE;
};

// (a value that's a name: letters, digits, '.', '-', '_' - and '/', if it may have one; no "..")
static BOOL Name(char *strTo, size_t ctTo, const char *pch, size_t ct, BOOL bPath) {
  if (ct == 0 || ct >= ctTo || pch[0] == '/' || pch[0] == '.') return FALSE;
  for (size_t i = 0; i < ct; i++) {
    const char c = pch[i];
    if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '.' || c == '-' || c == '_'
      || (c == '/' && bPath))) return FALSE;
    if (c == '.' && i + 1 < ct && pch[i + 1] == '.') return FALSE;
  }
  memcpy(strTo, pch, ct);
  strTo[ct] = 0;
  return TRUE;
};

static BOOL Number(unsigned int &u, const char *pch, size_t ct) {
  unsigned __int64 ull = 0;
  if (ct == 0 || ct > 10) return FALSE;
  for (size_t i = 0; i < ct; i++) {
    if (pch[i] < '0' || pch[i] > '9') return FALSE;
    ull = ull * 10 + (unsigned int)(pch[i] - '0');
  }
  u = (unsigned int)ull;
  return ull > 0 && ull < 0x7FFFFFFF;
};

BOOL Read(const char *pch, unsigned int ct, Latest &l, char *strWhy, size_t ctWhy) {
  static const char FIRST[] = "UltraSam latest 1\n";
  memset(&l, 0, sizeof(l));
  const char *strBad = NULL;
  const char *pchSign = NULL;
  if (ct < sizeof(FIRST) || memcmp(pch, FIRST, sizeof(FIRST) - 1) != 0) strBad = "not a latest.txt known here";
  for (unsigned int i = sizeof(FIRST) - 1; strBad == NULL && i < ct; ) {
    unsigned int ctLine = 0;
    while (i + ctLine < ct && pch[i + ctLine] != '\n') ctLine++;
    const char *pchLine = pch + i, *pchV = NULL;
    size_t ctV = 0;
    if (Word(pchLine, ctLine, "sign", pchV, ctV)) {
      // (the last line: whatever comes after it nobody signed)
      BYTE abSign[1024];
      const int ctSign = FromBase64(pchV, ctV, abSign, sizeof(abSign));
      if (ctSign <= 0 || i + ctLine + 1 < ct || !SignedByUs(pch, i, abSign, (DWORD)ctSign)) strBad = "its signature isn't right";
      pchSign = pchLine;
      break;
    }
    BOOL bOk = TRUE;
    if (Word(pchLine, ctLine, "version", pchV, ctV)) bOk = Name(l.strVersion, sizeof(l.strVersion), pchV, ctV, FALSE);
    else if (Word(pchLine, ctLine, "file", pchV, ctV)) bOk = Name(l.strFile, sizeof(l.strFile), pchV, ctV, FALSE);
    else if (Word(pchLine, ctLine, "run", pchV, ctV)) bOk = Name(l.strRun, sizeof(l.strRun), pchV, ctV, TRUE);
    else if (Word(pchLine, ctLine, "sha256", pchV, ctV)) bOk = ctV == 64 && Name(l.strSha256, sizeof(l.strSha256), pchV, ctV, FALSE);
    else if (Word(pchLine, ctLine, "size", pchV, ctV)) bOk = Number(l.uSize, pchV, ctV);
    else if (Word(pchLine, ctLine, "unpacked", pchV, ctV)) bOk = Number(l.uUnpacked, pchV, ctV);
    else if (Word(pchLine, ctLine, "new", pchV, ctV)) {
      const size_t n = strlen(l.strNew);
      if (n + ctV + 2 < sizeof(l.strNew)) {
        if (n > 0) l.strNew[n] = '\n';
        memcpy(l.strNew + n + (n > 0 ? 1 : 0), pchV, ctV);
      }
    }
    if (!bOk) strBad = "a line of it can't be right";
    i += ctLine + 1;
  }
  if (strBad == NULL && pchSign == NULL) strBad = "it isn't signed";
  if (strBad == NULL && (l.strVersion[0] == 0 || l.strFile[0] == 0 || l.strRun[0] == 0 || l.strSha256[0] == 0 || l.uSize == 0
    || l.uUnpacked == 0)) strBad = "it doesn't say all";
  if (strBad == NULL) return TRUE;
  memset(&l, 0, sizeof(l));
  _snprintf_s(strWhy, ctWhy, _TRUNCATE, "latest.txt: %s", strBad);
  return FALSE;
};

// ---- the network

// (what comes, a piece at a time: FALSE - enough of it)
typedef BOOL (*CTake)(void *pv, const void *pvBytes, DWORD ct);

// (broken: no connection, or it broke - worth another try; whole: the rest asked for, all of it offered - nothing taken)
enum { GOT_ALL = 0, GOT_BROKEN, GOT_STOPPED, GOT_NO, GOT_WHOLE };

// An address read from its byte llFrom on. iStatus: the server's answer (200; 206 for a part; 0 - none came)
static INT Get(Job &job, const WCHAR *strUrl, unsigned __int64 ullFrom, INT &iStatus, CTake pfnTake, void *pvTake) {
  iStatus = 0;
  WCHAR strHost[256] = L"", strPath[1024] = L"";
  URL_COMPONENTS uc;
  memset(&uc, 0, sizeof(uc));
  uc.dwStructSize = sizeof(uc);
  uc.lpszHostName = strHost;
  uc.dwHostNameLength = ARRAYSIZE(strHost);
  uc.lpszUrlPath = strPath;
  uc.dwUrlPathLength = ARRAYSIZE(strPath);
  if (!WinHttpCrackUrl(strUrl, 0, 0, &uc)) return GOT_NO;
  const BOOL bSecure = uc.nScheme == INTERNET_SCHEME_HTTPS;
  // (Windows' own way to the network, a proxy's too: 8.1's kind first, then the older)
  HINTERNET hSession = WinHttpOpen(L"UltraSam/" ULTRASAM_VERSION_W, 4 /* WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY */, NULL, NULL, 0);
  if (hSession == NULL) hSession = WinHttpOpen(L"UltraSam/" ULTRASAM_VERSION_W, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
  if (hSession == NULL) return GOT_NO;
  WinHttpSetTimeouts(hSession, 10000, 10000, 10000, 20000);
  // (TLS 1.2 and 1.3 - an older Windows knows no 1.3, Windows 7 offers neither by itself)
  DWORD dwTls = 0x800 | 0x2000;
  if (!WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &dwTls, sizeof(dwTls))) {
    dwTls = 0x800;
    WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &dwTls, sizeof(dwTls));
  }
  INT iGot = GOT_BROKEN;
  HINTERNET hConnect = WinHttpConnect(hSession, strHost, uc.nPort, 0);
  HINTERNET hRequest = hConnect == NULL ? NULL
    : WinHttpOpenRequest(hConnect, L"GET", strPath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, bSecure ? WINHTTP_FLAG_SECURE : 0);
  if (hRequest != NULL) {
    EnterCriticalSection(&job.cs);
    job.hRequest = hRequest;
    LeaveCriticalSection(&job.cs);
    WCHAR strRange[64] = L"";
    if (ullFrom > 0) _snwprintf_s(strRange, ARRAYSIZE(strRange), _TRUNCATE, L"Range: bytes=%I64u-\r\n", ullFrom);
    // (GitHub sends on to where its files lie: Windows follows, never from https to http)
    if (!job.bStop && WinHttpSendRequest(hRequest, ullFrom > 0 ? strRange : WINHTTP_NO_ADDITIONAL_HEADERS, ullFrom > 0 ? (DWORD)-1 : 0,
        WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
      && WinHttpReceiveResponse(hRequest, NULL)) {
      DWORD dwStatus = 0, ct = sizeof(dwStatus);
      WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &dwStatus, &ct, WINHTTP_NO_HEADER_INDEX);
      iStatus = (INT)dwStatus;
      if (iStatus == 200 && ullFrom > 0) {
        iGot = GOT_WHOLE;
      } else if (iStatus == 200 || iStatus == 206) {
        BYTE *pub = (BYTE *)malloc(65536);
        for (;;) {
          DWORD ctRead = 0;
          if (pub == NULL || job.bStop || !WinHttpReadData(hRequest, pub, 65536, &ctRead)) break;
          if (ctRead == 0) {
            iGot = GOT_ALL;   // (or the connection closed early: its taker counts)
            break;
          }
          if (!pfnTake(pvTake, pub, ctRead)) {
            iGot = GOT_NO;
            break;
          }
        }
        free(pub);
      } else {
        // (a busy server's answer is worth another try: 408, 429, 5xx)
        iGot = iStatus == 408 || iStatus == 429 || iStatus >= 500 ? GOT_BROKEN : GOT_NO;
      }
    }
    Close(job);
  }
  if (hConnect != NULL) WinHttpCloseHandle(hConnect);
  WinHttpCloseHandle(hSession);
  return job.bStop ? GOT_STOPPED : iGot;
};

struct Text {
  char ach[CT_LATEST];
  DWORD ct;
};

static BOOL TakeText(void *pv, const void *pvBytes, DWORD ct) {
  Text &t = *(Text *)pv;
  if (t.ct + ct > sizeof(t.ach)) return FALSE;
  memcpy(t.ach + t.ct, pvBytes, ct);
  t.ct += ct;
  return TRUE;
};

static void Say(Job &job, INT iStatus) {
  if (iStatus == 0) Fail(job, "No connection to GitHub.");
  else Fail(job, "GitHub answers %d - the file isn't there now.", iStatus);
};

BOOL Ask(Job &job, const WCHAR *strPage, Latest &l) {
  memset(&l, 0, sizeof(l));
  job.strWhy[0] = 0;
  WCHAR strUrl[512];
  _snwprintf_s(strUrl, ARRAYSIZE(strUrl), _TRUNCATE, L"%s/latest/download/latest.txt", strPage);
  Text *pt = (Text *)malloc(sizeof(Text));
  if (pt == NULL) return Fail(job, "No memory.");
  pt->ct = 0;
  INT iStatus = 0;
  const INT iGot = Get(job, strUrl, 0, iStatus, TakeText, pt);
  BOOL bOk = FALSE;
  if (iGot == GOT_ALL) bOk = Read(pt->ach, pt->ct, l, job.strWhy, sizeof(job.strWhy));
  else if (iGot != GOT_STOPPED) Say(job, iStatus);
  free(pt);
  return bOk;
};

struct File {
  Job *pjob;
  HANDLE h;
  Hash *phash;
  unsigned int uHave, uSize;
  DWORD dwError;
};

static BOOL TakeFile(void *pv, const void *pvBytes, DWORD ct) {
  File &f = *(File *)pv;
  DWORD ctWritten = 0;
  if (ct > f.uSize - f.uHave) return FALSE;   // (longer than it should be: not it)
  if (!WriteFile(f.h, pvBytes, ct, &ctWritten, NULL) || ctWritten != ct) {
    f.dwError = GetLastError();
    return FALSE;
  }
  f.phash->Add(pvBytes, ct);
  f.uHave += ct;
  InterlockedExchange(&f.pjob->iPercent, (LONG)((unsigned __int64)f.uHave * 100 / f.uSize));
  return TRUE;
};

BOOL Load(Job &job, const WCHAR *strPage, const Latest &l, const WCHAR *strZip) {
  job.strWhy[0] = 0;
  InterlockedExchange(&job.iPercent, 0);
  // (by its version's own address: a release that comes out meanwhile doesn't move it)
  WCHAR strUrl[512];
  _snwprintf_s(strUrl, ARRAYSIZE(strUrl), _TRUNCATE, L"%s/download/v%hs/%hs", strPage, l.strVersion, l.strFile);
  Hash hash;
  File f = { &job, INVALID_HANDLE_VALUE, &hash, 0, l.uSize, 0 };
  f.h = CreateFileW(strZip, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (f.h == INVALID_HANDLE_VALUE) return Fail(job, "Can't write into the game's folder (error %lu).", GetLastError());
  INT iStatus = 0, iGot = GOT_BROKEN;
  DWORD msPause = 1000;
  for (INT iTry = 0; iTry < CT_TRIES; iTry++) {
    const unsigned int uFrom = f.uHave;
    iGot = Get(job, strUrl, uFrom, iStatus, TakeFile, &f);
    if (iGot == GOT_WHOLE) {
      // (from the start, then)
      iGot = GOT_BROKEN;
      f.uHave = 0;
      hash.Again();
      SetFilePointer(f.h, 0, NULL, FILE_BEGIN);
      SetEndOfFile(f.h);
      continue;
    }
    if (iGot == GOT_ALL && f.uHave < f.uSize) iGot = GOT_BROKEN;
    if (iGot != GOT_BROKEN) break;
    // (it went on for a while: the count of tries begins again)
    if (f.uHave - uFrom > (1u << 20)) {
      iTry = -1;
      msPause = 1000;
    }
    if (iTry + 1 >= CT_TRIES || !Pause(job, msPause)) break;
    msPause *= 2;
  }
  CloseHandle(f.h);
  BOOL bOk = FALSE;
  if (job.bStop || iGot == GOT_STOPPED) {
    // (nothing to say)
  } else if (f.dwError != 0) {
    Fail(job, f.dwError == ERROR_DISK_FULL ? "No room left on the disk." : "Can't write into the game's folder (error %lu).", f.dwError);
  } else if (iGot != GOT_ALL || f.uHave != f.uSize) {
    Say(job, iGot == GOT_BROKEN ? 0 : iStatus);
    if (iGot == GOT_NO && (iStatus == 200 || iStatus == 206)) Fail(job, "What came isn't the file it should be.");
  } else {
    BYTE ab[32];
    char str[65] = "";
    if (hash.Done(ab)) for (INT i = 0; i < 32; i++) sprintf_s(str + i * 2, 3, "%02x", ab[i]);
    bOk = strcmp(str, l.strSha256) == 0;
    if (!bOk) Fail(job, "What came isn't the file it should be.");
  }
  if (!bOk) DeleteFileW(strZip);
  return bOk;
};

// ----

int Compare(const char *strA, const char *strB) {
  for (;;) {
    const int a = atoi(strA), b = atoi(strB);
    if (a != b) return a - b;
    strA = strchr(strA, '.');
    strB = strchr(strB, '.');
    if (strA == NULL && strB == NULL) return 0;
    strA = strA == NULL ? "0" : strA + 1;
    strB = strB == NULL ? "0" : strB + 1;
  }
};

BOOL MakeFolder(const WCHAR *strFolder) {
  WCHAR str[MAX_PATH];
  if (wcscpy_s(str, strFolder) != 0) return FALSE;
  // (from the first one after the disk's)
  for (WCHAR *pch = str + (str[0] != 0 && str[1] == L':' ? 3 : 2); *pch != 0; pch++) {
    if (*pch != L'\\') continue;
    *pch = 0;
    CreateDirectoryW(str, NULL);
    *pch = L'\\';
  }
  CreateDirectoryW(str, NULL);
  const DWORD dw = GetFileAttributesW(str);
  return dw != INVALID_FILE_ATTRIBUTES && (dw & FILE_ATTRIBUTE_DIRECTORY) != 0;
};

void Remove(const WCHAR *strFolder) {
  WCHAR str[MAX_PATH];
  WIN32_FIND_DATAW fd;
  if (_snwprintf_s(str, ARRAYSIZE(str), _TRUNCATE, L"%s\\*", strFolder) < 0) return;
  HANDLE h = FindFirstFileW(str, &fd);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
    if (_snwprintf_s(str, ARRAYSIZE(str), _TRUNCATE, L"%s\\%s", strFolder, fd.cFileName) < 0) continue;
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) RemoveDirectoryW(str);   // (the link alone)
      else Remove(str);
    } else {
      if (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(str, FILE_ATTRIBUTE_NORMAL);
      DeleteFileW(str);
    }
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  RemoveDirectoryW(strFolder);
};

}; // namespace

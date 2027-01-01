/* UltraSam - the mod's newest release: asked for, loaded, checked, unpacked (D-082; Update.h is the menu's side of it).
 *
 * A release on GitHub has a small file beside the setup's archive, latest.txt: the version, the archive's name, size and SHA-256, the
 * setup to run in it, what's new - and a signature of all that, by a key that lies on the owner's disk alone (Key.h: its public half).
 * One question at the game's start gets it; the archive is taken only if it's the one the signed file names, byte for byte. So whoever
 * got into the page - or stood between it and the player - could keep an update from him, not give him a file of theirs.
 *
 * Nothing of the engine's here: these two files and Unzip.cpp are built into a program of their own as well, run without the game
 * (tools/update_check). Every call here waits for the network or the disk: a thread of its own makes them (Update.cpp), another may
 * stop it (Stop). */
#ifndef ULTRASAM_RELEASE_H
#define ULTRASAM_RELEASE_H

#include <windows.h>

namespace release {

// what latest.txt says
struct Latest {
  char strVersion[16];      // "1.2"
  char strFile[64];         // the archive among the release's files: "UltraSam-1.2.zip"
  char strRun[128];         // the setup in it: "UltraSam-1.2/UltraSamSetup.exe"
  char strSha256[65];
  unsigned int uSize;       // the archive's bytes
  unsigned int uUnpacked;   // all its files'
  char strNew[1024];        // what's new, a line each ("\n" between)
};

// A piece of work on its thread, seen and stopped from another
struct Job {
  volatile LONG bStop;      // asked to stop (Stop) - its call then ends, FALSE
  volatile LONG iPercent;   // how much is done
  char strWhy[200];         // what went wrong, for the player; "" - stopped, or nothing did
  // (the answer being read: closed by Stop, its thread's wait for it ends)
  CRITICAL_SECTION cs;
  void *hRequest;
};
void Start(Job &job);
void Stop(Job &job);

// The newest release's latest.txt from the releases' page ("https://github.com/<owner>/<name>/releases"), its signature right
BOOL Ask(Job &job, const WCHAR *strPage, Latest &l);
// The same out of its bytes
BOOL Read(const char *pch, unsigned int ct, Latest &l, char *strWhy, size_t ctWhy);
// Its archive into a file, a broken connection picked up where it broke; kept only if its size and SHA-256 are latest.txt's
BOOL Load(Job &job, const WCHAR *strPage, const Latest &l, const WCHAR *strZip);
// All of an archive's files into a folder, each one's CRC checked (Unzip.cpp)
BOOL Unpack(Job &job, const WCHAR *strZip, const WCHAR *strFolder);

// "1.10" after "1.9", "1.1" the same as "1.1.0": below 0, 0, above 0
int Compare(const char *strA, const char *strB);
// A folder and all in it; a link to elsewhere in it goes, not what it leads to
void Remove(const WCHAR *strFolder);
// A folder with the ones above it that aren't there
BOOL MakeFolder(const WCHAR *strFolder);

}; // namespace

#endif

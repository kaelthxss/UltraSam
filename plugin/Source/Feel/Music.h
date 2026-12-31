/* UltraSam - the music: Sam's own off (the owner: "Sam's music fully out of the game") and ULTRAKILL's in its place,
 * looped from the player's own copy (D-002: Sounds\UltraSam\Music\<name>.wav, extracted, never in git) - a level's track
 * in a game, ULTRAKILL's main menu theme on Sam's title menu (till ours is made).
 *
 * Sam's music - his level's MusicHolder (Classes\MusicHolder.ecl: five channels, two sound objects each for the
 * cross-fades) and his title menu's - is every SOF_MUSIC sound but ours: stopped every frame while us_bSamsMusic is off,
 * whatever his music changers ask for; no map touched. Ours plays as Sam's music does (SOF_MUSIC: his music volume;
 * SOF_NONGAME: on through the menu, the pause and a TrueStop) and carries on over a level change. Over the menu in a game
 * it's muffled as ULTRAKILL's pause muffles its music (its mixer's "Paused" snapshot: a lowpass at 3500 Hz), back in
 * 0.5 s.
 *
 * A level's track is ULTRAKILL's pair from one level: its battle version (<name>.ogg) and its calm one
 * (<name>_Clean.ogg), both playing from the same moment, only their volumes crossing (its MusicManager): battle while
 * enemies fight the player - Sam's fuss makers, his MusicHolder's list of them (as ULTRAKILL's: an enemy awake, to the
 * last of them dead); calm otherwise. (Till 2026-11-20 Sam's own music state - medium, heavy or event - which a level can
 * keep from ever saying "fight": TSE's last one.) Which level has which: Mods\UltraSam\Music.txt (plugin\Music.txt; the
 * owner's to set), read at each level's load. */
#ifndef ULTRASAM_MUSIC_H
#define ULTRASAM_MUSIC_H

#include "StdH.h"

namespace music {

extern INDEX us_bSamsMusic;       // 0: Sam's music silenced (1: his, as it was - from his next music change)
extern CTString us_strMusic;      // (tests) a track over Music.txt's in a game ("": the table's)
extern CTString us_strMenuMusic;  // (tests) ...and on Sam's title menu
extern FLOAT us_fMusicVolume;     // ours (times Sam's music volume)
extern FLOAT us_fMenuCutoff;      // Hz: ours muffled while the menu's up in a game, as ULTRAKILL's pause does (3500; 0: not)
extern FLOAT us_fMusicFade;       // the calm and battle versions' crossing, shares a second (ULTRAKILL's fadeSpeed 1)

// Every frame: Sam's silenced, ours on (or changed, or off).
void OnFrame(void);
// A world loaded: a game on - its track (Sam's intro world, his title menu's background: the menu's).
void Reset(const CTFileName &fnmWorld);
// The game stopped: the title menu's track.
void Stop(void);
// The level's track held off (the first room: till its door starts to open - FirstRoom.h); let go: from its start.
void Hold(BOOL bHold);
// The level's track down while the player's in the shop's zone (ShopZone.muteMusic: to 0 and back at 1 a second).
void Duck(BOOL bDown);
// The plugin's end: our music's sound objects stopped and deleted.
void Shutdown(void);
CTString Status(void);
// Sam's fuss makers as last read - the enemies fighting the player now (-1: not read)
INDEX FussNow(void);
// The boss Sam's HUD would draw a bar for now: his MusicHolder's m_penBoss, there and alive (NULL: none).
CEntity *Boss(void);
// ...and his wave fight's counter in that bar (m_penCounter): its enemies left of how many (FALSE: none on).
BOOL Counter(INDEX &ctLeft, INDEX &ctFrom);

}; // namespace

#endif

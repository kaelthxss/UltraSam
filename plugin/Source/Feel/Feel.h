/* UltraSam - how V1's movement feels: ULTRAKILL's movement sounds, its camera (the slide's lower view, the slam's
 * shake) and, for now, Sam's own particles in place of ULTRAKILL's (the slide's sparks and dust, the dash's streaks,
 * the slam's shockwave). Only the view and the ears (D-005): nothing here moves V1.
 *
 * Sounds: <TSE>\Sounds\UltraSam\<name>.wav, taken from the player's own ULTRAKILL (tools/extract_ultrakill_audio.py,
 * D-002); a missing file is silence, and Sam's own sound plays instead where he has one (the jump, the steps). With
 * ULTRAKILL's steps there, Sam's feet are silenced (his steps and landing) while V1's movement runs. Played as the
 * player's own (no 3D: they're his), one channel per sound. Volumes and pitches: ULTRAKILL's AudioSources where its data
 * has them (docs/ASSET_PIPELINE.md §3.2). */
#ifndef ULTRASAM_FEEL_H
#define ULTRASAM_FEEL_H

#include "StdH.h"

namespace feel {

enum Sound { SND_JUMP, SND_LAND, SND_SLAMLAND, SND_DASH, SND_DASHJUMP, SND_SLIDESTOP, SND_SLIDELOOP, SND_WALLCLING,
  SND_WALLJUMPLAST, SND_STAMINAFAIL, SND_STEP1, SND_STEP2, SND_STEP3, SND_STEP4,
  SND_HURT, SND_DEATH, SND_SPLASH, SND_SPLASHSMALL,
  SND_DIAGERROR, SND_DIAGWARNING, SND_DEATHBUZZ, SND_TVOFF, SND_LAUGH,
  SND_REVOLVERSHOT, SND_REVOLVERSUPER, SND_REVOLVERCHARGING, SND_REVOLVERCHARGED, SND_PIERCECHARGE, SND_REVOLVERHIT, SND_WEAPONSWITCH,
  SND_WOOSH, SND_CYLINDERCLICK, SND_TWIRLSHOT,
  SND_COINFLIP, SND_COINSPIN, SND_COINHIT, SND_COINBREAK, SND_COINCHARGE,
  SND_PUNCH, SND_PUNCHHIT, SND_PARRY, SND_PARRYHIT,
  SND_STAMINACHARGED,
  SND_SHOTGUNSHOT, SND_SHOTGUNCLICK, SND_SHOTGUNHISS, SND_SHOTGUNTHROW, SND_SHOTGUNCHARGE,
  SND_PUMP1, SND_PUMP2, SND_PUMPCHARGE, SND_PUMPBEEP,
  SND_SAWCHARGE, SND_SAWLOOP, SND_SAWIDLE, SND_SAWIDLESTART, SND_SAWSPARKS, SND_SAWBREAK,
  SND_EXPLOSION, SND_EXPLOSIONSUPER,
  SND_ROCKETFIRE, SND_ROCKETLOOP, SND_ROCKETFREEZE, SND_ROCKETUNFREEZE, SND_ROCKETTICK, SND_ROCKETWIND, SND_ROCKETRIDE,
  SND_ROCKETLEVEL,
  SND_GASSTART, SND_GASLOOP, SND_GASSTOP, SND_GASEMPTY, SND_FIRE,
  SND_TWIRLING, SND_SCREENBELL,
  SND_DOORALARM, SND_DOOROPEN, SND_DOORDRONE, SND_SHOPJINGLE,
  SND_NAILSHOT, SND_NAILSPIN, SND_NAILSTEAM, SND_NAILLAST, SND_NAILEMPTY, SND_SAWSHOT,
  SND_HAMMERPULL, SND_HAMMERMOTOR, SND_HAMMERIMPACT, SND_HAMMERHIT1, SND_HAMMERHIT2, SND_HAMMERHIT3, SND_HAMMERNADEREADY,
  SND_HAMMERSTEAM, SND_MAGNETBEEP, SND_MAGNETBREAK,
  SND_MARKSMANSHOT, SND_ALTREVSHOT, SND_ALTREVSUPER, SND_REVOLVERCLICK,
  SND_ZAPSHOOT, SND_ZAPATTACH, SND_ZAPCHARGE, SND_ZAPPULSE, SND_ZAPTIGHTEN, SND_ZAPWARNING, SND_ZAPSNAP, SND_ZAPZAP,
  SND_ZAPREADY, SND_ZAPBOOST, SND_ZAPLINE,
  SND_RAILFIRE, SND_RAILFULL, SND_RAILFULLHARPOON, SND_RAILFULLMALICE, SND_RAILPIPCLICK, SND_RAILREADY, SND_RAILMALICEFIRE,
  SND_RAILDRILL, SND_DRILLHIT, SND_LEVELNAMECLICK,
  SND_ARMSWITCH, SND_PUNCHHEAVY, SND_PUNCHVERYHEAVY, SND_FISTRELOAD,
  SND_HOOKTHROW, SND_HOOKHIT, SND_HOOKPULL, SND_HOOKPULLDONE, SND_HOOKCATCH, SND_HOOKWOOSH, SND_HOOKTHROWLOOP,
  SND_HOOKPULLLOOP,
  SND_ITEMPICKUP, SND_DUALGET, SND_DUALEND,
  SND_SLAMWAVE,
  SND_SLIDEGRASS, SND_SLIDEWOOD, SND_SLIDECARPET, SND_SLIDESNOW,
  SND_SAWHUM,
  SND_CHECKPOINT,
  SND_ENDPANEL, SND_ENDTEXT, SND_ENDCOUNT, SND_ENDRANK, SND_ENDTOTAL, SND_ENDTOTALBREAK, SND_ENDSECRET,
  SND_BOULDER, SND_BOULDERLOW, SND_EXPLOSIONHARMLESS,
  SND_HUDSTARTUP, SND_HUDPOWER1, SND_HUDPOWER2, SND_HUDBEEP,
  SND_ROCKETFIRESAM,
  SND_COUNT };

extern FLOAT us_fScrapeSize, us_fScrapeBright, us_fScrapeRate;
extern FLOAT us_fScrapeAhead;   // the slide's sparks ahead of the feet, u (3)   // the scrape sparks over ULTRAKILL's (1.6, 1.8, 1.5)
extern INDEX us_bSlideLines;   // 1: the slide's slideParticle (its white trails; 0 - the owner's: none)
extern INDEX us_bSounds;        // 1: ULTRAKILL's movement sounds
extern FLOAT us_fSoundVolume;   // all of them
extern INDEX us_bCamera;        // 1: the slide's lower view and the slam's shake
extern FLOAT us_fSlideCamDrop;  // u the view goes down while sliding [check: a placeholder - not in ULTRAKILL's data]
extern FLOAT us_fSlamShake;     // degrees of roll the slam's landing shakes the view by [check: a placeholder]
extern INDEX us_bCameraTilt;    // 1: the view rolls into strafing and dashes (ULTRAKILL's "camera tilt" option)
extern FLOAT us_fScreenShake;   // the shakes' strength (ULTRAKILL's "screen shake" option; 0: none)
extern INDEX us_bCameraAtRest;  // 1: the camera at rest the ticks our movement doesn't take (CameraAtRest; 0 - tests' old way)
extern FLOAT us_fZoomSensBase; // Sam's mouse sensitivity while a zoom slows it (0: not slowed)
extern INDEX us_bZoomMouse;    // 1: the mouse slower in a zoom, as the view's narrower (ULTRAKILL's)
extern FLOAT us_fStrafeTilt;    // degrees of roll strafing [check: by eye]
extern FLOAT us_fDashTilt;      // degrees of roll in a dash across the view [check]
extern FLOAT us_fDashCamDrop;   // u the view goes down in a dash [check]
extern FLOAT us_fLandDip;       // u the view dips per u/s of a landing's fall [check]
extern FLOAT us_fLandDipMax;    // u at most [check]
extern FLOAT us_fWalkBob;       // u the view dips with each step walking [check]
extern FLOAT us_fStepTime;      // s between V1's footsteps walking [check: not in ULTRAKILL's data - its animation's]
extern FLOAT us_fStepVolume;    // the steps' loudness over their source's 0.33 (owner, 2026-10-18: too quiet at 1, 5 is right;
                                // 0.76 since 2026-11-03 - his game's saved, what he played the campaign with)
extern INDEX us_bEffects;       // 1: Sam's particles for the slide, the dash and the slam
extern INDEX us_bTraceSamSounds; // debugging: 1 - the log names each of Sam's own player sounds as it starts
extern INDEX us_bRoboSam;       // 1: Sam's quotes spoken by SAM (Software Automatic Mouth - V1's voice in the fans'
                                // dubs; the owner's pick, 2026-10-26); 0: his own voice
extern INDEX us_bUkFeel;       // 1: the camera, the steps, the landings and the wind as ULTRAKILL's code has them (the
                               // uk preset, D-026); 0: ours, by eye (the variables above)

// The file is there (else Sam's own sound stays).
BOOL Has(Sound s);
void Play(Sound s);
// A looping one on or off (off: stopped).
void Loop(Sound s, BOOL bOn);
// Played louder or softer than its own (times its volume) and at a pitch (times its own).
void PlayAt(Sound s, FLOAT fVolume, FLOAT fPitch);
// A looping one's volume and pitch now (times its own; 0 volume: silent, still going).
void Tune(Sound s, FLOAT fVolume, FLOAT fPitch);
// One playing now (looping or not) louder or softer as it goes (times its own volume).
void Volume(Sound s, FLOAT fVolume);
// Stopped where it is, looping or not (the shop's jingle as its zone's left - ScreenZone's StopMusic).
void Stop(Sound s);
// One of ours heard on through a TrueStop: the player's own gear (ULTRAKILL's UnfreezeableAudio), not the world's.
BOOL GoesThroughStops(const CSoundObject *pso);
// The camera's and the steps' way: ours or ULTRAKILL's (UsMove's presets).
void ApplyPreset(BOOL bUk);
// A shot widens the view a moment (ULTRAKILL's: by this share of the FOV, back at 300 degrees a second).
void KickFov(FLOAT fShare);
// Every tick: the view zoomed by this (its FOV times it: 1 none - the railcannon's alternate fire 0.5).
void SetZoom(FLOAT fMul);
// ULTRAKILL's camera shaken (the uk preset's: its CameraShake - by this much, at most).
void ShakeUk(FLOAT fAmount);
// ...one it makes each frame (a slide, a ride on a rocket, a saw in a wall): held at least this till the next tick -
// through a stop too.
void ShakeHold(FLOAT fAmount);
// The tube's fall (TubeFall.h - V1 stands still all along, only the picture falls): its wind in the wind's place each
// tick (volume and pitch; a volume under 0 - none, his own again), and its landing at so many u/s down given to the next
// tick as his own (a hard one: its dust, the floor's bits, the hard steps, the view's dip).
void TubeWind(FLOAT fVolume, FLOAT fPitch);
void TubeLanding(FLOAT fFall);
// ...and Sam's quotes held while he falls (a level's VoiceHolder - Hatshepsut's "Ready for battle!" - through his speech:
// stopped as it starts, kept); let go: the one kept said then (SAM's voice in its place as ever) - the player's, to say it.
void HoldQuotes(CEntity *penPlayer, BOOL bHold);
// Every frame: the view's FOV (ULTRAKILL's dash narrows or widens it).
void OnFrame(void);

// What happened in a tick, for the sounds, the camera and the particles.
struct Events {
  BOOL bJumped, bBounced, bWallJumped, bLastWallJump, bDashed, bDashRefused, bSlamLanded, bLanded;
  BOOL bSliding, bClinging, bGround, bDashing;
  BOOL bSlamStoredNow, bSlamStored;
  BOOL bDashJumped, bSuperSlideJumped;  // a wall jump stored the slam this tick; a stored slam rides along (slam storage)
  FLOAT fSlamFall;          // u the slam that landed fell
  FLOAT3D vVelocity, vUp;   // at the tick's end
  FLOAT fSide;              // the side keys, -1..1 (right positive)
  FLOAT fDashSide;          // a dash's direction across the view, -1..1 (right positive; 0 not dashing)
  FLOAT fLanding;           // u/s down as he landed this tick (0: no landing)
  // (the uk rules' - UkRules.h)
  BOOL bShockwave;          // the slam's shockwave let out (the slide key held through its landing)
  BOOL bSuperBounce;        // the jump was a slam bounce in its first window (ULTRAKILL plays it higher)
  FLOAT fWind;              // s of wind left (under 0: since it ran out)
  BOOL bBoost;              // dashing or sliding
  INDEX iHeadingView;       // ...its heading: 0 ahead, 1 back, 2 aside
  BOOL bWalking;            // walking on the ground
  FLOAT fLandFall;          // u/s down a landing came at this tick (0: none)
  INDEX iWallJumpsDone;     // this airtime, the one just made included
  BOOL bDucked;             // Sam crouches (the slide's low body, or stuck under something after it)
  BOOL bSlamming;           // in a slam at the tick's end (the uk rules': its fall's effect on him)
  INDEX iWallSurface;       // a wall beside him: its polygon's surface (Sam's SURFACE_*), -1 none
  FLOAT3D vWallHit;         // ...where the ray met it, its normal out of it
  FLOAT3D vWallNormal;
  INDEX iFloorSurface;      // the floor he's on as the tick began: its polygon's surface, -1 none of Sam's
  const CBrushPolygon *pbpoFloor, *pbpoWall;   // ...and the polygons themselves (this tick's only; NULL none)
};
// Every tick the rules took (UsMove): sounds started and stopped, the camera's targets set, particles spawned.
void OnTick(CEntity *penPlayer, const Events &ev);
// The view, every tick after Sam's own code set it (the slide's height, the shake).
void ApplyView(CEntity *penPlayer);
// Every tick (OnStep): one our movement's rules didn't take - Sam's own swimming, a cutscene's - the camera's rules run
// with nothing moving all the same: the shake dying away, the tilt, drops and bob back to none, the view put back (the
// owner, 2026-11-03: "in water one shot and the shake goes on without end - my head spins").
void CameraAtRest(CEntity *penPlayer);
// A level ends, a game stops, the rules let go: loops off, the view back.
void Reset(CEntity *penPlayer);
void Free(void);
// Our sounds read ahead and held - a world's load (Main's US_OnWorldLoad): each one's first play read it then (and again
// at its first play after a level's change, the engine's stock letting it go)
void Preload(void);
CTString Status(void);
// Every tick (OnStep) and frame: Sam's own voice and body sounds (Player.es m_soMouth, m_soBody: pain, death, drowning,
// breathing, the water's in and out, the jump) stopped as they start, while V1 is on - V1 has no voice (ULTRAKILL);
// his water sounds turned into ULTRAKILL's splashes, a hurt into its impact, his death into its death sound; his quotes
// (m_soSpeech) spoken by SAM instead (us_bRoboSam). The same for his sounds a level plays from its own speakers (a
// SoundHolder's: the Sewers' start, his cry and his splash).
void SilenceSam(CEntity *penPlayer, BOOL bOn);
// His health set by us, not a hit (healing over the line taken back): noted as it is now - no hurt sound for the drop.
void NoteHealth(CEntity *penPlayer);
CTString SilencedStatus(void);
// A world loaded (Main's US_OnWorldLoad): its speakers that play a sound of Sam's found.
void FindSpeakers(CWorld *pwo);
// Tests: a quote of Sam's said as his VoiceHolders have him say it (Player.es SayVoiceMessage).
void TestQuote(CEntity *penPlayer, const CTFileName &fnmQuote);
// A world loaded: the player's health noted afresh (no hurt or death sound for his coming in).
void ForgetHealth(void);
// The view now (for the trace): m down from the standing view, degrees of roll.
FLOAT ViewDown(void);
// ULTRAKILL's shake on the player's view for one frame's drawing (before it: on, a new throw; after it: off again)
void ShakeFrameOn(CEntity *penPlayer);
void ShakeFrameOff(CEntity *penPlayer);
FLOAT ViewRoll(void);

}; // namespace

#endif

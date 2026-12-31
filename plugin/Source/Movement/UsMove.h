/* UltraSam - V1's movement for Serious Sam's player: the game side of the rules (UsRules.h).
 *
 * The SeriousBridge core takes Sam's movement over (core/sam/Movement.h: one port at a time - SeriousHL.dll must not be
 * loaded with UltraSam); every tick, right before the engine moves the player, Rules() fills the rules' input from
 * Sam's player and V1's own keys, runs the step and gives its velocity back. */
#ifndef ULTRASAM_USMOVE_H
#define ULTRASAM_USMOVE_H

#include "StdH.h"
#include "UsRules.h"

namespace usmove {

extern rules::Settings _settings;
extern INDEX us_bMove;   // 1: V1's movement; 0: Sam's own
extern INDEX us_bMoveDebug; // 1: the debug line under the speedometer (the owner's P4: the slide key's and the jump's
                            // times from the landing, what the rules made of them, the speed before and after)
// 1: through enemies read off his box's own flags too - a save made mid-slide brings them back with it (0: ours alone,
// the old way - tests)
extern INDEX us_bThroughFlags;
extern INDEX us_bFloorCarries; // (dev) 1: a floor that goes - a platform, a raft, a lift - takes V1 with it
extern INDEX us_bFloorTouch;   // (dev) 1: stepping onto a lift, a bouncer, a plate that sinks V1 touches it for real (they answer to a touch)
extern INDEX us_bFloorHurts;   // (dev) 1: a floor of Sam's that hurts whoever's on it (his Lava surface) hurts V1 too
extern INDEX us_bRideStill;   // (dev) 1: on a rocket his own velocity none, his place carried (ULTRAKILL's rider's)

// Plugin startup: hook the engine. FALSE if it couldn't (Sam keeps his movement).
BOOL Init(void);
// A level ends, a game stops: the next tick starts from scratch. bWorldGone: the player's world already freed (a world
// or a save loaded - a level changed) - his entity not touched (it's gone: the crash going from Hatshepsut to Sand Canyon).
void Release(BOOL bWorldGone = FALSE);
// Every tick, after it (the uk preset walking him in water): one in Sam's swim or dive state - put back on his feet, his
// standing box and view (Sam's own asks for his swimming box are refused meanwhile) - in water of any depth (D-053).
void NoSwim(CEntity *penPlayer);
// V1's own keys for the next ticks (from every fresh player action: keys.h, or the test hooks).
void SetKeys(BOOL bDash, BOOL bSlide);
// The movement as a whole (the owner, 2026-10-19): "ours" - the hand-tuned rules (UsRules.h, rules::V1) and our camera;
// "uk" - ULTRAKILL's own rules, camera and steps as its code has them (UkRules.h, D-026). Kept in us_bUkPreset between
// runs. Anything set in the console since is replaced. FALSE: no such preset.
extern INDEX us_bUkPreset;
BOOL ApplyPreset(const char *strName);
// The uk preset is on.
BOOL Uk(void);
// Tests: the stamina set (bars).
void SetStamina(FLOAT fBars);
// The next ticks traced to %TEMP%\UltraSam\trace.csv (a line a tick).
void TraceTicks(INDEX ctTicks);
// As the rules left it: horizontal speed (u/s), on the ground, dashing, stamina (bars).
FLOAT Speed(void);
BOOL Ground(void);
BOOL Dashing(void);
// dashing, or a slide carrying a dash's invulnerability on (Dash Storage)
BOOL Invulnerable(void);
// A dash the rules start this tick: its key down now and not at their last step, a bar of stamina, not crouched under
// something (TryDash). ULTRAKILL's Dodge puts V1 on layer 15 in the FixedUpdate before the physics step that meets a blast
// made that frame - an overpump shot and a dash on one frame dodged; ours met the blast a tick before the dash began.
BOOL DashComing(void);
BOOL Sliding(void);
// ducked - under something low, as ULTRAKILL's crouching: its short capsule as a slide's
BOOL Ducked(void);
// ULTRAKILL's "jumping" left (s; NewMovement.jumping: 0.25 after a jump, 0.5 after a launch) - the uk rules'; -1 not
// theirs. V1's jump never sets Sam's jump mark (en_tmJumped - his "huh" left out): look here, not there.
FLOAT JumpingLeft(void);
BOOL Slamming(void);
FLOAT Stamina(void);
// m/s, as the rules left it; walking on the ground by ULTRAKILL's account (the uk rules' only)
FLOAT3D Velocity(void);
// m/s, ULTRAKILL's PlayerTracker.GetPlayerVelocity: his velocity - a third of it dashing, not sliding (bTrue: whole) -
// and the rocket he rides' added (his own none on it - its rider's). What its coin's throw, its Jackhammer's speed and
// its speedometer take (the owner, 2026-11-28: "flying on a rocket I overtake the coins I throw")
FLOAT3D PlayerVelocity(BOOL bTrue);
// m/s added to the player's speed at the next tick (a gun's recoil - the shotgun's, ULTRAKILL's rb.velocity +=).
void Push(const FLOAT3D &vAdd);
// The player's velocity at the next tick this (m/s), off the ground - ULTRAKILL's Launch (an explosion's: its velocity
// zeroed, the launch's given).
// fWind: its wind (s; a rocket jump's 0.75 - NewMovement.windState), -1 none. The slam and the dash over (NewMovement.Launch).
void Launch(const FLOAT3D &vVelocity, FLOAT fWind = -1.0f);
FLOAT LaunchedAgo(void);   // s since the last launch
// The player's velocity at the next tick this (m/s), nothing else touched (HookArm's rb.velocity). bPulled: the
// Whiplash pulling him - off the ground, that velocity all the tick (not while dashing), no slide, a slam begun stored.
void SetVelocity(const FLOAT3D &vVelocity, BOOL bPulled);
ULONG EnemySteps(void);    // enemy steps so far (their resets: ULTRAKILL's EnemyStepResets)
// A ride - a rocket's (Rockets.h): asked each tick before the rules with the keys (W/S, A/D, Space and Ctrl pressed); it
// answers whether he rides (the move that keeps him on it, m/s - the rules' own replaced), jumped off (a jump as from
// the ground) or left it (his velocity gone).
enum RideState { RIDE_NONE = 0, RIDE_ON, RIDE_JUMPED, RIDE_LEFT };
typedef INDEX (*RideHook)(CEntity *pen, FLOAT fForward, FLOAT fSide, BOOL bJumpPress, BOOL bSlidePress, FLOAT3D &vMove);
void SetRideHook(RideHook pfHook);
// A floor of ours, not Sam's world's (the first room's - FirstRoom.h): asked each tick he's not on Sam's ground and
// not going up, for one under his feet within fReach (m): TRUE - its normal and the gap down to it (m).
typedef BOOL (*FloorHook)(CEntity *pen, FLOAT fReach, FLOAT3D &vNormal, FLOAT &fGap);
void SetFloorHook(FloorHook pfHook);
// ULTRAKILL's PhysicalShockwave let out at vAt (m): its ring grows on its floor, each live enemy it reaches thrown up at
// fUpSpeed u/s (a cannonball on a floor's: 2 x (10000 + 80 x its speed) / 1000).
void Shockwave(const FLOAT3D &vAt, const FLOAT3D &vUp, FLOAT fUpSpeed);
BOOL Walking(void);
CTString Status(void);
// The debug line (us_bMoveDebug): the last jump's or the slide key's in the air.
CTString DebugLine(void);
// Tests: "<dives> <before> <gap>" - a bot presses V1's keys as a person does, every frame (Keys.h virtual keys): the
// slide key <before> s before each landing (by the fall's speed and the floor under him), the jump <gap> s after it;
// the first dive from the ground: the slide key, the jump <gap> s later. "off" stops it.
void TestDives(const char *strArgs);
// Tests: "<slide|jump> <down> <up> [...]" - virtual presses of V1's keys, s from now (read every frame, as real ones).
void TestPress(const char *strArgs);
// Tests: "<slams> <gap>" - slams in place: a jump, the slide key at the top held through the landing, the jump <gap> s
// after it (a bounce), the slide key again at the bounce's top...
void TestSlams(const char *strArgs);
// Every frame (OnFrame): the bot's keys.
void BotFrame(void);

}; // namespace

#endif

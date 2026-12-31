/* UltraSam - ULTRAKILL's effects run as its particle systems do (Unity's ParticleSystem: the modules its effects use -
 * D-026: how, rewritten here): the movement's (the dash's speed lines, the slide's, the slam's fall, the landing's dust)
 * and the blood's. Their settings are the player's ULTRAKILL's (tools/extract_particles.py -> Mods/UltraSam/Particles:
 * <Effect>.txt and its textures, D-002).
 *
 * An effect: its systems, each its own transform under the effect's; each lives its duration (looping or not), emits by
 * a rate and bursts from its shape (box, sphere, hemisphere, cone, circle) at its start speed, size, colour, lifetime,
 * gravity; its colour and size over lifetime; its particles' trails (a ribbon through where each went, its width and
 * colour along it and over the particle's life). Simulated in the effect's space or the world's, as each says; drawn
 * with its materials' blends (added, blended, premultiplied, multiplied double, alpha tested) in the world's depth.
 * Added ones shine by themselves; the rest take the light of Sam's picture around them (D-025). Its sprites and meshes
 * in an effect (a SpriteRenderer, a MeshRenderer) drawn as they are, through their transforms, with their ScaleNFade (an
 * alpha fading, gone at 0; a scale growing) - and a PhysicalShockwave's root growing to its size, then all of them fading
 * (the slam's shockwave, the landing's ring). Drops that say so die
 * on the world (its ThreadedParticleCollision), half of them leaving a stain there (its BloodsplatterManager's: a plane of
 * 0.32 u on the surface, one of its atlas's splatters turned anyhow, the surface times its red - lit as the surface is).
 *
 * Units: ULTRAKILL's (u, u/s; 1 u = 1.9/2.9 m), its gravity 40 u/s2 down; seconds of the game (still in a stop). */
#ifndef ULTRASAM_PARTICLES_H
#define ULTRASAM_PARTICLES_H

#include "StdH.h"

namespace particles {

extern FLOAT us_fStainSize, us_fStainStretch;   // the blood stains over ULTRAKILL's: size (2.5), stretch slantwise (1.6)
extern FLOAT us_fStainDist;   // m: the blood stains drawn as far as this from the eye
extern INDEX us_bParticles;   // 1: ULTRAKILL's effects where we have them

// The effect's file read (Mods/UltraSam/Particles/<strEffect>.txt).
BOOL Have(const char *strEffect);
// An effect at vAt (m), its forward (ULTRAKILL's +z) and up in Sam's world. Its handle (0: none - not there, or off).
INDEX Spawn(const char *strEffect, const FLOAT3D &vAt, const FLOAT3D &vForward, const FLOAT3D &vUp);
// Spawned on something (its code's Instantiate with a parent: the effect's root kept where it is under it): vAt, its
// forward and up are that something's (the slam's fall on the player).
INDEX SpawnOn(const char *strEffect, const FLOAT3D &vAt, const FLOAT3D &vForward, const FLOAT3D &vUp);
// Moved (one that follows - the slide's ahead of him, the fall's on him: what it's on).
void Move(INDEX iHandle, const FLOAT3D &vAt, const FLOAT3D &vForward, const FLOAT3D &vUp);
// No more emitted (what's out lives on), or gone at once (its Destroy).
void Stop(INDEX iHandle);
void Kill(INDEX iHandle);
// Its trails' colour over lifetime now one of its named gradients (the slide's normal or invincible one).
// Ours over ULTRAKILL's numbers for one running effect: its particles' size, brightness and birth rate (x).
void Boost(INDEX iHandle, FLOAT fSize, FLOAT fBright, FLOAT fRate);
void SetTrailGradient(INDEX iHandle, const char *strName);
// The surface it's off, as ULTRAKILL's SceneHelper.SetParticlesColors - right after its Spawn: its tinted systems' particles
// take the colour of the polygon's texture times fOfTexture (its surface's _EnviroParticleColor beside its texture), lit as
// its Sprites/Diffuse is; the added ones that colour as it is. No texture to be had: the lit ones the place's brightness
// alone, the added their own colour.
void TintBy(INDEX iHandle, const CBrushPolygon *pbpo, FLOAT fOfTexture);
// After the view: the frame's simulation and drawing.
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// After all of ours in this view's world: the slam's rings by ULTRAKILL's shader (us_iUkLooks) - its depth written then
// hides nothing of ours.
void DrawLast(void);
// Before Sam draws his world (OnPreDraw): the frame's simulation here (its rays in his world), the build asked of the
// helper thread - built beside his drawing, by the frame before's view; drawn at OnRenderView through the delta to this
// one's (docs/PERF.md item 4). pwo: the world drawn (NULL: none asked - OnRenderView builds them all, as before).
void Kick(CWorld *pwo);
// The helper's build done (waited for if it isn't yet): every call here that changes or reads the effects joins first.
void Join(void);
// One placed by the view each frame (the napalm's drops at the muzzle): built here by the view itself, not by the frame
// before's - it would trail the gun by a frame.
void FollowsView(INDEX iHandle);
extern INDEX us_bEffectsThread;   // the effects built on the helper thread (1; 0: all on Sam's, as before)
extern INDEX us_iTestThread;      // (tests) its build checked: 1 - against the same built here; 2 - against this view's
// Every effect and picture read ahead (a level's load: none read in a fight).
void Preload(void);
void Reset(void);
CTString Status(void);
// Tests: ct blood stains laid on the floors within fRadius m of the player (what many cost to draw).
void TestStains(CEntity *penPlayer, INDEX ct, FLOAT fRadius);
// The light of Sam's picture where v is on the screen (D-025: a gain and half its tint), 1 1 1 off the screen.
BOOL ScreenLight(CDrawPort *pdp, CAnyProjection3D &apr, const FLOAT3D &v, FLOAT *afLight);
// An added colour (af: r g b 0..1 and its alpha) as ULTRAKILL adds it - in linear light over what's behind it, guessed
// from afLight (the place's light, ScreenLight's): af's r g b then what to add over Sam's picture, its alpha 1.
void AddedOver(FLOAT *af, const FLOAT *afLight);
// A colour of a TrailRenderer on ULTRAKILL's shared Additive material (its shader: twice the colour times the tint, 0.25, at
// twice the alpha, 1 at most): what it adds to the picture (af: r g b and its alpha; after: r g b to add, 1).
void TrailAdded(FLOAT *af);
// A TrailRenderer on that material: where it was drawn (a point each 0.1 u), a ribbon through them facing the view, its
// width (u) by its curve (from 1 at it to 0: straight, or smooth - its keys' slopes 0) and its colour (r g b a) from the
// head's to the tail's along its length; added - or blended by its alpha (bBlended: the White material's). Drawn inside
// vmdraw's pass.
struct RibbonTrail {
  enum { POINTS = 48 };
  FLOAT3D av[POINTS];
  DOUBLE atm[POINTS];   // (as drawn - gametime::Drawn)
  INDEX ct, iNext;
  RibbonTrail() : ct(0), iNext(0) {};
  void Clear(void) { ct = iNext = 0; };
  void Draw(CAnyProjection3D &aprC, const float *afProj, const float *afRange, const FLOAT3D &vAt, DOUBLE tmNow, FLOAT fLife,
    FLOAT fWidth, BOOL bSmooth, const FLOAT *afHead, const FLOAT *afTail, BOOL bBlended = FALSE);
};
// A colour of the screen (0..1) in linear light, and back.
FLOAT ToLinear(FLOAT c);
FLOAT ToScreen(FLOAT c);

// D-025's screen reads budgeted: each one stalls the graphics card till it has drawn so far, and dozens a frame cost
// milliseconds - so a thing's light is read again only every us_iLightEvery frames, and no more than us_iLightReads
// reads a frame go in all (the rest keep their last; one not read yet takes the last read's). us_iLightReads 0: every
// thing every frame, as it was.
extern FLOAT us_fParticleRayHz;
extern FLOAT us_fParticleHz;
// 1: the looks as ULTRAKILL's shaders have them (their programs read on the night of 2026-12-03): added colours straight in
// the screen's values (its colour space is gamma - no linear light), the trails' shared Additive by its tint alone, the
// slam's ring blended by its alpha (RingAsUK), the blood drops' trails cut by their alpha and opaque, the coin's trail
// added and fading along its way, the nails' and saws' trails without a white middle, the cannonball's and the thrown saw's
// drawn, the guns' stars blended and turned, the shotgun's own star and light. Checked against ULTRAKILL's own frames of the
// same poses that night (tools/ukprobe_looks.py, check uklooks), on by default since. 0: as they were till then.
extern INDEX us_iUkLooks;
extern INDEX us_bAddOverBack;     // added effects over what's behind them in linear light, as ULTRAKILL's (1; 0: as they were)
// 1: a shader with its tint alone - the trails' shared Additive (dash, slide, slam fall, explosions, napalm, holograms, a
// checkpoint's sparks) - drawn by it, as ULTRAKILL's: 0.5; 0: by the material's own 1, brighter - as till 2026-10-27
// (the owner's to try, persistent)
extern INDEX us_bUkTrails;
extern INDEX us_bDropPredict;     // world drops' landings worked out once (1; 0: rays all their flight)
extern INDEX us_iParticleRays;
extern INDEX us_iTrailPoints;      // a trail's points at most (8; up to 24)
extern FLOAT us_fTrailFar;         // m: past it a trail's points every 2nd, past twice it every 3rd (0: all)
extern INDEX us_iStainsPerBurst;   // a burst's drops that look for the world at most (16)     // the drops' rays a step at most (24; 0: no limit)      // the particles worked out a second at most (120; 0: every frame)   // drops' rays against the world a second (0: every frame)
extern INDEX us_iLightReads;
// The quads and trails written in place (1; 0: a push at a time, as before); (tests) both ways a frame, compared.
extern INDEX us_bFastBuild;
extern INDEX us_bTestBuild;
extern INDEX us_iLightEvery;
struct LightCache {
  FLOAT af[3];
  ULONG ulFrame;
  BOOL bHas;
  ULONG ulAsk;     // its read asked without the stall, its answer not come yet (vmdraw::AsyncRead's ticket; 0: none)
  LightCache() : ulFrame(0), bHas(FALSE), ulAsk(0) { af[0] = af[1] = af[2] = 1.0f; }
};
// Its light (as ScreenLight), read again when stale and the frame's reads allow; FALSE - off the screen, none yet.
BOOL CachedLight(CDrawPort *pdp, CAnyProjection3D &apr, const FLOAT3D &v, LightCache &lc, FLOAT *afLight);
// A read for one with its own way of reading (the coins'): TRUE - this frame's reads allow it (one taken).
BOOL TakeRead(void);
// The reads without the stall (1; 0: each one waits for the graphics card, as before - the night of 2026-10-22: a
// blood-soaked horde's first read of a frame waited 9 ms for it): asked now, answered a frame or two later
// (vmdraw::AsyncRead) - the light changes slowly. Async(): on, and this GL has the buffers for it.
extern INDEX us_bLightAsync;
BOOL Async(void);
// D-025's light of a square of Sam's picture (ct pixels RGBA8): a gain clamp(brightness / 0.40, 0.22, 1.25), half its tint.
void LightOfPixels(const UBYTE *aub, INDEX ct, FLOAT *afLight);
// Tests: the screen shot (Shots/later.tga) us_fTestShotOnIn s after the next spawn of an effect whose name starts
// with us_strTestShotOn.
extern CTString us_strTestShotOn;
extern FLOAT us_fTestShotOnIn;
FLOAT ShotRequest(void);   // its seconds once asked (0: none)

}; // namespace

#endif

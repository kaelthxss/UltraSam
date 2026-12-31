/* UltraSam - ULTRAKILL's gasoline (its Firestarter's alternate fire) on Sam's flamethrower (D-033: slot 4's third variant -
 * its fire Sam's own, its alternate fire this): a spray of drops from a fuel of 1 (0.015 a drop, a drop every 0.02 s,
 * back 0.125 a second, 0.25 to start); a drop on the world leaves a stain, on an enemy its fuel (0.1, 5 at most); fire
 * lights them - an explosion, Sam's flames, a burning enemy - a stain burns 6 s and fades 2 s, setting enemies in it on
 * fire and hurting the player 10; a burning enemy takes 0.5 (with fuel; 0.2 without) every 0.5 s, its fuel 0.175 less.
 * By its code's numbers (MECHANICS 3.5, D-024). */
#pragma once

namespace gasoline {

extern INDEX us_bGasoline;   // 1: the flamethrower's alternate fire is ULTRAKILL's gasoline
extern INDEX us_iGasDump;    // tests: its drops (in the view, their trails' ends) into the log for n frames
extern INDEX us_iFireLook;    // its fires: 0 ULTRAKILL's light added (pink-white over a light sky), 1 blended (orange kept)

// Every tick with the flamethrower in hand: its alternate fire held or not (its drops, its fuel).
void Spray(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vDir, BOOL bHeld);
FLOAT Fuel(void);   // 0..1

// Fire at vAt (m) out to fRadius (m): the stains there set burning (an explosion, Sam's flame, a burning enemy). TRUE:
// there were some (StainVoxelManager.TryIgniteAt's - a rocket's harmless explosion made the usual one by it).
BOOL IgniteAt(const FLOAT3D &vAt, FLOAT fRadius);
// An enemy hurt by Sam's fire: if it's gasolined, set burning (ours: its fuel's damage).
void OnEnemyBurnt(CEntity *penEnemy);
// A stain on the floor under the feet at vFeet (m): ULTRAKILL's floor with gasoline on it has no friction (its
// NewMovement.CheckForGasoline: a stain in the voxel column under the player).
BOOL Underfoot(const FLOAT3D &vFeet, const FLOAT3D &vUp);
// The enemy burning (its Flammable's burning: our gasoline's fire on it).
BOOL IsBurning(CEntity *penEnemy);
// tests: a stain on the floor at vAt (m)
void TestStainAt(const FLOAT3D &vAt, const FLOAT3D &vUp);
// tests: an enemy's gasoline (its fuel 0..5) - as drops on him would leave it
void TestSoak(ULONG ulEnemyID, FLOAT fFuel);

void OnStep(CEntity *penPlayer);
// Each frame, before the particles are drawn: the muzzle's drops where the view now puts the barrel's end.
void PlaceMuzzle(const CPlacement3D &plView);
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
void Reset(void);
CTString Status(void);

}

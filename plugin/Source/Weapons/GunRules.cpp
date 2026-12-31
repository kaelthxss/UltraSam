/* UltraSam - ULTRAKILL's guns' rules, pure. See GunRules.h. */
#include "StdH.h"
#include "GameTime.h"
#include "GunRules.h"

namespace gunrules {

// (its cooldown: the shot's shootCharge back at 200 a second - 0.5 s - and its Shoot / Shoot2 clip's ReadyGun, 0.6169 s
// at x1.2 - 0.514 s: the later of the two. Ours 0.5 till 2026-12-02 - D-074, "all pauses as ULTRAKILL")
const Fire REVOLVER = { 1.0f, 0.6169f / 1.2f, 2.0f, 1.5f };
const Fire REVOLVER_ALT = { 1.25f, 1.19f, 1.0f, 1.0f };
// (the charge: code - Revolver: its charge of 100 grows 175 a second, 0.571 s; the wiki says half a second)
const ChargedFire PIERCER = { 100.0f / 175.0f, 2.5f, 3, 3, 1.0f, 2.5f };
const ChargedFire PIERCER_ALT = { 100.0f / 175.0f, 5.0f, 6, 4, 1.25f, 1.0f };

BOOL Pull(Trigger &tr, const Fire &fi, BOOL bHeld, FLOAT fNow) {
  // further off than a cooldown: the time went back (a save loaded) - ready now
  if (tr.fNext - fNow > gametime::Span(fNow, fi.fCooldown) + gametime::TICK) tr.fNext = fNow;
  // (the ticks' times are sums of floats: a time due this tick may come out a hair later than now)
  if (!bHeld || fNow + 0.001f < tr.fNext) return FALSE;
  // (held on - this one came within a tick of its time: the next from that time, not this tick's - its cooldown kept in
  // the mean on our 0.05 s ticks, as ULTRAKILL's frames keep it: the revolver's 0.514 s, 0.55 and 0.5 by turns, not 0.55
  // every time. A press after a pause - from now)
  const FLOAT fFrom = fNow - tr.fNext < gametime::TICK - 0.001f ? Max(tr.fNext, fNow - gametime::TICK) : fNow;
  tr.fNext = gametime::After(fFrom, fi.fCooldown);
  return TRUE;
};

ChargeEvent Hold(Charge &ch, const ChargedFire &cf, BOOL bHeld, BOOL bFire, BOOL bReady, FLOAT fNow, FLOAT dt) {
  // (the time went back - a save loaded: ready now, nothing charging)
  if (ch.fNext - fNow > gametime::Span(fNow, cf.fCooldown) + gametime::TICK || (ch.bCharging && ch.fStart > fNow + 0.001f)) {
    ch.fNext = fNow;
    ch.bCharging = ch.bReady = FALSE;
    ch.fValue = 0.0f;
  }
  // (Revolver.Update: all of it only while the gun's ready - its gunReady and shootReady; else the charge stands still)
  if (!bReady) return CH_NONE;
  const FLOAT fStep = 100.0f / cf.fCharge * dt;   // (175 a second)
  // full: let go of the key, or the left button - its charged beam
  if (ch.fValue >= 100.0f - 0.001f && ((ch.bCharging && !bHeld) || bFire)) {
    ch.bCharging = ch.bReady = FALSE;
    ch.fValue = 0.0f;
    ch.fNext = gametime::After(fNow, cf.fCooldown);
    return CH_FIRE;
  }
  // held, its battery full: charging - from what's left of the last charge (the press's own tick adds nothing: held
  // 0.571 s, charged on the tick at 0.6 s as before)
  if (bHeld && fNow + 0.001f >= ch.fNext) {
    if (!ch.bCharging) {
      ch.bCharging = TRUE;
      ch.fStart = fNow;
      return CH_START;
    }
    ch.fValue = Min(ch.fValue + fStep, 100.0f);
    if (!ch.bReady && ch.fValue >= 100.0f - 0.001f) {
      ch.bReady = TRUE;
      return CH_READY;
    }
    return CH_NONE;
  }
  // not charging: what's left falls at the same rate (let go early: nothing fires, nothing waits - a plain shot the tick
  // after, Pull being before this; the charge kept for the next hold)
  const BOOL bWas = ch.bCharging;
  ch.bCharging = ch.bReady = FALSE;
  ch.fValue = Max(ch.fValue - fStep, 0.0f);
  return bWas ? CH_CANCEL : CH_NONE;
};

INDEX PierceHits(const ChargedFire &cf, FLOAT fHealth, FLOAT fPerHit, INDEX &ctLeft) {
  if (ctLeft <= 0 || fPerHit <= 0.0f) return 0;
  // as many as kill it, no more than a target takes - then on to the next while hits are left (ULTRAKILL's
  // PiercingShotCheck: one alive after its maxHitsPerTarget is passed by; ours ended the beam in it - the alternative's
  // 6 hits, 4 on one, gave the next enemy nothing)
  const INDEX ctKill = (INDEX)ceilf(fHealth / fPerHit - 0.0001f);
  const INDEX ct = Max((INDEX)1, Min(Min(ctLeft, cf.ctPerTarget), ctKill));
  ctLeft -= ct;
  return ct;
};

void Pierce(const ChargedFire &cf, const FLOAT *afHealth, const FLOAT *afPerHit, INDEX ctTargets, INDEX *aiHits) {
  INDEX ctLeft = cf.ctHits;
  for (INDEX i = 0; i < ctTargets; i++) aiHits[i] = PierceHits(cf, afHealth[i], afPerHit[i], ctLeft);
};

BOOL Through(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fHit, const FLOAT3D &vCentre, FLOAT fRadius) {
  // the beam's nearest point to the centre
  const FLOAT fAlong = (vCentre - vFrom) % vDir;
  if (fAlong < 0.0f) return FALSE;
  const FLOAT3D vNearest = vFrom + vDir * fAlong;
  const FLOAT fOff = (vCentre - vNearest).Length();
  if (fOff > fRadius) return FALSE;
  // where it enters the sphere: before the beam stops
  const FLOAT fEnter = fAlong - Sqrt(Max(fRadius * fRadius - fOff * fOff, 0.0f));
  return fEnter <= fHit + 0.01f;
};

void CritPoint(const FLOATaabbox3D &box, FLOAT3D &vCentre, FLOAT &fRadius) {
  const FLOAT3D vSize = box.Size();
  // a sixth of its height, no smaller than a hand's width, no bigger than half a metre [check]
  fRadius = Clamp(vSize(2) / 6.0f, 0.12f, 0.5f);
  const FLOAT3D vMid = box.Center();
  vCentre = FLOAT3D(vMid(1), box.Max()(2) - fRadius, vMid(3));
};

}; // namespace

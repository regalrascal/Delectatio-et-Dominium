#pragma once
#include "RotationSafety.h"
namespace ownedRotation {
enum class Result { None, Ready, InvalidInput, ForeignRotation, InvalidCandidate, ForeignTranslation };
enum class Removal { PreserveLive, TrackingTranslationReset, AlreadyRemoved };
class Write {
 bool pending=false;
 tilt::T before{},written{};
 tilt::V pivot{},eyeOffset{},previousTracking{};
 bool haveTracking=false;
public:
 bool Pending() const {return pending;}
 bool Arm(tilt::T base,tilt::T applied,tilt::V center,tilt::V positionOffset={}){
  if(pending||!rotationSafety::transform(base)||!rotationSafety::transform(applied)||!rotationSafety::finite(center)||!rotationSafety::finite(positionOffset))return false;
  before=base;written=applied;pivot=center;eyeOffset=positionOffset;haveTracking=false;pending=true;return true;
 }
 Result Plan(tilt::T current,tilt::T& candidate) const {return PlanAt(current,pivot,candidate);}
 Result PlanAt(tilt::T current,tilt::V livePivot,tilt::T& candidate,Removal* mode=nullptr) const {
  if(mode)*mode=Removal::PreserveLive;
  if(!pending)return Result::None;
  if(!rotationSafety::finite(livePivot)||!rotationSafety::transform(current)||!rotationSafety::transform(before)||!rotationSafety::transform(written))return Result::InvalidInput;
  // Observed engine tracking reset: RoomNode local translation becomes the
  // negative previous tracking XY with zero Z, independently of its rotation.
  // Only recognize this narrow signature when our pivot offset is substantial;
  // never subtract the old offset twice, never restore a cached absolute pose.
  const tilt::V reset{-pivot.x,-pivot.y,0};
  const auto resetDelta=current.pos-reset,offset=written.pos-before.pos;
  const bool translationReset=tilt::dot(resetDelta,resetDelta)<=0.1f*0.1f && tilt::dot(offset,offset)>1.f;
  if(translationReset&&tilt::approxEqual(current.rot,before.rot)){
   candidate=current;if(mode)*mode=Removal::AlreadyRemoved;return Result::Ready;
  }
  // A foreign rotation has ambiguous composition order; retain ownership and defer.
  if(!tilt::approxEqual(current.rot,written.rot))return Result::ForeignRotation;
  // Preserve the live tracking point, not the pivot from last frame.
  // Use current translation and scale. A large external translation is not an
  // excuse to strand our rotation, and is never replaced by a cached position.
  if(translationReset){
   candidate=current;candidate.rot=before.rot;
   if(mode)*mode=Removal::TrackingTranslationReset;
  }else {candidate=tilt::removeOwned(current,before,livePivot);candidate.pos=candidate.pos-eyeOffset;}
  return rotationSafety::transform(candidate)?Result::Ready:Result::InvalidCandidate;
 }
 // Runtime path: do not infer ownership of an arbitrary changed position.
 Result PlanPaired(tilt::T current,tilt::V livePivot,tilt::T& candidate,Removal* mode=nullptr) const {
  if(!pending)return Result::None;
  if(!rotationSafety::transform(current)||!rotationSafety::finite(livePivot))return Result::InvalidInput;
  const auto length2=[](tilt::V v){return tilt::dot(v,v);};
  const tilt::V reset{-pivot.x,-pivot.y,0};
  const bool resetSignature=length2(current.pos-reset)<=.01f;
  const bool writtenPosition=length2(current.pos-written.pos)<=.01f;
  const bool originalPosition=length2(current.pos-before.pos)<=.01f;
  if(!tilt::approxEqual(current.scale,written.scale))return Result::ForeignTranslation;
  if(!resetSignature&&!writtenPosition&&!originalPosition)return Result::ForeignTranslation;
  const bool originalExact=tilt::approxEqual(current.pos,before.pos);
  const bool writtenExact=tilt::approxEqual(current.pos,written.pos);
  if(((originalPosition||resetSignature)&&!writtenPosition)||(originalExact&&!writtenExact)){
   if(!tilt::approxEqual(current.rot,written.rot)&&!tilt::approxEqual(current.rot,before.rot))return Result::ForeignRotation;
   candidate=current;candidate.rot=before.rot;
   if(mode)*mode=tilt::approxEqual(current.rot,before.rot)?Removal::AlreadyRemoved:Removal::TrackingTranslationReset;
   return Result::Ready;
  }
  return PlanAt(current,livePivot,candidate,mode);
 }
 struct Evidence {float savedReset{},liveReset{},previousReset{-1};bool ownRotation{},originalRotation{};};
 Evidence Inspect(tilt::T current,tilt::V livePivot) const {
  const auto distance=[](tilt::V a,tilt::V b){const auto d=a-b;return std::sqrt(tilt::dot(d,d));};
  Evidence e;
  e.savedReset=distance(current.pos,{-pivot.x,-pivot.y,0});
  e.liveReset=distance(current.pos,{-livePivot.x,-livePivot.y,0});
  if(haveTracking)e.previousReset=distance(current.pos,{-previousTracking.x,-previousTracking.y,0});
  e.ownRotation=tilt::approxEqual(current.rot,written.rot);e.originalRotation=tilt::approxEqual(current.rot,before.rot);return e;
 }
 Result PlanTracked(tilt::T current,tilt::V livePivot,tilt::T& candidate,Removal* mode=nullptr){
  if(!pending)return Result::None;
  if(!rotationSafety::transform(current)||!rotationSafety::finite(livePivot))return Result::InvalidInput;
  const auto e=Inspect(current,livePivot);
  // A tracking refresh can occur after the render write. Accept only the same
  // narrow XY cancellation/Z=0 signature from live or one-callback-lag tracking,
  // with a known rotation and unchanged scale. No tolerance expansion.
  const bool freshReset=e.liveReset<=.1f||(e.previousReset>=0&&e.previousReset<=.1f);
  const bool intact=tilt::approxEqual(current.pos,written.pos);
  previousTracking=livePivot;haveTracking=true;
  if(freshReset&&!intact){
   if(!tilt::approxEqual(current.scale,written.scale))return Result::ForeignTranslation;
   if(!e.ownRotation&&!e.originalRotation)return Result::ForeignRotation;
   candidate=current;candidate.rot=before.rot;
   if(mode)*mode=e.originalRotation?Removal::AlreadyRemoved:Removal::TrackingTranslationReset;
   return Result::Ready;
  }
  return PlanPaired(current,livePivot,candidate,mode);
 }
 void Commit(){pending=false;}
 // Only when a load boundary or a replaced RoomNode retires the old context.
 void Discard(){pending=false;}
};
}

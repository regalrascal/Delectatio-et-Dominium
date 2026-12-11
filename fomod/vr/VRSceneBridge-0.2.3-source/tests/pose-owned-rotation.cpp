#include "../src/PoseTilt/OwnedRotation.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace tilt;
int main(){
 using ownedRotation::Result;
 ownedRotation::Write record;
 const T base{axisAngle({0,0,1},0.7f),{27000,-800,-1700},0.81f};
 const V pivot{5,-3,170};
 const T written=rotationSafety::stableAround(base,pivot,axisAngle({1,0,0},3.14159265f));
 assert(record.Arm(base,written,pivot));
 assert(!record.Arm(base,base,pivot)); // Pending inversion must not be overwritten by a new motion.
 T invalid=written;invalid.pos.x=std::numeric_limits<float>::quiet_NaN();T candidate;
 assert(record.Plan(invalid,candidate)==Result::InvalidInput&&record.Pending());
 T foreignRotation=written;foreignRotation.rot=axisAngle({0,0,1},0.2f)*written.rot;
 assert(record.Plan(foreignRotation,candidate)==Result::ForeignRotation&&record.Pending());
 for(const V shift:{V{0,0,0},V{0,0,300},V{10000,-4000,1000},V{-20000,5000,-2000}}){
  T current=written;current.pos=current.pos+shift;
  assert(record.Plan(current,candidate)==Result::Ready);
  assert(record.Pending()); // Planning a removal is not the actual scene-node write.
  assert(approxEqual(candidate.rot,base.rot));
  const V error=candidate.pos-(base.pos+shift);assert(dot(error,error)<0.003f*0.003f);
  const V pivotError=point(current,pivot)-point(candidate,pivot);assert(dot(pivotError,pivotError)<0.003f*0.003f);
 }
 // Model the native write followed by Commit, then a new upright animation.
 record.Commit();assert(!record.Pending());
 assert(record.Plan(base,candidate)==Result::None);
 const T upright=rotationSafety::stableAround(base,pivot,M{});
 assert(record.Arm(base,upright,pivot));
 assert(record.Plan(upright,candidate)==Result::Ready);record.Commit();
 assert(approxEqual(candidate.rot,base.rot));
 // Stress cleanup with large valid foreign translations, rotation, scale and inversion.
 for(int i=0;i<10000;++i){
  T b{axisAngle({0,0,1},i*0.001f),{27000,-800,-1700},0.81f};
  const T w=rotationSafety::stableAround(b,pivot,axisAngle(unit(V{1,2,3}),i*0.011f));
  assert(record.Arm(b,w,pivot));T current=w;const V shift{1000,-500,300};current.pos=current.pos+shift;
  assert(record.Plan(current,candidate)==Result::Ready);assert(record.Pending());record.Commit();
  const V error=candidate.pos-(b.pos+shift);assert(dot(error,error)<0.005f*0.005f);
  assert(approxEqual(candidate.rot,b.rot));
 }
 // Regression: tracking point moves after the previous render write.
 // The old cached pivot moves the new tracking point; PlanAt must not.
 for(int i=0;i<10000;++i){
  const V live=pivot+V{float(i%17)-8,float(i%23)-11,float(i%13)-6};
  const T w=rotationSafety::stableAround(base,pivot,axisAngle({1,0,0},3.14159265f));
  assert(record.Arm(base,w,pivot));T current=w;current.pos=current.pos+V{500,-200,300};current.scale=0.9f;
  T stale;assert(record.Plan(current,stale)==Result::Ready);
  assert(record.PlanAt(current,live,candidate)==Result::Ready);
  const V error=point(current,live)-point(candidate,live);assert(dot(error,error)<0.006f*0.006f);
  assert(approxEqual(candidate.rot,base.rot));assert(candidate.scale==current.scale);
  record.Commit();
 }
 // Regression from 180-degree game log: engine resets tracking translation
 // while leaving our rotation. Removing the offset again causes ~250-unit drift.
 for(int i=0;i<10000;++i){
  const V center{float(i%13)-6,float(i%19)-9,125};
  const V trackingReset{-center.x,-center.y,0};
  const T raw{axisAngle({0,0,1},0.3f),trackingReset,0.81f};
  const T applied=rotationSafety::stableAround(raw,center,axisAngle({1,0,0},3.14159265f));
  assert(record.Arm(raw,applied,center));
  T reset=applied;reset.pos=trackingReset;
  ownedRotation::Removal mode;
  assert(record.PlanAt(reset,center+V{.02f,.03f,-.01f},candidate,&mode)==Result::Ready);
  assert(mode==ownedRotation::Removal::TrackingTranslationReset);
  assert(approxEqual(candidate.pos,trackingReset)&&approxEqual(candidate.rot,raw.rot));
  // Repeating frames must not accumulate any offset.
  record.Commit();assert(record.Arm(raw,applied,center));
  assert(record.PlanAt(raw,center,candidate,&mode)==Result::Ready);
  assert(mode==ownedRotation::Removal::AlreadyRemoved);record.Commit();
 }
 // Ambiguous reset-like translation outside tolerance preserves the live pivot.
 const T raw{M{},{-pivot.x,-pivot.y,0},1};
 const T ap=rotationSafety::stableAround(raw,pivot,axisAngle({1,0,0},3.14159265f));
 assert(record.Arm(raw,ap,pivot));T near=ap;near.pos=raw.pos+V{1,0,0};ownedRotation::Removal mode;
 assert(record.PlanAt(near,pivot,candidate,&mode)==Result::Ready);
 assert(mode==ownedRotation::Removal::PreserveLive);record.Commit();
 std::cout<<"PASS: 10000 paired reset and already-removed cases; 10000 moved-live-pivot preservation cases; inversion cleanup after >256-unit external translation, current position preserved, failed plans retain ownership, no overwrite of pending record, upright motion after cleanup, 10000-frame stress\n";
}

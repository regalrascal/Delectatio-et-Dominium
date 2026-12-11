#include "../src/PoseTilt/EyeMath.h"
#include "../src/PoseTilt/OwnedRotation.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace tilt;
T compose(T a,T b){return {a.rot*b.rot,point(a,b.pos),a.scale*b.scale};}
bool near(V a,V b,float eps=.01f){const auto d=a-b;return dot(d,d)<eps*eps;}
int main(){
 ownedRotation::Write record;eyeMath::Plan plan;
 for(int i=0;i<10000;++i){
  T parent{axisAngle(unit(V{1,2,3}),i*.001f),{27000,-800,-1700},.8f+float(i%5)*.1f};
  T base{axisAngle({0,0,1},i*.003f),{-4,-20,0},.81f};V p{4,20,125};
  const auto hmd=point(compose(parent,base),p);
  const auto target=hmd+V{4,-8,12};
  assert(eyeMath::Correction(hmd,target,parent,32,plan)==eyeMath::Result::Apply);
  T applied=rotationSafety::stableAround(base,p,axisAngle(unit(V{1,2,3}),3.14159265f));applied.pos=applied.pos+plan.parentDelta;
  assert(near(point(compose(parent,applied),p),target));
  assert(record.Arm(base,applied,p,plan.parentDelta));T undo;ownedRotation::Removal mode;
  assert(record.PlanTracked(applied,p,undo,&mode)==ownedRotation::Result::Ready);
  assert(near(undo.pos,base.pos)&&approxEqual(undo.rot,base.rot));
  assert(near(point(compose(parent,undo),p),hmd));record.Commit();
  // Position reset removes both pivot and eye compensation: no double subtraction.
  assert(record.Arm(base,applied,p,plan.parentDelta));T reset=applied;reset.pos={-p.x,-p.y,0};
  assert(record.PlanTracked(reset,p,undo,&mode)==ownedRotation::Result::Ready);
  assert(near(undo.pos,reset.pos)&&approxEqual(undo.rot,base.rot));record.Commit();
  // Unknown translation must never be accepted as our intact eye correction.
  assert(record.Arm(base,applied,p,plan.parentDelta));T foreign=applied;foreign.pos=foreign.pos+V{10,0,0};
  assert(record.PlanTracked(foreign,p,undo,&mode)==ownedRotation::Result::ForeignTranslation&&record.Pending());record.Discard();
 }
 assert(eyeMath::Correction({},V{33,0,0},T{},32,plan)==eyeMath::Result::TooFar);
 assert(eyeMath::Correction({},V{},T{},32,plan)==eyeMath::Result::Unchanged);
 assert(eyeMath::Correction({},V{std::numeric_limits<float>::quiet_NaN(),0,0},T{},32,plan)==eyeMath::Result::Invalid);
 // Fallback requires stable upright first person and is frozen during scenes.
 eyeMath::IdleReference idle;T head{},hmd{};hmd.pos={0,8,3};
 for(int i=0;i<1000;++i){idle.Observe(head,hmd,.02f,false);}assert(!idle.Ready());
 for(int i=0;i<60;++i){idle.Observe(head,hmd,.02f,true);}assert(idle.Ready());const auto saved=idle.Local();
 hmd.pos={0,-9,-14};for(int i=0;i<1000;++i){idle.Observe(head,hmd,.02f,false);}assert(near(saved,idle.Local()));
 idle.Reset();hmd.rot=axisAngle({1,0,0},3.14159265f);for(int i=0;i<1000;++i){idle.Observe(head,hmd,.02f,true);}assert(!idle.Ready());
 // Small eye-only offsets already removed by engine reset must not be removed twice.
 T base{};V p{0,0,0};T applied=base;applied.pos={0,0,.5f};assert(record.Arm(base,applied,p,{0,0,.5f}));T undo;
 assert(record.PlanTracked(base,p,undo)==ownedRotation::Result::Ready&&near(undo.pos,base.pos));record.Commit();
 applied.pos={0,0,.05f};assert(record.Arm(base,applied,p,{0,0,.05f}));
 assert(record.PlanTracked(base,p,undo)==ownedRotation::Result::Ready&&near(undo.pos,base.pos));record.Commit();
 std::cout<<"PASS 10000 rotated/scaled parent eye placements, inversion undo, reset/ambiguous ownership, correction bounds, stable idle fallback frozen in scene, no cumulative drift\n";
}

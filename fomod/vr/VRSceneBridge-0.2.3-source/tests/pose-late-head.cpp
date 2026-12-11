#include "../src/PoseTilt/LatePosePlan.h"
#include "../src/PoseTilt/EyeMath.h"
#include "../src/PoseTilt/OwnedRotation.h"
#include <cassert>
#include <iostream>
using namespace tilt;
float length(V p){return std::sqrt(dot(p,p));}
bool near(V a,V b,float eps=.002f){return length(a-b)<eps;}
T compose(T a,T b){return {a.rot*b.rot,point(a,b.pos),a.scale*b.scale};}
int main(){
 // Observed eye targets: old correction succeeds numerically but misses late target.
 for(auto pair:{std::pair{V{720.3099f,-362.04166f,-237.18689f},V{743.4899f,-334.38168f,-237.13074f}},
                 std::pair{V{710.1514f,-358.45377f,-230.51292f},V{727.80133f,-350.01065f,-230.26976f}}}){
  auto [early,late]=pair;assert(length(late-early)>19);
  const V hmd=late+V{7,-4,2};eyeMath::Plan eye;
  assert(eyeMath::Correction(hmd,late,T{},32,eye)==eyeMath::Result::Apply);
  assert(near(hmd+eye.worldDelta,late));assert(length((hmd+eye.worldDelta)-early)>19);
 }
 for(int i=0;i<10000;++i){
  const auto head=axisAngle(unit(V{1,2,3}),float(i)*.0007f);
  const auto room=axisAngle({0,0,1},float(i)*.0011f);
  latePose::Rotation plan;
  assert(latePose::Plan(head,M{},M{},room,Q{},true,.011f,.25f,0,180,plan));
  // New target depends on the late head, irrespective of a stale early orientation.
  assert(near((matrix(plan.filtered)*room)*V{0,1,0},head*V{0,1,0}));
  T parent{room,{730,-340,-250},1},base{M{},V{},1};const V pivot{5,-2,90};
  const auto input=point(parent,pivot),target=input+V{7,-4,2};eyeMath::Plan eye;
  assert(eyeMath::Correction(input,target,parent,32,eye)==eyeMath::Result::Apply);
  const auto q=transpose(parent.rot)*matrix(plan.filtered)*parent.rot;
  auto written=rotationSafety::stableAround(base,pivot,q);written.pos=written.pos+eye.parentDelta;
  assert(near(point(compose(parent,written),pivot),target));
  ownedRotation::Write owned;assert(owned.Arm(base,written,pivot,eye.parentDelta));T restored;
  assert(owned.PlanTracked(written,pivot,restored)==ownedRotation::Result::Ready);
  assert(near(point(compose(parent,restored),pivot),input));
 }
 latePose::Rotation plan;
 assert(latePose::Plan(axisAngle({1,0,0},3.14159265f),M{},M{},M{},Q{},true,.01f,.25f,8,180,plan));
 assert(plan.rawDegrees>179.9f);assert((matrix(plan.filtered)*V{0,0,1}).z<-.999f);
 assert(latePose::Plan(M{},M{},M{},M{},plan.filtered,false,.01f,.25f,8,180,plan));
 assert(angle(plan.filtered)<3.14159265f); // smoothing moves toward new upright target
 std::cout<<"Late-head plan: recorded36.09/19.57 eye shifts,10000 late orientation/eye/owned-undo samples,180-degree and upright transition PASS\n";
}

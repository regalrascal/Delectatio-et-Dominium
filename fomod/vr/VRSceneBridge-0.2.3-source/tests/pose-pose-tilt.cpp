#include "../src/PoseTilt/TiltMath.h"
#include <cassert>
#include <iostream>
using namespace tilt;
int main(){
 constexpr float pi=3.14159265359f;
 for(V up: {V{1,0,0},V{-1,0,0},V{0,1,0},V{0,-1,0},V{0,0,1}})assert(approxEqual(swing(up)*V{0,0,1},up));
 assert(approxEqual(limitedUp({0,0,-1},pi/2).z,0));
 T base{axisAngle({0,0,1},0.7f),{20,-30,11},2};V head{2,4,80},hand{12,24,40};
 const auto q=swing(unit(V{1,1,0}));const auto turned=around(base,head,q);
 assert(approxEqual(point(base,head),point(turned,head)));
 assert(approxEqual(point(turned,hand)-point(turned,head),(base.rot*q*(hand-head))*base.scale));
 assert(approxEqual(inversePoint(turned,point(turned,hand)),hand));
 auto restored=removeOwned(turned,base,head);assert(approxEqual(restored.rot,base.rot)&&approxEqual(restored.pos,base.pos));
 const V foreign{4,5,6};auto changed=turned;changed.pos=changed.pos+foreign;
 restored=removeOwned(changed,base,head);assert(approxEqual(restored.pos,base.pos+foreign));
 assert(approxEqual(point(restored,head),point(changed,head)));
 // Model VRIK translating the tilted room to a newly animated head position.
 T current=base;
 for(int i=0;i<10000;++i){
  auto t=around(current,head,q);const V desired=point(base,head)+foreign;
  t.pos=desired-(t.rot*head)*t.scale;
  current=removeOwned(t,current,head);
  assert(approxEqual(point(current,head),desired));
 }
 assert(approxEqual(current.rot,base.rot));

 const M bind=axisAngle(unit(V{1,2,3}),1.2f);
 for(float yaw: {0.f,0.7f,-2.2f}){
  const M heading=axisAngle({0,0,1},yaw);
  for(V axis: {V{1,0,0},V{0,1,0},V{0,0,1},unit(V{1,2,3})}){
   Q filtered{};M prior;
   for(int deg=0;deg<=360;++deg){
    const M desired=axisAngle(axis,deg*pi/180);
    const M bone=heading*desired*bind;
    const M rotation=poseFrame(bone,bind,heading);
    assert(approxEqual(rotation,heading*desired*transpose(heading)));
    const Q target=quaternion(rotation);
    assert(approxEqual(matrix(target),rotation));
    filtered=slerp(filtered,target,1);
    const M actual=matrix(filtered);
    for(V basis: {V{1,0,0},V{0,1,0},V{0,0,1}}){
     assert(approxEqual(actual*(heading*basis),bone*transpose(bind)*basis));
     assert(dot(actual*basis,prior*basis)>0.99f);
    }
    const auto moved=around(base,head,transpose(base.rot)*actual*base.rot);
    assert(approxEqual(point(moved,head),point(base,head)));
    const auto undone=removeOwned(moved,base,head);
    assert(approxEqual(undone.pos,base.pos));
    prior=actual;
   }
  }
 }
 // Same up direction, opposite forward: distinguish inverted roll from pitch.
 const M roll=axisAngle({0,1,0},pi),pitch=axisAngle({1,0,0},pi);
 assert(approxEqual(roll*V{0,0,1},pitch*V{0,0,1}));
 assert(dot(roll*V{0,1,0},pitch*V{0,1,0}) < -0.99f);
 assert(approxEqual(matrix(quaternion(roll)),roll));
 assert(approxEqual(matrix(quaternion(pitch)),pitch));
 Q interpolated{};const Q inverted=quaternion(pitch);
 for(int i=0;i<1000;++i)interpolated=slerp(interpolated,inverted,0.05f);
 assert(approxEqual(matrix(interpolated),pitch));
 assert(std::abs(angle(limited(inverted,pi/2))-pi/2)<0.0001f);
 std::cout<<"PASS: full up/forward frame, 360 continuity across 180, heading/bind cancellation, quaternion interpolation/cap, HMD pivot and 10000-frame translation preservation\n";
}

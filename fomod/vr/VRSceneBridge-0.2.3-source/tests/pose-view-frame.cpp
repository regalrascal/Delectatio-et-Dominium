#include "../src/PoseTilt/ViewFrameMath.h"
#include "../src/PoseTilt/RotationSafety.h"
#include <cassert>
#include <iostream>
using namespace tilt;
int main(){
 const float pi=3.14159265359f;
 for(float idleYaw:{-2.f,0.f,2.f})for(float tiltAngle:{0.f,pi/2,pi,-pi})for(float turn:{-1.f,0.f,1.f}){
  const M idleRoom=axisAngle({0,0,1},idleYaw);
  // Arbitrary bind orientation, including axes unlike camera forward/up.
  const M bind=axisAngle(unit(V{1,2,3}),1.2f);
  const M idleHead=idleRoom*bind;
  const M calibration=viewFrame::Calibrate(idleHead,idleRoom);
  assert(approxEqual(viewFrame::Desired(idleHead,calibration,M{}),idleRoom));
  const M animation=axisAngle({1,0,0},tiltAngle);
  const M animatedHead=animation*idleHead;
  const M userTurn=axisAngle({0,0,1},turn);
  const M desired=viewFrame::Desired(animatedHead,calibration,userTurn);
  assert(approxEqual(desired,animation*idleRoom*userTurn));
  // Arbitrary room heading must not introduce a 180-degree facing flip.
  T base{axisAngle({0,0,1},-0.7f),{27000,-800,-1700},0.81f};
  const M correction=viewFrame::Correction(desired,base.rot);
  const M local=transpose(base.rot)*correction*base.rot;
  const V pivot{5,-3,170};
  const T output=rotationSafety::stableAround(base,pivot,local);
  assert(approxEqual(output.rot,desired));
  const V error=point(output,pivot)-point(base,pivot);
  assert(dot(error,error)<0.002f*0.002f);
  const T restored=removeOwned(output,base,pivot);
  assert(approxEqual(restored.rot,base.rot));
  const V restoreError=restored.pos-base.pos;
  assert(dot(restoreError,restoreError)<0.002f*0.002f);
 }
 std::cout<<"Head bind calibration, inverted facing, stick pivot invariance, and undo PASS\n";
}

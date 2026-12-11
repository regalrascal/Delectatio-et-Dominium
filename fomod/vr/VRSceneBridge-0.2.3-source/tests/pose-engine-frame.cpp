#include "../src/PoseTilt/RotationSafety.h"
#include "../src/PoseTilt/CameraPolicy.h"
#include <cassert>
#include <iostream>
using namespace tilt;
int main(){
 // The engine must receive the raw room before evaluating input/roomscale;
 // rendering can use an arbitrarily tilted room without leaking that transform.
 for(int i=0;i<10000;++i){
  T base{axisAngle({0,0,1},i*0.001f),{27000+i*0.001f,-800,-1700},0.81f};
  const V hmdLocal{5.f+std::sin(i*0.1f),-3,170};
  const M q=axisAngle(unit(V{1,2,3}),i*0.011f);
  auto render=rotationSafety::stableAround(base,hmdLocal,q);
  // Preserve a real translation made by another owner, not our cached absolute position.
  const V foreign{0.005f,-0.003f,0.001f};render.pos=render.pos+foreign;
  const auto early=removeOwned(render,base,hmdLocal);
  const V trackedNow=hmdLocal+V{std::sin(i*0.03f),0.5f,0.2f};
  const auto error=point(early,trackedNow)-(point(base,trackedNow)+foreign);
  assert(dot(error,error)<0.002f*0.002f);
  assert(approxEqual(early.rot,base.rot));
 }
 // Slow drift never trips a per-frame jump check; the head-relative guard must catch it.
 rotationSafety::MotionWatch watch;bool relativeRejected=false;
 for(int i=0;i<=150;++i){assert(watch.Observe({0,0,float(i)}));if(cameraPolicy::Far(float(i),64))relativeRejected=true;}
 assert(relativeRejected);
 assert(cameraPolicy::Tracking(1,0,1));
 assert(!cameraPolicy::Tracking(0,1,0)); // observed mid-scene restore state
 std::cout<<"PASS: 10000 early-undo frames retain raw input coordinates and foreign translation; slow head-relative drift and restored tracking state rejected\n";
}

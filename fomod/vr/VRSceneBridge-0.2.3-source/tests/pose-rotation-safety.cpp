#include "../src/PoseTilt/RotationSafety.h"
#include <cassert>
#include <limits>
#include <iostream>
using namespace tilt;
int main(){
 using rotationSafety::MotionWatch;
 M bad;bad.e[0][0]=std::numeric_limits<float>::quiet_NaN();assert(!rotationSafety::rotation(bad));
 bad=M{};bad.e[1][1]=1e28f;assert(!rotationSafety::rotation(bad));
 bad=M{};bad.e[2][2]=-1;assert(!rotationSafety::rotation(bad));
 bad=M{};bad.e[0][1]=0.3f;assert(!rotationSafety::rotation(bad));
 T t;t.scale=0;assert(!rotationSafety::transform(t));
 MotionWatch watch;
 assert(watch.Observe({27000,-800,-1700}));assert(watch.Observe({27001,-801,-1699}));
 assert(!watch.Observe({27001,-801,7094}));
 // A rejected jump/NaN is never accepted as a new baseline.
 assert(watch.Observe({27002,-801,-1700}));
 assert(!watch.Observe({std::numeric_limits<float>::infinity(),0,0}));
 assert(watch.Observe({27003,-800,-1699}));
 watch.Reset();assert(watch.Observe({20000,-400,20}));
 // Stabilize only computed rotations, retain the 0.4.8 pivot behavior.
 T base{axisAngle({0,0,1},0.7f),{20,-30,11},2};const V pivot{2,4,80};
 for(int i=0;i<10000;++i){
  const M q=axisAngle(unit(V{1,2,3}),i*0.01f);
  auto written=rotationSafety::stableAround(base,pivot,q);
  assert(rotationSafety::transform(written));const auto error=point(base,pivot)-point(written,pivot);assert(dot(error,error)<0.001f*0.001f);
  auto current=written;const V external{0.001f,0.002f,0};current.pos=current.pos+external;
  const auto restored=removeOwned(current,base,pivot);
  assert(rotationSafety::transform(restored));const auto undoError=restored.pos-(base.pos+external);assert(dot(undoError,undoError)<0.001f*0.001f);
 }
 std::cout<<"PASS: nonfinite/huge/nonorthogonal/reflected input rejection, motion jump rejection without poisoning baseline, watch reset, 10000-frame pivot and foreign translation preservation\n";
}

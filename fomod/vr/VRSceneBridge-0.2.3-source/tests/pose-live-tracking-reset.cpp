#include "../src/PoseTilt/OwnedRotation.h"
#include <cassert>
#include <iostream>
using namespace tilt;
int main(){using ownedRotation::Result;ownedRotation::Write w;
 const V old{4,20,125};const T base{axisAngle({0,0,1},.3f),{-4,-20,0},.81f};
 T applied=rotationSafety::stableAround(base,old,axisAngle({1,0,0},.8f));applied.pos=applied.pos+V{5,-2,3};T out;
 assert(w.Arm(base,applied,old,{5,-2,3}));
 // Recorded first-failure XYZ and live tracking point, 11:04:47 in 0.4.20.
 T current=applied;current.pos={-2.3611255f,-7.0899005f,0};const V live{2.3536072f,7.078659f,127.26237f};
 assert(w.PlanPaired(current,live,out)==Result::ForeignTranslation);assert(w.Pending());
 ownedRotation::Removal mode;
 assert(w.PlanTracked(current,live,out,&mode)==Result::Ready);
 assert(approxEqual(out.pos,current.pos)&&approxEqual(out.rot,base.rot));w.Commit();
 // Reset may lag one callback behind the freshest tracking coordinates.
 assert(w.Arm(base,applied,old,{5,-2,3}));
 current.pos={-99,-87,3};V first{7,9,120};assert(w.PlanTracked(current,first,out)==Result::ForeignTranslation);
 current.pos={-first.x,-first.y,0};V second{22,-30,121};
 assert(w.PlanTracked(current,second,out,&mode)==Result::Ready&&w.Pending());
 assert(approxEqual(out.pos,current.pos)&&approxEqual(out.rot,base.rot));w.Commit();
 // Reject a foreign rotation or changed scale even with an exact live reset.
 assert(w.Arm(base,applied,old,{5,-2,3}));current=applied;current.pos={-live.x,-live.y,0};current.rot=axisAngle({0,1,0},.25f)*applied.rot;
 assert(w.PlanTracked(current,live,out)==Result::ForeignRotation&&w.Pending());
 current=applied;current.pos={-live.x,-live.y,0};current.scale=2;
 assert(w.PlanTracked(current,live,out)==Result::ForeignTranslation&&w.Pending());
 current=applied;current.pos={-live.x,-live.y,1};assert(w.PlanTracked(current,live,out)==Result::ForeignTranslation&&w.Pending());w.Discard();
 for(int i=0;i<10000;++i){
  const V fresh{float(i%61)-30,float(i%37)-18,100.f+float(i%35)};
  assert(w.Arm(base,applied,old,{5,-2,3}));current=applied;current.pos={-fresh.x,-fresh.y,0};
  assert(w.PlanTracked(current,fresh,out,&mode)==Result::Ready);
  assert(approxEqual(out.pos,current.pos)&&approxEqual(out.rot,base.rot));w.Commit();
 }
 std::cout<<"PASS recorded 0.4.20 failure replay, live/one-callback-lag resets, eye+rotation cleanup, 10000 moving tracking samples, foreign rotation/scale/nonzero-Z rejection\n";
}

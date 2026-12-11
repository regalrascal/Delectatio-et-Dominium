#include "../src/PoseTilt/ReturnRecovery.h"
#include "../src/PoseTilt/PositionStability.h"
#include "../src/PoseTilt/OwnedRotation.h"
#include <cassert>
#include <iostream>
using namespace tilt;
int main(){
 returnRecovery::State r;const T parent{};const V head{0,0,100},eye{0,7,102},hmd{80,0,100};
 assert(!r.Mode(true,0));assert(!r.Allowed(true,hmd,head,eye,parent,128));
 r.Mode(true,2);assert(r.Mode(true,0));assert(r.Allowed(true,hmd,head,eye,parent,128));
 assert(!r.Allowed(false,hmd,head,eye,parent,128));
 assert(!r.Allowed(true,V{200,0,100},head,eye,parent,128));
 assert(!r.Allowed(true,hmd,head,V{300,0,100},parent,128));
 positionStability::State normal;positionStability::Config config;
 bool gotRecovery=false;
 for(int i=0;i<180;++i){if(normal.Observe(hmd,head,.01f,config)==positionStability::Action::RequestRecovery)gotRecovery=true;}
 assert(gotRecovery&&normal.RecoveryUsed());
 normal.ManualRetry();assert(!normal.RecoveryUsed());config.limit=128;
 auto action=positionStability::Action::Wait;
 for(int i=0;i<60;++i){action=normal.Observe(hmd,head,.01f,config);}
 assert(action==positionStability::Action::Apply);
 eyeMath::Plan plan;assert(eyeMath::Correction(hmd,eye,parent,128,plan)==eyeMath::Result::Apply);
 T base;const V pivot{80,0,100};const auto q=axisAngle({1,0,0},3.14159265f);
 auto applied=rotationSafety::stableAround(base,pivot,q);applied.pos=applied.pos+plan.parentDelta;
 assert(approxEqual(point(applied,pivot),eye));
 ownedRotation::Write owned;assert(owned.Arm(base,applied,pivot,plan.parentDelta));T undone;
 assert(owned.PlanTracked(applied,pivot,undone)==ownedRotation::Result::Ready);
 assert(approxEqual(point(undone,pivot),hmd));
 r.Mode(true,2);assert(!r.Allowed(true,hmd,head,eye,parent,128));
 r.Mode(true,0);r.Mode(false,0);assert(!r.Allowed(true,hmd,head,eye,parent,128));
 r.ManualRetry(0);assert(r.Allowed(true,hmd,head,eye,parent,128));
 std::cout<<"Return recovery: 80-unit replay, manual retry budget, validated 128 limit, invalid/far targets, normal ownership/undo, mode/end isolation PASS\n";
}

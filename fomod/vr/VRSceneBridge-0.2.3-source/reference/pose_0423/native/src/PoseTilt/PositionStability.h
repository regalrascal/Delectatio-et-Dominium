#pragma once
#include "RotationSafety.h"
namespace positionStability {
enum class Phase { Settling, Running, Observing, Recovering, Held, Fault };
enum class Action { Wait, Apply, RequestRecovery, Hold, HardFault };
struct Config {float limit=64,grace=.4f,settle=.35f,recoveryStable=.5f,recoveryTimeout=3.f;};
struct Sample {float distance{},hmdStep{},headStep{},relativeStep{};};
class State {
 Phase phase=Phase::Settling;bool have=false,used=false,ack=false;
 tilt::V lastHmd{},lastHead{};float stable=0,bad=0,elapsed=0;
 Sample sample{};
public:
 Phase Current() const{return phase;}
 Sample Last() const{return sample;}
 bool RecoveryUsed() const{return used;}
 void Reset(){*this=State{};}
 void ManualRetry(){Reset();} // Explicit user action grants one fresh recovery attempt.
 void Transition(bool retry=false){
  if(phase==Phase::Held&&!retry)return;
  if(phase==Phase::Recovering){stable=0;have=false;return;}
  phase=Phase::Settling;stable=bad=elapsed=0;have=false;
 }
 void Alignment(){
  if(phase==Phase::Recovering){ack=true;stable=0;have=false;return;}
  Transition(true);
 }
 void RecoveryDispatched(bool ok){if(!ok)phase=Phase::Held;}
 Action Observe(tilt::V hmd,tilt::V head,float dt,const Config& c){
  if(!rotationSafety::finite(hmd)||!rotationSafety::finite(head)||!std::isfinite(dt)||dt<=0){phase=Phase::Fault;return Action::HardFault;}
  const auto length=[](tilt::V v){return std::sqrt(tilt::dot(v,v));};
  sample.distance=length(hmd-head);
  sample.hmdStep=have?length(hmd-lastHmd):0;
  sample.headStep=have?length(head-lastHead):0;
  sample.relativeStep=have?length((hmd-head)-(lastHmd-lastHead)):0;
  const bool had=have;lastHmd=hmd;lastHead=head;have=true;
  if(!std::isfinite(sample.distance)||sample.distance>256.f||sample.hmdStep>256.f||sample.headStep>256.f){phase=Phase::Fault;return Action::HardFault;}
  if(phase==Phase::Fault)return Action::HardFault;
  if(phase==Phase::Held)return Action::Hold;
  const bool stableMotion=had&&sample.hmdStep<=300.f*dt&&sample.headStep<=450.f*dt&&sample.relativeStep<=120.f*dt;
  if(phase==Phase::Recovering){
   elapsed+=dt;
   if(ack&&stableMotion&&sample.distance<=c.limit*.75f)stable+=dt;else stable=0;
   if(stable>=c.recoveryStable){phase=Phase::Running;bad=elapsed=0;return Action::Apply;}
   if(elapsed>=c.recoveryTimeout){phase=Phase::Held;return Action::Hold;}
   return Action::Wait;
  }
  const auto fail=[&](){
   stable=bad=elapsed=0;
   if(used){phase=Phase::Held;return Action::Hold;}
   used=true;ack=false;phase=Phase::Recovering;return Action::RequestRecovery;
  };
  if(phase==Phase::Settling){
   elapsed+=dt;
   if(stableMotion&&sample.distance<=c.limit)stable+=dt;else stable=0;
   if(stable>=c.settle){phase=Phase::Running;bad=elapsed=0;return Action::Apply;}
   if(elapsed>=std::max(1.5f,c.settle+.5f))return fail();
   return Action::Wait;
  }
  if(sample.distance>c.limit){
   phase=Phase::Observing;bad+=dt;
   if(bad>=c.grace)return fail();
   // Brief finite distance spikes retain tilt, never restart interpolation.
   return Action::Apply;
  }
  phase=Phase::Running;bad=0;return Action::Apply;
 }
};
}

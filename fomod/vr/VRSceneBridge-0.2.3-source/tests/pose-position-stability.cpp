#include "../src/PoseTilt/PositionStability.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace positionStability;
using tilt::V;
int main(){
 Config c;State s;
 auto obs=[&](float d){return s.Observe(V{0,d,0},V{},.02f,c);};
 for(int i=0;i<10;++i)assert(obs(12)==Action::Wait);
 for(int i=0;i<15;++i)obs(12);
 assert(s.Current()==Phase::Running);
 // Replay: a one-frame 64.17 reading must not stop/restart tilt.
 assert(obs(64.17f)==Action::Apply);assert(s.Current()==Phase::Observing);
 assert(obs(12)==Action::Apply);assert(s.Current()==Phase::Running);
 for(int i=0;i<18;++i)assert(obs(90)==Action::Apply);
 int requests=0;for(int i=0;i<6;++i)requests+=obs(90)==Action::RequestRecovery;
 assert(requests==1&&s.Current()==Phase::Recovering);
 // Merely receiving alignment is not completion; movement and distance must settle.
 s.RecoveryDispatched(true);s.Alignment();
 for(int i=0;i<8;++i)assert(obs(12)==Action::Wait);
 assert(obs(55)==Action::Wait); // outside recovery inner range resets stable timer
 for(int i=0;i<15;++i)assert(obs(12)==Action::Wait);
 for(int i=0;i<20;++i)obs(12);
 assert(s.Current()==Phase::Running);
 // Same session cannot emit a second automatic distance recovery.
 for(int i=0;i<30;++i)assert(obs(90)!=Action::RequestRecovery);
 assert(s.Current()==Phase::Held);s.Transition();assert(obs(12)==Action::Hold);
 s.Transition(true);for(int i=0;i<30;++i)obs(12);assert(s.Current()==Phase::Running);
 assert(s.RecoveryUsed());
 // No callback/ack: timeout, never automatic resume on distance alone.
 s.Reset();for(int i=0;i<90;++i)obs(90);
 assert(s.Current()==Phase::Recovering);
 for(int i=0;i<180;++i)obs(12);
 assert(s.Current()==Phase::Held);
 // A failed event dispatch holds immediately.
 s.Reset();for(int i=0;i<90;++i)obs(90);s.RecoveryDispatched(false);assert(obs(12)==Action::Hold);
 // Hard failures bypass grace; unbounded values are never accepted.
 s.Reset();assert(obs(300)==Action::HardFault);
 s.Reset();assert(s.Observe(V{std::numeric_limits<float>::quiet_NaN(),0,0},V{},.02f,c)==Action::HardFault);
 s.Reset();for(int i=0;i<30;++i)obs(12);
 assert(s.Observe(V{0,12,0},V{300,0,0},.02f,c)==Action::HardFault);
 // Head-only authored pose transition waits rather than immediately applying.
 s.Reset();for(int i=0;i<30;++i)obs(12);s.Alignment();
 for(int i=0;i<10;++i)assert(s.Observe(V{0,12,0},V{float(i)*2,0,0},.02f,c)==Action::Wait);
 // Long-run brief spikes retain a continuous render path without chatter/recovery.
 s.Reset();for(int i=0;i<30;++i)obs(12);
 for(int i=0;i<10000;++i)assert(obs(i%50==0?65.f:12.f)==Action::Apply);
 assert(!s.RecoveryUsed());
 // A user-configured long settle period must not lose to a shorter timeout.
 s.Reset();Config slow=c;slow.settle=2.f;
 for(int i=0;i<105;++i)assert(s.Observe(V{0,12,0},V{},.02f,slow)!=Action::RequestRecovery);
 assert(s.Current()==Phase::Running);
 std::cout<<"PASS settle/transition gating, transient 64.17 spike, sustained overflow, ack+stable recovery, timeout, one-shot budget, held/manual retry, nonfinite/large-motion faults, 10000-frame continuity\n";
}

#include "../src/PoseTilt/TrackingGate.h"
#include <cassert>
#include <iostream>
using namespace trackingGate;
int main(){State s;
 for(int i=0;i<20;++i)assert(s.Observe(false,.01f)==Decision::Wait);
 for(int i=0;i<24;++i)assert(s.Observe(true,.01f)==Decision::Wait);
 assert(s.Observe(true,.02f)==Decision::Ready);
 // A one-frame bad setting cannot trigger recovery.
 assert(s.Observe(false,.01f)==Decision::Wait);
 for(int i=0;i<24;++i)assert(s.Observe(true,.01f)==Decision::Wait);
 assert(s.Observe(true,.02f)==Decision::Ready);
 int requests=0;for(int i=0;i<10000;++i)requests+=s.Observe(false,.01f)==Decision::Recover;
 assert(requests==1);
 s.Reset();assert(s.Observe(false,.1f)==Decision::Wait);
 for(int i=0;i<3;++i)s.Observe(true,.1f);
 requests=0;for(int i=0;i<100;++i)requests+=s.Observe(false,.01f)==Decision::Recover;
 assert(requests==1);
 std::cout<<"PASS tracking gate: brief transition ignored, stable ready required, persistent loss requests once, reset/rearm\n";
}

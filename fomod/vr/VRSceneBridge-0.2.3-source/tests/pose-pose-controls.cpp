#include "../src/PoseTilt/PoseControls.h"
#include <cassert>
#include <iostream>
using namespace poseControls;
int main(){Toggle c;
 // Pending undo is deliberately absent from the input gate API.
 assert(c.Tick(false,true,true)==Change::None);
 assert(c.Tick(true,true,true)==Change::Off&&c.Suppressed());
 for(int i=0;i<1000;++i)assert(c.Tick(true,true,true)==Change::None&&c.Suppressed());
 assert(c.Tick(false,true,true)==Change::None);
 assert(c.Tick(true,true,true)==Change::On&&!c.Suppressed());
 c.Tick(false,true,true);assert(c.Tick(true,false,true)==Change::None&&!c.Suppressed());
 assert(c.Tick(true,true,true)==Change::None); // Focus return while held is not an edge.
 c.Tick(false,true,true);c.Tick(true,true,true);assert(c.Suppressed());
 c.Tick(false,true,false);assert(!c.Suppressed());
 c.Reset();assert(!c.Suppressed());
 std::cout<<"PASS OFF/ON edges independent of undo, held-key debounce, focus gating, scene-end/load reset\n";
}

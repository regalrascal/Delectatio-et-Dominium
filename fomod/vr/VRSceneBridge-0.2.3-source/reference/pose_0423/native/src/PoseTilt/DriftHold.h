#pragma once
#include <cmath>
namespace driftHold {
class State {
 bool holding=false;
public:
 bool Holding() const {return holding;}
 void Reset(){holding=false;}
 void Trip(){holding=true;}
 // Only post-VRIK samples may call Observe. A fault is sticky until an
 // explicit alignment, F7 ON, session end, or load boundary resets it.
 bool Observe(float distance,float /*dt*/,float limit){
  if(!std::isfinite(distance)||distance>limit)Trip();
  return !holding;
 }
};
}

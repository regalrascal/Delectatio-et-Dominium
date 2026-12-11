#pragma once
#include <cmath>
namespace trackingGate {
enum class Decision { Wait, Ready, Recover };
class State {
 float good=0,bad=0;bool requested=false;
public:
 void Reset(){good=bad=0;requested=false;}
 Decision Observe(bool ready,float dt){
  if(!std::isfinite(dt)||dt<0)return Decision::Wait;
  if(ready){bad=0;good+=dt;if(good>=0.25f){requested=false;return Decision::Ready;}return Decision::Wait;}
  good=0;bad+=dt;
  if(bad>=0.75f&&!requested){requested=true;return Decision::Recover;}
  return Decision::Wait;
 }
};
}

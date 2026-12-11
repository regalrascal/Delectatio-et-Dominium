#include "../src/MovementGate.h"
#include <cassert>
#include <vector>
struct Event {int kind;float x,y;};
int main(){
 // Independent observers retain QTE directions while native actions are gated.
 std::vector<Event> input{{3,0,1},{3,0,-1},{0,0,0}};
 const auto saved=input;int qteUp=0,qteDown=0,nativeJump=0,nativeMove=0,chained=0;
 auto dispatch=[&](bool block){
  for(const auto& e:input){
   if(e.kind==3){if(e.y>0)++qteUp;if(e.y<0)++qteDown;}
   if(bridge::engineCanProcess(block,[&]{++chained;return e.kind==3&&e.y>0;}))++nativeJump;
   if(bridge::engineCanProcess(block,[&]{++chained;return e.kind==3;}))++nativeMove;
  }
 };
 dispatch(true);
 assert(qteUp==1&&qteDown==1&&nativeJump==0&&nativeMove==0&&chained==0);
 for(unsigned i=0;i<input.size();++i)assert(input[i].kind==saved[i].kind&&input[i].x==saved[i].x&&input[i].y==saved[i].y);
 dispatch(false);assert(qteUp==2&&qteDown==2&&nativeJump==1&&nativeMove==2&&chained==6);
 // Paused/framework/unloaded states release gating; active unpaused scene blocks.
 assert(bridge::blockMovement(true,true,false,false,false));
 for(auto state:{0,1,2,3})assert(!bridge::blockMovement(state!=0,state!=1,state==2,state==3,false));
 assert(!bridge::blockMovement(true,true,false,false,true));
}

#include "../src/RuntimeSupport.h"
#include "../src/Policy.h"
#include "../src/MovementGate.h"
#include <cassert>
#include "../src/SettingLease.h"
#include "../src/HandPhysicsPolicy.h"
#include <limits>
struct MovementFixture {
 struct Vec {float x,y;};
 Vec moveInputVec,lookInputVec,prevMoveVec,prevLookVec;
 bool autoMove,running;
};
int main(){
 // Long restraints remain active by default; opt-in timeout has an exact boundary.
 assert(bridge::timeoutSeconds(0)==0);
 assert(bridge::timeoutSeconds(-1)==0);
 assert(bridge::timeoutSeconds(1)==5);
 assert(bridge::timeoutSeconds(180)==180);
 assert(bridge::timeoutSeconds(999999)==1800);
 assert(!bridge::timeoutExpired(0,86400.0));
 assert(!bridge::timeoutExpired(180,179.99));
 assert(bridge::timeoutExpired(180,180.0));
 assert(bridge::timeoutExpired(180,181.0));

 // Preserve group/part bits; disable even PLANCK's force-collide layer branch.
 constexpr std::uint32_t original=0x12348738;
 auto suppressed=bridge::suppressHandFilter(original);
 assert((suppressed&0x7f)==0 && (suppressed&0x4000));
 assert((suppressed&~bridge::handFilterMask)==(original&~bridge::handFilterMask));
 assert(bridge::restoreHandFilter(suppressed,original)==original);
 // HIGGS updates the group and re-enables its bit every frame: preserve new group.
 auto modified=(suppressed&0x0000ffff)|0xabcd0000;
 modified&=~0x4000;
 assert(bridge::restoreHandFilter(modified,original)==((original&0xffff)|0xabcd0000));
 assert(bridge::restoreHandFilter(0xabcd8739,original)==0xabcd8739);
 bool disabled=false;
 bridge::DisableLease owned;
 owned.acquire([&]{return disabled;},[&]{disabled=true;});assert(disabled);
 disabled=false;owned.enforce([&]{return disabled;},[&]{disabled=true;});assert(disabled);
 owned.release([&]{return disabled;},[&]{disabled=false;});assert(!disabled);
 disabled=true;owned.acquire([&]{return disabled;},[&]{assert(false);});
 owned.release([&]{return disabled;},[&]{assert(false);});assert(disabled);

 // Session gate stops on detach/load/suspension/framework handoff/pause.
 assert(bridge::blockMovement(true,true,false,false,false));
 assert(!bridge::blockMovement(false,true,false,false,false));
 assert(!bridge::blockMovement(true,false,false,false,false));
 assert(!bridge::blockMovement(true,true,true,false,false));
 assert(!bridge::blockMovement(true,true,false,true,false));
 assert(!bridge::blockMovement(true,true,false,false,true));
 MovementFixture data{{0.97f,-0.23f},{0.4f,-0.6f},{-0.12f,-0.99f},{0.2f,0.8f},true,true};
 bridge::clearMovement(data);
 assert(data.moveInputVec.x==0 && data.moveInputVec.y==0);
 assert(data.prevMoveVec.x==0 && data.prevMoveVec.y==0 && !data.autoMove);
 assert(data.lookInputVec.x==0.4f && data.lookInputVec.y==-0.6f);
 assert(data.prevLookVec.x==0.2f && data.prevLookVec.y==0.8f && data.running);
 // A later producer can write again: enforce at the consumer boundary too.
 data.moveInputVec={-1,1};data.autoMove=true;bridge::clearMovement(data);
 assert(data.moveInputVec.x==0 && data.moveInputVec.y==0 && !data.autoMove);
 // Release leaves the next real movement input untouched, without stale restoration.
 data.moveInputVec={0,1};
 if(bridge::blockMovement(false,true,false,false,false))bridge::clearMovement(data);
 assert(data.moveInputVec.y==1);

 assert(bridge::supportsRuntime(0x010400F1));
 assert(bridge::supportsRuntime(0x010400F0));
 assert(!bridge::supportsRuntime(0x010400E1));
 assert(!bridge::supportsRuntime(0x010400F2));
 assert(!bridge::supportsRuntime(0x01064920));
 using namespace bridge;
 Conditions good{true,false,false,true,true,false}; assert(replaceAttachment(good));
 for(int i=0;i<6;++i){auto c=good;switch(i){case 0:c.player=false;break;case 1:c.excluded=true;break;case 2:c.sexScene=true;break;case 3:c.enabled=false;break;case 4:c.apiReady=false;break;case 5:c.suspended=true;break;}assert(!replaceAttachment(c));}
 assert(acceptTarget(false,0x12345678));
 assert(acceptTarget(false,0x0E));
 assert(acceptTarget(true,0x0E));
 assert(!acceptTarget(true,0x3B));
 assert(!acceptTarget(true,0x12345678));
 assert(!animateTracking(false,false));
 assert(animateTracking(false,true));
 assert(animateTracking(true,false));
 assert(sexlabScript("sslActorAlias"));assert(sexlabScript("SexLabUtil"));assert(!sexlabScript("SkyrimNet_BakaIntegration"));
 assert(useControlFallback(true,false,false,false,false,false));
 assert(!useControlFallback(true,true,false,false,false,false));
 assert(!useControlFallback(true,false,false,false,true,false));
 assert(!useControlFallback(true,false,false,false,false,true));
 double value=1;int writes=0;auto read=[&]{return value;};auto write=[&](double x){value=x;++writes;};
 SettingLease lease;lease.capture(value);assert(lease.set(0,read,write));assert(value==0);
 lease.restore(read,write);assert(value==1&&writes==2&&!lease.owned);
 lease.capture(value);lease.set(0,read,write);value=0.5;int before=writes;
 lease.restore(read,write);assert(value==0.5&&writes==before);
 lease.capture(value);lease.set(0,read,write);value=0.7;before=writes;
 assert(!lease.set(0,read,write));assert(!lease.owned&&writes==before);
 lease.capture(std::numeric_limits<double>::quiet_NaN());assert(!lease.owned);
}


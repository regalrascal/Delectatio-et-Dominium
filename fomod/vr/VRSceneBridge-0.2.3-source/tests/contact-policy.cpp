#include "../src/HandPhysicsPolicy.h"
#include <cassert>
#include <cstdint>
#include "../src/HandContactTrace.h"
#include <thread>
#include <array>
#include <set>
int main(){
 // HIGGS comparison callbacks stop at the first non-Continue result. The early
 // bridge veto must defeat a later force-collide callback, without touching others.
 enum Result{Continue,Collide,Ignore};bool active=true;int laterCalls=0;
 auto chain=[&](std::uint32_t a,std::uint32_t b){
  if(bridge::ignoreHiggsPair(active,a,b))return Ignore;
  ++laterCalls;return Collide;
 };
 for(std::uint32_t other=0;other<64;++other){
  assert(chain(0x12340000|56,0xabcd0000|other)==Ignore);
  assert(chain(0xabcd0000|other,0x12340000|56)==Ignore);
 }
 assert(laterCalls==0);assert(chain(8,30)==Collide&&laterCalls==1);
 active=false;assert(chain(56,30)==Collide&&laterCalls==2);
 std::uint64_t bits=0x123456789abcdef0ULL;int writes=0;
 auto read=[&]{return bits;};auto write=[&](std::uint64_t v){bits=v;++writes;};
 bridge::CollisionMaskLease lease;
 lease.acquire(read,write);assert(bits==0&&lease.owned);
 bits=~std::uint64_t{};lease.enforce(read,write);assert(bits==0);
 lease.release(read,write);assert(bits==0x123456789abcdef0ULL&&!lease.owned);
 lease.acquire(read,write);bits=0x42;lease.release(read,write);assert(bits==0x42);
 bits=0;lease.acquire(read,write);lease.enforce(read,write);lease.release(read,write);assert(bits==0);
 // Reproduce PLANCK relearning layer zero: the old layer-56-only gate misses
 // it; the tracked identity veto stops the later force-collide decision.
 const std::uint32_t original=0x12348738;
 const auto key=bridge::trackedFilterKey(original),zeroKey=bridge::trackedFilterKey(56);
 const auto noCollision=bridge::suppressHandFilter(original);
 assert(!bridge::ignoreHiggsPair(true,noCollision,0xabcd001e));
 assert(bridge::vetoTrackedFilter(key,noCollision));
 assert(bridge::vetoTrackedFilter(key,noCollision&~0x4000));
 assert(bridge::vetoTrackedFilter(key,original));
 assert(!bridge::vetoTrackedFilter(0,noCollision));
 assert(!bridge::vetoTrackedFilter(key,noCollision^0x10000)); // another collision group
 assert(!bridge::vetoTrackedFilter(key,noCollision^0x80)); // another body part
 assert(!bridge::vetoTrackedFilter(key,(original&~0x7f)|30)); // unrelated layer
 assert(bridge::sameTrackedFilter(key,(original&~0x7f)|30)); // diagnostic only
 assert(zeroKey!=0&&bridge::vetoTrackedFilter(zeroKey,0)); // valid zero identity
 bool laterForcedCollision=false;
 if(!bridge::vetoTrackedFilter(key,noCollision))laterForcedCollision=true;
 assert(!laterForcedCollision);
 // Concurrent filter callbacks have a fixed diagnostic budget and do not write
 // through it or produce torn filter pairs. Draining does not grant more budget.
 bridge::ContactSamples<16> samples;
 std::array<std::thread,4> workers;
 for(unsigned w=0;w<workers.size();++w)workers[w]=std::thread([&,w]{for(unsigned i=0;i<1000;++i){auto v=w*1000+i;samples.Push(v,~v,w);}});
 for(auto& t:workers)t.join();
 std::set<std::uint32_t> values;
 samples.Drain([&](auto a,auto b,auto tag){assert(b==~a&&tag<4);assert(values.insert(a).second);});
 assert(values.size()==16);
 samples.Push(99999,0,0);unsigned extra=0;samples.Drain([&](auto,auto,auto){++extra;});assert(extra==0);
 samples.Reset();samples.Push(7,~7u,1);samples.Drain([&](auto a,auto b,auto tag){assert(a==7&&b==~7u&&tag==1);++extra;});assert(extra==1);
 // Per-body suppression still preserves group and part bits if HIGGS rewrites layer.
 for(unsigned group=0;group<1000;++group){
  const std::uint32_t original=(group<<16)|0x838;
  const auto suppressed=bridge::suppressHandFilter(original);
  assert((suppressed&0x7f)==0&&(suppressed&0x4000));
  assert(bridge::restoreHandFilter(suppressed,original)==original);
 }
}

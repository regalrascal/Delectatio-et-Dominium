#pragma once
#include <cstdint>
namespace bridge {
// Keep layer/bit suppression paired with the identity veto: PLANCK can relearn
// layer zero as its current HIGGS layer, so layer zero alone is insufficient.
constexpr std::uint32_t handFilterMask=0x407f;
constexpr std::uint32_t suppressHandFilter(std::uint32_t filter){return (filter & ~handFilterMask)|0x4000;}
constexpr std::uint32_t restoreHandFilter(std::uint32_t current,std::uint32_t before){
 // HIGGS recalculates bit14 each frame; only restore if our layer still exists.
 return (current & 0x7f)==0 ? (current & ~handFilterMask)|(before & handFilterMask) : current;
}
constexpr bool ignoreHiggsPair(bool active,std::uint32_t a,std::uint32_t b){
 return active&&((a&0x7f)==56||(b&0x7f)==56);
}
// Group/part identity is preserved across HIGGS layer and no-collision-bit rewrites.
// Valid bit distinguishes a real zero identity from an unused cache slot.
constexpr std::uint64_t trackedFilterKey(std::uint32_t filter){return (std::uint64_t{1}<<32)|(filter&~handFilterMask);}
constexpr bool sameTrackedFilter(std::uint64_t key,std::uint32_t filter){return key&&key==trackedFilterKey(filter);}
constexpr bool vetoTrackedFilter(std::uint64_t key,std::uint32_t filter){
 return ((filter&0x7f)==0||(filter&0x7f)==56)&&sameTrackedFilter(key,filter);
}
struct CollisionMaskLease {
 std::uint64_t before=0;bool owned=false;
 template<class Read,class Write> void acquire(Read read,Write write){before=read();owned=true;write(0);}
 template<class Read,class Write> void enforce(Read read,Write write){if(owned&&read()!=0)write(0);}
 template<class Read,class Write> void release(Read read,Write write){if(owned&&read()==0)write(before);owned=false;}
};
struct DisableLease {
 bool owned=false;
 template<class Read,class Disable> void acquire(Read read,Disable disable){owned=!read();if(owned)disable();}
 template<class Read,class Disable> void enforce(Read read,Disable disable){if(!read())disable();}
 template<class Read,class Enable> void release(Read read,Enable enable){if(owned&&read())enable();owned=false;}
};
}

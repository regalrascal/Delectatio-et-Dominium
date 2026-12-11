#pragma once
#include "TiltMath.h"
#include <array>
#include <cstdint>
namespace frameDiagnostic {
struct Sample {
 double time{};
 std::uint64_t frame{};
 tilt::T room{},hmd{};
 tilt::V left{},right{},headset{}; // Current local-chain positions in Room coordinates.
};
// Fixed numeric ring: no heap allocation or string work in the sampling path.
template<std::size_t Capacity=256> class History {
 std::array<Sample,Capacity> samples{};
 std::size_t count{},next{};
public:
 void Clear(){count=next=0;}
 void Push(Sample s){
  if(!std::isfinite(s.time))return;
  if(count&&s.time<samples[(next+Capacity-1)%Capacity].time)Clear();
  samples[next]=s;next=(next+1)%Capacity;count=std::min(count+1,Capacity);
 }
 const Sample* AtOrBefore(double time)const{
  for(std::size_t i=0;i<count;++i){const auto& s=samples[(next+Capacity-1-i)%Capacity];if(s.time<=time)return &s;}
  return nullptr;
 }
};
inline tilt::V ViewDisplacement(tilt::V roomDelta,tilt::M rawRoom,tilt::M correctedHmd){
 return tilt::transpose(correctedHmd)*(rawRoom*roomDelta);
}
inline const char* Axis(tilt::V v){
 const float x=std::abs(v.x),y=std::abs(v.y),z=std::abs(v.z);
 if(std::max({x,y,z})<.5f)return "small";
 if(x>=y&&x>=z)return v.x>=0?"+X":"-X";
 if(y>=z)return v.y>=0?"+Y":"-Y";
 return v.z>=0?"+Z":"-Z";
}
}

#pragma once
#include <array>
#include <atomic>
#include <cstdint>
namespace bridge {
// Bounded diagnostics only. Collision callbacks never allocate, log, or dereference scene objects.
template<unsigned Capacity=16> struct ContactSamples {
 struct Sample {std::atomic_uint32_t a{},b{},tag{};std::atomic_bool ready{false};};
 std::array<Sample,Capacity> samples{};
 std::atomic_uint next{};
 void Reset(){next=0;for(auto& s:samples)s.ready=false;}
 void Push(std::uint32_t a,std::uint32_t b,std::uint32_t tag){
  auto i=next.load(std::memory_order_relaxed);
  while(i<Capacity&&!next.compare_exchange_weak(i,i+1,std::memory_order_relaxed)){}
  if(i>=Capacity)return;
  auto& s=samples[i];s.a=a;s.b=b;s.tag=tag;s.ready.store(true,std::memory_order_release);
 }
 template<class Log> void Drain(Log log){
  for(auto& s:samples)if(s.ready.exchange(false,std::memory_order_acquire))log(s.a.load(),s.b.load(),s.tag.load());
 }
};
}

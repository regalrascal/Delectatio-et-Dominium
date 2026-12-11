#pragma once
#include "HiggsAPI.h"
#include "HandPhysicsPolicy.h"
#include "HandContactTrace.h"
#include <bit>
#include <array>
#include <atomic>
#include <chrono>
namespace bridge {
class HandPhysics {
 HiggsAPI* api=nullptr;
 std::atomic_bool requested=false;
 bool applied=false;
 CollisionMaskLease mask;
 std::atomic_uint64_t ignoredPairs=0,trackedVetoes=0,unmatchedLayer=0,impactCount=0,hitCount=0;
 std::array<std::atomic_uint64_t,6> filterKeys{};
 ContactSamples<> vetoSamples,missSamples,impactSamples;
 std::chrono::steady_clock::time_point nextDiagnostic{};
 using Refresh=void(*)(RE::bhkWorldObject*);
 Refresh refresh=nullptr;
 std::array<DisableLease,2> hands{},weapons{};
 struct Body {
  RE::NiPointer<RE::bhkRigidBody> wrapper;
  std::uint32_t before=0;
 };
 std::array<Body,6> bodies{};
 std::uint64_t updates=0;
 std::size_t lastBodyCount=0;
 void Write(Body& body,bool disable){
  if(!body.wrapper)return;
  auto* rigid=static_cast<RE::hkpRigidBody*>(body.wrapper->referencedObject.get());if(!rigid)return;
  auto& filter=rigid->collidable.broadPhaseHandle.collisionFilterInfo.filter;
  auto next=disable?suppressHandFilter(filter):restoreHandFilter(filter,body.before);
  if(next==filter)return;
  filter=next;
  // Official HIGGS/PLANCK VR helper. Refresh existing contact agents too.
  if(rigid->world)refresh(body.wrapper.get());
  ++updates;
 }
 void RestoreBodies(){for(auto& key:filterKeys)key=0;for(auto& body:bodies){Write(body,false);body={};}}
 void DrainSamples(){
  auto pair=[](const char* label,std::uint32_t a,std::uint32_t b,std::uint32_t slot){
   SKSE::log::info("Hand contact trace: {} slot={} filters={:08X}/{:08X} layers={}/{} groups={}/{}; filter comparison only, no colliding object pointers supplied by HIGGS API",label,slot,a,b,a&0x7f,b&0x7f,a>>16,b>>16);
  };
  vetoSamples.Drain([&](auto a,auto b,auto slot){pair("tracked-veto",a,b,slot);});
  missSamples.Drain([&](auto a,auto b,auto slot){pair("same-identity-other-layer (observed, not globally blocked)",a,b,slot);});
  impactSamples.Drain([](auto a,auto b,auto left){SKSE::log::warn("Hand contact trace: HIGGS impact while suppressed hand={} mass={} separating_velocity={}",left?"left":"right",std::bit_cast<float>(a),std::bit_cast<float>(b));});
 }
public:
 void Initialize(HiggsAPI* value){
  api=value;
  // Skyrim VR 1.4.15 only, guarded by plugin Query/Load. Official HIGGS offsets.cpp.
  refresh=reinterpret_cast<Refresh>(REL::Module::get().base()+0xDF88D0);
 }
 void Request(bool value){requested.store(value);}
 void Impact(bool left,float mass,float velocity){
  if(!requested.load())return;
  ++impactCount;impactSamples.Push(std::bit_cast<std::uint32_t>(mass),std::bit_cast<std::uint32_t>(velocity),left);
 }
 void Hit(std::uint32_t target,std::uint32_t source,std::uint32_t projectile){
  if(requested.load()&&hitCount.fetch_add(1)<8)SKSE::log::warn("Hand contact trace: player TESHitEvent while suppressed target={:08X} source={:08X} projectile={:08X}; source attribution is not proof of HIGGS contact",target,source,projectile);
 }
 HiggsAPI::Comparison Filter(std::uint32_t a,std::uint32_t b){
  if(!requested.load(std::memory_order_relaxed))return HiggsAPI::Comparison::Continue;
  for(unsigned slot=0;slot<filterKeys.size();++slot){
   const auto key=filterKeys[slot].load(std::memory_order_acquire);
   if(vetoTrackedFilter(key,a)||vetoTrackedFilter(key,b)){
    ++ignoredPairs;++trackedVetoes;vetoSamples.Push(a,b,slot);return HiggsAPI::Comparison::Ignore;
   }
   if(sameTrackedFilter(key,a)||sameTrackedFilter(key,b)){++unmatchedLayer;missSamples.Push(a,b,slot);}
  }
  if(ignoreHiggsPair(true,a,b)){++ignoredPairs;return HiggsAPI::Comparison::Ignore;}
  return HiggsAPI::Comparison::Continue;
 }
 // Only called by HIGGS immediately before physics, never by the timer/VM thread.
 void Step(){
  if(!api)return;
  const bool want=requested.load();
  if(!want){
   if(!applied)return;
   DrainSamples();
   mask.release([&]{return api->GetHiggsLayerBitfield();},[&](auto bits){api->SetHiggsLayerBitfield(bits);});
   RestoreBodies();
   for(int i=0;i<2;++i){
    hands[i].release([&]{return api->IsDisabled(i!=0);},[&]{api->EnableHand(i!=0);});
    weapons[i].release([&]{return api->IsWeaponCollisionDisabled(i!=0);},[&]{api->EnableWeaponCollision(i!=0);});
   }
   applied=false;
   SKSE::log::info("Hand physics restored; filter updates={} rejected_pairs={}",updates,ignoredPairs.load());return;
  }
  if(!applied){
   ignoredPairs=0;trackedVetoes=0;unmatchedLayer=0;impactCount=0;hitCount=0;vetoSamples.Reset();missSamples.Reset();impactSamples.Reset();nextDiagnostic={};
   mask.acquire([&]{return api->GetHiggsLayerBitfield();},[&](auto bits){api->SetHiggsLayerBitfield(bits);});
   for(int i=0;i<2;++i){
    hands[i].acquire([&]{return api->IsDisabled(i!=0);},[&]{api->DisableHand(i!=0);});
    weapons[i].acquire([&]{return api->IsWeaponCollisionDisabled(i!=0);},[&]{api->DisableWeaponCollision(i!=0);});
   }
   applied=true;updates=0;lastBodyCount=0;SKSE::log::info("Hand physics suppressed: HIGGS collision veto + layer mask zero + per-body no-collision; previous_mask={:016X}",mask.before);
  }
  mask.enforce([&]{return api->GetHiggsLayerBitfield();},[&](auto bits){api->SetHiggsLayerBitfield(bits);});
  for(int i=0;i<2;++i){
   hands[i].enforce([&]{return api->IsDisabled(i!=0);},[&]{api->DisableHand(i!=0);});
   weapons[i].enforce([&]{return api->IsWeaponCollisionDisabled(i!=0);},[&]{api->DisableWeaponCollision(i!=0);});
  }
  std::array<RE::NiObject*,6> current{api->GetHandRigidBody(false),api->GetHandRigidBody(true),
   api->GetWeaponRigidBody(false),api->GetWeaponRigidBody(true),api->GetGrabbedRigidBody(false),api->GetGrabbedRigidBody(true)};
  // Restore bodies which were dropped/replaced before suppressing the new set.
  for(auto& body:bodies){
   if(body.wrapper && std::find(current.begin(),current.end(),body.wrapper.get())==current.end()){
    filterKeys[static_cast<std::size_t>(&body-bodies.data())]=0;Write(body,false);body={};
   }
  }
  for(auto* object:current){
   if(!object)continue;
   auto* wrapper=static_cast<RE::bhkRigidBody*>(object); // HIGGS API contract
   auto found=std::find_if(bodies.begin(),bodies.end(),[&](auto& b){return b.wrapper.get()==wrapper;});
   if(found==bodies.end()){
    found=std::find_if(bodies.begin(),bodies.end(),[](auto& b){return !b.wrapper;});
    auto* rigid=static_cast<RE::hkpRigidBody*>(wrapper->referencedObject.get());if(found==bodies.end()||!rigid)continue;
    // Refuse unknown collision layers; don't mutate unrelated physics objects.
    auto filter=rigid->collidable.broadPhaseHandle.collisionFilterInfo.filter;
    if((filter & 0x7f)!=56)continue;
    found->wrapper.reset(wrapper);found->before=filter;
   }
   // Publish before changing the live filter/refreshing agents: those operations
   // can synchronously trigger comparison callbacks on layer 0.
   const auto slot=static_cast<std::size_t>(found-bodies.begin());
   auto* live=static_cast<RE::hkpRigidBody*>(wrapper->referencedObject.get());
   if(live){
    const auto info=live->collidable.broadPhaseHandle.collisionFilterInfo.filter;
    const auto key=trackedFilterKey(info);
    if(filterKeys[slot].exchange(key,std::memory_order_acq_rel)!=key){
     const char* role=object==current[0]?"right-hand":object==current[1]?"left-hand":object==current[2]?"right-weapon":object==current[3]?"left-weapon":object==current[4]?"right-held":"left-held";
     SKSE::log::info("Hand contact body: slot={} role={} wrapper={} rigid={} observed={:08X} suppressed={:08X} key={:016X}",slot,role,static_cast<void*>(wrapper),static_cast<void*>(live),info,suppressHandFilter(info),key);
    }
   }
   Write(*found,true);
  }
  const auto count=static_cast<std::size_t>(std::count_if(bodies.begin(),bodies.end(),[](auto& b){return static_cast<bool>(b.wrapper);}));
  DrainSamples();
  const auto now=std::chrono::steady_clock::now();
  if(now>=nextDiagnostic){
   nextDiagnostic=now+std::chrono::seconds(5);
   SKSE::log::info("Hand physics audit: mask={:016X} rejected_pairs={} bodies={} filter_writes={} left_disabled={} right_disabled={} tracked_vetoes={} identity_other_layer={} higgs_impacts={} player_hits={}",api->GetHiggsLayerBitfield(),ignoredPairs.load(),count,updates,api->IsDisabled(true),api->IsDisabled(false),trackedVetoes.load(),unmatchedLayer.load(),impactCount.load(),hitCount.load());
  }
  if(count!=lastBodyCount){SKSE::log::info("Hand physics tracked bodies={}",count);lastBodyCount=count;}
 }
};
}

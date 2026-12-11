#pragma once
#include <Windows.h>
#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <array>
#include <algorithm>
#include <atomic>
#include <memory>
#include <vector>
namespace bridge {
// Private instance tables only; no executable patches or process-wide shader hooks.
// Keep contexts and shader references alive until process exit so a concurrent
// renderer callback never observes a freed table during session teardown.
class FurnitureShaderProbe {
 struct Probe {
  std::array<std::uintptr_t,64> table{}; // RTTI locator followed by 0x3f slots
  RE::NiPointer<RE::BSShaderProperty> shader;
  RE::NiPointer<RE::NiNode> root; // Keep the shader's raw fade reference alive through in-flight callbacks.
  std::atomic_bool active{true};
  std::atomic_uint events{0},updates{0},passes{0},setups{0},setters{0};
  std::uintptr_t update=0,pass=0,setup=0,setter=0;
 };
 inline static auto& probes=*new std::vector<std::unique_ptr<Probe>>; // Intentional process-lifetime storage; no engine releases during DLL teardown.
 static Probe* Context(RE::BSShaderProperty* self){
  auto* table=*reinterpret_cast<std::uintptr_t**>(self);
  return reinterpret_cast<Probe*>(table-1);
 }
 static void Trace(Probe* p,const char* phase,float before,float after,unsigned call,void* result=nullptr){
  if(!p->active.load()||(before==after&&call>2))return;
  if(p->events.fetch_add(1)>=16)return;
  SKSE::log::info("ShaderProbe: phase={} call={} thread={} shader={} before={} after={} fadeNode={} result={}",phase,call,GetCurrentThreadId(),static_cast<void*>(p->shader.get()),before,after,static_cast<void*>(p->shader->fadeNode),result);
  void* frames[12]{};auto count=CaptureStackBackTrace(0,12,frames,nullptr);
  for(unsigned i=0;i<count;++i){
   HMODULE module=nullptr;char path[MAX_PATH]{};
   if(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCSTR>(frames[i]),&module))GetModuleFileNameA(module,path,MAX_PATH);
   SKSE::log::info("ShaderProbe: frame={} address={} module='{}' offset={:X}",i,frames[i],path,reinterpret_cast<std::uintptr_t>(frames[i])-reinterpret_cast<std::uintptr_t>(module));
  }
 }
 static void Update(RE::BSShaderProperty* self,float time){
  auto* p=Context(self);const auto before=self->alpha;
  reinterpret_cast<void(*)(RE::BSShaderProperty*,float)>(p->update)(self,time);
  Trace(p,"Update",before,self->alpha,++p->updates);
 }
 static bool Setup(RE::BSShaderProperty* self,RE::BSGeometry* geometry){
  auto* p=Context(self);const auto before=self->alpha;
  const auto result=reinterpret_cast<bool(*)(RE::BSShaderProperty*,RE::BSGeometry*)>(p->setup)(self,geometry);
  Trace(p,"SetupGeometry",before,self->alpha,++p->setups,geometry);return result;
 }
 static RE::BSShaderProperty::RenderPassArray* Pass(RE::BSShaderProperty* self,RE::BSGeometry* geometry,std::uint32_t mode,RE::BSShaderAccumulator* accumulator){
  auto* p=Context(self);
  // Run immediately before the chained renderer computes property alpha.
  // Touch only the retained copy root when this shader actually references it.
  if(p->active.load()&&p->root){
   if(auto* fade=p->root->AsFadeNode();fade&&self->fadeNode==fade)fade->GetRuntimeData().currentFade=1.0F;
  }
  const auto before=self->alpha;
  auto* result=reinterpret_cast<RE::BSShaderProperty::RenderPassArray*(*)(RE::BSShaderProperty*,RE::BSGeometry*,std::uint32_t,RE::BSShaderAccumulator*)>(p->pass)(self,geometry,mode,accumulator);
  Trace(p,"GetRenderPasses",before,self->alpha,++p->passes,result);return result;
 }
 static void Setter(RE::BSShaderProperty* self,float alpha){
  auto* p=Context(self);const auto before=self->alpha;
  reinterpret_cast<void(*)(RE::BSShaderProperty*,float)>(p->setter)(self,alpha);
  Trace(p,"SetMaterialAlpha",before,self->alpha,++p->setters);
 }
 static bool Executable(std::uintptr_t address){
  MEMORY_BASIC_INFORMATION info{};
  return VirtualQuery(reinterpret_cast<void*>(address),&info,sizeof(info))&&info.State==MEM_COMMIT&&!(info.Protect&(PAGE_GUARD|PAGE_NOACCESS))&&(info.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY));
 }
public:
 static void Install(RE::BSShaderProperty* shader,RE::NiNode* root){
  if(!shader)return;
  for(auto& p:probes)if(p->shader.get()==shader){p->active=true;return;}
  if(probes.size()>=64){SKSE::log::warn("ShaderProbe: process limit reached (64); restart game for more traces");return;}
  auto* old=*reinterpret_cast<std::uintptr_t**>(shader);
  MEMORY_BASIC_INFORMATION memory{};
  if(!VirtualQuery(old-1,&memory,sizeof(memory))||memory.State!=MEM_COMMIT||(memory.Protect&(PAGE_GUARD|PAGE_NOACCESS))||reinterpret_cast<std::uintptr_t>(old+0x3f)>reinterpret_cast<std::uintptr_t>(memory.BaseAddress)+memory.RegionSize){SKSE::log::warn("ShaderProbe: unreadable instance table; skipped");return;}
  for(auto slot:{0x26,0x27,0x2a,0x31})if(!Executable(old[slot])){SKSE::log::warn("ShaderProbe: invalid original callback; skipped");return;}
  auto p=std::make_unique<Probe>();p->shader.reset(shader);p->root.reset(root);
  std::copy_n(old-1,64,p->table.begin());
  p->update=old[0x26];p->setup=old[0x27];p->pass=old[0x2a];p->setter=old[0x31];
  p->table[0x27]=reinterpret_cast<std::uintptr_t>(&Update);
  p->table[0x28]=reinterpret_cast<std::uintptr_t>(&Setup);
  p->table[0x2b]=reinterpret_cast<std::uintptr_t>(&Pass);
  p->table[0x32]=reinterpret_cast<std::uintptr_t>(&Setter);
  auto* context=p.get();probes.push_back(std::move(p));
  InterlockedExchangePointer(reinterpret_cast<PVOID volatile*>(shader),context->table.data()+1);
  SKSE::log::info("ShaderProbe: installed private instance hooks shader={} fadeNode={} originalUpdate={:X} originalPass={:X}",static_cast<void*>(shader),static_cast<void*>(shader->fadeNode),context->update,context->pass);
 }
 static void Stop(RE::BSShaderProperty* shader){
  for(auto& p:probes)if(p->shader.get()==shader){p->active=false;SKSE::log::info("ShaderProbe: stopped shader={} updates={} passes={} setups={} setters={}",static_cast<void*>(shader),p->updates.load(),p->passes.load(),p->setups.load(),p->setters.load());}
 }
};
}

#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <Windows.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>
#include "Policy.h"
#include "MovementGate.h"
#include "HandPhysics.h"
#include "VisibilityFix.h"
#include "PoseTilt/PoseTilt.h"
#include "PoseTilt/BridgePoseHost.h"
#include "RuntimeSupport.h"
#include "SettingLease.h"
#include "vrikinterface001.h"

namespace {
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
namespace log=SKSE::log;
using Fn=RE::BSScript::IFunction;
using Var=RE::BSScript::Variable;
using Frame=RE::BSScript::StackFrame;
using VM=RE::BSScript::Internal::VirtualMachine;
using Dispatch=bool (*)(const Fn*,Var&,VM&,RE::VMStackID,Var&,const Frame&);
constexpr char ini[]="Data\\SKSE\\Plugins\\VRSceneBridge.ini";
vrikPluginApi::IVrikInterface001* vrik=nullptr;
std::atomic_bool ready=false, suspended=false, sexScene=false, taskPending=false, loaded=false;
struct Config {
 bool enabled=true, fallback=false, diagnostic=false, lockBody=true, animateBody=true;
 bool blockStick=true, disableHandPhysics=true, fixVisibility=true, rebuildFurniture=true;
 bool hmd=true, forceAnimation=true, restrictMarker=false;
 int timeout=0, emergencyKey=0x77; // F8
} cfg;
bridge::HandPhysics handPhysics;
bridge::VisibilityFix visibility;
bool handPhysicsReady=false,handFilterInstalled=false;
bridge::HiggsAPI::Comparison HandCollisionFilter(void*,std::uint32_t a,std::uint32_t b){return handPhysics.Filter(a,b);}
void AcquireHandCollisionFilter(const char* phase){
 if(handFilterInstalled||!cfg.disableHandPhysics)return;
 struct Message{void*(*get)(unsigned int)=nullptr;} msg;
 SKSE::GetMessagingInterface()->Dispatch(0xF9279A57,&msg,sizeof(Message*),"HIGGS");
 auto* api=msg.get?static_cast<bridge::HiggsAPI*>(msg.get(1)):nullptr;
 if(api&&api->GetBuildNumber()>=1060000){
  api->AddCollisionFilterComparisonCallback(HandCollisionFilter);handFilterInstalled=true;
  log::info("HIGGS collision veto installed phase={} (PostLoad precedes PLANCK PostPostLoad registration)",phase);
 }else log::warn("HIGGS collision veto unavailable phase={}; retry later",phase);
}
void HandPhysicsStep(void*){handPhysics.Step();}
void HandImpact(bool left,float mass,float velocity){handPhysics.Impact(left,mass,velocity);}
class HandHitSink final:public RE::BSTEventSink<RE::TESHitEvent>{
 RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* event,RE::BSTEventSource<RE::TESHitEvent>*) override{
  if(event&&event->cause&&event->cause->GetFormID()==0x14)handPhysics.Hit(event->target?event->target->GetFormID():0,event->source,event->projectile);
  return RE::BSEventNotifyControl::kContinue;
 }
} handHitSink;
std::atomic_bool movementBlocked=false;
std::atomic_uint64_t blockedInputCalls=0;
using InputSink=RE::BSTEventSink<RE::InputEvent*>;
using InputSource=RE::BSTEventSource<RE::InputEvent*>;
using InputDispatch=RE::BSEventNotifyControl (*)(InputSink*,RE::InputEvent* const*,InputSource*);
InputDispatch originalInput=nullptr;
using ActionCanProcess=bool(*)(RE::PlayerInputHandler*,RE::InputEvent*);
ActionCanProcess originalMoveCanProcess=nullptr,originalJumpCanProcess=nullptr;
std::atomic_uint64_t blockedJumps=0;
std::atomic_uint64_t nonzeroMovementClears=0;
bool inputHookInstalled=false;
RE::TESFaction* sexFaction=nullptr;
RE::TESFaction* ostimFaction=nullptr;
struct Hook { RE::BSTSmartPointer<Fn> function; std::array<std::uintptr_t,24> table{}; Dispatch original{}; } hook;
struct Request { RE::ObjectRefHandle marker; bool release{}; std::uint64_t epoch{}; };
std::mutex requestsMutex;
std::deque<Request> requests;
std::atomic_uint64_t epoch=0;
struct Setting : bridge::SettingLease {
 const char* name;
 Setting(const char* n):name(n){}
};
std::array<Setting,14> settings{{{"enableInteractiveHands"},{"enableLeftArm"},{"enableRightArm"},
 {"enableBody"},{"enablePosture"},{"lockPositionX"},{"lockPositionY"},{"lockPositionZ"},
 {"lockPosition"},{"lockRotationAngle"},{"lockRotation"},{"lockHmdToBody"},{"enableHead"},{"lockHeightToBody"}}};
bool active=false, fallbackMode=false, fallbackBlocked=false, animationActive=false;
RE::ObjectRefHandle anchor;
RE::NiPoint3 offset{}, lastAnchorPos{};
float yawOffset=0, lastAnchorYaw=0;
Clock::time_point start;
bool initialSneaking=false;
unsigned heightOverrides=0;
void Set(std::size_t i,double value){
 auto& s=settings[i];bool had=s.owned;
 bool wrote=s.set(value,[&]{return vrik->getSettingDouble(s.name);},[&](double v){vrik->setSettingDouble(s.name,v);});
 if(had&&!wrote)log::info("Yield setting {} to another owner",s.name);
}
bool PoseFrameworkBusy(){auto* p=RE::PlayerCharacter::GetSingleton();return p&&((sexFaction&&p->IsInFaction(sexFaction))||(ostimFaction&&p->IsInFaction(ostimFaction)));}
void KeepHeadEnabled(){
 // Pose tilt uses the tested P+ animated head basis; otherwise keep legacy head=1.
 const double head=cfg.hmd&&BridgePoseTilt::WantsAnimationHead()?0.0:1.0;
 if(settings[12].owned){vrik->setSettingDouble(settings[12].name,head);settings[12].written=head;}
 auto& height=settings[13];
 if(height.owned){
  if(vrik->getSettingDouble(height.name)!=1.0){
   if(heightOverrides++<8)log::info("Scene height lock: override lockHeightToBody -> 1");
   vrik->setSettingDouble(height.name,1.0);
  }
  height.written=1.0;
 }
}
void PreVrikSceneSettings(){if(active&&loaded&&!suspended&&vrik)KeepHeadEnabled();}
void End(const char* reason){
 BridgePoseHost::session=false;BridgePoseHost::blocked=true;
 BridgePoseTilt::OnSessionEnd();
 movementBlocked=false;
 handPhysics.Request(false);
 visibility.Reset();
 if(!active)return;
 log::info("Movement gate released; processing passes={} nonzero clears={} jump_handler_rejections={}",blockedInputCalls.exchange(0),nonzeroMovementClears.exchange(0),blockedJumps.exchange(0));
 // Restore the custom sneak policy if its state changed while we held the lock.
 if(auto* p=RE::PlayerCharacter::GetSingleton();p&&p->IsSneaking()!=initialSneaking)
  settings[13].before=p->IsSneaking()?0.0:1.0;
 // Release enable flags before restoring positions to avoid moving a locked body.
 for(int index: {8,10,11,12,13,0,1,2,3,4,5,6,7,9}) {
  auto& s=settings[index];
  s.restore([&]{return vrik->getSettingDouble(s.name);},[&](double v){vrik->setSettingDouble(s.name,v);});
 }
 active=false;anchor={};fallbackMode=false;animationActive=false;log::info("End: {}",reason);
}
bool InScene(RE::PlayerCharacter* p){return (sexFaction && p->IsInFaction(sexFaction)) || (ostimFaction && p->IsInFaction(ostimFaction));}
bool Excluded(RE::PlayerCharacter* p){
 return !p || p->IsDead() || !p->Is3DLoaded() || p->IsOnMount() || static_cast<int>(p->GetSitSleepState())!=0;
}
void ClearMovement(RE::PlayerControlsData* data,const char* stage);
void Begin(RE::PlayerCharacter* p,RE::TESObjectREFR* marker){
 End("replace session");
 for(auto& s:settings){s.capture(vrik->getSettingDouble(s.name));}
 active=true;fallbackMode=!marker;start=Clock::now();
 BridgePoseHost::blocked=false;BridgePoseTilt::OnAlignment();
 initialSneaking=p->IsSneaking();heightOverrides=0;
 KeepHeadEnabled();
 handPhysics.Request(cfg.disableHandPhysics && handPhysicsReady);
 if(cfg.disableHandPhysics && !handPhysicsReady)log::warn("Hand physics suppression unavailable: HIGGS API was not acquired");
 movementBlocked=marker && cfg.blockStick && inputHookInstalled;
 log::info("Movement gate active={}",movementBlocked.load());
 if(movementBlocked){
  auto* controls=RE::PlayerControls::GetSingleton();
  if(controls)ClearMovement(&controls->data,"attach");
 }
 // Animation ownership is independent from attachment replacement.
 // Tick enables it only with both controls disabled, or explicit user override.
 if(marker){
  anchor=marker->CreateRefHandle();lastAnchorPos=marker->GetPosition();lastAnchorYaw=marker->GetAngleZ();
  // Preserve authored actor-to-marker offset; the marker is often lower than the actor root.
  auto d=p->GetPosition()-lastAnchorPos;auto c=std::cos(lastAnchorYaw),s=std::sin(lastAnchorYaw);
  offset={c*d.x+s*d.y,-s*d.x+c*d.y,d.z};yawOffset=p->GetAngleZ()-lastAnchorYaw;
  if(cfg.lockBody){
   Set(5,p->GetPositionX());Set(6,p->GetPositionY());Set(7,p->GetPositionZ());Set(8,2);
   Set(9,p->GetAngleZ()*180.0/3.141592653589793);Set(10,1);
  }
 }
 log::info("Begin {} marker={:08X}",fallbackMode?"control fallback":"vehicle replacement",marker?marker->GetFormID():0);
}
void Tick(){
 taskPending=false;
 if(!loaded || !vrik)return;
 auto* p=RE::PlayerCharacter::GetSingleton();if(!p)return;
 auto* ui=RE::UI::GetSingleton();
 bool scene=InScene(p);sexScene=scene;
 // The desktop hotkey is intentionally independent of disabled in-game controls.
 static bool keyWasDown=false;bool key=(GetAsyncKeyState(cfg.emergencyKey)&0x8000)!=0;
 if(key&&!keyWasDown){suspended=!suspended.load();End("emergency toggle");log::warn("Suspended={}",suspended.load());}
 keyWasDown=key;
 std::deque<Request> work;{std::lock_guard lock(requestsMutex);work.swap(requests);}
 bool excluded=Excluded(p);
 for(auto& request:work){
  if(request.epoch!=epoch)continue;
  if(request.release){End("SetVehicle release/pass-through");continue;}
  if(excluded||scene||suspended||!cfg.enabled)continue;
  auto marker=request.marker.get();if(marker)Begin(p,marker.get());
 }
 if(scene||excluded||suspended||!cfg.enabled){End(scene?"SexLab/OStim owns actor":"excluded/suspended");return;}
 if(active)KeepHeadEnabled();
 if(ui && ui->GameIsPaused())return;
 auto* cm=RE::ControlMap::GetSingleton();
 bool controls=cm && !cm->IsMovementControlsEnabled() && !cm->IsFightingControlsEnabled();
 if(!controls)fallbackBlocked=false;
 if(!active && !fallbackBlocked && bridge::useControlFallback(cfg.fallback,!controls,!controls,excluded,scene,suspended) && !cfg.diagnostic)Begin(p,nullptr);
 if(!active)return;
 if(cfg.fixVisibility){auto target=anchor.get();visibility.Tick(p,target.get(),cfg.rebuildFurniture);}
 bool animate=bridge::animateTracking(cfg.forceAnimation,controls);
 if(animate){
  if(!animationActive){
   for(int index:{0,1,2,3,4,11})settings[index].capture(vrik->getSettingDouble(settings[index].name));
  }
  Set(0,0);Set(1,0);Set(2,0);
  if(cfg.animateBody){Set(3,0);Set(4,0);}
  if(cfg.hmd){Set(11,1);}
 }else if(animationActive){
  for(int index:{0,1,2,3,4,11}){
   auto& setting=settings[index];
   setting.restore([&]{return vrik->getSettingDouble(setting.name);},[&](double v){vrik->setSettingDouble(setting.name,v);});
  }
 }
 if(animate!=animationActive)log::info("Animation tracking override={} controlsDisabled={}",animate,controls);
 animationActive=animate;
 BridgePoseHost::session=active&&animate&&cfg.hmd;
 if(BridgePoseHost::recoveryRequested.exchange(false)&&BridgePoseHost::Session()){
  // Reassert only this bridge's owned VRIK anchor/settings. No actor teleport,
  // native vehicle attachment, gesture profile changes or SexLab events.
  KeepHeadEnabled();
  if(settings[11].owned){vrik->setSettingDouble("lockHmdToBody",1);settings[11].written=1;}
  if(cfg.lockBody){
   for(int i:{5,6,7,8,9,10})if(settings[i].owned)vrik->setSettingDouble(settings[i].name,settings[i].written);
  }
  BridgePoseTilt::OnAlignment();log::info("BridgePose: owner-scoped VRIK settings reasserted; no physical coordinate writes");
 }
 if(bridge::timeoutExpired(cfg.timeout,std::chrono::duration<double>(Clock::now()-start).count())){End("timeout");fallbackBlocked=true;return;}
 if(fallbackMode){if(!controls)End("controls restored");return;}
 auto marker=anchor.get();
 if(!marker || marker->IsDeleted() || marker->GetParentCell()!=p->GetParentCell()){End("anchor lost/cell changed");return;}
 // Static paired scenes only. Moving vehicles need a separate physical root implementation.
 auto pos=marker->GetPosition();float yaw=marker->GetAngleZ();
 if((pos-lastAnchorPos).Length()>15.0f || std::abs(yaw-lastAnchorYaw)>0.05f){End("target moved: visual settings restored; native attachment remains suppressed until a new call");fallbackBlocked=true;return;}
 // Actor moves a long distance: respect teleport/recovery instead of dragging the visual body back.
 auto c=std::cos(yaw),s=std::sin(yaw);RE::NiPoint3 world{pos.x+c*offset.x-s*offset.y,pos.y+s*offset.x+c*offset.y,pos.z+offset.z};
 if((p->GetPosition()-world).Length()>150.0f){End("player moved away");return;}
 if(cfg.lockBody){Set(5,world.x);Set(6,world.y);Set(7,world.z);Set(9,(yaw+yawOffset)*180.0/3.141592653589793);}
}
bool Queue(RE::TESObjectREFR* marker,bool release){
 Request r{marker?marker->CreateRefHandle():RE::ObjectRefHandle{},release,epoch.load()};
 std::lock_guard lock(requestsMutex);
 if(requests.size()>=64){if(!release)return false;requests.clear();}
 requests.push_back(r);return true;
}
bool FrameworkCaller(const Frame& frame){
 const Frame* f=&frame;
 for(int depth=0;f && depth<32;++depth,f=f->previousFrame){
  if(f->owningFunction && bridge::sexlabScript(f->owningFunction->GetObjectTypeName().c_str()))return true;
 }
 return false;
}
bool DispatchVehicle(const Fn* self,Var& base,VM& vm,RE::VMStackID stack,Var& result,const Frame& frame){
 auto* ref=base.Unpack<RE::TESObjectREFR*>();
 if(!ref || ref->GetFormID()!=0x14)return hook.original(self,base,vm,stack,result,frame);
 auto* target=frame.GetStackFrameVariable(0,frame.GetPageForFrame()).Unpack<RE::TESObjectREFR*>();
 bool framework=FrameworkCaller(frame);
 if(framework)BridgePoseHost::blocked=true;
 if(!target){Queue(nullptr,true);return hook.original(self,base,vm,stack,result,frame);}
 auto* player=RE::PlayerCharacter::GetSingleton();
 auto* b=target->GetBaseObject();
 bool excluded=Excluded(player);
 bridge::Conditions cond{true,excluded,framework||sexScene.load(),cfg.enabled,ready.load() && loaded.load(),suspended.load()};
 bool markerAccepted=bridge::acceptTarget(cfg.restrictMarker,b?b->GetFormID():0);
 bool replace=bridge::replaceAttachment(cond) && markerAccepted;
 log::info("Target policy: restricted={} accepted={}",cfg.restrictMarker,markerAccepted);
 bool queued=replace && !cfg.diagnostic && Queue(target,false);
 log::info("SetVehicle player target={:08X} base={:08X} excluded={} framework={} ready={} loaded={} suspended={} enabled={} replace={} diagnostic={}",target->GetFormID(),b?b->GetFormID():0,excluded,cond.sexScene,ready.load(),loaded.load(),suspended.load(),cfg.enabled,queued,cfg.diagnostic);
 if(queued){result.SetNone();return true;}
 Queue(nullptr,true);
 return hook.original(self,base,vm,stack,result,frame);
}
// Verified against the running VR executable, not the SDK's flat vfunc labels.
// VR dispatch: type7->slot2, type6->slot3, type3->slot4, type0->slot6.
// All receive PlayerControlsData* in R8, pointing to PlayerControls + 0x24.
bool ShouldBlockMovement(){
 auto* ui=RE::UI::GetSingleton();
 return bridge::blockMovement(movementBlocked.load(),loaded.load(),suspended.load(),sexScene.load(),ui && ui->GameIsPaused());
}
void ClearMovement(RE::PlayerControlsData* data,const char* stage){
 if(!data)return;
 bool moving=data->moveInputVec.x!=0 || data->moveInputVec.y!=0 || data->prevMoveVec.x!=0 || data->prevMoveVec.y!=0 || data->autoMove;
 if(moving && nonzeroMovementClears.fetch_add(1)<8)
  log::info("Movement zeroed stage={} input=({:.4f},{:.4f}) previous=({:.4f},{:.4f}) auto={}",stage,data->moveInputVec.x,data->moveInputVec.y,data->prevMoveVec.x,data->prevMoveVec.y,data->autoMove);
 bridge::clearMovement(*data);
}
bool MoveCanProcess(RE::PlayerInputHandler* self,RE::InputEvent* event){
 const bool block=ShouldBlockMovement();
 if(block){
  if(auto* controls=RE::PlayerControls::GetSingleton())ClearMovement(&controls->data,"movement-handler-gate");
  if(blockedInputCalls.fetch_add(1)==0)log::info("Movement engine action blocked; raw event preserved");
 }
 return bridge::engineCanProcess(block,[&]{return originalMoveCanProcess(self,event);});
}
bool JumpCanProcess(RE::PlayerInputHandler* self,RE::InputEvent* event){
 const bool block=ShouldBlockMovement();
 if(block&&blockedJumps.fetch_add(1)<8)log::info("Jump engine action blocked; raw QTE event preserved type={}",event?static_cast<int>(event->GetEventType()):-1);
 return bridge::engineCanProcess(block,[&]{return originalJumpCanProcess(self,event);});
}
RE::BSEventNotifyControl DispatchInput(InputSink* self,RE::InputEvent* const* events,InputSource* source){
 auto* controls=static_cast<RE::PlayerControls*>(self);
 if(ShouldBlockMovement())ClearMovement(&controls->data,"before-dispatch");
 auto result=originalInput(self,events,source);
 if(ShouldBlockMovement()){
  blockedInputCalls.fetch_add(1);
  ClearMovement(&controls->data,"after-dispatch");
 }
 return result;
}
bool Executable(std::uintptr_t address){
 MEMORY_BASIC_INFORMATION info{};
 return VirtualQuery(reinterpret_cast<void*>(address),&info,sizeof(info)) && info.State==MEM_COMMIT &&
  !(info.Protect & PAGE_GUARD) && (info.Protect & (PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY));
}
void InstallInputHook(){
 if(inputHookInstalled || !cfg.blockStick)return;
 static_assert(offsetof(RE::PlayerControls,data)==0x24);
 static_assert(offsetof(RE::PlayerControlsData,prevMoveVec)==0x10);
 static_assert(offsetof(RE::PlayerControlsData,autoMove)==0x24);
 // Only handler-local vtable hooks: no signature-sensitive inline/callsite patch.
 // CanProcess slot 1 is shared by Skyrim VR input handlers. Keep the source
 // event list unchanged so QTE/menu/plugin event sinks still see every input.
 REL::Relocation<std::uintptr_t> movementTable{RE::VTABLE_MovementHandler[0]};
 REL::Relocation<std::uintptr_t> jumpTable{RE::VTABLE_JumpHandler[0]};
 REL::Relocation<std::uintptr_t> controlsTable{RE::VTABLE_PlayerControls[0]};
 struct Patch {std::uintptr_t address,oldValue,newValue;};
 std::array<Patch,3> patches{{
  {movementTable.address()+8,0,reinterpret_cast<std::uintptr_t>(&MoveCanProcess)},
  {jumpTable.address()+8,0,reinterpret_cast<std::uintptr_t>(&JumpCanProcess)},
  {controlsTable.address()+8,0,reinterpret_cast<std::uintptr_t>(&DispatchInput)}
 }};
 for(auto& patch:patches){
  patch.oldValue=*reinterpret_cast<std::uintptr_t*>(patch.address);
  if(!Executable(patch.oldValue)){log::error("Movement/jump gates not installed: invalid original callback address={:X}",patch.oldValue);return;}
 }
 originalMoveCanProcess=reinterpret_cast<ActionCanProcess>(patches[0].oldValue);
 originalJumpCanProcess=reinterpret_cast<ActionCanProcess>(patches[1].oldValue);
 originalInput=reinterpret_cast<InputDispatch>(patches[2].oldValue);
 std::size_t installed=0;
 for(auto& patch:patches){
  if(!REL::safe_write(patch.address,&patch.newValue,8,&patch.oldValue,8)){
   for(std::size_t i=0;i<installed;++i){auto& restore=patches[i];REL::safe_write(restore.address,&restore.oldValue,8,&restore.newValue,8);}
   log::error("Movement/jump gates not installed: callback changed during installation");return;
  }
  ++installed;
 }
 inputHookInstalled=true;
 log::info("Movement/jump gates installed: MovementHandler+JumpHandler CanProcess and input cache cleanup; raw QTE events retained; existing callbacks chained when inactive");
}
void Install(){
 if(hook.function)return;
 auto* vm=VM::GetSingleton();RE::BSTSmartPointer<RE::BSScript::ObjectTypeInfo> type;
 if(!vm || !vm->GetScriptObjectType("Actor",type) || !type || !type->IsLinkedValid()){log::error("Actor type unavailable; hook not installed");return;}
 // SetVehicle belongs to Actor; ObjectReference is only its parameter type.
 log::info("Searching Actor.SetVehicle: {} member functions",type->GetNumMemberFuncs());
 auto* members=type->GetMemberFuncIter();
 for(std::uint32_t i=0;i<type->GetNumMemberFuncs();++i){
  auto fn=members[i].func;
  if(!fn || fn->GetName()!="SetVehicle")continue;
  if(!fn->GetIsNative()||fn->GetIsStatic()||fn->GetParamCount()!=1){log::error("Unexpected SetVehicle signature; refusing hook");return;}
  RE::BSFixedString paramName;RE::BSScript::TypeInfo paramType;
  fn->GetParam(0,paramName,paramType);
  if(!paramType.IsObject() || fn->GetReturnType().GetRawType()!=RE::BSScript::TypeInfo::RawType::kNone){log::error("Unexpected SetVehicle parameter/return type; refusing hook");return;}
  auto** location=reinterpret_cast<std::uintptr_t**>(fn.get());auto* old=*location;
  MEMORY_BASIC_INFORMATION info{};
  VirtualQuery(reinterpret_cast<void*>(old[0x16]),&info,sizeof(info));
  if(info.AllocationBase!=GetModuleHandleW(nullptr)){log::error("SetVehicle dispatch already replaced by another DLL; refusing hook");return;}
  // One native-function instance only; never modify the shared native-function vtable.
  // Preserve MSVC RTTI at vtable[-1] as well as all 23 virtual methods.
  hook.function=fn;hook.original=reinterpret_cast<Dispatch>(old[0x16]);
  std::copy(old-1,old+23,hook.table.begin());hook.table[1+0x16]=reinterpret_cast<std::uintptr_t>(&DispatchVehicle);
  InterlockedExchangePointer(reinterpret_cast<void* volatile*>(location),hook.table.data()+1);
  log::info("Installed Actor.SetVehicle Papyrus dispatch hook (instance vtable)");return;
 }
 log::error("Actor.SetVehicle native function not found among {} members; no hook installed",type->GetNumMemberFuncs());
}
void LoadConfig(){
 auto flag=[](const char* n,bool d){return GetPrivateProfileIntA("General",n,d,ini)!=0;};
 cfg.enabled=flag("Enabled",true);cfg.fallback=flag("ControlFallback",false);cfg.diagnostic=flag("DiagnosticOnly",false);
 cfg.lockBody=flag("LockBody",true);cfg.animateBody=flag("AnimateBody",true);cfg.hmd=flag("LockHmdToBody",true);
 cfg.timeout=bridge::timeoutSeconds(static_cast<int>(GetPrivateProfileIntA("General","MaxSeconds",0,ini)));
 log::info("Session timeout seconds={} (0=unlimited)",cfg.timeout);
 cfg.emergencyKey=GetPrivateProfileIntA("General","EmergencyVirtualKey",0x77,ini);
 cfg.blockStick=flag("BlockStickMovement",true);
 cfg.disableHandPhysics=flag("DisableHandPhysics",true);
 cfg.fixVisibility=flag("FixAnimObjectVisibility",true);
 cfg.rebuildFurniture=flag("RebuildMissingFurnitureVisual",true);
 cfg.forceAnimation=flag("ForceAnimationTracking",true);
 cfg.restrictMarker=flag("RestrictMarkerToXMarker",false);
 log::info("Static attachment mode; ScriptPrefixes is ignored; ForceAnimationTracking={}",cfg.forceAnimation);
}
void Message(SKSE::MessagingInterface::Message* m){
 if(m->type==SKSE::MessagingInterface::kPostLoad){
  AcquireHandCollisionFilter("PostLoad");
 }else if(m->type==SKSE::MessagingInterface::kPostPostLoad){
  AcquireHandCollisionFilter("PostPostLoad fallback");
  struct ApiMessage{void* (*get)(unsigned int)=nullptr;} msg;
  SKSE::GetMessagingInterface()->Dispatch(0xF2AFAEE6,&msg,sizeof(ApiMessage*),"VRIK");
  if(msg.get)vrik=static_cast<vrikPluginApi::IVrikInterface001*>(msg.get(1));
  BridgePoseHost::api=vrik;BridgePoseHost::frameworkBusy=PoseFrameworkBusy;
  ready=vrik!=nullptr;log::info("VRIK API available={}",ready.load());
  {
   ApiMessage higgsMessage;
   SKSE::GetMessagingInterface()->Dispatch(0xF9279A57,&higgsMessage,sizeof(ApiMessage*),"HIGGS");
   auto* api=higgsMessage.get?static_cast<bridge::HiggsAPI*>(higgsMessage.get(1)):nullptr;
   if(api && api->GetBuildNumber()>=1060000 && Executable(REL::Module::get().base()+0xDF88D0)){
    api->AddPreVrikPreHiggsCallback(PreVrikSceneSettings);
    log::info("Pre-VRIK scene height lock callback installed");
    if(cfg.disableHandPhysics){handPhysics.Initialize(api);api->AddPrePhysicsStepCallback(HandPhysicsStep);api->AddCollisionCallback(HandImpact);handPhysicsReady=true;}
    log::info("HIGGS hand physics bridge ready; build={}",api->GetBuildNumber());
   }else log::warn("HIGGS hand physics bridge unavailable (missing/old API or invalid VR helper)");
  }
  if(vrik)BridgePoseTilt::Acquire();
 }else if(m->type==SKSE::MessagingInterface::kDataLoaded){
  auto* data=RE::TESDataHandler::GetSingleton();
  sexFaction=data->LookupForm<RE::TESFaction>(0xE50F,"SexLab.esm");ostimFaction=data->LookupForm<RE::TESFaction>(0xECA,"OStim.esp");
  RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESHitEvent>(&handHitSink);
  InstallInputHook();
  Install();
  std::thread([]{for(;;){std::this_thread::sleep_for(33ms);if(!taskPending.exchange(true))SKSE::GetTaskInterface()->AddTask(Tick);}}).detach();
 }else if(m->type==SKSE::MessagingInterface::kPreLoadGame){
  loaded=false;++epoch;End("load game");BridgePoseTilt::OnLoadBoundary(false);sexScene=false;
 }else if(m->type==SKSE::MessagingInterface::kPostLoadGame||m->type==SKSE::MessagingInterface::kNewGame){
  ++epoch;End("new/load complete");fallbackBlocked=false;loaded=true;BridgePoseTilt::OnLoadBoundary(true);
 }
}
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Query(const SKSE::QueryInterface* skse,SKSE::PluginInfo* info){
 info->infoVersion=SKSE::PluginInfo::kVersion;info->name="VRSceneBridge";info->version=24;
 return !skse->IsEditor() && bridge::supportsRuntime(skse->RuntimeVersion().pack());
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSE::LoadInterface* skse){
 if(skse->IsEditor() || !bridge::supportsRuntime(skse->RuntimeVersion().pack()))return false;
 SKSE::Init(skse);auto path=SKSE::log::log_directory();if(!path)return false;
 *path/="VRSceneBridge.log";auto sink=std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(),true);
 auto logger=std::make_shared<spdlog::logger>("VRSceneBridge",sink);spdlog::set_default_logger(logger);spdlog::flush_on(spdlog::level::info);
 LoadConfig();log::info("VRSceneBridge 0.2.3 experimental; tracked HIGGS filter veto and impact diagnostics; P+ 0.4.25 late-head; runtime {}",skse->RuntimeVersion().string());
 return SKSE::GetMessagingInterface()->RegisterListener(Message);
}

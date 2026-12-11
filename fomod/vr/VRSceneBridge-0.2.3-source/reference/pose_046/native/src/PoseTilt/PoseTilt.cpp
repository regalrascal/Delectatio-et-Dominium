#include "PoseTilt.h"
#include "TiltMath.h"
#include "ProbeHiggsAPI.h"
#include "HandCollision/SceneHands.h"
#include "Thread/Collision/CollisionHandler.h"
#include <Windows.h>
#include <chrono>
#include <cstdlib>

namespace PoseTilt {
namespace {
using Clock=std::chrono::steady_clock;
constexpr char ini[]="Data\\SKSE\\Plugins\\SLPVRPoseTilt.ini";
constexpr float radians=0.01745329251994f;
bool enabled=true,loaded=false,installed=false,active=false,haveWrite=false,calibrated=false,suppressed=false,rotationConflict=false,resetWasDown=false,warningPrinted=false;
float maxDegrees=180,smoothSeconds=0.25f,deadzoneDegrees=8;
RE::NiPointer<RE::NiAVObject> referenceBone;
RE::NiPointer<RE::NiNode> room;
tilt::V referenceUp{},referenceAxis{},pivot{};
tilt::Q targetRotation{},filteredRotation{};
tilt::T before{},written{};
Clock::time_point previous{},nextLog{};
std::uint64_t applies{},restores{},externalTranslations{},conflicts{};
tilt::V Read(RE::NiPoint3 p){return {p.x,p.y,p.z};}
tilt::T Read(const RE::NiTransform& t){tilt::T r;r.pos=Read(t.translate);r.scale=t.scale;for(int i=0;i<3;++i)for(int j=0;j<3;++j)r.rot.e[i][j]=t.rotate.entry[i][j];return r;}
void Write(RE::NiTransform& dst,const tilt::T& t){dst.translate={t.pos.x,t.pos.y,t.pos.z};dst.scale=t.scale;for(int i=0;i<3;++i)for(int j=0;j<3;++j)dst.rotate.entry[i][j]=t.rot.e[i][j];}
void Update(RE::NiNode* n){RE::NiUpdateData data{};n->Update(data);}
bool Descendant(RE::NiAVObject* node,RE::NiAVObject* root){for(int i=0;node&&i<64;++i,node=node->parent)if(node==root)return true;return false;}
bool Undo(){
 if(!haveWrite || !room)return true;
 haveWrite=false;
 const auto current=Read(room->local);
 if(!tilt::approxEqual(current.rot,written.rot)){
  ++conflicts;rotationConflict=true;
  logger::warn("[SLP_VR_POSE] external RoomNode rotation changed; no stale overwrite; tilt suspended for scene");
  return false;
 }
 if(!tilt::approxEqual(current.pos,written.pos))++externalTranslations;
 Write(room->local,tilt::removeOwned(current,before,pivot));Update(room.get());++restores;
 return true;
}
void Stop(const char* reason){
 const bool wasActive=active;active=false;Undo();room.reset();targetRotation={};filteredRotation={};
 if(wasActive)logger::info("[SLP_VR_POSE] STOP {} applies={} restores={} external_translations={} rotation_conflicts={}",reason,applies,restores,externalTranslations,conflicts);
}
RE::NiAVObject* Bone(RE::PlayerCharacter* player){
 auto* root=player->Get3D(false);
 if(!root)return nullptr;
 auto* b=root->GetObjectByName("NPC Spine2 [Spn2]");
 if(!b)b=root->GetObjectByName("NPC Spine1 [Spn1]");
 return b;
}
bool Foreground(){DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);return pid==GetCurrentProcessId();}
float Setting(const char* key,float fallback,float lo,float hi){char text[64]{};const auto def=std::to_string(fallback);GetPrivateProfileStringA("PoseTilt",key,def.c_str(),text,sizeof(text),ini);const float v=std::strtof(text,nullptr);return std::isfinite(v)?std::clamp(v,lo,hi):fallback;}
void Pre(){
 if(!Undo())Stop("external rotation owner");
 const auto now=Clock::now();const float dt=previous.time_since_epoch().count()?std::clamp(std::chrono::duration<float>(now-previous).count(),0.f,0.1f):0.011f;previous=now;
 auto* player=RE::PlayerCharacter::GetSingleton();auto* ui=RE::UI::GetSingleton();
 const bool inSession=SceneHands::active;
 if(!inSession){suppressed=false;rotationConflict=false;}
 const bool resetDown=(GetAsyncKeyState(VK_F10)&0x8000)!=0;
 if(resetDown&&!resetWasDown && Foreground() && inSession){suppressed=tilt::toggleSuspension(suppressed);if(suppressed)Stop("F10 toggle OFF");logger::info("[SLP_VR_POSE] F10 toggle {}; resume requires valid fixed first person and calibration",suppressed?"OFF":"ON");}
 resetWasDown=resetDown;
 if(!enabled || !loaded || !player || !player->Is3DLoaded() || player->IsDead() || !ui || ui->GameIsPaused() || !Foreground()){Stop("disabled/paused/dead/unloaded/background");return;}
 auto* nodes=player->GetVRNodeData();auto* bone=Bone(player);
 if(!nodes || !nodes->RoomNode || !nodes->HmdNode || !nodes->LeftWandNode || !nodes->RightWandNode || !bone){Stop("required nodes missing");return;}
 if(!inSession){
  Stop("session ended");
  if(Descendant(bone,nodes->RoomNode.get()))return;
  referenceUp=tilt::transpose(Read(bone->world).rot)*tilt::V{0,0,1};
  referenceAxis=tilt::transpose(Read(bone->world).rot)*tilt::V{1,0,0};
  if(referenceBone.get()!=bone || !calibrated)logger::info("[SLP_VR_POSE] idle reference captured bone={}; stage head IK excluded",bone->name.c_str());
  referenceBone=RE::NiPointer<RE::NiAVObject>(bone);calibrated=true;warningPrinted=false;return;
 }
 if(Settings::iPOVModeVR!=0 || !Thread::Collision::CollisionHandler::HasActor(player->GetFormID()) || suppressed || rotationConflict){Stop("third-person/preparation/manual suspension");return;}
 if(!calibrated || referenceBone.get()!=bone || Descendant(bone,nodes->RoomNode.get())){
  Stop("missing idle reference or skeleton changed");
  if(!warningPrinted){logger::warn("[SLP_VR_POSE] no valid pre-scene torso reference; remain upright until next idle calibration");warningPrinted=true;}return;
 }
 if(!active){
  if(!Descendant(nodes->HmdNode.get(),nodes->RoomNode.get()) || !Descendant(nodes->LeftWandNode.get(),nodes->RoomNode.get()) || !Descendant(nodes->RightWandNode.get(),nodes->RoomNode.get()))return;
  const auto world=Read(nodes->RoomNode->world);if(!std::isfinite(world.scale)||world.scale<0.0001f)return;
  pivot=tilt::inversePoint(world,Read(nodes->HmdNode->world.translate));room=nodes->RoomNode;active=true;targetRotation={};filteredRotation={};applies=restores=externalTranslations=conflicts=0;nextLog={};
  logger::info("[SLP_VR_POSE] START automatic torso tilt bone={} max_deg={} smoothing={} deadzone={}",bone->name.c_str(),maxDegrees,smoothSeconds,deadzoneDegrees);
 }
 if(nodes->RoomNode.get()!=room.get()){Stop("RoomNode replaced");return;}
 auto target=tilt::unit(Read(bone->world).rot*referenceUp);
 const float rawDegrees=std::acos(std::clamp(target.z,-1.f,1.f))/radians;
 target=rawDegrees<deadzoneDegrees ? tilt::V{0,0,1}:tilt::limitedUp(target,maxDegrees*radians);
 const float alpha=smoothSeconds<=0?1.f:1.f-std::exp(-dt/smoothSeconds);
 targetRotation=tilt::transport(targetRotation,target,Read(bone->world).rot*referenceAxis);
 filteredRotation=tilt::slerp(filteredRotation,targetRotation,alpha);
 const auto filteredUp=tilt::matrix(filteredRotation)*tilt::V{0,0,1};
 const auto baseWorld=Read(room->world);const auto roomRotation=tilt::transpose(baseWorld.rot)*tilt::matrix(filteredRotation)*baseWorld.rot;
 before=Read(room->local);written=tilt::around(before,pivot,roomRotation);Write(room->local,written);haveWrite=true;Update(room.get());++applies;
 if(now>=nextLog){nextLog=now+std::chrono::seconds(1);logger::info("[SLP_VR_POSE] mode=0 torso_deg={} applied_deg={} up={},{},{} applies={} restores={} external_translations={}",rawDegrees,std::acos(std::clamp(filteredUp.z,-1.f,1.f))/radians,filteredUp.x,filteredUp.y,filteredUp.z,applies,restores,externalTranslations);}
}
void Post(){
 if(!active)return;
 auto* player=RE::PlayerCharacter::GetSingleton();auto* ui=RE::UI::GetSingleton();
 if(!loaded || !player || player->IsDead() || !ui || ui->GameIsPaused() || Settings::iPOVModeVR!=0 || !SceneHands::active)Stop("post state changed");
}
}
void Acquire(){
 if(!REL::Module::IsVR() || installed)return;
 enabled=GetPrivateProfileIntA("PoseTilt","Enabled",1,ini)!=0;
 maxDegrees=Setting("MaxTiltDegrees",180,0,180);smoothSeconds=Setting("SmoothingSeconds",0.25f,0,3);deadzoneDegrees=Setting("DeadzoneDegrees",8,0,45);
 struct Message {void*(*get)(unsigned int)=nullptr;} message;
 SKSE::GetMessagingInterface()->Dispatch(0xF9279A57,&message,sizeof(Message*),"HIGGS");
 auto* api=message.get?static_cast<probe::HiggsAPI*>(message.get(1)):nullptr;
 if(!api || api->GetBuildNumber()<1101000){logger::warn("[SLP_VR_POSE] HIGGS >=1.10.10 unavailable; auto tilt disabled");return;}
 api->AddPreVrikPreHiggsCallback(Pre);api->AddPostVrikPreHiggsCallback(Post);installed=true;
 logger::info("[SLP_VR_POSE] auto pose tilt 0.2 callbacks registered; enabled={} HIGGS={}; F10 toggles tilt during current scene",enabled,api->GetBuildNumber());
}
void OnLoadBoundary(bool ready){loaded=false;Stop("load boundary");referenceBone.reset();calibrated=false;suppressed=false;rotationConflict=false;previous={};loaded=ready;}
}

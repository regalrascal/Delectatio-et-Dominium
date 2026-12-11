#pragma once
#include "Util/VRCamera.h"
#include <chrono>
namespace HeadDiagnostics {
inline std::chrono::steady_clock::time_point next{};
inline bool sample=false;
inline float Distance(RE::NiPoint3 a,RE::NiPoint3 b){const auto d=a-b;return std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);}
inline void Log(const char* phase,RE::PlayerCharacter* player){
 const auto* vr=player->GetVRNodeData();auto* root=player->Get3D(false);
 auto* head=root?root->GetObjectByName("NPC Head [Head]"):nullptr;
 if(!vr || !vr->HmdNode || !head)return;
 const auto h=vr->HmdNode->world.translate,p=head->world.translate;
 auto* neck=root->GetObjectByName("NPC Neck [Neck]");
 auto* spine=root->GetObjectByName("NPC Spine2 [Spn2]");
 const auto local=head->local.translate;
 logger::info("[SLP_VR_HEAD_JOINT] phase={} headIK={} head_parent={} head_neck_distance={} neck_spine_distance={} head_local_xyz={},{},{} head_local_scale={} neck_world_scale={}",phase,VRCamera::api?VRCamera::api->getSettingDouble("enableHead"):-1,head->parent?head->parent->name.c_str():"none",neck?Distance(head->world.translate,neck->world.translate):-1,neck&&spine?Distance(neck->world.translate,spine->world.translate):-1,local.x,local.y,local.z,head->local.scale,neck?neck->world.scale:-1);
 // Head-local coordinates distinguish anatomical offset from world vertical.
 const auto d=h-p;const auto& m=head->world.rotate;
 const auto scale=head->world.scale;
 if(std::isfinite(scale)&&scale>0.0001f){
  const float a=(m.entry[0][0]*d.x+m.entry[1][0]*d.y+m.entry[2][0]*d.z)/scale;
  const float b=(m.entry[0][1]*d.x+m.entry[1][1]*d.y+m.entry[2][1]*d.z)/scale;
  const float c=(m.entry[0][2]*d.x+m.entry[1][2]*d.y+m.entry[2][2]*d.z)/scale;
  logger::info("[SLP_VR_EYE_OFFSET] phase={} hmd_in_head_local={},{},{} headAboveDistance={} headInFrontDistance={} lockHmdToBody={} coordinate_axes=bone_local_not_anatomically_assumed",phase,a,b,c,VRCamera::api?VRCamera::api->getSettingDouble("headAboveDistance"):-1,VRCamera::api?VRCamera::api->getSettingDouble("headInFrontDistance"):-1,VRCamera::api?VRCamera::api->getSettingDouble("lockHmdToBody"):-1);
 }
 // Optional skeleton nodes: absence is logged, never replaced with guessed
 // anatomical offsets. This is diagnostic only; no eye anchor writes.
 auto* left=root->GetObjectByName("NPC L Eye [LEye]");
 auto* right=root->GetObjectByName("NPC R Eye [REye]");
 if(!left)left=root->GetObjectByName("NPC L Eye");
 if(!right)right=root->GetObjectByName("NPC R Eye");
 if(left&&right){
  const auto e=(left->world.translate+right->world.translate)*0.5f;
  const auto off=h-e;
  logger::info("[SLP_VR_EYE_NODES] phase={} available=true eye_mid={},{},{} hmd_minus_eye={},{},{} distance={} left={} right={} read_only=true",phase,e.x,e.y,e.z,off.x,off.y,off.z,Distance(h,e),left->name.c_str(),right->name.c_str());
 }else logger::info("[SLP_VR_EYE_NODES] phase={} available=false left={} right={} no_anatomical_anchor_assumed=true",phase,left!=nullptr,right!=nullptr);
 const auto* camera=RE::PlayerCamera::GetSingleton();
 const auto* cam=camera?camera->cameraRoot.get():nullptr;
 const float cameraDistance=cam?Distance(cam->world.translate,p):-1;
 const double hide=VRCamera::api?VRCamera::api->getSettingDouble("hidePlayerHeadDistance"):-1;
 logger::info("[SLP_VR_HEAD] phase={} mode={} configured_hide={} actual_hide={} hmd_head_distance={} camera_root_head_distance={} head_culled={} head_world_scale={} hmd_xyz={},{},{} head_xyz={},{},{} read_only=true",phase,Settings::iPOVModeVR,Settings::fDistHideHeadVR,hide,Distance(h,p),cameraDistance,head->GetAppCulled(),head->world.scale,h.x,h.y,h.z,p.x,p.y,p.z);
}
inline void Pre(RE::PlayerCharacter* player,bool inSession){
 sample=false;const auto now=std::chrono::steady_clock::now();
 if(!inSession || !player || !player->Is3DLoaded() || Settings::iPOVModeVR!=0 || now<next)return;
 next=now+std::chrono::seconds(1);sample=true;Log("pre_vrik_untilted",player);
}
inline void Post(const char* phase,RE::PlayerCharacter* player){if(sample)Log(phase,player);}
}

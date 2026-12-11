#pragma once
#include "EyeAnchor.h"
#include <array>
#include <chrono>
namespace SkinDiagnostics {
using Clock=std::chrono::steady_clock;
struct Mesh {RE::NiPointer<RE::BSGeometry> geometry;};
inline std::array<Mesh,6> meshes{};
inline std::size_t meshCount{};
inline RE::NiPointer<RE::NiAVObject> cachedRoot,cachedFace;
inline Clock::time_point nextScan{};
inline std::uint64_t generation{};
inline tilt::T Read(const RE::NiTransform& t){return EyeAnchor::T(t);}
inline const char* Name(RE::NiAVObject* n){return n?n->name.c_str():"none";}
inline const void* Ptr(const void* p){return p;}
inline tilt::T Compose(tilt::T a,tilt::T b){return {a.rot*b.rot,tilt::point(a,b.pos),a.scale*b.scale};}
inline bool Chain(RE::NiAVObject* node,tilt::T& world){
 world={};for(int depth=0;node&&depth<64;++depth,node=node->parent){
  const auto local=Read(node->local);if(!rotationSafety::transform(local))return false;
  world=Compose(local,world);if(!node->parent)return rotationSafety::transform(world);
 }return false;
}
inline void Node(const char* phase,std::uint64_t frame,const char* role,RE::NiAVObject* n){
 if(!n){logger::info("[BridgePose_SKIN_NODE] frame={} phase={} role={} missing=true",frame,phase,role);return;}
 const auto w=Read(n->world),l=Read(n->local);tilt::T chain{};const bool live=Chain(n,chain);
 const auto delta=w.pos-chain.pos;const auto q=tilt::quaternion(w.rot);
 logger::info("[BridgePose_SKIN_NODE] frame={} phase={} role={} ptr={} name={} parent={} parent_name={} world={},{},{} scale={} q={},{},{},{} local={},{},{} local_scale={} chain_valid={} chain_world={},{},{} cached_minus_chain={},{},{}",frame,phase,role,Ptr(n),Name(n),Ptr(n->parent),Name(n->parent),w.pos.x,w.pos.y,w.pos.z,w.scale,q.w,q.x,q.y,q.z,l.pos.x,l.pos.y,l.pos.z,l.scale,live,chain.pos.x,chain.pos.y,chain.pos.z,delta.x,delta.y,delta.z);
}
inline bool HasHead(RE::BSGeometry* g,RE::NiAVObject* head){
 auto skin=g->GetGeometryRuntimeData().skinInstance;
 if(!skin||!skin->skinData||!skin->bones)return false;
 const auto count=skin->skinData->GetBoneCount();if(count>256)return false;
 for(unsigned i=0;i<count;++i){auto* b=skin->bones[i];if(b==head||(b&&b->name=="NPC Head [Head]"))return true;}
 return false;
}
inline void Add(RE::BSGeometry* g){
 if(!g||meshCount==meshes.size())return;
 for(std::size_t i=0;i<meshCount;++i){if(meshes[i].geometry.get()==g)return;}
 meshes[meshCount++].geometry=RE::NiPointer<RE::BSGeometry>(g);
}
inline void Clear(){meshes={};meshCount=0;cachedRoot.reset();cachedFace.reset();nextScan={};generation=0;}
inline void Snapshot(const char* phase,std::uint64_t frame,RE::PlayerCharacter* p,bool sample){
 if(!sample||!p)return;
 auto* root=p->Get3D(false);auto* face=p->GetFaceNodeSkinned();
 auto* head=root?root->GetObjectByName("NPC Head [Head]"):nullptr;
 if(!root||!head)return;
 const auto now=Clock::now();
 bool detached=false;
 for(std::size_t i=0;i<meshCount;++i){if(!EyeAnchor::Under(meshes[i].geometry.get(),root)&&!EyeAnchor::Under(meshes[i].geometry.get(),face))detached=true;}
 if(root!=cachedRoot.get()||face!=cachedFace.get()||detached||now>=nextScan){
  const bool changed=root!=cachedRoot.get()||face!=cachedFace.get()||detached;
  auto old=meshes;const auto oldCount=meshCount;meshes={};meshCount=0;
  for(const auto& shape:EyeAnchor::shapes)Add(shape.node.get());
  std::vector<RE::BSGeometry*> candidates;int budget=256;
  if(face)EyeAnchor::Gather(face,candidates,budget);
  int faceCount=0;for(auto* g:candidates){if(faceCount<2&&HasHead(g,head)){Add(g);++faceCount;}}
  candidates.clear();budget=256;EyeAnchor::Gather(root,candidates,budget);
  for(auto* g:candidates){if(meshCount==meshes.size())break;if(HasHead(g,head))Add(g);}
  bool meshChanged=oldCount!=meshCount;
  for(std::size_t i=0;i<std::min(oldCount,meshCount);++i){if(old[i].geometry.get()!=meshes[i].geometry.get())meshChanged=true;}
  if(changed||meshChanged){++generation;logger::info("[BridgePose_SKIN_GENERATION] frame={} phase={} generation={} root_changed={} face_changed={} detached={} mesh_list_changed={} old_root={} root={} old_face={} face={} meshes={}",frame,phase,generation,root!=cachedRoot.get(),face!=cachedFace.get(),detached,meshChanged,Ptr(cachedRoot.get()),Ptr(root),Ptr(cachedFace.get()),Ptr(face),meshCount);}
  cachedRoot=RE::NiPointer<RE::NiAVObject>(root);cachedFace=RE::NiPointer<RE::NiAVObject>(face);nextScan=now+std::chrono::seconds(1);
 }
 auto* nodes=p->GetVRNodeData();auto* camera=RE::PlayerCamera::GetSingleton();
 logger::info("[BridgePose_SKIN_PHASE] frame={} phase={} generation={} actor_xyz={},{},{} selected_head={} eye_cached_head={} head_match={} meshes={}; CPU_node_and_skin_references_only_not_GPU_vertices=true",frame,phase,generation,p->GetPosition().x,p->GetPosition().y,p->GetPosition().z,Ptr(head),Ptr(EyeAnchor::cachedHead.get()),head==EyeAnchor::cachedHead.get(),meshCount);
 Node(phase,frame,"body_root",root);Node(phase,frame,"first_person_root",p->Get3D(true));
 Node(phase,frame,"neck",head->parent);Node(phase,frame,"head",head);Node(phase,frame,"face",face);
 if(nodes){Node(phase,frame,"hmd",nodes->HmdNode.get());Node(phase,frame,"room",nodes->RoomNode.get());}
 if(camera)Node(phase,frame,"camera_root",camera->cameraRoot.get());
 for(std::size_t m=0;m<meshCount;++m){
  auto* g=meshes[m].geometry.get();auto skin=g->GetGeometryRuntimeData().skinInstance;
  Node(phase,frame,"head_influenced_mesh",g);
  if(!skin||!skin->skinData||!skin->bones)continue;
  auto* data=skin->skinData.get();const auto count=data->GetBoneCount();
  logger::info("[BridgePose_SKIN_BINDING] frame={} phase={} mesh={} mesh_name={} skin={} data={} root_parent={} root_parent_name={} bones={} matrices={} bone_matrix_ptr={} previous_matrix_ptr={} bone_world_array={} root_to_skin_scale={}",frame,phase,Ptr(g),Name(g),Ptr(skin.get()),Ptr(data),Ptr(skin->rootParent),Name(skin->rootParent),count,skin->numMatrices,Ptr(skin->boneMatrices),Ptr(skin->prevBoneMatrices),Ptr(skin->boneWorldTransforms),data->rootParentToSkin.scale);
  if(count>256)continue;
  for(unsigned i=0;i<count;++i){
   auto* b=skin->bones[i];if(!b||(b!=head&&b->name!="NPC Head [Head]"))continue;
   if(!data->GetBoneDataAddress(i))continue;
   const auto live=Read(b->world),bind=Read(data->GetBoneDataSkinToBone(i));
   const auto bound=EyeAnchor::V(data->GetBoneDataBound(i).center),cpu=tilt::point(live,bound);
   const RE::NiTransform* used=nullptr;
   if(skin->boneWorldTransforms&&skin->numMatrices>=count&&skin->numMatrices<=256)used=skin->boneWorldTransforms[i];
   tilt::V usedBound{};bool validUsed=false;
   if(used){const auto t=Read(*used);validUsed=rotationSafety::transform(t);if(validUsed)usedBound=tilt::point(t,bound);}
   const auto diff=usedBound-cpu;
   logger::info("[BridgePose_SKIN_HEAD] frame={} phase={} mesh={} bone_index={} bone={} selected_head={} same_head={} under_body_root={} world_transform_ptr={} expected_world_ptr={} same_transform_address={} sampled_transform_valid={} bound_local={},{},{} bound_world_cpu={},{},{} bound_world_skin_ref={},{},{} ref_minus_cpu={},{},{} skin_to_bone_q={},{},{},{}; bound_not_optical_pupil=true",frame,phase,Ptr(g),i,Ptr(b),Ptr(head),b==head,EyeAnchor::Under(b,root),Ptr(used),Ptr(&b->world),used==&b->world,validUsed,bound.x,bound.y,bound.z,cpu.x,cpu.y,cpu.z,usedBound.x,usedBound.y,usedBound.z,diff.x,diff.y,diff.z,tilt::quaternion(bind.rot).w,tilt::quaternion(bind.rot).x,tilt::quaternion(bind.rot).y,tilt::quaternion(bind.rot).z);
  }
 }
}
}

#pragma once
#include "BridgePoseHost.h"
#include "EyeMath.h"
#include <chrono>
#include <vector>
namespace EyeAnchor {
struct Bound {RE::NiPointer<RE::NiAVObject> bone;tilt::V local{};float weight{};};
struct Shape {RE::NiPointer<RE::BSGeometry> node;RE::NiPointer<RE::NiSkinInstance> skin;};
inline std::vector<Bound> bounds;
inline std::vector<Shape> shapes;
inline RE::NiPointer<RE::NiAVObject> cachedRoot,cachedFace,cachedHead;
inline RE::BGSHeadPart* cachedPart{};
inline RE::TESRace* cachedRace{};
inline std::string cachedModel;
inline const char* source="none";
inline bool initialized=false;
inline eyeMath::IdleReference idleReference;
inline std::chrono::steady_clock::time_point nextCheck{};
inline tilt::V V(RE::NiPoint3 p){return {p.x,p.y,p.z};}
inline tilt::T T(const RE::NiTransform& t){tilt::T r;r.pos=V(t.translate);r.scale=t.scale;for(int i=0;i<3;++i)for(int j=0;j<3;++j)r.rot.e[i][j]=t.rotate.entry[i][j];return r;}
inline bool Under(RE::NiAVObject* n,RE::NiAVObject* root){for(int i=0;n&&i<64;++i,n=n->parent)if(n==root)return true;return false;}
inline void Clear(){bounds.clear();shapes.clear();cachedRoot.reset();cachedFace.reset();cachedHead.reset();cachedPart=nullptr;cachedRace=nullptr;cachedModel.clear();source="none";initialized=false;idleReference.Reset();nextCheck={};}
inline bool Add(RE::BSGeometry* g,RE::NiAVObject* head){
 if(!g)return false;
 auto skin=g->GetGeometryRuntimeData().skinInstance;
 if(!skin||!skin->skinData||!skin->bones)return false;
 auto* data=skin->skinData.get();const auto count=data->GetBoneCount();
 if(count<1||count>2||!data->GetBoneDataAddress(0)||bounds.size()+count>8)return false;
 std::vector<Bound> next;
 for(unsigned i=0;i<count;++i){
  auto* bone=skin->bones[i];const auto& b=data->GetBoneDataBound(i);const auto center=V(b.center);
  if(!bone||!Under(bone,head)||!rotationSafety::finite(center)||!std::isfinite(b.radius)||b.radius<=0||b.radius>64)return false;
  next.push_back({RE::NiPointer<RE::NiAVObject>(bone),center,float(std::max<unsigned>(1,data->GetBoneDataVerts(i)))});
 }
 bounds.insert(bounds.end(),next.begin(),next.end());shapes.push_back({RE::NiPointer<RE::BSGeometry>(g),skin});return true;
}
inline void Gather(RE::NiAVObject* node,std::vector<RE::BSGeometry*>& out,int& budget,int depth=0){
 if(!node||depth>=64||budget--<=0)return;
 if(auto* g=node->AsGeometry())out.push_back(g);
 if(auto* n=node->AsNode())for(const auto& c:n->GetChildren())Gather(c.get(),out,budget,depth+1);
}
inline bool EyeShader(RE::BSGeometry* g){
 auto prop=g->GetGeometryRuntimeData().shaderProperty;
 return prop&&prop->GetBaseMaterial()&&prop->GetBaseMaterial()->GetFeature()==RE::BSShaderMaterial::Feature::kEye;
}
inline void Tick(RE::PlayerCharacter* p,RE::NiAVObject* head,tilt::T hmd,float dt,bool inSession){
 if(!p||!head)return;
 auto* root=p->Get3D(false);auto* face=p->GetFaceNodeSkinned();
 const auto now=std::chrono::steady_clock::now();
 const bool newNodes=root!=cachedRoot.get()||face!=cachedFace.get()||head!=cachedHead.get()||p->GetRace()!=cachedRace;
 if(newNodes||now>=nextCheck){
  nextCheck=now+std::chrono::seconds(1);
  auto* npc=p->GetActorBase();auto* part=npc?npc->GetCurrentHeadPartByType(RE::BGSHeadPart::HeadPartType::kEyes):nullptr;
  const char* path=part?part->GetModel():nullptr;const std::string model=path?path:"";
  bool detached=false;for(const auto& sh:shapes)if(!Under(sh.node.get(),face)||sh.node->GetGeometryRuntimeData().skinInstance.get()!=sh.skin.get())detached=true;
  if(!initialized||newNodes||part!=cachedPart||model!=cachedModel||detached){
   const auto start=std::chrono::steady_clock::now();
   Clear();nextCheck=now+std::chrono::seconds(1);initialized=true;
   cachedRoot=RE::NiPointer<RE::NiAVObject>(root);cachedFace=RE::NiPointer<RE::NiAVObject>(face);cachedHead=RE::NiPointer<RE::NiAVObject>(head);cachedRace=p->GetRace();cachedPart=part;cachedModel=model;
   std::vector<RE::BSGeometry*> candidates;
   const char* editor=part?part->GetFormEditorID():nullptr;
   auto* group=face&&editor&&editor[0]?face->GetObjectByName(editor):nullptr;
   int budget=512;if(group)Gather(group,candidates,budget);
   if(candidates.size()<=2){
    bool all=true;for(auto* g:candidates)all=Add(g,head)&&all;
    if(!all){bounds.clear();shapes.clear();}
   }
   if(!bounds.empty())source="eye_headpart_bounds";
   if(bounds.empty()&&face){
    candidates.clear();budget=512;Gather(face,candidates,budget);
    std::vector<RE::BSGeometry*> eyes;for(auto* g:candidates)if(EyeShader(g))eyes.push_back(g);
    // More than two eye-shader meshes is ambiguous; do not pick a decoration.
    if(eyes.size()<=2){bool all=true;for(auto* g:eyes)all=Add(g,head)&&all;if(!all){bounds.clear();shapes.clear();}}
    if(!bounds.empty())source="eye_shader_bounds";
   }
   const auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
   logger::info("[SLP_VR_EYE_ANCHOR] cache source={} headpart={} model={} shapes={} bound_points={} rebuild_us={}; geometry bounds are an approximate eye midpoint, not a tracked optical pupil",source,editor?editor:"none",model,shapes.size(),bounds.size(),us);
  }
 }
 // Non-scene fallback only: capture a stable upright, already-aligned 1P pose.
 // Never learn a fallback from the animation being corrected.
 auto* camera=RE::PlayerCamera::GetSingleton();
 const bool wasReady=idleReference.Ready();
 idleReference.Observe(T(head->world),hmd,dt,!inSession&&bounds.empty()&&camera&&camera->IsInFirstPerson());
 if(!wasReady&&idleReference.Ready())logger::info("[SLP_VR_EYE_ANCHOR] idle head-relative fallback captured; verified optical eye unavailable; relative point only");

}
// Static skin bind rotation maps the eye mesh's authored axes into Head local
// axes. It does not learn the player's idle HMD/IK posture. Ambiguity falls back.
inline bool BindFrame(tilt::M& frame){
 if(!cachedHead||shapes.empty())return false;
 bool have=false;
 for(const auto& shape:shapes){
  auto* skin=shape.skin.get();if(!skin||!skin->skinData||!skin->bones)return false;
  auto* data=skin->skinData.get();const auto count=data->GetBoneCount();
  if(count!=1||skin->bones[0]!=cachedHead.get()||!data->GetBoneDataAddress(0))return false;
  const auto bind=T(data->GetBoneDataSkinToBone(0));
  if(!rotationSafety::transform(bind))return false;
  if(have&&tilt::angle(tilt::quaternion(tilt::transpose(frame)*bind.rot))>.0174533f)return false;
  frame=bind.rot;have=true;
 }
 return have;
}
inline bool Resolve(tilt::V& target,const char*& used){
 if(!cachedHead)return false;
 const auto head=T(cachedHead->world);if(!rotationSafety::transform(head))return false;
 if(!bounds.empty()){
  tilt::V total{};float weights=0;
  for(const auto& b:bounds){const auto t=T(b.bone->world);if(!rotationSafety::transform(t))return false;total=total+tilt::point(t,b.local)*b.weight;weights+=b.weight;}
  if(weights<=0)return false;target=total*(1.f/weights);used=source;
 }else if(idleReference.Ready()){target=tilt::point(head,idleReference.Local());used="idle_head_relative";}else return false;
 const auto d=target-head.pos;return rotationSafety::finite(target)&&tilt::dot(d,d)<=64.f*64.f;
}
}

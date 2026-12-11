#pragma once
#include "BridgePoseHost.h"
#include <vector>
namespace HeadVisibility {
struct Owned { RE::NiPointer<RE::NiAVObject> node; bool culled; };
inline std::vector<Owned> owned;
inline bool enabled=true;
inline void Restore(){for(auto& o:owned)o.node->SetAppCulled(o.culled);if(!owned.empty())logger::info("[SLP_VR_HEAD_HIDE] restored {} render groups",owned.size());owned.clear();}
inline bool HeadSlot(unsigned i){return i==0||i==1||i==11||i==12||i==13||i==14||i==25;}
inline void Tick(RE::PlayerCharacter* p,bool hide){
 if(!enabled||!hide||!p||!p->Is3DLoaded()){Restore();return;}
 std::vector<RE::NiAVObject*> selected;
 auto* root=p->Get3D(false);
 auto add=[&](RE::NiAVObject* n){
  if(!n||n==root)return;
  const std::string_view name=n->name.c_str()?n->name.c_str():"";
  if(name=="NPC Head [Head]"||name=="NPC Neck [Neck]"||name.starts_with("NPC Spine")||name.starts_with("CME "))return;
  if(std::find(selected.begin(),selected.end(),n)==selected.end())selected.push_back(n);
 };
 add(p->GetFaceNodeSkinned());
 const auto biped=p->GetBiped(false);
 if(biped)for(unsigned i=0;i<42;++i)if(HeadSlot(i)){
  auto* n=biped->objects[i].partClone.get();bool shared=false;
  for(unsigned j=0;n&&j<42;++j)if(!HeadSlot(j)&&biped->objects[j].partClone.get()==n){shared=true;break;}
  if(!shared)add(n);
 }
 for(auto it=owned.begin();it!=owned.end();) {
  if(std::find(selected.begin(),selected.end(),it->node.get())==selected.end()){it->node->SetAppCulled(it->culled);it=owned.erase(it);}else ++it;
 }
 for(auto* n:selected){
  const auto it=std::find_if(owned.begin(),owned.end(),[&](auto& o){return o.node.get()==n;});
  if(it==owned.end()){owned.push_back({RE::NiPointer<RE::NiAVObject>(n),n->GetAppCulled()});logger::info("[SLP_VR_HEAD_HIDE] hide render group={} originally_culled={}",n->name.c_str(),n->GetAppCulled());}
  n->SetAppCulled(true);
 }
}
}

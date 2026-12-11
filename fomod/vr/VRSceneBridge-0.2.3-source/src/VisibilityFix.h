#pragma once
#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>
#include "FurniturePlacement.h"
#include "FurnitureShaderProbe.h"
namespace bridge {
// Session-local references: never traverse/unhide the full player skeleton.
class VisibilityFix {
 struct Saved {
  RE::NiPointer<RE::NiAVObject> object;
  bool hidden;
  float fade;
 };
 std::vector<Saved> saved;
 std::chrono::steady_clock::time_point next{};
 bool diagnosed=false;
 RE::NiPointer<RE::NiNode> visual,visualParent,targetParent;
 bool placementLogged=false;
 FurniturePlacement placementState;
 bool placementFailed=false;
 std::chrono::steady_clock::time_point nextModelAttempt{};
 bool lastTargetLoaded=false;
 std::vector<RE::NiPointer<RE::BSShaderProperty>> visualShaders;
 std::chrono::steady_clock::time_point nextAlphaLog{};
 unsigned alphaCorrections=0;
 static void CollectShaders(RE::NiAVObject* object,std::vector<RE::NiPointer<RE::BSShaderProperty>>& shaders,int depth=0){
  if(!object||depth>64||shaders.size()>=4096)return;
  if(auto* geometry=object->AsGeometry()){
   auto shader=geometry->GetGeometryRuntimeData().shaderProperty;
   if(shader&&std::none_of(shaders.begin(),shaders.end(),[&](auto& p){return p.get()==shader.get();}))shaders.push_back(shader);
  }
  if(auto* node=object->AsNode())for(auto& child:node->GetChildren())if(child)CollectShaders(child.get(),shaders,depth+1);
 }
 void MaintainVisualAlpha(){
  if(!visual)return;
  if(auto* fade=visual->AsFadeNode())fade->GetRuntimeData().currentFade=1.0F;
  for(auto& shader:visualShaders)if(shader->alpha!=1.0F){shader->alpha=1.0F;++alphaCorrections;}
  const auto now=std::chrono::steady_clock::now();
  if(alphaCorrections&&now>=nextAlphaLog){
   SKSE::log::info("Visibility: restored furniture copy shader alpha to 1; corrections={} privateShaders={}",alphaCorrections,visualShaders.size());
   alphaCorrections=0;nextAlphaLog=now+std::chrono::seconds(5);
  }
 }
 unsigned diagnosticTick=0;
 static void LogObject(const char* label,RE::NiAVObject* object,int depth){
  if(!object)return;
  const auto& b=object->worldBound;
  SKSE::log::info("FurnitureDiag: {} depth={} object={} parent={} name='{}' hidden={} world=({:.2f},{:.2f},{:.2f}) scale={} bound=({:.2f},{:.2f},{:.2f}; radius={})",label,depth,static_cast<void*>(object),static_cast<void*>(object->parent),object->name.c_str(),object->GetAppCulled(),object->world.translate.x,object->world.translate.y,object->world.translate.z,object->world.scale,b.center.x,b.center.y,b.center.z,b.radius);
  if(auto* fade=object->AsFadeNode())SKSE::log::info("FurnitureDiag: fade={}",fade->GetRuntimeData().currentFade);
  if(auto* geometry=object->AsGeometry()){
   const auto& data=geometry->GetGeometryRuntimeData();
   const auto& bound=geometry->GetModelData().modelBound;
   auto* shader=data.shaderProperty.get();
   SKSE::log::info("FurnitureDiag: mesh renderer={} shader={} alphaProperty={} skin={} modelBound=({:.2f},{:.2f},{:.2f}; radius={})",static_cast<void*>(data.rendererData),static_cast<void*>(shader),static_cast<void*>(data.alphaProperty.get()),static_cast<void*>(data.skinInstance.get()),bound.center.x,bound.center.y,bound.center.z,bound.radius);
   if(shader){
    auto* type=shader->GetRTTI();
    SKSE::log::info("FurnitureDiag: shaderType='{}' propertyAlpha={} material={} fadeNode={}",type?type->GetName():"unknown",shader->alpha,static_cast<void*>(shader->material),static_cast<void*>(shader->fadeNode));
    if(auto* lighting=geometry->lightingShaderProp_cast();lighting&&lighting->material){
     auto* material=static_cast<RE::BSLightingShaderMaterialBase*>(lighting->material);
     SKSE::log::info("FurnitureDiag: lighting materialAlpha={} diffuse={} normal={}",material->materialAlpha,static_cast<void*>(material->diffuseTexture.get()),static_cast<void*>(material->normalTexture.get()));
    }
   }
  }
 }
 static void LogTree(const char* label,RE::NiAVObject* object,std::size_t& budget,int depth=0){
  if(!object||depth>16||budget==0)return;
  --budget;LogObject(label,object,depth);
  if(auto* node=object->AsNode())for(auto& child:node->GetChildren())if(child)LogTree(label,child.get(),budget,depth+1);
 }
 void DiagnosticSnapshot(RE::Actor* player,RE::TESObjectREFR* target,RE::NiAVObject* original){
  const auto sample=diagnosticTick++;
  // Dense around the disappearance, then bounded periodic snapshots for delayed fades.
  if(sample>4&&sample!=10&&sample!=20&&sample%60!=0)return;
  auto* cell=player?player->GetParentCell():nullptr;
  auto* loaded=cell?cell->GetRuntimeData().loadedData:nullptr;
  auto* cellRoot=loaded?loaded->cell3D.get():nullptr;
  SKSE::log::info("FurnitureDiag: sample={} target={:08X} original={} visual={} cellRoot={} capturedParent={}",sample,target?target->GetFormID():0,static_cast<void*>(original),static_cast<void*>(visual.get()),static_cast<void*>(cellRoot),static_cast<void*>(targetParent.get()));
  std::size_t budget=64;LogTree("original",original,budget);
  budget=64;LogTree("visual",visual.get(),budget);
  auto* ancestor=visual?visual->parent:(original?original->parent:nullptr);
  bool reachesCell=false;
  for(int i=0;ancestor&&i<24;++i){
   if(ancestor==cellRoot)reachesCell=true;
   LogObject("ancestor",ancestor,i);ancestor=ancestor->parent;
  }
  SKSE::log::info("FurnitureDiag: ancestry reachesCell={} truncated={}",reachesCell,ancestor!=nullptr);
  if(cellRoot)LogObject("cellRoot",cellRoot,0);
 }
 void DropVisual(){
  if(visual&&visual->parent){visual->parent->DetachChild2(visual.get());SKSE::log::info("Visibility: removed temporary furniture visual");}
  for(auto& shader:visualShaders)FurnitureShaderProbe::Stop(shader.get());
  visual.reset();visualShaders.clear();alphaCorrections=0;nextAlphaLog={};visualParent.reset();placementLogged=false;
 }
 bool StripCollision(RE::NiAVObject* object,std::size_t& count,int depth=0){
  if(!object||depth>64||++count>4096)return false;
  // This is a visual copy, never a second interactive/physics furniture reference.
  object->collisionObject.reset();
  if(auto* node=object->AsNode())for(auto& child:node->GetChildren())
   if(child&&!StripCollision(child.get(),count,depth+1))return false;
  return true;
 }
 void MissingFurniture(RE::Actor* player,RE::TESObjectREFR* target,RE::TESFurniture* furniture){
  if(!player||!target||!furniture||target->IsDeleted()||target->GetParentCell()!=player->GetParentCell()){DropVisual();return;}
  auto* cell=player->GetParentCell();
  auto* loaded=cell?cell->GetRuntimeData().loadedData:nullptr;
  // World objects must not inherit the VR player-rig's fade/culling transforms.
  auto* parent=targetParent.get();
  if(!parent&&loaded)parent=loaded->cell3D.get();
  if(!parent){SKSE::log::warn("Visibility: no cell/world parent for furniture visual");return;}
  auto now=std::chrono::steady_clock::now();
  if(!visual){
   if(now<nextModelAttempt)return;
   nextModelAttempt=now+std::chrono::seconds(5);
   const char* path=furniture->GetModel();
   if(!path||!*path){SKSE::log::warn("Visibility: furniture {:08X} has no base model",furniture->GetFormID());return;}
   RE::NiPointer<RE::NiNode> model;
   const RE::BSModelDB::DBTraits::ArgsType args{};
   auto error=RE::BSModelDB::Demand(path,model,args);
   if(error!=RE::BSResource::ErrorCode::kNone||!model){SKSE::log::warn("Visibility: model load failed '{}' error={}",path,static_cast<int>(error));return;}
   // Demand's NiNode clone contract avoids extra VR RTTI lookups.
   auto* cloned=static_cast<RE::NiNode*>(model->Clone());
   if(!cloned)return;
   visual.reset(cloned);
   SKSE::log::info("ShaderProbe: modelRoot={} clonedRoot={} sourceFade={} clonedFade={}",static_cast<void*>(model.get()),static_cast<void*>(cloned),static_cast<void*>(model->AsFadeNode()),static_cast<void*>(cloned->AsFadeNode()));
   std::size_t count=0;
   if(!StripCollision(visual.get(),count)){SKSE::log::warn("Visibility: rejected oversized furniture model");DropVisual();return;}
   // Verify property ownership before changing any shader or releasing any root.
   std::vector<RE::NiPointer<RE::BSShaderProperty>> sourceShaders;
   CollectShaders(model.get(),sourceShaders);
   CollectShaders(visual.get(),visualShaders);
   for(auto& shader:visualShaders)if(std::any_of(sourceShaders.begin(),sourceShaders.end(),[&](auto& source){return source.get()==shader.get();})){
    SKSE::log::error("Visibility: rejected furniture visual with shared shader property; source unchanged");DropVisual();return;
   }
   SKSE::log::info("Visibility: furniture copy shader ownership verified privateShaders={}; shared materials unchanged",visualShaders.size());
   // Keep the clone's real fade root alive and in the rendered hierarchy.
   // VR render paths dereference fadeNode without a null check.
   if(auto* fade=visual->AsFadeNode()){
    std::size_t rebound=0;
    for(auto& shader:visualShaders)if(!shader->fadeNode||shader->fadeNode==model->AsFadeNode()){
     shader->fadeNode=fade;++rebound;
    }
    fade->GetRuntimeData().currentFade=1.0F;
    SKSE::log::info("Visibility: retained furniture BSFadeNode root={} rebound={} privateShaders={}",static_cast<void*>(fade),rebound,visualShaders.size());
   }
   for(auto& shader:visualShaders)FurnitureShaderProbe::Install(shader.get(),visual.get());
   const auto cached=visual->local;
   SKSE::log::info("Visibility: discard cached root local=({:.2f},{:.2f},{:.2f}) scale={}; source offset captured={}",cached.translate.x,cached.translate.y,cached.translate.z,cached.scale,placementState.captured);
   visual->local={};
   visualParent.reset(parent);
   SKSE::log::info("Visibility: created temporary furniture visual target={:08X} model='{}' nodes={} (no collision)",target->GetFormID(),path,count);
  }
  if(visualParent.get()!=parent){DropVisual();return;}
  RE::NiTransform placement;
  placement.translate=target->GetPosition();
  const auto angle=target->GetAngle();
  placement.rotate.SetEulerAnglesXYZ(angle.x,angle.y,angle.z);
  placement.scale=target->GetScale();
  if(!std::isfinite(placement.scale)||placement.scale<=0){
   SKSE::log::warn("Visibility: invalid reference scale {}; displaying visual at scale 1",placement.scale);
   placement.scale=1.0F;
  }
  // Attach before computing local: PreAttachUpdate may alter the child's transform.
  if(!visual->parent)parent->AttachChild(visual.get(),true);
  if(!FurniturePlacement::Valid(parent->world)||!FurniturePlacement::Valid(placement)){
   visual->CullNode(true);
   if(!placementFailed)SKSE::log::warn("Visibility: invalid parent/reference transform; visual hidden");
   placementFailed=true;return;
  }
  const auto expected=placementState.Expected(placement);
  visual->local=placementState.Local(parent->world,placement);
  visual->CullNode(false);
  Refresh(visual.get());
  visual->CullNode(false);
  auto error=(visual->world.translate-expected.translate).Length();
  if(std::isfinite(error)&&error>2.0F){
   // Re-read the parent after its first scene update, then retry once.
   visual->local=placementState.Local(parent->world,placement);Refresh(visual.get());
   error=(visual->world.translate-expected.translate).Length();
  }
  const bool valid=FurniturePlacement::Valid(visual->world)&&std::isfinite(error)&&error<=2.0F;
  if(!valid){
   visual->CullNode(true);
   if(!placementFailed)SKSE::log::error("Visibility: placement rejected: expected=({:.2f},{:.2f},{:.2f}) actual=({:.2f},{:.2f},{:.2f}) error={}",expected.translate.x,expected.translate.y,expected.translate.z,visual->world.translate.x,visual->world.translate.y,visual->world.translate.z,error);
   placementFailed=true;return;
  }
  MaintainVisualAlpha();
  if(!placementLogged||placementFailed){
   std::size_t meshes=0;
   CountGeometry(visual.get(),meshes);
   const auto pos=visual->world.translate;
   SKSE::log::info("Visibility: visual attached parent='{}' parentHidden={} geometry={} reference=({:.2f},{:.2f},{:.2f}) visual=({:.2f},{:.2f},{:.2f}) distance={:.2f} scale={} hidden={}",
    parent->name.c_str(),parent->GetAppCulled(),meshes,placement.translate.x,placement.translate.y,placement.translate.z,
    pos.x,pos.y,pos.z,(pos-placement.translate).Length(),visual->world.scale,visual->GetAppCulled());
   SKSE::log::info("Visibility: placement verified error={:.4f} sourceOffset=({:.2f},{:.2f},{:.2f}) parentWorld=({:.2f},{:.2f},{:.2f})",error,placementState.offset.translate.x,placementState.offset.translate.y,placementState.offset.translate.z,parent->world.translate.x,parent->world.translate.y,parent->world.translate.z);
   placementLogged=true;placementFailed=false;
  }
 }
 void CountGeometry(RE::NiAVObject* object,std::size_t& meshes,int depth=0){
  if(!object||depth>64)return;
  if(object->AsGeometry())++meshes;
  if(auto* node=object->AsNode())for(auto& child:node->GetChildren())if(child)CountGeometry(child.get(),meshes,depth+1);
 }

 std::size_t lastProps=static_cast<std::size_t>(-1);
 void Show(RE::NiAVObject* object,bool recurse,int depth=0){
  if(!object||depth>32)return;
  auto it=std::find_if(saved.begin(),saved.end(),[&](auto& s){return s.object.get()==object;});
  if(it==saved.end()){
   if(saved.size()>=512)return;
   auto* fade=object->AsFadeNode();
   saved.push_back({RE::NiPointer<RE::NiAVObject>(object),object->GetAppCulled(),fade?fade->GetRuntimeData().currentFade:1.0F});
   if(fade)SKSE::log::info("Visibility: fade node='{}' currentFade={}",object->name.c_str(),fade->GetRuntimeData().currentFade);
   if(object->GetAppCulled())SKSE::log::info("Visibility: unhide node='{}' scale={}",object->name.c_str(),object->world.scale);
  }
  object->SetAppCulled(false);
  if(auto* fade=object->AsFadeNode())fade->GetRuntimeData().currentFade=1.0F;
  if(recurse)if(auto* node=object->AsNode())for(auto& child:node->GetChildren())Show(child.get(),true,depth+1);
 }
 void Refresh(RE::NiAVObject* object){
  RE::NiUpdateData data{0.0F,RE::NiUpdateData::Flag::kDirty};
  object->Update(data);
  if(object->parent)object->parent->UpdateWorldBound();
 }
public:
 void Reset(){
  diagnosticTick=0;DropVisual();targetParent.reset();placementState.Reset();placementFailed=false;nextModelAttempt={};lastTargetLoaded=false;
  for(auto& s:saved){
   if(s.hidden&&!s.object->GetAppCulled())s.object->SetAppCulled(true);
   if(auto* fade=s.object->AsFadeNode();fade&&fade->GetRuntimeData().currentFade==1.0F)fade->GetRuntimeData().currentFade=s.fade;
  }
  if(diagnosed)SKSE::log::info("Visibility: released {} tracked nodes",saved.size());
  saved.clear();next={};diagnosed=false;lastProps=static_cast<std::size_t>(-1);
 }
 void Tick(RE::Actor* player,RE::TESObjectREFR* target,bool rebuildFurniture){
  MaintainVisualAlpha(); // Maintain on every bridge tick, including between geometry diagnostics.
  auto now=std::chrono::steady_clock::now();if(now<next)return;
  next=now+std::chrono::milliseconds(500);
  std::size_t props=0;
  // An actual furniture/ANIO target can have its own culled root. A marker or
  // another actor must not be made visible just because it is a SetVehicle target.
  auto* base=target?target->GetBaseObject():nullptr;
  const bool targetModel=base&&(base->As<RE::TESFurniture>()||base->As<RE::TESObjectANIO>());
  auto* target3D=targetModel?target->Get3D():nullptr;
  if(target3D){
   if(target3D->parent)targetParent.reset(target3D->parent);
   if(!placementState.captured){
    RE::NiTransform reference;reference.translate=target->GetPosition();
    const auto angle=target->GetAngle();reference.rotate.SetEulerAnglesXYZ(angle.x,angle.y,angle.z);reference.scale=target->GetScale();
    if(placementState.Capture(reference,target3D->world))SKSE::log::info("Visibility: captured original world=({:.2f},{:.2f},{:.2f}) reference=({:.2f},{:.2f},{:.2f})",target3D->world.translate.x,target3D->world.translate.y,target3D->world.translate.z,reference.translate.x,reference.translate.y,reference.translate.z);
   }
   Show(target3D,true);Refresh(target3D);Show(target3D,true);
  }
  const bool renderedTarget=target3D&&target3D->parent;
  if(renderedTarget||!rebuildFurniture)DropVisual();
  else MissingFurniture(player,target,base?base->As<RE::TESFurniture>():nullptr);
  auto* root=player?player->Get3D(false):nullptr;
  for(const char* name:{"AnimObjectA","AnimObjectB"}){
   auto* slot=root?root->GetObjectByName(RE::BSFixedString(name)):nullptr;
   auto* node=slot?slot->AsNode():nullptr;if(!node)continue;
   // Include the attachment slot itself, but never its skeleton ancestors.
   Show(node,false);
   for(auto& child:node->GetChildren())if(child){++props;Show(child.get(),true);Refresh(child.get());}
  }
  DiagnosticSnapshot(player,target,target3D);
  if(!diagnosed||props!=lastProps||lastTargetLoaded!=(target3D!=nullptr)){
   SKSE::log::info("Visibility: target={:08X} targetModel={} loaded3D={} AnimObject children={} tracked={}",target?target->GetFormID():0,targetModel,target3D!=nullptr,props,saved.size());
   if(target3D)SKSE::log::info("Visibility: target root='{}' hidden={} parent={} localScale={} worldScale={}",target3D->name.c_str(),target3D->GetAppCulled(),target3D->parent!=nullptr,target3D->local.scale,target3D->world.scale);
   diagnosed=true;lastProps=props;lastTargetLoaded=target3D!=nullptr;
  }
 }
};
}

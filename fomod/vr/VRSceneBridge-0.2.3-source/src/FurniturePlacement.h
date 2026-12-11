#pragma once
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <RE/N/NiTransform.h>
namespace bridge {
// BSModelDB may return a root whose local transform already contains placement.
// Never multiply that cached root into a reference a second time. Only a live
// original's world-to-reference offset may supplement the reference transform.
struct FurniturePlacement {
 RE::NiTransform offset{};
 bool captured=false;
 static bool Valid(const RE::NiTransform& t){
  if(!std::isfinite(t.scale)||t.scale<0.0001F||!std::isfinite(t.translate.x)||!std::isfinite(t.translate.y)||!std::isfinite(t.translate.z))return false;
  for(auto& row:t.rotate.entry)for(float v:row)if(!std::isfinite(v))return false;
  const auto& a=t.rotate.entry;
  const float det=a[0][0]*(a[1][1]*a[2][2]-a[1][2]*a[2][1])-a[0][1]*(a[1][0]*a[2][2]-a[1][2]*a[2][0])+a[0][2]*(a[1][0]*a[2][1]-a[1][1]*a[2][0]);
  return std::isfinite(det)&&det>0.5F&&det<1.5F;
 }
 bool Capture(const RE::NiTransform& reference,const RE::NiTransform& original){
  if(captured||!Valid(reference)||!Valid(original)||(original.translate-reference.translate).Length()>256.0F)return false;
  offset=reference.Invert()*original;captured=true;return true;
 }
 RE::NiTransform Expected(const RE::NiTransform& reference)const{return reference*offset;}
 RE::NiTransform Local(const RE::NiTransform& parent,const RE::NiTransform& reference)const{return parent.Invert()*Expected(reference);}
 void Reset(){offset={};captured=false;}
};
}

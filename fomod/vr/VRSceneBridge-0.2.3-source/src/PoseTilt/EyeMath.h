#pragma once
#include "RotationSafety.h"
namespace eyeMath {
enum class Result { Invalid, TooFar, Unchanged, Apply };
struct Plan {tilt::V worldDelta{},parentDelta{};float distance{};};
inline Result Correction(tilt::V hmd,tilt::V target,tilt::T parent,float maxDistance,Plan& out){
 out={};
 if(!rotationSafety::finite(hmd)||!rotationSafety::finite(target)||!rotationSafety::transform(parent)||!std::isfinite(maxDistance)||maxDistance<=0)return Result::Invalid;
 out.worldDelta=target-hmd;out.distance=std::sqrt(tilt::dot(out.worldDelta,out.worldDelta));
 if(!std::isfinite(out.distance))return Result::Invalid;
 if(out.distance>maxDistance)return Result::TooFar;
 if(out.distance<.05f){out.worldDelta={};return Result::Unchanged;}
 out.parentDelta=(tilt::transpose(parent.rot)*out.worldDelta)*(1.f/parent.scale);
 return rotationSafety::finite(out.parentDelta)?Result::Apply:Result::Invalid;
}
}
namespace eyeMath {
class IdleReference {
 bool ready=false;float stable=0;tilt::V candidate{},value{};
public:
 void Reset(){*this=IdleReference{};}
 bool Ready() const{return ready;}
 tilt::V Local() const{return value;}
 void Observe(tilt::T head,tilt::T hmd,float dt,bool allowed){
  if(!allowed||!rotationSafety::transform(head)||!rotationSafety::transform(hmd)||!std::isfinite(dt)||dt<=0||(hmd.rot*tilt::V{0,0,1}).z<.8f){stable=0;return;}
  const auto d=hmd.pos-head.pos,local=tilt::inversePoint(head,hmd.pos);
  if(!rotationSafety::finite(local)||tilt::dot(d,d)>32.f*32.f){stable=0;return;}
  const auto change=local-candidate;
  if(stable==0||tilt::dot(change,change)>.25f){candidate=local;stable=dt;return;}
  candidate=candidate*.9f+local*.1f;stable+=dt;
  if(stable>=1.f){value=candidate;ready=true;}
 }
};
}

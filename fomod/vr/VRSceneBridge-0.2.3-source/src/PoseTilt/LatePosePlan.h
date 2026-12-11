#pragma once
#include "ViewFrameMath.h"
#include "RotationSafety.h"
namespace latePose {
struct Rotation {tilt::M body{},desired{},correction{};tilt::Q filtered{};float rawDegrees{};};
inline bool Plan(tilt::M currentHead,tilt::M calibration,tilt::M turn,tilt::M currentRoom,tilt::Q previous,bool starting,float dt,float smoothing,float deadzone,float maximum,Rotation& out){
 constexpr float radians=.01745329251994f;
 if(!rotationSafety::rotation(currentHead)||!rotationSafety::rotation(calibration)||!rotationSafety::rotation(turn)||!rotationSafety::rotation(currentRoom)||!rotationSafety::quaternionValid(previous)||!std::isfinite(dt)||dt<0)return false;
 out.body=rotationSafety::clean(currentHead)*calibration;
 out.desired=viewFrame::Desired(rotationSafety::clean(currentHead),calibration,turn);
 out.correction=viewFrame::Correction(out.desired,rotationSafety::clean(currentRoom));
 if(!rotationSafety::rotation(out.correction))return false;
 auto target=tilt::quaternion(out.correction);out.rawDegrees=tilt::angle(target)/radians;
 target=out.rawDegrees<deadzone?tilt::Q{}:tilt::limited(target,maximum*radians);
 const float alpha=smoothing<=0?1.f:1.f-std::exp(-dt/smoothing);
 out.filtered=starting?target:tilt::slerp(previous,target,alpha);
 return rotationSafety::quaternionValid(out.filtered);
}
}

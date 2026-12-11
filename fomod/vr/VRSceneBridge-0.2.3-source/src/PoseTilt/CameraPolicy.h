#pragma once
#include <cmath>
namespace cameraPolicy {
inline bool Tracking(double hmd,double head,double height){return hmd==1&&head==0&&height==1;}
inline bool Far(float distance,float limit){return !std::isfinite(distance)||distance>limit;}
}

#pragma once
#include "DiagnosticHistory.h"
#include "RotationSafety.h"
#include <string_view>
namespace realityGesture {
struct Decision {bool valid=false;const char* direction="";tilt::V delta{};double window{};};
inline Decision Classify(tilt::V delta,float minimum=4,float dominance=1.15f){
 Decision d;d.delta=delta;
 if(!rotationSafety::finite(delta))return d;
 const float a[3]{std::abs(delta.x),std::abs(delta.y),std::abs(delta.z)};
 int largest=0;for(int i=1;i<3;++i){if(a[i]>a[largest])largest=i;}
 float second=0;for(int i=0;i<3;++i){if(i!=largest)second=std::max(second,a[i]);}
 if(a[largest]<minimum||a[largest]<second*dominance)return d;
 d.valid=true;
 d.direction=largest==0?(delta.x>0?"Right":"Left"):largest==1?(delta.y>0?"Forward":"Back"):(delta.z>0?"Up":"Down");return d;
}
inline bool DirectionEvent(std::string_view e){
 if(!e.starts_with("SLVR_L_")&&!e.starts_with("SLVR_R_"))return false;
 e.remove_prefix(7);return e=="Up"||e=="Down"||e=="Left"||e=="Right"||e=="Forward"||e=="Back";
}
// Room-local tracking excludes authored character/world yaw and our Room transform.
// Freeze the horizontal headset basis at the beginning of the chosen window.
template<std::size_t N> Decision Resolve(const frameDiagnostic::History<N>& history,double eventTime,bool right){
 const auto* end=history.AtOrBefore(eventTime);if(!end||eventTime-end->time>.15)return {};
 for(double window:{.3,.6,.1}){
  const auto* start=history.AtOrBefore(eventTime-window);if(!start||eventTime-window-start->time>.15)continue;
  const auto tracking=tilt::transpose(start->room.rot)*start->hmd.rot;
  auto forward=tracking*tilt::V{0,1,0};forward.z=0;
  if(!rotationSafety::finite(forward)||tilt::dot(forward,forward)<.01f)continue;
  forward=tilt::unit(forward);const auto side=tilt::cross(forward,tilt::V{0,0,1});
  const auto a=(right?start->right:start->left)-start->headset;
  const auto b=(right?end->right:end->left)-end->headset;
  const auto delta=b-a;
  auto d=Classify({tilt::dot(delta,side),tilt::dot(delta,forward),delta.z});
  if(d.valid){d.window=window;return d;}
 }
 return {};
}
}

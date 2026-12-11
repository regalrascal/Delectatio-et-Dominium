#pragma once
#include "TiltMath.h"
namespace rotationSafety {
using namespace tilt;
inline bool finite(V v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)&&std::abs(v.x)<1e7f&&std::abs(v.y)<1e7f&&std::abs(v.z)<1e7f;}
inline V column(M m,int i){return {m.e[0][i],m.e[1][i],m.e[2][i]};}
inline bool rotation(M m){const auto x=column(m,0),y=column(m,1),z=column(m,2);return finite(x)&&finite(y)&&finite(z)&&std::abs(dot(x,x)-1)<0.02f&&std::abs(dot(y,y)-1)<0.02f&&std::abs(dot(z,z)-1)<0.02f&&std::abs(dot(x,y))<0.02f&&std::abs(dot(x,z))<0.02f&&std::abs(dot(y,z))<0.02f&&dot(cross(x,y),z)>0.98f;}
inline M clean(M m){const auto x=unit(column(m,0)),z=unit(cross(x,column(m,1))),y=cross(z,x);M r;const V axes[3]={x,y,z};for(int i=0;i<3;++i){r.e[0][i]=axes[i].x;r.e[1][i]=axes[i].y;r.e[2][i]=axes[i].z;}return r;}
inline bool transform(T t){return finite(t.pos)&&rotation(t.rot)&&std::isfinite(t.scale)&&t.scale>0.0001f&&t.scale<10000;}
inline bool quaternionValid(Q q){return std::isfinite(q.w)&&std::isfinite(q.x)&&std::isfinite(q.y)&&std::isfinite(q.z)&&std::abs(dot(q,q)-1)<0.02f;}
inline T stableAround(T base,V pivot,M q){auto r=around(base,pivot,q);r.rot=clean(r.rot);r.pos=base.pos+(base.rot*pivot-r.rot*pivot)*base.scale;return r;}
class MotionWatch {
 V last{};bool captured=false;
public:
 void Reset(){captured=false;}
 bool Observe(V p){if(!finite(p))return false;if(captured){const auto d=p-last;if(dot(d,d)>256.f*256.f)return false;}last=p;captured=true;return true;}
};
}

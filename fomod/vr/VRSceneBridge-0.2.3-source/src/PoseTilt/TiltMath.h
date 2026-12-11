#pragma once
#include <algorithm>
#include <cmath>
namespace tilt {
struct V { float x{},y{},z{}; };
struct M { float e[3][3]{{1,0,0},{0,1,0},{0,0,1}}; };
inline V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline V operator-(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V operator*(V a,float s){return {a.x*s,a.y*s,a.z*s};}
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline V unit(V a){const float n=std::sqrt(dot(a,a));return n>0.00001f ? a*(1/n):V{0,0,1};}
inline V operator*(M a,V b){return {a.e[0][0]*b.x+a.e[0][1]*b.y+a.e[0][2]*b.z,a.e[1][0]*b.x+a.e[1][1]*b.y+a.e[1][2]*b.z,a.e[2][0]*b.x+a.e[2][1]*b.y+a.e[2][2]*b.z};}
inline M operator*(M a,M b){M r;for(int i=0;i<3;++i)for(int j=0;j<3;++j){r.e[i][j]=0;for(int k=0;k<3;++k)r.e[i][j]+=a.e[i][k]*b.e[k][j];}return r;}
inline M transpose(M a){M r;for(int i=0;i<3;++i)for(int j=0;j<3;++j)r.e[i][j]=a.e[j][i];return r;}
inline M axisAngle(V axis,float angle){axis=unit(axis);const float c=std::cos(angle),s=std::sin(angle),t=1-c;M r;const float a[3]={axis.x,axis.y,axis.z};for(int i=0;i<3;++i)for(int j=0;j<3;++j)r.e[i][j]=(i==j?c:0)+t*a[i]*a[j];r.e[0][1]-=s*axis.z;r.e[1][0]+=s*axis.z;r.e[0][2]+=s*axis.y;r.e[2][0]-=s*axis.y;r.e[1][2]-=s*axis.x;r.e[2][1]+=s*axis.x;return r;}
inline V limitedUp(V up,float maxRadians){up=unit(up);const float angle=std::acos(std::clamp(up.z,-1.f,1.f));if(angle<=maxRadians)return up;V axis=cross({0,0,1},up);if(dot(axis,axis)<0.000001f)axis={0,1,0};return axisAngle(axis,maxRadians)*V{0,0,1};}
inline M swing(V up){up=unit(up);V axis=cross({0,0,1},up);if(dot(axis,axis)<0.000001f)return up.z<0 ? axisAngle({0,1,0},3.14159265359f):M{};return axisAngle(axis,std::acos(std::clamp(up.z,-1.f,1.f)));}
struct Q {float w{1},x{},y{},z{};};
inline float dot(Q a,Q b){return a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z;}
inline Q operator*(Q a,float t){return {a.w*t,a.x*t,a.y*t,a.z*t};}
inline Q operator+(Q a,Q b){return {a.w+b.w,a.x+b.x,a.y+b.y,a.z+b.z};}
inline Q unit(Q a){const float n=std::sqrt(dot(a,a));return n>0.000001f?a*(1/n):Q{};}
inline Q operator*(Q a,Q b){return {a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};}
inline M matrix(Q q){q=unit(q);M r;const float x=q.x,y=q.y,z=q.z,w=q.w;r.e[0][0]=1-2*(y*y+z*z);r.e[0][1]=2*(x*y-z*w);r.e[0][2]=2*(x*z+y*w);r.e[1][0]=2*(x*y+z*w);r.e[1][1]=1-2*(x*x+z*z);r.e[1][2]=2*(y*z-x*w);r.e[2][0]=2*(x*z-y*w);r.e[2][1]=2*(y*z+x*w);r.e[2][2]=1-2*(x*x+y*y);return r;}
inline Q slerp(Q a,Q b,float t){a=unit(a);b=unit(b);float d=dot(a,b);if(d<0){b=b*(-1);d=-d;}d=std::clamp(d,-1.f,1.f);if(d>0.9995f)return unit(a*(1-t)+b*t);const float angle=std::acos(d),den=std::sin(angle);return unit(a*(std::sin((1-t)*angle)/den)+b*(std::sin(t*angle)/den));}

inline Q quaternion(M m){
 Q q;const float tr=m.e[0][0]+m.e[1][1]+m.e[2][2];
 if(tr>0){const float s=std::sqrt(tr+1)*2;q={0.25f*s,(m.e[2][1]-m.e[1][2])/s,(m.e[0][2]-m.e[2][0])/s,(m.e[1][0]-m.e[0][1])/s};}
 else if(m.e[0][0]>m.e[1][1] && m.e[0][0]>m.e[2][2]){const float s=std::sqrt(1+m.e[0][0]-m.e[1][1]-m.e[2][2])*2;q={(m.e[2][1]-m.e[1][2])/s,0.25f*s,(m.e[0][1]+m.e[1][0])/s,(m.e[0][2]+m.e[2][0])/s};}
 else if(m.e[1][1]>m.e[2][2]){const float s=std::sqrt(1+m.e[1][1]-m.e[0][0]-m.e[2][2])*2;q={(m.e[0][2]-m.e[2][0])/s,(m.e[0][1]+m.e[1][0])/s,0.25f*s,(m.e[1][2]+m.e[2][1])/s};}
 else {const float s=std::sqrt(1+m.e[2][2]-m.e[0][0]-m.e[1][1])*2;q={(m.e[1][0]-m.e[0][1])/s,(m.e[0][2]+m.e[2][0])/s,(m.e[1][2]+m.e[2][1])/s,0.25f*s};}
 return unit(q);
}
inline float angle(Q q){return 2*std::acos(std::clamp(std::abs(unit(q).w),0.f,1.f));}
inline Q limited(Q q,float maxRadians){const float a=angle(q);return a>maxRadians?slerp({},q,maxRadians/a):q;}
// Absolute frame reconstruction: the calibrated local bone axes cancel bind pose.
inline M poseFrame(M boneWorld,M boneInHeading,M heading){return boneWorld*transpose(boneInHeading)*transpose(heading);}

struct T { M rot; V pos; float scale{1}; };
inline V point(T t,V p){return t.pos+(t.rot*p)*t.scale;}
inline V inversePoint(T t,V p){return (transpose(t.rot)*(p-t.pos))*(1/t.scale);}
inline T around(T base,V pivot,M q){return {base.rot*q,base.pos+(base.rot*(pivot-q*pivot))*base.scale,base.scale};}
// Remove only our rotation and its pivot translation. Preserve later translation
// changes (e.g. VRIK's HMD lock); preserve the current pivot's world position.
inline T removeOwned(T current,T before,V pivot){current.pos=current.pos+((current.rot*pivot)-(before.rot*pivot))*current.scale;current.rot=before.rot;return current;}
inline bool approxEqual(float a,float b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<0.0001f;}
inline bool approxEqual(V a,V b){return approxEqual(a.x,b.x)&&approxEqual(a.y,b.y)&&approxEqual(a.z,b.z);}
inline bool approxEqual(M a,M b){for(int i=0;i<3;++i)for(int j=0;j<3;++j)if(!approxEqual(a.e[i][j],b.e[i][j]))return false;return true;}
}

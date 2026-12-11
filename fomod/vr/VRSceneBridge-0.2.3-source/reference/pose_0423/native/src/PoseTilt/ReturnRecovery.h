#pragma once
#include "EyeMath.h"
namespace returnRecovery {
class State {
 int previous=-1;bool bridge=false;
public:
 void Reset(){previous=-1;bridge=false;}
 bool Mode(bool session,int mode){
  if(!session){Reset();return false;}
  const bool entered=previous==2&&mode==0;
  if(entered)bridge=true;
  if(mode!=0)bridge=false;
  previous=mode;return entered;
 }
 void ManualRetry(int mode){if(mode==0)bridge=true;}
 bool Allowed(bool eyeAvailable,tilt::V hmd,tilt::V head,tilt::V eye,tilt::T parent,float limit)const{
  if(!bridge||!eyeAvailable||!rotationSafety::finite(hmd)||!rotationSafety::finite(head))return false;
  const auto d=hmd-head;if(tilt::dot(d,d)>limit*limit)return false;
  eyeMath::Plan plan;
  const auto result=eyeMath::Correction(hmd,eye,parent,limit,plan);
  return result==eyeMath::Result::Apply||result==eyeMath::Result::Unchanged;
 }
};
}

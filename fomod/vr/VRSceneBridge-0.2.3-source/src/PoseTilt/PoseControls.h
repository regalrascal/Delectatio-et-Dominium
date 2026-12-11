#pragma once
namespace poseControls {
enum class Change { None, Off, On };
class Toggle {
 bool previous=false,suppressed=false;
public:
 bool Suppressed() const{return suppressed;}
 void Reset(){previous=false;suppressed=false;}
 // Called before undo attempts, including while a write is pending.
 Change Tick(bool down,bool foreground,bool session){
  const bool edge=down&&!previous;previous=down;
  if(!session){suppressed=false;return Change::None;}
  if(!edge||!foreground)return Change::None;
  suppressed=!suppressed;return suppressed?Change::Off:Change::On;
 }
};
}

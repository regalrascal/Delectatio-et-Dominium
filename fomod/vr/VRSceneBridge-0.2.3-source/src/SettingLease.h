#pragma once
#include <cmath>
namespace bridge {
// A best-effort lease: never restore over an observable external change.
struct SettingLease {
 double before{}, written{};
 bool owned{};
 static bool same(double a,double b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<0.0001;}
 void capture(double value){before=written=value;owned=std::isfinite(value);}
 template<class Read,class Write> bool set(double value,Read read,Write write){
  if(!owned)return false;
  if(!same(read(),written)){owned=false;return false;}
  write(value);written=value;return true;
 }
 template<class Read,class Write> void restore(Read read,Write write){
  if(owned&&same(read(),written))write(before);
  owned=false;
 }
};
}

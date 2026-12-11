#pragma once
#include "BridgePoseHost.h"
#include <Windows.h>
#include <atomic>
namespace ViewTurn {
inline bool enabled=true;
inline std::atomic_bool eligible{false};
inline std::atomic<float> x{},y{};
inline std::atomic<ULONGLONG> stamp{};
inline float yaw{},pitch{},speed=90;
inline std::atomic_uint64_t captured{};
inline bool MenuFree(){auto* ui=RE::UI::GetSingleton();return ui&&!ui->GameIsPaused()&&!ui->IsMenuOpen("Console")&&!ui->IsMenuOpen("Journal Menu")&&!ui->IsMenuOpen("InventoryMenu")&&!ui->IsMenuOpen("RaceSex Menu");}
inline void Reset(){eligible=false;x=0;y=0;stamp=0;yaw=pitch=0;}
struct Hook {
 static bool Thunk(RE::PlayerInputHandler* self,RE::InputEvent* e){
  const bool accepted=original(self,e);
  if(!accepted||!enabled||!eligible.load()||!e||!MenuFree())return accepted;
  auto* stick=e->AsThumbstickEvent();
  if(!stick||stick->QUserEvent()!="Look")return accepted;
  if(!std::isfinite(stick->xValue)||!std::isfinite(stick->yValue))return accepted;
  x=std::clamp(stick->xValue,-1.f,1.f);y=std::clamp(stick->yValue,-1.f,1.f);stamp=GetTickCount64();++captured;
  return false; // Only LookHandler is skipped; the event and other handlers remain untouched.
 }
 static inline REL::Relocation<decltype(Thunk)> original;
};
inline void Install(){if(!enabled)return;REL::Relocation<std::uintptr_t> vt{RE::VTABLE_LookHandler[0]};Hook::original=vt.write_vfunc(1,Hook::Thunk);logger::info("[SLP_VR_VIEW_TURN] VR LookHandler CanProcess hook installed; no trampoline allocation");}
inline tilt::M Step(float dt){
 if(!enabled||!MenuFree()||GetTickCount64()-stamp.load()>150)return tilt::axisAngle({0,0,1},yaw)*tilt::axisAngle({1,0,0},pitch);
 auto axis=[](float v){return std::abs(v)<0.2f?0.f:std::copysign((std::abs(v)-0.2f)/0.8f,v);};
 constexpr float rad=0.01745329251994f;
 yaw=std::remainder(yaw-axis(x.load())*speed*rad*dt,6.28318530718f);
 pitch=std::clamp(pitch+axis(y.load())*speed*rad*dt,-1.3962634f,1.3962634f);
 return tilt::axisAngle({0,0,1},yaw)*tilt::axisAngle({1,0,0},pitch);
}
}

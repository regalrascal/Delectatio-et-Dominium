#pragma once
#include "AnimObjectManager.h"
#include <numbers>

namespace SLVR {
inline std::array<float,7> SceneSlot(RE::Actor* actor,const RE::NiPoint3& xyz,float yawRadians)
{
    // Read the same base*skeleton scale as P+ Scale::GetScale. Never change
    // actor scale, VRIK calibration, physical player position, or camera state.
    const auto* npc=actor->GetNodeByName("NPC");
    const auto scale=actor->GetScale()*(npc ? npc->local.scale : 1.0f);
    return {xyz.x,xyz.y,xyz.z,0,0,yawRadians*(180.0f/std::numbers::pi_v<float>),scale};
}
inline void UpdatePlayerPlacement(RE::Actor* actor,const RE::NiPoint3& xyz,float yaw)
{
    if(REL::Module::IsVR() && actor && actor->IsPlayerRef())
        AnimObjectManager::GetSingleton().QueueUpdatePlacement(actor,SceneSlot(actor,xyz,yaw));
}
inline void ApplyPlayerEvent(RE::Actor* actor,const RE::BSFixedString& event,const RE::NiPoint3& xyz,float yaw)
{
    if(REL::Module::IsVR() && actor && actor->IsPlayerRef())
        AnimObjectManager::GetSingleton().QueueApplyAt(actor,event.c_str(),SceneSlot(actor,xyz,yaw));
}
inline void ClearPlayer(RE::Actor* actor)
{
    if(REL::Module::IsVR() && actor && actor->IsPlayerRef())
        AnimObjectManager::GetSingleton().QueueClear(actor);
}
}

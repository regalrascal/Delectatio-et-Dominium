#pragma once
#include <cstdint>
#include <RE/Skyrim.h>
namespace probe {
// ABI prefix of adamhynek/higgs IHiggsInterface001, revision 1.
// No virtual destructor: its addition would shift every slot.
struct HiggsAPI {
 virtual unsigned int GetBuildNumber()=0;
 using RefCallback=void(*)(bool,RE::TESObjectREFR*);
 using FormCallback=void(*)(bool,RE::TESForm*);
 virtual void AddPulledCallback(RefCallback)=0;
 virtual void AddGrabbedCallback(RefCallback)=0;
 virtual void AddDroppedCallback(RefCallback)=0;
 virtual void AddStashedCallback(FormCallback)=0;
 virtual void AddConsumedCallback(FormCallback)=0;
 virtual void AddCollisionCallback(void(*)(bool,float,float))=0;
 virtual void GrabObject(RE::TESObjectREFR*,bool)=0;
 virtual RE::TESObjectREFR* GetGrabbedObject(bool)=0;
 virtual bool IsHandInGrabbableState(bool)=0;
 virtual void DisableHand(bool)=0;
 virtual void EnableHand(bool)=0;
 virtual bool IsDisabled(bool)=0;
 virtual void DisableWeaponCollision(bool)=0;
 virtual void EnableWeaponCollision(bool)=0;
 virtual bool IsWeaponCollisionDisabled(bool)=0;
 virtual bool IsTwoHanding()=0;
 virtual void AddStartTwoHandingCallback(void(*)())=0;
 virtual void AddStopTwoHandingCallback(void(*)())=0;
 virtual bool CanGrabObject(bool)=0;
 enum class Comparison : std::uint8_t { Continue,Collide,Ignore };
 virtual void AddCollisionFilterComparisonCallback(Comparison(*)(void*,std::uint32_t,std::uint32_t))=0;
 virtual void AddPrePhysicsStepCallback(void(*)(void*))=0;
 virtual std::uint64_t GetHiggsLayerBitfield()=0;
 virtual void SetHiggsLayerBitfield(std::uint64_t)=0;
 virtual RE::NiObject* GetHandRigidBody(bool)=0;
 virtual RE::NiObject* GetWeaponRigidBody(bool)=0;
 virtual RE::NiObject* GetGrabbedRigidBody(bool)=0;
 virtual void ForceWeaponCollisionEnabled(bool)=0;
 virtual bool IsHoldingObject(bool)=0;
 virtual void GetFingerValues(bool,float[5])=0;
 using Callback=void(*)();
 virtual void AddPreVrikPreHiggsCallback(Callback)=0;
 virtual void AddPreVrikPostHiggsCallback(Callback)=0;
 virtual void AddPostVrikPreHiggsCallback(Callback)=0;
 virtual void AddPostVrikPostHiggsCallback(Callback)=0;
};
}

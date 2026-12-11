#pragma once
#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <Windows.h>
#include <atomic>
#include <algorithm>
#include <format>
#include "vrikinterface001.h"
namespace logger=SKSE::log;
namespace BridgePoseHost {
inline vrikPluginApi::IVrikInterface001* api=nullptr;
inline std::atomic_bool session=false,blocked=true,recoveryRequested=false;
inline bool(*frameworkBusy)()=nullptr;
inline bool FrameworkBusy(){return frameworkBusy&&frameworkBusy();}
inline bool Session(){return session.load()&&!blocked.load()&&!FrameworkBusy();}
// Bridge has no P+ POV controller: use its owned HMD-lock setting as the mode.
inline int Mode(){return api&&api->getSettingDouble("lockHmdToBody")==1?0:2;}
inline bool RequestRecovery(){if(!Session())return false;recoveryRequested=true;return true;}
}

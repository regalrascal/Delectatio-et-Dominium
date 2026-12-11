#pragma once
namespace BridgePoseTilt {
void Acquire();
void OnLoadBoundary(bool ready);
void OnSessionEnd();
void OnAlignment();
bool WantsAnimationHead();
}

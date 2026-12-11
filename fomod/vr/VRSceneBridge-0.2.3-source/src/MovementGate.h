#pragma once
namespace bridge {
inline bool blockMovement(bool session,bool loaded,bool suspended,bool scene,bool paused){
 return session && loaded && !suspended && !scene && !paused;
}
// Handler-local gating leaves the original event chain intact for QTE/UI/plugins.
template<class Original> bool engineCanProcess(bool blocked,Original original){
 return blocked?false:original();
}
// Keep camera/look, running, and all unrelated fields intact. Do not restore
// old motion when releasing: the next real input should decide movement.
template<class Data> void clearMovement(Data& data){
 data.moveInputVec.x=0;data.moveInputVec.y=0;
 data.prevMoveVec.x=0;data.prevMoveVec.y=0;
 data.autoMove=false;
}
}

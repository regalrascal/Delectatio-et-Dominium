#include "BridgePoseHost.h"
#include "PoseTilt.h"
#include "TiltMath.h"
#include "RotationSafety.h"
#include "HeadVisibility.h"
#include "ViewTurn.h"
#include "ViewFrameMath.h"
#include "CameraPolicy.h"
#include "OwnedRotation.h"
#include "PositionStability.h"
#include "EyeMath.h"
#include "EyeAnchor.h"
#include "PoseControls.h"
#include "TrackingGate.h"
#include "DiagnosticHistory.h"
#include "RealityGesture.h"
#include "ReturnRecovery.h"
#include "SkinDiagnostics.h"
#include "LatePosePlan.h"
#include <mutex>
#include <array>
#include "ProbeHiggsAPI.h"
#include <Windows.h>
#include <chrono>
#include <cstdlib>
#include <deque>

namespace BridgePoseTilt {
namespace {
using Clock=std::chrono::steady_clock;
constexpr char ini[]="Data\\SKSE\\Plugins\\VRSceneBridge.ini";
constexpr float radians=0.01745329251994f;
bool animationHead=true;
bool enabled=true,loaded=false,installed=false,active=false,calibrated=false,rotationConflict=false,warningPrinted=false;
poseControls::Toggle controls;
float maxDegrees=180,smoothSeconds=0.25f,deadzoneDegrees=8;
RE::NiPointer<RE::NiAVObject> referenceBone;
RE::NiPointer<RE::NiNode> room;
tilt::V pivot{};
tilt::M referenceFrame{};
tilt::Q filteredRotation{};
bool pending=false,logFrame=false;
std::atomic_uint64_t gestureCount{};
tilt::T before{},written{};
Clock::time_point previous{},nextLog{},nextRecovery{};
std::atomic_bool realignRequested{};
std::uint64_t preVrikUndos{};
float maxHeadDistance=64;
int toggleKey=VK_F7;
std::uint64_t frameSerial{};
Clock::time_point nextTrace{};
bool traceFrame=false;
bool detailedTrace=false;
positionStability::State positionState;
positionStability::Config positionConfig;
float frameDt=.011f;
bool alignEyes=true;
float maxEyeCorrection=32;
float returnEyeLimit=128;
bool realityGestures=true,useEyeBindFrame=true;
returnRecovery::State returnState;
bool referenceFromBind=false;
Clock::time_point nextStabilityLog{};
Clock::time_point nextPairLog{};
std::uint64_t trackingResetRemovals{};
trackingGate::State trackingGateState;
Clock::time_point nextForeignLog{};
std::uint64_t genuineLargeTranslations{};
std::deque<std::string> traceHistory;
rotationSafety::MotionWatch motion;
ownedRotation::Write owned;

bool trackingRecoveryRequested=false;
Clock::time_point nextUndoLog{};
ownedRotation::Result lastUndoResult=ownedRotation::Result::None;
std::uint64_t applies{},restores{},externalTranslations{},conflicts{};
tilt::V Read(RE::NiPoint3 p){return {p.x,p.y,p.z};}
tilt::T Read(const RE::NiTransform& t){tilt::T r;r.pos=Read(t.translate);r.scale=t.scale;for(int i=0;i<3;++i)for(int j=0;j<3;++j)r.rot.e[i][j]=t.rotate.entry[i][j];return r;}
void Write(RE::NiTransform& dst,const tilt::T& t){dst.translate={t.pos.x,t.pos.y,t.pos.z};dst.scale=t.scale;for(int i=0;i<3;++i)for(int j=0;j<3;++j)dst.rotate.entry[i][j]=t.rot.e[i][j];}
void Update(RE::NiNode* n){RE::NiUpdateData data{};n->Update(data);}
bool Descendant(RE::NiAVObject* node,RE::NiAVObject* root){for(int i=0;node&&i<64;++i,node=node->parent)if(node==root)return true;return false;}
bool Reject(const char* phase){
 if(!rotationConflict)logger::error("[BridgePose_POSE_GUARD] reject phase={}; invalid/nonorthogonal transform or excessive motion; suspend tilt until scene ends or authored realignment; no cached absolute-coordinate restore",phase);
 rotationConflict=true;return false;
}
bool Valid(const char* name,tilt::T t){
 if(rotationSafety::transform(t))return true;
 if(!rotationConflict)logger::error("[BridgePose_POSE_GUARD] input={} xyz={},{},{} scale={} rotation_rows=[{},{},{};{},{},{};{},{},{}]",name,t.pos.x,t.pos.y,t.pos.z,t.scale,t.rot.e[0][0],t.rot.e[0][1],t.rot.e[0][2],t.rot.e[1][0],t.rot.e[1][1],t.rot.e[1][2],t.rot.e[2][0],t.rot.e[2][1],t.rot.e[2][2]);
 return false;
}
// Compose current local tracking transforms instead of trusting cached world
// matrices which another update phase may not have refreshed yet.
bool LivePivot(RE::NiAVObject* hmd,RE::NiNode* root,tilt::V& result){
 result={};auto* node=hmd;
 for(int i=0;node&&node!=root&&i<64;++i,node=node->parent){
  const auto local=Read(node->local);if(!rotationSafety::transform(local))return false;
  result=tilt::point(local,result);
  if(node->parent==root)return rotationSafety::finite(result);
 }
 return false;
}
// Diagnostic records never participate in camera/gesture decisions.
struct DiagnosticEvent {std::array<char,80> name{};double time{};float presses{};};
std::mutex diagnosticMutex;
std::array<DiagnosticEvent,16> diagnosticEvents{};
std::size_t diagnosticEventCount{};
std::uint64_t diagnosticDropped{};
frameDiagnostic::History<> diagnosticHistory;
std::mutex handHistoryMutex;
struct GestureAnswer {std::string original,resolved;double time{};float presses{};};
std::array<GestureAnswer,16> gestureAnswers{};std::size_t gestureAnswerNext{};
bool diagnosticFrame=false;
std::uint64_t referenceSerial{},referenceCaptureFrame{};
double referenceCaptureTime{};
tilt::T referenceHead{},referenceRoom{},referenceHmd{};
struct DiagnosticView {double time{};tilt::M hmd{};bool valid=false;} diagnosticView;
double DiagnosticTime(){return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();}
void DiagnosticQueue(const char* name,float presses){
 if(realityGestures&&realityGesture::DirectionEvent(name)){
  const auto now=DiagnosticTime();std::scoped_lock handGuard(handHistoryMutex);
  const auto result=realityGesture::Resolve(diagnosticHistory,now,name[5]=='R');
  const std::string resolved=result.valid?std::string(name,7)+result.direction:name;
  gestureAnswers[gestureAnswerNext]={name,resolved,now,presses};gestureAnswerNext=(gestureAnswerNext+1)%gestureAnswers.size();
  logger::info("[BridgePose_REALITY_GESTURE] received={} resolved={} confident={} reality_xyz={},{},{} window_ms={}; gravity_up=true start_horizontal_HMD_basis=true; receipt_window_not_hardware_start=true",name,resolved,result.valid,result.delta.x,result.delta.y,result.delta.z,result.window*1000);
 }

 DiagnosticEvent e;e.time=DiagnosticTime();e.presses=presses;
 const auto length=std::min(std::char_traits<char>::length(name),e.name.size()-1);
 std::copy_n(name,length,e.name.data());
 std::scoped_lock guard(diagnosticMutex);
 if(diagnosticEventCount<diagnosticEvents.size())diagnosticEvents[diagnosticEventCount++]=e;
 else ++diagnosticDropped;
}
void DiagnosticReset(){
 {std::scoped_lock handGuard(handHistoryMutex);diagnosticHistory.Clear();gestureAnswers={};gestureAnswerNext=0;}
 diagnosticView={};referenceSerial=referenceCaptureFrame=0;referenceCaptureTime=0;
 std::scoped_lock guard(diagnosticMutex);diagnosticEventCount=0;diagnosticDropped=0;
}
void DiagnosticGestureSamples(RE::PlayerCharacter* player,bool undoReady){
 std::scoped_lock handGuard(handHistoryMutex);
 const double now=DiagnosticTime();
 auto* n=player?player->GetVRNodeData():nullptr;
 if(undoReady&&n&&n->RoomNode&&n->HmdNode&&n->LeftWandNode&&n->RightWandNode){
  frameDiagnostic::Sample sample;sample.time=now;sample.frame=frameSerial;
  sample.room=Read(n->RoomNode->world);sample.hmd=Read(n->HmdNode->world);
  if(rotationSafety::transform(sample.room)&&rotationSafety::transform(sample.hmd)&&
    LivePivot(n->LeftWandNode.get(),n->RoomNode.get(),sample.left)&&LivePivot(n->RightWandNode.get(),n->RoomNode.get(),sample.right)&&LivePivot(n->HmdNode.get(),n->RoomNode.get(),sample.headset))diagnosticHistory.Push(sample);
 }
 std::array<DiagnosticEvent,16> events{};std::size_t count;std::uint64_t dropped;
 {std::scoped_lock guard(diagnosticMutex);count=diagnosticEventCount;events=diagnosticEvents;diagnosticEventCount=0;dropped=diagnosticDropped;diagnosticDropped=0;}
 diagnosticFrame=count!=0;
 if(dropped)logger::warn("[BridgePose_GESTURE_MOTION] dropped={} bounded_queue=16",dropped);
 for(std::size_t i=0;i<count;++i){
  const auto& e=events[i];const auto* end=diagnosticHistory.AtOrBefore(e.time);
  const bool viewValid=diagnosticView.valid&&diagnosticView.time<=e.time&&e.time-diagnosticView.time<=.15;
  logger::info("[BridgePose_GESTURE_MOTION] event={} presses={} event_time={} drain_delay_ms={} frame={} mode={} undo_ready={} sample_available={} corrected_view_available={} view_age_ms={}; callback does not read nodes; windows are receipt-relative, NOT VRIK classifier boundaries",e.name.data(),e.presses,e.time,(now-e.time)*1000,frameSerial,BridgePoseHost::Mode(),undoReady,end!=nullptr,viewValid,diagnosticView.valid?(e.time-diagnosticView.time)*1000:-1);
  if(!end)continue;
  for(double window:{.1,.3,.6}){
   const auto* start=diagnosticHistory.AtOrBefore(e.time-window);
   if(!start)continue;
   const bool fresh=e.time-end->time<=.15&&e.time-window-start->time<=.15;
   for(int hand=0;hand<2;++hand){
    const auto a=hand?start->right:start->left,b=hand?end->right:end->left;
    const auto delta=b-a,relative=(b-end->headset)-(a-start->headset);
    const auto view=viewValid?frameDiagnostic::ViewDisplacement(relative,end->room.rot,diagnosticView.hmd):tilt::V{};
    logger::info("[BridgePose_GESTURE_WINDOW] event={} hand={} window_ms={} fresh={} frames={}:{} sample_age_ms={} raw_room_delta={},{},{} hmd_relative_room_delta={},{},{} corrected_hmd_axes={},{},{} raw_dominant={} view_dominant={}; axes=Xright_Yforward_Zup; view_valid={}; diagnostic_projection_only=true",e.name.data(),hand?"R":"L",window*1000,fresh,start->frame,end->frame,(e.time-end->time)*1000,delta.x,delta.y,delta.z,relative.x,relative.y,relative.z,view.x,view.y,view.z,frameDiagnostic::Axis(relative),viewValid?frameDiagnostic::Axis(view):"unavailable",viewValid);
   }
  }
 }
}
void DiagnosticTransform(const char* phase,const char* name,tilt::T t,tilt::T head,bool eyeAvailable,tilt::V eye){
 const auto q=tilt::quaternion(t.rot);const auto local=tilt::inversePoint(head,t.pos),delta=t.pos-eye;
 const auto f=t.rot*tilt::V{0,1,0},up=t.rot*tilt::V{0,0,1};
 logger::info("[BridgePose_FRAME_NODE] frame={} phase={} node={} valid={} world={},{},{} q_wxyz={},{},{},{} scale={} head_local={},{},{} forward={},{},{} up={},{},{} eye_available={} from_eye={},{},{}",frameSerial,phase,name,rotationSafety::transform(t),t.pos.x,t.pos.y,t.pos.z,q.w,q.x,q.y,q.z,t.scale,local.x,local.y,local.z,f.x,f.y,f.z,up.x,up.y,up.z,eyeAvailable,delta.x,delta.y,delta.z);
}
RE::NiCamera* DiagnosticCamera(RE::NiAVObject* object,int depth,int& budget){
 if(!object||depth>12||--budget<0)return nullptr;
 if(auto* camera=netimmerse_cast<RE::NiCamera*>(object))return camera;
 auto* node=object->AsNode();if(!node)return nullptr;
 for(auto& child:node->GetChildren()){if(budget<=0)break;if(auto* camera=DiagnosticCamera(child.get(),depth+1,budget))return camera;}
 return nullptr;
}
void DiagnosticSnapshot(const char* phase,RE::PlayerCharacter* player){
 if((!traceFrame&&!diagnosticFrame)||(!BridgePoseHost::Session()&&!owned.Pending()))return;
 auto* n=player?player->GetVRNodeData():nullptr;auto* h=player&&player->Get3D(false)?player->Get3D(false)->GetObjectByName("NPC Head [Head]"):nullptr;
 if(!n||!n->RoomNode||!n->HmdNode||!h)return;
 const auto head=Read(h->world),rawRoom=Read(n->RoomNode->world);
 tilt::V eye{};const char* source="unavailable";const bool available=EyeAnchor::Resolve(eye,source);
 logger::info("[BridgePose_FRAME_DIAG] frame={} phase={} mode={} active={} owned={} calibration_updates={} reference_frame={} reference_age_ms={} eye_source={} eye_available={} eye_world={},{},{} yaw={} pitch={}; scene_nodes_not_final_compositor=true",frameSerial,phase,BridgePoseHost::Mode(),active,owned.Pending(),referenceSerial,referenceCaptureFrame,(DiagnosticTime()-referenceCaptureTime)*1000,source,available,eye.x,eye.y,eye.z,ViewTurn::yaw/radians,ViewTurn::pitch/radians);
 DiagnosticTransform(phase,"Head",head,head,available,eye);
 DiagnosticTransform(phase,"HMD_cached",Read(n->HmdNode->world),head,available,eye);
 DiagnosticTransform(phase,"Room_world",rawRoom,head,available,eye);
 DiagnosticTransform(phase,"Room_local",Read(n->RoomNode->local),tilt::T{},false,{});
 tilt::V lp{};if(LivePivot(n->HmdNode.get(),n->RoomNode.get(),lp)){
  const auto derived=tilt::point(rawRoom,lp),cached=Read(n->HmdNode->world.translate),delta=cached-derived;
  logger::info("[BridgePose_FRAME_CHAIN] frame={} phase={} local_hmd={},{},{} derived_hmd={},{},{} cached_minus_derived={},{},{}",frameSerial,phase,lp.x,lp.y,lp.z,derived.x,derived.y,derived.z,delta.x,delta.y,delta.z);
 }
 auto* camera=RE::PlayerCamera::GetSingleton();auto* root=camera?camera->cameraRoot.get():nullptr;
 if(root){
  DiagnosticTransform(phase,"PlayerCamera_root",Read(root->world),head,available,eye);
  int budget=32;auto* view=DiagnosticCamera(root,0,budget);
  if(view){
   DiagnosticTransform(phase,"NiCamera_cached",Read(view->world),head,available,eye);
   const auto& m=view->GetVRRuntimeData().worldToCam;
   logger::info("[BridgePose_CAMERA_MATRIX] frame={} phase={} raw_world_to_camera_rows=[{},{},{},{};{},{},{},{};{},{},{},{};{},{},{},{}]; cached_at_HIGGS_callback=true; no_stereo_eye_or_compositor_inference=true",frameSerial,phase,m[0][0],m[0][1],m[0][2],m[0][3],m[1][0],m[1][1],m[1][2],m[1][3],m[2][0],m[2][1],m[2][2],m[2][3],m[3][0],m[3][1],m[3][2],m[3][3]);
  }else logger::info("[BridgePose_CAMERA_MATRIX] frame={} phase={} camera_not_found bounded_nodes=32",frameSerial,phase);
 }
 DiagnosticTransform(phase,"reference_idle_Head",referenceHead,tilt::T{},false,{});
 DiagnosticTransform(phase,"reference_idle_Room",referenceRoom,tilt::T{},false,{});
 DiagnosticTransform(phase,"reference_idle_HMD",referenceHmd,tilt::T{},false,{});
 const auto c=tilt::quaternion(referenceFrame),f=filteredRotation;
 logger::info("[BridgePose_REFERENCE] frame={} phase={} calibrated={} C_wxyz={},{},{},{} filtered_wxyz={},{},{},{} reference_room_up={},{},{} reference_head_up={},{},{} reference_hmd_forward={},{},{}",frameSerial,phase,calibrated,c.w,c.x,c.y,c.z,f.w,f.x,f.y,f.z,referenceRoom.rot.e[0][2],referenceRoom.rot.e[1][2],referenceRoom.rot.e[2][2],referenceHead.rot.e[0][2],referenceHead.rot.e[1][2],referenceHead.rot.e[2][2],referenceHmd.rot.e[0][1],referenceHmd.rot.e[1][1],referenceHmd.rot.e[2][1]);
}
void Trace(const char* phase,RE::PlayerCharacter* player,bool force=false){
 SkinDiagnostics::Snapshot(phase,frameSerial,player,(traceFrame||diagnosticFrame)&&(BridgePoseHost::Session()||owned.Pending()));
 DiagnosticSnapshot(phase,player);
 if(!force&&!traceFrame&&!detailedTrace)return;

 auto* nodes=player?player->GetVRNodeData():nullptr;
 auto* root3d=player?player->Get3D(false):nullptr;
 auto* head=root3d?root3d->GetObjectByName("NPC Head [Head]"):nullptr;
 if(!nodes||!nodes->RoomNode||!nodes->HmdNode||!head)return;
 const auto rw=Read(nodes->RoomNode->world),rl=Read(nodes->RoomNode->local),hm=Read(nodes->HmdNode->world),hd=Read(head->world);
 tilt::V lp{};const bool live=LivePivot(nodes->HmdNode.get(),nodes->RoomNode.get(),lp);
 const auto derived=tilt::point(rw,lp);const auto delta=hm.pos-hd.pos;
 const auto line=std::format("[BridgePose_PHASE] frame={} phase={} owned={} live_valid={} room_local={},{},{} room_world={},{},{} hmd_cached={},{},{} hmd_local={},{},{} hmd_derived={},{},{} head={},{},{} distance={}",frameSerial,phase,owned.Pending(),live,rl.pos.x,rl.pos.y,rl.pos.z,rw.pos.x,rw.pos.y,rw.pos.z,hm.pos.x,hm.pos.y,hm.pos.z,lp.x,lp.y,lp.z,derived.x,derived.y,derived.z,hd.pos.x,hd.pos.y,hd.pos.z,std::sqrt(tilt::dot(delta,delta)));
 traceHistory.push_back(line);if(traceHistory.size()>32)traceHistory.pop_front();
 if(force){for(const auto& sample:traceHistory)logger::info("{}",sample);traceHistory.clear();}
 else if(traceFrame)logger::info("{}",line);
}
bool Undo(){
 if(!owned.Pending())return true;
 if(!room)return false; // Never pretend that an owned write was removed.
 const auto current=Read(room->local);tilt::T restore;
 auto* player=RE::PlayerCharacter::GetSingleton();
 auto* nodes=player?player->GetVRNodeData():nullptr;
 tilt::V livePivot{};
 if(!nodes||nodes->RoomNode.get()!=room.get()||!nodes->HmdNode||!LivePivot(nodes->HmdNode.get(),room.get(),livePivot))return false;
 Trace("undo_before",player);
 const auto parent=room->parent?Read(room->parent->world):tilt::T{};
 if(!rotationSafety::transform(parent))return false;
 ownedRotation::Removal removal;
 const auto evidence=owned.Inspect(current,livePivot);
 const auto result=owned.PlanTracked(current,livePivot,restore,&removal);
 if(result!=ownedRotation::Result::Ready){
  const auto now=Clock::now();
  if(now>=nextUndoLog||result!=lastUndoResult){
   logger::warn("[BridgePose_POSE_UNDO] deferred pending=true reason={} current_xyz={},{},{} live_tracking={},{},{} saved_reset_error={} live_reset_error={} previous_reset_error={} own_rotation={} original_rotation={}; retain original write and RoomNode; no new tilt writes",static_cast<int>(result),current.pos.x,current.pos.y,current.pos.z,livePivot.x,livePivot.y,livePivot.z,evidence.savedReset,evidence.liveReset,evidence.previousReset,evidence.ownRotation,evidence.originalRotation);
   nextUndoLog=now+std::chrono::seconds(3);lastUndoResult=result;
  }
  return false;
 }
 // For a known tracking reset, the tilted HMD has already been displaced.
 // Restore orientation without the removed pivot offset; validate the resulting
 // position against the candidate, not the already-displaced input position.
 const auto expected=tilt::point(parent,tilt::point(restore,livePivot));
 if(removal!=ownedRotation::Removal::PreserveLive){
  ++trackingResetRemovals;
  const auto now=Clock::now();if(now>=nextPairLog){
   logger::info("[BridgePose_PAIRED_UNDO] mode={} count={} current_local={},{},{} restored_local={},{},{} saved_reset_error={} live_reset_error={} previous_reset_error={}; tracking translation reset detected; no double subtraction",static_cast<int>(removal),trackingResetRemovals,current.pos.x,current.pos.y,current.pos.z,restore.pos.x,restore.pos.y,restore.pos.z,evidence.savedReset,evidence.liveReset,evidence.previousReset);
   nextPairLog=now+std::chrono::seconds(1);
  }
 }
 const auto foreign=current.pos-written.pos;
 if(!tilt::approxEqual(current.pos,written.pos))++externalTranslations;
 if(removal==ownedRotation::Removal::PreserveLive&&rotationSafety::finite(foreign)&&tilt::dot(foreign,foreign)>256.f*256.f){
  ++genuineLargeTranslations;const auto now=Clock::now();
  if(now>=nextForeignLog){
   logger::info("[BridgePose_POSE_UNDO] unclassified_large_translation={},{},{} count={}; live-pivot preservation; known tracking resets excluded",foreign.x,foreign.y,foreign.z,genuineLargeTranslations);
   nextForeignLog=now+std::chrono::seconds(3);
  }
 }
 Write(room->local,restore);owned.Commit();Update(room.get());++restores;
 Trace("undo_after",player);
 const auto output=Read(nodes->HmdNode->world.translate);const auto error=output-expected;
 if(!rotationSafety::finite(error)||tilt::dot(error,error)>1.f){
  Trace("undo_pivot_error",player,true);Reject("undo_live_HMD_shift");return false;
 }
 if(lastUndoResult!=ownedRotation::Result::None)logger::info("[BridgePose_POSE_UNDO] deferred removal completed pending=false");
 lastUndoResult=ownedRotation::Result::None;
 return true;
}
void Stop(const char* reason,bool tryUndo=true){
 const bool wasActive=active;active=false;ViewTurn::Reset();if(tryUndo)Undo();
 if(!owned.Pending())room.reset(); // Failed removal retains the context for a later attempt.
 filteredRotation={};pending=false;motion.Reset();
 if(wasActive)logger::info("[BridgePose_POSE] STOP {} applies={} restores={} external_translations={} undo_pending={}",reason,applies,restores,externalTranslations,owned.Pending());
}
void RetireContext(const char* reason){
 if(owned.Pending())logger::warn("[BridgePose_POSE_UNDO] retire context={} pending record discarded only because old RoomNode/load generation is retired; no coordinate write",reason);
 owned.Discard();room.reset();lastUndoResult=ownedRotation::Result::None;
}
RE::NiAVObject* Bone(RE::PlayerCharacter* player){
 auto* root=player->Get3D(false);
 if(!root)return nullptr;
 auto* b=root->GetObjectByName("NPC Head [Head]");
 return b;
}
bool Foreground(){DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);return pid==GetCurrentProcessId();}
float Setting(const char* key,float fallback,float lo,float hi){char text[64]{};const auto def=std::to_string(fallback);GetPrivateProfileStringA("PoseTilt",key,def.c_str(),text,sizeof(text),ini);const float v=std::strtof(text,nullptr);return std::isfinite(v)?std::clamp(v,lo,hi):fallback;}
bool TrackingReady(){return BridgePoseHost::api&&cameraPolicy::Tracking(BridgePoseHost::api->getSettingDouble("lockHmdToBody"),animationHead?BridgePoseHost::api->getSettingDouble("enableHead"):0,BridgePoseHost::api->getSettingDouble("lockHeightToBody"));}
bool Recover(const char* reason,float distance=0){
 if(trackingRecoveryRequested)return false;
 const auto now=Clock::now();if(now<nextRecovery)return false;nextRecovery=now+std::chrono::seconds(3);trackingRecoveryRequested=true;
 logger::warn("[BridgePose_CAMERA_RECOVER] reason={} distance={} fixed_first_person=true; suspend render rotation and request owner-scoped VRIK realignment; no absolute coordinate injection",reason,distance);
 return BridgePoseHost::RequestRecovery();
}
void Pre(){
 pending=false;logFrame=false;diagnosticFrame=false;
 ++frameSerial;const auto now=Clock::now();traceFrame=now>=nextTrace;
 if(traceFrame)nextTrace=now+std::chrono::seconds(1);
 const float dt=previous.time_since_epoch().count()?std::clamp(std::chrono::duration<float>(now-previous).count(),0.f,0.1f):0.011f;previous=now;frameDt=dt;
 auto* player=RE::PlayerCharacter::GetSingleton();auto* ui=RE::UI::GetSingleton();
 const bool inSession=BridgePoseHost::Session();
 if(returnState.Mode(inSession,BridgePoseHost::Mode())){
  positionState.ManualRetry();trackingGateState.Reset();trackingRecoveryRequested=false;nextRecovery={};
  logger::info("[BridgePose_RETURN] 2->0; bounded relative eye alignment eligible max={} after stable tracking; no physical player teleport",returnEyeLimit);
 }
 const auto change=controls.Tick((GetAsyncKeyState(toggleKey)&0x8000)!=0,Foreground(),inSession);
 if(change!=poseControls::Change::None){
  if(change==poseControls::Change::On){positionState.ManualRetry();trackingGateState.Reset();returnState.ManualRetry(BridgePoseHost::Mode());trackingRecoveryRequested=false;nextRecovery={};rotationConflict=false;}
  logger::info("[BridgePose_POSE_CONTROL] key_vk={} state={} pending_undo={} queued_alignment={}; control processed before undo",toggleKey,controls.Suppressed()?"OFF":"ON",owned.Pending(),realignRequested.load());
 }
 HeadVisibility::Tick(player,enabled&&loaded&&inSession&&BridgePoseHost::Mode()==0);
 ViewTurn::eligible=false;
 if(!inSession){trackingGateState.Reset();rotationConflict=false;positionState.Reset();trackingRecoveryRequested=false;}
 Trace("pre_before_undo",player);
 auto* initialNodes=player?player->GetVRNodeData():nullptr;
 if(owned.Pending()&&room&&initialNodes&&initialNodes->RoomNode&&initialNodes->RoomNode.get()!=room.get()){
  Stop("RoomNode replaced",false);RetireContext("RoomNode replaced");
 }
 if(owned.Pending())++preVrikUndos;
 const bool undoReady=Undo();
 DiagnosticGestureSamples(player,undoReady);
 // Lifecycle processing is independent of successful undo. Stop retains the
 // ownership record and RoomNode when pending; next callbacks keep retrying.
 if(!enabled || !loaded || !player || !player->Is3DLoaded() || player->IsDead() || !ui || ui->GameIsPaused() || !Foreground()){
  trackingGateState.Reset();positionState.Transition();Stop("disabled/paused/dead/unloaded/background",false);return;
 }
 if(!inSession){Stop("session ended",false);if(!undoReady)return;}
 if(controls.Suppressed()){trackingGateState.Reset();positionState.Transition();Stop("configured toggle OFF; cleanup continues",false);return;}
 if(inSession&&BridgePoseHost::Mode()!=0){trackingGateState.Reset();positionState.Transition();Stop("third person; cleanup continues",false);return;}
 if(!undoReady){positionState.Transition();Stop("owned rotation removal deferred; controls remain active",false);return;}
 // Never consume alignment while an old write is unresolved.
 if(realignRequested.exchange(false)){
  Stop("authored camera realignment; wait for position stability",false);
  rotationConflict=false;positionState.Alignment();trackingGateState.Reset();motion.Reset();nextLog={};
 }
 auto* nodes=player->GetVRNodeData();auto* bone=Bone(player);
 if(!nodes || !nodes->RoomNode || !nodes->HmdNode || !nodes->LeftWandNode || !nodes->RightWandNode || !bone){Stop("required nodes missing");return;}
 Trace("pre_after_undo",player);

 if(alignEyes)EyeAnchor::Tick(player,bone,Read(nodes->HmdNode->world),dt,inSession||(BridgePoseHost::Session()||BridgePoseHost::FrameworkBusy()));
 tilt::M bindFrame{};const bool haveBind=useEyeBindFrame&&EyeAnchor::BindFrame(bindFrame);
 if(haveBind){
  if(!referenceFromBind||referenceBone.get()!=bone)logger::info("[BridgePose_BIND_FRAME] source=eye_skin_bind bone={}; idle HMD/IK posture excluded; optical mesh axes not guaranteed",bone->name.c_str());
  referenceFrame=bindFrame;referenceFromBind=true;referenceBone=RE::NiPointer<RE::NiAVObject>(bone);calibrated=true;
 }else referenceFromBind=false;
 if(!inSession){
  Stop("session ended");
  // Do not calibrate against an animated skeleton during a transient faction-rank gap.
  if((BridgePoseHost::Session()||BridgePoseHost::FrameworkBusy()))return;
  if(Descendant(bone,nodes->RoomNode.get()))return;
  const auto rootFrame=Read(nodes->RoomNode->world),boneFrame=Read(bone->world);
  if(!rotationSafety::transform(rootFrame)||!rotationSafety::transform(boneFrame))return;
  if(!haveBind)referenceFrame=viewFrame::Calibrate(rotationSafety::clean(boneFrame.rot),rotationSafety::clean(rootFrame.rot));
  ++referenceSerial;referenceCaptureFrame=frameSerial;referenceCaptureTime=DiagnosticTime();referenceHead=boneFrame;referenceRoom=rootFrame;referenceHmd=Read(nodes->HmdNode->world);
  if(traceFrame){const auto c=tilt::quaternion(referenceFrame);logger::info("[BridgePose_CALIBRATION] frame={} update={} in_session=false participant=false C_wxyz={},{},{},{}; reference still updates every eligible idle frame",frameSerial,referenceSerial,c.w,c.x,c.y,c.z);}
  if(referenceBone.get()!=bone || !calibrated)logger::info("[BridgePose_POSE] idle reference captured bone={}; idle head-to-room orientation only; no positional calibration",bone->name.c_str());
  referenceBone=RE::NiPointer<RE::NiAVObject>(bone);calibrated=true;warningPrinted=false;return;
 }
 if(BridgePoseHost::Mode()!=0 || !(BridgePoseHost::Session()||BridgePoseHost::FrameworkBusy()) || controls.Suppressed() || rotationConflict){trackingGateState.Reset();positionState.Transition();Stop("third-person/preparation/manual suspension");return;}
 const auto trackingDecision=trackingGateState.Observe(TrackingReady(),dt);
 if(trackingDecision!=trackingGate::Decision::Ready){
  positionState.Transition();Stop("tracking transition; wait for stable fixed first person");
  if(trackingDecision==trackingGate::Decision::Recover)Recover("tracking_settings_lost_persistent");
  return;
 }
 trackingRecoveryRequested=false;
 if(!calibrated || referenceBone.get()!=bone || Descendant(bone,nodes->RoomNode.get())){
  Stop("missing idle reference or skeleton changed");
  if(!warningPrinted){logger::warn("[BridgePose_POSE] no valid pre-scene head reference; remain upright until next idle calibration");warningPrinted=true;}return;
 }
 const auto inputRoom=Read(nodes->RoomNode->world),inputHmd=Read(nodes->HmdNode->world),inputBone=Read(bone->world);
 if(!Valid("pre_room",inputRoom)||!Valid("pre_HMD",inputHmd)||!Valid("pre_torso",inputBone)||!Valid("pre_left_wand",Read(nodes->LeftWandNode->world))||!Valid("pre_right_wand",Read(nodes->RightWandNode->world))){Reject("pre_input");Stop("input guard");return;}
 // Pre-VRIK skeleton/HMD values have different update timing. Never use
 // their distance to trip or release the post-VRIK distance guard.
 // Cross-frame movement is judged only by post-VRIK samples below.
 if(!active){
  if(!Descendant(nodes->HmdNode.get(),nodes->RoomNode.get()) || !Descendant(nodes->LeftWandNode.get(),nodes->RoomNode.get()) || !Descendant(nodes->RightWandNode.get(),nodes->RoomNode.get()))return;
  room=nodes->RoomNode;filteredRotation={};
 }
 if(nodes->RoomNode.get()!=room.get()){Stop("RoomNode replaced");return;}
 // Reconstruct animated head orientation using the complete idle head-to-room basis.
 // No cached eye position or absolute translation is used.
 ViewTurn::eligible=active&&ViewTurn::enabled&&ViewTurn::MenuFree();
 // Schedule exactly one late pass. Do not derive a target from cached early Head.world.
 pending=true;
 if(now>=nextLog){nextLog=now+std::chrono::seconds(1);logFrame=true;}

}
void Post(){
 auto* visibilityPlayer=RE::PlayerCharacter::GetSingleton();
 HeadVisibility::Tick(visibilityPlayer,enabled&&loaded&&BridgePoseHost::Session()&&BridgePoseHost::Mode()==0);
 if(!pending)return;
 pending=false;
 auto* player=RE::PlayerCharacter::GetSingleton();auto* ui=RE::UI::GetSingleton();
 if(!loaded || !player || !player->Is3DLoaded() || player->IsDead() || !ui || ui->GameIsPaused() || BridgePoseHost::Mode()!=0 || !BridgePoseHost::Session() || controls.Suppressed() || !Foreground()){Stop("post state changed");return;}
 auto* nodes=player->GetVRNodeData();
 if(!nodes || nodes->RoomNode.get()!=room.get() || !nodes->HmdNode){Stop("post nodes replaced");return;}
 if(!TrackingReady()){positionState.Transition();trackingGateState.Observe(false,0);Stop("post tracking transition; defer recovery to persistent pre check");return;}
 Trace("post_higgs_before_tilt",player);

 // VRIK and HIGGS have completed their untilted updates before this callback.
 // The observed late Head.world refresh now precedes both orientation and eye planning.
 const auto baseWorld=Read(room->world);
 const auto hmdInput=Read(nodes->HmdNode->world),local=Read(room->local);
 const auto parent=room->parent?Read(room->parent->world):tilt::T{};
 if(!Valid("post_room",baseWorld)||!Valid("post_local",local)||!Valid("post_parent",parent)||!Valid("post_HMD",hmdInput)){Reject("post_input");Stop("post input guard");return;}
 auto* postHead=Bone(player);if(!postHead){Stop("post head node replaced");return;}
 if(referenceBone.get()!=postHead||Descendant(postHead,nodes->RoomNode.get())){Stop("late skeleton changed; wait for fresh reference");return;}
 const auto currentHead=Read(postHead->world);
 if(!Valid("post_higgs_head",currentHead)){Reject("late_head_input");Stop("late head input guard");return;}
 // Refresh on a face/root swap occurring after Pre without changing VRIK or the skeleton.
 if(alignEyes)EyeAnchor::Tick(player,postHead,hmdInput,0,true);
 if(useEyeBindFrame){tilt::M bind{};if(EyeAnchor::BindFrame(bind))referenceFrame=bind;}

 tilt::V eyeTarget{};const char* eyeSource="unavailable";
 const bool eyeAvailable=alignEyes&&EyeAnchor::Resolve(eyeTarget,eyeSource);
 const bool returning=returnState.Allowed(eyeAvailable,hmdInput.pos,currentHead.pos,eyeTarget,parent,returnEyeLimit);
 auto effectiveConfig=positionConfig;if(returning)effectiveConfig.limit=std::max(effectiveConfig.limit,returnEyeLimit);
 const float effectiveEyeLimit=returning?std::max(maxEyeCorrection,returnEyeLimit):maxEyeCorrection;
 if(logFrame&&returning)logger::info("[BridgePose_RETURN] bounded_bridge=true max={} phase={}; relative Room compensation is owned/undone normally",effectiveEyeLimit,static_cast<int>(positionState.Current()));
 const auto oldPhase=positionState.Current();
 const auto decision=positionState.Observe(hmdInput.pos,currentHead.pos,frameDt,effectiveConfig);
 const auto metrics=positionState.Last();
 if((oldPhase!=positionState.Current()&&Clock::now()>=nextStabilityLog)||logFrame||decision==positionStability::Action::RequestRecovery||decision==positionStability::Action::HardFault){
  nextStabilityLog=Clock::now()+std::chrono::seconds(1);
  logger::info("[BridgePose_STABILITY] state={} action={} distance={} hmd_step={} head_step={} relative_step={} recovery_used={} post_vrik=true",static_cast<int>(positionState.Current()),static_cast<int>(decision),metrics.distance,metrics.hmdStep,metrics.headStep,metrics.relativeStep,positionState.RecoveryUsed());
 }
 if(decision==positionStability::Action::HardFault){Trace("hard_position_fault",player,true);Reject("post_nonfinite_or_large_motion");Stop("hard position fault");return;}
 if(decision==positionStability::Action::RequestRecovery){
  Trace("persistent_distance_fault",player,true);Stop("persistent position error; one owner-scoped recovery");
  const bool requested=!owned.Pending()&&!rotationConflict&&Recover("distance_once",metrics.distance);
  positionState.RecoveryDispatched(requested);return;
 }
 if(decision!=positionStability::Action::Apply){Stop("waiting for position stability or recovery; no tilt write");return;}
 const bool starting=!active;
 if(!active){
  active=true;applies=restores=externalTranslations=conflicts=0;motion.Reset();
  logger::info("[BridgePose_POSE] START stable post-VRIK head-basis tilt max_deg={} smoothing={} deadzone={}",maxDegrees,smoothSeconds,deadzoneDegrees);
 }
 latePose::Rotation rotationPlan;
 if(!latePose::Plan(currentHead.rot,referenceFrame,ViewTurn::Step(frameDt),baseWorld.rot,filteredRotation,starting,frameDt,smoothSeconds,deadzoneDegrees,maxDegrees,rotationPlan)){
  Reject("late_rotation_plan");Stop("late quaternion/target guard");return;
 }
 filteredRotation=rotationPlan.filtered;
 if(traceFrame||diagnosticFrame){
  const auto a=tilt::quaternion(rotationPlan.body),b=tilt::quaternion(rotationPlan.desired),c=tilt::quaternion(rotationPlan.correction);
  logger::info("[BridgePose_FRAME_PLAN] frame={} phase=post_higgs body_wxyz={},{},{},{} desired_wxyz={},{},{},{} correction_wxyz={},{},{},{}; full_rotation_includes_yaw=true",frameSerial,a.w,a.x,a.y,a.z,b.w,b.x,b.y,b.z,c.w,c.x,c.y,c.z);
 }
 if(logFrame){
  const auto up=rotationPlan.body*tilt::V{0,0,1},forward=rotationPlan.body*tilt::V{0,1,0};
  tilt::T chain{};const bool chainValid=SkinDiagnostics::Chain(postHead,chain);const auto error=currentHead.pos-chain.pos;
  logger::info("[BridgePose_LATE_HEAD] frame={} phase=post_vrik_post_higgs head={} chain_valid={} cached_minus_chain={},{},{} eye_source={} eye_available={}; orientation_eye_and_stability_same_late_phase=true",frameSerial,static_cast<const void*>(postHead),chainValid,error.x,error.y,error.z,eyeSource,eyeAvailable);
  logger::info("[BridgePose_POSE] frame mode=0 raw_deg={} applied_deg={} torso_up={},{},{} torso_forward={},{},{} gestures={} write_phase=post_higgs head_present=true",rotationPlan.rawDegrees,tilt::angle(filteredRotation)/radians,up.x,up.y,up.z,forward.x,forward.y,forward.z,gestureCount.load());
 }
 if(!motion.Observe(hmdInput.pos)){Reject("post_HMD_frame_jump");Stop("post motion guard");return;}
 pivot=tilt::inversePoint(baseWorld,Read(nodes->HmdNode->world.translate));
 const auto baseRotation=rotationSafety::clean(baseWorld.rot);
 const auto q=tilt::transpose(baseRotation)*tilt::matrix(filteredRotation)*baseRotation;
 const auto hmdBefore=Read(nodes->HmdNode->world).rot;
 if(!rotationSafety::finite(pivot)){Reject("pivot");Stop("pivot guard");return;}
 const auto eyeStart=logFrame?Clock::now():Clock::time_point{};
 eyeMath::Plan eyePlan;eyeMath::Result eyeResult=eyeMath::Result::Unchanged;
 if(eyeAvailable)eyeResult=eyeMath::Correction(hmdInput.pos,eyeTarget,parent,effectiveEyeLimit,eyePlan);
 const bool eyeApplied=eyeAvailable&&eyeResult==eyeMath::Result::Apply;
 const auto eyeLocal=eyeApplied?eyePlan.parentDelta:tilt::V{};
 const auto eyeWorld=eyeApplied?eyePlan.worldDelta:tilt::V{};
 before=local;written=rotationSafety::stableAround(before,pivot,q);
 written.pos=written.pos+eyeLocal;
 if(!Valid("write_candidate",written)){Reject("write_candidate");Stop("write guard");return;}
 if(!owned.Arm(before,written,pivot,eyeLocal)){Reject("ownership_arm_failed");Stop("pending ownership prevents new write");return;}
 Write(room->local,written);Update(room.get());++applies;
 const auto output=Read(nodes->HmdNode->world);
 const auto shift=output.pos-(hmdInput.pos+eyeWorld);
 if(!Valid("output_HMD",output)||!rotationSafety::finite(shift)||tilt::dot(shift,shift)>1.f||!motion.Observe(output.pos)){Reject("output_HMD_or_pivot_shift");Stop("output guard");return;}
 if(logFrame){
  const auto us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-eyeStart).count();
  logger::info("[BridgePose_EYE_ALIGN] available={} source={} result={} requested_distance={} world_delta={},{},{} residual={},{},{} plan_write_us={} max={} optical_pupil_not_guaranteed=true",eyeAvailable,eyeSource,static_cast<int>(eyeResult),eyePlan.distance,eyeWorld.x,eyeWorld.y,eyeWorld.z,shift.x,shift.y,shift.z,us,effectiveEyeLimit);
 }
 diagnosticView={DiagnosticTime(),output.rot,true};
 Trace("post_higgs_after_tilt",player);

 if(logFrame){
  const auto hmdAfter=Read(nodes->HmdNode->world).rot;
  const auto f0=hmdBefore*tilt::V{0,1,0},f1=hmdAfter*tilt::V{0,1,0},u1=hmdAfter*tilt::V{0,0,1};
  logger::info("[BridgePose_POSE_TIMING] apply_phase=post_vrik_post_higgs undo_phase=next_pre_vrik pre_vrik_removals={}",preVrikUndos);
  logger::info("[BridgePose_VIEW_TURN] captured={} yaw_deg={} pitch_deg={}",ViewTurn::captured.load(),ViewTurn::yaw/radians,ViewTurn::pitch/radians);
  logger::info("[BridgePose_POSE] render post_vrik_post_higgs hmd_forward_before={},{},{} hmd_forward_after={},{},{} hmd_up_after={},{},{} applies={} restores={} external_translations={}",f0.x,f0.y,f0.z,f1.x,f1.y,f1.z,u1.x,u1.y,u1.z,applies,restores,externalTranslations);
 }
}
void EarlyDiagnostic(){
 Trace("post_vrik_pre_higgs_observe",RE::PlayerCharacter::GetSingleton());
}
void LateDiagnostic(){
 auto* player=RE::PlayerCharacter::GetSingleton();
 SkinDiagnostics::Snapshot("post_vrik_post_higgs",frameSerial,player,(traceFrame||diagnosticFrame)&&BridgePoseHost::Session());
 DiagnosticSnapshot("post_vrik_post_higgs",player);
}
void LateUpdate(){Post();LateDiagnostic();}
}
void Acquire(){
 if(!REL::Module::IsVR() || installed)return;
 enabled=GetPrivateProfileIntA("PoseTilt","Enabled",1,ini)!=0;
 animationHead=GetPrivateProfileIntA("PoseTilt","UseAnimationHead",1,ini)!=0;
 maxDegrees=Setting("MaxTiltDegrees",180,0,180);smoothSeconds=Setting("SmoothingSeconds",0.25f,0,3);deadzoneDegrees=Setting("DeadzoneDegrees",8,0,45);
 realityGestures=false; // The bridge never remaps SexLab gesture events.
 useEyeBindFrame=GetPrivateProfileIntA("PoseTilt","UseEyeBindFrame",1,ini)!=0;
 returnEyeLimit=Setting("ReturnEyeLimit",128,32,128);
 alignEyes=GetPrivateProfileIntA("PoseTilt","AlignEyes",1,ini)!=0;
 maxEyeCorrection=Setting("MaxEyeCorrection",32,1,64);
 maxHeadDistance=Setting("MaxHeadDistance",64,32,128);
 positionConfig.limit=maxHeadDistance;
 positionConfig.grace=Setting("DistanceGraceSeconds",.4f,.1f,2.f);
 positionConfig.settle=Setting("PositionSettleSeconds",.35f,.1f,2.f);
 positionConfig.recoveryStable=Setting("RecoveryStableSeconds",.5f,.2f,2.f);
 positionConfig.recoveryTimeout=Setting("RecoveryTimeoutSeconds",3.f,2.5f,10.f);
 detailedTrace=GetPrivateProfileIntA("PoseTilt","DiagnosticTrace",0,ini)!=0;
 toggleKey=GetPrivateProfileIntA("PoseTilt","ToggleKey",VK_F7,ini);
 if(toggleKey<1||toggleKey>254)toggleKey=VK_F7;
 HeadVisibility::enabled=GetPrivateProfileIntA("PoseTilt","HideHeadMeshes",1,ini)!=0;
 ViewTurn::enabled=GetPrivateProfileIntA("PoseTilt","CenteredStickTurn",1,ini)!=0;ViewTurn::speed=Setting("StickDegreesPerSecond",90,10,360);
 struct Message {void*(*get)(unsigned int)=nullptr;} message;
 SKSE::GetMessagingInterface()->Dispatch(0xF9279A57,&message,sizeof(Message*),"HIGGS");
 auto* api=message.get?static_cast<probe::HiggsAPI*>(message.get(1)):nullptr;
 if(!api || api->GetBuildNumber()<1101000){logger::warn("[BridgePose_POSE] HIGGS >=1.10.10 unavailable; auto tilt disabled");return;}
 ViewTurn::Install();
 api->AddPreVrikPreHiggsCallback(Pre);api->AddPostVrikPreHiggsCallback(EarlyDiagnostic);api->AddPostVrikPostHiggsCallback(LateUpdate);
 installed=true;
 logger::info("[BridgePose_POSE] 0.4.25 late-head alignment; retained-ownership pre-VRIK undo head-basis rotation callbacks registered; motion guard enabled; render tilt post-VRIK-post-HIGGS; enabled={} HIGGS={}; configured key_vk={} toggles OFF/ON",enabled,api->GetBuildNumber(),toggleKey);
}
void OnSessionEnd(){HeadVisibility::Restore();Stop("bridge session ended");returnState.Reset();positionState.Reset();trackingGateState.Reset();}
void OnAlignment(){realignRequested=true;}
bool WantsAnimationHead(){return installed&&enabled&&animationHead;}
void OnLoadBoundary(bool ready){SkinDiagnostics::Clear();returnState.Reset();referenceFromBind=false;DiagnosticReset();EyeAnchor::Clear();traceHistory.clear();trackingGateState.Reset();nextForeignLog={};genuineLargeTranslations=0;positionState.Reset();trackingResetRemovals=0;nextPairLog={};loaded=false;HeadVisibility::Restore();Stop("load boundary");RetireContext("load boundary");referenceBone.reset();calibrated=false;controls.Reset();rotationConflict=false;positionState.Reset();trackingRecoveryRequested=false;previous={};nextRecovery={};nextUndoLog={};realignRequested=false;loaded=ready;}
}

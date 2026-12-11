# Dependencies and ABI sources

- CommonLibSSE-NG / CommonLibVR: https://github.com/alandtse/CommonLibSSE-NG
  Source commit 39f9d07a6ffabea8fb559eee87ab7d27cd463e8a (v10.1.0).
  Built locally with MSVC 19.50.35717. DirectXTK is exposed as a headers-only imported
  target in the bundled SDK CMake; patch-safety and IPO are disabled. NF_util::NativeFunctionBase defines native
  MarshallAndDispatch slot 0x16 and full signature; ObjectTypeInfo exposes member functions.
- VRIK revision 1 interface: public SDK copy from
  https://github.com/alandtse/imgui-vr-helper/tree/main/third_party/vrikinterface
  Commit 91f63900d0e6896617dd326ce1feeb914308bc42.
  `vendor/vrik/vrikinterface001.h` is unchanged. Minimal locally authored type-name shims
  map original NiPoint3 and PluginHandle to their CommonLib equivalents.
  Request message 0xF2AFAEE6, revision 1, requested at SKSE PostPostLoad.
- Installed VRIK.psc documentation read only for setting names and semantics.
- Installed Baka and no-spin patch sources read only for caller names and marker offsets.

- OpenVR headers/import library copied from the official v10.1.0 prebuilt SDK;
  SDK archive SHA256 7190f57b4843589f0c7f6279751d35d648b980c519567e471b76ce97c15d3c54.
  Its CommonLib binary was not linked (compiler version mismatch).
- vcpkg dependencies: spdlog 1.17.0, fmt 12.1.0, rapidcsv; DirectXTK headers only.

- 0.1.1: installed SKSEVR skse64_common/skse_version.h defines MAKE_EXE_VR_VERSION
  with subversion 1. User sksevr.log reports 010400F1; old Query rejected it.
  tests/loader.cpp loads the compiled DLL and invokes Query with the exact value.

- 0.1.2: read-only installed SKSE Scripts/Scripts/Source/Actor.psc:620 declares
  Function SetVehicle(ObjectReference akVehicle) native. Corrected lookup from
  ObjectReference to Actor; user log showed no hook installed in 0.1.1.

- 0.1.3: user runtime log base=0000000E and installed Baka source confirmed
  the previous marker allowlist rejected its target. Removed both marker and caller
  allowlists; no installed scripts changed. Added independent animation policy tests.

- 0.1.4: SDK BSTEventSink::ProcessEvent slot 01 and VTABLE_PlayerControls[0]
  VR RVA 0x16F1400 used for a chained input-dispatch hook. Executable original target
  and expected old vtable pointer checked before patch. ControlMap::GetRuntimeData
  resolves VR enabledControls offset 0x138. No PlayerControls data-layout writes.
  Installed on-disk VR executable is packed; static disassembly did not validate
  movement handler behavior. Live callback behavior requires user testing.

- 0.1.5: Read-only live SkyrimVR 1.4.15 code captures confirmed event dispatch
  at 0x72DC70 (VR slots 2/3/4/6), movement vector stores at 0x7351C2/0x7351C7,
  and PlayerControls+0x24 passed as data pointer. Caller at 0x72BE48 calls
  0x72DF10; both existing vtable hooks and inline detour are preserved.
  150 read-only loaded-game samples confirmed 41 nonzero stick values and
  current/previous movement vectors. No live memory writes were used for analysis.
  New DLL has not been loaded into the user's game by the build process.
  Runtime guards compare original call bytes and VR dispatcher signature.

## HIGGS hand physics integration (0.1.6)

Original project: https://github.com/adamhynek/higgs
Reference commit: 93bf67b1bc4c4a11a20ccaef0d5012781d0d7eee
- include/higgsinterface001.h: API revision 1 prefix through slot 26.
- src/higgsinterface001.cpp: message 0xF9279A57, recipient HIGGS.
- src/hand.cpp: HIGGS layer 56, no-collision bit14, per-frame hand filter updates.
- src/RE/offsets.cpp: bhkWorldObject_UpdateCollisionFilter VR RVA 0xDF88D0.
- src/pluginapi.cpp: hand/weapon disable flags and rigid-body getter contracts.

PLANCK reference: https://github.com/adamhynek/activeragdoll/blob/master/src/main.cpp
CollisionFilterComparisonCallback may force HIGGS/character-controller collision;
changing only bit14 or the global layer mask is therefore insufficient.
HandPhysics.h and HandPhysicsPolicy.h are local implementations. HiggsAPI.h is an
ABI declaration adapted to CommonLib types (no HIGGS implementation is bundled).

## AnimObject visibility (0.1.8)

Local reference: reference/animobject_044/native/src/AnimObject/AnimObjectManager.cpp
RefreshSubtree(): un-cull, NiUpdateData dirty Update, parent UpdateWorldBound.
The legacy SexLab AnimObject native source also contains that refresh sequence.
VisibilityFix.h applies the sequence only to existing player AnimObjectA/B prop
subtrees and eligible furniture/ANIO target roots; no event mapping or model cloning
is added. Original cull flags are retained for session-end restoration.

## Session timeout policy (0.1.9)

MaxSeconds defaults to zero (unlimited); positive values retain the optional 5..1800 second timeout. Policy tests cover unlimited long sessions, normalization and the exact expiry boundary. All other session termination policies are unchanged.

## 0.1.10 height and temporary furniture visual

Read-only local VRIK - LockHeightToHead patch/scripts/_vrik_qust_system.psc
UpdateHeightLockBySneak() actually writes lockHeightToBody (0 in sneak, 1 otherwise).
Official HIGGS revision-1 prefix extended through AddPreVrikPreHiggsCallback (slot 30),
from the same reference header stored in analysis/higgs-reference.
Temporary furniture model creation uses BSModelDB::Demand, NiNode::Clone and
world-parent placement as in the local AnimObject native reference. Clones are
collision-free and removed on original-3D return/session end.
Observed 0.1.9 log: target BF5F1866 / base BF03A396 had loaded3D=true, then false
after a replacement call; both times AnimObject children=0. No game-memory writes
or installed scripts were used or modified to diagnose this.

## 0.1.11 fade-root and parent correction

Read-only inspected installed ZaZ model X-CrossPost-Static.nif: BSFadeNode root,
BSTriShape, BSLightingShaderProperty present. 0.1.10 log confirms clone creation
with 3 scene nodes but lacks attachment/world-space diagnostics. BSFadeNode runtime
currentFade uses CommonLibVR accessor (VR data offset 0x150). Temporary root is
replaced with a plain NiNode while preserving its local transform and child meshes.
Uses retained original target parent or loaded cell cell3D, not player skeleton parent.
No shader alpha values or installed NIF files are changed.

## 0.1.12 P+ 0.4.6 pose integration

User selected the same torso basis as latest P+ Camera 0.4.6; previous head-direction
request was clarified explicitly. Reference source:
/home/denna7/vr-scene-bridge/reference/pose_046/native/src/PoseTilt/
- TiltMath.h copied unchanged. SHA256 5c19ee4c464b2f1a8708f2db8a3e096ca5a2736e09af08b23e872107dcfe60e2
- PoseTilt.cpp adapted: P+ session/camera readiness becomes bridge session/animation
  readiness, INI is VRSceneBridge.ini, logger and lifecycle entry points changed.
- Idle calibration skips other SexLab/OStim sessions and excluded actor states.
- Manual VRPoseRollProbe DLL presence disables bridge auto tilt to avoid double writes.
- Math test copied from tests/pose-tilt.cpp with only include path changed.
- HIGGS prefix extended through AddPostVrikPreHiggsCallback (slot 32), same official
  revision-1 ABI already recorded for height lock.
No installed mod scripts or reference P+ source files were modified.
P+ math includes 180-degree transport/slerp and removeOwned preserving later room
translations. Root world rotation conjugation and F10 toggle follow P+ 0.4.6.
VRPoseRollProbe manual RoomNode behavior was user-verified; this bridge integration
and automatic torso sampling still require user in-game verification.

## 0.1.13 P+ 90-degree camera re-port

User requested replacing 180-degree behavior with the P+ 90-degree version.
Reference: reference/pose_045 (P+ Camera 0.4.5).
TiltMath.h copied unchanged; SHA256 38de6058503676657afdd1aef8fefc6fd2f65b01d7f0431d9b7059152328d1fa.
PoseTilt.cpp now uses filteredUp vector interpolation and roomUp/swing as in that
version, with a hard 0..90 degree configuration range. Transport/slerp/history
rotations from 0.4.6 were removed. Bridge lifecycle adapters, calibration guards,
manual-probe collision guard and independent F10 OFF/ON convenience are retained.
Math tests are the original 90-degree tests with only include path adapted.
The source P+ project and installed mods were not modified.

## 0.1.14 remove pose tilt and furniture placement regression

Removed PoseTilt.cpp/.h, TiltMath.h, integration callbacks, configuration section
and pose test target from the current build at user's request. Previously released
0.1.12/0.1.13 archives remain available separately. Head/height setting safeguards
retain their existing HIGGS pre-VRIK callback without changing RoomNode rotation.

Read-only original X-CrossPost-Static.nif: root BSFadeNode block at offset 482,
size 96; model-root translation (0,0,0), identity rotation, scale 1. The runtime
clone's local transform must not be assumed to remain this authored transform.
Observed ref position (25087.34,-8279.18,-3373.77), generated visual
(50953.25,-2905.73,-6747.54), distance 26632.72.
FurniturePlacement.h derives offsets only from the original live world transform,
not from the cached clone root. Attachment precedes local transform assignment.
Runtime verification checks expected vs actual world placement and retries once
with the refreshed parent. Invalid transforms/still-remote results hide the copy.

New furniture-placement.cpp links actual CommonLib math, not a copied matrix
implementation. It reproduces large duplicated-coordinate error and checks the
reference-only fallback, preserved live model offset, rotated/scaled/replaced
parents, invalid input rejection and repeated no-accumulation placement.
No installed NIFs, scripts, PEX or other-session source were modified.

- 0.2.0 camera port: read-only local source `/home/denna7/vr-scene-bridge/reference/pose_0423/native/src/PoseTilt` (P+ 0.4.23). Pure math/ownership/eye/position/return headers are copied unchanged; engine-facing host/lifecycle/settings are adapted to VRSceneBridge. Source hashes in `analysis/pose-0423-port.txt`. Eleven source regression suites copied to tests with include paths adapted. No installed Papyrus, PEX, model or other-session sources modified.

- 0.2.1: read-only P+ 0.4.25 `/home/denna7/pplus-219-dwemer-vr-camera-late-head-0425-20261021`; applied 18 upstream PoseTilt.cpp delta blocks onto existing bridge adapters. Copied LatePosePlan.h unchanged; SkinDiagnostics.h differs only in log prefix. Source hashes: analysis/pose-0425-port.txt. Added upstream late-head regression without assertion changes.

- 0.2.2: read-only bundled HIGGS API pluginapi.cpp TriggerCollisionFilterComparisonCallbacks returns the first Collide/Ignore result; Get/SetHiggsLayerBitfield operate the HIGGS layer mask. Read-only PLANCK reference/main.cpp registers its comparison callback at PostPostLoad; bridge now registers its veto at PostLoad and retries later only if the API was unavailable. Handler CanProcess slot 1 documented in SDK PlayerInputHandler/JumpHandler; no prior ABI-sensitive movement Process slots or executable callsites are patched. New regression tests cover QTE/raw input separation, early veto dominance and mask restoration ownership. No installed mod scripts modified.

- 0.2.3: read-only PLANCK reference UpdateHiggsInfo derives g_higgsCollisionLayer from the current hand body. Added tracked group/part-key veto for layers 0/56 before per-body filter/refresh operations. Existing HIGGS AddCollisionCallback ABI supplies hand/mass/separating velocity; TESHitEvent observed via SDK ScriptEventSourceHolder. HIGGS filter API has no body pointers, so raw pair logs are signatures, not actor attribution. Added concurrent bounded diagnostic queue and extended regressions. No installed mod scripts or other-session source edits.

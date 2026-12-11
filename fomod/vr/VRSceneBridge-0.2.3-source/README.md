## 0.2.3 tracked-filter collision veto and contact evidence

Publishes atomic collision-filter keys for actual API-tracked HIGGS hands/weapons/held bodies before suppressing their filters and refreshing contact agents. Comparison veto now recognizes matching group/part signatures on layer 0 or 56, ignoring the no-collision bit which HIGGS rewrites. Keeps the original layer-56 veto before body discovery. This addresses PLANCK potentially relearning layer 0 as its HIGGS layer. Signature matches on other layers are observed, not globally suppressed; no broad layer-0 veto is used. Filter signatures can be shared; the comparison API does not expose colliding object pointers.

Bounded filter-pair diagnostics plus actual tracked wrapper/rigid pointers, HIGGS impact callbacks (hand/mass/separating velocity), and player-caused TESHitEvent targets/source/projectile help distinguish surviving contact from separate hit processing. Observers do not suppress hit events. Callback sample queues are atomic/bounded and drained before physics; no allocation or logging inside the filter/impact callbacks. Zero tracked_vetoes may mean the physics filters already prevent comparisons; it does not prove failure or success. Compile/tests do not establish in-game contact suppression.

Retains 0.2.2 engine movement/jump gates and raw QTE event preservation, 0.2.1 P+0.4.25 late-head camera, 0.1.19 furniture fade roots and framework exclusions. INI values unchanged. Seventeen tests include layer-0 relearning regression, group/part isolation, unknown-layer diagnostics-only policy, valid zero signatures and concurrent bounded sample storage.

## 0.2.2 HIGGS contact suppression and QTE-safe jump gate

Registers a HIGGS layer-56 collision veto at PostLoad, before the known PLANCK PostPostLoad comparison callback registration. While DisableHandPhysics is active, maintains HIGGS layer mask=0 before physics and retains per-body no-collision/filter refresh plus hand/weapon disable leases. Restores the saved layer mask if still owned, tracked filters and prior hand/weapon state on the next physics step after exit. Audit logs include current mask, rejected pairs, body count and flags; zero rejected pairs may be normal once bodies use disabled layer 0.

Replaces signature-sensitive inline movement patches with validated/chained MovementHandler and JumpHandler CanProcess vtable hooks and PlayerControls cache clearing. Engine handlers skip scene movement/jump, including right-stick-up jump, without changing the original event list. Independent QTE/plugin/menu observers retain raw events. BlockStickMovement=1 controls both movement and jump suppression during bridge sessions; normal handlers chain unchanged outside the gate. No global control disable call is added. Per-handler reject counts are not proof of actual jump attempts because CanProcess sees candidate events.

Keeps 0.2.1 P+ 0.4.25 late-head camera, 0.1.19 furniture fade-root fix and SexLab/OStim exclusions. Installed mod files are unchanged. Seventeen tests include early-veto priority/mask ownership/restore and raw-QTE versus native action routing. Live physics and real QTE compatibility still require in-game validation. This targets HIGGS contacts; ordinary player character-controller collision is not removed.

## 0.2.1 P+ 0.4.25 LateHeadAlignment port

Moves rotation, distance/stability evaluation, smoothing and eye correction to post-VRIK-post-HIGGS, using a freshly read head transform and refreshing eye caches if needed. The earlier post-VRIK-pre-HIGGS callback observes only; previous owned correction is still removed next pre-VRIK. Adds upstream LatePosePlan and bounded CPU skin/head diagnostics. Preserves bridge host/lifecycle adapters, SexLab/OStim exclusions, 0.1.19 retained furniture fade roots, existing controls and INI defaults. No P+ gesture/profile or camera-mode integration is added. New late-head regression covers recorded 36.09/19.57-unit late eye shifts, 10000 rotation/eye/undo samples and 180-degree/upright transitions. In-game validation is required. Read-only source: local P+ 0.4.25 LateHeadAlignment project; hashes in analysis/pose-0425-port.txt.

## 0.2.0 P+ 0.4.23 camera port

Ports camera rotation, static eye-bind orientation, eye-relative translation, position stability, tracked ownership removal, return recovery, head mesh hiding and centered Look-stick turning from the tested local SexLab_PPLUS_2.19_Dwemer_VR_Camera_0.4.23_RealityGesture_ReturnRecovery source. Defaults match its camera settings (180 degree maximum, 0.25 s smoothing, 8 degree deadzone, F7 toggle).

Host differences: operates only during an eligible VRSceneBridge animated/HMD-locked session; SexLab/OStim calls/factions remain excluded, including calibration. VRIK enableHead becomes 0 for the animated head basis when UseAnimationHead=1; session exit restores the captured original setting. UseAnimationHead=0 preserves legacy enableHead=1 but cannot promise identical animated-head behavior. ForceAnimationTracking=1 and LockHmdToBody=1 remain defaults. F8 releases the whole bridge; F7 toggles only tilt. P+ third-person/gesture profiles are not imported; bridge return state uses its owned HMD-lock setting. Recovery reasserts this bridge's own settings and queues a local alignment acknowledgement; no SLVR events or player teleports. The source RealityGesture classifier is not connected to SexLab events or VRIK profiles.

Preserves 0.1.19 furniture fade-root fix and physics suppression. Per-frame render correction is undone at the next pre-VRIK phase; tracking-reset recovery retains write ownership until safe removal. Source P+ project and installed mod files were read only. Compilation and math regressions do not establish in-game compatibility; test upright/lying/return/end plus SexLab handoff. Diagnostic prefix [BridgePose_].

## 0.1.19 retained furniture fade root

Replaces the 0.1.18 null-fade approach: preserve the actual cloned BSFadeNode in the rendered hierarchy and keep shader references valid. Maintain its currentFade=1 both on bridge ticks and immediately before the chained GetRenderPasses callback recomputes alpha. Private shaders with null/source-root references are rebound to the copy root; existing nested fade references are preserved. Probe contexts retain the copy root as well as its shaders for callback lifetime safety (existing 64 shader process cap). Keeps bounded diagnostic traces. Compile/tests cannot validate the live VR render path; in-game testing is required.

## 0.1.18 furniture clone fade reference fix

Verify shader-property ownership before replacing the cloned BSFadeNode root. Clear private shader fadeNode pointers that reference that exact removed root before releasing it, and initialize their property alpha to 1. Nested fade-node references and shared source/material data are unchanged. Retains bounded ShaderProbe traces and the previous alpha guard so renderer entry/exit values can verify the fix in game. Existing pose tilt remains disabled.

## 0.1.17 diagnostic shader call tracing

Private copy shaders only: instance hooks chain Update, SetupGeometry, GetRenderPasses and SetMaterialAlpha, recording entry/exit property alpha, fade-node pointer and module-relative stack addresses. First two calls per phase and subsequent alpha changes share a 16-event budget per shader. Does not catch arbitrary direct memory writes outside these calls. No additional alpha changes; 0.1.16 guard remains. Trace contexts and shader references are retained until process exit (64 shader cap) for callback safety; restart game between tests. No global hooks or code patches. In-game validation required.

## 0.1.16 furniture copy alpha guard

Maintains shader property alpha=1 only on the temporary visual copy on each bridge tick. Verifies copy shader properties do not alias the demanded source model; refuses shared-property copies. Shared materials, textures and original furniture are unchanged by this guard. Logs correction counts at most once every five seconds; keeps 0.1.15 diagnostics. In-game validation is required; no renderer hook is added.

## 0.1.15 furniture diagnostics

Adds read-only FurnitureDiag snapshots of original/copy geometry, shader alpha, texture and renderer pointers, bounds, and up to 24 ancestors including cell-root membership. Samples every 0.5 seconds initially, then at 5/10 seconds and every 30 seconds. Session reset restarts sampling. No additional visibility or material changes. Pose tilt remains removed.

# VRSceneBridge 0.1.14 — experimental

Skyrim VR 1.4.15 / SKSEVR / VR Address Library / VRIK required.
No ESP or Papyrus replacements. Install as a separate MO2 mod and restart the game.

## Behavior

Hooks the registered Actor.SetVehicle Papyrus native function (instance vtable).
Player calls no longer require script registration or particular marker base IDs.
Old ScriptPrefixes entries are ignored. NPC calls and None detach calls pass through.
SexLab/OStim caller stacks and detected scene factions remain excluded, as do dead,
unloaded, mounted, sitting or sleeping players. Disabled/suspended/diagnostic mode
and unavailable VRIK also leave native calls unchanged; these cases may still spin.

For eligible calls the original attachment is suppressed and an SKSE task locks the
VRIK visible body at the actor-to-target offset. This is static visual attachment,
not a physical vehicle constraint or player locomotion implementation.

Animation override is separate: movement AND fighting controls must be disabled.
This is a heuristic, not definitive animation detection. ForceAnimationTracking=1
opts into animation override for every replacement. AnimateBody controls torso/posture;
LockHmdToBody defaults on, following animated body position. No forced HMD yaw.

Detach, cell change, load, invalid target, timeout or F8 restores owned settings.
If the target moves more than 15 units or rotates about 2.9 degrees from its starting
pose, visual control ends and settings restore. The blocked native attachment is NOT
replayed: doing so could reintroduce spin. Moving carts/vehicles will not be followed.
Other modes also ending visual control do not reconstruct an original attachment.

## Test and diagnostics

Log: Documents/My Games/Skyrim VR/SKSE/VRSceneBridge.log
Expect Installed Actor.SetVehicle Papyrus dispatch hook, then a player call with
replace=true and Begin vehicle replacement. Animation tracking override=true
indicates arms/body override; attachment replacement alone does not imply that.

Use an unpatched caller: SetVehicle(None) no-spin patches remove the target information.
Keep working SexLab VR patches. Existing installed scripts are never modified.
F8 toggles suspension; MaxSeconds defaults to 0 (unlimited). Settings require restart.

Compiled DLL Query and policy/setting-restore tests pass; actual VR camera behavior,
Papyrus dispatch and animation alignment require in-game verification. Test detach,
F8, interruptions, loading and SexLab handoff on a separate test save.
Native DLLs calling engine attachment directly bypass this Papyrus hook.
HIGGS/PLANCK hand physics can now be suppressed during bridge sessions; root motion is not emulated.
Compare-before-restore cannot detect another mod writing an identical setting value.

## Build and license

Run build.cmd with Windows MSVC; machine-specific paths may need adjustment.
CommonLibSSE-NG is compiled from source. See PROVENANCE.md and package/licenses.
Project source is GPL-3.0-or-later with additional permission under section 7 for
linking the public VRIK interop interface; third-party licenses remain unchanged.

## Changes

0.1.1 accepts SKSEVR packed runtime 0x010400F1 as well as the PE version encoding.
0.1.2 fixes owning type lookup from ObjectReference to Actor.
0.1.3 removes erroneous marker-ID and caller allowlists, separates animation control,
and logs actual queue acceptance as replace=true.

## Restricted comparison package

The restricted ZIP uses the same DLL with RestrictMarkerToXMarker=1. Only base
0000000E is eligible; erroneous old IDs 0000003B/00000034 are not retained.
The default ZIP sets this option to 0. Install only one variant at a time.

## 0.1.5 VR movement result gate

Replaces the ineffective 0.1.4 temporary ControlMap mask. BlockStickMovement=1
clears moveInputVec, prevMoveVec and autoMove during replacement sessions.
Verified against the running VR executable and read-only stick samples:
VR event types 7/6/3/0 use MovementHandler slots 2/3/4/6, respectively.
The SDK flat-style virtual labels are not used. Existing callbacks are chained;
only their movement output is cleared. Shared events, control flags and look vectors
remain untouched. Clear again immediately before native movement consumption and
after it, plus before/after the top-level input callback for residual input.

Exact VR caller bytes are checked before installing; a mismatch refuses the gate.
Movement is cleared at attachment start. Detach/F8/load/timeout release the gate
without restoring stale movement. Fallback-only sessions do not block input.
Menus use their existing event handlers; paused gameplay bypasses the gate.
Keyboard/auto movement handled by these functions is also stopped. Other plugins
that move the player outside these processing points remain outside this guarantee.

Expect `VR movement result hooks installed`, `Movement gate active=true`, and
`Movement zeroed stage=... input=(...)`. Up to eight nonzero clears per session are
logged; release reports processing passes and nonzero clears. These distinguish
actual values removed from callback invocation alone. Build/unit tests do not prove
in-game camera behavior: test held-stick entry, movement during scene, release,
F8, menus, load and SexLab transition. Arm policy remains unchanged from 0.1.3.

## 0.1.6: scene hand physics

`DisableHandPhysics=1` (default) suppresses both HIGGS hands, equipped weapon
collision and currently held HIGGS rigid bodies for the entire bridge session,
independently of arm animation/control flags. HIGGS 1.6+ API revision 1 is required
for this feature; missing API is logged and existing scene/movement behavior continues.
Physics changes run in HIGGS's pre-physics callback. Low collision-layer bits and
the no-collision bit are changed, then existing contact agents are refreshed using
the official Skyrim VR helper. Other group/part bits are preserved. Layer zero
avoids PLANCK's force-collide branch for HIGGS vs non-player character controllers.
No global collision layer table, NPC physics or player body collision is disabled.

On detach, F8, timeout, load or framework handoff the request is cleared; actual
physics restoration runs at the next HIGGS physics callback (after unpausing if
paused). Replaced/dropped bodies are released as they leave the tracked set.
Existing disabled hand/weapon API flags remain disabled. These HIGGS flags have
no per-mod ownership token: simultaneous writes from other mods cannot be fully
distinguished. Held objects may be dropped when grabbing is disabled and are not
automatically re-grabbed. Custom third-party finger colliders, scripted contact
events, vanilla melee without PLANCK and spell effects are outside this feature.
SexLab/OStim handoff still ends the bridge session; their patches retain control.

Logs: `HIGGS hand physics bridge ready`, `Hand physics suppressed`,
`Hand physics restored; filter updates=...`. A suppressed log indicates the
request was applied, not an in-game guarantee for every third-party collision mod.
Verify NPC/object pushing, grabbing, equipped weapons, F8, detach and save load in VR.

## 0.1.7 enableHead

VRSceneBridge가 처리하는 모든 세션에서 VRIK `enableHead=1`을 유지합니다.
`LockHmdToBody`, `ForceAnimationTracking`, 조작 제한 여부와 무관합니다.
팔 애니메이션 우선 처리가 해제돼도 머리는 계속 켜두며, 세션 종료 시 기존 값으로 복구합니다.
SexLab/OStim 등 제외된 상황과 세션 밖의 VRIK 설정에는 강제 적용하지 않습니다.

## 0.1.8 AnimObject 가시성 보정 (시험 기능)

`FixAnimObjectVisibility=1`이 기본입니다. VRSceneBridge가 관리하는 세션에서
0.5초마다 플레이어 3인칭 AnimObjectA/B 슬롯의 기존 소품을 확인하고, 숨김 해제와
NiUpdateData dirty 갱신 및 부모 WorldBound 갱신을 수행합니다.
부착 대상이 실제 TESFurniture 또는 TESObjectANIO라면 해당 3D 루트도 갱신합니다.
다른 배우, XMarker, 플레이어 전체 골격은 표시 강제 대상이 아닙니다.
변경 전 숨김 상태를 기록해 세션 종료 때 복구합니다. 위치·크기·재질 알파는 바꾸지 않습니다.

로그의 `Visibility:`에서 대상 3D 유무, 소품 자식 수, 숨김 해제 노드를 확인할 수 있습니다.
`AnimObject children=0`이면 해당 슬롯에 기존 소품이 없다는 뜻입니다. 이 기능은
FNIS/ANIO 매핑을 읽어 누락 모델을 새로 생성하지 않으며 다른 골격 노드의 소품도
임의 추정하지 않습니다. 기본 제외 조건은 유지되므로 일반 가구 상호작용으로
세션 자체가 시작되지 않는 경우에는 적용되지 않습니다. SexLab/OStim도 기존처럼 제외합니다.
원치 않는 소품 부분까지 보이면 `FixAnimObjectVisibility=0`으로 끄고 재시작하세요.
게임 내 가시성 확인은 아직 필요합니다.

## 0.1.9 시간 제한 정책

`MaxSeconds=0`이 새 기본값이며 시간 제한을 적용하지 않습니다. 오래 구속돼 있어도
경과 시간만으로 몸·팔·시점 및 물리 손 제어가 해제되지 않습니다.
양수는 선택적 제한 시간입니다(5~1800초로 보정). 음수는 0으로 처리합니다.
기존 사용자 INI의 `MaxSeconds=180`을 유지하면 여전히 3분 제한이 적용되므로
새 INI를 사용하거나 해당 값을 0으로 변경하고 게임을 재시작하세요.

SetVehicle 해제, F8, 가구 사용 등 기존 제외 상태, SexLab/OStim 인계, 로드,
대상 소실/이동, 플레이어의 큰 위치 변화에 의한 종료 조건은 유지됩니다.
이 변경은 일반 가구 사용 감지 지원을 추가하지 않습니다.
시작 로그 `Session timeout seconds=0 (0=unlimited)`으로 적용 여부를 확인합니다.

향후 배포 기본값: `ForceAnimationTracking=1`, `LockHmdToBody=1`. INI 항목이 없을 때 사용하는 코드 기본값도 동일합니다. 기존 사용자의 명시적 설정값은 그대로 존중합니다.

## 0.1.10 장면 높이 고정과 누락 가구 시각 모델

설치된 은신 커스텀 스크립트의 실제 키는 `lockHeightToBody`입니다.
장면 중 이 값을 항상 1로 재적용합니다. 33ms 상태 검사에 더해 HIGGS의
PreVrikPreHiggs 콜백에서도 VRIK 업데이트 전에 적용합니다. 별도 INI 옵션은 없습니다.
이는 Papyrus 쓰기 자체를 차단하는 후크가 아니라 VRIK 계산 직전 값을 보정하는 방식입니다.
종료 시 저장값으로 복구하며, 세션 동안 은신 상태가 달라졌으면 설치된 커스텀 정책에
맞춰 은신=0/일반=1로 복구합니다. 원본 Papyrus는 수정하지 않습니다.
기존 `enableHead=1`, ForceAnimationTracking=1, LockHmdToBody=1 기본값도 유지합니다.

`RebuildMissingFurnitureVisual=1` (기본)은 `FixAnimObjectVisibility=1`과 함께
사용합니다. 같은 셀의 SetVehicle 대상이 실제 TESFurniture이고 원본 3D가 없거나
장면 그래프에서 분리됐을 때, 해당 가구의 기본 NIF를 읽어 임시 시각 모델을
배치합니다. 충돌은 제거하고 원본 3D가 돌아오거나 세션이 끝나면 복사본을 제거합니다.
기존 대상 3D의 숨김 해제는 루트뿐 아니라 자식까지 적용합니다.
가구가 처음부터 생성되지 않은 ANIO 소품의 FNIS 이벤트 복원 기능은 아닙니다.
복사본은 원본 참조의 스크립트/작동 상태나 재질 교체를 완전히 재현하지 않습니다.
원치 않는 시각 모델이 나타나면 RebuildMissingFurnitureVisual=0으로 끄고 재시작합니다.
일반 가구 사용으로 세션이 시작되지 않는 경우와 SexLab/OStim 제외 조건은 유지됩니다.

진단 로그: `Pre-VRIK scene height lock callback installed`,
`Scene height lock: override lockHeightToBody -> 1`,
`Visibility: created temporary furniture visual`,
`Visibility: removed temporary furniture visual`, 대상 root/scale 정보.
HIGGS가 없으면 높이 보정은 메인 상태 검사에서만 수행됩니다.
실제 VR 장면에서 은신/비은신 전환, 종료 후 복구, 가구 표시와 잔여 모델을 확인해야 합니다.

## 0.1.11 가구 페이드 및 연결 보정

0.1.10 로그에서 X-CrossPost-Static.nif 모델 로드/복사까지는 성공했지만
실제 표시 여부는 확인되지 않았습니다. 해당 모델의 루트는 BSFadeNode입니다.
임시 복사본은 BSFadeNode 루트를 일반 NiNode로 바꿔 참조 없는 거리 페이드
의존성을 제거하고, 원래 가구의 부모 또는 셀 월드 노드에 연결합니다.
플레이어 골격의 부모를 표시용 월드 부모로 추정하는 처리는 제거했습니다.
원본 가구의 BSFadeNode는 currentFade=1 보정 후 세션 종료 때 저장값을 복구합니다.
임시 복사본은 기존처럼 충돌이 없고 원본 복귀/세션 종료 시 제거합니다.

추가 로그 `Visibility: visual attached`에는 부모 이름/숨김, 메시 수,
참조 위치와 실제 모델 위치, 거리 차이, 최종 스케일 및 숨김 상태를 남깁니다.
`created temporary furniture visual`만으로 실제 표시 성공을 의미하지 않습니다.
높이 고정과 ForceAnimationTracking=1, LockHmdToBody=1, MaxSeconds=0은 유지됩니다.
실제 VR 표시 검증은 필요합니다.

## 0.1.14 시야 기울기 제거 및 가구 좌표 수정

RoomNode를 회전하는 자동 시야 기울기 모듈은 DLL 빌드에서 제거했습니다.
[PoseTilt] INI 항목과 F10 기능도 제거했으며, 기존 INI에 해당 항목이 남아 있어도
읽거나 실행하지 않습니다. P+ 쪽 시점 테스트와 독립적으로 가구 문제를 확인합니다.
기존 LockHmdToBody에 의한 위치 보정, enableHead=1, lockHeightToBody=1,
ForceAnimationTracking=1, MaxSeconds=0 기본값은 유지됩니다.

가구 배치는 복사본 루트의 local 변환을 원래 모델 좌표로 재사용하지 않습니다.
런타임 모델 캐시에 이미 참조 위치가 들어 있으면 가구 좌표를 두 번 더하는
문제가 생길 수 있었고, 기존 로그에서 약 26,633 유닛의 오차가 확인됐습니다.
이제 가구 참조 위치·방향·크기를 기준으로 부모 노드의 로컬 좌표를 계산합니다.
원본 3D가 남아 있으면 원본 월드 위치와 참조 사이의 정상적인 차이만 캡처해
보존합니다. 원본이 없으면 참조 변환을 직접 사용합니다.

노드 연결 뒤 로컬 좌표를 설정하고 실제 월드 위치를 검증합니다.
`Visibility: placement verified error=...`가 배치 오차를 기록합니다.
오차가 크면 부모 변환을 다시 읽어 한 번 재계산하며, 여전히 2 유닛을 넘거나
변환이 유효하지 않으면 잘못 배치된 복사본을 숨기고 `placement rejected`를 남깁니다.
루트 캐시 변환, 원본 위치, 보존 오프셋도 진단 로그에 포함합니다.

기존 FixAnimObjectVisibility=1 / RebuildMissingFurnitureVisual=1 설정으로 사용합니다.
실제 CommonLib NiTransform으로 좌표 중복, 회전·크기 있는 부모, 부모 변경,
원본 오프셋 보존, 원본 없는 재부착과 10,000회 반복 배치를 검증합니다.
게임 내 가구 표시와 검은 화면 전후의 전환은 사용자 재확인이 필요합니다.

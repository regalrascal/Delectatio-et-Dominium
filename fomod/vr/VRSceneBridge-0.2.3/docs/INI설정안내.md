0.2.3: 설정값은 0.2.2와 같습니다. DisableHandPhysics=1일 때 추적 필터 기반 차단과 제한된 접촉/피격 진단을 추가합니다.

## 0.2.2 변경

- `BlockStickMovement=1`: 브리지 장면에서 게임 이동과 점프를 차단합니다. 원본 스틱/QTE 이벤트는 유지합니다. 0이면 두 차단 모두 끕니다.
- `DisableHandPhysics=1`: 조기 HIGGS 충돌 무시, HIGGS 충돌 마스크 0, 바디별 충돌 해제를 함께 적용합니다. 종료 시 저장 상태를 복원합니다. 0이면 해당 차단을 사용하지 않습니다.

시점 설정과 F7/F8은 0.2.1 그대로입니다.

0.2.1: P+ 0.4.25의 늦은 머리 갱신 단계로 적용 시점 변경. 설정 이름과 기본값은 0.2.0과 같습니다.

## 0.2.0 [PoseTilt]

설정은 시작할 때 읽습니다. 전체 값은 같은 파일의 [General]과 독립된 [PoseTilt] 구역에 있습니다.

| 설정 | 기본값 | 게임 내 의미 |
|---|---:|---|
| Enabled | 1 | 브리지 장면의 애니메이션 머리 시점 기울이기 |
| UseAnimationHead | 1 | 머리 방향을 애니메이션에 맡김(enableHead=0). 0은 기존 1 유지 |
| MaxTiltDegrees | 180 | 머리 기준 회전 보정 최대 각도 |
| SmoothingSeconds | 0.25 | 회전 변화 보간 시간, 0이면 즉시 반영 |
| DeadzoneDegrees | 8 | 작은 회전 차이는 보정하지 않음 |
| HideHeadMeshes | 1 | 시야를 가리는 얼굴/머리 장비 렌더 그룹 숨김, 종료 시 복원 |
| CenteredStickTurn | 1 | Look 스틱으로 현재 머리 기준 시선 회전 |
| StickDegreesPerSecond | 90 | Look 스틱 회전 속도 |
| ToggleKey | 118 | 기울이기 OFF/ON 키. 118=F7, 기존 F8 전체 해제와 별개 |
| MaxHeadDistance | 64 | 보정 전 HMD-머리 거리 정상 범위 |
| DistanceGraceSeconds | 0.4 | 일시적인 거리 초과 관찰 시간 |
| PositionSettleSeconds | 0.35 | 위치 안정 후 보정 시작 대기 |
| RecoveryStableSeconds | 0.5 | 복구 후 안정 확인 시간 |
| RecoveryTimeoutSeconds | 3 | 복구 안정화 제한 시간; 초과 시 기울이기 보류 |
| AlignEyes | 1 | 머리 원점 대신 눈 메시 기준으로 HMD 위치를 제한 보정 |
| MaxEyeCorrection | 32 | 일반 눈 위치 보정 최대 거리(게임 단위) |
| ReturnEyeLimit | 128 | HMD 고정 복귀 시 허용할 제한된 보정 거리 |
| UseEyeBindFrame | 1 | 눈 스킨 바인드의 정적 방향 사용. 불가하면 정상 대기 자세로 보정 기준 수집 |
| DiagnosticTrace | 0 | 1이면 상세 프레임 진단 이력 추가 |

SexLab의 RealityGestures 설정은 브리지에 연결하지 않습니다. 손 물리 차단은 기존 DisableHandPhysics이며 양손 시점 회전과 별개입니다. ForceAnimationTracking=1, LockHmdToBody=1 기본값을 유지합니다.

# VRSceneBridge 0.1.14 INI 설정 안내

파일: SKSE/Plugins/VRSceneBridge.ini, [General] 섹션.
설정 변경 후 게임을 완전히 종료하고 재시작해야 합니다. 1=켜기, 0=끄기.

| 설정 | 기본값 | 설명 |
|---|---|---|
| Enabled | 1 | 전체 대체 기능. 0이면 원래 SetVehicle 호출이 실행되어 회전 문제가 돌아올 수 있습니다. |
| BlockStickMovement | 1 | 대체 연결 중 실제 이동 처리 결과(현재/이전 이동값·자동 이동)를 0으로 만듭니다. 키보드 이동도 포함. 시선·HMD·메뉴 입력은 변경하지 않습니다. ControlFallback만 동작 중일 때는 적용하지 않습니다. |
| DiagnosticOnly | 0 | 1이면 기록만 하고 원래 연결을 실행합니다. 회전 방지용 설정이 아닙니다. |
| ForceAnimationTracking | 1 | 0이면 이동·전투 조작이 모두 제한됐을 때만 팔 애니메이션 전환. 1이면 대체/폴백 세션 중 조작 제한과 무관하게 적용. 팔 트래킹 복구는 세션 종료 시 수행합니다. |
| RestrictMarkerToXMarker | 일반 0 / 제한 1 | 0이면 대상 ID 제한 없음. 1이면 기본 마커 0000000E만 허용. SexLab/OStim 등 공통 제외 조건은 두 경우 모두 유지합니다. |
| ControlFallback | 0 | 1이면 SetVehicle 없이도 이동·전투 조작이 모두 제한됐을 때 팔/몸 애니메이션 전환을 시작. 몸 위치 고정이나 이번 이동 차단은 적용하지 않습니다. 장면 외 조작 제한에서도 작동할 수 있습니다. |
| LockBody | 1 | 대체 연결의 몸 표시 위치와 방향을 VRIK로 고정합니다. 실제 차량 물리 연결은 아닙니다. 0으로 해도 원래 연결 차단 및 BlockStickMovement는 유지합니다. |
| AnimateBody | 1 | 애니메이션 전환 중 VRIK의 몸/자세 보정을 끕니다. 0이면 몸/자세 보정을 유지하며 팔/상호작용 손 전환은 계속 적용합니다. |
| LockHmdToBody | 1 | 애니메이션 전환 중에만 적용. 1이면 HMD 위치를 몸에 연결합니다. enableHead는 세션 중 1을 유지합니다. 시선 회전을 강제하지는 않지만 시점 움직임/불편감이 생길 수 있습니다. 스틱 이동 차단 설정과 별개입니다. |
| MaxSeconds | 0 | 0은 무제한. 양수는 선택적 제한 시간(5~1800초). 시간 초과 시 보유 설정과 이동 차단을 해제하며 원래 차량 연결을 복원하지 않습니다. |
| EmergencyVirtualKey | 119 | 실제 키보드의 Win32 가상 키 코드. 119는 F8. 누르면 일시 중지/재개하며 중지 시 설정과 이동 차단을 해제합니다. 재개해도 끝난 연결을 되살리지 않으며 다음 호출부터 적용합니다. |

ScriptPrefixes는 더 이상 사용하지 않으며 남아 있어도 무시합니다.
일반/마커 제한 ZIP은 RestrictMarkerToXMarker 값만 다릅니다. 하나만 활성화하세요.
이동 차단은 조작 허용 플래그를 변경하지 않으므로 팔 전환 조건을 유지시키지는 않습니다.
팔 트래킹 정책은 0.1.3과 동일합니다. 0.1.6부터 물리 손은 DisableHandPhysics로 별도 제어합니다.

## DisableHandPhysics (0.1.6 추가)

- `1` (기본): VRSceneBridge 세션 동안 HIGGS 양손 잡기, 손·무기 물리 충돌 차단.
- `0`: 물리 손을 건드리지 않음.
- `ForceAnimationTracking`, `AnimateBody`와 독립적으로 작동합니다.
- HIGGS API 필요. 설정 변경 후 게임 재시작.
- 종료 후 다음 물리 업데이트에서 복구하며 원래 꺼져 있던 API 기능은 켜지 않습니다.
- 손에 잡힌 물건이 놓일 수 있습니다. SexLab/OStim 인계 이후는 별도 패치의 영역입니다.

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

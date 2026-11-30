# NungEngine 아키텍처 및 게임 기획서

## 1. 프로젝트 비전과 스코프

### 1.1 핵심 목적
**NungEngine**은 상용 엔진에 의존하지 않고, **크로스플랫폼 RHI(Render Hardware Interface)부터 전투 시뮬레이션·애니메이션·네트코드까지 종단 간(End-to-End) 자체 C++20 3D 게임 엔진을 설계·구현**하기 위한 프로젝트다.

- **선행 기반**:
  - [`rotating-cube-3d`](https://github.com/pargame/rotating-cube-3d): 0–9단계 실시간 렌더링 파이프라인의 의미론적 계약 정립
  - [`semantic-rhi-cube`](https://github.com/pargame/semantic-rhi-cube): Metal · Vulkan · Direct3D 12 단일 Thin RHI(v1) 검증
- **레퍼런스 게임**: 3D 아레나 난투형 대전 액션 (장비 탈착·약탈과 실시간 캐릭터 태그 메커니즘 중심)
  - 단순 테크 데모가 아니라, **엔진의 모든 서브시스템(렌더링·애니메이션·입력·전투·물리·AI·네트워크·툴링)을 실제 대전 액션 요구사항으로 검증**하기 위한 구체적 타깃이다.
- **IP 및 저작권 고지**: 아레나 난투형 대전 액션 장르의 메커니즘(4부위 장비 탈착, 실시간 캐릭터 교체 태그)에서만 영감을 얻었으며, 모든 소스 코드·캐릭터·에셋·명칭은 자체 제작한다.

### 1.2 현실적 스코프와 비목표 (Non-Goals)
- **단계적 목표**: **M1–M3 오프라인 1v1(플레이어 vs AI)**으로 전투·엔진 재미를 먼저 완성한 뒤, **M4에서 데디케이티드 서버 기반 2–4인 온라인 대전**(직접 IP/LAN/로컬 루프백)으로 확장한다.
- **비목표 (명시적 제외)**:
  - 최대 16인 대규모 난투(1차 스코프 외)
  - 별도 리슨 서버 분기 및 호스트 마이그레이션(Dedicated-First 단일 경로로 통합)
  - GGPO식 1v1 롤백 넷코드(M5 이후 별도 실험 과제로 보류)
  - 로비·매칭·계정·상점용 HTTP/WebSocket 중앙 서비스(M4까지는 직접 IP/LAN 접속으로 한정)
  - 범용 풀 3D 강체 물리 엔진(아레나 특화 캡슐 컨트롤러 + 판정 볼륨만 구현)
- **콘텐츠와 엔진의 경계**: 실시간 캐릭터 교체 캔슬(Switch Combo)이나 장비 전부 탈락 후 **무장 해제(Disarmed)** 상태 전이 등은 엔진 하드코딩이 아니라 **FSM과 데이터 테이블 위의 콘텐츠 규칙**으로 구현한다.

---

## 2. 전체 아키텍처 및 CMake 타깃 분리

### 2.1 레이어 구조
```
+-------------------------------------------------------------------+
|  Game Layer                                                       |
|  [game_sim]    Combat FSM, 4-Part Equipment Rules, Arena Triggers |
|  [game_ai]     AI Bot Controller: (AiState&, SimState) -> Input   |
|  [game_client] HUD, Camera (viewerEntityId), Presentation Hooks   |
+-------------------------------------------------------------------+
|  Engine Subsystems                                                |
|  [nung_core]     Fixed 60Hz Loop, Math, FileSystem, Time, Handles |
|  [nung_sim]      Arena Physics, Hitbox/Hurtbox, anim_core (CPU)   |
|  [nung_net]      ServerRoom (Authoritative), Client Predict, ENet |
|  [nung_renderer] Scene/Toon/Outline, GPU Skinning, VFX, HUD, ImGui|
|  [nung_audio]    Audio Mixer (Client-only)                        |
+-------------------------------------------------------------------+
|  RHI v2 (Cross-Platform Hardware Abstraction)                     |
|  [nung_rhi]    IDevice · ICommandList · IShader · IPipeline ...   |
|  [Metal (Primary)]   [Vulkan (MoltenVK Smoke)]   [DX12 (CI Check)]|
+-------------------------------------------------------------------+
|  Platform Layer (Client-only)                                     |
|  [nung_platform_sdl] SDL3 Window · Keyboard/Gamepad · Audio Dev   |
+-------------------------------------------------------------------+
```

### 2.2 CMake 타깃 및 헤드리스 서버 격리 규칙
권위 서버가 그래픽스·윈도우 시스템 없이 독립 빌드·실행될 수 있도록 라이브러리와 실행 파일 의존성을 엄격히 분리한다.

- **라이브러리 타깃**:
  - `nung_core`: 수학, 좌표계, 파일시스템(`std::filesystem`), 시간, `EntityId{index, generation}` 핸들 풀, 직렬화, 입력 프레임 구조 (**SDL·RHI 비의존**)
  - `nung_sim`: 경량 아레나 물리, 히트박스/허트박스, `anim_core`(glTF 파싱·CPU 포즈 평가·본 소켓·애니메이션 이벤트 트랙), `game_sim`(전투 FSM·장비 규칙) (**SDL·RHI 비의존**)
  - `nung_ai`: `game_ai` 봇 컨트롤러 (**SDL·RHI 비의존**, 오프라인 클라이언트와 데디 서버 모두에서 공용)
  - `nung_net`: UDP 전송 계층(ENet), 스냅샷 델타 직렬화, **`ServerRoom` 권위 룸 컴포넌트**, 클라이언트 예측/보간 (**SDL·RHI 비의존**)
  - `nung_rhi_metal` / `nung_rhi_vulkan` / `nung_rhi_dx12`: RHI 구현체
  - `nung_renderer`: GPU 스키닝, 텍스처 업로드, 툰/아웃라인/Blob Shadow, VFX, HUD, ImGui 디버그 툴링
  - `nung_platform_sdl`: SDL3 윈도우, 키보드·게임패드 입력 수집, 오디오 디바이스
- **실행 파일 타깃**:
  - `nung_server`: `ServerRoom`을 감싸는 얇은 헤드리스 엔트리포인트 — `nung_core` + `nung_sim` + `nung_ai` + `nung_net`만 링크 (**SDL·RHI 완전 비의존, M1a부터 CI로 강제**)
  - `nung_client`: 전체 타깃 링크
  - `nung_tests`: 헤드리스 단위 테스트 + 저장/복원/재시뮬 해시 테스트

### 2.3 좌표계 · 단위 · 서드파티 규약
- **좌표계 및 단위**: 1 unit = `1.0m`, **오른손 좌표계(Y-up, -Z 전방)**(glTF 2.0 표준 일치), 클립 공간 깊이 `[0, 1]`(Metal/Vulkan/DX12 공통).
- **수학 라이브러리**: `glm` (`GLM_FORCE_DEPTH_ZERO_TO_ONE`, `GLM_FORCE_RADIANS`).
- **서드파티 관리**: CMake `FetchContent`로 버전 고정(`glm`, `cgltf`, `nlohmann/json`, `Dear ImGui`, `ENet`, `Catch2`), 시스템 패키지 의존이 큰 `SDL3`·`Vulkan SDK`·셰이더 컴파일러는 Homebrew/시스템 패키지 우선 탐색 후 폴백한다.

---

## 3. RHI v2 일반화 및 셰이더 크로스 컴파일 설계

### 3.1 M1 이식 전략과 RHI v2 확장 항목
- **M1 착수 방식**: `semantic-rhi-cube`의 RHI v1을 `engine/rhi`로 이식해 **Metal 단일 백엔드**로 즉시 가동한다. v1에 이미 존재하는 `FillMode::Wireframe`과 `setScissor`, 36B 정점(`pos/normal/color`)만으로 M1 그레이박스 전투와 와이어프레임 히트박스 디버그 드로우를 먼저 구현한다.
- **RHI v2 확장 (M2)**:

| 영역 | RHI v1 한계 (`semantic-rhi-cube`) | RHI v2 확장 규격 (`NungEngine`) |
|---|---|---|
| **셰이더 / PSO** | `ShaderPassKind` enum 고정, 백엔드별 수동 셰이더 작성 | `IShader` 핸들 도입, `PipelineDesc`가 VS/FS 핸들 참조 |
| **정점 레이아웃** | `Vertex`(pos/normal/color, 36B) 하드코딩 | `VertexLayoutDesc`(속성 배열·오프셋·스트라이드)로 정적/스키닝/파티클 정점 분리 |
| **텍스처 / 샘플러** | 초기 업로드·밉맵·sRGB·다중 슬롯 부재 | `uploadTexture()` 스테이징 경로, `RGBA8_SRGB` 포맷, 밉맵, 다중 슬롯(`0..N`), `Repeat/Clamp` 샘플러 |
| **블렌딩 상태** | `bool blendEnable` 단일 플래그 | `BlendMode` enum(`None / Alpha / Additive`) + `depthWrite` 독립 조합(파티클·검기·HUD 대응) |
| **대용량 상수 / 본 팔레트** | 유니폼 512B/호출, 링 버퍼 64KB 한계 | `BufferUsage::Storage`(SSBO / StructuredBuffer) 추가 → 본 팔레트(60본 × 64B ≈ 4KB) 및 다수 캐릭터 변환 행렬 전달 |
| **드로우 API / 토폴로지** | `drawIndexed(indexCount)` 단일 호출, `LineList` 부재 | `drawIndexed(indexCount, firstIndex, baseVertex, instanceCount)` + `PrimitiveTopology::TriangleList / LineList` |
| **ImGui / 플랫폼 경계** | `Rhi.hpp`에 `SDL_Window*`, `renderImGui()`, `native()` 노출 | 공용 RHI 헤더에서 SDL·ImGui 제거(`NativeWindowHandle` 불투명 구조체 전달, ImGui는 `nung_renderer`로 분리) |

- **외곽선 & 그림자**: Inverted Hull 외곽선은 기존 `CullMode::Front`를 재사용한다. 초기 그림자는 `Blob Shadow`(접지 원형 쿼드)로 처리하고, 추후 Depth-only Shadow Pass로 확장한다.

### 3.2 단일 셰이더 소스 & 크로스 컴파일 전략 (M2 DoD 필수)
- **채택 경로**: **Slang** 또는 **HLSL → DXC → SPIR-V → SPIRV-Cross → MSL** 중 하나를 M2 초반에 벤치마크해 단일 소스로 고정한다(빌드 타임에 Metal/Vulkan/DX12 타깃 아티팩트 자동 생성).
- **백엔드 검증 정책**:
  - **Metal**: macOS(M4) 로컬 주력 구현 및 실시간 검증
  - **Vulkan**: macOS MoltenVK로 로컬 상시 스모크 테스트
  - **Direct3D 12**: GitHub Actions `windows-latest` CI에서 상시 컴파일 체크 유지, M5에서 기능 동기화 완료

---

## 4. 시뮬레이션 루프, Network-Ready 7대 경계 및 입력/AI 계층

M1–M3에서는 네트워크 코드를 작성하지 않고 오프라인 1v1(나 vs AI)에 집중하되, M4 데디케이티드 서버 전환 시 전투 코어 재작성을 방지하기 위해 아래 **7가지 경계**를 M1a부터 강제한다.

### 4.1 고정 틱 + 순수 `step()` 루프
- **시그니처**: `SimState step(const SimState& prev, const TickInputs& inputs, PresentationEventQueue* outEvents)`
- **고정 틱**: `FIXED_DT = 1.0 / 60.0` (60Hz), 누적 시간 `accumulator`는 최대 4틱으로 클램프한다. 일시정지는 sim 내부 플래그가 아니라 외부에서 `step()`을 호출하지 않는 것으로만 구현한다.
- **렌더 보간**: 클라이언트는 `alpha = accumulator / FIXED_DT`로 이전/현재 스냅샷의 위치·회전을 보간해 출력한다.

### 4.2 Network-Ready 7대 아키텍처 경계
1. **고정 60Hz `step(prev, TickInputs)` 분리**: 시뮬레이션은 전역 상태 없이 입력 구조체로만 전이한다.
2. **`nung_sim`의 SDL·RHI 완전 비의존**: 파일 I/O·시간은 `nung_core`에 두고 서버가 그대로 링크한다.
3. **연출 이벤트 큐 분리**: `nung_sim`은 VFX/SFX를 직접 호출하지 않고 출력 큐로만 방출한다.
4. **안정적 `EntityId{index, generation}` 핸들**: 엔티티 참조에 원시 포인터를 금지한다.
5. **`SimState` 완전성**: 결과에 영향을 주는 모든 상태(**플레이어별 선입력 버퍼·동시 입력 윈도우, RNG 상태, 엔티티 ID 할당기 및 generation, 엔티티별 `hitstopFrames` 카운터, 쿨다운**)는 반드시 `SimState` 안에만 둔다. `static`·싱글톤·AI 내부 상태에 시뮬레이션 상태를 누수시키지 않는다.
6. **로컬 뷰어 추상 & 최대 4슬롯**: `players[2]`·`player0 = 로컬` 하드코딩을 금지한다. 최대 4슬롯 배열 + 활성 플래그를 두고, 카메라와 HUD는 `viewerEntityId` 추상만 참조한다.
7. **상태 기반 연출 재구성 & 순수 포즈 함수**:
   - 연출 이벤트 큐는 로컬 예측 캐릭터의 즉시 반응용으로만 쓰고, 원격 보간 캐릭터의 연출은 스냅샷 상태 변화량(`stateId`, `stateEnterTick`, 피격 카운터)으로 재구성할 수 있게 설계한다.
   - 애니메이션 포즈는 렌더러 독자 타이머가 아니라 **`f(stateId, stateFrame, alpha)` 순수 함수**로 평가해 보정·보간 시 어긋남을 막는다.

### 4.3 입력 계층 · 양자화 · 누락 정책
- **`InputFrame` (매 틱 원시 입력)**:
  - 버튼 비트마스크(`Attack`, `Jump`, `Guard`, `Skill1..4`, `SwapHero`)
  - **양자화된 월드 이동 방향**(`int8` x/y 또는 `int16` 양자화 카메라 yaw) — float 직렬화 오차와 카메라 비의존 서버 재현 문제를 방지한다.
  - 타깃 선택/락온 `EntityId` (클라이언트의 '의도'일 뿐이며 M4 권위 서버에서 유효성을 재검증한다).
- **`TickInputs` (최대 4슬롯 인덱싱)**:
  - 슬롯별 `InputFrame` + `bool missing`(입력 누락 플래그)를 둔다.
  - **누락 처리 규칙**: 누락 시 최대 2틱까지 직전 이동 입력만 유지하고 버튼은 미입력 처리, 이후에는 완전 중립 입력으로 채우며 **실제 적용된 최종 입력을 리플레이에 기록**한다.
- **입력 기록 / 재생**: 매 틱 적용된 `TickInputs`를 직렬화해 저장·재생한다.

### 4.4 AI 봇 컨트롤러 (`nung_ai`)
- **인터페이스**: `InputFrame evaluateAi(AiState& ai, const SimState& state, uint8_t slot)`
  - `AiState`는 `SimState` 바깥에 두며 AI용 난수는 sim RNG와 완전히 분리한다.
  - 리플레이에는 AI가 생성한 `InputFrame`을 기록하므로 AI 자체가 결정론일 필요가 없으며, M4 데디 서버의 봇(빈 슬롯 충원 또는 접속 끊김 슬롯 인계)으로 그대로 재사용한다.
- **단계적 구현**: M1a에서는 헤드리스 검증용 **최소형 시드/스크립트 봇**, M1b에서는 거리 유지·공격·가드·낙사 회피·장비 줍기·태그 판단을 갖춘 **1v1 대전 AI 봇**을 구현한다.

### 4.5 결정론 정책
- **동일 빌드·동일 아키텍처 결정론 보장**: `-ffast-math` 금지, 안정적 `EntityId` 기반 컨테이너 순회 순서 고정(`unordered_map` 순회 금지), RNG 상태 `SimState` 내장.
- **이기종 플랫폼 정책**: arm64 클라이언트 ↔ x64 서버 간 미세 부동소수점 차이는 best-effort로 두고 권위 서버 스냅샷 보정으로 흡수한다.

---

## 5. 전투 코어, 이벤트 분리 및 모듈형 장비 데이터

### 5.1 프레임 데이터 FSM & 이벤트 트랙 분리
캐릭터 상태는 `Idle / Move / Dash / Jump / Attack / Guard / Hitstun / Airborne / Knockdown / Wakeup / Skill`로 구성하며, 각 액션은 **선딜(Startup) – 활성(Active) – 후딜(Recovery)** 프레임 구간을 데이터로 정의한다.

- **히트스톱**: 월드를 멈추지 않고 **엔티티별 `hitstopFrames` 카운터**를 `SimState`에 두어 타격자·피격자만 정지 프레임 동안 경직시킨다.
- **이벤트 트랙 이중 분리**:
  1. **시뮬레이션 이벤트 (`nung_sim` 직접 실행)**: `EnableHitbox(id, localOffset, shape, knockback, hitstun)`, `DisableHitbox`, `OpenCancelWindow`, `ApplyRootMotion`, `SetInvulnerable`. (M1은 캐릭터 로컬 오프셋으로 시작, 필요 시 M3에서 `anim_core` 본 소켓으로 확장).
  2. **연출 이벤트 (`PresentationEventQueue` 방출)**: `SpawnVFX(id, socket)`, `PlaySFX(id)`, `CameraShake(intensity)`. 서버는 무시하며, 클라이언트는 **`(tick, EntityId{index, generation}, eventIndex)`** 키로 중복 제거한다. 원격 캐릭터는 스냅샷 상태 변화량으로 연출을 재구성한다.

### 5.2 장비 중심 모듈형 데이터 구조
```
HeroInstance (EntityId{index, generation})
 ├── BaseSkeleton & BaseStats (이동 속도, 기본 체력)
 ├── EquipmentSlots[4]
 │    ├── Weapon   (기본 공격 세트 + 무기 스킬 + 메시 + 소켓)
 │    ├── Helmet   (투구 스킬 + 메시 + 소켓)
 │    ├── Armor    (갑옷 스킬 + 메시 + 소켓)
 │    └── Cloak    (망토/장신구 스킬 + 메시 + 소켓)
 └── CombatState (FSM 상태, stateFrame, hitstopFrames, 입력 버퍼, 게이지)
```
- **콘텐츠 규칙**:
  - 피격 조건 충족 시 장착 슬롯 1개가 탈락해 결정론적 순서로 **필드 드롭 아이템 엔티티**(`SimState` 내 ID 할당기 사용)로 스폰되며, 동시 줍기 충돌은 결정론적 슬롯 우선순위/서버 권위로 판정한다.
  - 4개 슬롯이 모두 비면 **무장 해제(Disarmed)** 상태(기본 타격만 가능, 추가 피격 시 KO)로 전이한다.
  - **실시간 캐릭터 태그(Switch Combo)**: 덱의 다른 캐릭터로 교체 시 현재 위치·속도·상대 에어본 상태를 유지한 채 장착 메시와 장비 스킬 세트만 즉시 전환한다.

---

## 6. 렌더링 · 애니메이션 · 경량 물리 · UI/툴링

- **애니메이션 분리**: `anim_core`(glTF 파싱, CPU 포즈·소켓 평가, 이벤트 트랙 — 서버 공용)와 `nung_renderer`(GPU 스키닝 SSBO 업로드, 텍스처 업로드 — 클라이언트 전용)로 분리한다.
- **스타일라이즈드 렌더링**: Ramp 텍스처 기반 2–3단 툰 셰이딩 + 림 라이트 + `CullMode::Front` Inverted Hull 아웃라인 + Blob Shadow.
- **전투 VFX**: 무기 소켓 궤적 리본 트레일(검기) + 인스턴싱 빌보드 파티클(피격 스파크, 먼지, 스킬 오라).
- **경량 아레나 물리**: 캡슐 캐릭터 컨트롤러 + 정적 아레나 콜라이더(AABB/다층 발판) + 낙사(Drop Zone) 트리거.
- **HUD & 툴링**: 게임 HUD(SDF/비트맵 폰트, HP 바, 4부위 쿨다운, 닉네임)는 자체 렌더러로 구현하고, ImGui는 개발자 도구(히트박스 오버레이, M1b 이후 프레임 데이터 편집기) 전용으로 유지한다.
- **가변 렌더링 FPS 및 그래픽 품질 스케일링**: 시뮬레이션 틱(60Hz 고정)과 독립적으로 화면 출력은 가변 `dt` 기반 무제한/제한 FPS(60·120·240Hz·VSync On/Off)를 지원한다. 텍스처 품질(Mipmap 레벨 상한 / `mipBias`), 렌더 스케일(50%–100%), MSAA(`1×/4×`), 그림자(Off/Blob/ShadowMap), 아웃라인, 파티클 밀도는 런타임 그래픽 설정(`GraphicsSettings`)으로 가변 조절한다.

---

## 7. 네트워크 아키텍처 (M4 Dedicated-First)

- **단일 경로 원칙 (Dedicated-First)**:
  - 권위 룸 로직은 `nung_net`의 **`ServerRoom` 라이브러리 컴포넌트**로 구현하고, `nung_server`는 이를 감싸는 얇은 헤드리스 실행 파일로 구성한다.
  - 별도 리슨 서버 분기를 만들지 않는다. 로컬 테스트·친선전 호스팅이 필요할 때는 동일한 `ServerRoom`을 로컬 루프백(`127.0.0.1`)으로 실행한다(자식 프로세스 vs 클라이언트 내 스레드 여부는 M4 착수 시 결정).
  - **공정성 정책**: 루프백 호스트는 지연 0ms 이점이 있으므로 **로컬 테스트·친선전 전용**으로 규정하며, 공정 대전은 원격 데디케이티드 서버만 사용한다.
- **동기화 모델**: **권위 서버(`ServerRoom`) + 자기 캐릭터 클라이언트 예측·보정(Prediction/Reconciliation) + 타 캐릭터 보간(Interpolation) + 서버 측 지연 보상(Lag Compensation)**. 클라이언트가 보낸 타깃 ID 등 의도 입력은 서버가 유효성을 재검증한다.
- **전송 계층**: UDP(`ENet`) 직접 IP/LAN 접속 — 클라이언트 60Hz 입력 송신, 서버 20–30Hz 스냅샷 델타 브로드캐스트. 접속 끊김 슬롯은 AI 봇 인계 옵션을 지원한다.

---

## 8. 마일스톤 로드맵 및 자동 검증(CI)

| 마일스톤 | 목표 | 완료 기준 (Definition of Done) |
|---|---|---|
| **M0. 기반 구축** | 리포지토리·기획서·규약 확정 | 기획서 합의 완료, MIT LICENSE 및 Public GitHub 게시 |
| **M1a. 전투 코어 & 헤드리스 기반** | 1v1 기본 타격 + 7대 경계·해시 검증 확립 | RHI v1(Metal) 이식, 고정 60Hz 순수 `step()` + 렌더 보간, `SimState` 완전성, `FillMode::Wireframe` 히트박스, **저장→복원→재시뮬 해시 테스트**, 최소형 시드 봇 기반 **`nung_server` 헤드리스 1판 실전 실행 해시 검증**, 디버그 틱별 해시 로그 |
| **M1b. 오프라인 1v1 (나 vs AI)** | 로스트사가식 핵심 재미 검증 | 1v1 대전 AI 봇, 4부위 장비 탈착·드롭·무장 해제(Disarmed), 실시간 태그 콤보, 낙사(Drop Zone), **로컬 입력 지연 주입(4–8틱) 옵션**(체감 지연·프레임 데이터 튜닝 확인 전용 — 예측·보정 검증 장치 아님), (선택) 프레임 데이터 편집기 |
| **M2. RHI v2 일반화** | 게임용 크로스플랫폼 RHI 완성 | **단일 셰이더 크로스 컴파일 파이프라인 확정**, `IShader`, 가변 정점 레이아웃, 텍스처 업로드·다중 슬롯, `BlendMode`, SSBO, 인스턴싱, `LineList` 디버그 드로우, ImGui/SDL 경계 분리 |
| **M3. 에셋·애니메이션 연동** | 실제 3D 캐릭터와 장비 모듈 적용 | `glTF 2.0` 로드, `anim_core` CPU/이벤트 분리, GPU 스키닝, 본 소켓 4부위 장착, 순수 포즈 함수 `f(stateId, stateFrame, alpha)` 및 연출 중복 제거 검증 |
| **M4. 2–4인 데디케이티드 멀티** | 저지연 온라인 대전 동기화 | `ServerRoom` 권위 서버(UDP/ENet 직접 IP·LAN·루프백), 예측·보정, 타인 보간, 서버 지연 보상, **동일 입력 시퀀스 오프라인 `step()` vs 루프백 서버 최종 해시 일치 검증**, 빈 슬롯 봇 충원 2–4인 루프백 테스트 |
| **M5. 마감 & 백엔드 동기화** | 비주얼·타격감 완성 및 멀티 OS 포팅 | 툰 셰이딩·아웃라인·Blob Shadow, 검기 트레일·파티클, 오디오·HUD, Vulkan/DX12 백엔드 기능 동기화 완료 |

### CI 및 자동 검증 정책
- **macOS CI**: `nung_server` 헤드리스 빌드 + AI vs AI 1판 실전 해시 검증 + `nung_client`(Metal) 빌드 + `nung_tests`(저장→복원→재시뮬 해시 테스트). 해시 테스트는 **동일 바이너리·동일 아키텍처 범위 내에서만** 검증하며 arm64↔x64 이기종 해시 차이는 실패로 보지 않는다.
- **Windows CI (`windows-latest`)**: `nung_rhi_dx12` 컴파일 체크 상시 유지.

---

## 9. 디렉터리 구조

```text
NungEngine/
├── CMakeLists.txt
├── LICENSE                       # MIT License
├── README.md
├── docs/
│   └── engine-design-spec.md     # 본 기획서
├── engine/
│   ├── core/                     # nung_core (고정 틱, 수학, 파일시스템, 시간, EntityId, 직렬화)
│   ├── sim/                      # nung_sim  (아레나 물리, 히트박스, anim_core)
│   ├── net/                      # nung_net  (ENet, ServerRoom, 예측/보간, 스냅샷)
│   ├── rhi/                      # nung_rhi  (RHI v2 공용 인터페이스)
│   │   ├── metal/                # Metal 백엔드 (주력)
│   │   ├── vulkan/               # Vulkan 백엔드 (MoltenVK 스모크 → M5 완성)
│   │   └── dx12/                 # Direct3D 12 백엔드 (CI 체크 → M5 완성)
│   ├── renderer/                 # nung_renderer (GPU 스키닝, 툰/아웃라인, VFX, HUD, ImGui)
│   ├── platform/                 # nung_platform_sdl (SDL3 윈도우·입력·오디오 디바이스)
│   └── audio/                    # nung_audio (오디오 믹서)
├── game/
│   ├── sim/                      # game_sim    (전투 FSM, 4부위 장비 규칙, 아레나 룰)
│   ├── ai/                       # game_ai     (AiState, 1v1·다인 봇 컨트롤러)
│   ├── client/                   # game_client (viewerEntityId 카메라, HUD, 연출 소비)
│   └── data/                     # 캐릭터·장비·프레임 데이터 JSON
├── apps/
│   ├── client/                   # nung_client 엔트리포인트
│   └── server/                   # nung_server 얇은 헤드리스 엔트리포인트 (ServerRoom 래퍼)
├── tests/                        # nung_tests  (단위 테스트, 저장·복원·재시뮬 해시 테스트)
└── assets/                       # 단일 소스 셰이더, 테스트 glTF, 텍스처, 오디오
```

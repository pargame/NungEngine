# NungEngine

**NungEngine**은 자체 크로스플랫폼 RHI(Render Hardware Interface) 위에 구축하는 **C++20 3D 액션 대전 게임 엔진** 프로젝트입니다.  
3D 렌더링의 의미론적 설계([`rotating-cube-3d`](https://github.com/pargame/rotating-cube-3d))와 3-백엔드 Thin RHI 실험실([`semantic-rhi-cube`](https://github.com/pargame/semantic-rhi-cube))에서 검증한 렌더링 코어를 실전 게임 엔진 아키텍처로 통합·확장하는 것을 목표로 합니다.

## 프로젝트 목표
- **엔진 목표**: `Metal · Vulkan · Direct3D 12`를 단일 RHI 추상화와 단일 셰이더 크로스 컴파일 파이프라인으로 통합한 자체 3D 엔진 구축 (macOS Metal 선행 구현, MoltenVK 로컬 스모크 · DX12 CI 컴파일 상시 검증)
- **레퍼런스 게임 목표**: 3D 아레나 난투형 대전 액션 (M1–M3 오프라인 1v1 플레이어 vs AI 우선 완성 → M4 데디케이티드 서버 2–4인 확장)
  - 고정 60Hz 프레임 데이터 기반 전투(FSM · 히트박스/허트박스 · 엔티티별 히트스톱 · 넉백 · 낙사)
  - 공통 스켈레톤 + 본 소켓 기반 **4부위 장비(무기·투구·갑옷·망토) 실시간 탈착·드롭·교체** 및 **실시간 캐릭터 태그 콤보**
  - **Dedicated-First** 헤드리스 권위 서버(`nung_server` / `ServerRoom`) 기반 2–4인 멀티플레이(클라이언트 예측 · 타인 보간 · 서버 지연 보상)

> **IP 및 저작권 고지**: 본 프로젝트의 레퍼런스 게임은 아레나 난투형 대전 액션 장르의 메커니즘(장비 탈착·캐릭터 태그)에서만 영감을 얻은 오리지널 설계이며, 모든 소스 코드·캐릭터·에셋·명칭은 자체 제작합니다.

## 설계 문서
- **전체 기획 및 아키텍처 설계서**: [docs/engine-design-spec.md](docs/engine-design-spec.md)

## 마일스톤 로드맵
| 단계 | 목표 | 핵심 산출물 |
|---|---|---|
| **M0** | 리포지토리 구성 및 기획 확정 | 아키텍처 기획서, MIT 라이선스, 디렉터리·타깃 규격 확정 |
| **M1a** | 전투 시뮬레이션 코어 & 헤드리스 기반 | RHI v1(Metal) 이식, 고정 60Hz 순수 `step()` + 렌더 보간, `SimState` 완전성, `FillMode::Wireframe` 히트박스, 저장·복원·재시뮬 해시 테스트, 최소형 봇 기반 `nung_server` 헤드리스 1판 검증 |
| **M1b** | 오프라인 1v1 (나 vs AI) 아레나 규칙 | 1v1 대전 AI 봇, 4부위 장비 탈착·드롭·무장 해제(Disarmed), 실시간 캐릭터 태그 콤보, 낙사(Drop Zone), 로컬 입력 지연 주입(4–8틱) 테스트, (선택) 프레임 데이터 편집기 |
| **M2** | RHI v2 일반화 & 셰이더 파이프라인 | 단일 셰이더 크로스 컴파일, `IShader`, 가변 정점 레이아웃, 텍스처 업로드·다중 슬롯, `BlendMode`, SSBO, 인스턴싱, `LineList` 디버그 드로우 |
| **M3** | 에셋·애니메이션 연동 | `glTF 2.0` 로더, `anim_core`(CPU 포즈·이벤트 분리), GPU 스키닝, 본 소켓 4부위 장착, 순수 포즈 함수 `f(stateId, stateFrame, alpha)` |
| **M4** | 2–4인 데디케이티드 멀티플레이 | `ServerRoom` 권위 서버(UDP/ENet 직접 IP·LAN·로컬 루프백), 클라이언트 예측·보정, 타인 보간, 서버 지연 보상, 오프라인 vs 루프백 해시 일치 검증 |
| **M5** | 스타일라이즈드 마감 & 백엔드 동기화 | 툰 셰이딩·아웃라인·Blob Shadow, 검기 트레일·파티클, 오디오·HUD, Vulkan/DX12 백엔드 기능 동기화 |

## 개발 환경 및 라이선스
- **주 개발 환경**: macOS (Apple Silicon M4, 16GB 통합 메모리), C++20, CMake + Ninja, SDL3
- **라이선스**: [MIT License](LICENSE)

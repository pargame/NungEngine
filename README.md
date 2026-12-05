# NungEngine

**NungEngine**은 자체 크로스플랫폼 RHI(Render Hardware Interface) 위에 구축하는 **C++20 3D 액션 게임 엔진** 프로젝트입니다.  
3D 렌더링의 의미론적 설계([`rotating-cube-3d`](https://github.com/pargame/rotating-cube-3d))와 Thin RHI 실험실([`semantic-rhi-cube`](https://github.com/pargame/semantic-rhi-cube))을 바탕으로, **데이터 드리븐 규칙 확장과 AI-Native 워크플로(스키마·MCP·헤드리스 검증)**를 지향하는 자체 엔진을 구축합니다.

## 핵심 방향
- **RHI 추상화**: `Metal` 선행 구현 → `Vulkan` / `Direct3D 12` 점진 동기화, 상위 엔진은 `rhi::` 인터페이스만 의존
- **시뮬레이션·표현 완전 분리**: 고정 틱 순수 `step()` 시뮬레이션(SDL·RHI 비의존, 헤드리스 서버 공용) + 가변 FPS 보간 렌더링 & 가변 그래픽 품질
- **유연한 데이터 드리븐 규칙**: 장비 슬롯 수·탈착·캐릭터 스위칭·게임 모드를 하드코딩하지 않고 데이터로 조합
- **AI-Native 하네스**: 무거운 GUI 에디터 대신 선언적 데이터 + 스키마 검증 + 라이브 제어(MCP) + 헤드리스 자동 테스트로 확장

## 설계 문서
- **핵심 아키텍처 및 최소 규칙**: [docs/engine-design-spec.md](docs/engine-design-spec.md)

## OS별 지원 범위
- **전 OS (macOS / Linux / Windows)**: 헤드리스 시뮬레이션 서버(`nung_server`) 및 결정론 테스트(`nung_tests`)
- **macOS (Metal)**: 아레나 그래픽 클라이언트(`nung_client`, `SDL3` + Metal RHI) — Vulkan / Direct3D 12 클라이언트는 순차 확장 예정

## 빠른 시작 (원커맨드 환경 셋업 및 빌드)

### 1. 환경 셋업 (클론 후 최초 1회)
OS와 패키지 매니저를 자동 판별해 필요한 도구(`git`, C++20 컴파일러, `CMake >= 3.24`, `Ninja`, macOS의 경우 `SDL3`)를 설치·업그레이드합니다.

```bash
# macOS / Linux (Windows Git Bash에서 실행 시 setup.ps1로 자동 전달)
./scripts/setup.sh
```

```powershell
# Windows (PowerShell)
.\scripts\setup.ps1
```

현재 설치 상태와 버전만 확인하려면 진단 옵션을 사용합니다.

```bash
./scripts/setup.sh --check          # macOS / Linux
.\scripts\setup.ps1 -Check          # Windows
```

> **최초 1회 수동 승인이 필요한 예외 구간**: OS 보안 정책상 macOS의 Xcode Command Line Tools 설치 팝업 승인, Windows의 관리자 권한(UAC) 승인 및 Visual Studio Build Tools 설치 후 터미널 재시작은 1회 수동 진행이 필요합니다.

### 2. 빌드 및 실행

**macOS / Linux**
```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
./build/dev/nung_server   # 헤드리스 시뮬레이션 검증 (SDL·RHI 비의존)
./build/dev/nung_client   # 아레나 클라이언트 실행 (macOS)
```

**Windows (PowerShell)**
```powershell
cmake --preset dev-win
cmake --build --preset dev-win
ctest --preset dev-win
.\build\dev-win\Debug\nung_server.exe
```

> **개발 빌드 참고**: `nlohmann_json`과 macOS `SDL3`는 시스템 패키지를 우선 사용하고, 미설치 시 CMake `FetchContent`로 자동 폴백됩니다(네트워크 및 `git` 필요). `data/tuning`은 작업 디렉터리 기준 탐색 후 빌드 시점의 소스 경로로 폴백되므로, 리포지토리 디렉터리를 이동한 경우 `cmake --preset ...`를 다시 실행하세요. 배포용 번들 패키징은 별도 범위입니다.

## 라이선스
- [MIT License](LICENSE)

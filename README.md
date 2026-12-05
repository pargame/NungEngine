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

## OS별 지원 범위 및 최소 요구사항
- **전 OS (macOS / Linux / Windows)**: 헤드리스 시뮬레이션 서버(`nung_server`) 및 결정론 테스트(`nung_tests`)
- **macOS (Metal)**: 아레나 그래픽 클라이언트(`nung_client`, `SDL3` + Metal RHI) — Vulkan / Direct3D 12 클라이언트는 순차 확장 예정
- **최소 툴체인**: `CMake >= 3.24`, C++20 컴파일러 (Apple Clang / GCC 11+ / Clang 14+ / MSVC 2022+)

---

## 빠른 시작 (스텝 바이 스텝)

### 0. 사전 준비 (`git` 확보 — 아무것도 설치되지 않은 새 PC 기준)
리포지토리를 내려받기 위해 `git`이 먼저 필요합니다. 이미 `git`이 설치되어 있다면 **1단계**로 바로 넘어가세요.

- **macOS**: 터미널에서 `git --version` 실행 → Xcode Command Line Tools 설치 팝업이 뜨면 **설치/동의** 클릭 후 완료 대기
- **Windows (PowerShell)**:
  ```powershell
  winget install --id Git.Git -e --accept-package-agreements --accept-source-agreements
  ```
  설치 완료 후 **새 PowerShell 창을 열어** 진행하세요. (`winget`이 없다면 GitHub 상단 `Code → Download ZIP`으로 내려받아 압축 해제 가능)
- **Linux**:
  ```bash
  sudo apt update && sudo apt install -y git   # Ubuntu / Debian (Fedora: dnf, Arch: pacman)
  ```

### 1. 리포지토리 클론 및 이동
```bash
git clone https://github.com/pargame/NungEngine.git
cd NungEngine
```

### 2. 원커맨드 환경 셋업 실행
OS와 패키지 매니저를 자동 판별해 필요한 도구(`git`, C++20 컴파일러, `CMake >= 3.24`, `Ninja`, macOS의 경우 `SDL3`)를 설치·업그레이드합니다. 여러 번 실행해도 안전(멱등)합니다.

```bash
# macOS / Linux (Windows Git Bash에서 실행 시 setup.ps1로 자동 전달)
./scripts/setup.sh
```

```powershell
# Windows (PowerShell — 기본 ExecutionPolicy 차단 우회 포함)
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\setup.ps1
```

#### 2-1. OS별 최초 1회 수동 승인 체크리스트
OS 보안 정책상 아래 구간에서는 스크립트가 멈추거나 팝업을 띄웁니다. 안내에 따라 1회 승인하면 이후부터는 전부 자동입니다.

| OS | 멈추는 지점 | 다음 행동 |
|---|---|---|
| **macOS** | Xcode CLT 설치 팝업 | **설치/동의** 완료 후 `./scripts/setup.sh` 재실행 |
| **macOS** | Homebrew 최초 설치 시 비밀번호·Enter 프롬프트 | macOS 계정 비밀번호 입력 후 `Enter`로 진행 |
| **macOS** | Apple Silicon Homebrew 신규 설치 직후 `cmake` 미인식 | `~/.zprofile`에 자동 추가되므로 **새 터미널 창** 열기 (또는 `eval "$(/opt/homebrew/bin/brew shellenv)"`) |
| **Windows** | `winget` / Visual Studio Build Tools 설치 시 UAC 팝업 | **예(승인)** 클릭 → VS Build Tools 진행 창이 닫힐 때까지 대기(수 GB 다운로드) → 완료 후 **새 PowerShell 창** 열기 |
| **Linux** | `sudo` 패키지 설치 프롬프트 | 계정 비밀번호 입력 (Ubuntu 22.04 등 구버전 CMake는 Kitware APT / `pipx`로 자동 업그레이드) |

### 3. 새 터미널에서 환경 확인
설치 직후 PATH 반영 여부와 도구 버전을 진단 모드로 확인합니다.

```bash
# macOS / Linux
./scripts/setup.sh --check
```

```powershell
# Windows (PowerShell)
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\setup.ps1 -Check
```

### 4. 빌드, 테스트 및 실행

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

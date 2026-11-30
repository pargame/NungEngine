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

## 빌드 및 실행 (macOS / Metal)
```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
./build/nung_server   # 헤드리스 시뮬레이션 검증 (SDL·RHI 비의존)
./build/nung_client   # 아레나 클라이언트 실행
```

## 라이선스
- [MIT License](LICENSE)

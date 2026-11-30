#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace nung {

// 엔진 슬롯 상한. 실제 인원은 모드 데이터(mode.json spawns)가 정한다.
inline constexpr uint32_t kMaxPlayers = 16;
inline constexpr double kFixedDt = 1.0 / 60.0;
inline constexpr float kFixedDtF = 1.0f / 60.0f;

struct EntityId {
    uint32_t index = 0;
    uint32_t generation = 0;

    constexpr bool valid() const noexcept { return generation != 0; }
    constexpr bool operator==(const EntityId& o) const noexcept {
        return index == o.index && generation == o.generation;
    }
    constexpr bool operator!=(const EntityId& o) const noexcept { return !(*this == o); }
};

enum InputButtons : uint16_t {
    kBtnNone   = 0,
    kBtnJump   = 1 << 0,
    kBtnAttack = 1 << 1,
    kBtnGuard  = 1 << 2,
    kBtnDash   = 1 << 3,
};

struct InputFrame {
    int8_t   moveX = 0;
    int8_t   moveZ = 0;
    uint16_t buttons = kBtnNone;
    EntityId targetIntent{};
};

struct SlotInput {
    InputFrame frame{};
    bool       missing = false;
};

struct TickInputs {
    std::array<SlotInput, kMaxPlayers> slots{};
};

enum class PresentationEventKind : uint8_t {
    HitSpark = 0,
    JumpDust = 1,
};

struct PresentationEvent {
    uint32_t              tick = 0;
    EntityId              entity{};
    uint16_t              eventIndex = 0;
    PresentationEventKind kind = PresentationEventKind::HitSpark;
};

struct PresentationEventQueue {
    std::vector<PresentationEvent> events;

    void clear() { events.clear(); }
    void push(const PresentationEvent& e) { events.push_back(e); }
};

} // namespace nung

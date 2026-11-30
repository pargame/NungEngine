#pragma once

#include <array>
#include <cstdint>
#include <vector>
#include "core/Math3D.hpp"
#include "core/Types.hpp"

namespace nung {

static_assert(kMaxPlayers <= 8, "attackHitMask is a uint8_t bitmask over player slots");

// 8-way direction table (no trig in simulation):
// 0: +Z (S), 1: +X+Z (SE), 2: +X (E), 3: +X-Z (NE),
// 4: -Z (N), 5: -X-Z (NW), 6: -X (W), 7: -X+Z (SW)
inline constexpr float kInvSqrt2 = 0.7071067811865475f;
inline constexpr std::array<Vec3, 8> kDir8Forward = {{
    { 0.0f,       0.0f,  1.0f      },
    { kInvSqrt2,  0.0f,  kInvSqrt2 },
    { 1.0f,       0.0f,  0.0f      },
    { kInvSqrt2,  0.0f, -kInvSqrt2 },
    { 0.0f,       0.0f, -1.0f      },
    {-kInvSqrt2,  0.0f, -kInvSqrt2 },
    {-1.0f,       0.0f,  0.0f      },
    {-kInvSqrt2,  0.0f,  kInvSqrt2 },
}};

constexpr Vec3 forwardFromDir8(int8_t dir8) noexcept {
    const int idx = (dir8 >= 0 && dir8 < 8) ? static_cast<int>(dir8) : 0;
    return kDir8Forward[static_cast<size_t>(idx)];
}

enum class FighterAction : uint8_t {
    Idle = 0,
    Move = 1,
    Run = 2,
    Airborne = 3,
    Attack = 4,
    Hitstun = 5,
};

enum class AttackPhase : uint8_t {
    None = 0,
    Windup = 1,
    Active = 2,
    Recovery = 3,
};

struct FighterSpec {
    float   capsuleRadius = 0.45f;
    float   capsuleHalfSegment = 0.30f; // total height = (0.45 + 0.30) * 2 = 1.50m
    float   walkSpeed = 5.5f;
    float   runSpeed = 9.5f;
    float   airAccel = 18.0f;
    float   airMaxControlSpeed = 5.5f;
    float   jumpVelY = 8.5f;
    float   gravity = -22.0f;
    float   knockbackDragPerSec = 14.0f;
    float   arenaHalfExtent = 7.5f;
    uint8_t doubleTapWindowFrames = 12;

    constexpr float totalHeight() const noexcept { return (capsuleRadius + capsuleHalfSegment) * 2.0f; }
};

struct AttackSpec {
    uint16_t startupFrames = 4;
    uint16_t activeFrames = 6;
    uint16_t recoveryFrames = 10;
    uint16_t hitstopFrames = 4;
    uint16_t hitstunFrames = 16;
    float    hitboxForwardOffset = 0.95f;
    float    hitboxHeightOffset = 0.85f; // measured from feet origin (pos.y = 0)
    float    hitboxRadius = 0.62f;
    float    knockbackHorizontal = 10.5f;
    float    knockbackUpward = 5.2f;

    constexpr uint16_t totalFrames() const noexcept {
        return static_cast<uint16_t>(startupFrames + activeFrames + recoveryFrames);
    }
};

inline constexpr FighterSpec kFighterSpec{};
inline constexpr AttackSpec  kBasicAttack{};

constexpr AttackPhase phaseOf(const AttackSpec& spec, uint16_t stateFrame) noexcept {
    if (stateFrame < spec.startupFrames) return AttackPhase::Windup;
    if (stateFrame < spec.startupFrames + spec.activeFrames) return AttackPhase::Active;
    if (stateFrame < spec.totalFrames()) return AttackPhase::Recovery;
    return AttackPhase::None;
}

struct FighterState {
    EntityId      id{};
    bool          active = false;
    Vec3          pos{0.0f, 0.0f, 0.0f}; // Feet origin: pos.y = 0 on ground
    Vec3          vel{0.0f, 0.0f, 0.0f};
    int8_t        facingDir8 = 0;
    FighterAction action = FighterAction::Idle;
    uint16_t      stateFrame = 0;
    uint16_t      hitstopFrames = 0;
    uint16_t      hitstunDuration = 0;
    uint8_t       attackHitMask = 0;
    uint8_t       attackBufferFrames = 0;
    uint8_t       jumpBufferFrames = 0;
    uint16_t      prevButtons = kBtnNone;
    uint8_t       missingStreak = 0;
    int8_t        lastMoveX = 0;
    int8_t        lastMoveZ = 0;
    int8_t        prevDir = -1;
    int8_t        tapDir = -1;
    uint8_t       tapFrames = 0;
    bool          grounded = true;
};

struct SimState {
    uint32_t tick = 0;
    uint64_t rngState = 0x9E3779B97F4A7C15ULL;
    uint32_t nextEntityIndex = 1;
    uint32_t nextGeneration = 1;
    std::array<FighterState, kMaxPlayers> fighters{};
};

SimState createInitialSimState();
SimState step(const SimState& prev, const TickInputs& inputs, PresentationEventQueue* outEvents = nullptr);
void enterAction(FighterState& fighter, FighterAction nextAction, bool forceReset = false) noexcept;

std::vector<uint8_t> serializeSimState(const SimState& state);
bool deserializeSimState(const std::vector<uint8_t>& bytes, SimState& outState);
uint64_t hashSimState(const SimState& state);

const FighterState* findFighterById(const SimState& state, EntityId id) noexcept;

} // namespace nung

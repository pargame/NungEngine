#pragma once

#include <array>
#include <cstdint>
#include <vector>
#include "core/Math3D.hpp"
#include "core/Types.hpp"

namespace nung {

static_assert(kMaxPlayers <= 8, "attackHitMask is a uint8_t bitmask over player slots");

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
    Vec3  hurtboxSize{0.9f, 1.0f, 0.9f};
    float walkSpeed = 5.5f;
    float runSpeed = 9.5f;
    float airAccel = 18.0f;
    float airMaxControlSpeed = 5.5f;
    float jumpVelY = 8.5f;
    float gravity = -22.0f;
    float knockbackDragPerSec = 14.0f;
    float arenaHalfExtent = 7.5f;
    uint8_t doubleTapWindowFrames = 12;

    constexpr float halfHeight() const noexcept { return hurtboxSize.y * 0.5f; }
};

struct AttackSpec {
    uint16_t startupFrames = 4;
    uint16_t activeFrames = 6;
    uint16_t recoveryFrames = 10;
    uint16_t hitstopFrames = 4;
    uint16_t hitstunFrames = 16;
    float    hitboxForwardOffset = 0.95f;
    float    hitboxHeightOffset = 0.05f;
    Vec3     hitboxSize{1.15f, 0.9f, 1.15f};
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
    Vec3          pos{0.0f, kFighterSpec.halfHeight(), 0.0f};
    Vec3          vel{0.0f, 0.0f, 0.0f};
    float         facingYaw = 0.0f;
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
Vec3 forwardFromYaw(float yaw) noexcept;

std::vector<uint8_t> serializeSimState(const SimState& state);
bool deserializeSimState(const std::vector<uint8_t>& bytes, SimState& outState);
uint64_t hashSimState(const SimState& state);

const FighterState* findFighterById(const SimState& state, EntityId id) noexcept;

} // namespace nung

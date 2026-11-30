#pragma once

#include <cstdint>
#include "core/Types.hpp"
#include "sim/SimState.hpp"

namespace nung {

enum class MomentumMode : uint8_t {
    Override = 0, // Grounded walk / run: set velocity directly from input
    Keep     = 1, // Airborne: preserve takeoff horizontal momentum + bounded air control
    Drag     = 2, // Attack / Hitstun: decelerate horizontal velocity smoothly
};

struct MovementProfile {
    float        speedScale = 1.0f;
    bool         allowTurn = true;
    bool         allowJump = true;
    bool         allowDash = true;
    MomentumMode momentum = MomentumMode::Override;
};

MovementProfile resolveMovementProfile(const FighterState& fighter) noexcept;
int8_t quantizeMoveDir8(int8_t moveX, int8_t moveZ, int8_t prevDir) noexcept;
bool areDirsAdjacent8(int8_t a, int8_t b) noexcept;
bool isDirReversed8(int8_t a, int8_t b) noexcept;
void resetTapGesture(FighterState& fighter) noexcept;

void stepLocomotion(FighterState& fighter, const InputFrame& effective, bool wasMissingNeutral,
                    uint32_t tick, uint16_t& eventIndex, PresentationEventQueue* outEvents) noexcept;

} // namespace nung

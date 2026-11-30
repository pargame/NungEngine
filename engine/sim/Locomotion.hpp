#pragma once

#include <cstdint>
#include "core/Types.hpp"
#include "sim/SimConfig.hpp"
#include "sim/SimState.hpp"

namespace nung {

enum class MomentumMode : uint8_t {
    Override = 0,
    Keep     = 1,
    Drag     = 2,
};

struct MovementProfile {
    float        speedScale = 1.0f;
    bool         allowTurn = true;
    bool         allowJump = true;
    bool         allowDash = true;
    MomentumMode momentum = MomentumMode::Override;
};

MovementProfile resolveMovementProfile(const FighterState& fighter, const SimConfig& config) noexcept;
int8_t quantizeMoveDir8(int8_t moveX, int8_t moveZ, int8_t prevDir) noexcept;
bool areDirsAdjacent8(int8_t a, int8_t b) noexcept;
bool isDirReversed8(int8_t a, int8_t b) noexcept;
void resetTapGesture(FighterState& fighter) noexcept;

void stepLocomotion(FighterState& fighter, const InputFrame& effective, const SimConfig& config,
                    bool wasMissingNeutral, uint32_t tick, uint16_t& eventIndex,
                    PresentationEventQueue* outEvents) noexcept;

} // namespace nung

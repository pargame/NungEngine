#pragma once

#include <array>
#include <cstdint>
#include <vector>
#include "core/Math3D.hpp"
#include "core/Types.hpp"

namespace nung {

struct FighterState {
    EntityId id{};
    bool     active = false;
    Vec3     pos{0.0f, 0.5f, 0.0f};
    Vec3     vel{0.0f, 0.0f, 0.0f};
    float    facingYaw = 0.0f;
    uint16_t hitstopFrames = 0;
    uint8_t  missingStreak = 0;
    int8_t   lastMoveX = 0;
    int8_t   lastMoveZ = 0;
    bool     grounded = true;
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
std::vector<uint8_t> serializeSimState(const SimState& state);
bool deserializeSimState(const std::vector<uint8_t>& bytes, SimState& outState);
uint64_t hashSimState(const SimState& state);

const FighterState* findFighterById(const SimState& state, EntityId id) noexcept;
InputFrame makeScriptedBotInput(uint32_t tick, uint8_t slot) noexcept;

} // namespace nung

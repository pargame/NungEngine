#pragma once

#include <cstdint>
#include "sim/Collision.hpp"
#include "sim/SimState.hpp"

namespace nung {

Box3 computeFighterHurtbox(const Vec3& center) noexcept;
Box3 computeFighterHurtbox(const FighterState& fighter) noexcept;
bool computeActiveHitbox(const FighterState& fighter, const Vec3& center, Box3& outBox) noexcept;
bool computeActiveHitbox(const FighterState& fighter, Box3& outBox) noexcept;

void resolveCombatHits(SimState& state, uint16_t& eventIndex, PresentationEventQueue* outEvents) noexcept;

} // namespace nung

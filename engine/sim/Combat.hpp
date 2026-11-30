#pragma once

#include <cstdint>
#include "sim/Collision.hpp"
#include "sim/SimState.hpp"

namespace nung {

VerticalCapsule computeFighterHurtbox(const Vec3& feetPos) noexcept;
VerticalCapsule computeFighterHurtbox(const FighterState& fighter) noexcept;
bool computeActiveHitbox(const FighterState& fighter, const Vec3& feetPos, Sphere& outSphere) noexcept;
bool computeActiveHitbox(const FighterState& fighter, Sphere& outSphere) noexcept;

void resolveCombatHits(SimState& state, uint16_t& eventIndex, PresentationEventQueue* outEvents) noexcept;

} // namespace nung

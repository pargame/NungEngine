#pragma once

#include <cstdint>
#include "sim/Collision.hpp"
#include "sim/SimConfig.hpp"
#include "sim/SimState.hpp"

namespace nung {

VerticalCapsule computeFighterHurtbox(const Vec3& feetPos, const FighterSpec& spec) noexcept;
VerticalCapsule computeFighterHurtbox(const FighterState& fighter, const FighterSpec& spec) noexcept;
bool computeActiveHitbox(const FighterState& fighter, const Vec3& feetPos, const AttackSpec& attack,
                         Sphere& outSphere) noexcept;
bool computeActiveHitbox(const FighterState& fighter, const AttackSpec& attack, Sphere& outSphere) noexcept;

void resolveCombatHits(SimState& state, const SimConfig& config, uint16_t& eventIndex,
                       PresentationEventQueue* outEvents) noexcept;

} // namespace nung

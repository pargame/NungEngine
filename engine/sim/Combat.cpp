#include "sim/Combat.hpp"

#include <array>

namespace nung {

namespace {

struct PendingHit {
    uint32_t attackerIdx = 0;
    uint32_t defenderIdx = 0;
    Vec3     knockbackDir{};
};

} // namespace

VerticalCapsule computeFighterHurtbox(const Vec3& feetPos, const FighterSpec& spec) noexcept {
    return {feetPos, spec.capsuleRadius, spec.capsuleHalfSegment};
}

VerticalCapsule computeFighterHurtbox(const FighterState& fighter, const FighterSpec& spec) noexcept {
    return computeFighterHurtbox(fighter.pos, spec);
}

bool computeActiveHitbox(const FighterState& fighter, const Vec3& feetPos, const AttackSpec& attack,
                         Sphere& outSphere) noexcept {
    if (fighter.action != FighterAction::Attack) return false;
    if (phaseOf(attack, fighter.stateFrame) != AttackPhase::Active) return false;

    const Vec3 fwd = forwardFromDir8(fighter.facingDir8);
    outSphere.center = {
        feetPos.x + fwd.x * attack.hitboxForwardOffset,
        feetPos.y + attack.hitboxHeightOffset,
        feetPos.z + fwd.z * attack.hitboxForwardOffset
    };
    outSphere.radius = attack.hitboxRadius;
    return true;
}

bool computeActiveHitbox(const FighterState& fighter, const AttackSpec& attack, Sphere& outSphere) noexcept {
    return computeActiveHitbox(fighter, fighter.pos, attack, outSphere);
}

void resolveCombatHits(SimState& state, const SimConfig& config, uint16_t& eventIndex,
                       PresentationEventQueue* outEvents) noexcept {
    const auto& attack = config.basicAttack;
    std::array<PendingHit, kMaxPlayers * kMaxPlayers> pending{};
    uint32_t pendingCount = 0;

    for (uint32_t attackerIdx = 0; attackerIdx < kMaxPlayers; ++attackerIdx) {
        const FighterState& attacker = state.fighters[attackerIdx];
        if (!attacker.active || attacker.hitstopFrames > 0) continue;

        Sphere hitbox{};
        if (!computeActiveHitbox(attacker, attack, hitbox)) continue;

        for (uint32_t defenderIdx = 0; defenderIdx < kMaxPlayers; ++defenderIdx) {
            if (defenderIdx == attackerIdx) continue;
            const FighterState& defender = state.fighters[defenderIdx];
            if (!defender.active) continue;

            const uint16_t bit = static_cast<uint16_t>(1u << defenderIdx);
            if (attacker.attackHitMask & bit) continue;

            if (!capsuleOverlapsSphere(computeFighterHurtbox(defender, config.fighter), hitbox)) continue;

            pending[pendingCount++] = {attackerIdx, defenderIdx, forwardFromDir8(attacker.facingDir8)};
        }
    }

    for (uint32_t h = 0; h < pendingCount; ++h) {
        const PendingHit& hit = pending[h];
        FighterState& attacker = state.fighters[hit.attackerIdx];
        FighterState& defender = state.fighters[hit.defenderIdx];

        attacker.attackHitMask |= static_cast<uint16_t>(1u << hit.defenderIdx);
        attacker.hitstopFrames = attack.hitstopFrames;
        defender.hitstopFrames = attack.hitstopFrames;
        defender.hitstunDuration = attack.hitstunFrames;

        defender.vel.x = hit.knockbackDir.x * attack.knockbackHorizontal;
        defender.vel.z = hit.knockbackDir.z * attack.knockbackHorizontal;
        defender.vel.y = attack.knockbackUpward;
        defender.grounded = false;
        enterAction(defender, FighterAction::Hitstun, true);

        if (outEvents) {
            outEvents->push({state.tick, defender.id, eventIndex++, PresentationEventKind::HitSpark});
        }
    }
}

} // namespace nung

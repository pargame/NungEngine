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

VerticalCapsule computeFighterHurtbox(const Vec3& feetPos) noexcept {
    return {feetPos, kFighterSpec.capsuleRadius, kFighterSpec.capsuleHalfSegment};
}

VerticalCapsule computeFighterHurtbox(const FighterState& fighter) noexcept {
    return computeFighterHurtbox(fighter.pos);
}

bool computeActiveHitbox(const FighterState& fighter, const Vec3& feetPos, Sphere& outSphere) noexcept {
    if (fighter.action != FighterAction::Attack) return false;
    if (phaseOf(kBasicAttack, fighter.stateFrame) != AttackPhase::Active) return false;

    const Vec3 fwd = forwardFromDir8(fighter.facingDir8);
    outSphere.center = {
        feetPos.x + fwd.x * kBasicAttack.hitboxForwardOffset,
        feetPos.y + kBasicAttack.hitboxHeightOffset,
        feetPos.z + fwd.z * kBasicAttack.hitboxForwardOffset
    };
    outSphere.radius = kBasicAttack.hitboxRadius;
    return true;
}

bool computeActiveHitbox(const FighterState& fighter, Sphere& outSphere) noexcept {
    return computeActiveHitbox(fighter, fighter.pos, outSphere);
}

void resolveCombatHits(SimState& state, uint16_t& eventIndex, PresentationEventQueue* outEvents) noexcept {
    std::array<PendingHit, kMaxPlayers * kMaxPlayers> pending{};
    uint32_t pendingCount = 0;

    for (uint32_t attackerIdx = 0; attackerIdx < kMaxPlayers; ++attackerIdx) {
        const FighterState& attacker = state.fighters[attackerIdx];
        if (!attacker.active || attacker.hitstopFrames > 0) continue;

        Sphere hitbox{};
        if (!computeActiveHitbox(attacker, hitbox)) continue;

        for (uint32_t defenderIdx = 0; defenderIdx < kMaxPlayers; ++defenderIdx) {
            if (defenderIdx == attackerIdx) continue;
            const FighterState& defender = state.fighters[defenderIdx];
            if (!defender.active) continue;

            const uint8_t bit = static_cast<uint8_t>(1u << defenderIdx);
            if (attacker.attackHitMask & bit) continue;

            if (!capsuleOverlapsSphere(computeFighterHurtbox(defender), hitbox)) continue;

            pending[pendingCount++] = {attackerIdx, defenderIdx, forwardFromDir8(attacker.facingDir8)};
        }
    }

    for (uint32_t h = 0; h < pendingCount; ++h) {
        const PendingHit& hit = pending[h];
        FighterState& attacker = state.fighters[hit.attackerIdx];
        FighterState& defender = state.fighters[hit.defenderIdx];

        attacker.attackHitMask |= static_cast<uint8_t>(1u << hit.defenderIdx);
        attacker.hitstopFrames = kBasicAttack.hitstopFrames;
        defender.hitstopFrames = kBasicAttack.hitstopFrames;
        defender.hitstunDuration = kBasicAttack.hitstunFrames;

        defender.vel.x = hit.knockbackDir.x * kBasicAttack.knockbackHorizontal;
        defender.vel.z = hit.knockbackDir.z * kBasicAttack.knockbackHorizontal;
        defender.vel.y = kBasicAttack.knockbackUpward;
        defender.grounded = false;
        enterAction(defender, FighterAction::Hitstun, true);

        if (outEvents) {
            outEvents->push({state.tick, defender.id, eventIndex++, PresentationEventKind::HitSpark});
        }
    }
}

} // namespace nung

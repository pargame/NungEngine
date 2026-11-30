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

Box3 computeFighterHurtbox(const Vec3& center) noexcept {
    return {center, kFighterSpec.hurtboxSize};
}

Box3 computeFighterHurtbox(const FighterState& fighter) noexcept {
    return computeFighterHurtbox(fighter.pos);
}

bool computeActiveHitbox(const FighterState& fighter, const Vec3& center, Box3& outBox) noexcept {
    if (fighter.action != FighterAction::Attack) return false;
    const uint16_t activeEnd = static_cast<uint16_t>(kBasicAttack.startupFrames + kBasicAttack.activeFrames);
    if (fighter.stateFrame < kBasicAttack.startupFrames || fighter.stateFrame >= activeEnd) {
        return false;
    }
    const Vec3 fwd = forwardFromYaw(fighter.facingYaw);
    outBox.center = {
        center.x + fwd.x * kBasicAttack.hitboxForwardOffset,
        center.y + kBasicAttack.hitboxHeightOffset,
        center.z + fwd.z * kBasicAttack.hitboxForwardOffset
    };
    outBox.size = kBasicAttack.hitboxSize;
    return true;
}

bool computeActiveHitbox(const FighterState& fighter, Box3& outBox) noexcept {
    return computeActiveHitbox(fighter, fighter.pos, outBox);
}

void resolveCombatHits(SimState& state, uint16_t& eventIndex, PresentationEventQueue* outEvents) noexcept {
    // Phase 1: Collect all simultaneous hits without mutating fighter state (slot-order fair)
    std::array<PendingHit, kMaxPlayers * kMaxPlayers> pending{};
    uint32_t pendingCount = 0;

    for (uint32_t attackerIdx = 0; attackerIdx < kMaxPlayers; ++attackerIdx) {
        const FighterState& attacker = state.fighters[attackerIdx];
        if (!attacker.active || attacker.hitstopFrames > 0) continue;

        Box3 hitbox{};
        if (!computeActiveHitbox(attacker, hitbox)) continue;

        for (uint32_t defenderIdx = 0; defenderIdx < kMaxPlayers; ++defenderIdx) {
            if (defenderIdx == attackerIdx) continue;
            const FighterState& defender = state.fighters[defenderIdx];
            if (!defender.active) continue;

            const uint8_t bit = static_cast<uint8_t>(1u << defenderIdx);
            if (attacker.attackHitMask & bit) continue;

            if (!boxesOverlap(hitbox, computeFighterHurtbox(defender))) continue;

            pending[pendingCount++] = {attackerIdx, defenderIdx, forwardFromYaw(attacker.facingYaw)};
        }
    }

    // Phase 2: Apply all collected hits deterministically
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

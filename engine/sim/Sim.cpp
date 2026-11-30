#include "sim/SimState.hpp"

#include <cmath>
#include "sim/Combat.hpp"
#include "sim/Locomotion.hpp"

namespace nung {

namespace {

constexpr uint8_t kInputBufferWindow = 6;

EntityId allocEntity(SimState& state) noexcept {
    return EntityId{state.nextEntityIndex++, state.nextGeneration};
}

uint16_t lockedActionDuration(const FighterState& f) noexcept {
    switch (f.action) {
        case FighterAction::Attack:  return kBasicAttack.totalFrames();
        case FighterAction::Hitstun: return f.hitstunDuration;
        default:                     return 0;
    }
}

InputFrame resolveSlotInput(FighterState& f, const SlotInput& slotIn, bool& outMissingNeutral) noexcept {
    outMissingNeutral = false;
    InputFrame effective = slotIn.frame;
    if (slotIn.missing) {
        if (f.missingStreak < 2) {
            ++f.missingStreak;
            effective.moveX = f.lastMoveX;
            effective.moveZ = f.lastMoveZ;
            effective.buttons = kBtnNone;
        } else {
            effective = InputFrame{};
            outMissingNeutral = true;
        }
    } else {
        f.missingStreak = 0;
        f.lastMoveX = effective.moveX;
        f.lastMoveZ = effective.moveZ;
    }
    return effective;
}

void updateInputBuffers(FighterState& f, uint16_t buttons) noexcept {
    const uint16_t pressed = static_cast<uint16_t>(buttons & ~f.prevButtons);
    f.prevButtons = buttons;

    if (pressed & kBtnAttack) {
        f.attackBufferFrames = kInputBufferWindow;
    } else if (f.attackBufferFrames > 0) {
        --f.attackBufferFrames;
    }

    if (pressed & kBtnJump) {
        f.jumpBufferFrames = kInputBufferWindow;
    } else if (f.jumpBufferFrames > 0) {
        --f.jumpBufferFrames;
    }
}

void advanceLockedAction(FighterState& f) noexcept {
    const uint16_t duration = lockedActionDuration(f);
    if (duration == 0) return;
    ++f.stateFrame;
    if (f.stateFrame >= duration) {
        enterAction(f, f.grounded ? FighterAction::Idle : FighterAction::Airborne, true);
    }
}

} // namespace

Vec3 forwardFromYaw(float yaw) noexcept {
    return {std::sin(yaw), 0.0f, std::cos(yaw)};
}

void enterAction(FighterState& fighter, FighterAction nextAction, bool forceReset) noexcept {
    if (!forceReset && fighter.action == nextAction) return;
    fighter.action = nextAction;
    fighter.stateFrame = 0;
    if (nextAction == FighterAction::Attack) {
        fighter.attackHitMask = 0;
    }
}

SimState createInitialSimState() {
    SimState s{};

    s.fighters[0].id = allocEntity(s);
    s.fighters[0].active = true;
    s.fighters[0].pos = {-2.2f, kFighterSpec.halfHeight(), 0.0f};
    s.fighters[0].facingYaw = 1.5707963f;
    s.fighters[0].grounded = true;

    s.fighters[1].id = allocEntity(s);
    s.fighters[1].active = true;
    s.fighters[1].pos = {2.2f, kFighterSpec.halfHeight(), 0.0f};
    s.fighters[1].facingYaw = -1.5707963f;
    s.fighters[1].grounded = true;

    return s;
}

SimState step(const SimState& prev, const TickInputs& inputs, PresentationEventQueue* outEvents) {
    SimState next = prev;
    next.tick = prev.tick + 1;
    uint16_t eventIndex = 0;

    for (uint32_t i = 0; i < kMaxPlayers; ++i) {
        FighterState& f = next.fighters[i];
        if (!f.active) continue;

        bool wasMissingNeutral = false;
        const InputFrame effective = resolveSlotInput(f, inputs.slots[i], wasMissingNeutral);
        updateInputBuffers(f, effective.buttons);

        if (f.hitstopFrames > 0) {
            --f.hitstopFrames;
            continue;
        }

        advanceLockedAction(f);
        stepLocomotion(f, effective, wasMissingNeutral, next.tick, eventIndex, outEvents);
    }

    resolveCombatHits(next, eventIndex, outEvents);
    return next;
}

const FighterState* findFighterById(const SimState& state, EntityId id) noexcept {
    if (!id.valid()) return nullptr;
    for (const auto& f : state.fighters) {
        if (f.active && f.id == id) return &f;
    }
    return nullptr;
}

} // namespace nung

#include "sim/SimState.hpp"

#include "sim/Combat.hpp"
#include "sim/Locomotion.hpp"

namespace nung {

namespace {

EntityId allocEntity(SimState& state) noexcept {
    return EntityId{state.nextEntityIndex++, state.nextGeneration};
}

uint16_t lockedActionDuration(const FighterState& f, const SimConfig& config) noexcept {
    switch (f.action) {
        case FighterAction::Attack:  return config.basicAttack.totalFrames();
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

void updateInputBuffers(FighterState& f, uint16_t buttons, uint8_t bufferWindow) noexcept {
    const uint16_t pressed = static_cast<uint16_t>(buttons & ~f.prevButtons);
    f.prevButtons = buttons;

    if (pressed & kBtnAttack) {
        f.attackBufferFrames = bufferWindow;
    } else if (f.attackBufferFrames > 0) {
        --f.attackBufferFrames;
    }

    if (pressed & kBtnJump) {
        f.jumpBufferFrames = bufferWindow;
    } else if (f.jumpBufferFrames > 0) {
        --f.jumpBufferFrames;
    }
}

void advanceLockedAction(FighterState& f, const SimConfig& config) noexcept {
    const uint16_t duration = lockedActionDuration(f, config);
    if (duration == 0) return;
    ++f.stateFrame;
    if (f.stateFrame >= duration) {
        enterAction(f, f.grounded ? FighterAction::Idle : FighterAction::Airborne, true);
    }
}

} // namespace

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
    s.fighters[0].pos = {-2.2f, 0.0f, 0.0f};
    s.fighters[0].facingDir8 = 2; // +X (East)
    s.fighters[0].grounded = true;

    s.fighters[1].id = allocEntity(s);
    s.fighters[1].active = true;
    s.fighters[1].pos = {2.2f, 0.0f, 0.0f};
    s.fighters[1].facingDir8 = 6; // -X (West)
    s.fighters[1].grounded = true;

    return s;
}

SimState step(const SimState& prev, const TickInputs& inputs, const SimConfig& config,
              PresentationEventQueue* outEvents) {
    SimState next = prev;
    next.tick = prev.tick + 1;
    uint16_t eventIndex = 0;

    for (uint32_t i = 0; i < kMaxPlayers; ++i) {
        FighterState& f = next.fighters[i];
        if (!f.active) continue;

        bool wasMissingNeutral = false;
        const InputFrame effective = resolveSlotInput(f, inputs.slots[i], wasMissingNeutral);
        updateInputBuffers(f, effective.buttons, config.fighter.inputBufferWindowFrames);

        if (f.hitstopFrames > 0) {
            --f.hitstopFrames;
            continue;
        }

        advanceLockedAction(f, config);
        stepLocomotion(f, effective, config, wasMissingNeutral, next.tick, eventIndex, outEvents);
    }

    resolveCombatHits(next, config, eventIndex, outEvents);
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

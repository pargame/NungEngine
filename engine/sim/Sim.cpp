#include "sim/SimState.hpp"

#include <cmath>
#include "sim/Combat.hpp"

namespace nung {

namespace {

constexpr uint8_t kInputBufferWindow = 6;

EntityId allocEntity(SimState& state) noexcept {
    return EntityId{state.nextEntityIndex++, state.nextGeneration};
}

uint16_t actionDuration(const FighterState& f) noexcept {
    switch (f.action) {
        case FighterAction::Attack:  return kBasicAttack.totalFrames();
        case FighterAction::Hitstun: return f.hitstunDuration;
        default:                     return 0;
    }
}

void applyHorizontalDrag(Vec3& vel, float dragPerSec, float dt) noexcept {
    const float speed = std::sqrt(vel.x * vel.x + vel.z * vel.z);
    if (speed <= 1e-5f) {
        vel.x = 0.0f;
        vel.z = 0.0f;
        return;
    }
    const float nextSpeed = speed - dragPerSec * dt;
    if (nextSpeed <= 0.0f) {
        vel.x = 0.0f;
        vel.z = 0.0f;
    } else {
        const float scale = nextSpeed / speed;
        vel.x *= scale;
        vel.z *= scale;
    }
}

InputFrame resolveSlotInput(FighterState& f, const SlotInput& slotIn) noexcept {
    InputFrame effective = slotIn.frame;
    if (slotIn.missing) {
        if (f.missingStreak < 2) {
            ++f.missingStreak;
            effective.moveX = f.lastMoveX;
            effective.moveZ = f.lastMoveZ;
            effective.buttons = kBtnNone;
        } else {
            effective = InputFrame{};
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

void stepFighterMotion(FighterState& f, const InputFrame& effective, uint32_t tick,
                       uint16_t& eventIndex, PresentationEventQueue* outEvents) noexcept {
    float mx = static_cast<float>(effective.moveX) / 127.0f;
    float mz = static_cast<float>(effective.moveZ) / 127.0f;
    const float len = std::sqrt(mx * mx + mz * mz);
    if (len > 1.0f) {
        mx /= len;
        mz /= len;
    }

    const uint16_t lockedDuration = actionDuration(f);
    if (lockedDuration > 0) {
        applyHorizontalDrag(f.vel, kFighterSpec.knockbackDragPerSec, kFixedDtF);
        ++f.stateFrame;
        if (f.stateFrame >= lockedDuration) {
            enterAction(f, f.grounded ? FighterAction::Idle : FighterAction::Airborne, true);
        }
    } else {
        f.vel.x = mx * kFighterSpec.runSpeed;
        f.vel.z = mz * kFighterSpec.runSpeed;
        if (len > 0.05f) {
            f.facingYaw = std::atan2(mx, mz);
        }

        if (f.attackBufferFrames > 0) {
            f.attackBufferFrames = 0;
            f.vel.x *= 0.25f;
            f.vel.z *= 0.25f;
            enterAction(f, FighterAction::Attack, true);
        } else if (f.jumpBufferFrames > 0 && f.grounded) {
            f.jumpBufferFrames = 0;
            f.vel.y = kFighterSpec.jumpVelY;
            f.grounded = false;
            enterAction(f, FighterAction::Airborne, true);
            if (outEvents) {
                outEvents->push({tick, f.id, eventIndex++, PresentationEventKind::JumpDust});
            }
        } else {
            const FighterAction desired =
                !f.grounded ? FighterAction::Airborne
                            : (len > 0.05f ? FighterAction::Move : FighterAction::Idle);
            if (f.action == desired) {
                ++f.stateFrame;
            } else {
                enterAction(f, desired, true);
            }
        }
    }

    f.vel.y += kFighterSpec.gravity * kFixedDtF;
    f.pos.x += f.vel.x * kFixedDtF;
    f.pos.y += f.vel.y * kFixedDtF;
    f.pos.z += f.vel.z * kFixedDtF;

    if (f.pos.x < -kFighterSpec.arenaHalfExtent) f.pos.x = -kFighterSpec.arenaHalfExtent;
    if (f.pos.x >  kFighterSpec.arenaHalfExtent) f.pos.x =  kFighterSpec.arenaHalfExtent;
    if (f.pos.z < -kFighterSpec.arenaHalfExtent) f.pos.z = -kFighterSpec.arenaHalfExtent;
    if (f.pos.z >  kFighterSpec.arenaHalfExtent) f.pos.z =  kFighterSpec.arenaHalfExtent;

    if (f.pos.y <= kFighterSpec.halfHeight()) {
        f.pos.y = kFighterSpec.halfHeight();
        f.vel.y = 0.0f;
        f.grounded = true;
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

        const InputFrame effective = resolveSlotInput(f, inputs.slots[i]);
        updateInputBuffers(f, effective.buttons);

        if (f.hitstopFrames > 0) {
            --f.hitstopFrames;
            continue;
        }

        stepFighterMotion(f, effective, next.tick, eventIndex, outEvents);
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

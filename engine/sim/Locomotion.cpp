#include "sim/Locomotion.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace nung {

namespace {

constexpr int32_t kDeadzoneEnterSq = 38 * 38;
constexpr int32_t kDeadzoneExitSq  = 64 * 64;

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

} // namespace

MovementProfile resolveMovementProfile(const FighterState& fighter, const SimConfig& config) noexcept {
    switch (fighter.action) {
        case FighterAction::Idle:
        case FighterAction::Move:
            return {1.0f, true, true, true, MomentumMode::Override};
        case FighterAction::Run:
            return {config.fighter.runSpeed / config.fighter.walkSpeed, true, true, true, MomentumMode::Override};
        case FighterAction::Airborne:
            return {1.0f, false, false, false, MomentumMode::Keep};
        case FighterAction::Attack:
        case FighterAction::Hitstun:
            return {0.0f, false, false, false, MomentumMode::Drag};
    }
    return {};
}

int8_t quantizeMoveDir8(int8_t moveX, int8_t moveZ, int8_t prevDir) noexcept {
    const int32_t x = static_cast<int32_t>(moveX);
    const int32_t z = static_cast<int32_t>(moveZ);
    const int32_t magSq = x * x + z * z;
    const int32_t threshold = (prevDir < 0) ? kDeadzoneExitSq : kDeadzoneEnterSq;
    if (magSq < threshold) return -1;

    const int32_t ax = std::abs(x);
    const int32_t az = std::abs(z);

    if (ax > 2 * az) {
        return (x > 0) ? 2 : 6;
    }
    if (az > 2 * ax) {
        return (z > 0) ? 0 : 4;
    }
    if (x > 0 && z > 0) return 1;
    if (x > 0 && z < 0) return 3;
    if (x < 0 && z < 0) return 5;
    return 7;
}

bool areDirsAdjacent8(int8_t a, int8_t b) noexcept {
    if (a < 0 || b < 0) return false;
    int diff = std::abs(a - b);
    if (diff > 4) diff = 8 - diff;
    return diff <= 1;
}

bool isDirReversed8(int8_t a, int8_t b) noexcept {
    if (a < 0 || b < 0) return false;
    int diff = std::abs(a - b);
    if (diff > 4) diff = 8 - diff;
    return diff >= 3;
}

void resetTapGesture(FighterState& fighter) noexcept {
    fighter.tapDir = -1;
    fighter.tapFrames = 0;
}

void stepLocomotion(FighterState& f, const InputFrame& effective, const SimConfig& config,
                    bool wasMissingNeutral, uint32_t tick, uint16_t& eventIndex,
                    PresentationEventQueue* outEvents) noexcept {
    const auto& spec = config.fighter;
    const int8_t dir = quantizeMoveDir8(effective.moveX, effective.moveZ, f.prevDir);
    const bool lockedAction = (f.action == FighterAction::Attack || f.action == FighterAction::Hitstun);

    bool triggerDash = false;
    if (lockedAction || wasMissingNeutral) {
        resetTapGesture(f);
    } else {
        if (f.tapFrames > 0) --f.tapFrames;

        const bool neutralToDirEdge = (f.prevDir < 0 && dir >= 0);
        if (neutralToDirEdge) {
            if (f.tapFrames > 0 && areDirsAdjacent8(dir, f.tapDir)) {
                triggerDash = true;
                resetTapGesture(f);
            } else {
                f.tapDir = dir;
                f.tapFrames = spec.doubleTapWindowFrames;
            }
        }
        if ((effective.buttons & kBtnDash) && dir >= 0) {
            triggerDash = true;
            resetTapGesture(f);
        }
    }
    f.prevDir = dir;

    if (!lockedAction) {
        const MovementProfile currentProfile = resolveMovementProfile(f, config);

        if (f.attackBufferFrames > 0) {
            f.attackBufferFrames = 0;
            f.vel.x *= 0.25f;
            f.vel.z *= 0.25f;
            enterAction(f, FighterAction::Attack, true);
        } else if (f.jumpBufferFrames > 0 && currentProfile.allowJump && f.grounded) {
            f.jumpBufferFrames = 0;
            f.vel.y = spec.jumpVelY;
            f.grounded = false;
            enterAction(f, FighterAction::Airborne, true);
            if (outEvents) {
                outEvents->push({tick, f.id, eventIndex++, PresentationEventKind::JumpDust});
            }
        } else if (!f.grounded) {
            if (f.action == FighterAction::Airborne) {
                ++f.stateFrame;
            } else {
                enterAction(f, FighterAction::Airborne, true);
            }
        } else {
            bool stayRun = false;
            if (f.action == FighterAction::Run) {
                stayRun = (dir >= 0) && !isDirReversed8(dir, f.facingDir8);
            }

            FighterAction desired = FighterAction::Idle;
            if ((triggerDash && currentProfile.allowDash) || stayRun) {
                desired = FighterAction::Run;
            } else if (dir >= 0) {
                desired = FighterAction::Move;
            }

            if (f.action == desired) {
                ++f.stateFrame;
            } else {
                enterAction(f, desired, true);
            }
        }
    }

    const MovementProfile profile = resolveMovementProfile(f, config);
    if (profile.allowTurn && dir >= 0) {
        f.facingDir8 = dir;
    }

    const Vec3 moveVec = (dir >= 0) ? forwardFromDir8(dir) : Vec3{0.0f, 0.0f, 0.0f};
    switch (profile.momentum) {
        case MomentumMode::Override: {
            const float targetSpeed = spec.walkSpeed * profile.speedScale;
            f.vel.x = moveVec.x * targetSpeed;
            f.vel.z = moveVec.z * targetSpeed;
            break;
        }
        case MomentumMode::Keep: {
            if (dir >= 0) {
                const float curSpeed = std::sqrt(f.vel.x * f.vel.x + f.vel.z * f.vel.z);
                const float maxAllowed = std::max(curSpeed, spec.airMaxControlSpeed);
                f.vel.x += moveVec.x * spec.airAccel * kFixedDtF;
                f.vel.z += moveVec.z * spec.airAccel * kFixedDtF;
                const float nextSpeed = std::sqrt(f.vel.x * f.vel.x + f.vel.z * f.vel.z);
                if (nextSpeed > maxAllowed && nextSpeed > 1e-5f) {
                    const float s = maxAllowed / nextSpeed;
                    f.vel.x *= s;
                    f.vel.z *= s;
                }
            }
            break;
        }
        case MomentumMode::Drag: {
            applyHorizontalDrag(f.vel, spec.knockbackDragPerSec, kFixedDtF);
            break;
        }
    }

    f.vel.y += spec.gravity * kFixedDtF;
    f.pos.x += f.vel.x * kFixedDtF;
    f.pos.y += f.vel.y * kFixedDtF;
    f.pos.z += f.vel.z * kFixedDtF;

    if (f.pos.x < -spec.arenaHalfExtent) f.pos.x = -spec.arenaHalfExtent;
    if (f.pos.x >  spec.arenaHalfExtent) f.pos.x =  spec.arenaHalfExtent;
    if (f.pos.z < -spec.arenaHalfExtent) f.pos.z = -spec.arenaHalfExtent;
    if (f.pos.z >  spec.arenaHalfExtent) f.pos.z =  spec.arenaHalfExtent;

    if (f.pos.y <= 0.0f) {
        f.pos.y = 0.0f;
        f.vel.y = 0.0f;
        f.grounded = true;
    }
}

} // namespace nung

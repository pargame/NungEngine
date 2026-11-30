#include "sim/Locomotion.hpp"

#include <cmath>
#include <cstdlib>

namespace nung {

namespace {

constexpr int32_t kDeadzoneEnterSq = 38 * 38; // ~30% of 127
constexpr int32_t kDeadzoneExitSq  = 64 * 64; // ~50% of 127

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

int8_t dirFromYaw8(float yaw) noexcept {
    // 0: +Z, 1: +X+Z, 2: +X, 3: +X-Z, 4: -Z, 5: -X-Z, 6: -X, 7: -X+Z
    const Vec3 fwd = forwardFromYaw(yaw);
    const int8_t ix = static_cast<int8_t>(fwd.x * 127.0f);
    const int8_t iz = static_cast<int8_t>(fwd.z * 127.0f);
    return quantizeMoveDir8(ix, iz, 0);
}

} // namespace

MovementProfile resolveMovementProfile(const FighterState& fighter) noexcept {
    switch (fighter.action) {
        case FighterAction::Idle:
        case FighterAction::Move:
            return {1.0f, true, true, true, MomentumMode::Override};
        case FighterAction::Run:
            return {kFighterSpec.runSpeed / kFighterSpec.walkSpeed, true, true, true, MomentumMode::Override};
        case FighterAction::Airborne:
            return {1.0f, false, false, false, MomentumMode::Keep};
        case FighterAction::Attack: {
            const AttackPhase phase = phaseOf(kBasicAttack, fighter.stateFrame);
            if (phase == AttackPhase::Windup) {
                return {0.0f, false, false, false, MomentumMode::Drag};
            }
            return {0.0f, false, false, false, MomentumMode::Drag};
        }
        case FighterAction::Hitstun:
            return {0.0f, false, false, false, MomentumMode::Drag};
    }
    return {};
}

// Pure integer 8-way quantization with hysteresis deadzone:
// 0: +Z (S), 1: +X+Z (SE), 2: +X (E), 3: +X-Z (NE),
// 4: -Z (N), 5: -X-Z (NW), 6: -X (W), 7: -X+Z (SW)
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
    return diff >= 3; // >= 135 degrees
}

void resetTapGesture(FighterState& fighter) noexcept {
    fighter.tapDir = -1;
    fighter.tapFrames = 0;
}

void stepLocomotion(FighterState& f, const InputFrame& effective, bool wasMissingNeutral,
                    uint32_t tick, uint16_t& eventIndex, PresentationEventQueue* outEvents) noexcept {
    const int8_t dir = quantizeMoveDir8(effective.moveX, effective.moveZ, f.prevDir);
    const bool lockedAction = (f.action == FighterAction::Attack || f.action == FighterAction::Hitstun);

    // Update double-tap gesture detector inside SimState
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
                f.tapFrames = kFighterSpec.doubleTapWindowFrames;
            }
        }
        if ((effective.buttons & kBtnDash) && dir >= 0) {
            triggerDash = true;
            resetTapGesture(f);
        }
    }
    f.prevDir = dir;

    // Normalize desired horizontal input vector
    float mx = static_cast<float>(effective.moveX) / 127.0f;
    float mz = static_cast<float>(effective.moveZ) / 127.0f;
    const float len = std::sqrt(mx * mx + mz * mz);
    if (len > 1.0f) {
        mx /= len;
        mz /= len;
    }

    // Handle ground action transitions when not locked
    if (!lockedAction) {
        const MovementProfile currentProfile = resolveMovementProfile(f);

        if (f.attackBufferFrames > 0) {
            f.attackBufferFrames = 0;
            f.vel.x *= 0.25f;
            f.vel.z *= 0.25f;
            enterAction(f, FighterAction::Attack, true);
        } else if (f.jumpBufferFrames > 0 && currentProfile.allowJump && f.grounded) {
            f.jumpBufferFrames = 0;
            f.vel.y = kFighterSpec.jumpVelY;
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
            // Grounded locomotion: Idle / Move / Run
            bool stayRun = false;
            if (f.action == FighterAction::Run) {
                const int8_t facingDir = dirFromYaw8(f.facingYaw);
                stayRun = (dir >= 0) && !isDirReversed8(dir, facingDir);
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

    // Apply MovementProfile for the active action
    const MovementProfile profile = resolveMovementProfile(f);

    if (profile.allowTurn && dir >= 0) {
        f.facingYaw = std::atan2(mx, mz);
    }

    switch (profile.momentum) {
        case MomentumMode::Override: {
            const float targetSpeed = kFighterSpec.walkSpeed * profile.speedScale;
            if (dir >= 0) {
                f.vel.x = mx * targetSpeed;
                f.vel.z = mz * targetSpeed;
            } else {
                f.vel.x = 0.0f;
                f.vel.z = 0.0f;
            }
            break;
        }
        case MomentumMode::Keep: {
            // Preserve takeoff momentum (dash jump stays fast) while allowing bounded air steering
            if (dir >= 0) {
                const float curSpeed = std::sqrt(f.vel.x * f.vel.x + f.vel.z * f.vel.z);
                const float maxAllowed = std::max(curSpeed, kFighterSpec.airMaxControlSpeed);
                f.vel.x += mx * kFighterSpec.airAccel * kFixedDtF;
                f.vel.z += mz * kFighterSpec.airAccel * kFixedDtF;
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
            applyHorizontalDrag(f.vel, kFighterSpec.knockbackDragPerSec, kFixedDtF);
            break;
        }
    }

    // Integrate gravity & position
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

} // namespace nung

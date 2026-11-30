#include "sim/SimState.hpp"

#include <cmath>
#include <cstring>

namespace nung {

namespace {

constexpr float kRunSpeed = 6.0f;
constexpr float kJumpVelY = 8.5f;
constexpr float kGravity = -22.0f;
constexpr float kFighterHalfHeight = 0.5f;
constexpr float kArenaHalfExtent = 7.5f;

void appendBytes(std::vector<uint8_t>& out, const void* data, size_t size) {
    const auto* p = static_cast<const uint8_t*>(data);
    out.insert(out.end(), p, p + size);
}

template <typename T>
void writeVal(std::vector<uint8_t>& out, const T& v) {
    appendBytes(out, &v, sizeof(T));
}

template <typename T>
bool readVal(const std::vector<uint8_t>& in, size_t& offset, T& v) {
    if (offset + sizeof(T) > in.size()) return false;
    std::memcpy(&v, in.data() + offset, sizeof(T));
    offset += sizeof(T);
    return true;
}

uint64_t fnv1a64(const uint8_t* data, size_t size) noexcept {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < size; ++i) {
        h ^= static_cast<uint64_t>(data[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

EntityId allocEntity(SimState& state) noexcept {
    EntityId id{state.nextEntityIndex++, state.nextGeneration};
    return id;
}

} // namespace

SimState createInitialSimState() {
    SimState s{};
    s.tick = 0;
    s.rngState = 0x9E3779B97F4A7C15ULL;
    s.nextEntityIndex = 1;
    s.nextGeneration = 1;

    s.fighters[0].id = allocEntity(s);
    s.fighters[0].active = true;
    s.fighters[0].pos = {-2.2f, kFighterHalfHeight, 0.0f};
    s.fighters[0].facingYaw = 1.5707963f;
    s.fighters[0].grounded = true;

    s.fighters[1].id = allocEntity(s);
    s.fighters[1].active = true;
    s.fighters[1].pos = {2.2f, kFighterHalfHeight, 0.0f};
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

        if (f.hitstopFrames > 0) {
            --f.hitstopFrames;
            continue;
        }

        const SlotInput& slotIn = inputs.slots[i];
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

        float mx = static_cast<float>(effective.moveX) / 127.0f;
        float mz = static_cast<float>(effective.moveZ) / 127.0f;
        float len = std::sqrt(mx * mx + mz * mz);
        if (len > 1.0f) {
            mx /= len;
            mz /= len;
        }

        f.vel.x = mx * kRunSpeed;
        f.vel.z = mz * kRunSpeed;
        if (len > 0.05f) {
            f.facingYaw = std::atan2(mx, mz);
        }

        if ((effective.buttons & kBtnJump) && f.grounded) {
            f.vel.y = kJumpVelY;
            f.grounded = false;
            if (outEvents) {
                outEvents->push({next.tick, f.id, eventIndex++, PresentationEventKind::JumpDust});
            }
        }

        f.vel.y += kGravity * kFixedDtF;
        f.pos.x += f.vel.x * kFixedDtF;
        f.pos.y += f.vel.y * kFixedDtF;
        f.pos.z += f.vel.z * kFixedDtF;

        if (f.pos.x < -kArenaHalfExtent) f.pos.x = -kArenaHalfExtent;
        if (f.pos.x >  kArenaHalfExtent) f.pos.x =  kArenaHalfExtent;
        if (f.pos.z < -kArenaHalfExtent) f.pos.z = -kArenaHalfExtent;
        if (f.pos.z >  kArenaHalfExtent) f.pos.z =  kArenaHalfExtent;

        if (f.pos.y <= kFighterHalfHeight) {
            f.pos.y = kFighterHalfHeight;
            f.vel.y = 0.0f;
            f.grounded = true;
        }
    }

    return next;
}

std::vector<uint8_t> serializeSimState(const SimState& state) {
    std::vector<uint8_t> out;
    out.reserve(256);
    writeVal(out, state.tick);
    writeVal(out, state.rngState);
    writeVal(out, state.nextEntityIndex);
    writeVal(out, state.nextGeneration);
    for (const auto& f : state.fighters) {
        writeVal(out, f.id.index);
        writeVal(out, f.id.generation);
        uint8_t active = f.active ? 1 : 0;
        writeVal(out, active);
        writeVal(out, f.pos.x);
        writeVal(out, f.pos.y);
        writeVal(out, f.pos.z);
        writeVal(out, f.vel.x);
        writeVal(out, f.vel.y);
        writeVal(out, f.vel.z);
        writeVal(out, f.facingYaw);
        writeVal(out, f.hitstopFrames);
        writeVal(out, f.missingStreak);
        writeVal(out, f.lastMoveX);
        writeVal(out, f.lastMoveZ);
        uint8_t grounded = f.grounded ? 1 : 0;
        writeVal(out, grounded);
    }
    return out;
}

bool deserializeSimState(const std::vector<uint8_t>& bytes, SimState& outState) {
    size_t offset = 0;
    SimState s{};
    if (!readVal(bytes, offset, s.tick)) return false;
    if (!readVal(bytes, offset, s.rngState)) return false;
    if (!readVal(bytes, offset, s.nextEntityIndex)) return false;
    if (!readVal(bytes, offset, s.nextGeneration)) return false;
    for (auto& f : s.fighters) {
        if (!readVal(bytes, offset, f.id.index)) return false;
        if (!readVal(bytes, offset, f.id.generation)) return false;
        uint8_t active = 0;
        if (!readVal(bytes, offset, active)) return false;
        f.active = (active != 0);
        if (!readVal(bytes, offset, f.pos.x)) return false;
        if (!readVal(bytes, offset, f.pos.y)) return false;
        if (!readVal(bytes, offset, f.pos.z)) return false;
        if (!readVal(bytes, offset, f.vel.x)) return false;
        if (!readVal(bytes, offset, f.vel.y)) return false;
        if (!readVal(bytes, offset, f.vel.z)) return false;
        if (!readVal(bytes, offset, f.facingYaw)) return false;
        if (!readVal(bytes, offset, f.hitstopFrames)) return false;
        if (!readVal(bytes, offset, f.missingStreak)) return false;
        if (!readVal(bytes, offset, f.lastMoveX)) return false;
        if (!readVal(bytes, offset, f.lastMoveZ)) return false;
        uint8_t grounded = 0;
        if (!readVal(bytes, offset, grounded)) return false;
        f.grounded = (grounded != 0);
    }
    if (offset != bytes.size()) return false;
    outState = s;
    return true;
}

uint64_t hashSimState(const SimState& state) {
    const auto bytes = serializeSimState(state);
    return fnv1a64(bytes.data(), bytes.size());
}

const FighterState* findFighterById(const SimState& state, EntityId id) noexcept {
    if (!id.valid()) return nullptr;
    for (const auto& f : state.fighters) {
        if (f.active && f.id == id) return &f;
    }
    return nullptr;
}

InputFrame makeScriptedBotInput(uint32_t tick, uint8_t slot) noexcept {
    InputFrame in{};
    if (slot == 0) {
        in.moveX = 127;
        if (tick == 10) in.buttons |= kBtnJump;
    } else if (slot == 1) {
        in.moveX = -64;
        in.moveZ = (tick % 30 < 15) ? 64 : -64;
    }
    return in;
}

} // namespace nung

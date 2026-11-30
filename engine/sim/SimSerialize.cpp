#include "sim/SimState.hpp"

#include <cstring>

namespace nung {

namespace {

constexpr uint16_t kSnapshotFormatVersion = 4;

struct WriteArchive {
    std::vector<uint8_t> bytes;

    WriteArchive() { bytes.reserve(384); }

    template <typename T>
    void field(const T& v) {
        const auto* p = reinterpret_cast<const uint8_t*>(&v);
        bytes.insert(bytes.end(), p, p + sizeof(T));
    }

    void fieldBool(bool v) {
        const uint8_t b = v ? 1 : 0;
        field(b);
    }

    template <typename E>
    void fieldEnum(E v) {
        const auto raw = static_cast<uint8_t>(v);
        field(raw);
    }
};

struct ReadArchive {
    const std::vector<uint8_t>& bytes;
    size_t offset = 0;
    bool ok = true;

    template <typename T>
    void field(T& v) {
        if (!ok || offset + sizeof(T) > bytes.size()) {
            ok = false;
            return;
        }
        std::memcpy(&v, bytes.data() + offset, sizeof(T));
        offset += sizeof(T);
    }

    void fieldBool(bool& v) {
        uint8_t b = 0;
        field(b);
        v = (b != 0);
    }

    template <typename E>
    void fieldEnum(E& v) {
        uint8_t raw = 0;
        field(raw);
        v = static_cast<E>(raw);
    }
};

template <typename Archive, typename FighterT>
void visitFighter(Archive& ar, FighterT& f) {
    ar.field(f.id.index);
    ar.field(f.id.generation);
    ar.fieldBool(f.active);
    ar.field(f.pos.x);
    ar.field(f.pos.y);
    ar.field(f.pos.z);
    ar.field(f.vel.x);
    ar.field(f.vel.y);
    ar.field(f.vel.z);
    ar.field(f.facingDir8);
    ar.fieldEnum(f.action);
    ar.field(f.stateFrame);
    ar.field(f.hitstopFrames);
    ar.field(f.hitstunDuration);
    ar.field(f.attackHitMask);
    ar.field(f.attackBufferFrames);
    ar.field(f.jumpBufferFrames);
    ar.field(f.prevButtons);
    ar.field(f.missingStreak);
    ar.field(f.lastMoveX);
    ar.field(f.lastMoveZ);
    ar.field(f.prevDir);
    ar.field(f.tapDir);
    ar.field(f.tapFrames);
    ar.fieldBool(f.grounded);
}

template <typename Archive, typename StateT>
void visitSimState(Archive& ar, StateT& s) {
    ar.field(s.tick);
    ar.field(s.rngState);
    ar.field(s.nextEntityIndex);
    ar.field(s.nextGeneration);
    for (auto& f : s.fighters) {
        visitFighter(ar, f);
    }
}

uint64_t fnv1a64(const uint8_t* data, size_t size) noexcept {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < size; ++i) {
        h ^= static_cast<uint64_t>(data[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

} // namespace

std::vector<uint8_t> serializeSimState(const SimState& state) {
    WriteArchive ar;
    ar.field(kSnapshotFormatVersion);
    visitSimState(ar, state);
    return ar.bytes;
}

bool deserializeSimState(const std::vector<uint8_t>& bytes, SimState& outState) {
    ReadArchive ar{bytes};
    uint16_t version = 0;
    ar.field(version);
    if (!ar.ok || version != kSnapshotFormatVersion) return false;

    SimState s{};
    visitSimState(ar, s);
    if (!ar.ok || ar.offset != bytes.size()) return false;
    outState = s;
    return true;
}

uint64_t hashSimState(const SimState& state) {
    const auto bytes = serializeSimState(state);
    return fnv1a64(bytes.data(), bytes.size());
}

} // namespace nung

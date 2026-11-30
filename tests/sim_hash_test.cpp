#include <cinttypes>
#include <cmath>
#include <cstdio>

#include "core/Types.hpp"
#include "sim/SimState.hpp"

int main() {
    // 1. Continuous 60-tick simulation with scripted inputs
    nung::SimState continuous = nung::createInitialSimState();
    const float startX = continuous.fighters[0].pos.x;
    for (uint32_t t = 0; t < 60; ++t) {
        nung::TickInputs inputs{};
        inputs.slots[0].frame = nung::makeScriptedBotInput(t, 0);
        inputs.slots[1].frame = nung::makeScriptedBotInput(t, 1);
        continuous = nung::step(continuous, inputs, nullptr);
    }

    if (std::fabs(continuous.fighters[0].pos.x - startX) < 1.0f) {
        std::fprintf(stderr, "FAIL: scripted input did not move fighter 0\n");
        return 1;
    }

    // 2. Save at tick 30 -> Deserialize -> Resimulate to tick 60
    nung::SimState split = nung::createInitialSimState();
    for (uint32_t t = 0; t < 30; ++t) {
        nung::TickInputs inputs{};
        inputs.slots[0].frame = nung::makeScriptedBotInput(t, 0);
        inputs.slots[1].frame = nung::makeScriptedBotInput(t, 1);
        split = nung::step(split, inputs, nullptr);
    }

    const auto snapshot = nung::serializeSimState(split);
    nung::SimState restored{};
    if (!nung::deserializeSimState(snapshot, restored)) {
        std::fprintf(stderr, "FAIL: deserializeSimState returned false\n");
        return 1;
    }

    for (uint32_t t = 30; t < 60; ++t) {
        nung::TickInputs inputs{};
        inputs.slots[0].frame = nung::makeScriptedBotInput(t, 0);
        inputs.slots[1].frame = nung::makeScriptedBotInput(t, 1);
        restored = nung::step(restored, inputs, nullptr);
    }

    const uint64_t hashA = nung::hashSimState(continuous);
    const uint64_t hashB = nung::hashSimState(restored);
    if (hashA != hashB) {
        std::fprintf(stderr, "FAIL: save/restore/resim hash mismatch: 0x%016" PRIx64 " vs 0x%016" PRIx64 "\n",
                     hashA, hashB);
        return 1;
    }

    std::printf("PASS: save/restore/resim hash matched (0x%016" PRIx64 ")\n", hashA);
    return 0;
}

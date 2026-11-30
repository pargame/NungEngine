#include <cinttypes>
#include <cstdio>

#include "core/Types.hpp"
#include "sim/SimState.hpp"

int main() {
    nung::SimState state = nung::createInitialSimState();
    for (uint32_t t = 0; t < 60; ++t) {
        nung::TickInputs inputs{};
        inputs.slots[0].frame = nung::makeScriptedBotInput(t, 0);
        inputs.slots[1].frame = nung::makeScriptedBotInput(t, 1);
        state = nung::step(state, inputs, nullptr);
    }

    const uint64_t finalHash = nung::hashSimState(state);
    std::printf(
        "nung_server headless 60 ticks complete | hash=0x%016" PRIx64 " | p0=(%.2f, %.2f, %.2f) | p1=(%.2f, %.2f, %.2f)\n",
        finalHash,
        state.fighters[0].pos.x, state.fighters[0].pos.y, state.fighters[0].pos.z,
        state.fighters[1].pos.x, state.fighters[1].pos.y, state.fighters[1].pos.z
    );
    return 0;
}

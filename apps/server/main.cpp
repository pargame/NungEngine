#include <cinttypes>
#include <cstdio>

#include "sim/ScriptedBot.hpp"
#include "sim/SimState.hpp"

int main() {
    const nung::SimState state = nung::runScriptedTicks(nung::createInitialSimState(), 0, 90);
    const uint64_t finalHash = nung::hashSimState(state);
    std::printf(
        "nung_server headless 90 ticks complete | hash=0x%016" PRIx64 " | p0=(%.2f, %.2f, %.2f) | p1=(%.2f, %.2f, %.2f)\n",
        finalHash,
        state.fighters[0].pos.x, state.fighters[0].pos.y, state.fighters[0].pos.z,
        state.fighters[1].pos.x, state.fighters[1].pos.y, state.fighters[1].pos.z
    );
    return 0;
}

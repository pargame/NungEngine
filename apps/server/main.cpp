#include <cinttypes>
#include <cstdio>
#include <string>

#include "sim/ScriptedBot.hpp"
#include "sim/SimConfig.hpp"
#include "sim/SimState.hpp"

int main() {
    nung::SimConfig config = nung::defaultSimConfig();
    std::string err;
    if (!nung::loadSimConfigFromDir(nung::resolveDefaultTuningDir(), config, err)) {
        std::fprintf(stderr, "ERROR: failed to load tuning SSOT: %s\n", err.c_str());
        return 1;
    }

    const nung::SimState state = nung::runScriptedTicks(nung::createInitialSimState(), 0, 90, config);
    const uint64_t finalHash = nung::hashSimState(state);
    std::printf(
        "nung_server headless 90 ticks complete | hash=0x%016" PRIx64 " | p0=(%.2f, %.2f, %.2f) | p1=(%.2f, %.2f, %.2f)\n",
        finalHash,
        state.fighters[0].pos.x, state.fighters[0].pos.y, state.fighters[0].pos.z,
        state.fighters[1].pos.x, state.fighters[1].pos.y, state.fighters[1].pos.z
    );
    return 0;
}

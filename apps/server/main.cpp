#include <cinttypes>
#include <cstdio>
#include <string>

#include "sim/ScriptedBot.hpp"
#include "sim/SimConfig.hpp"
#include "sim/SimState.hpp"

int main() {
    const auto tuningDir = nung::resolveDefaultTuningDir();
    nung::SimConfig config{};
    std::string err;
    if (!nung::loadSimConfigFromDir(tuningDir, config, err)) {
        std::fprintf(stderr, "ERROR: failed to load tuning SSOT: %s\n", err.c_str());
        return 1;
    }

    const nung::SimState state = nung::runScriptedTicks(nung::createInitialSimState(config), 0, 90, config);
    const uint64_t finalHash = nung::hashSimState(state);
    std::printf(
        "nung_server headless 90 ticks | tuning=%s | cfgHash=0x%016" PRIx64 " | simHash=0x%016" PRIx64 " | p0=(%.2f, %.2f, %.2f) | p1=(%.2f, %.2f, %.2f)\n",
        tuningDir.string().c_str(), nung::hashSimConfig(config), finalHash,
        state.fighters[0].pos.x, state.fighters[0].pos.y, state.fighters[0].pos.z,
        state.fighters[1].pos.x, state.fighters[1].pos.y, state.fighters[1].pos.z
    );
    return 0;
}

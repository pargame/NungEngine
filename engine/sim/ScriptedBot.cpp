#include "sim/ScriptedBot.hpp"

namespace nung {

TickInputs makeScriptedTickInputs(uint32_t tick) noexcept {
    TickInputs inputs{};
    if (tick < 34) {
        inputs.slots[0].frame.moveX = 127;
    } else if (tick == 34) {
        inputs.slots[0].frame.buttons |= kBtnAttack;
    }
    return inputs;
}

SimState runScriptedTicks(SimState state, uint32_t fromTick, uint32_t toTick, const SimConfig& config,
                          PresentationEventQueue* outEvents) {
    for (uint32_t t = fromTick; t < toTick; ++t) {
        state = step(state, makeScriptedTickInputs(t), config, outEvents);
    }
    return state;
}

} // namespace nung

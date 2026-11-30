#pragma once

#include <cstdint>
#include "core/Types.hpp"
#include "sim/SimConfig.hpp"
#include "sim/SimState.hpp"

namespace nung {

TickInputs makeScriptedTickInputs(uint32_t tick) noexcept;
SimState runScriptedTicks(SimState state, uint32_t fromTick, uint32_t toTick, const SimConfig& config,
                          PresentationEventQueue* outEvents = nullptr);

} // namespace nung

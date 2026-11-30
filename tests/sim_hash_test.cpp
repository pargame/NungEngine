#include <cinttypes>
#include <cstdio>

#include "sim/ScriptedBot.hpp"
#include "sim/SimState.hpp"

namespace {

bool testCombatAndMidHitstopSnapshot() {
    constexpr uint32_t kTotalTicks = 90;
    constexpr uint32_t kSplitTick = 39;

    nung::SimState continuous = nung::createInitialSimState();
    const float dummyStartX = continuous.fighters[1].pos.x;
    nung::PresentationEventQueue allEvents{};
    continuous = nung::runScriptedTicks(continuous, 0, kTotalTicks, &allEvents);

    uint32_t hitSparkCount = 0;
    for (const auto& e : allEvents.events) {
        if (e.kind == nung::PresentationEventKind::HitSpark) ++hitSparkCount;
    }
    if (hitSparkCount != 1) {
        std::fprintf(stderr, "FAIL: expected 1 HitSpark, got %u\n", hitSparkCount);
        return false;
    }
    if (continuous.fighters[1].pos.x <= dummyStartX + 1.0f) {
        std::fprintf(stderr, "FAIL: expected dummy knockback along +X (start=%.2f, end=%.2f)\n",
                     dummyStartX, continuous.fighters[1].pos.x);
        return false;
    }

    // Save mid-combat (tick 39) and assert we truly captured active attack + hitstop
    const nung::SimState split = nung::runScriptedTicks(nung::createInitialSimState(), 0, kSplitTick);
    if (split.fighters[0].action != nung::FighterAction::Attack || split.fighters[0].hitstopFrames == 0) {
        std::fprintf(stderr, "FAIL: tick %u snapshot did not capture active attack+hitstop (action=%u, hitstop=%u)\n",
                     kSplitTick, static_cast<unsigned>(split.fighters[0].action), split.fighters[0].hitstopFrames);
        return false;
    }

    const auto snapshot = nung::serializeSimState(split);
    nung::SimState restored{};
    if (!nung::deserializeSimState(snapshot, restored)) {
        std::fprintf(stderr, "FAIL: deserializeSimState returned false\n");
        return false;
    }
    restored = nung::runScriptedTicks(restored, kSplitTick, kTotalTicks);

    const uint64_t hashA = nung::hashSimState(continuous);
    const uint64_t hashB = nung::hashSimState(restored);
    if (hashA != hashB) {
        std::fprintf(stderr, "FAIL: save/restore/resim hash mismatch: 0x%016" PRIx64 " vs 0x%016" PRIx64 "\n",
                     hashA, hashB);
        return false;
    }

    std::printf(
        "PASS [combat+snapshot]: dummy %.2f -> %.2f | mid-hitstop hash=0x%016" PRIx64 "\n",
        dummyStartX, continuous.fighters[1].pos.x, hashA
    );
    return true;
}

bool testSimultaneousMutualHitFairness() {
    nung::SimState state = nung::createInitialSimState();
    state.fighters[0].pos = {-0.6f, nung::kFighterSpec.halfHeight(), 0.0f};
    state.fighters[1].pos = { 0.6f, nung::kFighterSpec.halfHeight(), 0.0f};

    nung::TickInputs pressBoth{};
    pressBoth.slots[0].frame.buttons = nung::kBtnAttack;
    pressBoth.slots[1].frame.buttons = nung::kBtnAttack;
    nung::TickInputs idle{};

    state = nung::step(state, pressBoth, nullptr);
    for (int i = 0; i < nung::kBasicAttack.startupFrames; ++i) {
        state = nung::step(state, idle, nullptr);
    }

    if (state.fighters[0].action != nung::FighterAction::Hitstun ||
        state.fighters[1].action != nung::FighterAction::Hitstun ||
        state.fighters[0].hitstopFrames == 0 ||
        state.fighters[1].hitstopFrames == 0) {
        std::fprintf(stderr, "FAIL: simultaneous mutual hit was not symmetric (a0=%u, a1=%u)\n",
                     static_cast<unsigned>(state.fighters[0].action),
                     static_cast<unsigned>(state.fighters[1].action));
        return false;
    }

    std::printf("PASS [mutual-hit]: both fighters entered Hitstun simultaneously\n");
    return true;
}

} // namespace

int main() {
    if (!testCombatAndMidHitstopSnapshot()) return 1;
    if (!testSimultaneousMutualHitFairness()) return 1;
    return 0;
}

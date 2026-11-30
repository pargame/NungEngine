#include <cinttypes>
#include <cmath>
#include <cstdio>

#include "sim/Locomotion.hpp"
#include "sim/ScriptedBot.hpp"
#include "sim/SimState.hpp"

namespace {

nung::SimState stepSlot0(nung::SimState state, int8_t mx, int8_t mz, uint16_t buttons = nung::kBtnNone,
                         bool missing = false) {
    nung::TickInputs in{};
    in.slots[0].frame.moveX = mx;
    in.slots[0].frame.moveZ = mz;
    in.slots[0].frame.buttons = buttons;
    in.slots[0].missing = missing;
    return nung::step(state, in, nullptr);
}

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
    if (continuous.fighters[0].pos.y != 0.0f || continuous.fighters[1].pos.y != 0.0f) {
        std::fprintf(stderr, "FAIL: expected feet origin y=0 on ground\n");
        return false;
    }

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

    std::printf("PASS [combat+snapshot]: dummy %.2f -> %.2f | hash=0x%016" PRIx64 "\n",
                dummyStartX, continuous.fighters[1].pos.x, hashA);
    return true;
}

bool testSimultaneousMutualHitFairness() {
    nung::SimState state = nung::createInitialSimState();
    state.fighters[0].pos = {-0.6f, 0.0f, 0.0f};
    state.fighters[1].pos = { 0.6f, 0.0f, 0.0f};

    nung::TickInputs pressBoth{};
    pressBoth.slots[0].frame.buttons = nung::kBtnAttack;
    pressBoth.slots[1].frame.buttons = nung::kBtnAttack;
    nung::TickInputs idle{};

    state = nung::step(state, pressBoth, nullptr);
    for (int i = 0; i < nung::kBasicAttack.startupFrames; ++i) {
        state = nung::step(state, idle, nullptr);
    }

    if (state.fighters[0].action != nung::FighterAction::Hitstun ||
        state.fighters[1].action != nung::FighterAction::Hitstun) {
        std::fprintf(stderr, "FAIL: simultaneous mutual hit was not symmetric\n");
        return false;
    }
    std::printf("PASS [mutual-hit]: both fighters entered Hitstun simultaneously\n");
    return true;
}

bool testDiagonal45HitSymmetry() {
    // 45-degree NE attack (dir8 = 3, forward = (+invSqrt2, 0, -invSqrt2))
    // Distance along diagonal = 1.95m (just within hitboxForwardOffset 0.95 + hitboxRadius 0.62 + capsuleRadius 0.45 = 2.02m)
    nung::SimState hitCase = nung::createInitialSimState();
    hitCase.fighters[0].pos = {0.0f, 0.0f, 0.0f};
    hitCase.fighters[0].facingDir8 = 3;
    const float dHit = 1.95f * nung::kInvSqrt2;
    hitCase.fighters[1].pos = {dHit, 0.0f, -dHit};

    nung::TickInputs atk{};
    atk.slots[0].frame.buttons = nung::kBtnAttack;
    nung::TickInputs idle{};
    hitCase = nung::step(hitCase, atk, nullptr);
    for (int i = 0; i < nung::kBasicAttack.startupFrames; ++i) {
        hitCase = nung::step(hitCase, idle, nullptr);
    }
    if (hitCase.fighters[1].action != nung::FighterAction::Hitstun) {
        std::fprintf(stderr, "FAIL: 45-deg diagonal attack at 1.95m should hit\n");
        return false;
    }

    // Distance along diagonal = 2.10m (just outside 2.02m reach) -> must miss cleanly
    nung::SimState missCase = nung::createInitialSimState();
    missCase.fighters[0].pos = {0.0f, 0.0f, 0.0f};
    missCase.fighters[0].facingDir8 = 3;
    const float dMiss = 2.10f * nung::kInvSqrt2;
    missCase.fighters[1].pos = {dMiss, 0.0f, -dMiss};

    missCase = nung::step(missCase, atk, nullptr);
    for (int i = 0; i < nung::kBasicAttack.startupFrames + nung::kBasicAttack.activeFrames; ++i) {
        missCase = nung::step(missCase, idle, nullptr);
    }
    if (missCase.fighters[1].action == nung::FighterAction::Hitstun) {
        std::fprintf(stderr, "FAIL: 45-deg diagonal attack at 2.10m should miss\n");
        return false;
    }

    std::printf("PASS [diagonal-45]: capsule+sphere reach is rotationally symmetric at 45 deg\n");
    return true;
}

bool testDoubleTapRunAndNoFalseTrigger() {
    nung::SimState s = nung::createInitialSimState();
    s = stepSlot0(s, 127, 0);
    s = stepSlot0(s, 0, 0);
    s = stepSlot0(s, 127, 0);
    if (s.fighters[0].action != nung::FighterAction::Run || s.fighters[0].vel.x < nung::kFighterSpec.runSpeed - 0.1f) {
        std::fprintf(stderr, "FAIL: double-tap D did not enter Run\n");
        return false;
    }

    nung::SimState noNeutral = nung::createInitialSimState();
    noNeutral = stepSlot0(noNeutral, 127, 0);
    noNeutral = stepSlot0(noNeutral, 127, -127);
    noNeutral = stepSlot0(noNeutral, 127, 0);
    if (noNeutral.fighters[0].action == nung::FighterAction::Run) {
        std::fprintf(stderr, "FAIL: D -> D+W -> D falsely triggered Run\n");
        return false;
    }

    nung::SimState diag = nung::createInitialSimState();
    diag = stepSlot0(diag, 127, 0);
    diag = stepSlot0(diag, 0, 0);
    diag = stepSlot0(diag, 127, -127);
    if (diag.fighters[0].action != nung::FighterAction::Run) {
        std::fprintf(stderr, "FAIL: diagonal rollover D -> neutral -> D+W did not enter Run\n");
        return false;
    }

    nung::SimState miss = nung::createInitialSimState();
    miss = stepSlot0(miss, 127, 0);
    miss = stepSlot0(miss, 0, 0, nung::kBtnNone, true);
    miss = stepSlot0(miss, 0, 0, nung::kBtnNone, true);
    miss = stepSlot0(miss, 0, 0, nung::kBtnNone, true);
    miss = stepSlot0(miss, 127, 0);
    if (miss.fighters[0].action == nung::FighterAction::Run) {
        std::fprintf(stderr, "FAIL: missing-input neutral falsely triggered Run\n");
        return false;
    }

    nung::SimState dashJump = s;
    dashJump = stepSlot0(dashJump, 127, 0, nung::kBtnJump);
    dashJump = stepSlot0(dashJump, 127, 0);
    dashJump = stepSlot0(dashJump, 127, 0);
    if (dashJump.fighters[0].action != nung::FighterAction::Airborne ||
        dashJump.fighters[0].vel.x < nung::kFighterSpec.runSpeed - 0.5f) {
        std::fprintf(stderr, "FAIL: dash jump lost horizontal run momentum\n");
        return false;
    }

    std::printf("PASS [locomotion]: double-tap Run, diagonal tolerance, no false triggers, dash-jump momentum\n");
    return true;
}

} // namespace

int main() {
    if (!testCombatAndMidHitstopSnapshot()) return 1;
    if (!testSimultaneousMutualHitFairness()) return 1;
    if (!testDiagonal45HitSymmetry()) return 1;
    if (!testDoubleTapRunAndNoFalseTrigger()) return 1;
    return 0;
}

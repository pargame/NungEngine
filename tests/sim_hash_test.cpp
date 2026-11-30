#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <string>

#include "sim/Locomotion.hpp"
#include "sim/ScriptedBot.hpp"
#include "sim/SimConfig.hpp"
#include "sim/SimState.hpp"

namespace {

nung::SimState stepSlot0(nung::SimState state, const nung::SimConfig& cfg, int8_t mx, int8_t mz,
                         uint16_t buttons = nung::kBtnNone, bool missing = false) {
    nung::TickInputs in{};
    in.slots[0].frame.moveX = mx;
    in.slots[0].frame.moveZ = mz;
    in.slots[0].frame.buttons = buttons;
    in.slots[0].missing = missing;
    return nung::step(state, in, cfg, nullptr);
}

bool testConfigLoadAndValidation(nung::SimConfig& outCfg) {
    std::string err;
    if (!nung::loadSimConfigFromDir(nung::resolveDefaultTuningDir(), outCfg, err)) {
        std::fprintf(stderr, "FAIL: loadSimConfigFromDir failed: %s\n", err.c_str());
        return false;
    }

    auto expectInvalidStruct = [&](const char* label, auto mutate) {
        nung::SimConfig bad = outCfg;
        mutate(bad);
        std::string e;
        if (nung::validateSimConfig(bad, e)) {
            std::fprintf(stderr, "FAIL: validateSimConfig unexpectedly accepted: %s\n", label);
            return false;
        }
        return true;
    };

    if (!expectInvalidStruct("runSpeed < walkSpeed", [](auto& c) { c.fighter.runSpeed = c.fighter.walkSpeed - 1.0f; })) return false;
    if (!expectInvalidStruct("hitstunFrames == 0", [](auto& c) { c.basicAttack.hitstunFrames = 0; })) return false;
    if (!expectInvalidStruct("inputBufferWindowFrames == 0", [](auto& c) { c.fighter.inputBufferWindowFrames = 0; })) return false;
    if (!expectInvalidStruct("totalFrames > 600", [](auto& c) { c.basicAttack.recoveryFrames = 600; })) return false;
    if (!expectInvalidStruct("walkSpeed == inf", [](auto& c) { c.fighter.walkSpeed = INFINITY; })) return false;

    const std::string validFighter = R"({
        "capsuleRadius": 0.45, "capsuleHalfSegment": 0.30,
        "walkSpeed": 5.5, "runSpeed": 9.5,
        "airAccel": 18.0, "airMaxControlSpeed": 5.5,
        "jumpVelY": 8.5, "gravity": -22.0,
        "knockbackDragPerSec": 14.0, "arenaHalfExtent": 7.5,
        "doubleTapWindowFrames": 12, "inputBufferWindowFrames": 6
    })";
    const std::string validAttacks = R"({
        "basic": {
            "startupFrames": 4, "activeFrames": 6, "recoveryFrames": 10,
            "hitstopFrames": 4, "hitstunFrames": 16,
            "hitboxForwardOffset": 0.95, "hitboxHeightOffset": 0.85,
            "hitboxRadius": 0.62, "knockbackHorizontal": 10.5, "knockbackUpward": 5.2
        }
    })";

    auto expectJsonReject = [&](const char* label, const std::string& fJson, const std::string& aJson) {
        nung::SimConfig tmp{};
        std::string e;
        if (nung::loadSimConfigFromJsonStrings(fJson, aJson, tmp, e)) {
            std::fprintf(stderr, "FAIL: JSON loader unexpectedly accepted: %s\n", label);
            return false;
        }
        return true;
    };

    // Unknown key typo
    std::string typoFighter = validFighter;
    typoFighter.replace(typoFighter.find("walkSpeed"), 9, "walkSpeeed");
    if (!expectJsonReject("unknown key typo", typoFighter, validAttacks)) return false;

    // Float in integer field (4.7)
    std::string floatIntAttacks = validAttacks;
    floatIntAttacks.replace(floatIntAttacks.find("\"startupFrames\": 4"), 18, "\"startupFrames\": 4.7");
    if (!expectJsonReject("float in integer field", validFighter, floatIntAttacks)) return false;

    // uint8 out of range (300 and -1)
    std::string overU8 = validFighter;
    overU8.replace(overU8.find("\"doubleTapWindowFrames\": 12"), 27, "\"doubleTapWindowFrames\": 300");
    if (!expectJsonReject("uint8 overflow 300", overU8, validAttacks)) return false;

    std::string negU8 = validFighter;
    negU8.replace(negU8.find("\"doubleTapWindowFrames\": 12"), 27, "\"doubleTapWindowFrames\": -1");
    if (!expectJsonReject("uint8 negative -1", negU8, validAttacks)) return false;

    // Non-finite float (1e39)
    std::string infFloat = validFighter;
    infFloat.replace(infFloat.find("\"walkSpeed\": 5.5"), 16, "\"walkSpeed\": 1e39");
    if (!expectJsonReject("float overflow 1e39", infFloat, validAttacks)) return false;

    std::printf("PASS [config-ssot]: strict JSON SSOT load, schema & bounds checks passed (cfgHash=0x%016" PRIx64 ")\n",
                nung::hashSimConfig(outCfg));
    return true;
}

bool testCombatAndMidHitstopSnapshot(const nung::SimConfig& cfg) {
    constexpr uint32_t kTotalTicks = 90;
    constexpr uint32_t kSplitTick = 39;

    nung::SimState continuous = nung::createInitialSimState();
    const float dummyStartX = continuous.fighters[1].pos.x;
    nung::PresentationEventQueue allEvents{};
    continuous = nung::runScriptedTicks(continuous, 0, kTotalTicks, cfg, &allEvents);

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

    const nung::SimState split = nung::runScriptedTicks(nung::createInitialSimState(), 0, kSplitTick, cfg);
    if (split.fighters[0].action != nung::FighterAction::Attack || split.fighters[0].hitstopFrames == 0) {
        std::fprintf(stderr, "FAIL: tick %u snapshot did not capture active attack+hitstop\n", kSplitTick);
        return false;
    }

    const auto snapshot = nung::serializeSimState(split);
    nung::SimState restored{};
    if (!nung::deserializeSimState(snapshot, restored)) {
        std::fprintf(stderr, "FAIL: deserializeSimState returned false\n");
        return false;
    }
    restored = nung::runScriptedTicks(restored, kSplitTick, kTotalTicks, cfg);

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

bool testSimultaneousMutualHitFairness(const nung::SimConfig& cfg) {
    nung::SimState state = nung::createInitialSimState();
    state.fighters[0].pos = {-0.6f, 0.0f, 0.0f};
    state.fighters[1].pos = { 0.6f, 0.0f, 0.0f};

    nung::TickInputs pressBoth{};
    pressBoth.slots[0].frame.buttons = nung::kBtnAttack;
    pressBoth.slots[1].frame.buttons = nung::kBtnAttack;
    nung::TickInputs idle{};

    state = nung::step(state, pressBoth, cfg, nullptr);
    for (int i = 0; i < cfg.basicAttack.startupFrames; ++i) {
        state = nung::step(state, idle, cfg, nullptr);
    }

    if (state.fighters[0].action != nung::FighterAction::Hitstun ||
        state.fighters[1].action != nung::FighterAction::Hitstun) {
        std::fprintf(stderr, "FAIL: simultaneous mutual hit was not symmetric\n");
        return false;
    }
    std::printf("PASS [mutual-hit]: both fighters entered Hitstun simultaneously\n");
    return true;
}

bool testDiagonal45HitSymmetry(const nung::SimConfig& cfg) {
    const float reach = cfg.basicAttack.hitboxForwardOffset + cfg.basicAttack.hitboxRadius + cfg.fighter.capsuleRadius;

    nung::SimState hitCase = nung::createInitialSimState();
    hitCase.fighters[0].pos = {0.0f, 0.0f, 0.0f};
    hitCase.fighters[0].facingDir8 = 3;
    const float dHit = (reach - 0.07f) * nung::kInvSqrt2;
    hitCase.fighters[1].pos = {dHit, 0.0f, -dHit};

    nung::TickInputs atk{};
    atk.slots[0].frame.buttons = nung::kBtnAttack;
    nung::TickInputs idle{};
    hitCase = nung::step(hitCase, atk, cfg, nullptr);
    for (int i = 0; i < cfg.basicAttack.startupFrames; ++i) {
        hitCase = nung::step(hitCase, idle, cfg, nullptr);
    }
    if (hitCase.fighters[1].action != nung::FighterAction::Hitstun) {
        std::fprintf(stderr, "FAIL: 45-deg diagonal attack inside reach should hit\n");
        return false;
    }

    nung::SimState missCase = nung::createInitialSimState();
    missCase.fighters[0].pos = {0.0f, 0.0f, 0.0f};
    missCase.fighters[0].facingDir8 = 3;
    const float dMiss = (reach + 0.08f) * nung::kInvSqrt2;
    missCase.fighters[1].pos = {dMiss, 0.0f, -dMiss};

    missCase = nung::step(missCase, atk, cfg, nullptr);
    for (int i = 0; i < cfg.basicAttack.startupFrames + cfg.basicAttack.activeFrames; ++i) {
        missCase = nung::step(missCase, idle, cfg, nullptr);
    }
    if (missCase.fighters[1].action == nung::FighterAction::Hitstun) {
        std::fprintf(stderr, "FAIL: 45-deg diagonal attack outside reach should miss\n");
        return false;
    }

    std::printf("PASS [diagonal-45]: capsule+sphere reach is rotationally symmetric at 45 deg\n");
    return true;
}

bool testDoubleTapRunAndNoFalseTrigger(const nung::SimConfig& cfg) {
    nung::SimState s = nung::createInitialSimState();
    s = stepSlot0(s, cfg, 127, 0);
    s = stepSlot0(s, cfg, 0, 0);
    s = stepSlot0(s, cfg, 127, 0);
    if (s.fighters[0].action != nung::FighterAction::Run || s.fighters[0].vel.x < cfg.fighter.runSpeed - 0.1f) {
        std::fprintf(stderr, "FAIL: double-tap D did not enter Run\n");
        return false;
    }

    nung::SimState noNeutral = nung::createInitialSimState();
    noNeutral = stepSlot0(noNeutral, cfg, 127, 0);
    noNeutral = stepSlot0(noNeutral, cfg, 127, -127);
    noNeutral = stepSlot0(noNeutral, cfg, 127, 0);
    if (noNeutral.fighters[0].action == nung::FighterAction::Run) {
        std::fprintf(stderr, "FAIL: D -> D+W -> D falsely triggered Run\n");
        return false;
    }

    nung::SimState diag = nung::createInitialSimState();
    diag = stepSlot0(diag, cfg, 127, 0);
    diag = stepSlot0(diag, cfg, 0, 0);
    diag = stepSlot0(diag, cfg, 127, -127);
    if (diag.fighters[0].action != nung::FighterAction::Run) {
        std::fprintf(stderr, "FAIL: diagonal rollover D -> neutral -> D+W did not enter Run\n");
        return false;
    }

    nung::SimState miss = nung::createInitialSimState();
    miss = stepSlot0(miss, cfg, 127, 0);
    miss = stepSlot0(miss, cfg, 0, 0, nung::kBtnNone, true);
    miss = stepSlot0(miss, cfg, 0, 0, nung::kBtnNone, true);
    miss = stepSlot0(miss, cfg, 0, 0, nung::kBtnNone, true);
    miss = stepSlot0(miss, cfg, 127, 0);
    if (miss.fighters[0].action == nung::FighterAction::Run) {
        std::fprintf(stderr, "FAIL: missing-input neutral falsely triggered Run\n");
        return false;
    }

    nung::SimState dashJump = s;
    dashJump = stepSlot0(dashJump, cfg, 127, 0, nung::kBtnJump);
    dashJump = stepSlot0(dashJump, cfg, 127, 0);
    dashJump = stepSlot0(dashJump, cfg, 127, 0);
    if (dashJump.fighters[0].action != nung::FighterAction::Airborne ||
        dashJump.fighters[0].vel.x < cfg.fighter.runSpeed - 0.5f) {
        std::fprintf(stderr, "FAIL: dash jump lost horizontal run momentum\n");
        return false;
    }

    std::printf("PASS [locomotion]: double-tap Run, diagonal tolerance, no false triggers, dash-jump momentum\n");
    return true;
}

} // namespace

int main() {
    nung::SimConfig cfg{};
    if (!testConfigLoadAndValidation(cfg)) return 1;
    if (!testCombatAndMidHitstopSnapshot(cfg)) return 1;
    if (!testSimultaneousMutualHitFairness(cfg)) return 1;
    if (!testDiagonal45HitSymmetry(cfg)) return 1;
    if (!testDoubleTapRunAndNoFalseTrigger(cfg)) return 1;
    return 0;
}

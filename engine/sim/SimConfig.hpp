#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include "core/Types.hpp"

namespace nung {

struct FighterSpec {
    float   capsuleRadius = 0.45f;
    float   capsuleHalfSegment = 0.30f;
    float   walkSpeed = 5.5f;
    float   runSpeed = 9.5f;
    float   airAccel = 18.0f;
    float   airMaxControlSpeed = 5.5f;
    float   jumpVelY = 8.5f;
    float   gravity = -22.0f;
    float   knockbackDragPerSec = 14.0f;
    float   arenaHalfExtent = 7.5f;
    uint8_t doubleTapWindowFrames = 12;
    uint8_t inputBufferWindowFrames = 6;
};

struct AttackSpec {
    uint16_t startupFrames = 4;
    uint16_t activeFrames = 6;
    uint16_t recoveryFrames = 10;
    uint16_t hitstopFrames = 4;
    uint16_t hitstunFrames = 16;
    float    hitboxForwardOffset = 0.95f;
    float    hitboxHeightOffset = 0.85f;
    float    hitboxRadius = 0.62f;
    float    knockbackHorizontal = 10.5f;
    float    knockbackUpward = 5.2f;

    constexpr uint32_t totalFrames() const noexcept {
        return static_cast<uint32_t>(startupFrames) +
               static_cast<uint32_t>(activeFrames) +
               static_cast<uint32_t>(recoveryFrames);
    }
};

struct SpawnSpec {
    float  x = 0.0f;
    float  z = 0.0f;
    int8_t facingDir8 = 0;
};

// 인원은 spawns 개수로 정해지며 kMaxPlayers를 넘을 수 없다.
struct ModeSpec {
    uint8_t playerCount = 2;
    std::array<SpawnSpec, kMaxPlayers> spawns{{{-2.2f, 0.0f, 2}, {2.2f, 0.0f, 6}}};
};

struct SimConfig {
    FighterSpec fighter{};
    AttackSpec  basicAttack{};
    ModeSpec    mode{};
};

SimConfig defaultSimConfig() noexcept;
bool validateSimConfig(const SimConfig& config, std::string& outError);
bool loadSimConfigFromJsonStrings(const std::string& fighterJsonText, const std::string& attacksJsonText,
                                  const std::string& modeJsonText, SimConfig& outConfig, std::string& outError);
bool loadSimConfigFromDir(const std::filesystem::path& tuningDir, SimConfig& outConfig, std::string& outError);
uint64_t hashSimConfig(const SimConfig& config) noexcept;
std::filesystem::path resolveDefaultTuningDir();

} // namespace nung

#include "sim/SimConfig.hpp"

#include <fstream>
#include <nlohmann/json.hpp>

namespace nung {

namespace {

using json = nlohmann::json;

bool parseJsonFile(const std::filesystem::path& path, json& outJson, std::string& outError) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        outError = "Failed to open tuning file: " + path.string();
        return false;
    }
    try {
        outJson = json::parse(ifs, nullptr, true, /*ignore_comments=*/true);
    } catch (const json::parse_error& e) {
        outError = "JSON parse error in " + path.string() + ": " + e.what();
        return false;
    }
    return true;
}

template <typename T>
bool readOptional(const json& obj, const char* key, T& dst, std::string& outError, const char* fileLabel) {
    auto it = obj.find(key);
    if (it == obj.end()) return true;
    try {
        dst = it->get<T>();
    } catch (const json::type_error& e) {
        outError = std::string("Invalid type for '") + key + "' in " + fileLabel + ": " + e.what();
        return false;
    }
    return true;
}

} // namespace

SimConfig defaultSimConfig() noexcept {
    return SimConfig{};
}

bool validateSimConfig(const SimConfig& c, std::string& outError) {
    const auto& f = c.fighter;
    if (f.capsuleRadius <= 0.0f) { outError = "fighter.capsuleRadius must be > 0"; return false; }
    if (f.capsuleHalfSegment < 0.0f) { outError = "fighter.capsuleHalfSegment must be >= 0"; return false; }
    if (f.walkSpeed <= 0.0f) { outError = "fighter.walkSpeed must be > 0"; return false; }
    if (f.runSpeed < f.walkSpeed) { outError = "fighter.runSpeed must be >= walkSpeed"; return false; }
    if (f.airAccel < 0.0f) { outError = "fighter.airAccel must be >= 0"; return false; }
    if (f.airMaxControlSpeed < 0.0f) { outError = "fighter.airMaxControlSpeed must be >= 0"; return false; }
    if (f.jumpVelY <= 0.0f) { outError = "fighter.jumpVelY must be > 0"; return false; }
    if (f.gravity >= 0.0f) { outError = "fighter.gravity must be < 0"; return false; }
    if (f.knockbackDragPerSec < 0.0f) { outError = "fighter.knockbackDragPerSec must be >= 0"; return false; }
    if (f.arenaHalfExtent <= 0.0f) { outError = "fighter.arenaHalfExtent must be > 0"; return false; }

    const auto& a = c.basicAttack;
    if (a.activeFrames == 0) { outError = "attacks.basic.activeFrames must be > 0"; return false; }
    if (a.totalFrames() == 0) { outError = "attacks.basic.totalFrames must be > 0"; return false; }
    if (a.hitboxRadius <= 0.0f) { outError = "attacks.basic.hitboxRadius must be > 0"; return false; }
    if (a.knockbackHorizontal < 0.0f) { outError = "attacks.basic.knockbackHorizontal must be >= 0"; return false; }
    if (a.knockbackUpward < 0.0f) { outError = "attacks.basic.knockbackUpward must be >= 0"; return false; }
    return true;
}

bool loadSimConfigFromDir(const std::filesystem::path& tuningDir, SimConfig& outConfig, std::string& outError) {
    SimConfig cfg = defaultSimConfig();

    json fighterJson;
    if (!parseJsonFile(tuningDir / "fighter.json", fighterJson, outError)) return false;
    if (!fighterJson.is_object()) {
        outError = "fighter.json root must be a JSON object";
        return false;
    }

    auto& f = cfg.fighter;
    if (!readOptional(fighterJson, "capsuleRadius", f.capsuleRadius, outError, "fighter.json")) return false;
    if (!readOptional(fighterJson, "capsuleHalfSegment", f.capsuleHalfSegment, outError, "fighter.json")) return false;
    if (!readOptional(fighterJson, "walkSpeed", f.walkSpeed, outError, "fighter.json")) return false;
    if (!readOptional(fighterJson, "runSpeed", f.runSpeed, outError, "fighter.json")) return false;
    if (!readOptional(fighterJson, "airAccel", f.airAccel, outError, "fighter.json")) return false;
    if (!readOptional(fighterJson, "airMaxControlSpeed", f.airMaxControlSpeed, outError, "fighter.json")) return false;
    if (!readOptional(fighterJson, "jumpVelY", f.jumpVelY, outError, "fighter.json")) return false;
    if (!readOptional(fighterJson, "gravity", f.gravity, outError, "fighter.json")) return false;
    if (!readOptional(fighterJson, "knockbackDragPerSec", f.knockbackDragPerSec, outError, "fighter.json")) return false;
    if (!readOptional(fighterJson, "arenaHalfExtent", f.arenaHalfExtent, outError, "fighter.json")) return false;
    if (!readOptional(fighterJson, "doubleTapWindowFrames", f.doubleTapWindowFrames, outError, "fighter.json")) return false;
    if (!readOptional(fighterJson, "inputBufferWindowFrames", f.inputBufferWindowFrames, outError, "fighter.json")) return false;

    json attacksJson;
    if (!parseJsonFile(tuningDir / "attacks.json", attacksJson, outError)) return false;
    if (!attacksJson.is_object() || !attacksJson.contains("basic") || !attacksJson["basic"].is_object()) {
        outError = "attacks.json must contain a 'basic' object";
        return false;
    }

    const auto& basic = attacksJson["basic"];
    auto& a = cfg.basicAttack;
    if (!readOptional(basic, "startupFrames", a.startupFrames, outError, "attacks.json")) return false;
    if (!readOptional(basic, "activeFrames", a.activeFrames, outError, "attacks.json")) return false;
    if (!readOptional(basic, "recoveryFrames", a.recoveryFrames, outError, "attacks.json")) return false;
    if (!readOptional(basic, "hitstopFrames", a.hitstopFrames, outError, "attacks.json")) return false;
    if (!readOptional(basic, "hitstunFrames", a.hitstunFrames, outError, "attacks.json")) return false;
    if (!readOptional(basic, "hitboxForwardOffset", a.hitboxForwardOffset, outError, "attacks.json")) return false;
    if (!readOptional(basic, "hitboxHeightOffset", a.hitboxHeightOffset, outError, "attacks.json")) return false;
    if (!readOptional(basic, "hitboxRadius", a.hitboxRadius, outError, "attacks.json")) return false;
    if (!readOptional(basic, "knockbackHorizontal", a.knockbackHorizontal, outError, "attacks.json")) return false;
    if (!readOptional(basic, "knockbackUpward", a.knockbackUpward, outError, "attacks.json")) return false;

    if (!validateSimConfig(cfg, outError)) return false;

    outConfig = cfg;
    return true;
}

std::filesystem::path resolveDefaultTuningDir() {
    const std::filesystem::path localRel = std::filesystem::path("data") / "tuning";
    if (std::filesystem::exists(localRel / "fighter.json")) {
        return localRel;
    }
#ifdef NUNG_TUNING_DIR
    const std::filesystem::path configured(NUNG_TUNING_DIR);
    if (std::filesystem::exists(configured / "fighter.json")) {
        return configured;
    }
#endif
    return localRel;
}

} // namespace nung

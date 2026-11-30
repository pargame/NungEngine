#include "sim/SimConfig.hpp"

#include <cmath>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <nlohmann/json.hpp>
#include <sstream>

namespace nung {

namespace {

using json = nlohmann::json;

constexpr uint32_t kMaxAttackTotalFrames = 600;

bool readFileText(const std::filesystem::path& path, std::string& outText, std::string& outError) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        outError = "Failed to open tuning file: " + path.string();
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    outText = oss.str();
    return true;
}

bool parseJsonText(const std::string& text, const char* label, json& outJson, std::string& outError) {
    try {
        outJson = json::parse(text, nullptr, true, /*ignore_comments=*/true);
    } catch (const json::parse_error& e) {
        outError = std::string("JSON parse error in ") + label + ": " + e.what();
        return false;
    }
    if (!outJson.is_object()) {
        outError = std::string(label) + " root must be a JSON object";
        return false;
    }
    return true;
}

bool rejectUnknownKeys(const json& obj, std::initializer_list<const char*> allowed,
                       const char* label, std::string& outError) {
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        bool found = false;
        for (const char* k : allowed) {
            if (it.key() == k) {
                found = true;
                break;
            }
        }
        if (!found) {
            outError = std::string("Unknown key '") + it.key() + "' in " + label;
            return false;
        }
    }
    return true;
}

bool readRequiredFloat(const json& obj, const char* key, float& dst, const char* label, std::string& outError) {
    auto it = obj.find(key);
    if (it == obj.end()) {
        outError = std::string("Missing required key '") + key + "' in " + label;
        return false;
    }
    if (!it->is_number()) {
        outError = std::string("Key '") + key + "' in " + label + " must be a number";
        return false;
    }
    const double d = it->get<double>();
    if (!std::isfinite(d) || std::fabs(d) > static_cast<double>(std::numeric_limits<float>::max())) {
        outError = std::string("Key '") + key + "' in " + label + " must be a finite float";
        return false;
    }
    dst = static_cast<float>(d);
    return true;
}

template <typename UIntT>
bool readRequiredUInt(const json& obj, const char* key, UIntT& dst, const char* label, std::string& outError) {
    auto it = obj.find(key);
    if (it == obj.end()) {
        outError = std::string("Missing required key '") + key + "' in " + label;
        return false;
    }
    if (!it->is_number_integer()) {
        outError = std::string("Key '") + key + "' in " + label + " must be an integer";
        return false;
    }
    const int64_t v = it->get<int64_t>();
    if (v < 0 || v > static_cast<int64_t>(std::numeric_limits<UIntT>::max())) {
        outError = std::string("Key '") + key + "' in " + label + " is out of range";
        return false;
    }
    dst = static_cast<UIntT>(v);
    return true;
}

void hashBytes(uint64_t& h, const void* data, size_t size) noexcept {
    const auto* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) {
        h ^= static_cast<uint64_t>(p[i]);
        h *= 1099511628211ULL;
    }
}

template <typename T>
void hashVal(uint64_t& h, const T& v) noexcept {
    hashBytes(h, &v, sizeof(T));
}

} // namespace

SimConfig defaultSimConfig() noexcept {
    return SimConfig{};
}

bool validateSimConfig(const SimConfig& c, std::string& outError) {
    const auto& f = c.fighter;
    auto finite = [](float v) { return std::isfinite(v); };

    if (!finite(f.capsuleRadius) || f.capsuleRadius <= 0.0f) { outError = "fighter.capsuleRadius must be finite and > 0"; return false; }
    if (!finite(f.capsuleHalfSegment) || f.capsuleHalfSegment < 0.0f) { outError = "fighter.capsuleHalfSegment must be finite and >= 0"; return false; }
    if (!finite(f.walkSpeed) || f.walkSpeed <= 0.0f) { outError = "fighter.walkSpeed must be finite and > 0"; return false; }
    if (!finite(f.runSpeed) || f.runSpeed < f.walkSpeed) { outError = "fighter.runSpeed must be finite and >= walkSpeed"; return false; }
    if (!finite(f.airAccel) || f.airAccel < 0.0f) { outError = "fighter.airAccel must be finite and >= 0"; return false; }
    if (!finite(f.airMaxControlSpeed) || f.airMaxControlSpeed < 0.0f) { outError = "fighter.airMaxControlSpeed must be finite and >= 0"; return false; }
    if (!finite(f.jumpVelY) || f.jumpVelY <= 0.0f) { outError = "fighter.jumpVelY must be finite and > 0"; return false; }
    if (!finite(f.gravity) || f.gravity >= 0.0f) { outError = "fighter.gravity must be finite and < 0"; return false; }
    if (!finite(f.knockbackDragPerSec) || f.knockbackDragPerSec < 0.0f) { outError = "fighter.knockbackDragPerSec must be finite and >= 0"; return false; }
    if (!finite(f.arenaHalfExtent) || f.arenaHalfExtent <= 0.0f) { outError = "fighter.arenaHalfExtent must be finite and > 0"; return false; }
    if (f.inputBufferWindowFrames < 1) { outError = "fighter.inputBufferWindowFrames must be >= 1"; return false; }

    const auto& a = c.basicAttack;
    if (a.activeFrames == 0) { outError = "attacks.basic.activeFrames must be > 0"; return false; }
    if (a.hitstunFrames == 0) { outError = "attacks.basic.hitstunFrames must be > 0"; return false; }
    const uint32_t total = a.totalFrames();
    if (total == 0 || total > kMaxAttackTotalFrames) {
        outError = "attacks.basic totalFrames must be in [1, 600]";
        return false;
    }
    if (!finite(a.hitboxForwardOffset)) { outError = "attacks.basic.hitboxForwardOffset must be finite"; return false; }
    if (!finite(a.hitboxHeightOffset)) { outError = "attacks.basic.hitboxHeightOffset must be finite"; return false; }
    if (!finite(a.hitboxRadius) || a.hitboxRadius <= 0.0f) { outError = "attacks.basic.hitboxRadius must be finite and > 0"; return false; }
    if (!finite(a.knockbackHorizontal) || a.knockbackHorizontal < 0.0f) { outError = "attacks.basic.knockbackHorizontal must be finite and >= 0"; return false; }
    if (!finite(a.knockbackUpward) || a.knockbackUpward < 0.0f) { outError = "attacks.basic.knockbackUpward must be finite and >= 0"; return false; }

    const auto& m = c.mode;
    if (m.playerCount < 1 || m.playerCount > kMaxPlayers) {
        outError = "mode.spawns count must be in [1, " + std::to_string(kMaxPlayers) + "]";
        return false;
    }
    for (uint32_t i = 0; i < m.playerCount; ++i) {
        const SpawnSpec& s = m.spawns[i];
        if (!finite(s.x) || !finite(s.z) ||
            std::fabs(s.x) > f.arenaHalfExtent || std::fabs(s.z) > f.arenaHalfExtent) {
            outError = "mode.spawns[" + std::to_string(i) + "] must be finite and inside the arena";
            return false;
        }
        if (s.facingDir8 < 0 || s.facingDir8 > 7) {
            outError = "mode.spawns[" + std::to_string(i) + "].facingDir8 must be in [0, 7]";
            return false;
        }
    }
    return true;
}

bool loadSimConfigFromJsonStrings(const std::string& fighterJsonText, const std::string& attacksJsonText,
                                  const std::string& modeJsonText, SimConfig& outConfig, std::string& outError) {
    json fighterJson;
    if (!parseJsonText(fighterJsonText, "fighter.json", fighterJson, outError)) return false;

    if (!rejectUnknownKeys(fighterJson, {
            "capsuleRadius", "capsuleHalfSegment", "walkSpeed", "runSpeed",
            "airAccel", "airMaxControlSpeed", "jumpVelY", "gravity",
            "knockbackDragPerSec", "arenaHalfExtent", "doubleTapWindowFrames",
            "inputBufferWindowFrames"
        }, "fighter.json", outError)) {
        return false;
    }

    SimConfig cfg{};
    auto& f = cfg.fighter;
    if (!readRequiredFloat(fighterJson, "capsuleRadius", f.capsuleRadius, "fighter.json", outError)) return false;
    if (!readRequiredFloat(fighterJson, "capsuleHalfSegment", f.capsuleHalfSegment, "fighter.json", outError)) return false;
    if (!readRequiredFloat(fighterJson, "walkSpeed", f.walkSpeed, "fighter.json", outError)) return false;
    if (!readRequiredFloat(fighterJson, "runSpeed", f.runSpeed, "fighter.json", outError)) return false;
    if (!readRequiredFloat(fighterJson, "airAccel", f.airAccel, "fighter.json", outError)) return false;
    if (!readRequiredFloat(fighterJson, "airMaxControlSpeed", f.airMaxControlSpeed, "fighter.json", outError)) return false;
    if (!readRequiredFloat(fighterJson, "jumpVelY", f.jumpVelY, "fighter.json", outError)) return false;
    if (!readRequiredFloat(fighterJson, "gravity", f.gravity, "fighter.json", outError)) return false;
    if (!readRequiredFloat(fighterJson, "knockbackDragPerSec", f.knockbackDragPerSec, "fighter.json", outError)) return false;
    if (!readRequiredFloat(fighterJson, "arenaHalfExtent", f.arenaHalfExtent, "fighter.json", outError)) return false;
    if (!readRequiredUInt(fighterJson, "doubleTapWindowFrames", f.doubleTapWindowFrames, "fighter.json", outError)) return false;
    if (!readRequiredUInt(fighterJson, "inputBufferWindowFrames", f.inputBufferWindowFrames, "fighter.json", outError)) return false;

    json attacksJson;
    if (!parseJsonText(attacksJsonText, "attacks.json", attacksJson, outError)) return false;
    if (!rejectUnknownKeys(attacksJson, {"basic"}, "attacks.json", outError)) return false;
    if (!attacksJson.contains("basic") || !attacksJson["basic"].is_object()) {
        outError = "attacks.json must contain a 'basic' object";
        return false;
    }

    const auto& basic = attacksJson["basic"];
    if (!rejectUnknownKeys(basic, {
            "startupFrames", "activeFrames", "recoveryFrames", "hitstopFrames",
            "hitstunFrames", "hitboxForwardOffset", "hitboxHeightOffset",
            "hitboxRadius", "knockbackHorizontal", "knockbackUpward"
        }, "attacks.json:basic", outError)) {
        return false;
    }

    auto& a = cfg.basicAttack;
    if (!readRequiredUInt(basic, "startupFrames", a.startupFrames, "attacks.json:basic", outError)) return false;
    if (!readRequiredUInt(basic, "activeFrames", a.activeFrames, "attacks.json:basic", outError)) return false;
    if (!readRequiredUInt(basic, "recoveryFrames", a.recoveryFrames, "attacks.json:basic", outError)) return false;
    if (!readRequiredUInt(basic, "hitstopFrames", a.hitstopFrames, "attacks.json:basic", outError)) return false;
    if (!readRequiredUInt(basic, "hitstunFrames", a.hitstunFrames, "attacks.json:basic", outError)) return false;
    if (!readRequiredFloat(basic, "hitboxForwardOffset", a.hitboxForwardOffset, "attacks.json:basic", outError)) return false;
    if (!readRequiredFloat(basic, "hitboxHeightOffset", a.hitboxHeightOffset, "attacks.json:basic", outError)) return false;
    if (!readRequiredFloat(basic, "hitboxRadius", a.hitboxRadius, "attacks.json:basic", outError)) return false;
    if (!readRequiredFloat(basic, "knockbackHorizontal", a.knockbackHorizontal, "attacks.json:basic", outError)) return false;
    if (!readRequiredFloat(basic, "knockbackUpward", a.knockbackUpward, "attacks.json:basic", outError)) return false;

    json modeJson;
    if (!parseJsonText(modeJsonText, "mode.json", modeJson, outError)) return false;
    if (!rejectUnknownKeys(modeJson, {"spawns"}, "mode.json", outError)) return false;
    auto spawnsIt = modeJson.find("spawns");
    if (spawnsIt == modeJson.end() || !spawnsIt->is_array()) {
        outError = "mode.json must contain a 'spawns' array";
        return false;
    }
    if (spawnsIt->empty() || spawnsIt->size() > kMaxPlayers) {
        outError = "mode.json spawns count must be in [1, " + std::to_string(kMaxPlayers) + "]";
        return false;
    }
    auto& m = cfg.mode;
    m.playerCount = static_cast<uint8_t>(spawnsIt->size());
    m.spawns = {};
    for (size_t i = 0; i < spawnsIt->size(); ++i) {
        const auto& sj = (*spawnsIt)[i];
        const std::string label = "mode.json:spawns[" + std::to_string(i) + "]";
        if (!sj.is_object()) {
            outError = label + " must be an object";
            return false;
        }
        if (!rejectUnknownKeys(sj, {"x", "z", "facingDir8"}, label.c_str(), outError)) return false;
        SpawnSpec& s = m.spawns[i];
        if (!readRequiredFloat(sj, "x", s.x, label.c_str(), outError)) return false;
        if (!readRequiredFloat(sj, "z", s.z, label.c_str(), outError)) return false;
        if (!readRequiredUInt(sj, "facingDir8", s.facingDir8, label.c_str(), outError)) return false;
    }

    if (!validateSimConfig(cfg, outError)) return false;

    outConfig = cfg;
    return true;
}

bool loadSimConfigFromDir(const std::filesystem::path& tuningDir, SimConfig& outConfig, std::string& outError) {
    std::string fighterText;
    std::string attacksText;
    std::string modeText;
    if (!readFileText(tuningDir / "fighter.json", fighterText, outError)) return false;
    if (!readFileText(tuningDir / "attacks.json", attacksText, outError)) return false;
    if (!readFileText(tuningDir / "mode.json", modeText, outError)) return false;
    return loadSimConfigFromJsonStrings(fighterText, attacksText, modeText, outConfig, outError);
}

uint64_t hashSimConfig(const SimConfig& c) noexcept {
    uint64_t h = 14695981039346656037ULL;
    const auto& f = c.fighter;
    hashVal(h, f.capsuleRadius);
    hashVal(h, f.capsuleHalfSegment);
    hashVal(h, f.walkSpeed);
    hashVal(h, f.runSpeed);
    hashVal(h, f.airAccel);
    hashVal(h, f.airMaxControlSpeed);
    hashVal(h, f.jumpVelY);
    hashVal(h, f.gravity);
    hashVal(h, f.knockbackDragPerSec);
    hashVal(h, f.arenaHalfExtent);
    hashVal(h, f.doubleTapWindowFrames);
    hashVal(h, f.inputBufferWindowFrames);

    const auto& a = c.basicAttack;
    hashVal(h, a.startupFrames);
    hashVal(h, a.activeFrames);
    hashVal(h, a.recoveryFrames);
    hashVal(h, a.hitstopFrames);
    hashVal(h, a.hitstunFrames);
    hashVal(h, a.hitboxForwardOffset);
    hashVal(h, a.hitboxHeightOffset);
    hashVal(h, a.hitboxRadius);
    hashVal(h, a.knockbackHorizontal);
    hashVal(h, a.knockbackUpward);

    const auto& m = c.mode;
    hashVal(h, m.playerCount);
    for (uint32_t i = 0; i < m.playerCount && i < kMaxPlayers; ++i) {
        hashVal(h, m.spawns[i].x);
        hashVal(h, m.spawns[i].z);
        hashVal(h, m.spawns[i].facingDir8);
    }
    return h;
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

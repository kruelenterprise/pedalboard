#pragma once
// Preset + A/B logic without any dependency on the plugin host (testable). Source of truth: spec/presets.json (a test checks they match).
// Only gain, tight and mode are defined by the spec; every other value inherits the proposed baseline until the artist calibrates full snapshots.
#include <map>
#include <string>
#include <array>
#include <cstring>
#include <vector>
#include <sstream>
#include <algorithm>
#include <cstdlib>

namespace ald::presets {
using Values = std::map<std::string, float>;

struct Preset { const char* name; float gain, tight; int mode; };   // mode: 0 Classic, 1 High Gain, 2 Ultra Gain
inline constexpr std::array<Preset, 10> kPresets { {
    { "Aurelio Signature", 78, 55, 1 }, { "British Boutique", 45, 30, 0 }, { "Classic Rock Head", 38, 35, 0 }, { "Modern Hard Rock", 70, 65, 1 },
    { "Singing Lead", 85, 40, 1 }, { "Arena Solo", 90, 50, 2 }, { "Heavy Rhythm", 95, 85, 2 }, { "Liquid Sustain", 92, 45, 2 },
    { "Vintage Hot Rod", 60, 25, 0 }, { "Maximum Gain", 100, 90, 2 } } };

// Baseline (spec 06). quality and bypass are NOT part of presets/A-B: quality stays global so latency never changes during playback.
inline Values baseline() {
    return { { "input", 0 }, { "gain", 78 }, { "tight", 55 }, { "boost", 6 }, { "boostEnable", 0 }, { "bias", 0 }, { "bass", 5 }, { "middle", 5 }, { "treble", 5 },
             { "presence", 5 }, { "depth", 5 }, { "master", 50 }, { "sag", 30 }, { "resonance", 50 }, { "output", 0 }, { "gateThreshold", -65 },
             { "gateRelease", 180 }, { "gateAdaptive", 1 }, { "mode", 1 } };
}
inline Values presetValues(int index) {
    auto v = baseline(); if (index < 0 || index >= (int) kPresets.size()) return v;
    const auto& p = kPresets[(size_t) index]; v["gain"] = p.gain; v["tight"] = p.tight; v["mode"] = (float) p.mode; return v;
}

// Two editable memories. The caller passes the current values when switching so edits are never lost.
struct AB {
    Values slot[2]; int active = 0; bool initialised = false;
    void init(const Values& current) { slot[0] = slot[1] = current; active = 0; initialised = true; }
    // Stores `current` into the active slot and returns the values of the other one (to be applied), which becomes active.
    Values toggle(const Values& current) { if (!initialised) init(current); slot[active] = current; active = 1 - active; return slot[active]; }
    void copyActiveToOther(const Values& current) { slot[active] = current; slot[1 - active] = current; }
};

// User presets ("Save"): name + full snapshot (same keys as baseline(); quality/bypass never stored).
struct User { std::string name; Values values; };
class UserPresets {
public:
    static constexpr size_t kMax = 100;
    // Cleans a name: control chars/tabs/';'/'=' become spaces, trimmed, max 48 chars. Returns "" if unusable.
    static std::string cleanName(std::string n) {
        for (auto& c : n) if ((unsigned char) c < 32 || c == ';' || c == '=' || c == '\t') c = ' ';
        const auto b = n.find_first_not_of(' '); if (b == std::string::npos) return {}; n = n.substr(b, n.find_last_not_of(' ') - b + 1); if (n.size() > 48) n.resize(48);
        while (!n.empty() && n.back() == ' ') n.pop_back(); return n;
    }
    static bool isFactoryName(const std::string& n) { for (auto& f : kPresets) { std::string a = f.name, b = n; auto low = [](std::string x) { for (auto& c : x) c = (char) std::tolower((unsigned char) c); return x; }; if (low(a) == low(b)) return true; } return false; }
    // 0 = ok (added), 1 = ok (replaced), -1 = invalid/ reserved name, -2 = list full
    int add(const std::string& rawName, const Values& v) {
        const auto n = cleanName(rawName); if (n.empty() || isFactoryName(n)) return -1;
        Values keep = baseline(); for (auto& kv : keep) { auto it = v.find(kv.first); if (it != v.end()) kv.second = it->second; }
        for (auto& u : list) if (u.name == n) { u.values = keep; return 1; }
        if (list.size() >= kMax) return -2; list.push_back({ n, keep }); return 0;
    }
    bool remove(size_t i) { if (i >= list.size()) return false; list.erase(list.begin() + (long) i); return true; }
    std::string serialize() const { std::string o; for (auto& u : list) { o += u.name + "\t"; for (auto& kv : u.values) o += kv.first + "=" + std::to_string(kv.second) + ";"; o += "\n"; } return o; }
    // Merges serialized presets; existing names are kept (never overwritten). Unknown keys are ignored, missing keys take the baseline.
    void merge(const std::string& text) {
        std::istringstream in(text); std::string line;
        while (std::getline(in, line)) { const auto t = line.find('\t'); if (t == std::string::npos) continue; const auto n = cleanName(line.substr(0, t)); if (n.empty() || isFactoryName(n)) continue;
            bool dup = false; for (auto& u : list) if (u.name == n) dup = true; if (dup || list.size() >= kMax) continue;
            Values v = baseline(); std::istringstream kv(line.substr(t + 1)); std::string item; while (std::getline(kv, item, ';')) { const auto e = item.find('='); if (e == std::string::npos) continue; auto it = v.find(item.substr(0, e)); if (it != v.end()) it->second = (float) std::atof(item.substr(e + 1).c_str()); }
            list.push_back({ n, v }); }
    }
    std::vector<User> list;
};
} // namespace ald::presets

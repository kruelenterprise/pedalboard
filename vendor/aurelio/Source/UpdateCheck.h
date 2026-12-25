#pragma once
// "Is there a newer version?" — asked once when the plugin window opens, in the background (never blocks audio or the UI).
// Only the product slug is sent; nothing about the user. The store answers with the newest PUBLISHED version only.
#include <juce_core/juce_core.h>
#include <functional>
#include <string>

namespace ald::update {
// true when `latest` is newer than `current` (1.2.10 > 1.2.9; missing parts count as 0; non-numeric text -> false)
inline bool isNewer(const std::string& latest, const std::string& current) {
    auto parse = [](const std::string& s, int out[4]) { for (int i = 0; i < 4; ++i) out[i] = 0; int idx = 0; size_t i = 0;
        if (s.empty()) return false;
        while (i < s.size() && idx < 4) { if (s[i] < '0' || s[i] > '9') return false; long v = 0; while (i < s.size() && s[i] >= '0' && s[i] <= '9') { v = v * 10 + (s[i] - '0'); if (v > 1000000) return false; ++i; } out[idx++] = (int) v; if (i < s.size()) { if (s[i] != '.') return false; ++i; if (i >= s.size()) return false; } }
        return i == s.size(); };
    int a[4], b[4]; if (!parse(latest, a) || !parse(current, b)) return false;
    for (int i = 0; i < 4; ++i) if (a[i] != b[i]) return a[i] > b[i];
    return false;
}

struct Result { bool newer = false; juce::String version, pageUrl; };

// Blocking (call from a background thread). Returns newer=false on any error: no internet is not a problem to show.
inline Result check(const juce::String& slug, const juce::String& currentVersion, const juce::String& baseUrl = "https://edaudio.kruelenterprise.com") {
    Result r;
    auto stream = juce::URL(baseUrl + "/api/app/update?slug=" + slug).createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs(4000).withNumRedirectsToFollow(2));
    if (stream == nullptr) return r;
    auto j = juce::JSON::parse(stream->readEntireStreamAsString().substring(0, 4096));
    if (!j.isObject() || !(bool) j["ok"]) return r;
    const juce::String latest = j["latestVersion"].toString(), page = j["pageUrl"].toString();
    if (latest.isEmpty() || !page.startsWith(baseUrl + "/")) return r;   // only ever open our own store page
    r.newer = isNewer(latest.toStdString(), currentVersion.toStdString()); r.version = latest; r.pageUrl = page; return r;
}
}

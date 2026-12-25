#pragma once
// The 17 official parameters. Keep in sync with spec/parameters.json (single source). IDs must not change once published.
#include <juce_audio_processors/juce_audio_processors.h>

namespace ald {
namespace id {
inline constexpr const char* input = "input", *gain = "gain", *tight = "tight", *boost = "boost", *bias = "bias",
    *bass = "bass", *middle = "middle", *treble = "treble", *presence = "presence", *depth = "depth",
    *master = "master", *sag = "sag", *resonance = "resonance", *output = "output",
    *gateThreshold = "gateThreshold", *gateRelease = "gateRelease", *gateAdaptive = "gateAdaptive",
    // additional states (not part of the 17)
    *mode = "mode", *quality = "quality", *bypass = "bypass", *boostEnable = "boostEnable";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout() {
    using P = juce::AudioParameterFloat; using R = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&](const char* i, const char* n, float lo, float hi, float def, const char* unit) {
        l.add(std::make_unique<P>(juce::ParameterID{ i, 1 }, n, R(lo, hi), def, juce::AudioParameterFloatAttributes().withLabel(unit)));
    };
    f(id::input, "Input", -24.f, 18.f, 0.f, "dB");
    f(id::gain, "Gain", 0.f, 100.f, 78.f, "%");
    f(id::tight, "Tight", 0.f, 100.f, 55.f, "%");
    f(id::boost, "Boost", 0.f, 18.f, 6.f, "dB");
    f(id::bias, "Bias", -50.f, 50.f, 0.f, "%");
    f(id::bass, "Bass", 0.f, 10.f, 5.f, "");
    f(id::middle, "Middle", 0.f, 10.f, 5.f, "");
    f(id::treble, "Treble", 0.f, 10.f, 5.f, "");
    f(id::presence, "Presence", 0.f, 10.f, 5.f, "");
    f(id::depth, "Depth", 0.f, 10.f, 5.f, "");
    f(id::master, "Master", 0.f, 100.f, 50.f, "%");
    f(id::sag, "Sag", 0.f, 100.f, 30.f, "%");
    f(id::resonance, "Resonance", 0.f, 100.f, 50.f, "%");
    f(id::output, "Output", -24.f, 12.f, 0.f, "dB");
    f(id::gateThreshold, "Threshold", -90.f, -20.f, -65.f, "dBFS");
    f(id::gateRelease, "Release", 20.f, 1000.f, 180.f, "ms");
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ id::gateAdaptive, 1 }, "Adaptive", true));
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ id::mode, 1 }, "Mode", juce::StringArray{ "Classic", "High Gain", "Ultra Gain" }, 1));
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ id::quality, 1 }, "Quality", juce::StringArray{ "Live", "HD", "Studio", "Master" }, 1));
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ id::bypass, 1 }, "Bypass", false));
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ id::boostEnable, 1 }, "Boost Enable", false));
    return l;
}
} // namespace ald

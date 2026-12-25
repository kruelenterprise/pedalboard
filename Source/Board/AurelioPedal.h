#pragma once
// AURELIO LOUZADA DISTORTION (Signature Series) dentro da cadeia, COM A SKIN do produto: o pedal embrulha o proprio processador do produto
// (AurelioProcessor, copia em vendor/aurelio) como motor de audio; a interface (AurelioEditor) abre no PEDAL BOARD ligada aos mesmos parametros.
#include "Pedal.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "aurelio/Source/PluginProcessor.h"     // -I vendor

namespace pb {

class AurelioPedal : public Pedal {
public:
    static constexpr int kN = 20;
    static const char* const* ids() { static const char* const a[kN] = { "mode", "input", "gain", "tight", "boostEnable", "boost", "bias", "bass", "middle", "treble", "presence", "depth", "master", "sag", "resonance", "output", "gateThreshold", "gateRelease", "gateAdaptive", "quality" }; return a; }
    AurelioPedal() : proc(std::make_unique<AurelioProcessor>()) {
        define({
            { "mode", "Mode", 0, 2, 1, Kind::Choice, "CLASSIC|HIGH GAIN|ULTRA GAIN" },
            { "input", "Input", -24, 18, 0, Kind::Continuous, "", "dB" },
            { "gain", "Gain", 0, 100, 78, Kind::Continuous, "", "%" },
            { "tight", "Tight", 0, 100, 55, Kind::Continuous, "", "%" },
            { "boostenable", "Boost", 0, 1, 0, Kind::Toggle },
            { "boost", "Boost Level", 0, 18, 6, Kind::Continuous, "", "dB" },
            { "bias", "Bias", -50, 50, 0, Kind::Continuous, "", "%" },
            { "bass", "Bass", 0, 10, 5 }, { "middle", "Middle", 0, 10, 5 }, { "treble", "Treble", 0, 10, 5 },
            { "presence", "Presence", 0, 10, 5 }, { "depth", "Depth", 0, 10, 5 },
            { "master", "Master", 0, 100, 50, Kind::Continuous, "", "%" },
            { "sag", "Sag", 0, 100, 30, Kind::Continuous, "", "%" },
            { "resonance", "Resonance", 0, 100, 50, Kind::Continuous, "", "%" },
            { "output", "Output", -24, 12, 0, Kind::Continuous, "", "dB" },
            { "gate", "Gate Threshold", -90, -20, -65, Kind::Continuous, "", "dB" },
            { "gaterelease", "Gate Release", 20, 1000, 180, Kind::Continuous, "", "ms", true },
            { "gateadaptive", "Gate Adaptive", 0, 1, 1, Kind::Toggle },
            { "quality", "Quality", 0, 3, 1, Kind::Choice, "LIVE|HD|STUDIO|MASTER" },
        });
        proc->setPlayConfigDetails(2, 2, 48000.0, 512);
    }
    const char* name() const override { return "AURELIO LOUZADA DISTORTION"; }
    const char* id() const override { return "aurelio"; }
    AurelioProcessor& processor() noexcept { return *proc; }

    void prepare(double sr, int maxBlock) override { proc->setPlayConfigDetails(2, 2, sr, std::max(16, maxBlock)); proc->prepareToPlay(sr, std::max(16, maxBlock)); latency = proc->getLatencySamples(); push(); applied = version(); }
    int latencySamples() const noexcept override { return latency; }
    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) { push(); applied = version(); }
        float* ch[2] = { l, r }; juce::AudioBuffer<float> buf(ch, 2, n);
        proc->processBlock(buf, midi);                                     // entrada automatica mono + motor + telemetria (tudo do produto)
        latency = proc->getLatencySamples();
    }

private:
    void push() noexcept {   // so atomics: seguro no audio. 
        for (int i = 0; i < kN; ++i) if (auto* a = proc->apvts.getRawParameterValue(ids()[i])) a->store(get(i), std::memory_order_relaxed);
    }
    std::unique_ptr<AurelioProcessor> proc; juce::MidiBuffer midi; uint32_t applied = 0; int latency = 0;
};

} // namespace pb

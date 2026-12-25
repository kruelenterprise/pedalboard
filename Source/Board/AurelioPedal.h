#pragma once
// Adaptador do AURELIO LOUZADA DISTORTION (Signature Series) para a cadeia. O DSP esta copiado em vendor/aurelio/Dsp (origem: Edkruel/edaudio,
// signature-series/aurelio-louzada/Source/Dsp; ver vendor/aurelio/ORIGEM.md). Entrada automatica mono (AutoMono); saida mono nos dois canais.
#include "Pedal.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include "aurelio/Dsp/DistortionEngine.h"     // -I vendor
#include "aurelio/Dsp/AutoMono.h"

namespace pb {

class AurelioPedal : public Pedal {
public:
    AurelioPedal() {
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
    }
    const char* name() const override { return "AURELIO LOUZADA DISTORTION"; }
    const char* id() const override { return "aurelio"; }

    void prepare(double sr, int) override { engine.prepare(sr, 1); autoMono.prepare(sr); latency = engine.latencySamples(); pushParams(); applied = version(); }
    int latencySamples() const noexcept override { return latency; }
    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) { pushParams(); applied = version(); }
        autoMono.process(l, r, n);
        float* ch[1] = { l }; juce::AudioBuffer<float> mono(ch, 1, n);
        engine.process(mono, params);
        std::memcpy(r, l, sizeof(float) * (size_t) n);
        latency = engine.latencySamples();
    }

private:
    void pushParams() {
        auto& p = params;
        p.inputDb = get("input"); p.gain = get("gain"); p.tight = get("tight"); p.boostDb = get("boost"); p.bias = get("bias");
        p.bass = get("bass"); p.middle = get("middle"); p.treble = get("treble"); p.presence = get("presence"); p.depth = get("depth");
        p.master = get("master"); p.sag = get("sag"); p.resonance = get("resonance"); p.outputDb = get("output");
        p.gateThresholdDb = get("gate"); p.gateReleaseMs = get("gaterelease"); p.gateAdaptive = get("gateadaptive") > 0.5f;
        p.bypass = false; p.boostEnable = get("boostenable") > 0.5f;
        p.mode = (ald::dsp::Mode) std::clamp((int) get("mode"), 0, 2); p.quality = (ald::dsp::Quality) std::clamp((int) get("quality"), 0, 3);
    }
    ald::dsp::DistortionEngine engine; ald::dsp::AutoMono autoMono; ald::dsp::EngineParams params; uint32_t applied = 0; int latency = 0;
};

} // namespace pb

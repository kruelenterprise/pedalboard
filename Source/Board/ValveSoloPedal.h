#pragma once
// Adaptador do VALVE SOLO DISTORTION (ED AUDIO Signature Series) para a cadeia. Usa o motor do repositorio signature-series sem alteracoes.
// Os 3 interruptores (DISTORTION / VALVE / SOLO) escolhem o modo; todos desligados = passagem exata do sinal (bypass do proprio pedal).
#include "Pedal.h"
#include "DSP/ValveSoloProcessor.h"

namespace pb {

class ValveSoloPedal : public Pedal {
public:
    ValveSoloPedal() {
        define({
            { "distortion", "Distortion", 0, 1, 0, Kind::Toggle },
            { "valve", "Valve", 0, 1, 0, Kind::Toggle },
            { "solo", "Solo", 0, 1, 0, Kind::Toggle },
            { "gain", "Gain", 0, 100, 50, Kind::Continuous, "", "%" },
            { "sustain", "Sustain", 0, 100, 35, Kind::Continuous, "", "%" },
            { "tone", "Tone", 0, 100, 50, Kind::Continuous, "", "%" },
            { "presence", "Presence", 0, 100, 50, Kind::Continuous, "", "%" },
            { "gate", "Gate", -90, -30, -65, Kind::Continuous, "", "dB" },
            { "tube", "Tube Saturation", 0, 100, 40, Kind::Continuous, "", "%" },
            { "volume", "Volume", -24, 12, 0, Kind::Continuous, "", "dB" },
            { "solovolume", "Solo Volume (boost)", 0, 12, 6, Kind::Continuous, "", "dB" },
        });
    }
    const char* name() const override { return "VALVE SOLO DISTORTION"; }
    const char* id() const override { return "valvesolo"; }
    void prepare(double sr, int maxBlock) override { dsp.prepare(sr, maxBlock, 2, 2); applyParams(); }
    int latencySamples() const noexcept override { return dsp.getLatencySamples(); }
    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) applyParams();
        float* ch[2] = { l, r };
        dsp.process(ch, 2, n);
        level.store(dsp.getSaturationLevel(), std::memory_order_relaxed);
    }
    std::atomic<float> level{0.f};   // saturacao 0..1 (valvula), lida pelo painel

private:
    void applyParams() noexcept {
        applied = version(); ed::Params p;
        p.distortionEnabled = get("distortion") >= 0.5f; p.valveEnabled = get("valve") >= 0.5f; p.soloEnabled = get("solo") >= 0.5f;
        p.gain = get("gain") / 100.f; p.sustain = get("sustain") / 100.f; p.tone = get("tone") / 100.f; p.presence = get("presence") / 100.f;
        p.gateThresholdDb = get("gate"); p.tubeSaturation = get("tube") / 100.f; p.volumeDb = get("volume"); p.soloBoostDb = get("solovolume");
        dsp.setParams(p);
    }
    ed::ValveSoloProcessor dsp; uint32_t applied = 0;
};

} // namespace pb

#pragma once
// Adaptador do VALVE SOLO DISTORTION (Signature Series, repo signature-series) para a cadeia. Usa o nucleo ed::ValveSoloProcessor sem alteracoes.
// Entrada: soma l+r (guitarra mono). Saida: mono copiado nos dois canais (como o amp). Os tres footswitches do produto viram botoes (Toggle).
#include "Pedal.h"
#include "Source/DSP/ValveSoloProcessor.h"     // -I external/signature-series/valve-solo-distortion

namespace pb {

class ValveSoloPedal : public Pedal {
public:
    ValveSoloPedal() {
        define({
            { "distortion", "Distortion Switch", 0, 1, 1, Kind::Toggle },
            { "valve", "Valve Switch", 0, 1, 0, Kind::Toggle },
            { "solo", "Solo Switch", 0, 1, 0, Kind::Toggle },
            { "gain", "Gain", 0, 100, 50, Kind::Continuous, "", "%" },
            { "sustain", "Sustain", 0, 100, 35, Kind::Continuous, "", "%" },
            { "tone", "Tone", 0, 100, 50, Kind::Continuous, "", "%" },
            { "presence", "Presence", 0, 100, 50, Kind::Continuous, "", "%" },
            { "tube", "Tube Saturation", 0, 100, 40, Kind::Continuous, "", "%" },
            { "drive", "Drive", 0, 100, 0, Kind::Continuous, "", "%" },
            { "gate", "Gate", -90, -30, -70, Kind::Continuous, "", "dB" },
            { "volume", "Volume", -24, 12, 0, Kind::Continuous, "", "dB" },
            { "solovol", "Solo Volume", 0, 18, 6, Kind::Continuous, "", "dB" },
        });
    }
    const char* name() const override { return "VALVE SOLO DISTORTION"; }
    const char* id() const override { return "vsd"; }

    void prepare(double sr, int maxBlock) override { core.prepare(sr, std::max(16, maxBlock), 1); latency = core.getLatencySamples(); pushParams(); applied = version(); }
    int latencySamples() const noexcept override { return latency; }
    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) { pushParams(); applied = version(); }
        for (int i = 0; i < n; ++i) l[i] = 0.5f * (l[i] + r[i]);
        float* ch[1] = { l }; core.process(ch, 1, n);
        std::memcpy(r, l, sizeof(float) * (size_t) n);
    }

private:
    void pushParams() {
        ed::Params p;
        p.gain = get("gain") * 0.01f; p.sustain = get("sustain") * 0.01f; p.tone = get("tone") * 0.01f; p.presence = get("presence") * 0.01f;
        p.tubeSaturation = get("tube") * 0.01f; p.drive = get("drive") * 0.01f; p.gateThresholdDb = get("gate");
        p.volumeDb = get("volume"); p.soloBoostDb = get("solovol");
        p.distortionEnabled = get("distortion") > 0.5f; p.valveEnabled = get("valve") > 0.5f; p.soloEnabled = get("solo") > 0.5f;
        core.setParams(p);
    }
    ed::ValveSoloProcessor core; uint32_t applied = 0; int latency = 0;
};

} // namespace pb

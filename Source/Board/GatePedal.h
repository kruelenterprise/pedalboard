#pragma once
// Adaptador do PRECISION GATE (noise gate / supressor) para a cadeia. Usa o motor do repositorio noisegate sem alteracoes.
// Entrada: soma l+r (guitarra mono), a mesma decisao do gate vale para os dois canais. EXT KEY-IN nao existe na cadeia (nao ha segundo canal).
#include "Pedal.h"
#include "Gate/GateEngine.h"

namespace pb {

class GatePedal : public Pedal {
public:
    GatePedal() {
        define({
            { "trim", "Input Trim", -24, 24, 0, Kind::Continuous, "", "dB" },
            { "threshold", "Threshold (open)", -80, 0, -46, Kind::Continuous, "", "dB" },
            { "hysteresis", "Hysteresis (close)", 0, 24, 6, Kind::Continuous, "", "dB" },
            { "range", "Range (floor, depth)", 0, 80, 70, Kind::Continuous, "", "dB" },
            { "attack", "Attack", 0.01f, 50, 1, Kind::Continuous, "", "ms", true },
            { "hold", "Hold", 0, 500, 50, Kind::Continuous, "", "ms" },
            { "release", "Release", 1, 2000, 120, Kind::Continuous, "", "ms", true },
            { "schpf", "SC HPF", 20, 1000, 80, Kind::Continuous, "", "Hz", true },
            { "sclpf", "SC LPF", 1000, 20000, 10000, Kind::Continuous, "", "Hz", true },
            { "warmth", "Tube Warmth", 0, 100, 0, Kind::Continuous, "", "%" },
            { "blend", "Blend (dry/wet)", 0, 100, 100, Kind::Continuous, "", "%" },
            { "output", "Output Trim", -12, 12, 0, Kind::Continuous, "", "dB" },
            { "mode", "Mode", 0, 2, 0, Kind::Choice, "GUITAR TIGHT|SMOOTH EXPANDER|MULTIBAND" },
            { "buffer", "Buffer", 0, 1, 0, Kind::Choice, "TRANSPARENT|TUBE DRIVER" },
            { "look", "Lookahead (4 ms)", 0, 1, 0, Kind::Toggle },
            { "aud", "SC Audition", 0, 1, 0, Kind::Toggle },
            { "autorel", "Auto-Release", 0, 1, 0, Kind::Toggle },
        });
    }
    const char* name() const override { return "PRECISION GATE"; }
    const char* id() const override { return "gate"; }
    void prepare(double sr, int) override { engine.prepare(sr); applyParams(); }
    int latencySamples() const noexcept override { return engine.latencySamples(); }
    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) applyParams();
        for (int i = 0; i < n; ++i) { const float m = 0.5f * (l[i] + r[i]); float a = m, b = m; engine.processFrame(a, b); l[i] = a; r[i] = b; if ((i & 63) == 0) { mIn.store(engine.inputPeak()); mGr.store(engine.grDb()); } }
    }
    std::atomic<float> mIn{0.f}, mGr{0.f};   // medidores lidos pelo painel

private:
    void applyParams() noexcept {
        applied = version(); auto v = [&](const char* k) { return get(k); }; ng::GateParams p;
        p.inputTrimDb = v("trim"); p.thresholdDb = v("threshold"); p.hysteresisDb = v("hysteresis"); p.rangeDb = -v("range"); p.attackMs = v("attack"); p.holdMs = v("hold"); p.releaseMs = v("release");
        p.scHpHz = v("schpf"); p.scLpHz = v("sclpf"); p.warmth01 = v("warmth") / 100.f; p.blend01 = v("blend") / 100.f; p.outputDb = v("output");
        p.mode = (ng::GateMode) (int) v("mode"); p.buffer = (ng::BufferMode) (int) v("buffer"); p.lookaheadMs = v("look") >= 0.5f ? 4.f : 0.f; p.scAudition = v("aud") >= 0.5f; p.autoRelease = v("autorel") >= 0.5f; p.active = true;
        engine.setParams(p);
    }
    ng::GateEngine engine; uint32_t applied = 0;
};

} // namespace pb

#pragma once
// Adaptador do SUSTAIN (compressor + sustain infinito) para a cadeia. Usa o motor do repositorio sustain sem alteracoes.
// Entrada: soma l+r (guitarra mono). Saida estereo: Serial (compressor + sustentado, com Chorus estereo).
#include "Pedal.h"
#include "../../external/sustain/Source/Sustain/Rack.h"

namespace pb {

class SustainPedal : public Pedal {
public:
    SustainPedal() {
        define({
            { "trim", "Input Trim", -24, 24, 0, Kind::Continuous, "", "dB" },
            { "gate", "Noise Gate (-80 = off)", -80, -20, -62, Kind::Continuous, "", "dB" },
            { "comp", "Comp Active", 0, 1, 1, Kind::Toggle },
            { "topology", "Topology", 0, 2, 0, Kind::Choice, "FET|OPTO|TUBE" },
            { "sustain", "Sustain", 0, 100, 50, Kind::Continuous, "", "%" },
            { "attack", "Attack", 0.5f, 50, 10, Kind::Continuous, "", "ms", true },
            { "release", "Release", 50, 2000, 300, Kind::Continuous, "", "ms", true },
            { "ratio", "Ratio", 0, 2, 1, Kind::Choice, "4:1|8:1|20:1" },
            { "knee", "Knee", 0, 1, 0, Kind::Choice, "SOFT|HARD" },
            { "autogain", "Auto-Gain", 0, 1, 1, Kind::Toggle },
            { "blend", "Blend (dry/wet)", 0, 100, 100, Kind::Continuous, "", "%" },
            { "output", "Output", -24, 24, 0, Kind::Continuous, "", "dB" },
            { "schpf", "SC HPF", 60, 200, 100, Kind::Continuous, "", "Hz" },
            { "warmth", "Tube Saturation / Warmth", 0, 100, 0, Kind::Continuous, "", "%" },
            { "mode", "Sustain (modo)", 0, 3, 2, Kind::Choice, "PIANO|SOSTENUTO|INFINITE|OFF" },
            { "hold", "Sustain / HOLD", 0, 1, 0, Kind::Toggle },
            { "harmonics", "Harmonics (microfonia)", 0, 1, 0, Kind::Toggle },
            { "routing", "Routing", 0, 2, 0, Kind::Choice, "SERIAL|PARALLEL|MULTI-OUT" },
            { "level", "Sustain Level", 0, 100, 100, Kind::Continuous, "", "%" },
            { "rise", "Rise (fade-in)", 10, 5000, 300, Kind::Continuous, "", "ms", true },
            { "tail", "Tail (fade-out)", 50, 10000, 10000, Kind::Continuous, "", "ms", true },
            { "layers", "Layers", 1, 8, 4, Kind::Continuous },
            { "tone", "Tone (LPF)", 1000, 20000, 20000, Kind::Continuous, "", "Hz", true },
            { "damper", "Damper Release", 10, 2000, 320, Kind::Continuous, "", "ms", true },
            { "drift", "Organic Drift", 0, 100, 0, Kind::Continuous, "", "%" },
            { "shimmer", "Shimmer (+1 oct)", 0, 100, 0, Kind::Continuous, "", "%" },
            { "chorus", "Chorus", 0, 100, 0, Kind::Continuous, "", "%" },
            { "i_resp", "INFINITE Response", 40, 400, 120, Kind::Continuous, "", "ms", true },
            { "i_margin", "INFINITE Noise Margin", 3, 15, 8, Kind::Continuous, "", "dB" },
            { "i_fade", "INFINITE Fade", 1.5f, 8, 3, Kind::Continuous },
            { "i_bright", "INFINITE Bright", -6, 12, 0, Kind::Continuous, "", "dB" },
            { "i_bloom", "INFINITE Bloom (harmonics)", 0, 100, 60, Kind::Continuous, "", "%" },
            { "i_bloomtime", "INFINITE Bloom Time", 1, 8, 2, Kind::Continuous, "", "s" },
        });
    }
    const char* name() const override { return "SUSTAIN"; }
    const char* id() const override { return "sustain"; }

    void prepare(double sr, int) override { rack.prepare(sr); applied = 0; applyParams(); }
    // medidores para o painel (atualizados a cada bloco; leitura pela interface)
    std::atomic<float> mIn{0.f}, mGr{0.f}, mWet{0.f}; std::atomic<int> mPedal{0}; std::atomic<bool> mEngaged{false};
    void midiCC(int cc, int value) noexcept override { if (cc == 64) cc64.store(std::clamp(value, 0, 127)); }

    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) applyParams();
        rack.setPedalCC(cc64.load());
        rack.setHold(get("hold") >= 0.5f);
        const bool multi = false;   // MULTI-OUT nao existe na cadeia estereo do PEDAL BOARD (so no SUSTAIN avulso com 4+ saidas)
        struct Pub { SustainPedal* t; ~Pub() { t->mIn.store(t->rack.inputPeak()); t->mGr.store(t->rack.gainReductionDb()); t->mWet.store(t->rack.wetLevel()); t->mPedal.store(t->rack.pedalValue()); t->mEngaged.store(t->rack.sustainActive()); } } pub{ this };                    // Multi-Out: esquerda = compressor, direita = sustentado
        for (int i = 0; i < n; ++i) {
            const float x = 0.5f * (l[i] + r[i]);
            const sustain::RackOut o = rack.process(x);
            if (multi) { l[i] = o.dry; r[i] = 0.5f * (o.wet + o.wetR); } else { l[i] = o.dry; r[i] = o.dryR; }
        }
    }

private:
    void applyParams() noexcept {
        applied = version();
        auto v = [&](const char* k) { return get(k); };
        sustain::RackParams p;
        p.input.trimDb = v("trim"); p.input.gateDb = v("gate") <= -79.5f ? -90.f : v("gate");
        p.comp.sustainDb = 36.f * v("sustain") / 100.f; p.comp.attackMs = v("attack"); p.comp.releaseMs = v("release");
        p.comp.mix = v("blend") / 100.f; p.comp.outputDb = v("output"); p.comp.sidechainHpHz = v("schpf");
        const int ratio = (int) v("ratio"); p.comp.ratio = ratio == 0 ? 4 : (ratio == 1 ? 8 : 20);
        const int top = (int) v("topology"); p.comp.topology = top == 0 ? sustain::Topology::FET : (top == 1 ? sustain::Topology::Optical : sustain::Topology::Tube);
        p.comp.knee = (int) v("knee") == 0 ? sustain::Knee::Soft : sustain::Knee::Hard; p.comp.autoMakeup = v("autogain") >= 0.5f;
        p.compActive = v("comp") >= 0.5f; p.warmth01 = v("warmth") / 100.f;
        p.harmonics = get("harmonics") >= 0.5f; p.responseMs = v("i_resp"); p.marginDb = v("i_margin"); p.fadeKnee = v("i_fade"); p.brightDb = v("i_bright"); p.bloomAmt = v("i_bloom") / 100.f; p.bloomSec = v("i_bloomtime");
        const int md = (int) v("mode"); p.sus.mode = md == 0 ? sustain::SustainMode::Piano : (md == 1 ? sustain::SustainMode::Sostenuto : (md == 2 ? sustain::SustainMode::Infinite : sustain::SustainMode::Off));
        p.sus.levelDb = 20.f * std::log10(std::max(v("level") / 100.f, 0.001f)); p.sus.riseMs = v("rise"); p.sus.tailMs = v("tail");
        p.sus.drift01 = v("drift") / 100.f; p.sus.shimmer01 = v("shimmer") / 100.f; p.sus.chorus01 = v("chorus") / 100.f;
        p.sus.damperMs = v("damper"); p.sus.layers = (int) std::lround(v("layers")); p.sus.lowPassHz = v("tone");
        const int rt = (int) v("routing"); p.routing = rt == 1 ? sustain::Routing::Parallel : sustain::Routing::Serial;   // nunca MultiOut aqui
        rack.setParams(p);
    }
    sustain::Rack rack;
    std::atomic<int> cc64{0};
    uint32_t applied = 0;
};

} // namespace pb

#pragma once
// Adaptador do VALORIA (multi-distorcao valvulada) para a cadeia. Usa o PedalEngine do repositorio valoria sem alteracoes.
// Entrada: soma l+r (guitarra mono). Saida: mono copiado nos dois canais (como no app do VALORIA).
#include "Pedal.h"
#include "AudioEngine/PedalEngine.h"     // -I external/valoria/Source

namespace pb {

class ValoriaPedal : public Pedal {
public:
    ValoriaPedal() {
        define({
            { "mode", "Channel", 0, 4, 0, Kind::Choice, "I CRUNCH|II DRIVE|III DISTORTION|IV HIGH GAIN|V FURY" },
            { "input", "Entrada", -12, 12, 0, Kind::Continuous, "", "dB" },
            { "output", "Saida", -12, 12, 0, Kind::Continuous, "", "dB" },
            { "gate", "Gate (-90 = off)", -90, -30, -60, Kind::Continuous, "", "dB" },
            { "preamp", "Pre-Amp", 0, 10, 5 },
            { "saturation", "Saturacao", 0, 10, 5 },
            { "gain", "Gain", 0, 10, 3 },
            { "bass", "Bass", 0, 10, 5 },
            { "mid", "Mid", 0, 10, 5 },
            { "treble", "Treble", 0, 10, 5 },
            { "presence", "Presence", 0, 10, 5 },
            { "resonance", "Resonance", 0, 10, 5 },
            { "master", "Master", 0, 10, 3 },
            { "boost", "Boost", 0, 1, 0, Kind::Toggle },
            { "valve", "Valve", 0, 1, 0, Kind::Toggle },
        });
    }
    const char* name() const override { return "VALORIA"; }
    const char* id() const override { return "valoria"; }

    void prepare(double sr, int maxBlock) override {
        engine.bypass = false; engine.inputChannel = 0;
        pushParams(); engine.prepare(sr); mono.assign((size_t) std::max(16, maxBlock), 0.f); applied = version();
    }
    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) { pushParams(); applied = version(); }
        for (int i = 0; i < n; ++i) l[i] = 0.5f * (l[i] + r[i]);
        float* ch[2] = { l, r };
        juce::AudioBuffer<float> buf(ch, 2, n);                         // envolve l/r sem copiar
        engine.process(buf, 0, n);                                      // le o canal 0 e escreve o mesmo sinal nos dois
    }

private:
    static float dbToLin(float db) noexcept { return std::pow(10.f, db / 20.f); }
    void pushParams() noexcept {
        auto v = [&](const char* k) { return get(k); };
        engine.bypass = false; engine.inputChannel = 0;
        engine.mode = (int) v("mode");
        engine.inputTrim = dbToLin(v("input")); engine.outputGain = dbToLin(v("output"));
        engine.gateDb = v("gate");
        engine.preamp = v("preamp") / 10.f; engine.saturation = v("saturation") / 10.f; engine.gain = v("gain") / 10.f;
        engine.bass = v("bass") / 10.f; engine.mid = v("mid") / 10.f; engine.treble = v("treble") / 10.f;
        engine.presence = v("presence") / 10.f; engine.resonance = v("resonance") / 10.f; engine.master = v("master") / 10.f;
        engine.boost = v("boost") >= 0.5f; engine.valve = v("valve") >= 0.5f;
    }
    valoria::PedalEngine engine;
    std::vector<float> mono;
    uint32_t applied = 0;
};

} // namespace pb

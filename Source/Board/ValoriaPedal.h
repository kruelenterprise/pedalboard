#pragma once
// Adaptador do VALORIA (multi-distorcao valvulada) para a cadeia. Usa o PedalEngine do repositorio valoria sem alteracoes.
// Entrada: soma l+r (guitarra mono). Saida: mono copiado nos dois canais (como no app do VALORIA).
#include "Pedal.h"
#include "AudioEngine/PedalEngine.h"     // -I external/valoria/Source
#include "Valve/Oversampler.h"           // -I external/guitarpreamp/Source: FIR half-band de baixa latencia (o mesmo do VALVE ARCHITECT)

namespace pb {

class ValoriaPedal : public Pedal {
public:
    ValoriaPedal() {
        define({
            { "mode", "Channel", 0, 4, 0, Kind::Choice, "I CRUNCH|II DRIVE|III DISTORTION|IV HIGH GAIN|V FURY" },
            { "input", "Entrada", -12, 12, 0, Kind::Continuous, "", "dB" },
            { "output", "Saida", -12, 12, 0, Kind::Continuous, "", "dB" },
            { "gate", "Gate (-90 = off)", -90, -30, -90, Kind::Continuous, "", "dB" },
            { "preamp", "Pre-Amp", 0, 10, 5.5f },
            { "saturation", "Saturacao", 0, 10, 5.5f },
            { "gain", "Gain", 0, 10, 4.5f },
            { "bass", "Bass", 0, 10, 5 },
            { "mid", "Mid", 0, 10, 6.2f },
            { "treble", "Treble", 0, 10, 6.6f },
            { "presence", "Presence", 0, 10, 7.4f },
            { "resonance", "Resonance", 0, 10, 4.5f },
            { "master", "Master", 0, 10, 3 },
            { "boost", "Boost", 0, 1, 0, Kind::Toggle },
            { "valve", "Valve", 0, 1, 0, Kind::Toggle },
            // QUALITY: ZERO LATENCY = como sempre foi (0 amostras, sem oversampling). LIVE 2x e PERFORMANCE 4x rodam o motor em taxa maior
            // (menos aliasing/"sujeira" digital na distorcao pesada) ao custo de latencia pequena e MEDIDA (ver test_valoria_quality).
            { "quality", "Quality", 0, 2, 1, Kind::Choice, "ZERO LATENCY|LIVE 2x|PERFORMANCE 4x" },
        });
    }
    const char* name() const override { return "VALORIA"; }
    const char* id() const override { return "valoria"; }

    void prepare(double sr, int maxBlock) override {
        engine.bypass = false; engine.inputChannel = 0; baseSr = sr;
        ov2.configure(2, valve::Quality::UltraLive); ov4.configure(4, valve::Quality::Performance);   // alocam aqui, nunca no audio
        activeQ = std::clamp((int) get("quality"), 0, 2); pushParams(); engine.prepare(sr * (activeQ == 0 ? 1 : (activeQ == 1 ? 2 : 4))); mono.assign((size_t) std::max(16, maxBlock), 0.f); applied = version();
    }
    int latencySamples() const noexcept override { const int q = std::clamp((int) get("quality"), 0, 2); return q == 0 ? 0 : (q == 1 ? 6 : 16); }   // MEDIDO por correlacao cruzada com o modo ZERO LATENCY (48 kHz)
    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) { pushParams(); applied = version(); const int q = std::clamp((int) get("quality"), 0, 2); if (q != activeQ) { activeQ = q; engine.prepare(baseSr * (q == 0 ? 1 : (q == 1 ? 2 : 4))); ov2.reset(); ov4.reset(); } }
        for (int i = 0; i < n; ++i) l[i] = 0.5f * (l[i] + r[i]);
        if (activeQ != 0) {                                                  // oversampling: o motor roda a 2x/4x a taxa base, amostra a amostra
            float s = 0.f; float* c1[1] = { &s }; juce::AudioBuffer<float> one(c1, 1, 1); auto& ov = activeQ == 1 ? ov2 : ov4;
            for (int i = 0; i < n; ++i) { l[i] = ov.process(l[i], [&](float v) { s = v; engine.process(one, 0, 1); return s; }); l[i] = std::clamp(l[i], -1.f, 1.f); r[i] = l[i]; }   // o filtro de reconstrucao pode ultrapassar 1,0 por uma fracao: limita
            return; }
        float* ch[2] = { l, r };
        juce::AudioBuffer<float> buf(ch, 2, n);                         // envolve l/r sem copiar
        engine.process(buf, 0, n);                                      // le o canal 0 e escreve o mesmo sinal nos dois
    }

    // --- painel proprio do VALORIA (interface com a pele): o painel guarda os valores no motor dele; estas funcoes fazem a ponte.
    valoria::PedalEngine& engineRef() { return engine; }
    void refreshEngine() { pushParams(); }                                    // pedal -> motor (antes de abrir o painel)
    void adoptFromEngine(const valoria::PedalEngine& src) {                    // painel -> parametros do pedal (salvar/snapshots/editor generico)
        auto upd = [this](const char* id, float v) { const int i = indexOf(id); if (i >= 0 && std::fabs(get(i) - v) > 1e-4f) set(i, v); };
        auto db = [](float lin) { return 20.f * std::log10(std::max(lin, 1e-4f)); };
        upd("mode", (float) src.mode.load()); upd("input", db(src.inputTrim.load())); upd("output", db(src.outputGain.load())); upd("gate", src.gateDb.load());
        upd("preamp", src.preamp.load() * 10.f); upd("saturation", src.saturation.load() * 10.f); upd("gain", src.gain.load() * 10.f);
        upd("bass", src.bass.load() * 10.f); upd("mid", src.mid.load() * 10.f); upd("treble", src.treble.load() * 10.f);
        upd("presence", src.presence.load() * 10.f); upd("resonance", src.resonance.load() * 10.f); upd("master", src.master.load() * 10.f);
        upd("boost", src.boost.load() ? 1.f : 0.f); upd("valve", src.valve.load() ? 1.f : 0.f);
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
    valoria::PedalEngine engine; valve::Oversampler ov2, ov4; double baseSr = 48000.0; int activeQ = 0;
    std::vector<float> mono;
    uint32_t applied = 0;
};

} // namespace pb

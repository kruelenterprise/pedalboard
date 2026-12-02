#pragma once
// PEDAL BOARD - SMART GATE: gate que separa NOTA de RUIDO, nao so "forte" de "fraco".
// Dois detectores (a decisao e causal; o audio que passa nao ganha atraso nenhum):
//   NIVEL     - envelope de pico da entrada >= LIMIAR abre (como um gate comum; histerese de 40 %, HOLD e RELEASE ajustaveis).
//   TONALIDADE- autocorrelacao normalizada (68..1200 Hz, janela de ~43 ms) da entrada, SEM hum (notches de 50/60 Hz e harmonicos,
//               so no caminho de analise). Uma nota tem periodo e o chiado nao: segura o gate aberto quando a nota ja caiu abaixo do
//               limiar/chiado. Medido (test_gate, chiado + hum com filtro): confianca media 0,10 (max 0,16); nota a 0 dB sobre o ruido 0,68; a -6 dB 0,44 (min 0,33); a -9 dB 0,31 (min 0,23). Hum SEM filtro: 0,45-0,54 (engana).
//   TONE HOLD (0..1) regula a exigencia: confianca minima = 0,60 - 0,35 * toneHold (0 = so nivel).
// LEARN: com a guitarra muda, mede 1,5 s do ruido (pico) e ajusta o limiar sozinho (+3 dB). Falha se houver sinal forte.
// Sem alocacao, locks nem I/O no process(). Limites: hum nao filtrado engana o detector de tom; ruido real pode diferir do sintetico.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace pb {

class SmartGate {
public:
    std::atomic<float> thresholdDb{-90.f};            // -90 = gate desligado
    std::atomic<float> toneHold{0.f};                 // 0..1
    std::atomic<int> hum{0};                          // 0 OFF, 1 = 50 Hz, 2 = 60 Hz
    std::atomic<float> holdMs{100.f}, releaseMs{150.f}, rangeDb{80.f};
    std::atomic<bool> learnReq{false};
    // estado para a interface
    std::atomic<bool> isOpen{true};
    std::atomic<float> confidence{0.f}, envDb{-120.f}, learnedDb{-90.f};
    std::atomic<int> learnState{0};                   // 0 parado, 1 medindo, 2 concluido, 3 falhou (tocou durante a medicao)

    void prepare(double sampleRate) noexcept {
        sr = sampleRate; dec = std::max(1, (int) std::lround(sr / 24000.0)); fsD = sr / dec;
        envRel = std::exp(-1.0 / (sr * 0.015)); attack = std::exp(-1.0 / (sr * 0.0002));
        lpf[0].lowpass(sr, 0.35 * fsD, 0.7071); lpf[1].lowpass(sr, 0.35 * fsD, 0.7071); humApplied = -1;
        lagMin = std::max(2, (int) (fsD / 1200.0)); lagMax = std::min(kW / 2, (int) (fsD / 68.0));
        reset();
    }
    void reset() noexcept { env = 0.f; gain = 1.f; opened = true; hold = 0; ring.fill(0.f); wr = 0; sinceHop = 0; decCount = 0; conf = 0.f; for (auto& b : notch) b.clear(); for (auto& b : lpf) b.clear(); learnLeft = 0; learnState.store(0); }

    // x = entrada mono; devolve o ganho (0..1) a aplicar na saida.
    float process(float x) noexcept {
        if (!std::isfinite(x)) x = 0.f;
        const float ax = std::fabs(x); env = std::max(ax, env * (float) envRel);
        if (learnReq.exchange(false)) { learnLeft = (int) (1.5 * sr); learnPeak = 0.f; learnState.store(1); }
        if (learnLeft > 0) {                              // medindo o ruido: gate aberto
            learnPeak = std::max(learnPeak, ax);
            if (--learnLeft == 0) { if (learnPeak > 0.063f) learnState.store(3); else { learnedDb.store(std::clamp(20.f * std::log10(std::max(learnPeak, 1e-5f)) + 3.f, -90.f, -20.f)); learnState.store(2); } }
            gain = 1.f; opened = true; hold = (int) (sr * 0.1); feed(x); return 1.f;
        }
        feed(x);
        const float thDb = thresholdDb.load(std::memory_order_relaxed);
        if (thDb <= -90.f) { gain = 1.f; opened = true; publish(); return 1.f; }              // desligado
        const float thr = std::pow(10.f, thDb / 20.f), tone = toneHold.load(std::memory_order_relaxed);
        const bool levelOpen = env >= thr;
        const bool toneOpen = tone > 0.f && conf >= 0.60f - 0.35f * tone && env >= 0.1f * thr && env > 1e-4f;
        if (levelOpen || toneOpen) { opened = true; hold = (int) (holdMs.load(std::memory_order_relaxed) * 0.001 * sr); }
        else if (env < thr * 0.4f) { if (hold > 0) --hold; else opened = false; }
        const float floorGain = std::pow(10.f, -std::clamp(rangeDb.load(std::memory_order_relaxed), 0.f, 80.f) / 20.f);
        const float target = opened ? 1.f : floorGain;
        const float rel = std::exp(-1.f / (float) (sr * 0.001 * std::max(5.f, releaseMs.load(std::memory_order_relaxed))));
        gain = target + (gain - target) * (opened ? (float) attack : rel);
        publish(); return gain;
    }

private:
    struct Bq { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void clear() noexcept { z1 = z2 = 0; }
        void notch(double sr, double f, double q) noexcept { const double w = 2 * M_PI * f / sr, al = std::sin(w) / (2 * q), c = std::cos(w), a0 = 1 + al; b0 = 1 / a0; b1 = -2 * c / a0; b2 = 1 / a0; a1 = -2 * c / a0; a2 = (1 - al) / a0; }
        void lowpass(double sr, double f, double q) noexcept { const double w = 2 * M_PI * f / sr, al = std::sin(w) / (2 * q), c = std::cos(w), a0 = 1 + al; b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0; }
        float p(float x) noexcept { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return (float) y; } };
    static constexpr int kW = 1024, kHop = 256;

    void publish() noexcept { isOpen.store(opened, std::memory_order_relaxed); confidence.store(conf, std::memory_order_relaxed); envDb.store(20.f * std::log10(std::max(env, 1e-6f)), std::memory_order_relaxed); }
    void feed(float x) noexcept {                                                             // caminho de analise (nao altera o audio)
        const int h = hum.load(std::memory_order_relaxed);
        if (h != humApplied) { humApplied = h; if (h > 0) for (int k = 0; k < 5; ++k) notch[(size_t) k].notch(sr, (h == 1 ? 50.0 : 60.0) * (k + 1), 12.0); for (auto& b : notch) b.clear(); }
        float d = x; if (h > 0) for (auto& b : notch) d = b.p(d);
        d = lpf[1].p(lpf[0].p(d));
        if (++decCount < dec) return; decCount = 0;
        ring[(size_t) (wr & (kW - 1))] = d; ++wr;
        if (++sinceHop >= kHop) { sinceHop = 0; analyse(); }
    }
    void analyse() noexcept {
        float w[kW]; double mean = 0; for (int i = 0; i < kW; ++i) { w[i] = ring[(size_t) ((wr - kW + i) & (kW - 1))]; mean += w[i]; } mean /= kW; double e0 = 0; for (int i = 0; i < kW; ++i) { w[i] -= (float) mean; e0 += (double) w[i] * w[i]; }
        if (e0 < 1e-12) { conf = 0.f; return; }
        double best = 0; for (int lag = lagMin; lag <= lagMax; ++lag) { double c = 0, e1 = 0; for (int i = 0; i + lag < kW; ++i) { c += (double) w[i] * w[i + lag]; e1 += (double) w[i + lag] * w[i + lag]; } best = std::max(best, c / std::sqrt(e0 * e1 + 1e-20)); }
        conf = (float) std::clamp(best, 0.0, 1.0);
    }
    double sr = 48000.0, fsD = 24000.0, envRel = 0.99, attack = 0.9; int dec = 2, lagMin = 20, lagMax = 352, humApplied = -1;
    float env = 0.f, gain = 1.f, conf = 0.f, learnPeak = 0.f; bool opened = true; int hold = 0, learnLeft = 0, wr = 0, sinceHop = 0, decCount = 0;
    std::array<float, kW> ring{}; std::array<Bq, 5> notch; std::array<Bq, 2> lpf;
};

} // namespace pb

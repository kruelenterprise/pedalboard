#pragma once
// PEDAL BOARD - protecao contra microfonia (realimentacao acustica). Roda no callback de audio: sem alocacao, sem lock, sem I/O.
// Criterio: em janelas de 50 ms, a ENTRADA (ja sem DC) fica forte (RMS > -12 dBFS), com fator de crista de senoide (< 1,8)
// e nivel quase constante (+-1,3 dB) durante ~2 s. Guitarra/baixo tocando decai ou tem crista alta; uma nota de microfonia nao decai.
// Ao disparar, a saida e silenciada com rampa de 20 ms e continua silenciada ate o usuario rearmar (se religasse sozinha, a
// microfonia voltaria em rajadas). O disparo e MEDIDO nos testes com seno sustentado, ruido, nota com decaimento e acorde.
#include <algorithm>
#include <atomic>
#include <cmath>

namespace pb {

class FeedbackGuard {
public:
    std::atomic<bool> enabled{true};
    std::atomic<bool> tripped{false};
    std::atomic<float> thresholdDb{-12.f};                 // RMS da janela acima disso conta como "forte"

    void prepare(double sr) noexcept { win = std::max(64, (int) (sr * 0.05)); need = 40; reset(); gStep = 1.f / (float) std::max(1.0, sr * 0.02); }
    void reset() noexcept { tripped.store(false); n = 0; sum = sum2 = 0.0; peak = 0.f; hot = 0; lo = 1e9f; hi = 0.f; }
    float mute() const noexcept { return gain; }           // ganho atual da saida (1 = livre, 0 = silenciado)

    // Analisa a entrada de um bloco (mono: usa o canal esquerdo).
    void analyse(const float* x, int count) noexcept {
        if (!enabled.load(std::memory_order_relaxed) || tripped.load(std::memory_order_relaxed)) return;
        for (int i = 0; i < count; ++i) {
            const float v = x[i]; sum += v; sum2 += (double) v * v; peak = std::max(peak, std::fabs(v));
            if (++n >= win) closeWindow();
        }
    }
    // Aplica o silenciamento (com rampa) ao bloco de saida.
    void apply(float* l, float* r, int count) noexcept {
        const float target = tripped.load(std::memory_order_relaxed) ? 0.f : 1.f;
        if (gain == target) { if (target == 0.f) for (int i = 0; i < count; ++i) l[i] = r[i] = 0.f; return; }
        for (int i = 0; i < count; ++i) {
            if (gain < target) gain = std::min(target, gain + gStep); else gain = std::max(target, gain - gStep);
            l[i] *= gain; r[i] *= gain; }
    }
private:
    void closeWindow() noexcept {
        const double mean = sum / n, var = std::max(0.0, sum2 / n - mean * mean); const float rms = (float) std::sqrt(var);
        const float pk = std::max(0.f, peak - (float) std::fabs(mean)); const float crest = rms > 1e-9f ? pk / rms : 99.f;
        const float thr = std::pow(10.f, thresholdDb.load(std::memory_order_relaxed) / 20.f);
        if (rms > thr && crest < 1.8f) {
            lo = std::min(lo, rms); hi = std::max(hi, rms);
            if (hi / lo > 1.35f) { hot = 1; lo = hi = rms; } else ++hot;                        // nivel mudou muito: recomeca a contagem
            if (hot >= need) tripped.store(true);
        } else { hot = 0; lo = 1e9f; hi = 0.f; }
        n = 0; sum = sum2 = 0.0; peak = 0.f;
    }
    int win = 2400, need = 30, n = 0, hot = 0; double sum = 0.0, sum2 = 0.0; float peak = 0.f, lo = 1e9f, hi = 0.f, gain = 1.f, gStep = 0.001f;
};

} // namespace pb

#include "Board/Board.h"
#include "Board/Effects.h"
#include "Board/LearnTone.h"
#include <cstdio>
#include <chrono>
static int fails = 0; static double alias[3][5];
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
static const char* nm[5] = { "I CRUNCH", "II DRIVE", "III DISTORTION", "IV HIGH GAIN", "V FURY" };
using namespace pb;
static std::vector<float> runP(Pedal& p, const std::vector<float>& in) { auto l = in, r = in; for (size_t at = 0; at + 256 <= l.size(); at += 256) p.process(l.data() + at, r.data() + at, 256); return l; }
// energia FORA dos multiplos de f0 (alias + intermodulacao) / energia total, 200 Hz..20 kHz, janela 1 s
static double aliasFrac(const std::vector<float>& y, double sr, double f0) {
    const size_t S = (size_t) sr; std::vector<std::complex<double>> a(1u << 18); size_t N = std::min<size_t>(a.size(), y.size() - S); // pula 1 s
    for (size_t i = 0; i < a.size(); ++i) a[i] = i < N ? std::complex<double>((double) y[S + i] * (0.5 - 0.5 * std::cos(2 * M_PI * (double) i / (double) N))) : 0.0; lt::fft(a);
    const double bin = sr / (double) a.size(); double tot = 0, off = 0; for (size_t k = (size_t) (200 / bin); k < (size_t) (20000 / bin); ++k) { const double e = std::norm(a[k]); tot += e; const double hz = (double) k * bin; const double h = hz / f0; if (std::fabs(h - std::round(h)) * f0 > 25.0) off += e; }
    return off / tot; }
int main() {
    const char* nm[5] = { "I CRUNCH", "II DRIVE", "III DISTORTION", "IV HIGH GAIN", "V FURY" };
    for (int q = 0; q < 3; ++q) { const char* qn[3] = { "ZERO LATENCY", "LIVE 2x", "PERFORMANCE 4x" };
      // latencia medida por impulso (pico) e declarada
      { // atraso relativo ao ZERO LATENCY: correlacao cruzada em ruido baixo (regime quase linear), atraso em amostras do maximo
        auto make = [&](int qq) { auto p = std::make_unique<ValoriaPedal>(); p->prepare(48000, 256); p->set("quality", (float) qq); p->set("mode", 0); p->set("gain", 2); p->set("master", 10); return p; };
        auto in = lt::pinkNoise(48000, 0.01, 5); auto p0 = make(0), pq = make(q); auto a0 = runP(*p0, in), aq = runP(*pq, in); int best = 0; double bv = -1e30;
        for (int lag = 0; lag < 40; ++lag) { double c = 0; for (size_t i = 4000; i + 40 < a0.size(); ++i) c += (double) a0[i] * aq[i + (size_t) lag]; if (c > bv) { bv = c; best = lag; } }
        const long long lat = best; std::printf("[%s] latencia medida (correlacao cruzada com ZERO LATENCY) = %lld amostras = %.2f ms; declarada = %d\n", qn[q], lat, (double) lat * 1000.0 / 48000.0, pq->latencySamples()); CHECK(std::llabs(lat - pq->latencySamples()) <= 1); }
      for (int m = 2; m < 5; ++m) { ValoriaPedal p; p.prepare(48000, 256); p.set("quality", (float) q); p.set("mode", (float) m); p.set("gain", 10); p.set("preamp", 10); p.set("saturation", 10); p.set("master", 10);
        std::vector<float> in(48000 * 3); for (size_t i = 0; i < in.size(); ++i) in[i] = (float) (0.3 * std::sin(2 * M_PI * 1100.0 * (double) i / 48000.0)); const auto t0 = std::chrono::steady_clock::now(); auto o = runP(p, in); const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        alias[q][m] = aliasFrac(o, 48000, 1100.0); bool fin = true; for (auto x : o) fin = fin && std::isfinite(x) && std::fabs(x) <= 1.0f; CHECK(fin); std::printf("   %-15s alias+intermod = %.2f %% | CPU = %.1f %% de um nucleo (3 s de audio em %.3f s)\n", nm[m], 100 * aliasFrac(o, 48000, 1100.0), 100 * sec / 3.0, sec); } }
    { ValoriaPedal p; p.prepare(192000, 256); p.set("mode", 4); p.set("gain", 10); p.set("preamp", 10); p.set("saturation", 10); p.set("master", 10); std::vector<float> in(192000 * 3); for (size_t i = 0; i < in.size(); ++i) in[i] = (float) (0.3 * std::sin(2 * M_PI * 1100.0 * (double) i / 192000.0)); std::printf("referencia FURY a 192 kHz nativo: alias = %.2f %%\n", 100 * aliasFrac(runP(p, in), 192000, 1100.0)); }
    for (int m = 2; m < 5; ++m) { CHECK(alias[1][m] < 0.35 * alias[0][m]); CHECK(alias[2][m] < 0.12 * alias[0][m]); }   // 2x: >= 3x menos; 4x: >= 8x menos
    { ValoriaPedal a; a.set("quality", 2.f); CHECK(a.get("quality") == 2.f); a.set("quality", 9.f); CHECK(a.get("quality") == 2.f); a.set("quality", -1.f); CHECK(a.get("quality") == 0.f); }
    std::printf(fails ? "%d falha(s)\n" : "valoria quality: todos os testes passaram\n", fails); return fails != 0;
}

// Testes do adaptador VALVE SOLO DISTORTION: registro, parametros, bypass exato, resposta a ganho e Solo Volume.
#include "Board/Effects.h"
#include <cstdio>
#include <cmath>
#include <vector>
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
static const double FS = 48000.0;
static double rmsDb(const std::vector<float>& v, size_t a) { double s = 0; for (size_t i = a; i < v.size(); ++i) s += (double) v[i] * v[i]; return 10 * std::log10(s / (double) (v.size() - a) + 1e-20); }
static std::vector<float> run(pb::Pedal& p, double amp, size_t n = 96000) {
    std::vector<float> l(n), r;
    for (size_t i = 0; i < n; ++i) l[i] = (float) (amp * std::sin(2 * M_PI * 196.0 * (double) i / FS));
    r = l; std::vector<float> in = l;
    for (size_t i = 0; i < n; i += 256) { const int b = (int) std::min<size_t>(256, n - i); p.process(l.data() + i, r.data() + i, b); }
    return l;
}
int main() {
    const pb::EffectInfo* e = pb::findEffect("valvesolo"); CHECK(e != nullptr);
    if (!e) return 1;
    CHECK(e->category == pb::Category::Distortion);
    auto p = e->make(); p->prepare(FS, 256);
    CHECK(p->numParams() == 11); CHECK(p->indexOf("solovolume") >= 0);
    // tudo desligado = passagem exata (bit a bit)
    { std::vector<float> l(1024), r(1024); for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = 0.3f * std::sin(0.05f * (float) i); auto ref = l;
      p->process(l.data(), r.data(), 1024); bool same = true; for (size_t i = 0; i < l.size(); ++i) same = same && l[i] == ref[i] && r[i] == ref[i]; CHECK(same); }
    // Solo Volume: com SOLO ligado o sinal sobe ~ o valor em dB sobre o Volume (modo Clean Solo Boost)
    { auto a = e->make(); a->prepare(FS, 256); a->set("solo", 1); a->set("solovolume", 0); const double d0 = rmsDb(run(*a, 0.05), 48000);
      auto b = e->make(); b->prepare(FS, 256); b->set("solo", 1); b->set("solovolume", 9); const double d9 = rmsDb(run(*b, 0.05), 48000);
      std::printf("Solo Volume 0 dB: %.1f dBFS | 9 dB: %.1f dBFS (dif %.1f)\n", d0, d9, d9 - d0); CHECK(std::fabs((d9 - d0) - 9.0) < 1.5); }
    // DISTORTION ligado: saida limitada e finita, nivel de saturacao > 0 com VALVE
    { auto d = e->make(); d->prepare(FS, 256); d->set("distortion", 1); d->set("valve", 1); d->set("gain", 90); d->set("tube", 80);
      auto o = run(*d, 0.5); bool ok = true; float mx = 0; for (float x : o) { ok = ok && std::isfinite(x); mx = std::max(mx, std::fabs(x)); } CHECK(ok); CHECK(mx < 4.f);
      CHECK(static_cast<pb::ValveSoloPedal*>(d.get())->level.load() > 0.f); std::printf("DISTORTION+VALVE: pico %.2f, saturacao %.2f\n", mx, static_cast<pb::ValveSoloPedal*>(d.get())->level.load()); }
    // valores absurdos / NaN nao quebram
    { auto d = e->make(); d->prepare(FS, 256); d->set("gain", NAN); d->set("volume", 1e9f); d->set("distortion", 1); auto o = run(*d, 0.2, 9600); bool ok = true; for (float x : o) ok = ok && std::isfinite(x); CHECK(ok); }
    std::printf(fails ? "FALHOU (%d)\n" : "TODOS OS TESTES PASSARAM\n", fails); return fails ? 1 : 0;
}

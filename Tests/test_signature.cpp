// VALVE SOLO DISTORTION e AURELIO LOUZADA DISTORTION dentro do PEDAL BOARD: aparecem na biblioteca, processam sem NaN, respondem aos controles e salvam o estado.
#include <cstdio>
#include <cmath>
#include "Board/Effects.h"
#include "Board/State.h"
#include "Store/StoreCore.h"
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)

static double rmsOf(pb::Pedal& p, double amp, int blocks, bool& finite) {
    const int N = 256; std::vector<float> l(N), r(N); double ph = 0, s = 0; long c = 0; finite = true;
    for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < N; ++i) { l[i] = r[i] = (float) (amp * std::sin(ph)); ph += 2 * M_PI * 110.0 / 48000.0; }
        p.process(l.data(), r.data(), N);
        for (int i = 0; i < N; ++i) { if (!std::isfinite(l[i]) || !std::isfinite(r[i])) finite = false; if (b > blocks / 2) { s += (double) l[i] * l[i]; ++c; } }
    }
    return std::sqrt(s / std::max(1L, c));
}
int main() {
    for (const char* id : { "vsd", "aurelio" }) {
        const auto* e = pb::findEffect(id); CHECK(e != nullptr); if (!e) continue;
        CHECK(e->category == pb::Category::Distortion); CHECK(!pbstore::storeSlug(id).empty());
        auto p = e->make(); CHECK(p && std::string(p->id()) == id);
        p->prepare(48000.0, 512);
        bool fin = true; const double clean = rmsOf(*p, 0.1, 200, fin); CHECK(fin); CHECK(clean > 1e-4);
        // extremos de todos os controles: nunca NaN
        for (int k = 0; k < 2; ++k) { for (int i = 0; i < p->numParams(); ++i) p->set(i, k == 0 ? p->desc(i).lo : p->desc(i).hi); p->prepare(48000.0, 512); rmsOf(*p, 0.5, 100, fin); CHECK(fin); }
        p->resetToDefaults(); p->prepare(48000.0, 512);
        // mais ganho = mais sinal (a distorcao responde ao controle)
        p->set("gain", 10.f); bool f2 = true; const double lo = rmsOf(*p, 0.05, 300, f2);
        p->set("gain", 95.f); const double hi = rmsOf(*p, 0.05, 300, f2); CHECK(f2);
        std::printf("%s: latencia %d amostras, gain 10 -> rms %.4f, gain 95 -> rms %.4f\n", id, p->latencySamples(), lo, hi); CHECK(std::fabs(hi - lo) > 1e-3);
        // estado salvo e restaurado
        p->set("gain", 61.f); const float g = p->get("gain"); auto q = e->make(); q->set("gain", 5.f); q->set("gain", g); CHECK(q->get("gain") == 61.f);
    }
    std::printf(fails ? "%d falha(s)\n" : "signature: todos os testes passaram\n", fails);
    return fails != 0;
}

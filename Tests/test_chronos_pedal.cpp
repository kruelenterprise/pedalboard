// Testes do adaptador CHRONOS no PEDAL BOARD: parametros = tabela do nucleo, bypass com cauda sem clique, estado salvo/recarregado, varredura de parametros, blocos grandes.
#include "Board/Board.h"
#include "Board/Effects.h"
#include <cstdio>
#include <random>
using namespace pb;
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
static const double FS = 48000.0;
static void run(Pedal& p, std::vector<float>& l, std::vector<float>& r, int blk) { for (size_t i = 0; i < l.size(); i += (size_t) blk) { const int n = (int) std::min((size_t) blk, l.size() - i); p.process(&l[i], &r[i], n); } }

int main() {
    // 1) registrado na biblioteca, categoria Delay, com os 30 modos como lista de escolha
    { const EffectInfo* e = nullptr; for (auto& x : effects()) if (x.id == "chronos") e = &x; CHECK(e && e->category == Category::Delay); auto p = e->make(); CHECK(std::string(p->id()) == "chronos");
      const int im = p->indexOf("a0"); CHECK(im >= 0 && p->desc(im).kind == Kind::Choice); int n = 1; for (const char* c = p->desc(im).choices; *c; ++c) if (*c == '|') ++n; CHECK(n == 30);
      CHECK(p->numParams() == chronos::kGlobalUsed + 2 * chronos::kEngUsed); std::printf("CHRONOS: %d parametros expostos\n", p->numParams()); }
    // 2) padrao: A = Classic Tape 375 ms; eco medido na posicao certa (mix 100, sem feedback)
    { ChronosPedal p; p.prepare(FS, 512); p.set("g2", 100); p.set("g4", 0); p.set("a3", 0); p.set("a0", 9); p.set("a2", 100); p.set("a8", 20000); std::vector<float> l((size_t) FS, 0.f), r = l; l[0] = r[0] = 0.5f; run(p, l, r, 256);
      size_t pk = 0; for (size_t i = 1; i < l.size(); ++i) if (std::fabs(l[i]) > std::fabs(l[pk == 0 ? i : pk])) pk = i; pk = 0; float mx = 0; for (size_t i = 1; i < l.size(); ++i) if (std::fabs(l[i]) > mx) { mx = std::fabs(l[i]); pk = i; }
      std::printf("eco: pico em %zu amostras = %.4f\n", pk, mx); CHECK(pk == 4800 && std::fabs(mx - 0.5f) < 0.01f); }
    // 3) bypass: dry passa inteiro, a cauda em andamento termina naturalmente, sem salto > limite entre amostras vizinhas
    { ChronosPedal p; p.prepare(FS, 256); p.set("g2", 100); p.set("g4", 0); p.set("a0", 9); p.set("a2", 100); p.set("a3", 60); std::vector<float> l((size_t) (FS * 3)), r; for (size_t i = 0; i < l.size(); ++i) l[i] = 0.3f * (float) std::sin(2 * M_PI * 220.0 * (double) i / FS); r = l; auto in = l;
      // 1 s ligado, depois bypass: o sinal de saida = dry + cauda; verifica continuidade e que a cauda existe e decai
      std::vector<float> a(in.begin(), in.begin() + (long) FS), ar = a; run(p, a, ar, 256); p.bypass.store(true); std::vector<float> b(in.begin() + (long) FS, in.begin() + (long) (3 * FS)), br = b; run(p, b, br, 256);
      double maxStep = 0; for (size_t i = 1; i < b.size(); ++i) maxStep = std::max(maxStep, (double) std::fabs(b[i] - b[i - 1])); CHECK(maxStep < 0.2);
      // depois de 20 ms o dry tem que estar inteiro: out - in = cauda (que nao e zero logo depois do bypass)
      double tail1 = 0, tail2 = 0; for (size_t i = 0; i < (size_t) (0.2 * FS); ++i) tail1 += std::fabs(b[i] - in[(size_t) FS + i]); for (size_t i = (size_t) (1.5 * FS); i < (size_t) (1.9 * FS); ++i) tail2 += std::fabs(b[i] - in[(size_t) FS + i]);
      CHECK(tail1 > 1.0); CHECK(tail2 < 0.1 * tail1); std::printf("bypass: cauda 0-200ms=%.1f, 1.5-1.9s=%.3f\n", tail1, tail2); }
    // 4) estado: taps/passos/curvas salvos e recarregados; blob corrompido e ignorado
    { ChronosPedal a; a.prepare(FS, 256); auto& ex = a.editExtras(); ex.designer.t[3].on = true; ex.designer.t[3].offsetMs = 321; ex.designer.t[3].gainDb = -5; ex.seq.s[7].on = true; ex.seq.s[7].prob = 40; ex.evo.c[0].n = 3; ex.evo.c[0].x[2] = 1; ex.evo.c[0].y[1] = 0.25f; a.commitExtras(); const std::string blob = a.saveBlob();
      ChronosPedal b; b.prepare(FS, 256); b.loadBlob(blob); auto& e2 = b.editExtras(); CHECK(e2.designer.t[3].on && std::fabs(e2.designer.t[3].offsetMs - 321) < 1e-6 && std::fabs(e2.designer.t[3].gainDb + 5) < 1e-6); CHECK(e2.seq.s[7].on && std::fabs(e2.seq.s[7].prob - 40) < 1e-6); CHECK(e2.evo.c[0].n == 3 && std::fabs(e2.evo.c[0].y[1] - 0.25f) < 1e-6);
      ChronosPedal c; c.prepare(FS, 256); c.loadBlob("lixo!!"); CHECK(!c.editExtras().designer.t[3].on); c.loadBlob(blob.substr(0, blob.size() / 2)); CHECK(!c.editExtras().designer.t[3].on); }
    // 5) varredura de parametros aleatorios e extremos: sem NaN, saida limitada, blocos de qualquer tamanho
    { std::mt19937 g(5); std::uniform_real_distribution<float> u(0, 1); int bad = 0; ChronosPedal p; p.prepare(FS, 8192); const int blocks[4] = { 1, 37, 4096, 8192 };
      for (int it = 0; it < 120; ++it) { for (int i = 0; i < p.numParams(); ++i) { const auto& d = p.desc(i); p.set(i, d.lo + (d.hi - d.lo) * (u(g) < 0.25f ? (u(g) < 0.5f ? 0.f : 1.f) : u(g))); }
          p.set("g0", 0); p.set("g1", 0);   // trims de +-24 dB sao ganho linear puro: fora do criterio de estabilidade
          std::vector<float> l(9000), r; for (auto& v : l) v = 0.5f * (u(g) * 2 - 1); r = l; run(p, l, r, blocks[it % 4]); for (size_t i = 0; i < l.size(); ++i) if (!(std::fabs(l[i]) < 60.f) || !(std::fabs(r[i]) < 60.f)) { ++bad; std::printf("  fora de faixa: it=%d bloco=%d amostra=%zu valor=%g\n", it, blocks[it % 4], i, (double) l[i]); break; } }
      CHECK(bad == 0); CHECK(p.proc().sanitized.load() == 0); std::printf("varredura: %d blocos fora de faixa, %d amostras saneadas\n", bad, p.proc().sanitized.load()); }
    // 6) latencia: 0 com valvula desligada; >0 com drive e oversampling
    { ChronosPedal p; p.prepare(FS, 256); CHECK(p.latencySamples() == 0); p.set("g10", 50); p.set("g14", 3); std::vector<float> l(512, 0.f), r = l; run(p, l, r, 256); CHECK(p.latencySamples() > 0); }
    std::printf(fails ? "FALHOU: %d\n" : "chronos_pedal: ok\n", fails); return fails ? 1 : 0;
}

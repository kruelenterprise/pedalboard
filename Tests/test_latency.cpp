// Auditoria de latencia: para cada efeito (padroes), inicio da resposta a uma rajada de ruido depois de silencio, e a latencia declarada.
#include "Board/Board.h"
#include "Board/Effects.h"
#include "Board/LearnTone.h"
#include <cstdio>
using namespace pb;
static const double FS = 48000.0;
int main() {
    int bad = 0;
    for (auto& e : effects()) {
        Board b; b.prepare(FS, 256); b.guard.enabled = false; auto p = e.make(); const int declared = p->latencySamples(); b.insert(0, std::move(p));
        const size_t N = (size_t) (3.0 * FS), burstAt = (size_t) (1.0 * FS), burstLen = (size_t) (0.1 * FS); auto noise = lt::pinkNoise(burstLen, 0.1, 3);
        std::vector<float> in(N, 0.f); for (size_t i = 0; i < burstLen; ++i) in[burstAt + i] = noise[i]; auto l = in, r = in;
        for (size_t at = 0; at + 256 <= N; at += 256) b.process(l.data() + at, r.data() + at, 256);
        double pk = 0; for (size_t i = burstAt; i < N; ++i) pk = std::max(pk, (double) std::fabs(l[i])); size_t first = 0; for (size_t i = burstAt; i < N; ++i) if (std::fabs(l[i]) > 0.1 * pk) { first = i - burstAt; break; }
        // mono energia: a silencio antes da rajada deve ficar em silencio (nada de atraso negativo)
        std::printf("%-24s declarada %5d amostras (%.2f ms) | inicio da resposta a uma rajada: %6.1f ms | pico de saida %.3f\n", e.name.c_str(), declared, declared * 1000.0 / FS, (double) first * 1000.0 / FS, pk);
        if ((double) first * 1000.0 / FS > 100.0) ++bad;
    }
    std::printf(bad ? "ATENCAO: %d efeito(s) com resposta > 100 ms\n" : "nenhum efeito responde com mais de 100 ms\n", bad); return 0;
}

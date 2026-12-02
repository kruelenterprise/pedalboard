// Testes do LEARN TONE: analise local, prompt, leitura/validacao do JSON da IA, aplicacao na cadeia, plano offline.
// A chamada real a API NAO e testada aqui (sem chave nem rede); testa-se tudo ao redor dela com respostas prontas.
#include "Board/LearnTone.h"
#include <cstdio>
#include <random>
using namespace pb; using namespace pb::lt;
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
static const double FS = 44100.0;

static std::vector<float> noiseFiltered(double secs, double lpHz, double amp, unsigned seed) {   // ruido passado por 1 polo (escuro) ou diferenciado (claro)
    std::mt19937 g(seed); std::normal_distribution<float> nd(0.f, 1.f); std::vector<float> v((size_t) (FS * secs)); double y = 0; const double a = std::exp(-2 * M_PI * lpHz / FS);
    for (auto& x : v) { y = a * y + (1 - a) * nd(g); x = (float) (amp * y); } return v;
}

int main() {
    // 1) analise: escuro x claro, silencio, curto, NaN, estereo
    { auto dark = noiseFiltered(8.0, 300.0, 6.0, 1), bright = noiseFiltered(8.0, 9000.0, 1.0, 2);
      auto fd = analyse(dark.data(), nullptr, dark.size(), FS), fb = analyse(bright.data(), nullptr, bright.size(), FS);
      std::printf("analise: escuro centroide %.0f Hz (63 Hz %.1f dB, 8 kHz %.1f dB) | claro centroide %.0f Hz (63 Hz %.1f dB, 8 kHz %.1f dB)\n", fd.centroidHz, fd.bandDb[0], fd.bandDb[7], fb.centroidHz, fb.bandDb[0], fb.bandDb[7]);
      CHECK(fd.valid && fb.valid); CHECK(fb.centroidHz > 2.0 * fd.centroidHz); CHECK(fd.bandDb[1] > fb.bandDb[1]); CHECK(fb.bandDb[7] > fd.bandDb[7]); CHECK(fd.rolloffHz < fb.rolloffHz);
      CHECK(fd.stereoWidth == 0.0);
      std::vector<float> z((size_t) (FS * 3)); CHECK(!analyse(z.data(), nullptr, z.size(), FS).valid);                              // silencio
      CHECK(!analyse(dark.data(), nullptr, 100, FS).valid);                                                                       // curto demais
      auto bad = dark; bad[5000] = NAN; CHECK(!analyse(bad.data(), nullptr, bad.size(), FS).valid);                                 // NaN
      std::vector<float> L = bright, R(bright.size()); for (size_t i = 0; i < R.size(); ++i) R[i] = 0.3f * bright[i]; auto fs = analyse(L.data(), R.data(), L.size(), FS); std::printf("largura estereo (R = 0,3 L, esperado 0,54): %.2f\n", fs.stereoWidth); CHECK(fs.valid && std::fabs(fs.stereoWidth - 0.54) < 0.05);
      // saturado (onda quadrada com pouca crista) x limpo (nota com decaimento)
      std::vector<float> sq((size_t) (FS * 6)), cl((size_t) (FS * 6)); for (size_t i = 0; i < sq.size(); ++i) { const double t = (double) i / FS; sq[i] = (float) (0.3 * std::copysign(1.0, std::sin(2 * M_PI * 196 * t)) * (0.7 + 0.3 * std::sin(2 * M_PI * 3 * t))); cl[i] = (float) (0.5 * std::sin(2 * M_PI * 196 * t) * std::exp(-std::fmod(t, 1.5) * 2.0)); }
      auto fq = analyse(sq.data(), nullptr, sq.size(), FS), fc = analyse(cl.data(), nullptr, cl.size(), FS); std::printf("saturacao estimada: quadrada %.2f (crista %.1f dB) | nota limpa %.2f (crista %.1f dB)\n", fq.driveIndex, fq.crestDb, fc.driveIndex, fc.crestDb); CHECK(fq.driveIndex > fc.driveIndex); }
    // 2) prompt: traz o pedido, as medidas e o catalogo real; nao carrega audio
    { auto bright = noiseFiltered(6.0, 6000.0, 1.0, 3); auto f = analyse(bright.data(), nullptr, bright.size(), FS); const auto u = userPrompt(&f, "som limpo estilo Pink Floyd");
      std::printf("prompt do usuario: %zu caracteres; catalogo: %zu caracteres\n", u.size(), catalogText().size());
      CHECK(u.find("Pink Floyd") != std::string::npos && u.find("id \"valve\"") != std::string::npos && u.find("id \"aether\"") != std::string::npos && u.find("centroide") != std::string::npos); CHECK(u.size() < 60000); CHECK(systemPrompt().find("SOMENTE") != std::string::npos); }
    // 3) JSON da IA: texto em volta, ```json, lixo
    { Plan p; std::string err; const std::string good = "Claro! Aqui esta:\n```json\n{\"name\":\"Clean\",\"notes\":\"limpo\",\"inputGainDb\":3,\"outputGainDb\":-2,\"chain\":[{\"effect\":\"gate\",\"params\":{\"threshold\":-50}},{\"effect\":\"valve\",\"params\":{\"gain\":10,\"bass\":2}}]}\n```";
      CHECK(parsePlan(good, p, err)); CHECK(p.name == "Clean" && p.chain.size() == 2 && p.inGainDb && *p.inGainDb == 3.f && p.outGainDb && *p.outGainDb == -2.f);
      CHECK(!parsePlan("sem json aqui", p, err)); CHECK(!parsePlan("{ isto nao e json }", p, err)); CHECK(!parsePlan("{\"name\":\"x\"}", p, err));
      Plan big; CHECK(parsePlan("{\"inputGainDb\":999,\"chain\":[]}", big, err)); CHECK(big.inGainDb && *big.inGainDb == 12.f); }                       // ganho absurdo limitado
    // 4) aplicar: so o que existe; valores limitados; choices por nome ou indice; limite de pedais; ordem preservada
    { Board b; b.prepare(FS, 256); b.insert(5, std::make_unique<SustainPedal>());                                                                // cadeia anterior e substituida
      Plan p; std::string err; const std::string js = "{\"name\":\"T\",\"chain\":["
          "{\"effect\":\"gate\",\"params\":{\"threshold\":-5000,\"inexistente\":1,\"mode\":\"SMOOTH EXPANDER\"}},"
          "{\"effect\":\"efeito_que_nao_existe\",\"params\":{\"x\":1}},"
          "{\"effect\":\"valve\",\"bypass\":true,\"params\":{\"gain\":999,\"Bass\":3,\"treble\":\"4.5\",\"drive\":\"muito\"}},"
          "{\"effect\":\"aether\",\"params\":{\"mix\":40}},{\"effect\":\"prism\",\"params\":{}},{\"effect\":\"sustain\",\"params\":{}},{\"effect\":\"bass\",\"params\":{}},{\"effect\":\"vocal\",\"params\":{}}]}";
      CHECK(parsePlan(js, p, err)); auto rep = applyPlan(b, p, 6);
      std::printf("aplicar: %s; avisos: %zu\n", rep.summary().c_str(), rep.warnings.size()); for (auto& w : rep.warnings) std::printf("  - %s\n", w.c_str());
      CHECK(rep.pedals == 6 && rep.unknownEffects == 1 && rep.overflow == 1); CHECK(b.count() == 6); CHECK(std::string(b.pedal(0)->id()) == "gate" && std::string(b.pedal(1)->id()) == "valve" && std::string(b.pedal(2)->id()) == "aether");
      CHECK(b.pedal(0)->get("threshold") == -80.f); CHECK(b.pedal(0)->get("mode") == 1.f);                                                       // limitado a faixa; choice por nome
      CHECK(b.pedal(1)->get("gain") == 40.f && b.pedal(1)->get("bass") == 3.f && b.pedal(1)->get("treble") == 4.5f && b.pedal(1)->bypass.load());   // nome de tela aceito; numero em texto aceito; bypass
      CHECK(b.pedal(1)->get("drive") == b.pedal(1)->desc(b.pedal(1)->indexOf("drive")).def);                                                       // valor invalido ignorado (fica o padrao)
      CHECK(rep.unknownParams >= 2 && rep.clamped >= 2); CHECK(b.pedal(5) && std::string(b.pedal(5)->id()) == "bass");                           // o sustain antigo foi limpo
      for (int i = 0; i < Board::kSlots; ++i) if (auto* q = b.pedal(i)) for (int k = 0; k < q->numParams(); ++k) CHECK(std::isfinite(q->get(k)) && q->get(k) >= q->desc(k).lo && q->get(k) <= q->desc(k).hi); }
    // 5) plano offline: so ids validos (nada ignorado), reage ao pedido e as medidas
    { auto dark = noiseFiltered(8.0, 400.0, 6.0, 5), bright = noiseFiltered(8.0, 9000.0, 1.0, 6); auto fd = analyse(dark.data(), nullptr, dark.size(), FS), fb = analyse(bright.data(), nullptr, bright.size(), FS);
      struct C { const char* q; const Features* f; } cases[] = { { "som limpo e cristalino", &fb }, { "metal pesado com sustain", &fd }, { "baixo com drive", nullptr }, { "voz cantor com reverb de catedral", nullptr }, { "guitarra ambient com chorus", &fb }, { "", &fd } };
      float gains[2] = { 0, 0 }; int gi = 0;
      for (auto& c : cases) { auto p = heuristicPlan(c.f, c.q); Board b; b.prepare(FS, 256); auto rep = applyPlan(b, p, 6);
          std::printf("offline \"%s\": %s -> %s [%d pedais, ignorados %d]\n", c.q, p.name.c_str(), [&] { std::string s; for (auto& pp : p.chain) s += pp.effect + " "; return s; }().c_str(), rep.pedals, rep.unknownEffects + rep.unknownParams);
          CHECK(rep.unknownEffects == 0 && rep.unknownParams == 0 && rep.pedals >= 1 && rep.pedals <= 6);
          if (gi < 2) { for (int i = 0; i < Board::kSlots; ++i) if (auto* q = b.pedal(i)) if (std::string(q->id()) == "valve") gains[gi] = q->get("gain"); ++gi; } }
      std::printf("ganho do VALVE: limpo %.1f x metal %.1f\n", gains[0], gains[1]); CHECK(gains[1] > gains[0] + 10.f);
      auto pm = heuristicPlan(nullptr, "metal"); bool gate = false; for (auto& pp : pm.chain) gate = gate || pp.effect == "gate"; CHECK(gate); }                // alto ganho ganha gate
    // 5b) ajuste automatico: o MORPH-EQ aproxima o balanco espectral da referencia (medido rodando a cadeia de verdade)
    { auto dark = noiseFiltered(8.0, 400.0, 6.0, 5), bright = noiseFiltered(8.0, 7000.0, 1.0, 6);
      for (int c = 0; c < 2; ++c) { auto& refs = c == 0 ? dark : bright; auto fr = analyse(refs.data(), nullptr, refs.size(), FS); auto plan = heuristicPlan(&fr, "guitarra limpa"); auto rep = autoFit(plan, fr, FS, 6);
          std::printf("auto-ajuste (referencia %s): %s | erro %.2f -> %.2f dB | ganhos EQ %.1f %.1f %.1f %.1f %.1f %.1f\n", c == 0 ? "escura" : "clara", rep.done ? "aplicado" : rep.note.c_str(), rep.errBefore, rep.errAfter, rep.gains[0], rep.gains[1], rep.gains[2], rep.gains[3], rep.gains[4], rep.gains[5]);
          CHECK(rep.done && rep.errAfter < 0.6 * rep.errBefore); bool eqIn = false; for (auto& pp : plan.chain) eqIn = eqIn || (pp.effect == "equalizer" && !pp.params.empty()); CHECK(eqIn);
          Board b; b.prepare(FS, 256); auto ap = applyPlan(b, plan, 6); CHECK(ap.unknownParams == 0 && ap.unknownEffects == 0); }
      std::vector<float> z((size_t) (FS * 3)); Features none; Plan p2 = heuristicPlan(nullptr, "limpo"); CHECK(!autoFit(p2, none, FS).done); }
    // 6) cliente: sem chave nao chama a rede
    { std::string out, err; LlmConfig c; CHECK(!anthropicComplete(c, "s", "u", out, err) && err.find("chave") != std::string::npos); }
    std::printf(fails ? "%d falha(s)\n" : "learntone: todos os testes passaram\n", fails);
    return fails != 0;
}

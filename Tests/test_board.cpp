// Testes do PEDAL BOARD: cadeia, ordem, bypass, parametros, e os dois pedais reais (SUSTAIN e VALORIA) em serie.
#include <juce_core/juce_core.h>
#include "Board/Board.h"
#include "Board/SustainPedal.h"
#include "Board/ValoriaPedal.h"
#include "Board/State.h"
#include <cstdio>
using namespace pb;
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
static const double FS = 48000.0;
static double dbf(double v) { return 20.0 * std::log10(std::max(v, 1e-9)); }

static std::unique_ptr<Board> makeBoard(bool sustainFirst) {
    auto b = std::make_unique<Board>(); b->add(std::make_unique<SustainPedal>()); b->add(std::make_unique<ValoriaPedal>());
    if (!sustainFirst) b->setOrder({ 1, 0 });
    b->prepare(FS, 256); return b;
}
// nota de guitarra sintetica (3 harmonicos, decaimento exponencial)
static float pluck(double t, double peak) { return (float) (peak * std::exp(-t * 6.9 / 2.5) * (std::sin(2 * M_PI * 220 * t) + 0.5 * std::sin(2 * M_PI * 440 * t) + 0.25 * std::sin(2 * M_PI * 660 * t)) / 1.5); }
static double rms(const std::vector<float>& v, double t0, double t1) { double s = 0; size_t a = (size_t) (t0 * FS), b = std::min(v.size(), (size_t) (t1 * FS)); for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return std::sqrt(s / (double) (b - a)); }
// roda a nota pela cadeia em blocos de 128 e devolve o canal esquerdo
static std::vector<float> run(Board& b, double secs, double peak, int holdFromSample = -1) {
    std::vector<float> out; std::vector<float> l(128), r(128); long pos = 0;
    for (int blk = 0; blk < (int) (secs * FS / 128); ++blk) {
        if (holdFromSample >= 0 && pos >= holdFromSample) b.midiCC(64, 127);
        for (int i = 0; i < 128; ++i) { l[(size_t) i] = r[(size_t) i] = pluck((double) (pos + i) / FS, peak); }
        b.process(l.data(), r.data(), 128); out.insert(out.end(), l.begin(), l.end()); pos += 128; }
    return out;
}

int main() {
    // 1) Cadeia vazia: passagem exata
    { Board b; b.prepare(FS, 256); std::vector<float> l(300), r(300); for (int i = 0; i < 300; ++i) l[(size_t) i] = r[(size_t) i] = 0.5f * (float) std::sin(i * 0.1); auto l0 = l; b.process(l.data(), r.data(), 300);
      CHECK(l == l0); CHECK(r == l0); }
    // 2) Parametros: faixa, NaN, arredondamento
    { SustainPedal s; int t = s.indexOf("topology"), tr = s.indexOf("trim"); CHECK(t >= 0 && tr >= 0);
      s.set(tr, 999.f); CHECK(s.get(tr) == 24.f); s.set(tr, NAN); CHECK(s.get(tr) == 0.f); s.set(tr, INFINITY); CHECK(s.get(tr) == 0.f);
      s.set(t, 1.6f); CHECK(s.get(t) == 2.f); s.set(t, -5.f); CHECK(s.get(t) == 0.f); s.set("nao_existe", 1.f); CHECK(s.get("nao_existe") == 0.f);
      s.set(tr, 7.f); s.resetToDefaults(); CHECK(s.get(tr) == 0.f);
      ValoriaPedal v; CHECK(v.indexOf("valve") >= 0); v.set("mode", 9.f); CHECK(v.get("mode") == 4.f); }
    // 3) Ordem: so permutacoes validas
    { auto b = makeBoard(true); CHECK(b->order() == (std::vector<int>{ 0, 1 }));
      CHECK(!b->setOrder({ 0, 0 })); CHECK(!b->setOrder({ 0, 2 })); CHECK(!b->setOrder({ 0 })); CHECK(!b->setOrder({ -1, 1 })); CHECK(b->order() == (std::vector<int>{ 0, 1 }));
      CHECK(b->moveLater(0)); CHECK(b->order() == (std::vector<int>{ 1, 0 })); CHECK(!b->moveLater(1)); CHECK(b->moveEarlier(1)); CHECK(b->order() == (std::vector<int>{ 0, 1 })); CHECK(!b->moveEarlier(0)); }
    // 4) Bypass de tudo = passagem exata (apos o crossfade); e o pedal ligado muda o sinal
    { auto b = makeBoard(true); b->pedal(0).bypass = true; b->pedal(1).bypass = true; run(*b, 0.2, 0.3);   // deixa o crossfade terminar
      std::vector<float> l(256), r(256); for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = 0.3f * (float) std::sin(i * 0.07); auto l0 = l; b->process(l.data(), r.data(), 256); CHECK(l == l0); }
    // 5) VALORIA na cadeia distorce (HIGH GAIN gera muito mais harmonicos que o sinal limpo) e a saida fica limitada
    { auto b = makeBoard(true); b->pedal(0).bypass = true; auto& v = b->pedal(1); v.set("mode", 3); v.set("gain", 8); v.set("master", 5);
      std::vector<float> l(48000), r(48000); for (int i = 0; i < 48000; ++i) l[(size_t) i] = r[(size_t) i] = 0.2f * (float) std::sin(2 * M_PI * 220 * i / FS);
      b->process(l.data(), r.data(), 48000); double pk = 0; for (float x : l) pk = std::max(pk, (double) std::fabs(x)); CHECK(pk <= 1.0);
      double fund = 0, all = 0; { double re = 0, im = 0; for (int i = 24000; i < 48000; ++i) { re += l[(size_t) i] * std::cos(2 * M_PI * 220 * i / FS); im += l[(size_t) i] * std::sin(2 * M_PI * 220 * i / FS); } fund = std::hypot(re, im) / 12000.0; }
      for (int i = 24000; i < 48000; ++i) all += (double) l[(size_t) i] * l[(size_t) i]; const double total = std::sqrt(all / 24000.0), f = fund / std::sqrt(2.0);
      const double distortion = std::sqrt(std::max(total * total - f * f, 0.0)) / total; std::printf("VALORIA HIGH GAIN na cadeia: distorcao %.0f%% da energia\n", 100 * distortion); CHECK(distortion > 0.3); }
    // 6) SUSTAIN na cadeia segura a nota (compressor forte) mais que contornado
    { auto bp = makeBoard(true); bp->pedal(0).bypass = true; bp->pedal(1).bypass = true; auto a = run(*bp, 5.0, 0.3);
      auto bs = makeBoard(true); bs->pedal(1).bypass = true; auto& s = bs->pedal(0); s.set("sustain", 100); s.set("ratio", 2); auto c = run(*bs, 5.0, 0.3);
      std::printf("nota em 2-3 s: contornado %.1f dBFS | SUSTAIN 100%% %.1f dBFS\n", dbf(rms(a, 2, 3)), dbf(rms(c, 2, 3))); CHECK(dbf(rms(c, 2, 3)) > dbf(rms(a, 2, 3)) + 10.0); }
    // 7) A ordem muda o som: SUSTAIN->VALORIA e diferente de VALORIA->SUSTAIN
    { auto cfg = [](bool sf) { auto b = makeBoard(sf); auto& s = b->pedal(0); s.set("sustain", 80); s.set("ratio", 2); auto& v = b->pedal(1); v.set("mode", 2); v.set("gain", 6); return b; };
      auto b1 = cfg(true), b2 = cfg(false); auto y1 = run(*b1, 3.0, 0.2), y2 = run(*b2, 3.0, 0.2);
      std::printf("ordem: SUSTAIN->VALORIA %.1f dBFS | VALORIA->SUSTAIN %.1f dBFS (2-3 s)\n", dbf(rms(y1, 2, 3)), dbf(rms(y2, 2, 3)));
      double diff = 0; for (size_t i = 24000; i < y1.size(); ++i) diff = std::max(diff, (double) std::fabs(y1[i] - y2[i])); CHECK(diff > 0.01); for (float v : y1) CHECK(std::isfinite(v)); for (float v : y2) CHECK(std::isfinite(v)); }
    // 8) CC#64 chega ao SUSTAIN: com o pedal apertado a nota continua depois do fim; sem pedal ela morre
    { auto mk = [] { auto b = makeBoard(true); b->pedal(1).bypass = true; auto& s = b->pedal(0); s.set("sustain", 0); s.set("level", 100); return b; };
      auto sem = mk(); auto com = mk(); auto y0 = run(*sem, 6.0, 0.3), y1 = run(*com, 6.0, 0.3, (int) (1.0 * FS));
      std::printf("com pedal CC#64: %.1f dBFS | sem pedal: %.1f dBFS (4-5 s)\n", dbf(rms(y1, 4, 5)), dbf(rms(y0, 4, 5))); CHECK(dbf(rms(y1, 4, 5)) > dbf(rms(y0, 4, 5)) + 20.0); }
    // 9) Robustez: NaN/infinito na entrada e blocos maiores que o maximo
    { auto b = makeBoard(true); b->pedal(0).set("sustain", 100); b->pedal(1).set("gain", 10); std::vector<float> l(5000), r(5000); for (int i = 0; i < 5000; ++i) l[(size_t) i] = r[(size_t) i] = (i == 10) ? NAN : (i == 20 ? INFINITY : 3.f * std::sin(i * 0.05f));
      b->process(l.data(), r.data(), 5000); bool ok = true; for (int i = 0; i < 5000; ++i) ok = ok && std::isfinite(l[(size_t) i]) && std::fabs(l[(size_t) i]) <= 1.f && std::isfinite(r[(size_t) i]); CHECK(ok); }
    // 10) Troca de bypass ao vivo: sem saltos grandes (crossfade) e sempre finito
    { auto b = makeBoard(true); auto& v = b->pedal(1); v.set("mode", 4); v.set("gain", 8); b->pedal(0).bypass = true; std::vector<float> l(128), r(128); double maxStep = 0; float prev = 0; bool ok = true;
      for (int blk = 0; blk < 400; ++blk) { if (blk % 40 == 0) v.bypass = !v.bypass.load(); for (int i = 0; i < 128; ++i) l[(size_t) i] = r[(size_t) i] = 0.2f * (float) std::sin(2 * M_PI * 220 * (blk * 128 + i) / FS); b->process(l.data(), r.data(), 128);
          for (int i = 0; i < 128; ++i) { ok = ok && std::isfinite(l[(size_t) i]); maxStep = std::max(maxStep, (double) std::fabs(l[(size_t) i] - prev)); prev = l[(size_t) i]; } }
      std::printf("maior salto entre amostras ao ligar/desligar o VALORIA: %.3f\n", maxStep); CHECK(ok); CHECK(maxStep < 0.6); }
    // 11) Estado: ida e volta (ordem, bypass, parametros, ganhos) e entradas invalidas
    { auto a = makeBoard(true); a->setOrder({ 1, 0 }); a->pedal(0).bypass = true; a->pedal(0).set("sustain", 77); a->pedal(1).set("mode", 3); a->pedal(1).set("valve", 1); a->inGainDb = 6.f; a->outGainDb = -3.f;
      const auto xml = saveState(*a); const auto text = xml->toString();
      auto b = makeBoard(true); auto parsed = juce::parseXML(text); CHECK(parsed != nullptr); CHECK(loadState(*b, *parsed));
      CHECK(b->order() == (std::vector<int>{ 1, 0 })); CHECK(b->pedal(0).bypass.load()); CHECK(b->pedal(0).get("sustain") == 77.f); CHECK(b->pedal(1).get("mode") == 3.f); CHECK(b->pedal(1).get("valve") == 1.f);
      CHECK(b->inGainDb.load() == 6.f); CHECK(b->outGainDb.load() == -3.f);
      auto c = makeBoard(true); juce::XmlElement outro("OUTRA_COISA"); CHECK(!loadState(*c, outro));
      auto ruim = juce::parseXML("<PEDALBOARD_STATE entradaDb=\"999\" ordem=\"valoria,fantasma\"><PEDAL id=\"sustain\" trim=\"nan\" sustain=\"5000\" naoexiste=\"1\"/><PEDAL id=\"fantasma\"/></PEDALBOARD_STATE>");
      CHECK(loadState(*c, *ruim)); CHECK(c->inGainDb.load() == 24.f); CHECK(c->pedal(0).get("trim") == 0.f); CHECK(c->pedal(0).get("sustain") == 100.f); CHECK(c->order() == (std::vector<int>{ 1, 0 })); }
    std::printf(fails ? "%d falha(s)\n" : "pedalboard: todos os testes passaram\n", fails);
    return fails != 0;
}

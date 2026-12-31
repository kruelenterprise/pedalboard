// Testes do PEDAL BOARD: cadeia, ordem, bypass, parametros, e os dois pedais reais (SUSTAIN e VALORIA) em serie.
#include <juce_core/juce_core.h>
#include "Board/Board.h"
#include "Board/SustainPedal.h"
#include "Board/ValoriaPedal.h"
#include "Board/GatePedal.h"
#include "Board/EqPedal.h"
#include "Board/ValvePedal.h"
#include "Board/BassPedal.h"
#include "Board/VocalPedal.h"
#include "Board/PrismPedal.h"
#include "Board/AetherPedal.h"
#include "Board/State.h"
#include "Board/Rig.h"
#include "Presets/ModePresets.h"
#include <cstdio>
#include <functional>
#include <thread>
#include <filesystem>
#include <random>
#include <chrono>
using namespace pb;
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
static const double FS = 48000.0;
static double dbf(double v) { return 20.0 * std::log10(std::max(v, 1e-9)); }

// slot 0 e 1 (o outro lado fica vazio): sustainFirst => SUSTAIN no slot 0 e VALORIA no 1; senao, ao contrario
static std::unique_ptr<Board> makeBoard(bool sustainFirst) {
    auto b = std::make_unique<Board>(); b->prepare(FS, 256);
    b->insert(sustainFirst ? 0 : 1, std::make_unique<SustainPedal>()); b->insert(sustainFirst ? 1 : 0, std::make_unique<ValoriaPedal>());
    return b;
}
static Pedal& sus(Board& b) { for (int i = 0; i < Board::kSlots; ++i) if (b.pedal(i) && std::strcmp(b.pedal(i)->id(), "sustain") == 0) return *b.pedal(i); std::abort(); }
static Pedal& val(Board& b) { for (int i = 0; i < Board::kSlots; ++i) if (b.pedal(i) && std::strcmp(b.pedal(i)->id(), "valoria") == 0) return *b.pedal(i); std::abort(); }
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
    // 3) Slots: inserir, remover, trocar, cadeia cheia, slots invalidos
    { Board b; b.prepare(FS, 256); CHECK(b.count() == 0);
      CHECK(b.insert(2, std::make_unique<SustainPedal>())); CHECK(!b.insert(2, std::make_unique<ValoriaPedal>())); CHECK(!b.insert(-1, std::make_unique<ValoriaPedal>())); CHECK(!b.insert(Board::kSlots, std::make_unique<ValoriaPedal>())); CHECK(!b.insert(0, nullptr));
      CHECK(b.count() == 1); CHECK(b.pedal(2) && b.pedal(0) == nullptr && b.pedal(9) == nullptr);
      CHECK(b.insertFirstFree(std::make_unique<ValoriaPedal>()) == 0); CHECK(b.count() == 2);
      CHECK(b.swapSlots(0, 2)); CHECK(std::strcmp(b.pedal(0)->id(), "sustain") == 0 && std::strcmp(b.pedal(2)->id(), "valoria") == 0);
      CHECK(b.swapSlots(0, 5)); CHECK(b.pedal(0) == nullptr && b.pedal(5) != nullptr); CHECK(!b.swapSlots(0, Board::kSlots));
      for (int i = 0; i < 10; ++i) b.insertFirstFree(std::make_unique<ValoriaPedal>()); CHECK(b.count() == Board::kSlots); CHECK(b.insertFirstFree(std::make_unique<ValoriaPedal>()) == -1);
      auto r = b.remove(3); CHECK(r != nullptr); CHECK(b.remove(3) == nullptr); CHECK(b.remove(77) == nullptr); CHECK(b.count() == Board::kSlots - 1); b.clear(); CHECK(b.count() == 0); }
    // 4) Bypass de tudo = passagem exata (apos o crossfade); e o pedal ligado muda o sinal
    { auto b = makeBoard(true); sus(*b).bypass = true; val(*b).bypass = true; run(*b, 0.2, 0.3);   // deixa o crossfade terminar
      std::vector<float> l(256), r(256); for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = 0.3f * (float) std::sin(i * 0.07); auto l0 = l; b->process(l.data(), r.data(), 256); CHECK(l == l0); }
    // 5) VALORIA na cadeia distorce (HIGH GAIN gera muito mais harmonicos que o sinal limpo) e a saida fica limitada
    { auto b = makeBoard(true); sus(*b).bypass = true; auto& v = val(*b); v.set("mode", 3); v.set("gain", 8); v.set("master", 5);
      std::vector<float> l(48000), r(48000); for (int i = 0; i < 48000; ++i) l[(size_t) i] = r[(size_t) i] = 0.2f * (float) std::sin(2 * M_PI * 220 * i / FS);
      b->process(l.data(), r.data(), 48000); double pk = 0; for (float x : l) pk = std::max(pk, (double) std::fabs(x)); CHECK(pk <= 1.0);
      double fund = 0, all = 0; { double re = 0, im = 0; for (int i = 24000; i < 48000; ++i) { re += l[(size_t) i] * std::cos(2 * M_PI * 220 * i / FS); im += l[(size_t) i] * std::sin(2 * M_PI * 220 * i / FS); } fund = std::hypot(re, im) / 12000.0; }
      for (int i = 24000; i < 48000; ++i) all += (double) l[(size_t) i] * l[(size_t) i]; const double total = std::sqrt(all / 24000.0), f = fund / std::sqrt(2.0);
      const double distortion = std::sqrt(std::max(total * total - f * f, 0.0)) / total; std::printf("VALORIA HIGH GAIN na cadeia: distorcao %.0f%% da energia\n", 100 * distortion); CHECK(distortion > 0.3); }
    // 6) SUSTAIN na cadeia segura a nota (compressor forte) mais que contornado
    { auto bp = makeBoard(true); sus(*bp).bypass = true; val(*bp).bypass = true; auto a = run(*bp, 5.0, 0.3);
      auto bs = makeBoard(true); val(*bs).bypass = true; auto& s = sus(*bs); s.set("sustain", 100); s.set("ratio", 2); auto c = run(*bs, 5.0, 0.3);
      std::printf("nota em 2-3 s: contornado %.1f dBFS | SUSTAIN 100%% %.1f dBFS\n", dbf(rms(a, 2, 3)), dbf(rms(c, 2, 3))); CHECK(dbf(rms(c, 2, 3)) > dbf(rms(a, 2, 3)) + 10.0); }
    // 7) A ordem muda o som: SUSTAIN->VALORIA e diferente de VALORIA->SUSTAIN
    { auto cfg = [](bool sf) { auto b = makeBoard(sf); auto& s = sus(*b); s.set("sustain", 80); s.set("ratio", 2); auto& v = val(*b); v.set("mode", 2); v.set("gain", 6); return b; };
      auto b1 = cfg(true), b2 = cfg(false); auto y1 = run(*b1, 3.0, 0.2), y2 = run(*b2, 3.0, 0.2);
      std::printf("ordem: SUSTAIN->VALORIA %.1f dBFS | VALORIA->SUSTAIN %.1f dBFS (2-3 s)\n", dbf(rms(y1, 2, 3)), dbf(rms(y2, 2, 3)));
      double diff = 0; for (size_t i = 24000; i < y1.size(); ++i) diff = std::max(diff, (double) std::fabs(y1[i] - y2[i])); CHECK(diff > 0.01); for (float v : y1) CHECK(std::isfinite(v)); for (float v : y2) CHECK(std::isfinite(v)); }
    // 8) CC#64 chega ao SUSTAIN: com o pedal apertado a nota continua depois do fim; sem pedal ela morre
    { auto mk = [] { auto b = makeBoard(true); val(*b).bypass = true; auto& s = sus(*b); s.set("mode", 0); s.set("sustain", 0); s.set("level", 100); return b; };   // Piano: depende do pedal
      auto sem = mk(); auto com = mk(); auto y0 = run(*sem, 6.0, 0.3), y1 = run(*com, 6.0, 0.3, (int) (1.0 * FS));
      std::printf("com pedal CC#64: %.1f dBFS | sem pedal: %.1f dBFS (4-5 s)\n", dbf(rms(y1, 4, 5)), dbf(rms(y0, 4, 5))); CHECK(dbf(rms(y1, 4, 5)) > dbf(rms(y0, 4, 5)) + 20.0); }
    // 9) Robustez: NaN/infinito na entrada e blocos maiores que o maximo
    { auto b = makeBoard(true); sus(*b).set("sustain", 100); val(*b).set("gain", 10); std::vector<float> l(5000), r(5000); for (int i = 0; i < 5000; ++i) l[(size_t) i] = r[(size_t) i] = (i == 10) ? NAN : (i == 20 ? INFINITY : 3.f * std::sin(i * 0.05f));
      b->process(l.data(), r.data(), 5000); bool ok = true; for (int i = 0; i < 5000; ++i) ok = ok && std::isfinite(l[(size_t) i]) && std::fabs(l[(size_t) i]) <= 1.f && std::isfinite(r[(size_t) i]); CHECK(ok); }
    // 10) Troca de bypass ao vivo: sem saltos grandes (crossfade) e sempre finito
    { auto b = makeBoard(true); auto& v = val(*b); v.set("mode", 4); v.set("gain", 8); for (const char* k : { "treble", "presence", "mid", "bass", "resonance", "preamp", "saturation" }) v.set(k, 5.f); v.set("gate", -60.f); sus(*b).bypass = true; std::vector<float> l(128), r(128); double maxStep = 0; float prev = 0; bool ok = true;
      for (int blk = 0; blk < 400; ++blk) { if (blk % 40 == 0) v.bypass = !v.bypass.load(); for (int i = 0; i < 128; ++i) l[(size_t) i] = r[(size_t) i] = 0.2f * (float) std::sin(2 * M_PI * 220 * (blk * 128 + i) / FS); b->process(l.data(), r.data(), 128);
          for (int i = 0; i < 128; ++i) { ok = ok && std::isfinite(l[(size_t) i]); maxStep = std::max(maxStep, (double) std::fabs(l[(size_t) i] - prev)); prev = l[(size_t) i]; } }
      std::printf("maior salto entre amostras ao ligar/desligar o VALORIA: %.3f\n", maxStep); CHECK(ok); CHECK(maxStep < 0.6); }
    // 11) Estado: ida e volta (slots, bypass, parametros, ganhos) e entradas invalidas
    { Board a; a.prepare(FS, 256); a.insert(4, std::make_unique<SustainPedal>()); a.insert(1, std::make_unique<ValoriaPedal>()); a.pedal(4)->bypass = true; a.pedal(4)->set("sustain", 77); a.pedal(1)->set("mode", 3); a.pedal(1)->set("valve", 1); a.inGainDb = 6.f; a.outGainDb = -3.f;
      const auto text = saveState(a)->toString(); Board b; b.prepare(FS, 256); b.insert(0, std::make_unique<ValoriaPedal>()); auto parsed = juce::parseXML(text); CHECK(parsed != nullptr); CHECK(loadState(b, *parsed));
      CHECK(b.count() == 2); CHECK(b.pedal(0) == nullptr && b.pedal(4) && b.pedal(1)); CHECK(std::strcmp(b.pedal(4)->id(), "sustain") == 0); CHECK(b.pedal(4)->bypass.load()); CHECK(b.pedal(4)->get("sustain") == 77.f);
      CHECK(b.pedal(1)->get("mode") == 3.f); CHECK(b.pedal(1)->get("valve") == 1.f); CHECK(b.inGainDb.load() == 6.f); CHECK(b.outGainDb.load() == -3.f);
      Board c; c.prepare(FS, 256); juce::XmlElement outro("OUTRA_COISA"); CHECK(!loadState(c, outro));
      auto ruim = juce::parseXML("<PEDALBOARD_STATE entradaDb=\"999\"><PEDAL slot=\"3\" id=\"sustain\" trim=\"nan\" sustain=\"5000\" naoexiste=\"1\"/><PEDAL slot=\"3\" id=\"valoria\"/><PEDAL slot=\"99\" id=\"valoria\"/><PEDAL slot=\"1\" id=\"fantasma\"/></PEDALBOARD_STATE>");
      CHECK(loadState(c, *ruim)); CHECK(c.inGainDb.load() == 24.f); CHECK(c.count() == 1 && c.pedal(3)); CHECK(c.pedal(3)->get("trim") == 0.f); CHECK(c.pedal(3)->get("sustain") == 100.f);
      CHECK(findEffect("sustain") && findEffect("valoria") && !findEffect("nada")); CHECK(effects().size() == 12 && findEffect("vsd") && findEffect("aurelio") && findEffect("chronos") && findEffect("aether") && findEffect("prism") && findEffect("vocal") && findEffect("bass") && findEffect("valve") && findEffect("gate") && findEffect("equalizer")); }
    // 12) Trocar pedais com o audio rodando (outra thread): sem travar, sem estragar o sinal
    { Board b; b.prepare(FS, 256); b.insert(0, std::make_unique<SustainPedal>()); std::atomic<bool> stop{false}; std::atomic<long> blocks{0}; bool ok = true;
      std::thread audio([&] { std::vector<float> l(128), r(128); long n = 0; while (!stop) { for (int i = 0; i < 128; ++i) l[(size_t) i] = r[(size_t) i] = 0.3f * std::sin(0.05f * (float) (n * 128 + i)); b.process(l.data(), r.data(), 128); for (int i = 0; i < 128; ++i) ok = ok && std::isfinite(l[(size_t) i]) && std::fabs(l[(size_t) i]) <= 1.f; ++n; ++blocks; } });
      for (int k = 0; k < 150; ++k) { b.insert(1 + k % 3, effects()[(size_t) (k % 2)].make()); b.swapSlots(0, 1 + k % 3); auto rm = b.remove(1 + (k + 1) % 3); (void) rm; if (k % 10 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
      stop = true; audio.join(); CHECK(ok); CHECK(blocks.load() > 10); }
    // 13) Ponte painel -> pedal do VALORIA: valores do motor do painel viram parametros (e voltam ao motor)
    { ValoriaPedal v; auto& e = v.engineRef(); e.mode = 3; e.gain = 0.8f; e.bass = 0.2f; e.master = 0.6f; e.boost = true; e.valve = true; e.inputTrim = std::pow(10.f, 6.f / 20.f); e.outputGain = std::pow(10.f, -3.f / 20.f); e.gateDb = -70.f;
      v.adoptFromEngine(e); CHECK(v.get("mode") == 3.f); CHECK(std::fabs(v.get("gain") - 8.f) < 1e-3f); CHECK(std::fabs(v.get("bass") - 2.f) < 1e-3f); CHECK(std::fabs(v.get("master") - 6.f) < 1e-3f);
      CHECK(v.get("boost") == 1.f && v.get("valve") == 1.f); CHECK(std::fabs(v.get("input") - 6.f) < 0.01f); CHECK(std::fabs(v.get("output") + 3.f) < 0.01f); CHECK(v.get("gate") == -70.f);
      ValoriaPedal w; w.set("gain", 9.f); w.set("mode", 2); w.refreshEngine(); CHECK(std::fabs(w.engineRef().gain.load() - 0.9f) < 1e-4f); CHECK(w.engineRef().mode.load() == 2); }
    // 14) SUSTAIN em modo INFINITE (padrao): segura a nota SEM pedal
    { SustainPedal sp; CHECK(sp.get("mode") == 2.f); auto b = makeBoard(true); sus(*b).set("comp", 0); val(*b).bypass = true; auto y = run(*b, 4.0, 0.3); sus(*b).bypass = true; auto bp = makeBoard(true); sus(*bp).bypass = true; val(*bp).bypass = true; auto z = run(*bp, 4.0, 0.3);
      std::printf("nota em 2-3 s sem pedal: INFINITE SUSTAIN %.1f dBFS | contornado %.1f dBFS\n", dbf(rms(y, 2, 3)), dbf(rms(z, 2, 3))); CHECK(dbf(rms(y, 2, 3)) > dbf(rms(z, 2, 3)) + 30.0); }
    // 15) VALORIA: cada controle muda o SOM (nivel ou timbre). Sinal: palhetada de acorde de guitarra; compara com o ajuste padrao
    { auto render = [&](const std::function<void(ValoriaPedal&)>& cfg, double& centroid) { ValoriaPedal v; v.prepare(FS, 256); v.set("mode", 2); cfg(v); std::vector<float> out; std::vector<float> l(256), r(256);
          for (int blk = 0; blk < (int) (2.0 * FS / 256); ++blk) { for (int i = 0; i < 256; ++i) { const double t = (blk * 256 + i) / FS; const float x = (float) (0.15 * std::exp(-t * 2.0) * (std::sin(2 * M_PI * 196 * t) + 0.6 * std::sin(2 * M_PI * 392 * t) + 0.4 * std::sin(2 * M_PI * 587 * t) + 0.3 * std::sin(2 * M_PI * 1175 * t))); l[(size_t) i] = r[(size_t) i] = x; }
              v.process(l.data(), r.data(), 256); out.insert(out.end(), l.begin(), l.end()); }
          double e = 0, d = 0; for (size_t i = (size_t) (0.1 * FS); i < out.size(); ++i) { e += (double) out[i] * out[i]; if (i > 0) d += (double) (out[i] - out[i - 1]) * (out[i] - out[i - 1]); } centroid = std::sqrt(d / std::max(e, 1e-12)); return std::sqrt(e / (double) out.size()); };
      double c0; const double r0 = render([](ValoriaPedal&) {}, c0);
      struct T { const char* name; std::function<void(ValoriaPedal&)> f; };
      const T tests[] = { { "boost", [](ValoriaPedal& v) { v.set("boost", 1); } }, { "valve", [](ValoriaPedal& v) { v.set("valve", 1); } }, { "mode 0", [](ValoriaPedal& v) { v.set("mode", 0); } }, { "mode 4", [](ValoriaPedal& v) { v.set("mode", 4); } },
          { "gain 9", [](ValoriaPedal& v) { v.set("gain", 9); } }, { "bass 10", [](ValoriaPedal& v) { v.set("bass", 10); } }, { "mid 0", [](ValoriaPedal& v) { v.set("mid", 0); } }, { "treble 10", [](ValoriaPedal& v) { v.set("treble", 10); } },
          { "presence 10", [](ValoriaPedal& v) { v.set("presence", 10); } }, { "resonance 10", [](ValoriaPedal& v) { v.set("resonance", 10); } }, { "master 8", [](ValoriaPedal& v) { v.set("master", 8); } },
          { "input +9", [](ValoriaPedal& v) { v.set("input", 9); } }, { "output -9", [](ValoriaPedal& v) { v.set("output", -9); } }, { "preamp 9", [](ValoriaPedal& v) { v.set("preamp", 9); } }, { "saturation 9", [](ValoriaPedal& v) { v.set("saturation", 9); } } };
      for (const auto& t : tests) { double c; const double rr = render(t.f, c); const double dB = dbf(rr / r0), dc = 100.0 * (c / c0 - 1.0); std::printf("VALORIA %-13s: nivel %+5.1f dB | brilho %+5.1f %%\n", t.name, dB, dc);
          CHECK(std::fabs(dB) > 0.3 || std::fabs(dc) > 2.0); } }
    // 16) VALORIA -> SUSTAIN(INFINITE): o nivelador automatico do SUSTAIN anula mudancas de VOLUME do VALORIA (SAIDA/ENTRADA/PRE-AMP); o timbre (SATURACAO, GATE) continua passando
    { auto lvl = [&](const char* id, float v) { auto b = makeBoard(false); sus(*b).set("comp", 0); val(*b).set("mode", 2); if (id) val(*b).set(id, v); auto y = run(*b, 4.0, 0.3); return dbf(rms(y, 2, 3)); };
      const double base = lvl(nullptr, 0), o = lvl("output", -9.f) - base, in = lvl("input", 9.f) - base, pa = lvl("preamp", 9.f) - base, m = lvl("master", 8.f) - base;
      std::printf("VALORIA->SUSTAIN INFINITE (nivel apos o nivelador): SAIDA -9 dB => %+.1f dB | ENTRADA +9 dB => %+.1f | PRE-AMP 9 => %+.1f | MASTER 8 => %+.1f\n", o, in, pa, m); CHECK(std::fabs(o) < 3.0); }
    // 17) (diagnostico) VALORIA: espectro por banda (dB rel. a 1-2 kHz) com um ACORDE de guitarra (E5 + 2 harmonicos fortes), padrao antigo x fabrica v2
    { struct P { float pres, tre, res, mid, gn, bs, sat, pre; };
      auto bands = [&](int mode, const P& q, double* out) { ValoriaPedal v; v.prepare(FS, 256); v.set("mode", (float) mode); v.set("presence", q.pres); v.set("treble", q.tre); v.set("resonance", q.res); v.set("mid", q.mid); v.set("gain", q.gn); v.set("bass", q.bs); v.set("saturation", q.sat); v.set("preamp", q.pre); v.set("gate", -90.f);
          const int N = (int) (2 * FS); std::vector<float> y; std::vector<float> l(256), r(256); const double f0[] = { 82.4, 123.5, 164.8, 247.0, 329.6 };
          for (int blk = 0; blk < N / 256; ++blk) { for (int i = 0; i < 256; ++i) { const double t = (blk * 256 + i) / FS; double x = 0; for (double f : f0) for (int h = 1; h <= 8; ++h) x += std::sin(2 * M_PI * f * h * t) / (double) h; l[(size_t) i] = r[(size_t) i] = (float) (0.05 * x); }
              v.process(l.data(), r.data(), 256); y.insert(y.end(), l.begin(), l.end()); }
          const double edges[7] = { 100, 250, 500, 1000, 2000, 4000, 8000 };
          for (int k = 0; k < 6; ++k) { double e = 0; for (double f = edges[k]; f < edges[k + 1]; f *= 1.03) { double re = 0, im = 0; for (size_t i = (size_t) (0.5 * FS); i < y.size(); ++i) { const double ph = 2 * M_PI * f * (double) i / FS; re += y[i] * std::cos(ph); im += y[i] * std::sin(ph); } e += re * re + im * im; } out[k] = e; }
          const double ref = out[3]; for (int k = 0; k < 6; ++k) out[k] = 10 * std::log10(out[k] / ref + 1e-12); };
      const P old{ 5, 5, 5, 5, 3, 5, 5, 5 };
      { const char* nm[] = { "padrao", "+gain6.5", "+pres7.6", "+treb6.6", "+mid5.6", "+bass4.8", "+sat6.2", "+pre5.5", "+res3.8" }; P q = old; const P steps[] = { old, {}, {}, {}, {}, {}, {}, {}, {} };
        for (int k = 0; k < 9; ++k) { if (k == 1) q.gn = 6.5f; if (k == 2) q.pres = 7.6f; if (k == 3) q.tre = 6.6f; if (k == 4) q.mid = 5.6f; if (k == 5) q.bs = 4.8f; if (k == 6) q.sat = 6.2f; if (k == 7) q.pre = 5.5f; if (k == 8) q.res = 3.8f; (void) steps; double o[6]; bands(3, q, o); std::printf("DIAG modo 3 acumulado %-10s: 100-250 %+5.1f | 250-500 %+5.1f | 500-1k %+5.1f | 2-4k %+5.1f | 4-8k %+5.1f\n", nm[k], o[0], o[1], o[2], o[4], o[5]); } }
      for (int m = 0; m < 5; ++m) { const auto pr = valoria::defaultPresets()[(size_t) m]; const P nw{ pr.presence * 10, pr.treble * 10, pr.resonance * 10, pr.mid * 10, pr.gain * 10, pr.bass * 10, pr.saturation * 10, pr.preamp * 10 }; double o[6], n[6]; bands(m, old, o); bands(m, nw, n);
          std::printf("VALORIA modo %d antigo: 100-250 %+5.1f | 250-500 %+5.1f | 500-1k %+5.1f | 2-4k %+5.1f | 4-8k %+5.1f   ||  v2: %+5.1f %+5.1f %+5.1f %+5.1f %+5.1f\n", m, o[0], o[1], o[2], o[4], o[5], n[0], n[1], n[2], n[4], n[5]); } }
    // 18) NOISE GATE na cadeia (depois do VALORIA): chiado entre as notas cai muito; a nota tocada passa sem perder nivel
    { auto b = std::make_unique<Board>(); b->prepare(FS, 256); b->insert(0, std::make_unique<ValoriaPedal>()); b->insert(1, std::make_unique<GatePedal>()); auto& v = val(*b); v.set("mode", 3); v.set("gain", 7);
      auto& gt = *b->pedal(1); gt.set("threshold", -16.f); gt.set("hysteresis", 3.f); gt.set("range", 60.f); gt.set("release", 80.f); gt.set("hold", 40.f);
      auto go = [&](bool gateOn) { gt.bypass = !gateOn; std::vector<float> out; std::vector<float> l(256), r(256); std::uint32_t sd = 5;
          for (int blk = 0; blk < (int) (3.0 * FS / 256); ++blk) { for (int i = 0; i < 256; ++i) { const double t = (blk * 256 + i) / FS; sd = sd * 1664525u + 1013904223u; const float w = ((sd >> 9) / 8388608.f - 1.f); double x = 0.0002 * w; if (t < 1.0) x += 0.25 * std::exp(-t * 3.0) * (std::sin(2 * M_PI * 196 * t) + 0.5 * std::sin(2 * M_PI * 392 * t)); l[(size_t) i] = r[(size_t) i] = (float) x; }
              b->process(l.data(), r.data(), 256); out.insert(out.end(), l.begin(), l.end()); } return out; };
      auto yOn = go(true), yOff = go(false); const double hissOn = dbf(rms(yOn, 2.0, 3.0)), hissOff = dbf(rms(yOff, 2.0, 3.0)), noteOn = dbf(rms(yOn, 0.1, 0.4)), noteOff = dbf(rms(yOff, 0.1, 0.4));
      std::printf("PRECISION GATE depois do VALORIA: chiado entre notas %.1f dBFS (sem gate %.1f) | nota %.1f dBFS (sem gate %.1f)\n", hissOn, hissOff, noteOn, noteOff); CHECK(hissOn < hissOff - 25.0); CHECK(std::fabs(noteOn - noteOff) < 1.5); }
    // 19) MORPH-EQ na cadeia: banda de +12 dB em 1 kHz muda o nivel de um seno de 1 kHz; parametros salvos e restaurados no estado
    { auto b = std::make_unique<Board>(); b->prepare(FS, 256); b->insert(0, std::make_unique<EqPedal>()); auto& e = *b->pedal(0); CHECK(e.numParams() > 70);
      auto lvl = [&](float g) { e.set("b3_gain", g); e.set("b3_freq", 1000.f); e.set("b3_q", 2.f); std::vector<float> l(256), r(256); double acc = 0; for (int blk = 0; blk < (int) (0.8 * FS / 256); ++blk) { for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = (float) (0.05 * std::sin(2 * M_PI * 1000.0 * (blk * 256 + i) / FS)); b->process(l.data(), r.data(), 256); if (blk > 80) for (float v : l) acc += (double) v * v; } return acc; };
      const double a0 = lvl(0.f), a12 = lvl(12.f); std::printf("MORPH-EQ na cadeia: +12 dB em 1 kHz => %+.1f dB\n", 10 * std::log10(a12 / a0)); CHECK(std::fabs(10 * std::log10(a12 / a0) - 12.0) < 1.0);
      { auto& ep = static_cast<EqPedal&>(e); auto pr = ep.toEq(); CHECK(std::fabs(pr.band[2].gainDb - 12.f) < 1e-4f && std::fabs(pr.band[2].q - 2.f) < 1e-4f); pr.band[4].gainDb = -7.f; pr.hpfOn = true; pr.hpfHz = 90.f; ep.fromEq(pr); CHECK(ep.get("b5_gain") == -7.f && ep.get("hpfon") == 1.f && std::fabs(ep.get("hpf") - 90.f) < 1e-3f); }
      e.set("formant", 5.f); e.set("b5_dyn", 1.f); const auto text = saveState(*b)->toString(); Board c; c.prepare(FS, 256); auto parsed = juce::parseXML(text); CHECK(parsed != nullptr && loadState(c, *parsed)); CHECK(c.pedal(0) && c.pedal(0)->get("formant") == 5.f && c.pedal(0)->get("b5_dyn") == 1.f && c.pedal(0)->get("b3_gain") == 12.f); }
    // 20) VALVE ARCHITECT na cadeia: mudanca de parametro e aplicada pela thread de fundo (sem travar o audio), saida finita, estado salvo e restaurado
    { auto b = std::make_unique<Board>(); b->prepare(FS, 256); b->insert(0, std::make_unique<ValvePedal>()); auto& v = *b->pedal(0); CHECK(v.numParams() > 90 && std::string(v.id()) == "valve");
      auto run = [&](double secs) { std::vector<float> l(256), r(256); double acc = 0, pk = 0; bool finite = true; for (int blk = 0; blk < (int) (secs * FS / 256); ++blk) { for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = (float) (0.1 * std::sin(2 * M_PI * 220.0 * (blk * 256 + i) / FS)); b->process(l.data(), r.data(), 256);
            for (int i = 0; i < 256; ++i) { if (!std::isfinite(l[(size_t) i])) finite = false; if (blk > 20) { acc += (double) l[(size_t) i] * l[(size_t) i]; pk = std::max(pk, (double) std::fabs(l[(size_t) i])); } } } CHECK(finite); return std::sqrt(acc); };
      auto waitApplied = [&] { std::this_thread::sleep_for(std::chrono::milliseconds(400)); };
      v.set("channel", 0.f); waitApplied(); const double pure = run(0.6); v.set("channel", 4.f); v.set("gain", 30.f); waitApplied(); const double ext = run(0.6);
      std::printf("VALVE ARCHITECT na cadeia: PURE %.2f -> EXTREME gain 30 %.2f (soma RMS)\n", pure, ext); CHECK(pure > 0.1 && ext > 0.1 && std::fabs(pure - ext) > 0.05 * pure);
      auto& vp = static_cast<ValvePedal&>(v); auto pr = vp.toParams(); CHECK(pr.channel == valve::Channel::Extreme && std::fabs(pr.gainDb - 30.f) < 1e-4f); pr.stage[2].tube = valve::TubeType::T12AU7; pr.stage[2].bias = 2.25; pr.oversampling = 8; pr.quality = valve::Quality::Studio; pr.freqSat = true; vp.fromParams(pr);
      CHECK(v.get("v3_tube") == 2.f && std::fabs(v.get("v3_bias") - 2.25f) < 1e-5f && v.get("os") == 3.f && v.get("quality") == 2.f && v.get("fsat") == 1.f); waitApplied(); run(0.3);
      const auto text = saveState(*b)->toString(); Board c; c.prepare(FS, 256); auto parsed = juce::parseXML(text); CHECK(parsed != nullptr && loadState(c, *parsed)); CHECK(c.pedal(0) && c.pedal(0)->get("v3_tube") == 2.f && c.pedal(0)->get("channel") == 4.f && c.pedal(0)->get("os") == 3.f); }
    // 21) VALVE ARCHITECT BASS na cadeia: modo/ganho aplicados pela thread de fundo, saida finita, estado salvo e restaurado
    { auto b = std::make_unique<Board>(); b->prepare(FS, 256); b->insert(0, std::make_unique<BassPedal>()); auto& v = *b->pedal(0); CHECK(v.numParams() == 90 && std::string(v.id()) == "bass");
      auto run = [&](double secs) { std::vector<float> l(256), r(256); double acc = 0; bool finite = true; for (int blk = 0; blk < (int) (secs * FS / 256); ++blk) { for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = (float) (0.1 * std::sin(2 * M_PI * 110.0 * (blk * 256 + i) / FS)); b->process(l.data(), r.data(), 256); for (int i = 0; i < 256; ++i) { if (!std::isfinite(l[(size_t) i])) finite = false; if (blk > 20) acc += (double) l[(size_t) i] * l[(size_t) i]; } } CHECK(finite); return std::sqrt(acc); };
      auto waitApplied = [&] { std::this_thread::sleep_for(std::chrono::milliseconds(400)); };
      v.set("mode", 0.f); v.set("clean", 0.f); v.set("dicab", 0.f); waitApplied(); const double pure = run(0.6); v.set("mode", 5.f); v.set("gain", 20.f); waitApplied(); const double drv = run(0.6);
      std::printf("VALVE ARCHITECT BASS na cadeia: PURE %.2f -> DRIVE gain 20 %.2f (soma RMS)\n", pure, drv); CHECK(pure > 0.1 && drv > 0.1 && std::fabs(pure - drv) > 0.05 * pure);
      auto& bp = static_cast<BassPedal&>(v); auto pr = bp.toParams(); CHECK(pr.mode == bass::Mode::Drive && std::fabs(pr.gainDb - 20.f) < 1e-4f); pr.stage[2].tube = valve::TubeType::T6SN7; pr.stage[2].bias = 2.5; pr.oversampling = 8; pr.cabinet = 3; bp.fromParams(pr);
      CHECK(v.get("v3_tube") == 4.f && std::fabs(v.get("v3_bias") - 2.5f) < 1e-5f && v.get("os") == 3.f && v.get("cabinet") == 3.f); waitApplied(); run(0.3);
      const auto text = saveState(*b)->toString(); Board c; c.prepare(FS, 256); auto parsed = juce::parseXML(text); CHECK(parsed != nullptr && loadState(c, *parsed)); CHECK(c.pedal(0) && c.pedal(0)->get("v3_tube") == 4.f && c.pedal(0)->get("mode") == 5.f && c.pedal(0)->get("cabinet") == 3.f); }
    // 22) VALVE ARCHITECT VOCAL na cadeia: parametros, take gravado e reproduzido NO INICIO do modulo (substitui o sinal que chega), estado/instancias
    { const std::string base = (std::filesystem::temp_directory_path() / "pb_vocal_test").string(); std::error_code ec; std::filesystem::remove_all(base, ec);
      auto b = std::make_unique<Board>(); b->prepare(FS, 256); auto vp = std::make_unique<VocalPedal>(); vp->setStorageBase(base); b->insert(0, std::move(vp)); auto& v = *b->pedal(0); auto& vpd = static_cast<VocalPedal&>(v); CHECK(v.numParams() == 99 && std::string(v.id()) == "vocal");
      CHECK(std::fabs(v.get("hpf") - 20.f) < 1e-4f && v.get("headroom") == 6.f && v.get("wet_mix") == 100.f && v.get("even_harmonics") == 50.f);
      auto blk = [&](const std::vector<float>& in, size_t at, std::vector<float>& out) { std::vector<float> l(256), r(256); for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = in[at + (size_t) i]; b->process(l.data(), r.data(), 256); out.insert(out.end(), l.begin(), l.end()); };
      std::vector<float> mic((size_t) (FS * 2)); for (size_t i = 0; i < mic.size(); ++i) mic[i] = (float) (0.2 * std::sin(2 * M_PI * 300.0 * (double) i / FS)); auto& rec = vpd.channel().rec; CHECK(rec.record()); std::vector<float> o1; for (size_t at = 0; at + 256 <= mic.size(); at += 256) { blk(mic, at, o1); if ((at / 256) % 20 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
      rec.stopRecording(); for (int i = 0; i < 200 && !rec.hasTake(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5)); CHECK(rec.hasTake() && rec.current().frames >= mic.size() - 256);
      // reproduz: o microfone (ruido) e ignorado; a saida segue o take (300 Hz) mesmo com outro sinal na entrada
      CHECK(rec.play()); std::this_thread::sleep_for(std::chrono::milliseconds(150)); std::vector<float> noise((size_t) FS); std::mt19937 rng(4); std::normal_distribution<float> nd(0.f, 0.3f); for (auto& x : noise) x = nd(rng); std::vector<float> o2; for (size_t at = 0; at + 256 <= noise.size() / 2; at += 256) { blk(noise, at, o2); if ((at / 256) % 8 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(3)); }
      double re = 0, im = 0, tot = 0; for (size_t i = 12000; i < o2.size(); ++i) { re += o2[i] * std::sin(2 * M_PI * 300.0 * (double) i / FS); im += o2[i] * std::cos(2 * M_PI * 300.0 * (double) i / FS); tot += (double) o2[i] * o2[i]; } const double frac = (re * re + im * im) * 2.0 / ((double) (o2.size() - 12000) * tot);
      std::printf("VALVE ARCHITECT VOCAL na cadeia: take de 300 Hz tocado com ruido na entrada: fracao da energia em 300 Hz = %.3f (1.0 = so o take) ; fonte TAKE = %d\n", frac, (int) rec.sourceIsTake()); CHECK(frac > 0.9 && rec.sourceIsTake()); rec.stop();
      v.set("deesser_amount", 40.f); v.set("v2_tube", 6.f); v.set("v2_bias", 2.2f); v.set("os", 3.f); auto pr = vpd.toParams(); CHECK(std::fabs(pr.deesser - 0.4f) < 1e-5f && pr.stage[1].tube == valve::TubeType::EF86 && pr.oversampling == 8); std::this_thread::sleep_for(std::chrono::milliseconds(400));
      const auto text = saveState(*b)->toString(); Board c; c.prepare(FS, 256); auto parsed = juce::parseXML(text); CHECK(parsed != nullptr && loadState(c, *parsed)); CHECK(c.pedal(0) && c.pedal(0)->get("v2_tube") == 6.f && c.pedal(0)->get("deesser_amount") == 40.f);
      auto* c0 = static_cast<VocalPedal*>(c.pedal(0)); CHECK(c0 && c0->instance() == vpd.instance()); auto o = std::make_unique<VocalPedal>(); CHECK(o->instance() != vpd.instance()); std::filesystem::remove_all(base, ec); }
    // 23) PRISM na cadeia: parametros, ida e volta (inclui vozes e bandas), estereo real, take DRY gravado e reproduzido NO INICIO do modulo, estado/instancias
    { const std::string base = (std::filesystem::temp_directory_path() / "pb_prism_test").string(); std::error_code ec; std::filesystem::remove_all(base, ec);
      auto b = std::make_unique<Board>(); b->prepare(FS, 256); auto pp = std::make_unique<PrismPedal>(); pp->setStorageBase(base); b->insert(0, std::move(pp)); auto& v = *b->pedal(0); auto& ppd = static_cast<PrismPedal&>(v);
      std::printf("PRISM: %d parametros\n", v.numParams()); CHECK(v.numParams() == 240); CHECK(std::string(v.id()) == "prism" && v.get("mix") == 35.f && v.get("mode") == 4.f);
      v.set("rate", 2.f); v.set("depth", 70.f); v.set("mode", 11.f); v.set("voices", 8.f); v.set("split", 1.f); v.set("band_mid_depth", 80.f); v.set("v5_pan", -45.f); v.set("v5_wave", 3.f); v.set("v2_solo", 1.f); v.set("os", 2.f); v.set("b_mix", 60.f);
      auto pr = ppd.toParams(); CHECK(std::fabs(pr.rate - 2.f) < 1e-5f && std::fabs(pr.depth - 0.7f) < 1e-5f && pr.mode == prism::Mode::Prism && pr.voices == 8 && pr.split && std::fabs(pr.bandDepth[1] - 0.8f) < 1e-5f && std::fabs(pr.voice[4].pan + 0.45f) < 1e-5f && pr.voice[4].wave == 3 && pr.voice[1].solo && pr.oversampling == 4 && std::fabs(pr.bMix - 0.6f) < 1e-5f);
      { PrismPedal q; q.fromParams(pr); CHECK(std::fabs(q.get("depth") - 70.f) < 1e-3f && q.get("mode") == 11.f && q.get("v5_wave") == 3.f && q.get("os") == 2.f); auto p2 = q.toParams(); CHECK(std::memcmp(&p2.voice[4], &pr.voice[4], sizeof(prism::VoiceCfg)) == 0); }
      v.set("mode", 2.f); v.set("split", 0.f); v.set("mix", 100.f); v.set("depth", 0.f); v.set("voices", 3.f); v.set("v2_solo", 0.f); std::this_thread::sleep_for(std::chrono::milliseconds(600));
      auto blk = [&](const std::vector<float>& in, size_t at, std::vector<float>& oL, std::vector<float>& oR) { std::vector<float> l(256), r(256); for (int i = 0; i < 256; ++i) l[(size_t) i] = r[(size_t) i] = in[at + (size_t) i]; b->process(l.data(), r.data(), 256); oL.insert(oL.end(), l.begin(), l.end()); oR.insert(oR.end(), r.begin(), r.end()); };
      std::vector<float> sig((size_t) (FS * 1.5)); for (size_t i = 0; i < sig.size(); ++i) sig[i] = (float) (0.3 * std::sin(2 * M_PI * 300.0 * (double) i / FS)); std::vector<float> aL, aR; for (size_t at = 0; at + 256 <= sig.size(); at += 256) blk(sig, at, aL, aR);
      double dL = 0, nL = 0; for (size_t i = 20000; i < aL.size(); ++i) { dL += std::fabs(aL[i] - aR[i]); nL += std::fabs(aL[i]); } std::printf("PRISM Crystal (entrada mono): diferenca media L-R / nivel = %.3f (estereo real se > 0.05)\n", dL / nL); CHECK(nL > 100 && dL / nL > 0.05);
      bool fin = true; for (auto x : aL) fin = fin && std::isfinite(x); CHECK(fin);
      // grava DRY (entrada) e reproduz: a entrada ao vivo (ruido) e substituida pelo take
      b->guard.enabled = false; auto& ch = ppd.channel(); ch.recSrc = (int) prism::RecSource::Dry; CHECK(ch.record(true)); std::vector<float> o1L, o1R; for (size_t at = 0; at + 256 <= sig.size(); at += 256) { blk(sig, at, o1L, o1R); if ((at / 256) % 20 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
      ch.stopRecording(); for (int i = 0; i < 300 && !ch.dry.hasTake(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5)); CHECK(ch.dry.hasTake() && ch.dry.current().frames >= sig.size() - 512);
      CHECK(ch.play()); std::this_thread::sleep_for(std::chrono::milliseconds(150)); std::vector<float> noise((size_t) FS); std::mt19937 rng(4); std::normal_distribution<float> nd(0.f, 0.3f); for (auto& x : noise) x = nd(rng); std::vector<float> o2L, o2R; for (size_t at = 0; at + 256 <= noise.size() / 2; at += 256) { blk(noise, at, o2L, o2R); if ((at / 256) % 8 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
      double re = 0, im = 0, tot = 0; for (size_t i = 12000; i < o2L.size(); ++i) { re += o2L[i] * std::sin(2 * M_PI * 300.0 * (double) i / FS); im += o2L[i] * std::cos(2 * M_PI * 300.0 * (double) i / FS); tot += (double) o2L[i] * o2L[i]; } const double frac = (re * re + im * im) * 2.0 / ((double) (o2L.size() - 12000) * tot);
      std::printf("PRISM na cadeia: take DRY de 300 Hz tocado com ruido na entrada: fracao da energia em 300 Hz = %.3f (1.0 = so o take)\n", frac); CHECK(frac > 0.9); ch.stop();
      const auto text = saveState(*b)->toString(); Board c; c.prepare(FS, 256); auto parsed = juce::parseXML(text); CHECK(parsed != nullptr && loadState(c, *parsed)); CHECK(c.pedal(0) && c.pedal(0)->get("mode") == 2.f && c.pedal(0)->get("v5_pan") == -45.f && c.pedal(0)->get("mix") == 100.f);
      auto* c0 = static_cast<PrismPedal*>(c.pedal(0)); CHECK(c0 && c0->instance() == ppd.instance()); auto o = std::make_unique<PrismPedal>(); CHECK(o->instance() != ppd.instance()); std::filesystem::remove_all(base, ec); }
    // 24) AETHER na cadeia: parametros (tabela unica), reverb estereo, bypass PROPRIO (trails), gravador vivo contornado, estado (snapshot B, IR, instancia)
    { const std::string base = (std::filesystem::temp_directory_path() / "pb_aether_test").string(); std::error_code ec; std::filesystem::remove_all(base, ec);
      auto b = std::make_unique<Board>(); b->prepare(FS, 256); auto ap = std::make_unique<AetherPedal>(); ap->setStorageBase(base); b->insert(0, std::move(ap)); auto& v = *b->pedal(0); auto& apd = static_cast<AetherPedal&>(v);
      std::printf("AETHER: %d parametros\n", v.numParams()); CHECK(v.numParams() == aether::kNumParams && std::string(v.id()) == "aether" && v.handlesBypass()); CHECK(v.get("mix") == 25.f && v.get("a_mode") == 4.f && v.get("b_mode") == 10.f && v.get("os") == 1.f);
      v.set("mix", 100.f); v.set("a_early", 0.f); v.set("a_decay", 2.0f); v.set("b_on", 0.f); v.set("trails", 1.f); std::this_thread::sleep_for(std::chrono::milliseconds(300)); apd.channel().eng.waitIdle();
      auto blk2 = [&](const std::vector<float>& in, std::vector<float>& oL, std::vector<float>& oR) { for (size_t at = 0; at + 256 <= in.size(); at += 256) { std::vector<float> l(in.begin() + (long) at, in.begin() + (long) at + 256), r = l; b->process(l.data(), r.data(), 256); oL.insert(oL.end(), l.begin(), l.end()); oR.insert(oR.end(), r.begin(), r.end()); if ((at / 256) % 8 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1)); } };
      std::vector<float> z((size_t) (1.0 * FS), 0.f), imp((size_t) (1.0 * FS), 0.f); imp[10] = 1.f; std::vector<float> oL, oR; blk2(z, oL, oR); oL.clear(); oR.clear(); blk2(imp, oL, oR); double e = 0, d = 0; for (size_t i = 8000; i < oL.size(); ++i) { e += std::fabs(oL[i]); d += std::fabs(oL[i] - oR[i]); } std::printf("AETHER na cadeia: cauda do impulso (soma |L| apos 0,17 s) %.3f ; diferenca L-R %.3f\n", e, d); CHECK(e > 0.5 && d > 0.05);
      // trails: sinal -> bypass -> a cauda continua; sem trails some
      for (int tr = 1; tr >= 0; --tr) { v.set("trails", (float) tr); v.set("a_decay", 3.f); std::this_thread::sleep_for(std::chrono::milliseconds(120)); v.bypass = false; auto nz = std::vector<float>((size_t) (1.5 * FS), 0.f); std::mt19937 g(3); std::normal_distribution<float> nd(0.f, 0.3f); for (auto& x : nz) x = nd(g); std::vector<float> a1, a2; blk2(nz, a1, a2); v.bypass = true; std::vector<float> t1, t2; blk2(std::vector<float>((size_t) (2.0 * FS), 0.f), t1, t2); const double tail = rms(t1, 0.5, 1.5); std::printf("AETHER bypass trails=%d: cauda RMS (0,5-1,5 s apos o bypass) %.2e  [max |saida| com sinal %.3f, 0-0,3 s apos o bypass %.3f]\n", tr, tail, (double) *std::max_element(a1.begin(), a1.end()), rms(t1, 0.0, 0.3)); if (tr) CHECK(tail > 1e-3); else CHECK(tail < 1e-4); }
      v.bypass = false; v.set("trails", 1.f);
      // gravador vivo com o pedal contornado: REC DRY avanca mesmo em bypass
      { auto& ch = apd.channel(); ch.recSrc = (int) aether::RecSource::Dry; v.bypass = true; CHECK(ch.record()); std::vector<float> nz((size_t) (1.0 * FS), 0.1f), o1, o2; blk2(nz, o1, o2); ch.stopRecording(); for (int i = 0; i < 200 && !ch.dry.hasTake(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5)); std::printf("AETHER gravador em bypass: take DRY com %llu frames (esperado ~%zu)\n", (unsigned long long) ch.dry.current().frames, nz.size()); CHECK(ch.dry.hasTake() && ch.dry.current().frames + 600 >= nz.size()); v.bypass = false; }
      // estado: parametros, snapshot B, IR e id da instancia
      v.set("a_mode", 5.f); v.set("a_decay", 7.5f); aether::Params bb; bb.set(aether::mix, 77.f); bb.set(aether::a_mode, 13.f); apd.setMorph(bb); apd.setIrPath(0, "/tmp/a|b%c.wav"); const auto text = saveState(*b)->toString(); Board c; c.prepare(FS, 256); auto parsed = juce::parseXML(text); CHECK(parsed != nullptr && loadState(c, *parsed)); auto* c0 = static_cast<AetherPedal*>(c.pedal(0)); CHECK(c0 && c0->get("a_mode") == 5.f && std::fabs(c0->get("a_decay") - 7.5f) < 1e-4f && c0->instance() == apd.instance()); const auto cb = c0->morph(); CHECK(std::fabs(cb[aether::mix] - 77.f) < 1e-3f && cb[aether::a_mode] == 13.f && c0->irPath(0) == "/tmp/a|b%c.wav");
      auto o = std::make_unique<AetherPedal>(); CHECK(o->instance() != apd.instance()); std::filesystem::remove_all(base, ec); }
    // musica de referencia NUNCA passa pela cadeia; ligar o loop tocando nao pode parar nem perder a musica
    { namespace fs = std::filesystem; const std::string base = (fs::temp_directory_path() / "pb_ref_test").string(); std::error_code ec; fs::remove_all(base, ec); fs::create_directories(base, ec);
      const std::string wavp = base + "/musica.wav"; { FILE* f = std::fopen(wavp.c_str(), "wb"); const int sr = 48000, n = sr * 20; unsigned char h[44]; prismrec::wav::header(h, sr, 2, (uint64_t) n); std::fwrite(h, 1, 44, f);
        for (int i = 0; i < n; ++i) { const float v = 0.3f * std::sin(0.05f * (float) i), fr[2] = { v, v }; std::fwrite(fr, 4, 2, f); } std::fclose(f); }
      Board b; b.prepare(FS, 256); CHECK(b.prepareRecorder(juce::String(base + "/rec")));
      CHECK(b.recDry.importWav(wavp, "Ref: musica")); b.recDry.selectTake(b.recDry.takes().back().id); b.playMode = (int) Board::PlayMode::DryThroughChain;
      CHECK(b.play()); CHECK(b.playMode.load() == (int) Board::PlayMode::WetAsRecorded);            // referencia: forcada para "como esta", mesmo com o modo DRY
      bool wetHas = false; for (auto& t : b.recWet.takes()) wetHas = wetHas || t.name == "Ref: musica"; CHECK(wetHas);
      auto run = [&](int ms, float& peak) { peak = 0.f; std::vector<float> l(256, 0.f), r(256, 0.f); for (int k = 0; k < ms / 5; ++k) { std::fill(l.begin(), l.end(), 0.f); std::fill(r.begin(), r.end(), 0.f); b.process(l.data(), r.data(), 256); for (float x : l) peak = std::max(peak, std::fabs(x)); std::this_thread::sleep_for(std::chrono::milliseconds(5)); } };
      float pk = 0.f; run(1500, pk); CHECK(pk > 0.2f); const auto p1 = b.active().positionFrames(); CHECK(p1 > 20000);
      b.setLoop(true); run(300, pk); CHECK(b.active().getState() == prismrec::State::Play); CHECK(pk > 0.2f); CHECK(b.active().positionFrames() + 4000 >= p1);   // continua tocando, sem voltar ao comeco
      run(500, pk); CHECK(pk > 0.2f); b.pausePlay(); CHECK(b.play()); run(300, pk); CHECK(pk > 0.2f);                                              // pause/play com loop ligado
      b.stopPlay(); CHECK(b.play()); run(300, pk); CHECK(pk > 0.2f); b.setLoop(false); run(300, pk); CHECK(pk > 0.2f && b.active().getState() == prismrec::State::Play);
      fs::remove_all(base, ec); }
    {   // regra de ligacao: cabecote -> caixa; cabecote nao liga em combo nem em outro cabecote
        using pb::RigKind; using pb::Category;
        CHECK(pb::rigKindOf("ED AUDIO Classic British 30 Valve Series", Category::Amplifiers) == RigKind::Head);
        CHECK(pb::rigKindOf("ED AUDIO Bass Classic 300", Category::Amplifiers) == RigKind::Head);
        CHECK(pb::rigKindOf("ED AUDIO Power EL34", Category::Amplifiers) == RigKind::Head);
        CHECK(pb::rigKindOf("ED AUDIO Mini 1", Category::Amplifiers) == RigKind::Combo);
        CHECK(pb::rigKindOf("ED AUDIO Stage American 40", Category::Amplifiers) == RigKind::Combo);
        CHECK(pb::rigKindOf("ED AUDIO Bass Studio 100", Category::Amplifiers) == RigKind::Combo);
        CHECK(pb::rigKindOf("ED AUDIO Acoustic Natural 30", Category::Amplifiers) == RigKind::Combo);   // Dot confirmou: acusticos sao combos
        CHECK(pb::rigKindOf("ED AUDIO Acoustic Professional 100 Instrument", Category::Amplifiers) == RigKind::Combo);
        CHECK(pb::rigKindOf(juce::String::fromUTF8("ED AUDIO 4\xc3\x9712 Straight").toStdString(), Category::Cabinets) == RigKind::Cabinet);
        CHECK(pb::rigKindOf("ED AUDIO Ceramic Lead 60 Speaker", Category::Speakers) == RigKind::Cabinet);
        CHECK(pb::rigKindOf("PRISM", Category::Modulation) == RigKind::Other);
        const auto H = RigKind::Head, C = RigKind::Combo, X = RigKind::Cabinet, O = RigKind::Other;
        CHECK(pb::rigProblem({ H, X }).isEmpty()); CHECK(pb::rigProblem({ O, H, O, X, O }).isEmpty());   // efeito entre cabecote e caixa: ok (loop de efeitos)
        CHECK(pb::rigProblem({ C }).isEmpty()); CHECK(pb::rigProblem({ C, X }).isEmpty()); CHECK(pb::rigProblem({ H, X, C }).isEmpty());
        CHECK(pb::rigProblem({ H, C }).isNotEmpty()); CHECK(pb::rigProblem({ H, O, C }).isNotEmpty()); CHECK(pb::rigProblem({ H, H }).isNotEmpty());
        CHECK(pb::headWithoutCabinet({ H })); CHECK(!pb::headWithoutCabinet({ H, X })); CHECK(!pb::headWithoutCabinet({ C }));
    }
    std::printf(fails ? "%d falha(s)\n" : "pedalboard: todos os testes passaram\n", fails);
    return fails != 0;
}

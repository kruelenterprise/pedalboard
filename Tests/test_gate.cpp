// Testes do SMART GATE (detector de nivel + tonalidade + LEARN) e, depois da integracao, do VALORIA com GATE/TIGHT.
#include "Board/SmartGate.h"
#include "Board/Effects.h"
#include <cstdio>
#include <chrono>
#include <random>
#include <vector>
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
static const double FS = 48000.0;
static std::mt19937 rng(21); static std::normal_distribution<float> nd(0.f, 1.f);
// ruido (chiado branco + hum 60/120/180 Hz) a `db` dBFS de RMS aproximado e/ou nota E2 (6 harmonicos) com decaimento
static std::vector<float> make(double secs, double noiseDb, bool hum, double noteAmp, double t60, double noteStart = 0.0) {
    const size_t N = (size_t) (secs * FS); std::vector<float> v(N); const double nA = std::pow(10.0, noiseDb / 20.0);
    for (size_t i = 0; i < N; ++i) { const double t = (double) i / FS; double s = 0; if (noteAmp > 0 && t >= noteStart) { const double env = noteAmp * std::exp(-(t - noteStart) * 6.9 / t60); for (int h = 1; h <= 6; ++h) s += env / h * std::sin(2 * M_PI * 82.4 * h * t); }
        double n = 0.6 * nd(rng); if (hum) n += 0.8 * (0.5 * std::sin(2 * M_PI * 60 * t) + 0.25 * std::sin(2 * M_PI * 120 * t) + 0.12 * std::sin(2 * M_PI * 180 * t)); v[i] = (float) (s + nA * n); }
    return v; }
static double rmsDb(const std::vector<float>& v, double t0, double t1) { double s = 0; size_t a = (size_t) (t0 * FS), b = std::min(v.size(), (size_t) (t1 * FS)); for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return 10 * std::log10(s / (double) (b - a) + 1e-20); }
static std::vector<float> gateRun(pb::SmartGate& g, const std::vector<float>& in, std::vector<float>* gains = nullptr) { std::vector<float> o(in.size()); if (gains) gains->assign(in.size(), 1.f); for (size_t i = 0; i < in.size(); ++i) { const float k = g.process(in[i]); o[i] = in[i] * k; if (gains) (*gains)[i] = k; } return o; }
static double openFrac(const std::vector<float>& gains, double t0) { size_t n = 0, c = 0; for (size_t i = (size_t) (t0 * FS); i < gains.size(); ++i) { ++n; if (gains[i] > 0.5f) ++c; } return (double) c / (double) n; }
static double closeTime(const std::vector<float>& gains, double after) { for (size_t i = (size_t) (after * FS); i < gains.size(); ++i) if (gains[i] < 0.5f) return (double) i / FS; return 99.0; }
static void learn(pb::SmartGate& g, const std::vector<float>& noise) { g.learnReq = true; gateRun(g, noise); }

int main() {
    // 0) calibracao do detector de tom: distribuicao da confianca (amostrada a cada 256 amostras) em ruido x nota+ruido
    { auto stat = [&](const std::vector<float>& in, int hum, double& mean, double& mx, double& mn) { pb::SmartGate g; g.prepare(FS); g.hum = hum; g.thresholdDb = -40.f; g.toneHold = 1.f; mean = 0; mx = 0; mn = 1; int n = 0; for (size_t i = 0; i < in.size(); ++i) { g.process(in[i]); if (i > (size_t) FS && i % 256 == 0) { const double c = g.confidence.load(); mean += c; mx = std::max(mx, c); mn = std::min(mn, c); ++n; } } mean /= n; };
      double m, x, n;
      stat(make(10.0, -50, false, 0, 1), 0, m, x, n); std::printf("confianca: so chiado branco: media %.2f max %.2f\n", m, x);
      stat(make(10.0, -50, true, 0, 1), 0, m, x, n); std::printf("confianca: chiado + hum SEM filtro: media %.2f max %.2f\n", m, x);
      stat(make(10.0, -50, true, 0, 1), 2, m, x, n); std::printf("confianca: chiado + hum COM filtro 60 Hz: media %.2f max %.2f\n", m, x);
      for (double snr : { 6.0, 0.0, -3.0, -6.0, -9.0 }) { const double nA = std::pow(10.0, -50 / 20.0); auto in = make(10.0, -50, true, 0, 1); const double noteRms = nA * std::sqrt(0.36 + 0.5 * 0.64 * (0.25 + 0.0625 + 0.0144)) * std::pow(10.0, snr / 20.0); const double unit = std::sqrt(0.5 * (1 + 1 / 4.0 + 1 / 9.0 + 1 / 16.0 + 1 / 25.0 + 1 / 36.0));
        for (size_t i = 0; i < in.size(); ++i) { const double t = (double) i / FS; double sN = 0; for (int h = 1; h <= 6; ++h) sN += std::sin(2 * M_PI * 82.4 * h * t) / h; in[i] += (float) (sN * noteRms / unit); }
        stat(in, 2, m, x, n); std::printf("confianca: nota a %+.0f dB sobre chiado+hum (filtro 60 Hz): media %.2f min %.2f\n", snr, m, n); } }
    // 1) desligado = exatamente 1
    { pb::SmartGate g; g.prepare(FS); auto in = make(1.0, -50, true, 0.3, 3); std::vector<float> gains; gateRun(g, in, &gains); bool one = true; for (float k : gains) one = one && k == 1.f; CHECK(one); }
    // 2) LEARN: mede o chiado+hum e ajusta o limiar; depois o ruido e silenciado
    double learnedDb = 0;
    { pb::SmartGate g; g.prepare(FS); g.hum = 2; auto noise = make(2.0, -50, true, 0, 1); learn(g, noise); learnedDb = g.learnedDb.load();
      std::printf("LEARN (ruido a ~-50 dBFS RMS + hum 60 Hz): estado=%d limiar aprendido = %.1f dB\n", g.learnState.load(), learnedDb); CHECK(g.learnState.load() == 2); CHECK(learnedDb > -45.0 && learnedDb < -30.0);
      g.thresholdDb = (float) learnedDb; g.toneHold = 0.f; auto n2 = make(4.0, -50, true, 0, 1); auto o = gateRun(g, n2); std::printf("  ruido pos-gate (so nivel): %.1f dBFS contra %.1f dBFS sem gate\n", rmsDb(o, 1.5, 4), rmsDb(n2, 1.5, 4)); CHECK(rmsDb(o, 1.5, 4) < rmsDb(n2, 1.5, 4) - 40.0); }
    // 3) LEARN falha se a pessoa tocar durante a medicao
    { pb::SmartGate g; g.prepare(FS); learn(g, make(2.0, -50, true, 0.4, 3)); std::printf("LEARN tocando: estado=%d (3 = falhou)\n", g.learnState.load()); CHECK(g.learnState.load() == 3); }
    // 4) nota decaindo sobre o ruido: TONE HOLD segura o gate aberto alem do gate so por nivel; ruido e hum puros NAO abrem
    { auto sig = make(8.0, -50, true, 0.3, 4.0);
      pb::SmartGate lv; lv.prepare(FS); lv.hum = 2; lv.thresholdDb = (float) learnedDb; lv.toneHold = 0.f; std::vector<float> gl; gateRun(lv, sig, &gl);
      pb::SmartGate tn; tn.prepare(FS); tn.hum = 2; tn.thresholdDb = (float) learnedDb; tn.toneHold = 1.f; std::vector<float> gt; gateRun(tn, sig, &gt);
      const double tl = closeTime(gl, 0.5), tt = closeTime(gt, 0.5); const double noteDb = 20 * std::log10(0.3) - 6.9 * 0 ; (void) noteDb;
      std::printf("nota E2 (T60 4 s) sobre chiado+hum: gate so por NIVEL fecha aos %.2f s | com TONE HOLD 100 %% fecha aos %.2f s\n", tl, tt); CHECK(tt > tl + 0.4);
      // falsos positivos: so ruido+hum, 10 s
      auto noise = make(10.0, -50, true, 0, 1); pb::SmartGate a; a.prepare(FS); a.hum = 2; a.thresholdDb = (float) learnedDb; a.toneHold = 1.f; std::vector<float> ga; gateRun(a, noise, &ga); const double fo = openFrac(ga, 1.0);
      std::printf("so chiado+hum, TONE HOLD 100 %% e HUM 60 Hz: gate aberto em %.2f %% do tempo\n", 100 * fo); CHECK(fo < 0.03);
      pb::SmartGate b; b.prepare(FS); b.hum = 0; b.thresholdDb = (float) learnedDb; b.toneHold = 1.f; std::vector<float> gb; gateRun(b, noise, &gb); std::printf("  idem SEM filtro de hum: aberto em %.1f %% do tempo (o hum engana o detector de tom, por isso existe o HUM)\n", 100 * openFrac(gb, 1.0));
      // so chiado branco (sem hum), HUM off
      auto wn = make(10.0, -50, false, 0, 1); pb::SmartGate c; c.prepare(FS); c.thresholdDb = (float) learnedDb; c.toneHold = 1.f; std::vector<float> gc; gateRun(c, wn, &gc); std::printf("  so chiado branco: aberto em %.2f %%\n", 100 * openFrac(gc, 1.0)); CHECK(openFrac(gc, 1.0) < 0.03); }
    // 5) ataque: nota depois de silencio nao perde o inicio (primeiros 5 ms)
    { pb::SmartGate g; g.prepare(FS); g.hum = 2; g.thresholdDb = (float) learnedDb; g.toneHold = 0.5f; auto in = make(3.0, -50, true, 0.3, 3.0, 2.0); auto o = gateRun(g, in);
      double ei = 0, eo = 0; for (size_t i = (size_t) (2.0 * FS); i < (size_t) (2.005 * FS); ++i) { ei += (double) in[i] * in[i]; eo += (double) o[i] * o[i]; }
      std::printf("ataque: energia preservada nos primeiros 5 ms da nota = %.1f %%\n", 100 * eo / ei); CHECK(eo / ei > 0.7); }
    // 6) custo de CPU e saida finita
    { pb::SmartGate g; g.prepare(FS); g.hum = 2; g.thresholdDb = -40.f; g.toneHold = 1.f; auto in = make(10.0, -50, true, 0.3, 3.0); const auto t0 = std::chrono::steady_clock::now(); auto o = gateRun(g, in); const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
      bool fin = true; for (auto x : o) fin = fin && std::isfinite(x); CHECK(fin); std::printf("CPU do SMART GATE: %.2f %% de um nucleo (10 s de audio em %.3f s)\n", 100 * sec / 10.0, sec); CHECK(sec / 10.0 < 0.20); }   // limite de CPU folgado: na 1a execucao o antivirus do Windows examina o .exe e media 5 % estourava sem defeito real
    // 7) taxas de amostragem diferentes funcionam (44,1 / 96 kHz): ruido+hum fechado, nota aberta
    for (double sr : { 44100.0, 96000.0 }) { pb::SmartGate g; g.prepare(sr); g.hum = 2; g.thresholdDb = -38.f; g.toneHold = 0.5f; const size_t N = (size_t) (4 * sr); double openNote = 0, openNoise = 0; std::vector<float> gains(N);
      for (size_t i = 0; i < N; ++i) { const double t = (double) i / sr; float x = (float) (0.003 * 0.6 * nd(rng) + (t > 2.0 ? 0.3 * std::sin(2 * M_PI * 110 * t) * std::exp(-(t - 2.0) * 1.5) : 0.0)); gains[i] = g.process(x); }
      for (size_t i = (size_t) (1.0 * sr); i < (size_t) (2.0 * sr); ++i) openNoise += gains[i] > 0.5f; for (size_t i = (size_t) (2.1 * sr); i < (size_t) (2.6 * sr); ++i) openNote += gains[i] > 0.5f;
      std::printf("taxa %.0f Hz: ruido aberto %.1f %% | nota aberta %.1f %%\n", sr, 100 * openNoise / sr, 100 * openNote / (0.5 * sr)); CHECK(openNoise / sr < 0.03 && openNote / (0.5 * sr) > 0.95); }
    // 8) VALORIA com SMART GATE: LEARN pelo parametro, ruido calado mesmo no FURY, TONE HOLD, TIGHT
    { auto runP = [&](pb::Pedal& p, const std::vector<float>& in) { auto l = in, r = in; for (size_t at = 0; at + 256 <= l.size(); at += 256) p.process(l.data() + at, r.data() + at, 256); return l; };
      auto mk = [&]() { auto p = std::make_unique<pb::ValoriaPedal>(); p->prepare(FS, 256); p->set("mode", 4); p->set("gain", 10); p->set("preamp", 10); p->set("saturation", 10); p->set("master", 10); p->set("quality", 0); p->set("gate_hum", 2); return p; };
      { auto p = mk(); p->set("gate_learn", 1.f); runP(*p, make(2.2, -50, true, 0, 1)); std::printf("VALORIA LEARN: gate_learn volta a %.0f, limiar = %.1f dB, resultado = %d\n", p->get("gate_learn"), p->get("gate"), p->lastLearn.load()); CHECK(p->get("gate_learn") == 0.f && p->lastLearn.load() == 2 && p->get("gate") > -45.f && p->get("gate") < -30.f); learnedDb = p->get("gate"); }
      auto noise = make(5.0, -50, true, 0, 1);
      { auto off = mk(); auto on = mk(); on->set("gate", (float) learnedDb); auto a = runP(*off, noise), b = runP(*on, noise); std::printf("FURY no maximo, so chiado+hum: saida SEM gate %.1f dBFS | COM SMART GATE %.1f dBFS\n", rmsDb(a, 2, 5), rmsDb(b, 2, 5)); CHECK(rmsDb(b, 2, 5) < rmsDb(a, 2, 5) - 50.0); }
      { auto sig = make(8.0, -50, true, 0.3, 4.0); auto lv = mk(), tn = mk(); lv->set("gate", (float) learnedDb); lv->set("gate_tone", 0.f); tn->set("gate", (float) learnedDb); tn->set("gate_tone", 100.f);
        auto a = runP(*lv, sig), b = runP(*tn, sig); auto tail = [&](const std::vector<float>& o) { double last = 0; for (size_t i = 0; i + 4800 <= o.size(); i += 4800) { double s = 0; for (size_t k = 0; k < 4800; ++k) s += (double) o[i + k] * o[i + k]; if (10 * std::log10(s / 4800 + 1e-20) > -60.0) last = (double) i / FS; } return last; };
        const double ta = tail(a), tb = tail(b); std::printf("FURY: ultimo instante com saida audivel (> -60 dBFS): so nivel %.1f s | TONE HOLD 100 %% %.1f s\n", ta, tb); CHECK(tb > ta + 0.3); }
      { auto t0 = mk(), t1 = mk(); t0->set("mode", 0); t1->set("mode", 0); t0->set("gain", 1); t1->set("gain", 1); t1->set("tight", 150.f); auto s = [&](double f) { std::vector<float> in((size_t) (FS * 2)); for (size_t i = 0; i < in.size(); ++i) in[i] = (float) (0.05 * std::sin(2 * M_PI * f * (double) i / FS)); return in; };
        double d40 = rmsDb(runP(*t0, s(40)), 1, 2) - rmsDb(runP(*t1, s(40)), 1, 2), d1k = rmsDb(runP(*t0, s(1000)), 1, 2) - rmsDb(runP(*t1, s(1000)), 1, 2); std::printf("TIGHT 150 Hz: atenuacao a 40 Hz = %.1f dB, a 1 kHz = %.1f dB\n", d40, d1k); CHECK(d40 > 15.0 && std::fabs(d1k) < 1.0); }
      { auto p = mk(); p->set("gate", (float) learnedDb); p->set("tight", 100.f); auto o = runP(*p, make(3.0, -50, true, 0.3, 3.0)); bool fin = true; for (auto x : o) fin = fin && std::isfinite(x) && std::fabs(x) <= 1.f; CHECK(fin); } }
    // 9) o painel nativo do VALORIA nao pode desfazer o limiar aprendido (bug real: o painel regravava o valor antigo por cima)
    { pb::ValoriaPedal p; p.prepare(FS, 256); valoria::PedalEngine panel; panel.gateDb.store(-90.f); float lp = -90.f, ld = -90.f;
      p.set("gate", -82.f);                                                 // LEARN NOISE / painel GATE-TIGHT mudou por fora
      { valoria::PedalEngine copy; copy.gateDb.store(-90.f); p.adoptFromEngine(copy); } std::printf("SEM sincronia, adopt do painel antigo: gate = %.0f dB (o bug: voltou a -90 = desligado)\n", p.get("gate")); CHECK(p.get("gate") == -90.f);
      p.set("gate", -82.f); const bool refresh = p.syncGate(panel, lp, ld); p.adoptFromEngine(panel); std::printf("COM syncGate: gate = %.0f dB, painel reimporta = %d, knob do painel = %.0f\n", p.get("gate"), (int) refresh, panel.gateDb.load()); CHECK(p.get("gate") == -82.f && refresh && panel.gateDb.load() == -82.f);
      panel.gateDb.store(-70.f); p.syncGate(panel, lp, ld); p.adoptFromEngine(panel); CHECK(p.get("gate") == -70.f);   // girou o knob do painel: vale
      p.set("gate", -60.f); p.syncGate(panel, lp, ld); p.adoptFromEngine(panel); CHECK(p.get("gate") == -60.f && panel.gateDb.load() == -60.f); }
    // 10) LEARN com ruido MUITO baixo (interface silenciosa): nunca vira -90 (= desligado)
    { auto p = std::make_unique<pb::ValoriaPedal>(); p->prepare(FS, 256); p->set("quality", 0); p->set("gate_learn", 1.f); auto l = make(2.2, -100, false, 0, 1), r = l; for (size_t at = 0; at + 256 <= l.size(); at += 256) p->process(l.data() + at, r.data() + at, 256);
      std::printf("LEARN com ruido a ~-100 dBFS: limiar = %.1f dB (resultado %d)\n", p->get("gate"), p->lastLearn.load()); CHECK(p->lastLearn.load() == 2 && p->get("gate") > -90.f); }
    // 11) ataque da palhetada no VALORIA/FURY com o gate ligado: a energia dos primeiros 5 ms e dos 50 ms seguintes, comparada ao gate desligado
    { auto mk = [&](bool gateOn) { auto p = std::make_unique<pb::ValoriaPedal>(); p->prepare(FS, 256); p->set("mode", 4); p->set("gain", 10); p->set("master", 10); p->set("quality", 0); p->set("gate_hum", 2); if (gateOn) p->set("gate", (float) learnedDb); return p; };
      auto in = make(3.0, -50, true, 0.3, 3.0, 2.0); auto run = [&](pb::Pedal& p) { auto l = in, r = in; for (size_t at = 0; at + 256 <= l.size(); at += 256) p.process(l.data() + at, r.data() + at, 256); return l; };
      auto off = mk(false), on = mk(true); auto a = run(*off), b = run(*on); auto en = [&](const std::vector<float>& v, double t0, double t1) { double s = 0; for (size_t i = (size_t) (t0 * FS); i < (size_t) (t1 * FS); ++i) s += (double) v[i] * v[i]; return s; };
      const double r5 = en(b, 2.0, 2.005) / en(a, 2.0, 2.005), r50 = en(b, 2.005, 2.055) / en(a, 2.005, 2.055); std::printf("FURY, ataque com gate ligado / desligado: primeiros 5 ms = %.1f %% | 5-55 ms = %.1f %% da energia\n", 100 * r5, 100 * r50); CHECK(r5 > 0.6 && r50 > 0.95); }
    std::printf(fails ? "%d falha(s)\n" : "smart gate: todos os testes passaram\n", fails);
    return fails != 0;
}

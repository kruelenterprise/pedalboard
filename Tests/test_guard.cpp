// Testes do PEDAL BOARD: caminho limpo sem pedais, protecao contra microfonia, gravador da cadeia (REC/PLAY) e Learn Tone.
#include "Board/Board.h"
#include "Board/Effects.h"
#include <cstdio>
#include <chrono>
#include <thread>
#include <random>
#include <filesystem>
using namespace pb;
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
static const double FS = 48000.0;

static std::vector<float> runBoard(Board& b, const std::vector<float>& in, std::vector<float>* outR = nullptr) {
    std::vector<float> o; if (outR) outR->clear();
    for (size_t at = 0; at + 128 <= in.size(); at += 128) { std::vector<float> l(in.begin() + (long) at, in.begin() + (long) at + 128), r = l; b.process(l.data(), r.data(), 128); o.insert(o.end(), l.begin(), l.end()); if (outR) outR->insert(outR->end(), r.begin(), r.end()); }
    return o;
}
static double peakOf(const std::vector<float>& v, double t0, double t1) { double p = 0; for (size_t i = (size_t) (t0 * FS); i < std::min(v.size(), (size_t) (t1 * FS)); ++i) p = std::max(p, (double) std::fabs(v[i])); return p; }

int main() {
    // 1) SEM PEDAIS = bypass limpo: saida identica a entrada (ganhos 0 dB), com microfonia desligada ou ligada
    { Board b; b.prepare(FS, 256); std::mt19937 g(7); std::normal_distribution<float> nd(0.f, 0.1f);
      std::vector<float> in((size_t) (FS * 1.0)); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.5f * (float) std::sin(2 * M_PI * 196.0 * (double) i / FS) * std::exp(-(double) i / FS * 3.0) + nd(g);
      std::vector<float> oR; auto oL = runBoard(b, in, &oR); size_t n = oL.size(); bool same = true; for (size_t i = 0; i < n; ++i) same = same && oL[i] == in[i] && oR[i] == in[i];
      std::printf("sem pedais: saida identica a entrada em %zu amostras: %s\n", n, same ? "sim" : "NAO"); CHECK(same); CHECK(!b.guard.tripped.load()); }
    // 2) microfonia: seno sustentado forte dispara e SILENCIA; guitarra/baixo normais NAO disparam
    { auto sine = [&](double f, double a, double secs) { std::vector<float> v((size_t) (FS * secs)); for (size_t i = 0; i < v.size(); ++i) v[i] = (float) (a * std::sin(2 * M_PI * f * (double) i / FS)); return v; };
      { Board b; b.prepare(FS, 256); auto in = sine(1200.0, 0.5, 4.0); auto o = runBoard(b, in);
        double tTrip = -1; for (size_t i = 0; i < o.size(); i += 128) if (o[i] == 0.f && std::fabs(in[i]) > 0.1f) { tTrip = (double) i / FS; break; }
        std::printf("microfonia (seno 1,2 kHz a -6 dBFS): disparou=%d, saida silenciada a partir de %.2f s; pico depois de 2,7 s = %.4f\n", (int) b.guard.tripped.load(), tTrip, peakOf(o, 2.7, 4.0));
        CHECK(b.guard.tripped.load()); CHECK(tTrip > 0.0 && tTrip < 2.6); CHECK(peakOf(o, 2.7, 4.0) == 0.0);
        b.guard.reset(); auto o2 = runBoard(b, sine(300.0, 0.05, 0.3)); CHECK(!b.guard.tripped.load() && peakOf(o2, 0.2, 0.3) > 0.04); }          // rearmar libera a saida
      { Board b; b.prepare(FS, 256); std::vector<float> in((size_t) (FS * 4.0)); for (size_t i = 0; i < in.size(); ++i) { const double t = (double) i / FS; in[i] = (float) (0.6 * std::exp(-t * 6.9 / 2.5) * (std::sin(2 * M_PI * 220 * t) + 0.5 * std::sin(2 * M_PI * 440 * t) + 0.25 * std::sin(2 * M_PI * 660 * t)) / 1.5); }
        runBoard(b, in); std::printf("nota de guitarra com decaimento: disparou=%d\n", (int) b.guard.tripped.load()); CHECK(!b.guard.tripped.load()); }
      { Board b; b.prepare(FS, 256); std::mt19937 g(3); std::normal_distribution<float> nd(0.f, 0.3f); std::vector<float> in((size_t) (FS * 4.0)); for (auto& x : in) x = nd(g);
        runBoard(b, in); std::printf("ruido forte (rms 0,3): disparou=%d\n", (int) b.guard.tripped.load()); CHECK(!b.guard.tripped.load()); }
      { Board b; b.prepare(FS, 256); std::vector<float> in((size_t) (FS * 4.0)); std::mt19937 g(5); std::normal_distribution<float> nd(0.f, 0.02f);   // acorde distorcido forte e sustentado (crista de ~3)
        for (size_t i = 0; i < in.size(); ++i) { const double t = (double) i / FS; double x = 0; for (double f : { 82.4, 110.0, 164.8, 196.0, 247.0, 330.0 }) x += std::sin(2 * M_PI * f * t + f); in[i] = (float) std::clamp(0.6 * x / 3.0, -0.6, 0.6) + nd(g); }
        runBoard(b, in); std::printf("acorde de 6 notas forte e sustentado: disparou=%d\n", (int) b.guard.tripped.load()); CHECK(!b.guard.tripped.load()); }
      { Board b; b.prepare(FS, 256); b.guard.enabled = false; runBoard(b, sine(1200.0, 0.5, 4.0)); CHECK(!b.guard.tripped.load()); } }       // desligada: nunca dispara
    // 3) gravador da cadeia: REC grava DRY e WET; PLAY toca o DRY pela cadeia (substitui a entrada ao vivo)
    { const std::string dir = (std::filesystem::temp_directory_path() / "pb_board_rec").string(); std::error_code ec; std::filesystem::remove_all(dir, ec);
      Board b; b.prepare(FS, 256); CHECK(b.prepareRecorder(dir)); CHECK(b.recorderReady());
      std::vector<float> sig((size_t) (FS * 1.0)); for (size_t i = 0; i < sig.size(); ++i) sig[i] = (float) (0.3 * std::sin(2 * M_PI * 300.0 * (double) i / FS));
      CHECK(b.recStart()); runBoard(b, sig); b.recStop(); for (int i = 0; i < 400 && !b.recDry.hasTake(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
      CHECK(b.recDry.hasTake() && b.recWet.hasTake()); CHECK(b.recDry.current().frames >= sig.size() - 256);
      b.recDry.refreshPeaks(); std::printf("gravador: take DRY com %llu quadros, WET com %llu\n", (unsigned long long) b.recDry.current().frames, (unsigned long long) b.recWet.current().frames);
      b.playMode = (int) Board::PlayMode::DryThroughChain; CHECK(b.play()); std::this_thread::sleep_for(std::chrono::milliseconds(150));
      std::mt19937 g(4); std::normal_distribution<float> nd(0.f, 0.3f); std::vector<float> noise((size_t) FS); for (auto& x : noise) x = nd(g); auto o = runBoard(b, noise);
      double re = 0, im = 0, tot = 0; for (size_t i = 12000; i < o.size(); ++i) { re += o[i] * std::sin(2 * M_PI * 300.0 * (double) i / FS); im += o[i] * std::cos(2 * M_PI * 300.0 * (double) i / FS); tot += (double) o[i] * o[i]; }
      const double frac = tot > 0 ? 2.0 * (re * re + im * im) / ((double) (o.size() - 12000) * tot) : 0; std::printf("PLAY DRY: fracao da energia em 300 Hz com ruido na entrada = %.3f (1.0 = so o take)\n", frac); CHECK(frac > 0.9);
      b.stopAll(); std::filesystem::remove_all(dir, ec); }
    // 4) volume de saida do gravador: so atua com um take tocando (+12 dB = 4x), e nao mexe no som ao vivo
    { const std::string dir = (std::filesystem::temp_directory_path() / "pb_board_rec2").string(); std::error_code ec; std::filesystem::remove_all(dir, ec);
      Board b; b.prepare(FS, 256); CHECK(b.prepareRecorder(dir)); b.guard.enabled = false; std::vector<float> sig((size_t) (FS * 1.0)); for (size_t i = 0; i < sig.size(); ++i) sig[i] = (float) (0.05 * std::sin(2 * M_PI * 300.0 * (double) i / FS));
      CHECK(b.recStart()); runBoard(b, sig); b.recStop(); for (int i = 0; i < 400 && !b.recDry.hasTake(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
      auto level = [&](float db) { b.recOutDb = db; b.recDry.seekFrame(0); CHECK(b.play()); std::this_thread::sleep_for(std::chrono::milliseconds(150)); std::vector<float> z((size_t) (FS * 0.6), 0.f); auto o = runBoard(b, z); b.stopAll(); double s2 = 0; for (size_t i = 12000; i < o.size(); ++i) s2 += (double) o[i] * o[i]; return 10 * std::log10(s2 / (double) (o.size() - 12000) + 1e-20); };
      const double l0 = level(0.f), l12 = level(12.f), lm12 = level(-12.f), lmute = level(-60.f); std::printf("volume do gravador: take tocando a 0 dB = %.1f dBFS | +12 dB = %.1f (dif %.1f) | -12 dB = %.1f (dif %.1f)\n", l0, l12, l12 - l0, lm12, lm12 - l0);
      CHECK(std::fabs((l12 - l0) - 12.0) < 0.6 && std::fabs((lm12 - l0) + 12.0) < 0.6); std::printf("  em -60 dB (MUDO): %.1f dBFS\n", lmute); CHECK(lmute < -150.0);
      std::this_thread::sleep_for(std::chrono::milliseconds(50)); std::vector<float> live(sig.begin(), sig.begin() + 24000); b.recOutDb = 12.f; auto lo = runBoard(b, live); double d = 0; for (size_t i = 6000; i < lo.size(); ++i) d = std::max(d, (double) std::fabs(lo[i] - live[i])); std::printf("  ao vivo (sem take tocando) com volume do gravador em +12 dB: diferenca maxima %.6f\n", d); CHECK(d < 1e-6); std::filesystem::remove_all(dir, ec); }
    std::printf(fails ? "%d falha(s)\n" : "guard: todos os testes passaram\n", fails);
    return fails != 0;
}

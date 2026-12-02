// VOL do gravador em MUDO: nada pode sair em nenhum modo/estado (DRY pela cadeia, WET, loop, pausa, fim do take), com som ao vivo na entrada.
#include "Board/Board.h"
#include "Board/Effects.h"
#include "Board/LearnTone.h"
#include <cstdio>
#include <chrono>
#include <thread>
#include <filesystem>
using namespace pb;
static const double FS = 48000.0; static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
static std::vector<float> runB(Board& b, const std::vector<float>& in) { std::vector<float> o; for (size_t at = 0; at + 128 <= in.size(); at += 128) { std::vector<float> l(in.begin() + (long) at, in.begin() + (long) at + 128), r = l; b.process(l.data(), r.data(), 128); o.insert(o.end(), l.begin(), l.end()); } return o; }
static double db(const std::vector<float>& v, double t0, double t1) { double s = 0; size_t a = (size_t) (t0 * FS), e = std::min(v.size(), (size_t) (t1 * FS)); for (size_t i = a; i < e; ++i) s += (double) v[i] * v[i]; return 10 * std::log10(s / (double) (e - a) + 1e-20); }
int main() {
    const std::string dir = (std::filesystem::temp_directory_path() / "pb_leak").string(); std::error_code ec; std::filesystem::remove_all(dir, ec);
    Board b; b.prepare(FS, 256); b.guard.enabled = false; CHECK(b.prepareRecorder(dir)); b.insert(0, findEffect("valoria")->make()); b.pedal(0)->set("mode", 3); b.pedal(0)->set("gain", 8);
    auto live = lt::pinkNoise((size_t) (3 * FS), 0.2, 9); std::vector<float> sig = lt::pinkNoise((size_t) (6.0 * FS), 0.1, 4);
    CHECK(b.recStart()); runB(b, sig); b.recStop(); for (int i = 0; i < 400 && !(b.recDry.hasTake() && b.recWet.hasTake()); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    for (int mode = 0; mode < 2; ++mode) for (int loop = 0; loop < 2; ++loop) {
        b.playMode = mode; b.recDry.setLoop(loop); b.recWet.setLoop(loop); b.recOutDb = 0.f; b.stopAll(); b.recDry.seekFrame(0); b.recWet.seekFrame(0); CHECK(b.play()); std::this_thread::sleep_for(std::chrono::milliseconds(150));
        auto a = runB(b, std::vector<float>(live.begin(), live.begin() + (long) FS)); const double normal = db(a, 0.3, 1.0);
        b.recOutDb = -60.f; auto m = runB(b, std::vector<float>(live.begin(), live.begin() + (long) FS)); const double muted = db(m, 0.3, 1.0);
        std::printf("modo %s, loop %d: tocando a 0 dB = %.1f dBFS | MUDO = %.1f dBFS\n", mode == 0 ? "DRY" : "WET", loop, normal, muted); CHECK(normal > -60.0); CHECK(muted < -150.0);
        // ate o fim do take (sem loop): depois que acaba, o som ao vivo volta (nao e take) e o VOL nao pode mudar o ao vivo
        if (!loop) { auto rest = runB(b, std::vector<float>(live.begin(), live.begin() + (long) (3 * FS))); std::printf("   apos o fim do take (ao vivo volta): %.1f dBFS\n", db(rest, 2.0, 3.0)); }
        b.stopAll(); }
    // pausa e stop com MUDO: o ao vivo nao deve ser silenciado nem amplificado pelo VOL
    b.recOutDb = -60.f; b.playMode = 0; b.recDry.setLoop(false); b.recDry.seekFrame(0); CHECK(b.play()); std::this_thread::sleep_for(std::chrono::milliseconds(100)); b.pausePlay(); auto p = runB(b, std::vector<float>(live.begin(), live.begin() + (long) FS)); std::printf("PAUSADO com MUDO: saida = %.1f dBFS\n", db(p, 0.3, 1.0)); CHECK(db(p, 0.3, 1.0) < -150.0); b.stopAll();
    std::filesystem::remove_all(dir, ec); std::printf(fails ? "%d falha(s)\n" : "recleak: todos os testes passaram\n", fails); return fails != 0;
}

#pragma once
// Adaptador do VALVE ARCHITECT BASS (pre-amp valvulado de baixo) para a cadeia. Usa o motor do repositorio basspreamp sem alteracoes.
// Entrada de guitarra e mono: o motor processa (L+R)/2 e escreve o mesmo resultado nos dois canais.
// Engine::setParams monta tabelas de triodo (pesado): isso roda numa THREAD DE FUNDO que vigia version(); o audio so le o motor.
// Latencia do motor (oversampling) NAO e compensada pela cadeia: ela e informada na interface (ver README do guitarpreamp).
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include "Pedal.h"
#include "Bass/BassEngine.h"

namespace pb {

class BassPedal : public Pedal {
public:
    BassPedal() {
        static const std::vector<std::string> ids = makeIds(), nms = makeNames();   // ids e nomes estaveis (ParamDesc guarda ponteiros)
        std::vector<ParamDesc> d = {
            { "input", "Input", -18, 18, 0, Kind::Continuous, "", "dB" }, { "gain", "Gain", -12, 24, 6, Kind::Continuous, "", "dB" }, { "drive", "Tube Drive", 0, 100, 42, Kind::Continuous, "", "%" }, { "clean", "Clean Blend", 0, 100, 35, Kind::Continuous, "", "%" },
            { "bass", "Bass", -15, 15, 3, Kind::Continuous, "", "dB" }, { "lowmid", "Low Mid", -15, 15, -1.5f, Kind::Continuous, "", "dB" }, { "highmid", "High Mid", -15, 15, -1, Kind::Continuous, "", "dB" }, { "treble", "Treble", -15, 15, 2, Kind::Continuous, "", "dB" },
            { "comp", "Compression", 0, 100, 28, Kind::Continuous, "", "%" }, { "punch", "Punch", 0, 100, 60, Kind::Continuous, "", "%" }, { "warmth", "Warmth", 0, 100, 55, Kind::Continuous, "", "%" }, { "hpf", "HPF", 20, 120, 40, Kind::Continuous, "", "Hz" }, { "output", "Output", -18, 18, 0, Kind::Continuous, "", "dB" },
            { "dicab", "DI / Cab", 0, 100, 60, Kind::Continuous, "", "%" }, { "cabinet", "Cabinet", 0, 4, 0, Kind::Choice, "8x10 BASS CLASSIC|4x10 MODERN|1x15 VINTAGE|2x12 PUNCH|6x10 OPEN BACK" },
            { "mode", "Mode", 0, 6, 1, Kind::Choice, "PURE|VINTAGE|PUNCH|GROWL|MODERN|DRIVE|CUSTOM" }, { "morphto", "Morph Target", 0, 6, 4, Kind::Choice, "PURE|VINTAGE|PUNCH|GROWL|MODERN|DRIVE|CUSTOM" }, { "morph", "Circuit Morph", 0, 100, 0, Kind::Continuous, "", "%" },
            { "pickup", "Pickup Profile", 0, 4, 0, Kind::Choice, "PASSIVE|ACTIVE|HIGH OUTPUT|FRETLESS|CUSTOM" }, { "pickupdb", "Custom Pickup Level", -18, 18, 0, Kind::Continuous, "", "dB" }, { "lowend", "Low-End Architect", 0, 100, 55, Kind::Continuous, "", "%" },
            { "even", "Even Harmonics", 0, 100, 50, Kind::Continuous, "", "%" }, { "odd", "Odd Harmonics", 0, 100, 50, Kind::Continuous, "", "%" }, { "fsat", "Selective Saturation", 0, 1, 0, Kind::Toggle },
            { "fslow", "Band Saturation Low", 0, 100, 25, Kind::Continuous, "", "%" }, { "fsmid", "Band Saturation Mid", 0, 100, 40, Kind::Continuous, "", "%" }, { "fshigh", "Band Saturation High", 0, 100, 20, Kind::Continuous, "", "%" },
            { "tonepos", "Tone Stack Position (Custom)", 0, 6, 2, Kind::Choice, "0|1|2|3|4|5|6" }, { "quality", "Quality", 0, 2, 1, Kind::Choice, "ULTRA LIVE|PERFORMANCE|STUDIO" }, { "os", "Oversampling", 0, 3, 2, Kind::Choice, "1x|2x|4x|8x" },
        };
        for (int s = 0; s < bass::kStages; ++s) { const size_t o = (size_t) s * 10;
            d.push_back({ ids[o + 0].c_str(), nms[o + 0].c_str(), 0, 1, 1, Kind::Toggle });
            d.push_back({ ids[o + 1].c_str(), nms[o + 1].c_str(), 0, 4, 0, Kind::Choice, "12AX7|12AT7|12AU7|5751|6SN7" });
            d.push_back({ ids[o + 2].c_str(), nms[o + 2].c_str(), 0.5f, 4.f, 2.f, Kind::Continuous, "", "V" });
            d.push_back({ ids[o + 3].c_str(), nms[o + 3].c_str(), 100, 350, 300, Kind::Continuous, "", "V" });
            d.push_back({ ids[o + 4].c_str(), nms[o + 4].c_str(), 10000, 220000, 100000, Kind::Continuous, "", "ohm", true });
            d.push_back({ ids[o + 5].c_str(), nms[o + 5].c_str(), 0, 1, 1, Kind::Continuous });
            d.push_back({ ids[o + 6].c_str(), nms[o + 6].c_str(), 68000, 1500000, 470000, Kind::Continuous, "", "ohm", true });
            d.push_back({ ids[o + 7].c_str(), nms[o + 7].c_str(), 1.f, 100.f, 33.f, Kind::Continuous, "", "nF", true });
            d.push_back({ ids[o + 8].c_str(), nms[o + 8].c_str(), 0, 1, 0.5f, Kind::Continuous });
            d.push_back({ ids[o + 9].c_str(), nms[o + 9].c_str(), 0.004f, 2.f, 0.03f, Kind::Continuous, "", "", true }); }
        define(std::move(d));
    }
    ~BassPedal() override { stopWorker(); }
    const char* name() const override { return "VALVE ARCHITECT BASS"; }
    const char* id() const override { return "bass"; }
    void prepare(double sr, int) override { stopWorker(); fs = sr; engine.prepare(sr); engine.setParams(toParams()); applied = version(); startWorker(); }
    void process(float* l, float* r, int n) noexcept override {
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i) { const float x = 0.5f * (l[i] + r[i]); const float y = engine.process(x); l[i] = r[i] = y;
            anaPre[(size_t) (anaW & 4095)] = x; anaPost[(size_t) (anaW & 4095)] = y; anaW.store(anaW.load(std::memory_order_relaxed) + 1, std::memory_order_release); }
        mIn.store(engine.inputPeak()); mOut.store(engine.outputPeak()); if (engine.clipped()) { mClip.store(true); engine.clearClip(); }
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count(), budget = 1e6 * n / (fs > 0 ? fs : 48000.0); mCpu.store((float) (0.9 * mCpu.load() + 0.1 * (us / budget)));
    }
    int drain(float* pre, float* post, int maxN) noexcept { const unsigned w = anaW.load(std::memory_order_acquire); unsigned n = w - lastRead; if (n > (unsigned) maxN) { lastRead = w - (unsigned) maxN; n = (unsigned) maxN; } for (unsigned i = 0; i < n; ++i) { pre[i] = anaPre[(size_t) ((lastRead + i) & 4095)]; post[i] = anaPost[(size_t) ((lastRead + i) & 4095)]; } lastRead = w; return (int) n; }
    int latencySamples() const noexcept { return engine.latencySamples(); }
    double sampleRate() const noexcept { return fs; }
    std::atomic<float> mIn{0.f}, mOut{0.f}, mCpu{0.f}; std::atomic<bool> mClip{false};
    bass::BassParams toParams() const noexcept { return buildParams(); }
    void fromParams(const bass::BassParams& p) noexcept { writeParams(p); }
private:
    static std::vector<std::string> makeNames() { std::vector<std::string> v; static const char* nk[10] = { "On", "Tube", "Bias", "Plate Voltage", "Plate Resistance", "Cathode Bypass", "Grid Resistance", "Coupling Cap", "Clipping Symmetry", "Interstage Level" }; for (int s = 1; s <= bass::kStages; ++s) for (int k = 0; k < 10; ++k) v.push_back("Custom V" + std::to_string(s) + " - " + nk[k]); return v; }
    static std::vector<std::string> makeIds() { std::vector<std::string> v; static const char* suf[10] = { "on", "tube", "bias", "bplus", "rp", "ck", "rg", "cc", "sym", "lvl" }; for (int s = 1; s <= bass::kStages; ++s) for (int k = 0; k < 10; ++k) v.push_back("v" + std::to_string(s) + "_" + suf[k]); return v; }
    bass::BassParams buildParams() const noexcept {
        auto v = [&](const char* k) { return get(k); }; bass::BassParams p;
        p.inputDb = v("input"); p.gainDb = v("gain"); p.drive = v("drive") / 100.f; p.cleanBlend = v("clean") / 100.f; p.bassDb = v("bass"); p.lowMidDb = v("lowmid"); p.highMidDb = v("highmid"); p.trebleDb = v("treble"); p.compression = v("comp") / 100.f; p.punch = v("punch") / 100.f; p.warmth = v("warmth") / 100.f;
        p.hpfHz = v("hpf"); p.outputDb = v("output"); p.diCab = v("dicab") / 100.f; p.cabinet = (int) v("cabinet"); p.mode = (bass::Mode) (int) v("mode"); p.morphTarget = (bass::Mode) (int) v("morphto"); p.morph = v("morph") / 100.f; p.pickup = (bass::Pickup) (int) v("pickup"); p.customPickupDb = v("pickupdb");
        p.lowEnd = v("lowend") / 100.f; p.even = v("even") / 100.f; p.odd = v("odd") / 100.f; p.freqSat = v("fsat") >= .5f; p.fsDrive = { v("fslow") / 100.f, v("fsmid") / 100.f, v("fshigh") / 100.f }; p.toneStackPos = (int) v("tonepos"); p.quality = (valve::Quality) (int) v("quality");
        static const int osv[4] = { 1, 2, 4, 8 }; p.oversampling = osv[(int) v("os") & 3];
        for (int s = 0; s < bass::kStages; ++s) { auto& st = p.stage[(size_t) s]; const std::string k = "v" + std::to_string(s + 1) + "_"; auto g = [&](const char* x) { return get((k + x).c_str()); };
            st.enabled = g("on") >= .5f; st.tube = (valve::TubeType) (int) g("tube"); st.bias = g("bias"); st.plateVoltage = g("bplus"); st.plateResistance = g("rp"); st.cathodeBypass = g("ck"); st.gridResistance = g("rg"); st.couplingCapacitance = g("cc") * 1e-9; st.clippingSymmetry = g("sym"); st.interstageLevel = g("lvl"); }
        return p;
    }
    void writeParams(const bass::BassParams& p) noexcept {
        auto st = [&](const char* k, float v) { const int i = indexOf(k); if (i >= 0 && std::fabs(get(i) - v) > 1e-5f) set(i, v); };
        st("input", p.inputDb); st("gain", p.gainDb); st("drive", p.drive * 100.f); st("clean", p.cleanBlend * 100.f); st("bass", p.bassDb); st("lowmid", p.lowMidDb); st("highmid", p.highMidDb); st("treble", p.trebleDb); st("comp", p.compression * 100.f); st("punch", p.punch * 100.f); st("warmth", p.warmth * 100.f);
        st("hpf", p.hpfHz); st("output", p.outputDb); st("dicab", p.diCab * 100.f); st("cabinet", (float) p.cabinet); st("mode", (float) (int) p.mode); st("morphto", (float) (int) p.morphTarget); st("morph", p.morph * 100.f); st("pickup", (float) (int) p.pickup); st("pickupdb", p.customPickupDb);
        st("lowend", p.lowEnd * 100.f); st("even", p.even * 100.f); st("odd", p.odd * 100.f); st("fsat", p.freqSat); st("fslow", p.fsDrive[0] * 100.f); st("fsmid", p.fsDrive[1] * 100.f); st("fshigh", p.fsDrive[2] * 100.f); st("tonepos", (float) p.toneStackPos); st("quality", (float) (int) p.quality);
        st("os", p.oversampling >= 8 ? 3.f : (p.oversampling >= 4 ? 2.f : (p.oversampling >= 2 ? 1.f : 0.f)));
        for (int s = 0; s < bass::kStages; ++s) { const auto& q = p.stage[(size_t) s]; const std::string k = "v" + std::to_string(s + 1) + "_"; auto sb = [&](const char* x, double v) { st((k + x).c_str(), (float) v); };
            sb("on", q.enabled); sb("tube", (double) (int) q.tube); sb("bias", q.bias); sb("bplus", q.plateVoltage); sb("rp", q.plateResistance); sb("ck", q.cathodeBypass); sb("rg", q.gridResistance); sb("cc", q.couplingCapacitance * 1e9); sb("sym", q.clippingSymmetry); sb("lvl", q.interstageLevel); }
    }
    void startWorker() { std::lock_guard<std::mutex> lk(wm); quit = false; worker = std::thread([this] { loop(); }); }
    void stopWorker() { { std::lock_guard<std::mutex> lk(wm); quit = true; } wcv.notify_all(); if (worker.joinable()) worker.join(); }
    void loop() { std::unique_lock<std::mutex> lk(wm); while (!quit) { wcv.wait_for(lk, std::chrono::milliseconds(8)); if (quit) break; const uint32_t v = version(); if (v != applied) { applied = v; lk.unlock(); engine.setParams(buildParams()); lk.lock(); } } }
    bass::Engine engine; double fs = 48000.0; uint32_t applied = 0; std::array<float, 4096> anaPre{}, anaPost{}; std::atomic<unsigned> anaW{0}; unsigned lastRead = 0;
    std::thread worker; std::mutex wm; std::condition_variable wcv; bool quit = true;
};

} // namespace pb

#pragma once
// Adaptador do VALVE ARCHITECT (pre-amp valvulado) para a cadeia. Usa o motor do repositorio guitarpreamp sem alteracoes.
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
#include "Valve/Engine.h"

namespace pb {

class ValvePedal : public Pedal {
public:
    ValvePedal() {
        static const std::vector<std::string> ids = makeIds(), nms = makeNames();   // ids e nomes estaveis (ParamDesc guarda ponteiros)
        std::vector<ParamDesc> d = {
            { "trim", "Input Trim", -24, 24, 0, Kind::Continuous, "", "dB" }, { "gain", "Gain", 0, 40, 12, Kind::Continuous, "", "dB" }, { "drive", "Tube Drive", 0, 100, 30, Kind::Continuous, "", "%" },
            { "bass", "Bass", -12, 12, 0, Kind::Continuous, "", "dB" }, { "middle", "Middle", -12, 12, 0, Kind::Continuous, "", "dB" }, { "treble", "Treble", -12, 12, 0, Kind::Continuous, "", "dB" }, { "midfreq", "Mid Freq", 200, 2500, 800, Kind::Continuous, "", "Hz", true },
            { "warmth", "Warmth", 0, 100, 30, Kind::Continuous, "", "%" }, { "dynamics", "Dynamics (Adaptive Touch)", 0, 100, 50, Kind::Continuous, "", "%" }, { "headroom", "Headroom", 0, 100, 50, Kind::Continuous, "", "%" },
            { "harmonics", "Harmonics", 0, 100, 50, Kind::Continuous, "", "%" }, { "character", "Character", 0, 100, 50, Kind::Continuous, "", "%" }, { "mix", "Mix", 0, 100, 100, Kind::Continuous, "", "%" }, { "output", "Output", -24, 12, 0, Kind::Continuous, "", "dB" },
            { "bright", "Bright", 0, 100, 0, Kind::Continuous, "", "%" }, { "tight", "Tight", 0, 100, 0, Kind::Continuous, "", "%" }, { "body", "Body", 0, 100, 50, Kind::Continuous, "", "%" },
            { "even", "Even Harmonics", 0, 100, 50, Kind::Continuous, "", "%" }, { "odd", "Odd Harmonics", 0, 100, 50, Kind::Continuous, "", "%" },
            { "morph", "Circuit Morph", 0, 100, 0, Kind::Continuous, "", "%" }, { "channel", "Channel", 0, 5, 2, Kind::Choice, "PURE|VINTAGE|CRUNCH|LEAD|EXTREME|CUSTOM" }, { "morphto", "Morph Target", 0, 5, 4, Kind::Choice, "PURE|VINTAGE|CRUNCH|LEAD|EXTREME|CUSTOM" },
            { "pickup", "Pickup", 0, 6, 1, Kind::Choice, "SINGLE COIL|HUMBUCKER|P90|ACTIVE|HIGH OUTPUT|LOW OUTPUT|CUSTOM" }, { "pickupdb", "Custom Pickup Level", -24, 24, 0, Kind::Continuous, "", "dB" },
            { "tonepos", "Tone Stack Position", 0, 6, 3, Kind::Choice, "0|1|2|3|4|5|6" }, { "fsat", "Selective Saturation", 0, 1, 0, Kind::Toggle },
            { "fslow", "Band Saturation Low", 0, 100, 30, Kind::Continuous, "", "%" }, { "fsmid", "Band Saturation Mid", 0, 100, 30, Kind::Continuous, "", "%" }, { "fshigh", "Band Saturation High", 0, 100, 30, Kind::Continuous, "", "%" },
            { "autolevel", "Auto Level", 0, 1, 0, Kind::Toggle }, { "quality", "Quality", 0, 2, 1, Kind::Choice, "ULTRA LIVE|PERFORMANCE|STUDIO" }, { "os", "Oversampling", 0, 3, 2, Kind::Choice, "1x|2x|4x|8x" },
        };
        const valve::StageParams sd{};
        for (int s = 0; s < valve::kStages; ++s) { const size_t o = (size_t) s * 10;
            d.push_back({ ids[o + 0].c_str(), nms[o + 0].c_str(), 0, 1, 1, Kind::Toggle });
            d.push_back({ ids[o + 1].c_str(), nms[o + 1].c_str(), 0, 2, 0, Kind::Choice, "12AX7|12AT7|12AU7" });
            d.push_back({ ids[o + 2].c_str(), nms[o + 2].c_str(), 0.2f, 5.f, (float) sd.bias, Kind::Continuous, "", "V" });
            d.push_back({ ids[o + 3].c_str(), nms[o + 3].c_str(), 100, 450, (float) sd.plateVoltage, Kind::Continuous, "", "V" });
            d.push_back({ ids[o + 4].c_str(), nms[o + 4].c_str(), 22000, 220000, (float) sd.plateResistance, Kind::Continuous, "", "ohm", true });
            d.push_back({ ids[o + 5].c_str(), nms[o + 5].c_str(), 0, 1, (float) sd.cathodeBypass, Kind::Continuous });
            d.push_back({ ids[o + 6].c_str(), nms[o + 6].c_str(), 100000, 3000000, (float) sd.gridResistance, Kind::Continuous, "", "ohm", true });
            d.push_back({ ids[o + 7].c_str(), nms[o + 7].c_str(), 1.f, 470.f, (float) (sd.couplingCapacitance * 1e9), Kind::Continuous, "", "nF", true });
            d.push_back({ ids[o + 8].c_str(), nms[o + 8].c_str(), 0, 1, (float) sd.clippingSymmetry, Kind::Continuous });
            d.push_back({ ids[o + 9].c_str(), nms[o + 9].c_str(), 0.002f, 0.5f, (float) sd.interstageLevel, Kind::Continuous, "", "", true }); }
        define(std::move(d));
    }
    ~ValvePedal() override { stopWorker(); }
    const char* name() const override { return "VALVE ARCHITECT"; }
    const char* id() const override { return "valve"; }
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
    valve::ValveParams toParams() const noexcept { return buildParams(); }
    void fromParams(const valve::ValveParams& p) noexcept { writeParams(p); }
private:
    static std::vector<std::string> makeNames() { std::vector<std::string> v; static const char* nk[10] = { "On", "Tube", "Bias", "Plate Voltage", "Plate Resistance", "Cathode Bypass", "Grid Resistance", "Coupling Cap", "Clipping Symmetry", "Interstage Level" }; for (int s = 1; s <= valve::kStages; ++s) for (int k = 0; k < 10; ++k) v.push_back("Custom V" + std::to_string(s) + " - " + nk[k]); return v; }
    static std::vector<std::string> makeIds() { std::vector<std::string> v; static const char* suf[10] = { "on", "tube", "bias", "bplus", "rp", "ck", "rg", "cc", "sym", "lvl" }; for (int s = 1; s <= valve::kStages; ++s) for (int k = 0; k < 10; ++k) v.push_back("v" + std::to_string(s) + "_" + suf[k]); return v; }
    valve::ValveParams buildParams() const noexcept {
        auto v = [&](const char* k) { return get(k); }; valve::ValveParams p;
        p.inputTrimDb = v("trim"); p.gainDb = v("gain"); p.drive = v("drive") / 100.f; p.bassDb = v("bass"); p.middleDb = v("middle"); p.trebleDb = v("treble"); p.midFreq = v("midfreq"); p.bright = v("bright") / 100.f; p.tight = v("tight") / 100.f; p.body = v("body") / 100.f;
        p.warmth = v("warmth") / 100.f; p.dynamics = v("dynamics") / 100.f; p.headroom = v("headroom") / 100.f; p.harmonics = v("harmonics") / 100.f; p.character = v("character") / 100.f; p.mix = v("mix") / 100.f; p.outputDb = v("output");
        p.morph = v("morph") / 100.f; p.even = v("even") / 100.f; p.odd = v("odd") / 100.f; p.channel = (valve::Channel) (int) v("channel"); p.morphTarget = (valve::Channel) (int) v("morphto");
        p.pickup = (valve::Pickup) (int) v("pickup"); p.customPickupDb = v("pickupdb"); p.toneStackPos = (int) v("tonepos"); p.freqSat = v("fsat") >= .5f; p.fsDrive = { v("fslow") / 100.f, v("fsmid") / 100.f, v("fshigh") / 100.f };
        p.autoLevel = v("autolevel") >= .5f; p.quality = (valve::Quality) (int) v("quality"); static const int osv[4] = { 1, 2, 4, 8 }; p.oversampling = osv[(int) v("os") & 3];
        for (int s = 0; s < valve::kStages; ++s) { auto& st = p.stage[(size_t) s]; const std::string k = "v" + std::to_string(s + 1) + "_"; auto g = [&](const char* x) { return get((k + x).c_str()); };
            st.enabled = g("on") >= .5f; st.tube = (valve::TubeType) (int) g("tube"); st.bias = g("bias"); st.plateVoltage = g("bplus"); st.plateResistance = g("rp"); st.cathodeBypass = g("ck"); st.gridResistance = g("rg"); st.couplingCapacitance = g("cc") * 1e-9; st.clippingSymmetry = g("sym"); st.interstageLevel = g("lvl"); }
        return p;
    }
    void writeParams(const valve::ValveParams& p) noexcept {
        auto st = [&](const char* k, float v) { const int i = indexOf(k); if (i >= 0 && std::fabs(get(i) - v) > 1e-5f) set(i, v); };
        st("trim", p.inputTrimDb); st("gain", p.gainDb); st("drive", p.drive * 100.f); st("bass", p.bassDb); st("middle", p.middleDb); st("treble", p.trebleDb); st("midfreq", p.midFreq); st("bright", p.bright * 100.f); st("tight", p.tight * 100.f); st("body", p.body * 100.f);
        st("warmth", p.warmth * 100.f); st("dynamics", p.dynamics * 100.f); st("headroom", p.headroom * 100.f); st("harmonics", p.harmonics * 100.f); st("character", p.character * 100.f); st("mix", p.mix * 100.f); st("output", p.outputDb);
        st("morph", p.morph * 100.f); st("even", p.even * 100.f); st("odd", p.odd * 100.f); st("channel", (float) (int) p.channel); st("morphto", (float) (int) p.morphTarget); st("pickup", (float) (int) p.pickup); st("pickupdb", p.customPickupDb);
        st("tonepos", (float) p.toneStackPos); st("fsat", p.freqSat); st("fslow", p.fsDrive[0] * 100.f); st("fsmid", p.fsDrive[1] * 100.f); st("fshigh", p.fsDrive[2] * 100.f); st("autolevel", p.autoLevel); st("quality", (float) (int) p.quality);
        st("os", p.oversampling >= 8 ? 3.f : (p.oversampling >= 4 ? 2.f : (p.oversampling >= 2 ? 1.f : 0.f)));
        for (int s = 0; s < valve::kStages; ++s) { const auto& q = p.stage[(size_t) s]; const std::string k = "v" + std::to_string(s + 1) + "_"; auto sb = [&](const char* x, double v) { st((k + x).c_str(), (float) v); };
            sb("on", q.enabled); sb("tube", (double) (int) q.tube); sb("bias", q.bias); sb("bplus", q.plateVoltage); sb("rp", q.plateResistance); sb("ck", q.cathodeBypass); sb("rg", q.gridResistance); sb("cc", q.couplingCapacitance * 1e9); sb("sym", q.clippingSymmetry); sb("lvl", q.interstageLevel); }
    }
    void startWorker() { std::lock_guard<std::mutex> lk(wm); quit = false; worker = std::thread([this] { loop(); }); }
    void stopWorker() { { std::lock_guard<std::mutex> lk(wm); quit = true; } wcv.notify_all(); if (worker.joinable()) worker.join(); }
    void loop() { std::unique_lock<std::mutex> lk(wm); while (!quit) { wcv.wait_for(lk, std::chrono::milliseconds(8)); if (quit) break; const uint32_t v = version(); if (v != applied) { applied = v; lk.unlock(); engine.setParams(buildParams()); lk.lock(); } } }
    valve::Engine engine; double fs = 48000.0; uint32_t applied = 0; std::array<float, 4096> anaPre{}, anaPost{}; std::atomic<unsigned> anaW{0}; unsigned lastRead = 0;
    std::thread worker; std::mutex wm; std::condition_variable wcv; bool quit = true;
};

} // namespace pb

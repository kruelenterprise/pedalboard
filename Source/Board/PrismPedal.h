#pragma once
// Adaptador do ED AUDIO PRISM (chorus estereo multidimensional + gravador integrado DRY/WET) para a cadeia. Usa o motor e o gravador do repositorio chorus.
// O gravador e do PEDAL (nao da janela): fechar o editor NAO para uma gravacao nem a reproducao. Um take DRY em reproducao entra NO INICIO deste modulo (substitui o sinal que chega).
// Estereo de verdade (L e R processados). Engine::setParams monta tabelas (pesado): roda numa thread de fundo que vigia version().
// Cada instancia tem seu id de armazenamento (salvo no estado do projeto) e a propria pasta de takes: instancias nao se misturam.
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include "Pedal.h"
#include "Prism/PrismChannel.h"

namespace pb {

class PrismPedal : public Pedal {
public:
    PrismPedal() {
        using PP = prism::PrismParams; const char* modes = "Classic Analog|Vintage Ensemble|Crystal|Dimension|Tri-Stereo|Hexa Chorus|Orchestral|MicroPitch|Organic|Liquid|Shimmer|PRISM";
        auto C = [&](const char* id, const char* nm, float lo, float hi, float def, const char* unit, bool lg, float PP::*m, float sc) { add({ id, nm, lo, hi, def, Kind::Continuous, "", unit, lg }, [m, sc](PP& p, float v) { p.*m = v / sc; }, [m, sc](const PP& p) { return p.*m * sc; }); };
        auto T = [&](const char* id, const char* nm, bool def, bool PP::*m) { add({ id, nm, 0, 1, def ? 1.f : 0.f, Kind::Toggle }, [m](PP& p, float v) { p.*m = v >= .5f; }, [m](const PP& p) { return p.*m ? 1.f : 0.f; }); };
        C("rate", "Rate", 0.01f, 20, 0.8f, "Hz", true, &PP::rate, 1); C("depth", "Depth", 0, 100, 40, "%", false, &PP::depth, 100); C("delay", "Delay", 1, 50, 15, "ms", false, &PP::delayMs, 1); C("feedback", "Feedback", -95, 95, 0, "%", false, &PP::feedback, 100);
        C("detune", "Detune (MicroPitch/Shimmer)", -50, 50, 0, "cents", false, &PP::detuneCents, 1); C("width", "Width", 0, 200, 100, "%", false, &PP::widthPct, 1); C("phase", "Phase", 0, 360, 0, "deg", false, &PP::phaseDeg, 1); C("drift", "Drift", 0, 100, 0, "%", false, &PP::drift, 100);
        C("diffusion", "Diffusion", 0, 100, 0, "%", false, &PP::diffusion, 100); C("mix", "Mix", 0, 100, 35, "%", false, &PP::mix, 100); C("drive", "Tube Drive", 0, 100, 0, "%", false, &PP::drive, 100); C("warmth", "Warmth", 0, 100, 50, "%", false, &PP::warmth, 100);
        C("in", "Input", -24, 24, 0, "dB", false, &PP::inDb, 1); C("out", "Output", -24, 24, 0, "dB", false, &PP::outDb, 1);
        add({ "mode", "Chorus Engine", 0, 11, 4, Kind::Choice, modes }, [](PP& p, float v) { p.mode = (prism::Mode) (int) v; }, [](const PP& p) { return (float) (int) p.mode; });
        add({ "voices", "Voices (PRISM / Orchestral)", 1, 16, 3, Kind::Continuous, "", "" }, [](PP& p, float v) { p.voices = (int) std::lround(v); }, [](const PP& p) { return (float) p.voices; });
        C("xlow", "Low Crossover", 80, 500, 250, "Hz", true, &PP::xoverLow, 1); C("xhigh", "High Crossover", 1000, 8000, 2500, "Hz", true, &PP::xoverHigh, 1); T("split", "Band Split", false, &PP::split);
        T("tprot", "Transient Protect", false, &PP::transientProtect); T("bprot", "Bass Protect", false, &PP::bassProtect); T("adapt", "Adaptive", false, &PP::adaptive); T("duck", "Ducking", false, &PP::ducking); T("guard", "Mono Guard", false, &PP::monoGuard);
        add({ "os", "Oversampling", 0, 2, 1, Kind::Choice, "1x|2x|4x" }, [](PP& p, float v) { p.oversampling = v < .5f ? 1 : (v < 1.5f ? 2 : 4); }, [](const PP& p) { return p.oversampling >= 4 ? 2.f : (p.oversampling >= 2 ? 1.f : 0.f); });
        T("sync", "Tempo Sync", false, &PP::sync); C("bpm", "BPM", 20, 300, 120, "BPM", false, &PP::bpm, 1);
        add({ "div", "Sync Division", 0, 8, 4, Kind::Choice, "1/16|1/8|1/4|1/2|1 bar|2 bars|4 bars|1/16 dotted|1/4 dotted" }, [](PP& p, float v) { p.syncDiv = (int) v; }, [](const PP& p) { return (float) p.syncDiv; });
        C("l2rate", "LFO2 Rate", 0.01f, 20, 0.23f, "Hz", true, &PP::lfo2Rate, 1); C("l2depth", "LFO2 Depth", 0, 100, 0, "%", false, &PP::lfo2Depth, 100); C("l2phase", "LFO2 Phase", 0, 360, 0, "deg", false, &PP::lfo2Phase, 1);
        const char* waves = "Sine|Triangle|Random|Sample & Hold|Dual";
        add({ "l1wave", "LFO1 Wave", 0, 4, 0, Kind::Choice, waves }, [](PP& p, float v) { p.lfo1Wave = (int) v; }, [](const PP& p) { return (float) p.lfo1Wave; }); add({ "l2wave", "LFO2 Wave", 0, 4, 0, Kind::Choice, waves }, [](PP& p, float v) { p.lfo2Wave = (int) v; }, [](const PP& p) { return (float) p.lfo2Wave; });
        C("esens", "Env Sensitivity", 0, 100, 40, "%", false, &PP::envSens, 100); C("eatk", "Env Attack", 1, 200, 10, "ms", true, &PP::envAttackMs, 1); C("erel", "Env Release", 10, 2000, 250, "ms", true, &PP::envReleaseMs, 1); C("human", "Humanize", 0, 100, 0, "%", false, &PP::humanize, 100);
        static const char* bn[3] = { "Low", "Mid", "High" }; static const std::vector<std::string> bids = bandIds(), bnames = bandNames();
        for (int b = 0; b < 3; ++b) { const size_t o = (size_t) b * 5;
            add({ bids[o].c_str(), bnames[o].c_str(), 0, 1, 1, Kind::Toggle }, [b](PP& p, float v) { p.bandOn[(size_t) b] = v >= .5f; }, [b](const PP& p) { return p.bandOn[(size_t) b] ? 1.f : 0.f; });
            add({ bids[o + 1].c_str(), bnames[o + 1].c_str(), 0, 100, 100, Kind::Continuous, "", "%" }, [b](PP& p, float v) { p.bandMix[(size_t) b] = v / 100.f; }, [b](const PP& p) { return p.bandMix[(size_t) b] * 100.f; });
            add({ bids[o + 2].c_str(), bnames[o + 2].c_str(), 0, 150, 100, Kind::Continuous, "", "%" }, [b](PP& p, float v) { p.bandDepth[(size_t) b] = v / 100.f; }, [b](const PP& p) { return p.bandDepth[(size_t) b] * 100.f; });
            add({ bids[o + 3].c_str(), bnames[o + 3].c_str(), 10, 400, 100, Kind::Continuous, "", "%", true }, [b](PP& p, float v) { p.bandRate[(size_t) b] = v / 100.f; }, [b](const PP& p) { return p.bandRate[(size_t) b] * 100.f; });
            add({ bids[o + 4].c_str(), bnames[o + 4].c_str(), 0, 200, 100, Kind::Continuous, "", "%" }, [b](PP& p, float v) { p.bandWidth[(size_t) b] = v / 100.f; }, [b](const PP& p) { return p.bandWidth[(size_t) b] * 100.f; }); } (void) bn;
        C("morph", "Morph A>B", 0, 100, 0, "%", false, &PP::morph, 100); C("b_rate", "B Rate", 0.01f, 20, 0.8f, "Hz", true, &PP::bRate, 1); C("b_depth", "B Depth", 0, 100, 40, "%", false, &PP::bDepth, 100); C("b_delay", "B Delay", 1, 50, 15, "ms", false, &PP::bDelay, 1); C("b_fb", "B Feedback", -95, 95, 0, "%", false, &PP::bFeedback, 100);
        C("b_width", "B Width", 0, 200, 100, "%", false, &PP::bWidth, 1); C("b_mix", "B Mix", 0, 100, 35, "%", false, &PP::bMix, 100); C("b_drive", "B Drive", 0, 100, 0, "%", false, &PP::bDrive, 100); C("b_warm", "B Warmth", 0, 100, 50, "%", false, &PP::bWarmth, 100);
        C("spread", "Spread", 0, 150, 100, "%", false, &PP::spread, 100); C("rotation", "Rotation", -180, 180, 0, "deg", false, &PP::rotation, 1); C("panning", "Panning", -100, 100, 0, "%", false, &PP::panning, 100);
        static const std::vector<std::string> vids = voiceIds(), vnames = voiceNames(); const prism::PrismParams dflt;
        for (int i = 0; i < prism::kVoices; ++i) { const size_t o = (size_t) i * 11; const auto& dv = dflt.voice[(size_t) i];
            add({ vids[o].c_str(), vnames[o].c_str(), 0, 1, 1, Kind::Toggle }, [i](PP& p, float v) { p.voice[(size_t) i].on = v >= .5f; }, [i](const PP& p) { return p.voice[(size_t) i].on ? 1.f : 0.f; });
            add({ vids[o + 1].c_str(), vnames[o + 1].c_str(), 0, 1, 0, Kind::Toggle }, [i](PP& p, float v) { p.voice[(size_t) i].mute = v >= .5f; }, [i](const PP& p) { return p.voice[(size_t) i].mute ? 1.f : 0.f; });
            add({ vids[o + 2].c_str(), vnames[o + 2].c_str(), 0, 1, 0, Kind::Toggle }, [i](PP& p, float v) { p.voice[(size_t) i].solo = v >= .5f; }, [i](const PP& p) { return p.voice[(size_t) i].solo ? 1.f : 0.f; });
            add({ vids[o + 3].c_str(), vnames[o + 3].c_str(), -60, 6, dv.gainDb, Kind::Continuous, "", "dB" }, [i](PP& p, float v) { p.voice[(size_t) i].gainDb = v; }, [i](const PP& p) { return p.voice[(size_t) i].gainDb; });
            add({ vids[o + 4].c_str(), vnames[o + 4].c_str(), -20, 20, 0, Kind::Continuous, "", "ms" }, [i](PP& p, float v) { p.voice[(size_t) i].delayOffMs = v; }, [i](const PP& p) { return p.voice[(size_t) i].delayOffMs; });
            add({ vids[o + 5].c_str(), vnames[o + 5].c_str(), 0, 360, dv.phaseDeg, Kind::Continuous, "", "deg" }, [i](PP& p, float v) { p.voice[(size_t) i].phaseDeg = v; }, [i](const PP& p) { return p.voice[(size_t) i].phaseDeg; });
            add({ vids[o + 6].c_str(), vnames[o + 6].c_str(), -100, 100, dv.pan * 100.f, Kind::Continuous, "", "%" }, [i](PP& p, float v) { p.voice[(size_t) i].pan = v / 100.f; }, [i](const PP& p) { return p.voice[(size_t) i].pan * 100.f; });
            add({ vids[o + 7].c_str(), vnames[o + 7].c_str(), 0.125f, 8, 1, Kind::Continuous, "", "x", true }, [i](PP& p, float v) { p.voice[(size_t) i].rateMul = v; }, [i](const PP& p) { return p.voice[(size_t) i].rateMul; });
            add({ vids[o + 8].c_str(), vnames[o + 8].c_str(), 0, 150, 100, Kind::Continuous, "", "%" }, [i](PP& p, float v) { p.voice[(size_t) i].depth = v / 100.f; }, [i](const PP& p) { return p.voice[(size_t) i].depth * 100.f; });
            add({ vids[o + 9].c_str(), vnames[o + 9].c_str(), 0, 4, 0, Kind::Choice, waves }, [i](PP& p, float v) { p.voice[(size_t) i].wave = (int) v; }, [i](const PP& p) { return (float) p.voice[(size_t) i].wave; });
            add({ vids[o + 10].c_str(), vnames[o + 10].c_str(), 0, 3, 0, Kind::Choice, "FULL|LOW|MID|HIGH" }, [i](PP& p, float v) { p.voice[(size_t) i].band = (int) v; }, [i](const PP& p) { return (float) p.voice[(size_t) i].band; }); }
        define(std::move(pending)); instanceId = newId();
    }
    ~PrismPedal() override { stopWorker(); }
    const char* name() const override { return "PRISM"; }
    const char* id() const override { return "prism"; }
    void prepare(double sr, int) override { stopWorker(); fs = sr; recBusy.store(true); ch.prepare(sr, storageDir()); ch.eng.setParams(toParams()); applied = version(); recBusy.store(false); startWorker(); }
    void process(float* l, float* r, int n) noexcept override {
        const auto t0 = std::chrono::steady_clock::now(); if (n > prism::Channel::kMax) n = prism::Channel::kMax;
        if (recBusy.load(std::memory_order_acquire)) { for (int i = 0; i < n; ++i) ch.eng.process(l[i], r[i]); } else ch.process(l, r, n);   // take DRY em reproducao substitui o sinal que chega
        for (int i = 0; i < n; ++i) { ana[(size_t) (anaW & 4095)] = 0.5f * (l[i] + r[i]); anaW.store(anaW.load(std::memory_order_relaxed) + 1, std::memory_order_release); }
        mIn.store(std::max(ch.eng.inputPeak(), 0.f)); mOut.store(std::max(ch.eng.outputPeakL(), ch.eng.outputPeakR()));
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count(), budget = 1e6 * n / (fs > 0 ? fs : 48000.0); mCpu.store((float) (0.9 * mCpu.load() + 0.1 * (us / budget)));
    }
    int latencySamples() const noexcept { return ch.eng.latencySamples(); } double sampleRate() const noexcept { return fs; }
    prism::Channel& channel() noexcept { return ch; }
    std::string storageDir() const { return storageBase + "/" + instanceId; }
    void setStorageBase(const std::string& b) { storageBase = b; }
    std::string instance() const { return instanceId; }
    std::atomic<float> mIn{0.f}, mOut{0.f}, mCpu{0.f};
    prism::PrismParams toParams() const noexcept { return buildParams(); } void fromParams(const prism::PrismParams& p) noexcept { writeParams(p); }
    // estado extra do projeto: so o id de armazenamento (a pasta dos takes). Takes e transporte NAO fazem parte dos presets/parametros.
    std::string saveBlob() const override { return instanceId; }
    void loadBlob(const std::string& b) override { if (b.empty() || b == instanceId || b.size() > 64) return; for (char c : b) if (!std::isalnum((unsigned char) c)) return; instanceId = b; if (fs > 0) { recBusy.store(true); std::this_thread::sleep_for(std::chrono::milliseconds(30)); ch.prepare(fs, storageDir()); recBusy.store(false); } }
private:
    struct Entry { std::function<void(prism::PrismParams&, float)> set; std::function<float(const prism::PrismParams&)> get; };
    void add(ParamDesc d, std::function<void(prism::PrismParams&, float)> s, std::function<float(const prism::PrismParams&)> g) { pending.push_back(d); map.push_back({ std::move(s), std::move(g) }); }
    static std::string newId() { std::random_device rd; std::mt19937_64 g(((uint64_t) rd() << 32) ^ rd()); char b[40]; std::snprintf(b, sizeof b, "%016llx", (unsigned long long) g()); return b; }
    static std::vector<std::string> bandIds() { std::vector<std::string> v; static const char* bn[3] = { "low", "mid", "high" }; static const char* suf[5] = { "on", "mix", "depth", "rate", "width" }; for (int b = 0; b < 3; ++b) for (int k = 0; k < 5; ++k) v.push_back(std::string("band_") + bn[b] + "_" + suf[k]); return v; }
    static std::vector<std::string> bandNames() { std::vector<std::string> v; static const char* bn[3] = { "Low", "Mid", "High" }; static const char* nk[5] = { "On", "Mix", "Depth", "Rate x", "Width" }; for (int b = 0; b < 3; ++b) for (int k = 0; k < 5; ++k) v.push_back(std::string(bn[b]) + " Band - " + nk[k]); return v; }
    static std::vector<std::string> voiceIds() { std::vector<std::string> v; static const char* suf[11] = { "on", "mute", "solo", "gain", "delay", "phase", "pan", "rate", "depth", "wave", "band" }; for (int i = 1; i <= prism::kVoices; ++i) for (int k = 0; k < 11; ++k) v.push_back("v" + std::to_string(i) + "_" + suf[k]); return v; }
    static std::vector<std::string> voiceNames() { std::vector<std::string> v; static const char* nk[11] = { "On", "Mute", "Solo", "Level", "Delay Offset", "Phase", "Pan", "Rate x", "Depth", "Wave", "Band" }; for (int i = 1; i <= prism::kVoices; ++i) for (int k = 0; k < 11; ++k) v.push_back("Voice " + std::to_string(i) + " - " + nk[k]); return v; }
    prism::PrismParams buildParams() const noexcept { prism::PrismParams p; for (size_t i = 0; i < map.size(); ++i) map[i].set(p, get((int) i)); return p; }
    void writeParams(const prism::PrismParams& p) noexcept { for (size_t i = 0; i < map.size(); ++i) { const float v = map[i].get(p); if (std::fabs(get((int) i) - v) > 1e-5f) set((int) i, v); } }
    void startWorker() { std::lock_guard<std::mutex> lk(wm); quit = false; worker = std::thread([this] { loop(); }); }
    void stopWorker() { { std::lock_guard<std::mutex> lk(wm); quit = true; } wcv.notify_all(); if (worker.joinable()) worker.join(); }
    void loop() { std::unique_lock<std::mutex> lk(wm); while (!quit) { wcv.wait_for(lk, std::chrono::milliseconds(8)); if (quit) break; const uint32_t v = version(); if (v != applied) { applied = v; lk.unlock(); ch.eng.setParams(buildParams()); lk.lock(); } } }
    prism::Channel ch; double fs = 48000.0; uint32_t applied = 0; std::array<float, 4096> ana{}; std::atomic<unsigned> anaW{0}; std::atomic<bool> recBusy{false};
    std::vector<ParamDesc> pending; std::vector<Entry> map;
    std::string instanceId, storageBase = (std::getenv("HOME") ? std::string(std::getenv("HOME")) : std::string("/tmp")) + "/Library/Application Support/PEDALBOARD/prism-takes";
    std::thread worker; std::mutex wm; std::condition_variable wcv; bool quit = true;
};

} // namespace pb

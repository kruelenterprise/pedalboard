#pragma once
// Adaptador do VALVE ARCHITECT VOCAL (pre-amp valvulado de voz + gravador/revisao de takes) para a cadeia. Usa o motor e o gravador do repositorio vocalpreamp.
// O gravador e do PEDAL (nao da janela): fechar o editor NAO para uma gravacao nem a reproducao. O take, quando toca, entra NO INICIO deste modulo (substitui o sinal
// que chega; nao passa de novo pelos modulos anteriores). Entrada mono: (L+R)/2. Engine::setParams monta tabelas de valvula (pesado): roda numa thread de fundo.
// Cada instancia tem seu proprio id de armazenamento (salvo no estado do projeto) e a propria pasta de takes: instancias nao se misturam.
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include "Pedal.h"
#include "Vocal/Channel.h"

namespace pb {

class VocalPedal : public Pedal {
public:
    VocalPedal() {
        static const std::vector<std::string> ids = makeIds(), nms = makeNames();   // ids e nomes estaveis (ParamDesc guarda ponteiros)
        const char* prof = "PURE|VINTAGE|WARM|SILK|PRESENT|MODERN|POWER|CUSTOM"; const char* tubes = "12AX7|12AT7|12AU7|5751|6SN7|12AY7|EF86|ECC99";
        std::vector<ParamDesc> d = {
            { "input_trim", "Input Trim", -24, 24, 0, Kind::Continuous, "", "dB" }, { "gain", "Gain", 0, 36, 0, Kind::Continuous, "", "dB" }, { "tube_drive", "Tube Drive", 0, 100, 15, Kind::Continuous, "", "%" }, { "warmth", "Warmth", 0, 100, 0, Kind::Continuous, "", "%" },
            { "body", "Body", -12, 12, 0, Kind::Continuous, "", "dB" }, { "clarity", "Clarity", -12, 12, 0, Kind::Continuous, "", "dB" }, { "presence", "Presence", -12, 12, 0, Kind::Continuous, "", "dB" }, { "air", "Air", -12, 12, 0, Kind::Continuous, "", "dB" },
            { "compression", "Compression", 0, 100, 0, Kind::Continuous, "", "%" }, { "deesser_amount", "De-Esser", 0, 100, 0, Kind::Continuous, "", "%" }, { "proximity", "Proximity", 0, 100, 0, Kind::Continuous, "", "%" }, { "hpf", "HPF", 20, 250, 20, Kind::Continuous, "", "Hz", true },
            { "headroom", "Headroom", -12, 12, 6, Kind::Continuous, "", "dB" }, { "wet_mix", "Mix", 0, 100, 100, Kind::Continuous, "", "%" }, { "output", "Output", -24, 24, 0, Kind::Continuous, "", "dB" },
            { "profile", "Profile", 0, 7, 0, Kind::Choice, prof }, { "morphto", "Morph Target", 0, 7, 1, Kind::Choice, prof }, { "morph", "Circuit Morph", 0, 100, 0, Kind::Continuous, "", "%" },
            { "mic", "Microphone Profile", 0, 6, 1, Kind::Choice, "DYNAMIC|CONDENSER|RIBBON|TUBE MICROPHONE|BROADCAST|HANDHELD LIVE|CUSTOM" }, { "mic_cal", "Mic Calibration", -24, 24, 0, Kind::Continuous, "", "dB" },
            { "iron", "Transformer", 0, 4, 0, Kind::Choice, "TRANSPARENT|BRITISH IRON|AMERICAN IRON|NICKEL|VINTAGE STEEL" }, { "iron_drive", "Transformer Drive", 0, 100, 0, Kind::Continuous, "", "%" },
            { "even_harmonics", "Even Harmonics", 0, 100, 50, Kind::Continuous, "", "%" }, { "odd_harmonics", "Odd Harmonics", 0, 100, 50, Kind::Continuous, "", "%" }, { "fsat", "Selective Saturation", 0, 1, 0, Kind::Toggle },
            { "sat_low", "Band Saturation - Low", 0, 100, 20, Kind::Continuous, "", "%" }, { "sat_mid", "Band Saturation - Mid", 0, 100, 25, Kind::Continuous, "", "%" }, { "sat_high", "Band Saturation - High", 0, 100, 10, Kind::Continuous, "", "%" },
            { "comp.on", "Compressor On", 0, 1, 1, Kind::Toggle }, { "comp.threshold", "Comp Threshold", -60, 0, -18, Kind::Continuous, "", "dB" }, { "comp.ratio", "Comp Ratio", 1, 10, 3, Kind::Continuous }, { "comp.attack", "Comp Attack", 0.5f, 100, 10, Kind::Continuous, "", "ms", true }, { "comp.release", "Comp Release", 20, 2000, 250, Kind::Continuous, "", "ms", true },
            { "comp.knee", "Comp Knee", 0, 12, 6, Kind::Continuous, "", "dB" }, { "comp.makeup", "Comp Makeup", 0, 24, 0, Kind::Continuous, "", "dB" }, { "comp.mix", "Compressor Mix", 0, 100, 100, Kind::Continuous, "", "%" }, { "comp.mode", "Comp Mode", 0, 1, 0, Kind::Choice, "OPTICAL|TRANSPARENT" }, { "comp.auto", "Auto Release", 0, 1, 1, Kind::Toggle },
            { "deess.on", "De-Esser On", 0, 1, 1, Kind::Toggle }, { "deess.freq", "De-Esser Frequency", 3000, 12000, 6500, Kind::Continuous, "", "Hz", true }, { "deess.threshold", "De-Esser Threshold", -60, 0, -28, Kind::Continuous, "", "dB" }, { "deess.max_reduction", "De-Esser Max Reduction", 0, 18, 6, Kind::Continuous, "", "dB" }, { "deess.release", "De-Esser Release", 10, 250, 120, Kind::Continuous, "", "ms", true }, { "deess.mode", "De-Esser Mode", 0, 1, 0, Kind::Choice, "SPLIT BAND|WIDEBAND" },
            { "plosive.on", "Plosive Control On", 0, 1, 1, Kind::Toggle }, { "plosive.sensitivity", "Plosive Sensitivity", 0, 100, 0, Kind::Continuous, "", "%" }, { "plosive.range", "Plosive Range", 40, 250, 120, Kind::Continuous, "", "Hz", true }, { "plosive.reduction", "Plosive Reduction", 0, 18, 6, Kind::Continuous, "", "dB" },
            { "breath.on", "Breath Control On", 0, 1, 1, Kind::Toggle }, { "breath.sensitivity", "Breath Sensitivity", 0, 100, 0, Kind::Continuous, "", "%" }, { "breath.reduction", "Breath Reduction", 0, 18, 4, Kind::Continuous, "", "dB" }, { "breath.release", "Breath Release", 50, 1000, 400, Kind::Continuous, "", "ms", true }, { "breath.preserve", "Breath Preserve", 0, 1, 0, Kind::Choice, "NATURAL|STRONG" },
            { "quality", "Quality", 0, 2, 1, Kind::Choice, "ULTRA LIVE|PERFORMANCE|STUDIO" }, { "os", "Oversampling", 0, 3, 2, Kind::Choice, "1x|2x|4x|8x" },
        };
        for (int s = 0; s < vocal::kStages; ++s) { const size_t o = (size_t) s * 11;
            d.push_back({ ids[o + 0].c_str(), nms[o + 0].c_str(), 0, 1, 1, Kind::Toggle }); d.push_back({ ids[o + 1].c_str(), nms[o + 1].c_str(), 0, 7, 0, Kind::Choice, tubes });
            d.push_back({ ids[o + 2].c_str(), nms[o + 2].c_str(), 0.5f, 4.f, 1.56f, Kind::Continuous, "", "V" }); d.push_back({ ids[o + 3].c_str(), nms[o + 3].c_str(), 100, 350, 250, Kind::Continuous, "", "V" }); d.push_back({ ids[o + 4].c_str(), nms[o + 4].c_str(), 10000, 220000, 100000, Kind::Continuous, "", "ohm", true });
            d.push_back({ ids[o + 5].c_str(), nms[o + 5].c_str(), 0, 100, 0, Kind::Continuous, "", "%" }); d.push_back({ ids[o + 6].c_str(), nms[o + 6].c_str(), 68000, 1500000, 1000000, Kind::Continuous, "", "ohm", true }); d.push_back({ ids[o + 7].c_str(), nms[o + 7].c_str(), 1.f, 220.f, 100.f, Kind::Continuous, "", "nF", true });
            d.push_back({ ids[o + 8].c_str(), nms[o + 8].c_str(), 0, 100, 50, Kind::Continuous, "", "%" }); d.push_back({ ids[o + 9].c_str(), nms[o + 9].c_str(), 0, 100, 15, Kind::Continuous, "", "%" }); d.push_back({ ids[o + 10].c_str(), nms[o + 10].c_str(), -48, 12, -3, Kind::Continuous, "", "dB" }); }
        define(std::move(d)); instanceId = newId();
    }
    ~VocalPedal() override { stopWorker(); }
    const char* name() const override { return "VALVE ARCHITECT VOCAL"; }
    const char* id() const override { return "vocal"; }
    void prepare(double sr, int) override { stopWorker(); fs = sr; recBusy.store(true); ch.prepare(sr, storageDir()); ch.eng.setParams(toParams()); applied = version(); recBusy.store(false); startWorker(); }
    void process(float* l, float* r, int n) noexcept override {
        const auto t0 = std::chrono::steady_clock::now(); if (n > (int) mono.size()) n = (int) mono.size();
        for (int i = 0; i < n; ++i) mono[(size_t) i] = 0.5f * (l[i] + r[i]);
        if (recBusy.load(std::memory_order_acquire)) ch.eng.process(mono.data(), n); else ch.process(mono.data(), n);   // um take em reproducao substitui o sinal que chega (mic ignorado)
        for (int i = 0; i < n; ++i) { l[i] = r[i] = mono[(size_t) i]; anaPost[(size_t) (anaW & 4095)] = mono[(size_t) i]; anaW.store(anaW.load(std::memory_order_relaxed) + 1, std::memory_order_release); }
        mIn.store(ch.eng.inputPeak()); mOut.store(ch.eng.outputPeak()); if (ch.eng.clipped()) { mClip.store(true); ch.eng.clearClip(); }
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count(), budget = 1e6 * n / (fs > 0 ? fs : 48000.0); mCpu.store((float) (0.9 * mCpu.load() + 0.1 * (us / budget)));
    }
    int drain(float* post, int maxN) noexcept { const unsigned w = anaW.load(std::memory_order_acquire); unsigned n = w - lastRead; if (n > (unsigned) maxN) { lastRead = w - (unsigned) maxN; n = (unsigned) maxN; } for (unsigned i = 0; i < n; ++i) post[i] = anaPost[(size_t) ((lastRead + i) & 4095)]; lastRead = w; return (int) n; }
    int latencySamples() const noexcept { return ch.eng.latencySamples(); } double sampleRate() const noexcept { return fs; }
    vocal::Channel& channel() noexcept { return ch; }
    std::string storageDir() const { return storageBase + "/" + instanceId; }
    void setStorageBase(const std::string& b) { storageBase = b; }   // antes do prepare (testes usam uma pasta temporaria)
    std::string instance() const { return instanceId; }
    std::atomic<float> mIn{0.f}, mOut{0.f}, mCpu{0.f}; std::atomic<bool> mClip{false};
    vocal::VocalParams toParams() const noexcept { return buildParams(); } void fromParams(const vocal::VocalParams& p) noexcept { writeParams(p); }
    // estado extra do projeto: so o id de armazenamento (a pasta dos takes). Takes e transporte NAO fazem parte dos presets/parametros.
    std::string saveBlob() const override { return instanceId; }
    void loadBlob(const std::string& b) override { if (b.empty() || b == instanceId || b.size() > 64) return; for (char c : b) if (!std::isalnum((unsigned char) c)) return; instanceId = b; if (fs > 0) { recBusy.store(true); std::this_thread::sleep_for(std::chrono::milliseconds(30)); ch.rec.prepare(fs, storageDir()); recBusy.store(false); } }
private:
    static std::string newId() { std::random_device rd; std::mt19937_64 g(((uint64_t) rd() << 32) ^ rd()); char b[40]; std::snprintf(b, sizeof b, "%016llx", (unsigned long long) g()); return b; }
    static std::vector<std::string> makeNames() { std::vector<std::string> v; static const char* nk[11] = { "On", "Tube", "Bias", "Plate Voltage", "Plate Resistance", "Cathode Bypass", "Grid Resistance", "Coupling Cap", "Clipping Symmetry", "Saturation", "Interstage Level" }; for (int s = 1; s <= vocal::kStages; ++s) for (int k = 0; k < 11; ++k) v.push_back("V" + std::to_string(s) + " - " + nk[k]); return v; }
    static std::vector<std::string> makeIds() { std::vector<std::string> v; static const char* suf[11] = { "on", "tube", "bias", "bplus", "rp", "ck", "rg", "cc", "sym", "sat", "lvl" }; for (int s = 1; s <= vocal::kStages; ++s) for (int k = 0; k < 11; ++k) v.push_back("v" + std::to_string(s) + "_" + suf[k]); return v; }
    vocal::VocalParams buildParams() const noexcept {
        auto v = [&](const char* k) { return get(k); }; vocal::VocalParams p;
        p.inputTrimDb = v("input_trim"); p.gainDb = v("gain"); p.tubeDrive = v("tube_drive") / 100.f; p.warmth = v("warmth") / 100.f; p.bodyDb = v("body"); p.clarityDb = v("clarity"); p.presenceDb = v("presence"); p.airDb = v("air"); p.compression = v("compression") / 100.f; p.deesser = v("deesser_amount") / 100.f; p.proximity = v("proximity") / 100.f; p.hpfHz = v("hpf"); p.headroomDb = v("headroom"); p.mix = v("wet_mix") / 100.f; p.outputDb = v("output");
        p.profile = (vocal::Profile) (int) v("profile"); p.morphTarget = (vocal::Profile) (int) v("morphto"); p.morph = v("morph") / 100.f; p.mic = (vocal::Mic) (int) v("mic"); p.micCalDb = v("mic_cal"); p.iron = (vocal::Iron) (int) v("iron"); p.ironDrive = v("iron_drive") / 100.f;
        p.even = v("even_harmonics") / 100.f; p.odd = v("odd_harmonics") / 100.f; p.freqSat = v("fsat") >= .5f; p.fsDrive = { v("sat_low") / 100.f, v("sat_mid") / 100.f, v("sat_high") / 100.f };
        p.compOn = v("comp.on") >= .5f; p.compThr = v("comp.threshold"); p.compRatio = v("comp.ratio"); p.compAtk = v("comp.attack"); p.compRel = v("comp.release"); p.compKnee = v("comp.knee"); p.compMakeup = v("comp.makeup"); p.compMix = v("comp.mix") / 100.f; p.compMode = (vocal::CompMode) (int) v("comp.mode"); p.autoRelease = v("comp.auto") >= .5f;
        p.deessOn = v("deess.on") >= .5f; p.deessFreq = v("deess.freq"); p.deessThr = v("deess.threshold"); p.deessMax = v("deess.max_reduction"); p.deessRel = v("deess.release"); p.deessMode = (vocal::DeessMode) (int) v("deess.mode");
        p.plosOn = v("plosive.on") >= .5f; p.plosSens = v("plosive.sensitivity") / 100.f; p.plosRange = v("plosive.range"); p.plosRed = v("plosive.reduction"); p.breathOn = v("breath.on") >= .5f; p.breathSens = v("breath.sensitivity") / 100.f; p.breathRed = v("breath.reduction"); p.breathRel = v("breath.release"); p.preserve = (vocal::Preserve) (int) v("breath.preserve");
        p.quality = (valve::Quality) (int) v("quality"); static const int osv[4] = { 1, 2, 4, 8 }; p.oversampling = osv[(int) v("os") & 3];
        for (int s = 0; s < vocal::kStages; ++s) { auto& st = p.stage[(size_t) s]; const std::string k = "v" + std::to_string(s + 1) + "_"; auto g = [&](const char* x) { return get((k + x).c_str()); };
            st.enabled = g("on") >= .5f; st.tube = (valve::TubeType) (int) g("tube"); st.bias = g("bias"); st.plateVoltage = g("bplus"); st.plateResistance = g("rp"); st.cathodeBypass = g("ck") / 100.0; st.gridResistance = g("rg"); st.couplingCapacitance = g("cc") * 1e-9; st.clippingSymmetry = g("sym") / 100.0; st.saturation = g("sat") / 100.0; st.interstageLevel = std::pow(10.0, g("lvl") / 20.0); }
        return p;
    }
    void writeParams(const vocal::VocalParams& p) noexcept {
        auto st = [&](const char* k, float v) { const int i = indexOf(k); if (i >= 0 && std::fabs(get(i) - v) > 1e-5f) set(i, v); };
        st("input_trim", p.inputTrimDb); st("gain", p.gainDb); st("tube_drive", p.tubeDrive * 100.f); st("warmth", p.warmth * 100.f); st("body", p.bodyDb); st("clarity", p.clarityDb); st("presence", p.presenceDb); st("air", p.airDb); st("compression", p.compression * 100.f); st("deesser_amount", p.deesser * 100.f); st("proximity", p.proximity * 100.f); st("hpf", p.hpfHz); st("headroom", p.headroomDb); st("wet_mix", p.mix * 100.f); st("output", p.outputDb);
        st("profile", (float) (int) p.profile); st("morphto", (float) (int) p.morphTarget); st("morph", p.morph * 100.f); st("mic", (float) (int) p.mic); st("mic_cal", p.micCalDb); st("iron", (float) (int) p.iron); st("iron_drive", p.ironDrive * 100.f);
        st("even_harmonics", p.even * 100.f); st("odd_harmonics", p.odd * 100.f); st("fsat", p.freqSat); st("sat_low", p.fsDrive[0] * 100.f); st("sat_mid", p.fsDrive[1] * 100.f); st("sat_high", p.fsDrive[2] * 100.f);
        st("comp.on", p.compOn); st("comp.threshold", p.compThr); st("comp.ratio", p.compRatio); st("comp.attack", p.compAtk); st("comp.release", p.compRel); st("comp.knee", p.compKnee); st("comp.makeup", p.compMakeup); st("comp.mix", p.compMix * 100.f); st("comp.mode", (float) (int) p.compMode); st("comp.auto", p.autoRelease);
        st("deess.on", p.deessOn); st("deess.freq", p.deessFreq); st("deess.threshold", p.deessThr); st("deess.max_reduction", p.deessMax); st("deess.release", p.deessRel); st("deess.mode", (float) (int) p.deessMode);
        st("plosive.on", p.plosOn); st("plosive.sensitivity", p.plosSens * 100.f); st("plosive.range", p.plosRange); st("plosive.reduction", p.plosRed); st("breath.on", p.breathOn); st("breath.sensitivity", p.breathSens * 100.f); st("breath.reduction", p.breathRed); st("breath.release", p.breathRel); st("breath.preserve", (float) (int) p.preserve);
        st("quality", (float) (int) p.quality); st("os", p.oversampling >= 8 ? 3.f : (p.oversampling >= 4 ? 2.f : (p.oversampling >= 2 ? 1.f : 0.f)));
        for (int s = 0; s < vocal::kStages; ++s) { const auto& q = p.stage[(size_t) s]; const std::string k = "v" + std::to_string(s + 1) + "_"; auto sb = [&](const char* x, double v) { st((k + x).c_str(), (float) v); };
            sb("on", q.enabled); sb("tube", (double) (int) q.tube); sb("bias", q.bias); sb("bplus", q.plateVoltage); sb("rp", q.plateResistance); sb("ck", q.cathodeBypass * 100.0); sb("rg", q.gridResistance); sb("cc", q.couplingCapacitance * 1e9); sb("sym", q.clippingSymmetry * 100.0); sb("sat", q.saturation * 100.0); sb("lvl", 20.0 * std::log10(std::max(q.interstageLevel, 1e-6))); }
    }
    void startWorker() { std::lock_guard<std::mutex> lk(wm); quit = false; worker = std::thread([this] { loop(); }); }
    void stopWorker() { { std::lock_guard<std::mutex> lk(wm); quit = true; } wcv.notify_all(); if (worker.joinable()) worker.join(); }
    void loop() { std::unique_lock<std::mutex> lk(wm); while (!quit) { wcv.wait_for(lk, std::chrono::milliseconds(8)); if (quit) break; const uint32_t v = version(); if (v != applied) { applied = v; lk.unlock(); ch.eng.setParams(buildParams()); lk.lock(); } } }
    vocal::Channel ch; double fs = 48000.0; uint32_t applied = 0; std::array<float, 8192> mono{}; std::array<float, 4096> anaPost{}; std::atomic<unsigned> anaW{0}; unsigned lastRead = 0; std::atomic<bool> recBusy{false};
    std::string instanceId, storageBase = (std::getenv("HOME") ? std::string(std::getenv("HOME")) : std::string("/tmp")) + "/Library/Application Support/PEDALBOARD/vocal-takes";
    std::thread worker; std::mutex wm; std::condition_variable wcv; bool quit = true;
};

} // namespace pb

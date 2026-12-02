#pragma once
// Adaptador do MORPH EQ (equalizador criativo) para a cadeia. Usa o motor do repositorio equalizer sem alteracoes.
// Estereo (l, r processados direto). Os 6 grupos de banda viram parametros b1_* ... b6_*.
#include <array>
#include <atomic>
#include <string>
#include "Pedal.h"
#include "EQ/EqEngine.h"

namespace pb {

class EqPedal : public Pedal {
public:
    EqPedal() {
        static const std::vector<std::string> ids = makeIds(), nms = makeNames();   // ids e nomes estaveis (ParamDesc guarda ponteiros)
        std::vector<ParamDesc> d = {
            { "trim", "Input Trim", -24, 24, 0, Kind::Continuous, "", "dB" },
            { "gateon", "Noise Gate", 0, 1, 0, Kind::Toggle },
            { "gatethr", "Gate Threshold", -90, -20, -60, Kind::Continuous, "", "dB" },
            { "hpfon", "HPF On", 0, 1, 0, Kind::Toggle }, { "hpf", "HPF", 20, 2000, 20, Kind::Continuous, "", "Hz", true }, { "hpfres", "HPF Resonance", 0, 100, 0, Kind::Continuous, "", "%" }, { "hpfslope", "HPF Slope", 0, 2, 1, Kind::Choice, "12|24|48 dB/oct" },
            { "lpfon", "LPF On", 0, 1, 0, Kind::Toggle }, { "lpf", "LPF", 500, 22000, 20000, Kind::Continuous, "", "Hz", true }, { "lpfres", "LPF Resonance", 0, 100, 0, Kind::Continuous, "", "%" }, { "lpfslope", "LPF Slope", 0, 2, 1, Kind::Choice, "12|24|48 dB/oct" },
            { "formant", "Formant Shift", -12, 12, 0, Kind::Continuous, "", "st" }, { "fmode", "Formant Mode (latency)", 0, 1, 0, Kind::Toggle },
            { "tilt", "Tilt EQ", -12, 12, 0, Kind::Continuous, "", "dB" },
            { "topology", "Topology", 0, 2, 0, Kind::Choice, "PURE SURGICAL|VINTAGE CONSOLE|OVERDRIVEN TUBE" },
            { "tdrive", "Tube Drive", 0, 100, 0, Kind::Continuous, "", "%" }, { "warmth", "Warmth", 0, 100, 0, Kind::Continuous, "", "%" },
            { "blend", "Parallel Blend", 0, 100, 100, Kind::Continuous, "", "%" }, { "output", "Output Trim", -12, 12, 0, Kind::Continuous, "", "dB" }, { "autogain", "Auto-Gain RMS", 0, 1, 0, Kind::Toggle },
            { "chmode", "Channel Mode", 0, 2, 0, Kind::Choice, "STEREO|DUAL-MONO|MID-SIDE" }, { "lforate", "LFO Rate", 0.02f, 30, 1, Kind::Continuous, "", "Hz", true },
        };
        static const char* names[6] = { "SUB/LOW", "LOW-MID", "MID", "UPPER-MID", "PRESENCE", "AIR" }; const float f[6] = { 60, 200, 800, 2500, 6000, 12000 }; const float tp[6] = { 0, 1, 1, 1, 1, 2 };
        for (int b = 0; b < 6; ++b) { const size_t o = (size_t) b * 11; const char* n = names[b];
            d.push_back({ ids[o + 0].c_str(), nms[o + 0].c_str(), 1, 1, 1, Kind::Toggle }); d.back().def = 1; d.back().lo = 0; d.back().hi = 1;
            d.push_back({ ids[o + 1].c_str(), nms[o + 1].c_str(), 0, 3, tp[b], Kind::Choice, "LOW SHELF|PEAK|HIGH SHELF|NOTCH" });
            d.push_back({ ids[o + 2].c_str(), nms[o + 2].c_str(), 20, 20000, f[b], Kind::Continuous, "", "Hz", true });
            d.push_back({ ids[o + 3].c_str(), nms[o + 3].c_str(), -36, 36, 0, Kind::Continuous, "", "dB" });
            d.push_back({ ids[o + 4].c_str(), nms[o + 4].c_str(), 0.1f, 25, 1, Kind::Continuous, "", "", true });
            d.push_back({ ids[o + 5].c_str(), nms[o + 5].c_str(), 0, 2, 0, Kind::Choice, "OFF|COMPRESS|EXPAND" });
            d.push_back({ ids[o + 6].c_str(), nms[o + 6].c_str(), -60, 0, -24, Kind::Continuous, "", "dB" });
            d.push_back({ ids[o + 7].c_str(), nms[o + 7].c_str(), 0, 100, 0, Kind::Continuous, "", "%" });
            d.push_back({ ids[o + 8].c_str(), nms[o + 8].c_str(), 0, 100, 0, Kind::Continuous, "", "%" });
            d.push_back({ ids[o + 9].c_str(), nms[o + 9].c_str(), 0, 1, 0, Kind::Choice, "ENVELOPE|LFO" });
            d.push_back({ ids[o + 10].c_str(), nms[o + 10].c_str(), 0, 1, 0, Kind::Choice, "FREQUENCY|GAIN" }); (void) n; }
        define(std::move(d));
    }
    const char* name() const override { return "MORPH-EQ"; }
    const char* id() const override { return "equalizer"; }
    void prepare(double sr, int) override { engine.prepare(sr); applyParams(); }
    int latencySamples() const noexcept override { return engine.latencySamples(); }
    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) applyParams();
        for (int i = 0; i < n; ++i) { anaPre[(size_t) (anaW & 4095)] = 0.5f * (l[i] + r[i]); float a = l[i], b = r[i]; engine.processFrame(a, b); l[i] = a; r[i] = b; anaPost[(size_t) (anaW & 4095)] = 0.5f * (a + b); anaW.store(anaW.load(std::memory_order_relaxed) + 1, std::memory_order_release); }
        mIn.store(engine.inputPeak()); mOut.store(engine.outputPeak());
    }
    // amostras novas (entrada/saida) desde a ultima chamada, para o analisador do painel (ate maxN)
    int drain(float* pre, float* post, int maxN) noexcept { const unsigned w = anaW.load(std::memory_order_acquire); unsigned n = w - lastRead; if (n > (unsigned) maxN) { lastRead = w - (unsigned) maxN; n = (unsigned) maxN; } for (unsigned i = 0; i < n; ++i) { pre[i] = anaPre[(size_t) ((lastRead + i) & 4095)]; post[i] = anaPost[(size_t) ((lastRead + i) & 4095)]; } lastRead = w; return (int) n; }
    std::atomic<float> mIn{0.f}, mOut{0.f};
    eq::EqParams toEq() const { return buildParams(); }
    void fromEq(const eq::EqParams& p) noexcept { writeParams(p); }
private:
    static std::vector<std::string> makeNames() { std::vector<std::string> v; static const char* nb[6] = { "1 SUB/LOW", "2 LOW-MID", "3 MID", "4 UPPER-MID", "5 PRESENCE", "6 AIR" }; static const char* nk[11] = { "On", "Type", "Freq", "Gain", "Q", "Dynamic", "Dyn Threshold", "Saturation", "Mod Depth", "Mod Source", "Mod Target" }; for (int b = 0; b < 6; ++b) for (int k = 0; k < 11; ++k) v.push_back(std::string("Band ") + nb[b] + " - " + nk[k]); return v; }
    static std::vector<std::string> makeIds() { std::vector<std::string> v; static const char* suf[11] = { "on", "type", "freq", "gain", "q", "dyn", "dynthr", "sat", "mod", "modsrc", "modtgt" }; for (int b = 1; b <= 6; ++b) for (int k = 0; k < 11; ++k) v.push_back("b" + std::to_string(b) + "_" + suf[k]); return v; }
    eq::EqParams buildParams() const noexcept {
        auto v = [&](const char* k) { return get(k); }; eq::EqParams p;
        p.inputTrimDb = v("trim"); p.gateOn = v("gateon") >= .5f; p.gateThrDb = v("gatethr");
        p.hpfOn = v("hpfon") >= .5f; p.hpfHz = v("hpf"); p.hpfRes = v("hpfres") / 100.f; p.hpfSlope = (int) v("hpfslope"); p.lpfOn = v("lpfon") >= .5f; p.lpfHz = v("lpf"); p.lpfRes = v("lpfres") / 100.f; p.lpfSlope = (int) v("lpfslope");
        p.formantSemi = v("formant"); p.formantMode = v("fmode") >= .5f; p.tiltDb = v("tilt"); p.topology = (int) v("topology"); p.drive01 = v("tdrive") / 100.f; p.warmth01 = v("warmth") / 100.f;
        p.blend01 = v("blend") / 100.f; p.outputDb = v("output"); p.autoGain = v("autogain") >= .5f; p.channelMode = (int) v("chmode"); p.lfoRateHz = v("lforate");
        for (int b = 0; b < 6; ++b) { auto& bp = p.band[(size_t) b]; const std::string s = "b" + std::to_string(b + 1) + "_"; auto g = [&](const char* k) { return get((s + k).c_str()); };
            bp.on = g("on") >= .5f; bp.type = (eq::BandType) (int) g("type"); bp.freq = g("freq"); bp.gainDb = g("gain"); bp.q = g("q"); bp.dynMode = (int) g("dyn"); bp.dynThrDb = g("dynthr"); bp.drive01 = g("sat") / 100.f; bp.mod01 = g("mod") / 100.f; bp.modSrc = (int) g("modsrc"); bp.modTarget = (int) g("modtgt"); }
        return p;
    }
    void writeParams(const eq::EqParams& p) noexcept {
        auto st = [&](const char* k, float v) { const int i = indexOf(k); if (i >= 0 && std::fabs(get(i) - v) > 1e-5f) set(i, v); };
        st("trim", p.inputTrimDb); st("gateon", p.gateOn); st("gatethr", p.gateThrDb); st("hpfon", p.hpfOn); st("hpf", p.hpfHz); st("hpfres", p.hpfRes * 100.f); st("hpfslope", (float) p.hpfSlope); st("lpfon", p.lpfOn); st("lpf", p.lpfHz); st("lpfres", p.lpfRes * 100.f); st("lpfslope", (float) p.lpfSlope);
        st("formant", p.formantSemi); st("fmode", p.formantMode); st("tilt", p.tiltDb); st("topology", (float) p.topology); st("tdrive", p.drive01 * 100.f); st("warmth", p.warmth01 * 100.f); st("blend", p.blend01 * 100.f); st("output", p.outputDb); st("autogain", p.autoGain); st("chmode", (float) p.channelMode); st("lforate", p.lfoRateHz);
        for (int b = 0; b < 6; ++b) { const auto& q = p.band[(size_t) b]; const std::string s = "b" + std::to_string(b + 1) + "_"; auto sb = [&](const char* k, float v) { st((s + k).c_str(), v); };
            sb("on", q.on); sb("type", (float) (int) q.type); sb("freq", q.freq); sb("gain", q.gainDb); sb("q", q.q); sb("dyn", (float) q.dynMode); sb("dynthr", q.dynThrDb); sb("sat", q.drive01 * 100.f); sb("mod", q.mod01 * 100.f); sb("modsrc", (float) q.modSrc); sb("modtgt", (float) q.modTarget); }
    }
    void applyParams() noexcept { applied = version(); engine.setParams(buildParams()); }
    eq::EqEngine engine; uint32_t applied = 0; std::array<float, 4096> anaPre{}, anaPost{}; std::atomic<unsigned> anaW{0}; unsigned lastRead = 0;
};

} // namespace pb

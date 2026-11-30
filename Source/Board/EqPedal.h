#pragma once
// Adaptador do MORPH EQ (equalizador criativo) para a cadeia. Usa o motor do repositorio equalizer sem alteracoes.
// Estereo (l, r processados direto). Os 6 grupos de banda viram parametros b1_* ... b6_*.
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
    void process(float* l, float* r, int n) noexcept override { if (version() != applied) applyParams(); engine.process(l, r, n); mIn.store(engine.inputPeak()); mOut.store(engine.outputPeak()); }
    std::atomic<float> mIn{0.f}, mOut{0.f};
private:
    static std::vector<std::string> makeNames() { std::vector<std::string> v; static const char* nb[6] = { "1 SUB/LOW", "2 LOW-MID", "3 MID", "4 UPPER-MID", "5 PRESENCE", "6 AIR" }; static const char* nk[11] = { "On", "Type", "Freq", "Gain", "Q", "Dynamic", "Dyn Threshold", "Saturation", "Mod Depth", "Mod Source", "Mod Target" }; for (int b = 0; b < 6; ++b) for (int k = 0; k < 11; ++k) v.push_back(std::string("Band ") + nb[b] + " - " + nk[k]); return v; }
    static std::vector<std::string> makeIds() { std::vector<std::string> v; static const char* suf[11] = { "on", "type", "freq", "gain", "q", "dyn", "dynthr", "sat", "mod", "modsrc", "modtgt" }; for (int b = 1; b <= 6; ++b) for (int k = 0; k < 11; ++k) v.push_back("b" + std::to_string(b) + "_" + suf[k]); return v; }
    void applyParams() noexcept {
        applied = version(); auto v = [&](const char* k) { return get(k); }; eq::EqParams p;
        p.inputTrimDb = v("trim"); p.gateOn = v("gateon") >= .5f; p.gateThrDb = v("gatethr");
        p.hpfOn = v("hpfon") >= .5f; p.hpfHz = v("hpf"); p.hpfRes = v("hpfres") / 100.f; p.hpfSlope = (int) v("hpfslope"); p.lpfOn = v("lpfon") >= .5f; p.lpfHz = v("lpf"); p.lpfRes = v("lpfres") / 100.f; p.lpfSlope = (int) v("lpfslope");
        p.formantSemi = v("formant"); p.formantMode = v("fmode") >= .5f; p.tiltDb = v("tilt"); p.topology = (int) v("topology"); p.drive01 = v("tdrive") / 100.f; p.warmth01 = v("warmth") / 100.f;
        p.blend01 = v("blend") / 100.f; p.outputDb = v("output"); p.autoGain = v("autogain") >= .5f; p.channelMode = (int) v("chmode"); p.lfoRateHz = v("lforate");
        for (int b = 0; b < 6; ++b) { auto& bp = p.band[(size_t) b]; const std::string s = "b" + std::to_string(b + 1) + "_"; auto g = [&](const char* k) { return get((s + k).c_str()); };
            bp.on = g("on") >= .5f; bp.type = (eq::BandType) (int) g("type"); bp.freq = g("freq"); bp.gainDb = g("gain"); bp.q = g("q"); bp.dynMode = (int) g("dyn"); bp.dynThrDb = g("dynthr"); bp.drive01 = g("sat") / 100.f; bp.mod01 = g("mod") / 100.f; bp.modSrc = (int) g("modsrc"); bp.modTarget = (int) g("modtgt"); }
        engine.setParams(p);
    }
    eq::EqEngine engine; uint32_t applied = 0;
};

} // namespace pb

#pragma once
// Adaptador do ED AUDIO CHRONOS DELAY (delay multidimensional, 30 modos, dois engines A/B) para a cadeia. Usa o nucleo do repositorio delay (header-only, namespace chronos).
// Os parametros do pedal SAO a tabela do nucleo (ids estaveis: g<n> global, a<n>/b<n> engine A/B): nada e duplicado nem desalinhado.
// Taps do designer, passos do sequenciador e curvas de evolucao ficam em Extras (editados pela interface, publicados por Mailbox) e vao no estado do projeto (saveBlob/loadBlob).
// Bypass: o pedal trata o proprio (handlesBypass): a entrada entra no delay com rampa de 10 ms e o dry passa direto => as repeticoes em andamento terminam naturalmente (cauda).
#include <atomic>
#include <cstring>
#include <string>
#include <vector>
#include <juce_core/juce_core.h>
#include "Pedal.h"
#include "../../external/delay/Source/Chronos/Processor.h"

namespace pb {

class ChronosPedal : public Pedal {
public:
    ChronosPedal() {
        const auto& T = table(); std::vector<ParamDesc> d; d.reserve(T.size());
        for (const auto& e : T) d.push_back({ e.id.c_str(), e.name.c_str(), e.lo, e.hi, e.def, e.kind, e.choices.c_str(), e.unit.c_str(), e.log });
        define(std::move(d)); map.reserve(T.size()); for (const auto& e : T) map.push_back(e.cid);
    }
    const char* name() const override { return "CHRONOS DELAY"; }
    const char* id() const override { return "chronos"; }
    bool handlesBypass() const noexcept override { return true; }
    int latencySamples() const noexcept override { return pr.latencySamples(); }
    void prepare(double sr, int maxBlock) override { fs = sr; pr.prepare(sr, maxBlock); applied = 0; extras.store(false); applyParams(); pr.setExtras(ex); bg = bypass.load() ? 0.f : 1.f; }
    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) applyParams();
        for (int off = 0; off < n; off += kChunk) processChunk(l + off, r + off, std::min(kChunk, n - off));
    }
    // ---- interface ----
    chronos::Processor& proc() noexcept { return pr; }
    chronos::Extras& editExtras() noexcept { return ex; }          // thread da interface: edita e chama commitExtras()
    void commitExtras() { pr.setExtras(ex); extras.store(true); ver2.fetch_add(1); }
    uint32_t extrasVersion() const noexcept { return ver2.load(); }
    void setHostTempo(double bpm, bool ok) noexcept { pr.setHostTempo(bpm, ok); }
    std::atomic<float> mIn{ 0.f }, mOut{ 0.f };
    static int chronosId(int pbIndex) noexcept { const auto& T = table(); return pbIndex >= 0 && pbIndex < (int) T.size() ? T[(size_t) pbIndex].cid : -1; }
    int pbIndexOfChronos(int cid) const noexcept { for (size_t i = 0; i < map.size(); ++i) if (map[i] == cid) return (int) i; return -1; }
    float getC(int cid) const noexcept { const int i = pbIndexOfChronos(cid); return i < 0 ? 0.f : get(i); }
    void setC(int cid, float v) noexcept { const int i = pbIndexOfChronos(cid); if (i >= 0) set(i, v); }

    std::string saveBlob() const override {
        std::string s; const uint32_t magic = 0x43485231u, sz = (uint32_t) sizeof(chronos::Extras); s.append((const char*) &magic, 4); s.append((const char*) &sz, 4); s.append((const char*) &ex, sizeof ex);
        return juce::Base64::toBase64(s.data(), s.size()).toStdString();
    }
    void loadBlob(const std::string& b64) override {
        juce::MemoryOutputStream out; if (!juce::Base64::convertFromBase64(out, juce::String(b64))) return; const auto sz = out.getDataSize(); const char* p = (const char*) out.getData();
        uint32_t magic = 0, n = 0; if (sz < 8 + sizeof(chronos::Extras)) return; std::memcpy(&magic, p, 4); std::memcpy(&n, p + 4, 4); if (magic != 0x43485231u || n != sizeof(chronos::Extras)) return;
        std::memcpy(&ex, p + 8, sizeof ex); sanitizeExtras(); commitExtras();
    }

private:
    static constexpr int kChunk = 4096;
    void processChunk(float* l, float* r, int n) noexcept {
        const float target = bypass.load(std::memory_order_relaxed) ? 0.f : 1.f; const float step = 1.f / (0.010f * (float) fs);
        // entrada do delay = entrada x rampa; o que falta para o dry inteiro (1-g) soma-se por fora: bypass total = dry + cauda, sem clique
        for (int i = 0; i < n; ++i) { bg += std::max(-step, std::min(step, target - bg)); dryL[(size_t) i] = l[i]; dryR[(size_t) i] = r[i]; gain[(size_t) i] = bg; l[i] *= bg; r[i] *= bg; }
        pr.process(l, r, n);
        float pi = 0, po = 0;
        for (int i = 0; i < n; ++i) { const float k = 1.f - gain[(size_t) i]; l[i] += dryL[(size_t) i] * k; r[i] += dryR[(size_t) i] * k; pi = std::max(pi, std::max(std::fabs(dryL[(size_t) i]), std::fabs(dryR[(size_t) i]))); po = std::max(po, std::max(std::fabs(l[i]), std::fabs(r[i]))); }
        mIn.store(std::max(pi, mIn.load() * 0.9f)); mOut.store(std::max(po, mOut.load() * 0.9f));
    }
    struct Entry { std::string id, name, choices, unit; float lo, hi, def; Kind kind; bool log; int cid; };
    static std::string joinNames(const std::vector<std::string>& v) { std::string s; for (size_t i = 0; i < v.size(); ++i) { if (i) s += '|'; s += v[i]; } return s; }
    static const std::vector<Entry>& table() {
        static const std::vector<Entry> T = [] {
            using namespace chronos; std::vector<Entry> t; const Params dflt = Params::defaults();
            std::vector<std::string> modes = { "Classic Analog BBD", "Vintage Analog", "Tube Analog", "Classic Tape", "Multi-Head Tape", "Magnetic Drum", "Oil Can", "Vintage Digital", "Crystal Digital", "Studio Digital", "Dual Delay", "Ping-Pong", "Slapback", "Ratio Delay", "Stereo Cross Delay", "Dynamic Ducking", "MultiTap 32", "Rhythmic Pattern", "Euclidean Delay", "Sequence Delay", "Reverse Delay", "Swelling Delay", "Shimmer Delay", "Harmonic Delay", "Granular Delay", "Spectral Delay", "Diffuse Delay", "Glitch Delay", "Infinite Freeze", "CHRONOS Hybrid" };
            std::vector<std::string> subs; { const char* b[9] = { "1/64", "1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" }; for (int i = 0; i < 9; ++i) { subs.push_back(b[i]); subs.push_back(std::string(b[i]) + " dotted"); subs.push_back(std::string(b[i]) + " triplet"); } }
            std::vector<std::string> pats = { "Quarter-ish", "Syncopated", "Shuffle", "Offbeat", "Gallop", "Eighths", "Sparse", "Clave" };
            auto add = [&](const std::string& id, const std::string& nm, int cid) {
                const ParamDef& d = def(cid); Entry e; e.id = id; e.name = nm; e.lo = d.lo; e.hi = d.hi; e.def = dflt.get(cid); e.cid = cid; e.kind = Kind::Continuous; e.log = false;
                std::string n = d.name; const size_t u = n.rfind(' '); static const char* units[] = { "dB", "%", "ms", "Hz", "st", "cents", "x", "s", "BPM" };
                if (u != std::string::npos) { const std::string tail = n.substr(u + 1); for (auto* q : units) if (tail == q) { e.unit = q; e.name = nm.substr(0, nm.size() - tail.size() - 1); } }
                if (d.lo == 0 && d.hi == 1) e.kind = Kind::Toggle; else if (d.lo > 0 && d.hi / d.lo >= 20.f) e.log = true;
                t.push_back(e); };
            auto choice = [&](Entry& e, const std::string& list) { e.kind = Kind::Choice; e.choices = list; e.log = false; e.unit.clear(); };
            for (int i = 0; i < kGlobalUsed; ++i) { add("g" + std::to_string(i), def(i).name, i); Entry& e = t.back();
                if (i == gRouting) choice(e, "Parallel|Series|Cross|Split"); else if (i == gOversample) choice(e, "1x|2x|4x|8x"); else if (i == gTubeChar) choice(e, "Clean|Vintage|Aggressive");
                else if (i == gTempoSrc) choice(e, "Host|Manual|Tap"); else if (i == gSeqMode) choice(e, "Forward|Reverse|Ping-pong|Random"); else if (i == gSeqDest) choice(e, "A|B|A+B"); else if (i == gSeqStep) choice(e, joinNames(subs));
                if (e.kind == Kind::Continuous && std::string(def(i).name).find("(") != std::string::npos && (int) def(i).hi - (int) def(i).lo < 8 && def(i).hi == std::floor(def(i).hi)) { /* demais discretos ficam continuos arredondados pelo host */ } }
            for (int eng = 0; eng < 2; ++eng) for (int i = 0; i < kEngUsed; ++i) { const int cid = engId(eng, i); add(std::string(eng ? "b" : "a") + std::to_string(i), std::string(eng ? "B " : "A ") + def(cid).name, cid); Entry& e = t.back();
                if (i == eMode) choice(e, joinNames(modes)); else if (i == eSub) choice(e, joinNames(subs)); else if (i == eTapPat) choice(e, joinNames(pats)); }
            return t; }();
        return T;
    }
    void sanitizeExtras() {
        using namespace chronos; for (auto& t : ex.designer.t) { t.offsetMs = std::max(0.f, std::min((float) kMaxDelayMs, std::isfinite(t.offsetMs) ? t.offsetMs : 0.f)); t.gainDb = std::max(-60.f, std::min(6.f, std::isfinite(t.gainDb) ? t.gainDb : 0.f)); t.pan = std::max(-100.f, std::min(100.f, std::isfinite(t.pan) ? t.pan : 0.f)); t.engine = t.engine ? 1 : 0; t.prob = std::max(0.f, std::min(100.f, std::isfinite(t.prob) ? t.prob : 100.f)); t.low = std::max(20.f, std::min(20000.f, std::isfinite(t.low) ? t.low : 20.f)); t.high = std::max(20.f, std::min(20000.f, std::isfinite(t.high) ? t.high : 20000.f)); t.pitch = std::max(-24.f, std::min(24.f, std::isfinite(t.pitch) ? t.pitch : 0.f)); t.detune = std::max(-50.f, std::min(50.f, std::isfinite(t.detune) ? t.detune : 0.f)); t.saturation = std::max(0.f, std::min(100.f, std::isfinite(t.saturation) ? t.saturation : 0.f)); }
        for (auto& s : ex.seq.s) { s.gainDb = std::max(-60.f, std::min(6.f, std::isfinite(s.gainDb) ? s.gainDb : 0.f)); s.pan = std::max(-100.f, std::min(100.f, std::isfinite(s.pan) ? s.pan : 0.f)); s.pitch = std::max(-24.f, std::min(24.f, std::isfinite(s.pitch) ? s.pitch : 0.f)); s.prob = std::max(0.f, std::min(100.f, std::isfinite(s.prob) ? s.prob : 100.f)); s.sub = std::max(-1, std::min(26, s.sub)); s.dest = std::max(-1, std::min(2, s.dest)); }
        for (auto& c : ex.evo.c) { c.n = std::max(2, std::min(8, c.n)); for (int i = 0; i < 8; ++i) { c.x[(size_t) i] = std::max(0.f, std::min(1.f, std::isfinite(c.x[(size_t) i]) ? c.x[(size_t) i] : 0.f)); c.y[(size_t) i] = std::max(0.f, std::min(1.f, std::isfinite(c.y[(size_t) i]) ? c.y[(size_t) i] : 0.f)); } }
    }
    void applyParams() { chronos::Params p = chronos::Params::defaults(); for (size_t i = 0; i < map.size(); ++i) p.set(map[i], get((int) i)); pr.setParams(p); applied = version(); }
    double fs = 48000; chronos::Processor pr; chronos::Extras ex; std::vector<int> map; uint32_t applied = 0; std::atomic<bool> extras{ false }; std::atomic<uint32_t> ver2{ 0 };
    float bg = 1.f; std::array<float, kChunk> dryL{}, dryR{}, gain{};
};

} // namespace pb

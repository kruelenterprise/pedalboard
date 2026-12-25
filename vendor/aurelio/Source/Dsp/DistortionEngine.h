#pragma once
// DistortionEngine: complete signal chain of the spec (PureSignal -> PureSilence -> Tight/Boost -> 12AX7 x4 -> tone stack -> EL34 -> output).
// Header-only and headless (juce_dsp only), so it can be unit-tested without a plugin host.
// STATUS: first engine version. Circuit models are simplified/prototype; final calibration needs listening tests with the artist.
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <memory>
#include "Filters.h"
#include "PureSilence.h"
#include "ValveStages.h"
#include "LevelComp.h"

namespace ald::dsp {

enum class Mode { Classic = 0, HighGain = 1, UltraGain = 2 };
enum class Quality { Live = 0, HD = 1, Studio = 2, Master = 3 };

struct EngineParams {   // same ranges as spec/parameters.json
    double inputDb = 0, gain = 78, tight = 55, boostDb = 6, bias = 0, bass = 5, middle = 5, treble = 5, presence = 5, depth = 5,
           master = 50, sag = 30, resonance = 50, outputDb = 0, gateThresholdDb = -65, gateReleaseMs = 180;
    bool gateAdaptive = true, bypass = false, boostEnable = false, levelMatch = true;   // levelMatch: loudness compensation vs Gain/Mode (see LevelComp.h)
    Mode mode = Mode::HighGain; Quality quality = Quality::HD;
};

class DistortionEngine {
public:
    static constexpr int kChunk = 32;      // control-rate block (samples at the base rate)
    static constexpr int kMaxChannels = 2;

    // Not real-time safe (allocates). Call from prepareToPlay.
    void prepare(double sampleRate, int numChannels) {
        fs = sampleRate; nch = std::clamp(numChannels, 1, kMaxChannels);
        for (int q = 0; q < 4; ++q) {
            const size_t order = (size_t) q + 1;   // 2x, 4x, 8x, 16x
            os[q] = std::make_unique<juce::dsp::Oversampling<float>>((size_t) nch, order,
                q == 0 ? juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR : juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
            os[q]->initProcessing((size_t) kChunk);
            latency[q] = (int) std::lround(os[q]->getLatencyInSamples());
        }
        chunk.setSize(nch, kChunk); chunkB.setSize(nch, kChunk); dryDelay.assign((size_t) nch, std::vector<float>((size_t) (maxLatency() + kChunk + 8), 0.f)); dryPos = 0;
        activeQ = 1; incQ = 1; reset(); ctlInit = false;
    }
    int maxLatency() const { return *std::max_element(latency.begin(), latency.end()); }
    int latencySamples() const { return latency[(size_t) activeQ]; }
    int latencyFor(Quality q) const { return latency[(size_t) q]; }

    void reset() {
        for (int c = 0; c < kMaxChannels; ++c) {
            auto& s = st[c]; s.dc.setSampleRate(fs); s.dc.reset(); s.silence.prepare(fs); s.tightHp.reset(); s.boostPk.reset(); s.outDc.setSampleRate(fs, 8.0); s.outDc.reset();
        }
        for (int q = 0; q < 4; ++q) if (os[q]) resetNL(q);
        for (auto& d : dryDelay) std::fill(d.begin(), d.end(), 0.f);
        xState = 0; xCount = 0; bypassMix = 0.0; ctlInit = false; baseValid = false;
    }

    // In-place processing of up to buffer.getNumChannels() channels. Real-time safe (no allocation).
    void process(juce::AudioBuffer<float>& buf, const EngineParams& p) {
        const int n = buf.getNumSamples(), chs = std::min(buf.getNumChannels(), nch);
        for (int start = 0; start < n; start += kChunk) processChunk(buf, chs, start, std::min(kChunk, n - start), p);
    }

private:
    struct Smooth { double v = 0; };
    struct Channel {
        DcBlocker dc, outDc; PureSilence silence; Biquad tightHp, boostPk;
    };
    struct NL { std::array<TriodeStage, 4> tri; ToneStack tone; PowerStage power; };   // oversampled section: one independent chain per quality, so two can run side by side during a switch
    double fs = 48000; int nch = 2;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> os; std::array<int, 4> latency { 0, 0, 0, 0 };
    std::array<Channel, kMaxChannels> st; std::array<std::array<NL, kMaxChannels>, 4> nl; juce::AudioBuffer<float> chunk, chunkB;
    std::vector<std::vector<float>> dryDelay; int dryPos = 0;
    struct Ctl { double in, gain, tight, boost, bias, bass, mid, treb, pres, depth, master, sag, reso, out; };   // smoothed controls (`c`)
    // Quality switch = PARALLEL crossfade (no silence, no click): the new chain warms up for 20 ms (weight 0), then fades in over 30 ms while the old one fades out.
    int activeQ = 1, incQ = 1, xState = 0, xCount = 0;   // xState: 0 steady, 1 warming up, 2 crossfading
    std::array<Ctl, 4> nlCoef {}; std::array<bool, 4> nlCoefValid { false, false, false, false }; std::array<Mode, 4> nlMode { Mode::HighGain, Mode::HighGain, Mode::HighGain, Mode::HighGain };
    double bypassMix = 0.0;
    // smoothed controls
    Ctl c {};
    bool ctlInit = false, lastCoefValid = false; Ctl lastCoef {};

    static double modeScale(Mode m) { return m == Mode::Classic ? 0.7 : m == Mode::UltraGain ? 1.3 : 1.0; }

    void smoothTo(const EngineParams& p) {
        const Ctl t { p.inputDb, p.gain, p.tight, p.boostEnable ? p.boostDb : 0.0, p.bias, p.bass, p.middle, p.treble, p.presence, p.depth, p.master / 100.0, p.sag / 100.0, p.resonance / 100.0, p.outputDb };
        if (!ctlInit) { c = t; ctlInit = true; return; }
        const double k = 0.18;   // ~ 4 ms time constant at 48 kHz (per 32-sample chunk)
        auto s = [k](double& a, double b) { a += (b - a) * k; if (std::abs(b - a) < 1e-6) a = b; };
        s(c.in, t.in); s(c.gain, t.gain); s(c.tight, t.tight); s(c.boost, t.boost); s(c.bias, t.bias); s(c.bass, t.bass); s(c.mid, t.mid); s(c.treb, t.treb);
        s(c.pres, t.pres); s(c.depth, t.depth); s(c.master, t.master); s(c.sag, t.sag); s(c.reso, t.reso); s(c.out, t.out);
    }
    static bool same(const Ctl& a, const Ctl& b) { return std::memcmp(&a, &b, sizeof(Ctl)) == 0; }

    void resetNL(int q) {
        const double osFs = fs * (double) (1 << (q + 1));
        for (auto& n : nl[(size_t) q]) { for (auto& t : n.tri) t.prepare(osFs, 70.0, 16000.0); n.tone.prepare(fs); n.power.prepare(fs); }
        nlCoefValid[(size_t) q] = false; os[(size_t) q]->reset();
    }
    void updateBase() {   // base-rate filters
        if (baseValid && lastTight == c.tight && lastBoost == c.boost) return;
        baseValid = true; lastTight = c.tight; lastBoost = c.boost;
        const double tightHz = 60.0 * std::pow(7.5, c.tight / 100.0);   // 60..450 Hz
        for (int ch = 0; ch < nch; ++ch) { st[ch].tightHp.highpass(fs, tightHz, 0.75); st[ch].boostPk.peak(fs, 900.0, c.boost * 0.5, 0.8); }
    }
    void updateNL(int q, const EngineParams& p) {   // oversampled-rate filters of one quality's chain (they depend on that chain's sample rate)
        const size_t k = (size_t) q;
        if (nlCoefValid[k] && nlMode[k] == p.mode && same(c, nlCoef[k])) return;
        nlCoef[k] = c; nlMode[k] = p.mode; nlCoefValid[k] = true;
        const double osFs = fs * (double) (1 << (q + 1)), coup = p.mode == Mode::Classic ? 45.0 : 70.0;
        for (int ch = 0; ch < nch; ++ch) {
            auto& n = nl[k][(size_t) ch];
            n.tone.fs = osFs; n.tone.update(c.bass, c.mid, c.treb);
            n.power.fs = osFs; n.power.update(c.pres, c.depth, c.reso);
            for (auto& t : n.tri) { t.fs = osFs; t.setCoupling(coup); }
        }
    }
    double lastTight = -1, lastBoost = -1; bool baseValid = false;
    // Live (IIR half-band, 4 samples) and the FIR qualities (61-67 samples) are ~1.2 ms apart: a long fade between them partly cancels, so it is shorter (10 ms); FIR<->FIR fades take 30 ms.
    int xfadeSamples() const { return std::max(1, (int) ((activeQ == 0 || incQ == 0 ? 0.010 : 0.030) * fs)); }

    void processChunk(juce::AudioBuffer<float>& buf, int chs, int start, int len, const EngineParams& p) {
        if (xState == 0 && (int) p.quality != activeQ) { incQ = (int) p.quality; resetNL(incQ); xState = 1; xCount = 0; }
        smoothTo(p);
        const int q = activeQ;
        updateBase();

        const double ms = modeScale(p.mode);
        const double totalDb = (6.0 + 0.5 * c.gain) * ms;                 // gain 0..100 % -> ~6..56 dB x mode scale
        const double g[4] = { dbToLin(totalDb * 0.35), dbToLin(totalDb * 0.30), dbToLin(totalDb * 0.20), dbToLin(totalDb * 0.15) };
        const double bias0 = 0.08 + c.bias * 0.008, bias1 = 0.05 + c.bias * 0.004;
        const double biasIn0 = c.bias * kBiasIn0, biasIn1 = c.bias * kBiasIn1;   // input-referred grid offset: Bias must stay audible at high Gain (see tests)
        // PureSilence follows the total gain: noise is amplified by the same amount as the signal, so above the default drive (45 dB) the threshold rises 1 dB per extra dB of gain.
        const double gateThr = std::min(p.gateThresholdDb + kGateTrack * std::max(0.0, totalDb - 45.0), -20.0);
        const double comp = p.levelMatch ? levelCompDb((int) p.mode, c.gain) : 0.0;
        const double inLin = dbToLin(c.in), outLin = dbToLin(c.out) * kMakeup * dbToLin(comp);
        const double driveScale = p.mode == Mode::Classic ? 0.8 : p.mode == Mode::UltraGain ? 1.2 : 1.0;

        // 1) base-rate pre-stage (PureSignal input, PureSilence, Tight, Boost)
        for (int ch = 0; ch < chs; ++ch) {
            auto& s = st[ch]; const float* in = buf.getReadPointer(ch) + start; float* w = chunk.getWritePointer(ch);
            // keep the dry signal for latency-aligned bypass
            auto& dd = dryDelay[(size_t) ch]; const int dl = (int) dd.size();
            for (int i = 0; i < len; ++i) {
                dd[(size_t) ((dryPos + i) % dl)] = (float) sanitize((double) in[i]);
                double x = sanitize((double) in[i]) * inLin;
                x = s.dc.process(x);
                x = s.silence.process(x, gateThr, p.gateReleaseMs, p.gateAdaptive);
                x = s.tightHp.process(x);
                if (c.boost > 0.001) x = s.boostPk.process(x) * dbToLin(c.boost);
                w[i] = (float) x;
            }
        }
        // 2) oversampled nonlinear section (one chain, or two during a quality switch)
        auto runNL = [&](int qq, juce::AudioBuffer<float>& cb) {
            updateNL(qq, p); auto& o = *os[(size_t) qq];
            juce::dsp::AudioBlock<float> blk(cb); auto sub = blk.getSubBlock(0, (size_t) len).getSubsetChannelBlock(0, (size_t) chs);
            auto up = o.processSamplesUp(sub);
            const size_t un = up.getNumSamples();
            for (int ch = 0; ch < chs; ++ch) {
                auto& s = nl[(size_t) qq][(size_t) ch]; float* u = up.getChannelPointer((size_t) ch);
                for (size_t i = 0; i < un; ++i) {
                    double x = u[i];
                    x = s.tri[0].process(x, g[0], bias0, biasIn0);
                    x = s.tri[1].process(x, g[1], bias1, biasIn1);
                    x = s.tri[2].process(x, g[2], 0.03);
                    x = s.tri[3].process(x * 0.7, g[3], 0.02);
                    x = s.tone.process(x);
                    x = s.power.process(x, c.master, c.sag, driveScale);
                    u[i] = (float) sanitize(x);
                }
            }
            o.processSamplesDown(sub);
        };
        const bool dual = xState != 0;
        if (dual) for (int ch = 0; ch < chs; ++ch) chunkB.copyFrom(ch, 0, chunk, ch, 0, len);   // same pre-stage signal into the incoming chain (before chunk is processed)
        runNL(q, chunk);
        if (dual) {
            runNL(incQ, chunkB);
            const int xfN = xfadeSamples();
            for (int ch = 0; ch < chs; ++ch) { float* a = chunk.getWritePointer(ch); const float* b = chunkB.getReadPointer(ch);
                for (int i = 0; i < len; ++i) { const double w = xState == 1 ? 0.0 : 0.5 - 0.5 * std::cos(kPi * std::min(1.0, (double) (xCount + i) / xfN)); a[i] = (float) (a[i] * (1.0 - w) + b[i] * w); } }
        }
        // 3) output stage, latency-aligned bypass
        const double mixStep = 1.0 / std::max(1.0, 0.010 * fs);
        const int latD = latency[(size_t) q];
        for (int ch = 0; ch < chs; ++ch) {
            auto& s = st[ch]; float* out = buf.getWritePointer(ch) + start; const float* wet = chunk.getReadPointer(ch);
            auto& dd = dryDelay[(size_t) ch]; const int dl = (int) dd.size();
            double bm = bypassMix;
            for (int i = 0; i < len; ++i) {
                double y = s.outDc.process((double) wet[i]) * outLin;
                y = std::clamp(sanitize(y), -4.0, 4.0);
                bm += (p.bypass ? mixStep : -mixStep); bm = std::clamp(bm, 0.0, 1.0);
                const double dry = dd[(size_t) (((dryPos + i - latD) % dl + dl) % dl)];
                out[i] = (float) (y * (1.0 - bm) + dry * bm);
            }
            if (ch == chs - 1) bypassMix = bm;
        }
        dryPos = (dryPos + len) % (int) dryDelay[0].size();
        // advance the quality-switch state machine
        if (xState == 1) { xCount += len; if (xCount >= (int) (0.020 * fs)) { xState = 2; xCount = 0; } }
        else if (xState == 2) { xCount += len; if (xCount >= xfadeSamples()) { activeQ = incQ; xState = 0; xCount = 0; } }
    }
    static constexpr double kBiasIn0 = 0.0030, kBiasIn1 = 0.0;   // prototype values: bias +-50 % -> +-0.15 at the first stage input; measured: H2 moves ~9 dB at Gain 78, level +-0.4 dB
    static constexpr double kGateTrack = 1.0;   // measured: Ultra Gain 100 with -75 dBFS input noise drops ~18 dB; sustain of a decaying note is unchanged
    static constexpr double kMakeup = 0.4;   // default patch + -20 dBFS sine at 220 Hz lands near -9 dBFS RMS (see test 6); prototype value
};
} // namespace ald::dsp

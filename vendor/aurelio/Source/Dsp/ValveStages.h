#pragma once
// Nonlinear/tonal building blocks of the valve engine. All coefficients are PROTOTYPE values (spec: final values depend on calibration).
#include "Filters.h"

namespace ald::dsp {
// One virtual 12AX7 stage: gain -> asymmetric tanh with dynamic bias -> coupling high-pass -> gentle low-pass (Miller-like).
// f(x) = A [tanh(k x + b) - tanh(b)], A set so the small-signal gain equals `gain`.
struct TriodeStage {
    Biquad coupling; OnePole miller, biasEnv; double fs = 48000;
    void prepare(double sampleRate, double couplingHz, double millerHz) { fs = sampleRate; coupling.highpass(fs, couplingHz, 0.6); miller.setCutoff(fs, millerHz); biasEnv.setTimeMs(fs, 25.0); reset(); }
    void setCoupling(double hz) { coupling.highpass(fs, hz, 0.6); }
    void reset() { coupling.reset(); miller.reset(); biasEnv.reset(); }
    inline double process(double x, double gain, double bias, double inOffset = 0.0) {   // inOffset: grid bias referred to the INPUT, so it still acts when `gain` is large
        const double dyn = bias - 0.25 * biasEnv.process(std::min(std::abs(x * gain), 4.0));        // grid-current style bias shift (bounded)
        const double sech2 = 1.0 - std::tanh(dyn) * std::tanh(dyn);
        const double y = (std::tanh((x + inOffset) * gain + dyn) - std::tanh(dyn)) / std::max(sech2, 0.2);        // normalised small-signal gain ~ 1 (gain applied before)
        return miller.process(coupling.process(y));
    }
};

// British tone stack, approximated by interacting shelves/peak (NOT the exact passive network yet; calibration pending).
struct ToneStack {
    Biquad bass, mid, treble; double fs = 48000;
    void prepare(double sampleRate) { fs = sampleRate; reset(); }
    void reset() { bass.reset(); mid.reset(); treble.reset(); }
    // controls 0..10
    void update(double b, double m, double t) {
        const double kB = (b - 5.0) * 2.4, kM = (m - 5.0) * 2.4, kT = (t - 5.0) * 2.4;
        const double midDb = kM - 3.0 - 0.12 * (std::max(kB, 0.0) + std::max(kT, 0.0)) + 0.06 * (-std::min(kB, 0.0) - std::min(kT, 0.0)); // fixed insertion dip + interaction
        bass.lowShelf(fs, 110.0, kB, 0.8); mid.peak(fs, 650.0, midDb, 0.7); treble.highShelf(fs, 3200.0, kT, 0.8);
    }
    inline double process(double x) { return treble.process(mid.process(bass.process(x))); }
};

// Phase inverter + EL34 push-pull power stage with negative feedback (one-sample delayed), supply sag and virtual speaker-load resonance.
struct PowerStage {
    static inline const double kQuiescent = 0.5 * (std::tanh(0.03) - std::tanh(0.027));   // DC of the unmatched halves at zero input
    Biquad presenceShelf, depthShelf, resonancePeak; OnePole sagEnv; double fs = 48000, nfbState = 0.0;
    void prepare(double sampleRate) { fs = sampleRate; sagEnv.setTimeMs(fs, 80.0); reset(); }
    void reset() { presenceShelf.reset(); depthShelf.reset(); resonancePeak.reset(); sagEnv.reset(); nfbState = 0.0; }
    void update(double presence, double depth, double resonance) {
        presenceShelf.highShelf(fs, 3500.0, (presence - 5.0) * 1.4, 0.8); depthShelf.lowShelf(fs, 90.0, (depth - 5.0) * 1.4, 0.8);
        resonancePeak.peak(fs, 105.0, 6.0 * resonance, 2.2);   // resonance 0..1 -> 0..+6 dB virtual speaker-impedance peak
    }
    // master 0..1, sag 0..1
    inline double process(double x, double master, double sag, double driveScale) {
        const double drive = (0.35 + 7.0 * master * master) * driveScale;
        const double level = sagEnv.process(x * x);                          // supply energy
        const double headroom = std::max(1.0 - 0.45 * sag * std::min(level * 4.0, 1.0), 0.45);
        const double nfb = 0.18 * nfbState;
        const double in = (x - nfb) * drive / headroom;
        const double plus = std::tanh(in + 0.03), minus = std::tanh(-in + 0.03 * 0.9);   // (quiescent offset removed below)   // slightly unmatched halves (even harmonics)
        const double y = (0.5 * (plus - minus) - kQuiescent) * headroom;                       // push-pull recombination
        nfbState = y;
        return resonancePeak.process(depthShelf.process(presenceShelf.process(y)));
    }
};
} // namespace ald::dsp

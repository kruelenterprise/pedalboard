#pragma once
// PureSilence (proposed name): expansion without lookahead. Peak envelope (fast attack, ~40 ms decay), soft expansion with hysteresis,
// Release exposed, Adaptive noise-floor estimate frozen while the player is playing. Adds zero latency. It does NOT claim total noise removal.
#include "Filters.h"

namespace ald::dsp {
class PureSilence {
public:
    void prepare(double sampleRate) { fs = sampleRate; decay = std::exp(-1.0 / (0.04 * fs)); atk = std::exp(-1.0 / (0.002 * fs)); reset(); }
    void reset() { gain = 1.0; peak = 0.0; open = true; floorDb = -80.0; }
    // thresholdDb: -90..-20 dBFS, releaseMs: 20..1000, adaptive on/off
    inline double process(double x, double thresholdDb, double releaseMs, bool adaptive) {
        const double ax = std::abs(x);
        peak = ax > peak ? ax : peak * decay;
        const double envDb = linToDb(peak);
        double thr = thresholdDb;
        if (adaptive) {
            if (envDb < floorDb) floorDb += (envDb - floorDb) * 0.01;                 // follows the floor down quickly
            else if (envDb < floorDb + 15.0) floorDb += (envDb - floorDb) * 2e-5;     // creeps up slowly; frozen while playing
            thr = std::clamp(floorDb + 9.0, thresholdDb - 6.0, thresholdDb + 6.0);
        }
        if (open && envDb < thr - 3.0) open = false; else if (!open && envDb > thr) open = true;   // hysteresis: closes 3 dB below the opening level
        const double targetDb = open ? 0.0 : std::max(-(thr - 3.0 - envDb) - 12.0, -60.0);         // soft expansion, floor -60 dB
        const double target = dbToLin(targetDb);
        const double rel = std::exp(-1.0 / (std::max(releaseMs, 1.0) * 0.001 * fs));   // closing time = Release
        gain = target < gain ? target + rel * (gain - target) : target + atk * (gain - target);   // opens in ~2 ms (no clipped attacks)
        return x * gain;
    }
    double currentGainDb() const { return linToDb(gain); }
private:
    double fs = 48000, decay = 0.9995, atk = 0.99, gain = 1.0, peak = 0.0, floorDb = -80.0; bool open = true;
};
} // namespace ald::dsp

#pragma once
// Automatic guitar input: a guitar amp is mono. Audio interfaces usually give two inputs and the guitar is plugged
// into just one (the other carries only hiss/hum). The user must NEVER have to pick a channel: we follow the energy.
//   - guitar on one channel only  -> that channel is used (the quiet one is ignored)
//   - both channels carry signal  -> they are averaged (a DAW dual-mono track stays at the same level)
// The result is written to channel 0; the caller feeds it to the engine and copies the output to both sides.
#include <cmath>
#include <algorithm>

namespace ald::dsp {
class AutoMono {
public:
    void prepare(double sampleRate) {
        attack = std::exp(-1.0 / (0.001 * sampleRate));    // 1 ms: follows a pluck immediately
        release = std::exp(-1.0 / (0.250 * sampleRate));   // 250 ms: no flutter between notes
        eL = eR = 0.0;
    }
    // Real-time safe. Writes the chosen mono signal back into l[].
    void process(float* l, const float* r, int n) {
        for (int i = 0; i < n; ++i) {
            const double a = std::abs((double) l[i]), b = std::abs((double) r[i]);
            eL = a > eL ? attack * eL + (1 - attack) * a : release * eL + (1 - release) * a;
            eR = b > eR ? attack * eR + (1 - attack) * b : release * eR + (1 - release) * b;
            const double pl = eL * eL, pr = eR * eR;
            const double wl = (pl + pr) > 1e-18 ? pl / (pl + pr) : 0.5;   // power ratio: a -40 dB channel gets ~0.0001
            l[i] = (float) (wl * (double) l[i] + (1.0 - wl) * (double) r[i]);
        }
    }
private:
    double attack = 0.9, release = 0.999, eL = 0, eR = 0;
};
}

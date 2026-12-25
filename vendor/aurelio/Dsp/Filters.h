#pragma once
// Small double-precision filters used by the engine (spec: 64-bit internal precision in critical stages).
#include <cmath>
#include <algorithm>

namespace ald::dsp {
inline constexpr double kPi = 3.14159265358979323846;
inline double dbToLin(double db) { return std::pow(10.0, db / 20.0); }
inline double linToDb(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    inline double process(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void set(double B0, double B1, double B2, double A0, double A1, double A2) { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }
    static double clampF(double f, double fs) { return std::clamp(f, 10.0, fs * 0.45); }
    void highpass(double fs, double f, double q = 0.7071) { f = clampF(f, fs); const double w = 2 * kPi * f / fs, c = std::cos(w), a = std::sin(w) / (2 * q); set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a); }
    void lowpass(double fs, double f, double q = 0.7071) { f = clampF(f, fs); const double w = 2 * kPi * f / fs, c = std::cos(w), a = std::sin(w) / (2 * q); set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a); }
    void peak(double fs, double f, double db, double q) { f = clampF(f, fs); const double A = std::pow(10.0, db / 40), w = 2 * kPi * f / fs, c = std::cos(w), a = std::sin(w) / (2 * q); set(1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A); }
    void lowShelf(double fs, double f, double db, double S = 0.8) { f = clampF(f, fs); const double A = std::pow(10.0, db / 40), w = 2 * kPi * f / fs, c = std::cos(w), s = std::sin(w);
        const double al = s / 2 * std::sqrt((A + 1 / A) * (1 / S - 1) + 2), be = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) - (A - 1) * c + be), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - be), (A + 1) + (A - 1) * c + be, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - be); }
    void highShelf(double fs, double f, double db, double S = 0.8) { f = clampF(f, fs); const double A = std::pow(10.0, db / 40), w = 2 * kPi * f / fs, c = std::cos(w), s = std::sin(w);
        const double al = s / 2 * std::sqrt((A + 1 / A) * (1 / S - 1) + 2), be = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) + (A - 1) * c + be), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - be), (A + 1) - (A - 1) * c + be, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - be); }
};
// 1-pole low-pass (also used as an envelope smoother).
struct OnePole {
    double a = 0, z = 0; void reset(double v = 0) { z = v; }
    void setCutoff(double fs, double f) { a = std::exp(-2 * kPi * std::clamp(f, 0.01, fs * 0.45) / fs); }
    void setTimeMs(double fs, double ms) { a = std::exp(-1.0 / (std::max(ms, 0.01) * 0.001 * fs)); }
    inline double process(double x) { z = x + a * (z - x); return z; }
};
// DC blocker: y[n] = x[n] - x[n-1] + R y[n-1]
struct DcBlocker {
    double R = 0.999, x1 = 0, y1 = 0; void reset() { x1 = y1 = 0; }
    void setSampleRate(double fs, double fc = 5.0) { R = 1.0 - 2 * kPi * fc / fs; }
    inline double process(double x) { const double y = x - x1 + R * y1; x1 = x; y1 = y; return y; }
};
inline double sanitize(double x) { return std::isfinite(x) ? x : 0.0; }
} // namespace ald::dsp

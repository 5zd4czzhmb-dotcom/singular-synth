#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace kbb {

inline constexpr float kTwoPi = 2 * std::numbers::pi_v<float>;
/** Added to the input of filters: inaudible, and keeps their memory away from the tiny numbers that slow processors down. */
inline constexpr float kHush = 1e-18f;
inline float dbToGain (float db) { return db <= -60.f ? 0.f : std::pow (10.f, db / 20.f); }
inline float noteToHz (float n) { return 440.f * std::exp2 ((n - 69.f) / 12.f); }

/** The voices run at this many times the host's rate, so that sweeps and distortion do not fold back into the audible range. */
inline constexpr int kOversample = 4;

/** Linear-phase low pass from the oversampled rate down to the host's. Delay: exactly kDelay host samples. */
class Decimator {
public:
    static constexpr int kDelay = 28, kTaps = 2 * kDelay * kOversample + 1;
    Decimator() {
        const auto bessel = [] (double x) { double sum = 1, term = 1; for (int k = 1; k < 40; ++k) { term *= (x / (2 * k)) * (x / (2 * k)); sum += term; } return sum; };
        const double cut = 22050.0 / (44100.0 * kOversample), beta = 8.0; double total = 0;
        for (int i = 0; i < kTaps; ++i) {
            const double t = i - (kTaps - 1) / 2, r = 2.0 * i / (kTaps - 1) - 1, x = 2 * std::numbers::pi * cut * t;
            const double h = (t == 0 ? 1 : std::sin (x) / x) * bessel (beta * std::sqrt (std::max (0.0, 1 - r * r))); taps[(size_t) i] = (float) h; total += h;
        }
        for (auto& h : taps) h = (float) (h / total);
    }
    void reset() { line.fill (0); at = 0; }
    float process (const float* in) {                                    // kOversample samples in, one out
        for (int i = 0; i < kOversample; ++i) { line[(size_t) at] = line[(size_t) (at + kTaps)] = in[i]; at = at + 1 == kTaps ? 0 : at + 1; }
        const float* x = line.data() + at; float lanes[8] {}, sum = 0; int i = 0;       // eight sums at once: compilers turn this into vector code
        for (; i + 8 <= kTaps; i += 8) for (int k = 0; k < 8; ++k) lanes[k] += taps[(size_t) (i + k)] * x[i + k];
        for (; i < kTaps; ++i) sum += taps[(size_t) i] * x[i];
        for (float v : lanes) sum += v;
        return sum;
    }
private:
    std::array<float, kTaps> taps {}; std::array<float, 2 * kTaps> line {}; int at = 0;
};

/** One-pole glide for controls that move while the sound plays. */
struct Smooth {
    float now = 0, goal = 0, k = 1;
    void prepare (float rate, float seconds) { k = 1 - std::exp (-1.f / (rate * seconds)); }
    void jump (float v) { now = goal = v; }
    float next() { const float left = goal - now; return now = std::abs (left) < 1e-7f ? goal : now + k * left; }
};

/** Four-pole low pass, zero-delay feedback, with a gentle saturation in the loop. Stable under fast modulation. */
struct Ladder {
    std::array<float, 4> s {}; float G = 0, b = 1;
    void reset() { s.fill (0); }
    void tune (float hz, float rate) { const float g = std::tan (std::numbers::pi_v<float> * std::min (hz, rate * .45f) / rate); G = g / (1 + g); b = 1 / (1 + g); }
    float process (float x, float resonance, int mode = 0, bool soft = false) {            // mode: low, band or high pass; soft: two poles are heard instead of four, the resonance stays
        const float k = 3.85f * resonance;
        const float state = b * (G * G * G * s[0] + G * G * s[1] + G * s[2] + s[3]);
        const float y4 = (G * G * G * G * x + state) / (1 + k * G * G * G * G);
        float u = std::tanh ((x - k * y4) * .5f) * 2.f + kHush;
        const float in = u; float y[4]; int n = 0;
        for (auto& z : s) { const float v = (u - z) * G; u = v + z; z = u + v; y[n++] = u; }
        if (soft) return mode == 0 ? y[1] * (1 + .6f * k) : mode == 1 ? 2 * (y[0] - y[1]) * (1 + .3f * k) : in - 2 * y[0] + y[1];
        if (mode == 1) return 3 * (y[1] - 2 * y[2] + y[3]) * (1 + .3f * k);
        if (mode == 2) return in - 4 * y[0] + 6 * y[1] - 4 * y[2] + y[3];
        return u * (1 + .6f * k);                                       // gives back part of the bass that resonance takes away
    }
};

/** Four poles that lean on each other, as in a chain of diodes: softer slope near the cutoff, squelch instead of a whistle, and the lows give way when it resonates. Zero-delay feedback. */
struct DiodeLadder {
    std::array<float, 4> s {}, row {}, fall {}, turn {}; float g = 0, through = 0;
    void reset() { s.fill (0); }
    void tune (float hz, float rate) {
        g = 1.25f * std::tan (std::numbers::pi_v<float> * std::min (hz, rate * .3f) / rate);
        // the four equations (1 + 2g) y1 - g y2 = s1 + g u ... (1 + g) y4 - g y3 = s4, solved once for these settings
        float before = 0; for (size_t i = 0; i < 4; ++i) { const float d = (i == 3 ? 1 + g : 1 + 2 * g) - g * before; turn[i] = 1 / d; fall[i] = before = i == 3 ? 0.f : g / d; }
        for (size_t k = 0; k < 4; ++k) { float y = 0; for (size_t i = 0; i < 4; ++i) y = ((i == k ? 1.f : 0.f) + (i > 0 ? g * y : 0.f)) * turn[i]; row[k] = y; } through = g * row[0];       // what y4 owes to each memory, and to the input
    }
    float process (float x, float resonance, int mode = 0, bool soft = false) {
        const float k = 17 * resonance, y4 = (row[0] * s[0] + row[1] * s[1] + row[2] * s[2] + row[3] * s[3] + through * x) / (1 + k * through), u = std::tanh ((x - k * y4) * .5f) * 2.f + kHush;
        std::array<float, 4> y; float last = 0; for (size_t i = 0; i < 4; ++i) y[i] = last = (s[i] + (i == 0 ? g * u : g * last)) * turn[i]; for (size_t i = 3; i-- > 0;) y[i] += fall[i] * y[i + 1];
        for (size_t i = 0; i < 4; ++i) s[i] = 2 * y[i] - s[i];
        if (soft) return mode == 0 ? y[1] * (1 + .5f * k) : mode == 1 ? 1.6f * (y[0] - y[1]) * (1 + .12f * k) : u - y[0];
        if (mode == 1) return 2.2f * (y[1] - y[3]) * (1 + .12f * k);
        if (mode == 2) return u - 2 * y[0] + y[1];
        return y[3] * (1 + .5f * k);
    }
};

/** Drive from clean (0) to heavy (1). Quiet sounds get louder, loud ones do not: the peak stays near 1. */
struct Drive {
    float gain = 1, scale = 1, mix = 0;
    void set (float amount) { gain = std::exp2 (amount * 5.f); scale = 1 / std::tanh (gain); mix = std::min (1.f, amount * 8.f); }
    float process (float x) const { return mix < 1e-5f ? x : x + mix * (std::tanh (x * gain) * scale - x); }
};

/** Two-pole filter whose shape can change while it plays. A shelf or bell at 0 dB leaves the sound untouched. */
struct Svf {
    float a = 0, b = 0, a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0;
    void reset() { a = b = 0; }
    void low (float hz, float rate, float k) { coefficients (warp (hz, rate), k); m0 = m1 = 0; m2 = 1; }                       // k: 1 / Q
    void high (float hz, float rate, float k) { coefficients (warp (hz, rate), k); m0 = 1; m1 = -k; m2 = -1; }
    void band (float hz, float rate, float k) { coefficients (warp (hz, rate), k); m0 = m2 = 0; m1 = k; }
    void bell (float hz, float rate, float q, float db) { const float A = std::exp2 (db * .0830482f), k = 1 / (q * A); coefficients (warp (hz, rate), k); m0 = 1; m1 = k * (A * A - 1); m2 = 0; }
    void lowShelf (float hz, float rate, float db) { const float A = std::exp2 (db * .0830482f); coefficients (warp (hz, rate) / std::sqrt (A), 1.4142f); m0 = 1; m1 = 1.4142f * (A - 1); m2 = A * A - 1; }
    void highShelf (float hz, float rate, float db) { const float A = std::exp2 (db * .0830482f); coefficients (warp (hz, rate) * std::sqrt (A), 1.4142f); m0 = A * A; m1 = 1.4142f * (1 - A) * A; m2 = 1 - A * A; }
    float process (float x) {
        const float v3 = x + kHush - b, v1 = a1 * a + a2 * v3, v2 = b + a2 * a + a3 * v3; a = 2 * v1 - a; b = 2 * v2 - b; return m0 * x + m1 * v1 + m2 * v2;
    }
private:
    static float warp (float hz, float rate) { return std::tan (std::numbers::pi_v<float> * std::min (hz, rate * .45f) / rate); }
    void coefficients (float g, float k) { a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
};

/** One-pole low pass; the input minus its output is the matching high pass. */
struct Split {
    float z = 0, G = 0;
    void tune (float hz, float rate) { const float g = std::tan (std::numbers::pi_v<float> * hz / rate); G = g / (1 + g); }
    float low (float x) { const float v = (x + kHush - z) * G, y = v + z; z = y + v; return y; }
};

/** Turns the phase by `degrees` at 50 Hz without changing the level: 0 leaves the sound untouched, 180 turns it upside down. */
struct Turn {
    Split split; float k = 0;
    void set (float degrees, float rate) {
        k = std::min (1.f, degrees);                                     // below one degree it fades out completely
        const float half = std::min (89.9f, degrees / 2) * std::numbers::pi_v<float> / 180; split.tune (std::clamp (50 / std::tan (std::max (half, .003f)), .05f, rate * .45f), rate);
    }
    float process (float x) { const float turned = 2 * split.low (x) - x; return x + k * (turned - x); }
};

/** Looks a little ahead, so that the level is already down when a peak arrives: never above the ceiling, no distortion. */
class Limiter {
public:
    static constexpr float kCeiling = .89f;                              // -1 dB
    static int latency (double rate) { return std::clamp ((int) std::lround (rate * .0015), 8, kMost); }
    void prepare (double rate) { length = latency (rate); back = 1 - std::exp (-1 / (float) (rate * .06)); reset(); }
    void reset() { sound.fill (0); right.fill (0); wanted.fill (1); held.fill (1); sum = (double) length; at = 0; gain = 1; }
    void process (float& l, float& r, float push, float on) {            // push: gain before the ceiling; on: 0 only delays
        l *= push; r *= push; const float loud = std::max (std::abs (l), std::abs (r)), need = loud > kCeiling ? kCeiling / loud : 1.f;
        wanted[(size_t) at] = need; float least = 1; for (int i = 0; i < length; ++i) least = std::min (least, wanted[(size_t) i]);
        gain = least < gain ? least : gain + back * (least - gain);      // held over the whole look-ahead, then averaged over it
        sum += (double) gain - (double) held[(size_t) at]; held[(size_t) at] = gain; const int next = at + 1 == length ? 0 : at + 1;
        const float turn = 1 + on * ((float) (sum / length) - 1), oldL = sound[(size_t) at], oldR = right[(size_t) at]; sound[(size_t) at] = l; right[(size_t) at] = r; at = next; l = oldL * turn; r = oldR * turn;
    }
    float cut() const { return 1 - (float) (sum / length); }            // 0: untouched
private:
    static constexpr int kMost = 320; std::array<float, kMost> sound {}, right {}, wanted {}, held {}; int length = 72, at = 0; double sum = 72; float gain = 1, back = 0;
};

/** Leaves the signal alone below 0.8, then bends it; never above 1. */
inline float safety (float x) {
    const float a = std::abs (x); if (a <= .8f) return x;
    return std::copysign (.8f + .2f * std::tanh ((a - .8f) / .2f), x);
}

} // namespace kbb

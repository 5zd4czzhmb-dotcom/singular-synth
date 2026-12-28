#pragma once
// Small building blocks: wave tables, envelopes, half-band decimators, filter.
#include "vortex/Params.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace vortex {
constexpr float kPi = 3.14159265358979f;
constexpr int kChunk = 16;                                   // control period, in output samples

// Band-limited waves. Level m holds 1024 >> m harmonics; phase is a 32-bit integer, so it wraps by itself.
struct Waves {
    static constexpr int kBits = 13, kSize = 1 << kBits, kLevels = 11;
    std::vector<float> sine, bank;
    static const Waves& get() { static const Waves w; return w; }
    const float* table (int shape, int level) const { return shape == Sine ? sine.data() : bank.data() + (size_t) ((shape - 1) * kLevels + level) * (kSize + 1); }
    static float read (const float* t, uint32_t phase) { const uint32_t i = phase >> (32 - kBits); const float f = (float) (phase & ((1u << (32 - kBits)) - 1)) * (1.f / (float) (1u << (32 - kBits))); return t[i] + f * (t[i + 1] - t[i]); }
private:
    Waves() : sine ((size_t) kSize + 1), bank ((size_t) (3 * kLevels * (kSize + 1))) {
        std::vector<double> s ((size_t) kSize); for (int i = 0; i < kSize; ++i) s[(size_t) i] = std::sin (2 * 3.14159265358979323846 * i / kSize);
        for (int i = 0; i <= kSize; ++i) sine[(size_t) i] = (float) s[(size_t) (i % kSize)];
        std::vector<double> sum ((size_t) kSize);
        for (int shape = Triangle; shape <= Square; ++shape) {
            std::fill (sum.begin(), sum.end(), 0.0); int h = 1;
            for (int level = kLevels - 1; level >= 0; --level) {            // each level adds an octave of harmonics to the one above
                for (const int top = 1024 >> level; h <= top; ++h) {
                    if (shape != Saw && h % 2 == 0) continue;
                    const double window = 1.0, a = window * (shape == Saw ? 2 / 3.14159265358979 / h : shape == Square ? 4 / 3.14159265358979 / h : 8 / (3.14159265358979 * 3.14159265358979) / h / h * (h % 4 == 1 ? 1 : -1));
                    for (int i = 0; i < kSize; ++i) sum[(size_t) i] += a * s[(size_t) ((long long) i * h % kSize)];
                }
                auto* t = const_cast<float*> (table (shape, level)); const double g = shape == Triangle ? 1 : .85;      // room for the ripple at the edges
                for (int i = 0; i <= kSize; ++i) t[i] = (float) (g * sum[(size_t) (i % kSize)]);
            }
        }
    }
};

/** The way from 0 to 1 at the moment x. Log is the exponential turned round: it holds, then goes. */
inline float bent (int curve, float x) { return curve == Lin ? x : curve == LogCurve ? (std::exp (4 * x) - 1) / 53.59815f : curve == SCurve ? x * x * (3 - 2 * x) : 1 - std::exp (-5 * x); }
struct Envelope {
    enum Stage { Idle, Attack, Decay, Release } stage = Idle; float v = 0, start = 0, way = 0; int kind = Exp;                 // start, way: where the stage began and how much of it is done, for the drawn curves
    void trigger() { stage = Attack; begin(); }
    void release() { if (stage != Idle) { stage = Release; begin(); } }
    void kill() { stage = Idle; v = 0; begin(); }
    void begin() { start = v; way = 0; }
    /** moves on by dt seconds */
    float step (float dt, float a, float d, float s, float r, int curve = Exp) {
        if (curve != kind) { kind = curve; begin(); }
        if (curve != Exp && stage != Idle) {                                // these end exactly after the time of the knob
            way = std::min (1.f, way + dt / (stage == Attack ? a : stage == Decay ? d : r)); const float to = stage == Attack ? 1.f : stage == Decay ? s : 0.f; v = way >= 1 ? to : start + (to - start) * bent (curve, way);
            if (way >= 1) { if (stage == Attack) { stage = Decay; begin(); } else if (stage == Release) kill(); }
            return v;
        }
        switch (stage) {
            case Attack: { constexpr float over = 1.25f; const float tau = a / std::log (over / (over - 1)); v = over + (v - over) * std::exp (-dt / tau); if (v >= 1) { v = 1; stage = Decay; begin(); } break; }
            case Decay: v = s + (v - s) * std::exp (-dt * 5.f / d); break;
            case Release: v *= std::exp (-dt * 6.f / r); if (v < 2e-5f) kill(); break;
            default: v = 0;
        }
        return v;
    }
};

/** Halves the sample rate with a linear-phase half-band filter: every other tap but the centre is zero. */
struct HalfBand {
    std::vector<float> taps, line; int half = 0, pos = 0;                 // taps: the non-zero ones on one side
    void design (int count, double beta) {                                // length 4 * count - 1
        half = 2 * count - 1; taps.assign ((size_t) count, 0.f); const auto bessel = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / 2 / k) * (x / 2 / k); s += t; } return s; };
        double sum = 0; std::vector<double> c ((size_t) count);
        for (int i = 0; i < count; ++i) { const int n = 2 * i + 1; const double r = (double) n / (half + 1); c[(size_t) i] = std::sin (3.14159265358979 * n / 2) / (3.14159265358979 * n) * bessel (beta * std::sqrt (1 - r * r)) / bessel (beta); sum += 2 * c[(size_t) i]; }
        for (int i = 0; i < count; ++i) taps[(size_t) i] = (float) (c[(size_t) i] * .5 / sum);
        size = 64; while (size < 2 * half + 2) size *= 2; line.assign ((size_t) (2 * size), 0.f); pos = 0;
    }
    void reset() { std::fill (line.begin(), line.end(), 0.f); pos = 0; }
    void push (float x) { line[(size_t) pos] = line[(size_t) (pos + size)] = x; pos = (pos + 1) & (size - 1); }
    void run (float* x, int outFrames) {                                  // in place: 2 * outFrames in, outFrames out
        for (int i = 0; i < outFrames; ++i) {
            push (x[2 * i]); push (x[2 * i + 1]); const float* mid = line.data() + pos + size - 1 - half; float y = .5f * mid[0];
            for (size_t k = 0; k < taps.size(); ++k) y += taps[k] * (mid[2 * k + 1] + mid[-(int) (2 * k + 1)]);
            x[i] = y;
        }
    }
    int size = 0;
};

/** Zero-delay state-variable filter (trapezoidal), stable while its cutoff moves. */
struct Svf {
    float s1 = 0, s2 = 0;
    struct Coef { float g, k, a1; static Coef make (float hz, float res, float rate) { Coef c; c.g = std::tan (kPi * std::min (hz / rate, .45f)); c.k = 2.f - 1.9f * res; c.a1 = 1 / (1 + c.g * (c.g + c.k)); return c; } };
    struct Out { float lp, bp, hp; };
    Out run (float x, float g, float k, float a1) {
        const float bp = a1 * (s1 + g * (x - s2)), lp = s2 + g * bp; s1 = 2 * bp - s1; s2 = 2 * lp - s2;
        return { lp, bp, x - k * bp - lp };
    }
};

/** 24-point windowed-sinc reading between samples. */
struct Sinc {
    static constexpr int kTaps = 24, kPhases = 256; std::array<float, (kPhases + 1) * kTaps> t {};
    static const Sinc& get() { static const Sinc s; return s; }
    void weights (float frac, float* w) const { const float p = frac * kPhases; const int i = std::min ((int) p, kPhases - 1); const float f = p - (float) i; const float* a = t.data() + i * kTaps; for (int k = 0; k < kTaps; ++k) w[k] = a[k] + f * (a[k + kTaps] - a[k]); }
    static float run (const float* x, const float* w) { float y = 0; for (int k = 0; k < kTaps; ++k) y += x[k - (kTaps / 2 - 1)] * w[k]; return y; }
private:
    Sinc() {
        const auto bessel = [] (double x) { double s = 1, u = 1; for (int k = 1; k < 40; ++k) { u *= (x / 2 / k) * (x / 2 / k); s += u; } return s; };
        for (int p = 0; p <= kPhases; ++p) { double sum = 0, c[kTaps]; for (int k = 0; k < kTaps; ++k) { const double d = k - (kTaps / 2 - 1) - (double) p / kPhases, r = d / (kTaps / 2); c[k] = (std::abs (d) < 1e-9 ? 1 : std::sin (3.14159265358979 * d) / (3.14159265358979 * d)) * bessel (6.0 * std::sqrt (std::max (0., 1 - r * r))) / bessel (6.0); sum += c[k]; } for (int k = 0; k < kTaps; ++k) t[(size_t) (p * kTaps + k)] = (float) (c[k] / sum); }
    }
};

inline float softTanh (float x) { x = std::clamp (x, -3.f, 3.f); return x * (27 + x * x) / (27 + 9 * x * x); }
inline float semis (float st) { return std::exp2 (st / 12); }
}

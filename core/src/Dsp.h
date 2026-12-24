// Small DSP toolbox: maths, random numbers, one-poles, state variable filters, half-band resamplers, delay lines.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace singular {

constexpr int kTick = 16;            // control-rate block, in host-rate samples
constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f;

inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float dbToGain (float db) { return std::exp (db * .1151292546f); }
inline float semis (float s) { return std::exp2 (s * (1.f / 12.f)); }
inline float wrap01 (float p) { return p - std::floor (p); }

// Pade tanh, exact slope at 0 and saturating smoothly at +-1.
inline float tanhf_ (float x) {
    x = clampf (x, -3.f, 3.f);
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}
// sin(2 pi p) for p in [0,1): 7th order polynomial, about -100 dB error.
inline float sin01 (float p) {
    float x = p - std::floor (p) - .5f;             // [-.5,.5)
    x = x > .25f ? .5f - x : (x < -.25f ? -.5f - x : x);
    const float z = x * kTwoPi, z2 = z * z;
    return -z * (1.f + z2 * (-1.6666654611e-1f + z2 * (8.3321608736e-3f + z2 * (-1.9515295891e-4f + z2 * 2.6e-6f))));
}

struct Rng {
    uint32_t s = 0x9E3779B9u;
    explicit Rng (uint32_t seed = 0x9E3779B9u) : s (seed ? seed : 1u) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float bi() { return (float) (int32_t) next() * 4.656612873e-10f; }
    float uni() { return (float) (next() >> 8) * 5.960464478e-8f; }
};

struct OnePole {                       // y += a (x - y)
    float a = 1, z = 0;
    void hz (float f, float fs) { a = 1.f - std::exp (-kTwoPi * std::min (f, fs * .49f) / fs); }
    float lp (float x) { z += a * (x - z); return z; }
    float hp (float x) { z += a * (x - z); return x - z; }
};

// Topology-preserving state variable filter (Zavalishin / Simper).
struct Svf {
    float s1 = 0, s2 = 0;
    struct Coef { float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
        void set (float g_, float k_) { g = g_; k = k_; a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2; } };
    void run (const Coef& c, float x, float& lp, float& bp) {
        const float v3 = x - s2;
        bp = c.a1 * s1 + c.a2 * v3;
        lp = s2 + c.a2 * s1 + c.a3 * v3;
        s1 = 2.f * bp - s1;
        s2 = 2.f * lp - s2;
    }
    void reset() { s1 = s2 = 0; }
};
inline float svfG (float hz, float fs) { return std::tan (kPi * clampf (hz / fs, 1e-5f, .49f)); }

struct Biquad {                        // RBJ cookbook equaliser sections, transposed direct form II
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {};
    float run (float x, int ch) { const float y = b0 * x + z1[ch]; z1[ch] = b1 * x - a1 * y + z2[ch]; z2[ch] = b2 * x - a2 * y; return y; }
    void norm (float B0, float B1, float B2, float A0, float A1, float A2) { const float i = 1.f / A0; b0 = B0 * i; b1 = B1 * i; b2 = B2 * i; a1 = A1 * i; a2 = A2 * i; }
    void peak (float f, float q, float db, float fs) {
        const float A = dbToGain (db * .5f), w = kTwoPi * std::min (f / fs, .49f), al = std::sin (w) / (2 * q), c = std::cos (w);
        norm (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void shelf (float f, float db, float fs, bool high) {
        const float A = dbToGain (db * .5f), w = kTwoPi * std::min (f / fs, .49f), c = high ? -std::cos (w) : std::cos (w), al = std::sin (w) * .70710678f, r = 2 * std::sqrt (A) * al;
        const float s = high ? -1.f : 1.f;
        norm (A * ((A + 1) - (A - 1) * c + r), s * 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - r),
              (A + 1) + (A - 1) * c + r, s * -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - r);
    }
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
};

// Polyphase IIR half-band filter pair (elliptic design, after Valenzuela & Constantinides), used for all 2x conversions.
template <int N> struct HalfBandCoefs {
    float c[N];
    explicit HalfBandCoefs (double transition) {
        const double kk = std::pow (std::tan ((1 - transition * 2) * 3.141592653589793 / 4), 2);
        const double kksqrt = std::pow (1 - kk * kk, .25), e = .5 * (1 - kksqrt) / (1 + kksqrt), e4 = e * e * e * e;
        const double q = e * (1 + e4 * (2 + e4 * (15 + 150 * e4)));
        const int order = N * 2 + 1;
        for (int i = 0; i < N; ++i) {
            const int n = i + 1;
            double num = 0, den = .5;
            for (int k = 0, sg = 1; k < 12; ++k, sg = -sg) num += std::pow (q, k * (k + 1)) * std::sin ((k * 2 + 1) * n * 3.141592653589793 / order) * sg;
            for (int k = 1, sg = -1; k < 12; ++k, sg = -sg) den += std::pow (q, k * k) * std::cos (k * 2 * n * 3.141592653589793 / order) * sg;
            const double w = num * std::pow (q, .25) / den, ww = w * w, x = std::sqrt ((1 - ww * kk) * (1 - ww / kk)) / (1 + ww);
            c[i] = (float) ((1 - x) / (1 + x));
        }
    }
};
template <int N> struct HalfBand {
    float x[N + 2] {}, y[N + 2] {};
    void reset() { std::memset (x, 0, sizeof x); std::memset (y, 0, sizeof y); }
    // Two input samples at 2x -> one output.
    float down (const HalfBandCoefs<N>& h, float in0, float in1) {
        float a = in1, b = in0;
        for (int i = 0; i < N; i += 2) {
            const float ta = (a - y[i]) * h.c[i] + x[i];         x[i] = a; y[i] = ta; a = ta;
            const float tb = (b - y[i + 1]) * h.c[i + 1] + x[i + 1]; x[i + 1] = b; y[i + 1] = tb; b = tb;
        }
        return .5f * (a + b);
    }
    void up (const HalfBandCoefs<N>& h, float in, float& out0, float& out1) {
        float a = in, b = in;
        for (int i = 0; i < N; i += 2) {
            const float ta = (a - y[i]) * h.c[i] + x[i];         x[i] = a; y[i] = ta; a = ta;
            const float tb = (b - y[i + 1]) * h.c[i + 1] + x[i + 1]; x[i + 1] = b; y[i + 1] = tb; b = tb;
        }
        out0 = a; out1 = b;
    }
};

struct DelayLine {                     // power-of-two ring buffer
    std::vector<float> d; int mask = 0, w = 0;
    void alloc (int n) { int s = 16; while (s < n + 4) s <<= 1; d.assign ((size_t) s, 0.f); mask = s - 1; w = 0; }
    void clear() { std::fill (d.begin(), d.end(), 0.f); }
    void push (float x) { d[(size_t) w] = x; w = (w + 1) & mask; }
    float at (int n) const { return d[(size_t) ((w - 1 - n) & mask)]; }             // 0 = most recent
    float lin (float n) const { const int i = (int) n; const float f = n - (float) i; return lerp (at (i), at (i + 1), f); }
    float cubic (float n) const {
        n = std::max (n, 1.f);
        const int i = (int) n; const float f = n - (float) i, a = at (i - 1), b = at (i), c = at (i + 1), e = at (i + 2);
        const float c1 = .5f * (c - a), c2 = a - 2.5f * b + 2.f * c - .5f * e, c3 = .5f * (e - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }
    float maxDelay() const { return (float) (mask - 4); }
};

struct Ramp {                          // linear interpolation between control ticks
    float v = 0, d = 0;
    void to (float target, float invN) { d = (target - v) * invN; }
    void snap (float t) { v = t; d = 0; }
    float next() { v += d; return v; }
};

// In-place radix-2 complex FFT, size must be a power of two.
inline void fft (float* re, float* im, int n, bool inverse) {
    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
    }
    for (int len = 2; len <= n; len <<= 1) {
        const double ang = (inverse ? 2 : -2) * 3.141592653589793 / len;
        const double wr = std::cos (ang), wi = std::sin (ang);
        for (int i = 0; i < n; i += len) {
            double cr = 1, ci = 0;
            for (int k = 0; k < len / 2; ++k) {
                const int a = i + k, b = a + len / 2;
                const float tr = (float) (re[b] * cr - im[b] * ci), ti = (float) (re[b] * ci + im[b] * cr);
                re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
                const double nr = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = nr;
            }
        }
    }
    if (inverse) for (int i = 0; i < n; ++i) { re[i] /= (float) n; im[i] /= (float) n; }
}

} // namespace singular

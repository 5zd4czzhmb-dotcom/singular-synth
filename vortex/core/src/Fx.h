#pragma once
// The effects: crusher, tuned resonator, phaser, punch, tone, width, delay, reverb. Each one is transparent at its default value.
// Runs at the output rate. Nothing is allocated after prepare(); a line that sleeps forgets its past without being cleared.
#include "Dsp.h"

namespace vortex {
/** What to add around a jump so that it holds nothing above the audible range. */
struct Edge {
    static constexpr int kHalf = 8, kPhases = 64; float t[kPhases + 1][2 * kHalf] {};
    static const Edge& get() { static const Edge e; return e; }
    /** late: how long ago the jump took place, 0 to 1 sample. f (place around the current sample, amount). */
    template <typename F> void add (float late, F f) const { const float p = late * kPhases; const int i = std::min ((int) p, kPhases - 1); const float w = p - (float) i; for (int k = 0; k < 2 * kHalf; ++k) f (k - kHalf, t[i][k] + w * (t[i + 1][k] - t[i][k])); }
private:
    Edge() {                                                  // the integral of a windowed sinc, less the bare step
        constexpr int fine = 64, whole = 2 * kHalf * fine; std::vector<double> sum ((size_t) whole + 1); const auto w = [] (double x) { const double r = x / kHalf; return std::abs (r) >= 1 ? 0. : (.42 + .5 * std::cos (3.14159265358979 * r) + .08 * std::cos (2 * 3.14159265358979 * r)) * (std::abs (x) < 1e-9 ? .92 : std::sin (3.14159265358979 * .92 * x) / (3.14159265358979 * x)); };
        for (int i = 1; i <= whole; ++i) sum[(size_t) i] = sum[(size_t) i - 1] + .5 * (w ((double) (i - 1) / fine - kHalf) + w ((double) i / fine - kHalf));
        for (int p = 0; p <= kPhases; ++p) for (int k = 0; k < 2 * kHalf; ++k) t[p][k] = (float) (sum[(size_t) std::min (whole, k * fine + p * fine / kPhases)] / sum.back() - (k >= kHalf ? 1 : 0));
    }
};

struct Fx {
    enum Order { SpaceLast, SpaceFirst };                     // used while every effect is at its own place
    static constexpr int kUnits = 8;                          // crusher, resonator, phaser, punch, tone, width, delay, reverb
    struct Settings {
        int order = SpaceLast; std::array<int, kUnits> place { 0, 1, 2, 3, 4, 5, 6, 7 }; bool crushClean = false, combClean = false;
        bool crush = true; float crushMix = 0, bits = 8, hold = 12000;
        bool comb = true; float combMix = 0, tune = 0, ring = .8f, combTone = 9000;
        bool phaser = true; float phaserMix = 0, sweep = .3f, depth = .7f, resonance = .5f;
        bool punch = true; float amount = 0, attack = .005f, release = .08f;
        bool eq = true; float low = 0, mid = 0, midAt = 900, high = 0;
        bool stereo = true; float width = 1, monoUnder = 20;
        bool delay = true; float delayMix = 0; int time = 3; float repeat = .45f, delayTone = 0, spread = 1, delayDuck = 0;
        bool reverb = true; float reverbMix = 0, size = .5f, decay = 1.8f, damp = 6500, cut = 250, before = .01f, reverbDuck = 0;
    };

    /** Which effect comes when. Two effects at the same place keep their usual order, so any set of places is a valid chain. */
    static std::array<int, kUnits> chain (const Settings& s) {
        std::array<int, kUnits> c; int n = 0; bool usual = true; for (int k = 0; k < kUnits; ++k) usual = usual && s.place[(size_t) k] == k;
        if (usual && s.order == SpaceFirst) return { 6, 7, 0, 1, 2, 3, 4, 5 };
        for (int at = 0; at < kUnits; ++at) for (int k = 0; k < kUnits; ++k) if (std::clamp (s.place[(size_t) k], 0, kUnits - 1) == at) c[(size_t) n++] = k; return c;
    }

    void prepare (double sr) {
        rate = sr; fast = 1 - (float) std::exp (-1 / (.001 * sr)); slow = 1 - (float) std::exp (-1 / (.09 * sr)); for (int c = 0; c < 2; ++c) { room (combLine[c], sr / 20 + 8); room (echo[c], sr * 3 + 8); room (pre[c], sr * .26 + 8); }
        for (int k = 0; k < kLines; ++k) room (tank[k], sr * .001 * longest (k) + 80); for (int k = 0; k < kDiffusers; ++k) for (int c = 0; c < 2; ++c) room (diffuser[c][k], sr * .02 + 8); reset();
    }
    void reset() {
        for (int c = 0; c < 2; ++c) { combLine[c].forget(); echo[c].forget(); pre[c].forget(); held[c] = combLow[c] = phaseBack[c] = 0; echoLow[c] = echoHigh[c] = cutLow[c] = 0; for (float& x : ap[c]) x = 0; for (auto& b : bands[c]) b.clear(); for (auto& d : diffuser[c]) d.forget(); }
        for (int k = 0; k < kLines; ++k) { tank[k].forget(); soft[k] = 0; } count = 1; lfo = wobble = 0; level = duck = monoState = monoState2 = 0; combLength = 0; echoLength = echoNext = 0; echoFade = 1; for (float& x : length) x = 0; for (float& x : gains) x = 0; lastEq[0] = 999; quiet = 1 << 30; for (int c = 0; c < 2; ++c) { for (float& x : came[c]) x = 0; for (float& x : stairs[c]) x = 0; for (float& x : mend[c]) x = 0; } cursor = 0;
    }
    bool sounding() const { return quiet < (int) (rate * 4); }

    void run (float* L, float* R, int n, const Settings& s, float note, double bpm) {
        float top = 0; for (int i = 0; i < n; ++i) top = std::max (top, std::abs (L[i]) + std::abs (R[i]));
        if (top < 1e-6f && ! sounding()) { if (quiet < 1 << 30) reset(); return; }
        for (int i = 0; i < n; ++i) { const float x = .5f * (std::abs (L[i]) + std::abs (R[i])); duck += (x > duck ? fast : slow) * (x - duck); shade[i] = std::min (1.f, duck * 3.5f); }
        for (const int unit : chain (s)) switch (unit) { case 0: s.crushClean ? cleanCrush (L, R, n, s) : crush (L, R, n, s); break; case 1: comb (L, R, n, s, note); break; case 2: phase (L, R, n, s); break; case 3: punch (L, R, n, s); break; case 4: tone (L, R, n, s); break; case 5: wide (L, R, n, s); break; case 6: delay (L, R, n, s, bpm); break; default: reverb (L, R, n, s); }
        for (int i = 0; i < n; ++i) top = std::max (top, std::abs (L[i]) + std::abs (R[i])); if (top >= 1e-6f) quiet = 0; else quiet += n;
    }

private:
    static constexpr int kLines = 8, kDiffusers = 4;
    struct Line { // written once per sample; reading further back than what was written gives silence
        std::vector<float> data; int mask = 0, at = 0, filled = 0;
        void forget() { filled = 0; }
        void write (float x) { data[(size_t) at] = x; at = (at + 1) & mask; if (filled <= mask) ++filled; }
        float back (int d) const { return d > filled || d < 1 ? 0.f : data[(size_t) ((at - d) & mask)]; }
        float read (float d) const { const int i = (int) d; const float f = d - (float) i, a = back (i), b = back (i + 1); return a + f * (b - a); }
        /** through six points: keeps the highs, for lengths of three samples and more */
        float sharp (float d) const { const int i = (int) d; const float f = d - (float) i; float y = 0; for (int k = -2; k <= 3; ++k) { float w = 1; for (int j = -2; j <= 3; ++j) if (j != k) w *= (f - (float) j) / (float) (k - j); y += w * back (i + k); } return y; }
    };
    static void room (Line& l, double samples) { int n = 16; while (n < (int) samples + 4) n *= 2; l.data.assign ((size_t) n, 0.f); l.mask = n - 1; l.at = l.filled = 0; }
    struct Biquad {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0; void clear() { x1 = x2 = 0; }
        float run (float x) { const float y = b0 * x + x1; x1 = b1 * x - a1 * y + x2; x2 = b2 * x - a2 * y; return y; }
        void bell (float hz, float db, float q, float sr) { const float A = std::pow (10.f, db / 40), w = 2 * kPi * hz / sr, al = std::sin (w) / (2 * q), c = std::cos (w), k = 1 / (1 + al / A); b0 = (1 + al * A) * k; b1 = a1 = -2 * c * k; b2 = (1 - al * A) * k; a2 = (1 - al / A) * k; }
        void shelf (float hz, float db, bool top, float sr) { const float A = std::pow (10.f, db / 40), w = 2 * kPi * hz / sr, c = top ? -std::cos (w) : std::cos (w), al = std::sin (w) * .7071f, r = 2 * std::sqrt (A) * al, sign = top ? -1.f : 1.f, k = 1 / ((A + 1) + (A - 1) * c + r); b0 = A * ((A + 1) - (A - 1) * c + r) * k; b1 = sign * 2 * A * ((A - 1) - (A + 1) * c) * k; b2 = A * ((A + 1) - (A - 1) * c - r) * k; a1 = sign * -2 * ((A - 1) + (A + 1) * c) * k; a2 = ((A + 1) + (A - 1) * c - r) * k; }
    };
    double rate = 48000; int quiet = 1 << 30; float shade[kChunk] {}, duck = 0, fast = .02f, slow = .0004f, gains[8] {};
    float held[2] {}, count = 1; Line combLine[2]; float combLow[2] {}, combLength = 0; float ap[2][6] {}, phaseBack[2] {}, lfo = 0, level = 0; Biquad bands[2][3]; float lastEq[4] { 999 }, monoState = 0, monoState2 = 0;
    Line echo[2]; float echoLow[2] {}, echoHigh[2] {}, echoLength = 0, echoNext = 0, echoFade = 1; Line pre[2], diffuser[2][kDiffusers], tank[kLines]; float soft[kLines] {}, length[kLines] {}, cutLow[2] {}, wobble = 0;

    static constexpr int kRing = 32, kAhead = 2; float came[2][kRing] {}, stairs[2][kRing] {}, mend[2][kRing] {}; int cursor = 0;

    static float longest (int k) { static constexpr float ms[kLines] { 61.3f, 71.9f, 83.7f, 97.1f, 108.7f, 121.3f, 137.9f, 153.1f }; return ms[k]; }
    float pole (float hz) const { return 1 - std::exp (-2 * kPi * std::min (hz / (float) rate, .45f)); }
    /** How much of an effect to use, moved without steps. False: asleep, nothing to do. */
    bool wake (int k, bool on, float want, int n, float& from, float& step) { if (! on) want = 0; from = gains[k]; if (from <= 0 && want <= 0) return false; const float reach = (float) n / (.006f * (float) rate), to = std::clamp (want, from - reach, from + reach); gains[k] = to; step = (to - from) / (float) n; return true; }

    void crush (float* L, float* R, int n, const Settings& s) {
        float g, d; if (! wake (0, s.crush, s.crushMix, n, g, d)) { count = 1; return; } const float inc = std::min (1.f, s.hold / (float) rate), q = std::exp2 (s.bits - 1);
        for (int i = 0; i < n; ++i) { count += inc; if (count >= 1) { count -= std::floor (count); held[0] = std::round (L[i] * q) / q; held[1] = std::round (R[i] * q) / q; } g += d; L[i] += g * (held[0] - L[i]); R[i] += g * (held[1] - R[i]); }
    }
    /** The same staircase, but its edges fall between the samples and have a limited band: only the folding of the chosen rate is left.
        Everything comes out kAhead + Edge::kHalf samples late, mixed or not, so that nothing jumps when the mix opens. */
    void cleanCrush (float* L, float* R, int n, const Settings& s) {
        float g, d; if (! wake (0, s.crush, s.crushMix, n, g, d)) g = d = 0; const float inc = std::min (1.f, s.hold / (float) rate), q = std::exp2 (s.bits - 1); const bool every = inc >= 1; const auto at = [&] (int k) { return (size_t) ((cursor + k) & (kRing - 1)); };
        for (int i = 0; i < n; ++i) {
            cursor = (cursor + 1) & (kRing - 1); came[0][at (0)] = L[i]; came[1][at (0)] = R[i]; count += inc; g += d; const bool edge = count >= 1; float late = 0; if (edge) { count -= std::floor (count); late = every ? 0 : std::min (count / inc, 1.f); }
            for (int c = 0; c < 2; ++c) {
                if (edge) {
                    const float x0 = came[c][at (-kAhead - 2)], x1 = came[c][at (-kAhead - 1)], x2 = came[c][at (-kAhead)], x3 = came[c][at (-kAhead + 1)], t = 1 - late;
                    const float x = x1 + .5f * t * (x2 - x0 + t * (2 * x0 - 5 * x1 + 4 * x2 - x3 + t * (3 * (x1 - x2) + x3 - x0))), y = std::round (x * q) / q, jump = y - held[c]; held[c] = y;
                    if (jump != 0 && ! every) Edge::get().add (late, [&] (int k, float w) { mend[c][at (k)] += jump * w; });
                }
                stairs[c][at (0)] = held[c]; const size_t out = at (-Edge::kHalf); const float wet = stairs[c][out] + mend[c][out], dry = came[c][at (-kAhead - Edge::kHalf)]; mend[c][out] = 0; (c ? R : L)[i] = dry + g * (wet - dry);
            }
        }
    }
    void comb (float* L, float* R, int n, const Settings& s, float note) {
        float g, d; if (! wake (1, s.comb, s.combMix, n, g, d)) { combLine[0].forget(); combLine[1].forget(); combLow[0] = combLow[1] = 0; combLength = 0; return; }
        const float hz = 440 * std::exp2 ((note + s.tune - 69) / 12), c = pole (s.combTone), want = std::clamp ((float) rate / hz - (1 - c) / c, 3.f, (float) rate / 20), fb = .995f * std::pow (s.ring, .35f), trim = std::sqrt (1 - fb * fb) * 1.3f + .1f; if (combLength == 0) combLength = want;
        for (int i = 0; i < n; ++i) { combLength += .004f * (want - combLength); g += d; for (int k = 0; k < 2; ++k) { float& x = (k ? R : L)[i]; combLow[k] += c * ((s.combClean ? combLine[k].sharp (combLength) : combLine[k].read (combLength)) - combLow[k]); const float y = x + fb * combLow[k]; combLine[k].write (y); x += g * (y * trim - x); } }
    }
    void phase (float* L, float* R, int n, const Settings& s) {
        float g, d; if (! wake (2, s.phaser, s.phaserMix, n, g, d)) { for (int c = 0; c < 2; ++c) { phaseBack[c] = 0; for (float& x : ap[c]) x = 0; } return; }
        lfo += (float) (s.sweep * n / rate); lfo -= std::floor (lfo); const float fb = .88f * s.resonance;
        for (int c = 0; c < 2; ++c) { const float hz = 900 * std::exp2 (2.6f * s.depth * std::sin (2 * kPi * (lfo + .18f * (float) c))), t = std::tan (kPi * std::min (hz / (float) rate, .45f)), a = (t - 1) / (t + 1); auto* x = c ? R : L; float w = g;
            for (int i = 0; i < n; ++i) { float y = x[i] + fb * phaseBack[c]; for (float& z : ap[c]) { const float o = a * y + z; z = y - a * o; y = o; } phaseBack[c] = y; w += d; x[i] = x[i] + w * .5f * (y - x[i]); } }
    }
    void punch (float* L, float* R, int n, const Settings& s) {
        float g, d; if (! wake (3, s.punch, s.amount, n, g, d)) { level = 0; return; } const float a = 1 - std::exp (-1 / (s.attack * (float) rate)), r = 1 - std::exp (-1 / (s.release * (float) rate));
        for (int i = 0; i < n; ++i) { g += d; const float x = std::max (std::abs (L[i]), std::abs (R[i])); level += (x > level ? a : r) * (x - level); const float over = std::max (0.f, std::log2 (level + 1e-9f) + 1 + 5 * g), k = std::exp2 (-over * (.5f + .4f * g) + 2.1f * g); L[i] *= k; R[i] *= k; }
    }
    void tone (float* L, float* R, int n, const Settings& s) {
        const bool flat = ! s.eq || (std::abs (s.low) < .01f && std::abs (s.mid) < .01f && std::abs (s.high) < .01f); const float now[4] { flat ? 0 : s.low, flat ? 0 : s.mid, s.midAt, flat ? 0 : s.high }; float g, d; if (! wake (4, ! flat, 1, n, g, d)) { for (auto& c : bands) for (auto& b : c) b.clear(); lastEq[0] = 999; return; }
        if (! flat && ! std::equal (now, now + 4, lastEq)) { std::copy (now, now + 4, lastEq); const auto sr = (float) rate; for (auto& c : bands) { c[0].shelf (140, s.low, false, sr); c[1].bell (std::min (s.midAt, sr * .4f), s.mid, .9f, sr); c[2].shelf (6500, s.high, true, sr); } }
        for (int c = 0; c < 2; ++c) { auto* x = c ? R : L; float w = g; for (int i = 0; i < n; ++i) { w += d; x[i] += w * (bands[c][2].run (bands[c][1].run (bands[c][0].run (x[i]))) - x[i]); } }
    }
    void wide (float* L, float* R, int n, const Settings& s) {
        float g, d; if (! wake (5, s.stereo && (std::abs (s.width - 1) > .001f || s.monoUnder > 20.5f), 1, n, g, d)) { monoState = monoState2 = 0; return; } const float c = pole (s.monoUnder); const bool cut = s.monoUnder > 20.5f;
        for (int i = 0; i < n; ++i) { g += d; const float m = .5f * (L[i] + R[i]), side = .5f * (L[i] - R[i]); monoState += c * (side - monoState); monoState2 += c * (side - monoState - monoState2); const float t = s.width * (cut ? side - monoState - monoState2 : side), y = side + g * (t - side); L[i] = m + y; R[i] = m - y; }
    }
    void space (float* L, float* R, int n, const Settings& s, double bpm) { delay (L, R, n, s, bpm); reverb (L, R, n, s); }
    void delay (float* L, float* R, int n, const Settings& s, double bpm) {
        float g, d; if (! wake (6, s.delay, s.delayMix, n, g, d)) { for (int c = 0; c < 2; ++c) { echo[c].forget(); echoLow[c] = echoHigh[c] = 0; } echoLength = 0; echoFade = 1; return; }
        static constexpr double beats[] { 2, 1, .75, .5, 1. / 3, .375, .25, 1. / 6, .1875, .125, .0625 }; const auto want = (float) std::clamp (beats[(size_t) std::clamp (s.time, 0, 10)] * 60 / std::max (bpm, 20.) * rate, 8., rate * 3);
        if (echoLength == 0) echoLength = want; if (echoFade >= 1 && std::abs (want - echoLength) > .5f) { echoNext = want; echoFade = 0; }
        const float lowTo = pole (s.delayTone < 0 ? 18000 * std::exp2 (s.delayTone * 6) : 18000), highTo = pole (s.delayTone > 0 ? 40 * std::exp2 (s.delayTone * 6) : 40), step = 1 / (.02f * (float) rate), swap = .5f * s.spread;
        for (int i = 0; i < n; ++i) {
            g += d; float e[2]; for (int c = 0; c < 2; ++c) { e[c] = echo[c].read (echoLength); if (echoFade < 1) e[c] += echoFade * (echo[c].read (echoNext) - e[c]); echoLow[c] += lowTo * (e[c] - echoLow[c]); echoHigh[c] += highTo * (echoLow[c] - echoHigh[c]); e[c] = echoLow[c] - echoHigh[c]; }
            if (echoFade < 1 && (echoFade += step) >= 1) { echoFade = 1; echoLength = echoNext; }
            const float mono = .5f * (L[i] + R[i]), inL = L[i] + s.spread * (mono * 1.4f - L[i]), inR = R[i] * (1 - s.spread), fl = e[0] + 2 * swap * (e[1] - e[0]), fr = e[1] + 2 * swap * (e[0] - e[1]);
            echo[0].write (softTanh (inL + s.repeat * fl)); echo[1].write (softTanh (inR + s.repeat * fr)); const float w = g * (1 - s.delayDuck * shade[i]); L[i] += w * e[0]; R[i] += w * e[1];
        }
    }
    void reverb (float* L, float* R, int n, const Settings& s) {
        float g, d; if (! wake (7, s.reverb, s.reverbMix, n, g, d)) { for (int c = 0; c < 2; ++c) { pre[c].forget(); cutLow[c] = 0; for (auto& x : diffuser[c]) x.forget(); } for (int k = 0; k < kLines; ++k) { tank[k].forget(); soft[k] = 0; length[k] = 0; } return; }
        const float scale = .12f + .88f * s.size, damp = pole (s.damp), cut = pole (s.cut); float want[kLines], gain[kLines]; for (int k = 0; k < kLines; ++k) { want[k] = longest (k) * .001f * (float) rate * scale; if (length[k] == 0) length[k] = want[k]; gain[k] = std::pow (10.f, -3 * want[k] / (s.decay * (float) rate)); }
        static constexpr float small[2][kDiffusers] { { 4.7f, 6.9f, 11.3f, 17.1f }, { 5.1f, 7.3f, 12.1f, 16.3f } }; int spread[2][kDiffusers]; for (int c = 0; c < 2; ++c) for (int k = 0; k < kDiffusers; ++k) spread[c][k] = std::max (2, (int) (small[c][k] * .001f * (float) rate));
        wobble += (float) (.31 * n / rate); wobble -= std::floor (wobble); float drift[kLines]; for (int k = 0; k < kLines; ++k) drift[k] = (float) rate * .00012f * (1 + std::sin (2 * kPi * (wobble + (float) k / kLines))); const float early = std::max (1.f, s.before * (float) rate);
        for (int i = 0; i < n; ++i) {
            g += d; float in[2]; for (int c = 0; c < 2; ++c) { pre[c].write ((c ? R : L)[i]); float x = pre[c].read (early); cutLow[c] += cut * (x - cutLow[c]); x -= cutLow[c]; for (int k = 0; k < kDiffusers; ++k) { const float z = diffuser[c][k].back (spread[c][k]), y = x + .62f * z; diffuser[c][k].write (y); x = z - .62f * y; } in[c] = x; }
            float v[kLines]; for (int k = 0; k < kLines; ++k) { length[k] += std::clamp (want[k] + drift[k] - length[k], -.25f, .25f); soft[k] += damp * (tank[k].read (length[k]) - soft[k]); v[k] = gain[k] * soft[k]; }
            float l = 0, r = 0; for (int k = 0; k < kLines; k += 2) { l += (k & 2 ? -1.f : 1.f) * v[k]; r += (k & 2 ? -1.f : 1.f) * v[k + 1]; }
            for (int h = 1; h < kLines; h *= 2) for (int a = 0; a < kLines; a += 2 * h) for (int k = a; k < a + h; ++k) { const float x = v[k], y = v[k + h]; v[k] = x + y; v[k + h] = x - y; }       // an orthogonal mix: nothing gained, nothing lost
            for (int k = 0; k < kLines; ++k) tank[k].write (v[k] * .35355339f + in[k & 1] * .5f);
            const float w = g * (1 - s.reverbDuck * shade[i]); L[i] += w * l * .9f; R[i] += w * r * .9f;
        }
    }
};
}

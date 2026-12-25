#include "Recipes.h"
#include "Dsp.h"
#include <cstdlib>

namespace singular {
namespace {

using Buf = std::vector<float>;
float sn (float x) { return std::sin (kTwoPi * x); }
float dice (int a, int b) { Rng r ((uint32_t) (a * 92821 + b * 68917 + 41)); r.next(); r.next(); r.next(); return r.uni(); }
/** Random value number k of a family; the family number may move, which morphs one set into the next. */
float diceAt (float seed, int k) { const float f = std::floor (seed); return lerp (dice ((int) f, k), dice ((int) f + 1, k), seed - f); }

struct Args { float v[8] {}; int n = 0; float at (int i, float d) const { return i < n ? v[i] : d; } };

struct Cook {
    int n; float t; Buf x, im, tmp; bool ok = true;
    Cook (int n_, float t_) : n (n_), t (t_), x ((size_t) n_), im ((size_t) n_), tmp ((size_t) n_) {}

    // ---- spectrum, harmonics 1 .. n/2-1. Phases are free: a table only has to be steady from frame to frame.
    template <typename F> void spectral (Buf& b, F&& f) {              // f (h, re, im)
        std::fill (im.begin(), im.end(), 0.f); fft (b.data(), im.data(), n, false); b[0] = im[0] = 0; b[(size_t) n / 2] = im[(size_t) n / 2] = 0;
        f (b, im);
        for (int h = 1; h < n / 2; ++h) { b[(size_t) (n - h)] = b[(size_t) h]; im[(size_t) (n - h)] = -im[(size_t) h]; }
        fft (b.data(), im.data(), n, true);
    }
    template <typename A, typename P> void partials (Buf& b, int count, A&& amp, P&& ph) {
        std::fill (b.begin(), b.end(), 0.f);
        spectral (b, [&] (Buf& re, Buf& i) { for (int h = 1; h <= std::min (count, n / 2 - 1); ++h) { const float a = amp (h) * .5f * (float) n; if (a == 0) continue; const float p = kTwoPi * ph (h); re[(size_t) h] = a * std::sin (p); i[(size_t) h] = -a * std::cos (p); } });
    }
    static float zero (int) { return 0; }
    template <typename F> void each (F&& f) { for (int i = 0; i < n; ++i) x[(size_t) i] = f (x[(size_t) i], ((float) i + .5f) / (float) n); }
    float read (const Buf& b, float p) const { p = wrap01 (p) * (float) n - .5f; if (p < 0) p += (float) n; const int i = (int) p; return lerp (b[(size_t) (i & (n - 1))], b[(size_t) ((i + 1) & (n - 1))], p - (float) i); }
    template <typename F> void rephase (F&& f) { tmp = x; each ([&] (float, float p) { return read (tmp, f (p)); }); }
    /** a whole number of periods is needed to close the cycle: between two of them, both are heard */
    template <typename F> static float whole (float k, F&& f) { const float a = std::floor (k), m = k - a; return m < 1e-3f ? f (a) : lerp (f (a), f (a + 1), m); }

    static bool member (int kind, int h) {
        switch (kind) {
            case 1: { if (h == 1) return true; for (int d = 2; d * d <= h; ++d) if (h % d == 0) return false; return true; }                                 // primes
            case 2: { int a = 1, b = 2; while (a < h) { const int c = a + b; a = b; b = c; } return a == h; }                                                  // Fibonacci
            case 3: { const int r = (int) std::lround (std::sqrt ((double) h)); return r * r == h; }                                                           // squares
            case 4: return (h & (h - 1)) == 0;                                                                                                                // octaves
            case 5: { while (h % 2 == 0) h /= 2; while (h % 3 == 0) h /= 3; return h == 1; }                                                                   // fifths and octaves
            case 6: { const int r = (int) ((std::sqrt (8. * h + 1) - 1) / 2 + .5); return r * (r + 1) / 2 == h; }                                             // triangular numbers
            case 7: { while (h % 2 == 0) h /= 2; while (h % 7 == 0) h /= 7; return h == 1; }                                                                   // sevenths
            default: { int bits = 0; for (int q = h; q; q >>= 1) bits += q & 1; return bits & 1; }                                                            // Thue-Morse
        }
    }

    bool source (Buf& b, const std::string& op, const Args& a) {
        auto fill = [&] (auto&& f) { for (int i = 0; i < n; ++i) b[(size_t) i] = f (((float) i + .5f) / (float) n); };
        const float A = a.at (0, 0), B = a.at (1, 0), C = a.at (2, 0), D = a.at (3, 0);
        if (op == "sine") fill ([] (float p) { return sn (p); });
        else if (op == "saw") fill ([] (float p) { return 1 - 2 * p; });
        else if (op == "square") fill ([] (float p) { return p < .5f ? 1.f : -1.f; });
        else if (op == "tri") fill ([] (float p) { return 1 - 4 * std::fabs (wrap01 (p + .25f) - .5f); });
        else if (op == "pulse") fill ([&] (float p) { return p < A ? 1.f : -1.f; });
        else if (op == "part") fill ([&] (float p) { return whole (A, [&] (float k) { return sn (k * p + B); }); });                              // one partial
        else if (op == "add") partials (b, (int) a.at (1, 64), [&] (int h) { return std::pow ((float) h, -A); }, zero);                            // slope, count
        else if (op == "odd") partials (b, (int) a.at (1, 64), [&] (int h) { return h & 1 ? std::pow ((float) h, -A) : 0.f; }, zero);
        else if (op == "every") partials (b, (int) a.at (3, 128), [&] (int h) { const int k = std::max (1, (int) std::lround (A)); return h >= (int) B && (h - (int) B) % k == 0 ? std::pow ((float) h, -C) : 0.f; }, zero);
        else if (op == "set") partials (b, (int) a.at (2, 128), [&] (int h) { return member ((int) A, h) ? std::pow ((float) h, -B) : 0.f; }, [&] (int h) { return D * diceAt (3, h); });
        else if (op == "bump") partials (b, n / 2, [&] (int h) { const float d = ((float) h - A) / B; return std::fabs (d) < 4 ? std::exp (-d * d) : 0.f; }, [&] (int h) { return a.at (2, 1) * dice (7, h); });
        else if (op == "form") partials (b, 180, [&] (int h) {                                                                                     // three resonances in Hz, sharpness
            const float f = 65.f * (float) h; float s = .04f / (float) h; const float g[] { 1, .6f, .35f }; for (int k = 0; k < 3; ++k) { const float c = a.at (k, 1000), d = (f - c) / (c / a.at (3, 8) + 30); s += g[k] * std::exp (-d * d); } return s; }, [] (int h) { return .003f * (float) (h * h); });
        else if (op == "vowel") { static const float F[5][3] { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 500, 850, 2410 }, { 300, 640, 2240 } }; const float v = clampf (A, 0, 4); const int k = std::min (3, (int) v); const float m = v - (float) k, up = a.at (1, 1);
            partials (b, 160, [&] (int h) { const float f = 65.f * (float) h; float s = .05f / (float) h; for (int q = 0; q < 3; ++q) { const float c = std::exp (lerp (std::log (F[k][q]), std::log (F[k + 1][q]), m)) * up, d = (f - c) / (c * .09f + 35); s += (q == 0 ? 1.f : q == 1 ? .7f : .4f) * std::exp (-d * d); } return s; }, [] (int h) { return .0025f * (float) (h * h); }); }
        else if (op == "noise") partials (b, (int) a.at (2, 128), [&] (int h) { const float r = diceAt (A, h); return r * r * std::pow ((float) h, -B); }, [&] (int h) { return dice (11, h); });  // family, slope, count
        else if (op == "walk") fill ([&] (float p) { const float q = p * B; const int k = (int) q; const float m = q - (float) k, s = m * m * (3 - 2 * m); return 2 * lerp (diceAt (A, k), diceAt (A, (k + 1) % std::max (1, (int) B)), s) - 1; });
        else if (op == "steps") fill ([&] (float p) { return 2 * diceAt (A, (int) (p * B)) - 1; });
        else if (op == "fm") fill ([&] (float p) { return whole (A, [&] (float k) { return std::sin (kTwoPi * p + B * std::sin (kTwoPi * k * p + (C > 0 ? D * sn (C * p) : 0.f))); }); });       // ratio, index, ratio and index of a second modulator
        else if (op == "burst") fill ([&] (float p) { return std::pow (.5f - .5f * std::cos (kTwoPi * p), a.at (1, 2)) * whole (A, [&] (float k) { return sn (k * p + C); }); });                       // carrier, narrowness
        else if (op == "pulses") fill ([&] (float p) { float s = 0; for (int k = 0; k < (int) A; ++k) { const float c = wrap01 (.1f + C * (float) k * (1 + .17f * (float) k)), d = (wrap01 (p - c + .5f) - .5f) / B; s += (k & 1 ? -1.f : 1.f) * std::exp (-d * d); } return s; });
        else if (op == "chaos") { const int m = std::max (2, (int) B); std::vector<float> s ((size_t) m); float v = .37f; for (int k = 0; k < 40; ++k) v = A * v * (1 - v);
            for (auto& q : s) { v = A * v * (1 - v); q = 2 * v - 1; } fill ([&] (float p) { const float q = p * (float) m; const int k = (int) q; return lerp (s[(size_t) (k % m)], s[(size_t) ((k + 1) % m)], q - (float) k); }); }
        else if (op == "cheb") fill ([&] (float p) { const float c = clampf (B * sn (p), -1, 1); return whole (A, [&] (float k) { return std::cos (k * std::acos (c)); }); });
        else return false;
        return true;
    }

    void step (const std::string& op, const Args& a) {
        const float A = a.at (0, 0), B = a.at (1, 0), C = a.at (2, 0);
        // ---- amplitude
        if (op == "fold") each ([&] (float v, float) { return std::sin (kPi * .5f * v * (1 + 7 * A) + B); });
        else if (op == "drive") each ([&] (float v, float) { return std::tanh (v * (1 + 11 * A) + B) - std::tanh (B); });
        else if (op == "clip") each ([&] (float v, float) { return clampf (v * (1 + 9 * A) + B, -1, 1); });
        else if (op == "rect") each ([&] (float v, float) { return lerp (v, std::fabs (v) * 2 - 1, A); });
        else if (op == "crush") each ([&] (float v, float) { return std::round (v * A) / A; });
        else if (op == "wrap") each ([&] (float v, float) { const float q = v * A * .5f + .5f; return 2 * (q - std::floor (q)) - 1; });
        else if (op == "gapped") each ([&] (float v, float) { return std::fabs (v) < A ? 0.f : v - (v > 0 ? A : -A); });
        // ---- time inside the cycle
        else if (op == "bend") rephase ([&] (float p) { const float k = .5f - .48f * A; return p < k ? .5f * p / k : .5f + .5f * (p - k) / (1 - k); });
        else if (op == "mirror") rephase ([&] (float p) { return lerp (p, p < .5f ? 2 * p : 2 - 2 * p, A); });
        else if (op == "stairs") rephase ([&] (float p) { return lerp (p, (std::floor (p * A) + .5f) / A, a.at (1, 1)); });
        else if (op == "pm") rephase ([&] (float p) { return p + whole (A, [&] (float k) { return B * sn (k * p + C); }); });
        else if (op == "self") { tmp = x; float m = 0; for (auto v : x) m = std::max (m, std::fabs (v)); m = 1 / std::max (m, 1e-6f); each ([&] (float v, float p) { return read (tmp, p + A * v * m); }); }
        else if (op == "sync") { tmp = x; each ([&] (float, float p) { return read (tmp, p * A) * (1 - B * p); }); }                                    // speed, fall of the window
        else if (op == "repeat") { tmp = x; each ([&] (float, float p) { return whole (A, [&] (float k) { return read (tmp, p * k); }); }); }
        else if (op == "reverse") { tmp = x; each ([&] (float v, float p) { return lerp (v, read (tmp, 1 - p), A); }); }
        else if (op == "win") each ([&] (float v, float p) { return v * std::pow (.5f - .5f * std::cos (kTwoPi * wrap01 (p + B)), A); });
        else if (op == "am") each ([&] (float v, float p) { return v * (1 - B + B * whole (A, [&] (float k) { return .5f + .5f * sn (k * p + C); })); });
        else if (op == "ring") each ([&] (float v, float p) { return lerp (v, v * whole (A, [&] (float k) { return sn (k * p); }), a.at (1, 1)); });
        else if (op == "decay") each ([&] (float v, float p) { return v * std::exp (-A * p); });
        // ---- spectrum
        else if (op == "lp") spectral (x, [&] (Buf& re, Buf& i) { for (int h = 1; h < n / 2; ++h) { const float g = 1 / std::sqrt (1 + std::pow ((float) h / A, 2 * a.at (1, 2))) + (C > 0 ? C * std::exp (-((float) h - A) * ((float) h - A) / (1 + .02f * A * A)) : 0.f); re[(size_t) h] *= g; i[(size_t) h] *= g; } });
        else if (op == "hp") spectral (x, [&] (Buf& re, Buf& i) { for (int h = 1; h < n / 2; ++h) { const float g = 1 / std::sqrt (1 + std::pow (A / (float) h, 2 * a.at (1, 2))); re[(size_t) h] *= g; i[(size_t) h] *= g; } });
        else if (op == "bp") spectral (x, [&] (Buf& re, Buf& i) { for (int h = 1; h < n / 2; ++h) { const float d = std::log2 ((float) h / A) / B, g = C + (1 - C) * std::exp (-d * d); re[(size_t) h] *= g; i[(size_t) h] *= g; } });        // centre, octaves, floor
        else if (op == "form") spectral (x, [&] (Buf& re, Buf& i) { for (int h = 1; h < n / 2; ++h) { const float f = 65.f * (float) h; float g = .05f; const float w[] { 1, .7f, .45f }; for (int k = 0; k < 3; ++k) { const float c = a.at (k, 1000), d = (f - c) / (c / a.at (3, 8) + 30); g += w[k] * std::exp (-d * d); } re[(size_t) h] *= g; i[(size_t) h] *= g; } });
        else if (op == "notch") spectral (x, [&] (Buf& re, Buf& i) { for (int h = 1; h < n / 2; ++h) { const float d = std::log2 ((float) h / A) / B, g = 1 - std::exp (-d * d); re[(size_t) h] *= g; i[(size_t) h] *= g; } });
        else if (op == "teeth") spectral (x, [&] (Buf& re, Buf& i) { for (int h = 1; h < n / 2; ++h) { const float g = lerp (1.f, std::pow (std::fabs (std::cos (kPi * (float) h * A + C)), 4.f), B); re[(size_t) h] *= g; i[(size_t) h] *= g; } });       // comb over the harmonics
        else if (op == "tilt") spectral (x, [&] (Buf& re, Buf& i) { for (int h = 1; h < n / 2; ++h) { const float g = std::pow ((float) h, A); re[(size_t) h] *= g; i[(size_t) h] *= g; } });
        else if (op == "sieve") spectral (x, [&] (Buf& re, Buf& i) { for (int h = 2; h < n / 2; ++h) { const float g = clampf ((diceAt (A, h) - B) * 6 + .5f, 0, 1); re[(size_t) h] *= g; i[(size_t) h] *= g; } });                                       // family, density removed
        else if (op == "disperse") spectral (x, [&] (Buf& re, Buf& i) { for (int h = 1; h < n / 2; ++h) turn (re, i, h, A * .001f * (float) h * (float) h); });
        else if (op == "scatter") spectral (x, [&] (Buf& re, Buf& i) { for (int h = 2; h < n / 2; ++h) turn (re, i, h, A * (diceAt (B, h) - .5f)); });
        else if (op == "even") spectral (x, [&] (Buf& re, Buf& i) { for (int h = 2; h < n / 2; h += 2) { re[(size_t) h] *= A; i[(size_t) h] *= A; } });
        else if (op == "fund") spectral (x, [&] (Buf& re, Buf& i) { re[1] *= A; i[1] *= A; });
        else if (op == "shift" || op == "stretch") spectral (x, [&] (Buf& re, Buf& i) {                                                          // moves the partials up by a number, or by a factor
            Buf r ((size_t) n / 2, 0.f), j ((size_t) n / 2, 0.f); for (int h = 1; h < n / 2; ++h) { const float to = op == "shift" ? (float) h + A : 1 + (float) (h - 1) * A; const int k = (int) std::floor (to); const float m = to - (float) k; for (int q = 0; q < 2; ++q) if (k + q >= 1 && k + q < n / 2) { const float w = q ? m : 1 - m; r[(size_t) (k + q)] += w * re[(size_t) h]; j[(size_t) (k + q)] += w * i[(size_t) h]; } }
            std::copy (r.begin(), r.end(), re.begin()); std::copy (j.begin(), j.end(), i.begin()); });
        else if (op == "blur") spectral (x, [&] (Buf& re, Buf& i) { Buf m ((size_t) n / 2); for (int h = 1; h < n / 2; ++h) m[(size_t) h] = std::hypot (re[(size_t) h], i[(size_t) h]); const int w = std::max (1, (int) A);
            for (int h = 1; h < n / 2; ++h) { float s = 0; int c = 0; for (int q = std::max (1, h - w); q <= std::min (n / 2 - 1, h + w); ++q, ++c) s += m[(size_t) q]; s /= (float) c; const float p = kTwoPi * dice (5, h); re[(size_t) h] = s * std::cos (p); i[(size_t) h] = s * std::sin (p); } });
        else ok = false;
    }
    static void turn (Buf& re, Buf& i, int h, float cycles) { const float c = std::cos (kTwoPi * cycles), s = std::sin (kTwoPi * cycles), r = re[(size_t) h], j = i[(size_t) h]; re[(size_t) h] = r * c - j * s; i[(size_t) h] = r * s + j * c; }
    void level (Buf& b) { double m = 0, pk = 1e-9; for (float v : b) m += v; m /= n; for (float v : b) pk = std::max (pk, std::fabs ((double) v - m)); for (float& v : b) v = (float) (((double) v - m) / pk); }

    float number (const std::string& s) {                                // "1", "1>4", "1>4>2"
        float p[8]; int k = 0; const char* c = s.c_str(); while (*c && k < 8) { char* e; p[k] = std::strtof (c, &e); if (e == c) { ok = false; return 0; } ++k; c = *e == '>' ? e + 1 : e; if (*e && *e != '>') { ok = false; return 0; } }
        if (k < 2) return k ? p[0] : 0;
        const float q = t * (float) (k - 1); const int i = std::min (k - 2, (int) q); return lerp (p[i], p[i + 1], q - (float) i);
    }
    void run (const char* recipe) {
        const std::string s (recipe); size_t at = 0; bool first = true;
        while (at <= s.size() && ok) {
            const size_t end = std::min (s.find ('|', at), s.size()); std::vector<std::string> w; std::string cur;
            for (size_t i = at; i < end; ++i) if (s[i] == ' ') { if (! cur.empty()) w.push_back (cur); cur.clear(); } else cur += s[i];
            if (! cur.empty()) w.push_back (cur);
            at = end + 1; if (w.empty()) { ok = false; return; }
            char mix = 0; float gain = 1; if (w[0][0] == '+' || w[0][0] == '*') { mix = w[0][0]; gain = number (w[0].substr (1)); w.erase (w.begin()); if (w.empty()) { ok = false; return; } }
            Args a; for (size_t i = 1; i < w.size() && a.n < 8; ++i) a.v[a.n++] = number (w[i]);
            if (first || mix) {                                          // a source: starts the wave, is added to it, or multiplies it
                Buf b ((size_t) n); if (! source (b, w[0], a)) { ok = false; return; }
                level (b);
                if (first) x = b; else for (int i = 0; i < n; ++i) x[(size_t) i] = mix == '+' ? x[(size_t) i] + gain * b[(size_t) i] : x[(size_t) i] * lerp (1.f, b[(size_t) i], gain);
            } else step (w[0], a);
            level (x); first = false;
        }
    }
};
} // namespace

bool cook (const char* recipe, float t, float* out, int n) { Cook c (n, t); c.run (recipe); if (! c.ok) return false; std::copy (c.x.begin(), c.x.end(), out); return true; }

} // namespace singular

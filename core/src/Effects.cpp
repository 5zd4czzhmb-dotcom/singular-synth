#include "Effects.h"

namespace singular {
namespace {

const HalfBandCoefs<8> kHbSharp (.04);
const HalfBandCoefs<4> kHbEasy (.18);

// 4x oversampled per-sample stereo processing. Dry/wet mixing happens inside, so both paths share the same phase.
struct Over4 {
    HalfBand<8> u1[2], d1[2]; HalfBand<4> u2[2], d2[2];
    void reset() { for (int c = 0; c < 2; ++c) { u1[c].reset(); d1[c].reset(); u2[c].reset(); d2[c].reset(); } }
    template <typename F> float run (int c, float x, F&& f) {
        float a[2], b[4];
        u1[c].up (kHbSharp, x, a[0], a[1]);
        u2[c].up (kHbEasy, a[0], b[0], b[1]); u2[c].up (kHbEasy, a[1], b[2], b[3]);
        for (auto& s : b) s = f (s);
        a[0] = d2[c].down (kHbEasy, b[0], b[1]); a[1] = d2[c].down (kHbEasy, b[2], b[3]);
        return d1[c].down (kHbSharp, a[0], a[1]);
    }
};

// Linkwitz-Riley 24 dB/oct split, also usable as the matching all-pass.
struct LR4 {
    Svf a[2], b[2], h[2]; Svf::Coef k;
    void set (float hz, float fs) { k.set (svfG (hz, fs), 1.41421356f); }
    void reset() { for (int c = 0; c < 2; ++c) { a[c].reset(); b[c].reset(); h[c].reset(); } }
    void split (int c, float x, float& lo, float& hi) {
        float lp, bp; a[c].run (k, x, lp, bp); const float hp = x - k.k * bp - lp;
        float l2, b2; b[c].run (k, lp, l2, b2); lo = l2;
        h[c].run (k, hp, l2, b2); hi = hp - k.k * b2 - l2;
    }
    float allpass (int c, float x) { float lo, hi; split (c, x, lo, hi); return lo + hi; }
};

inline float hardClip (float x) { return clampf (x, -1, 1); }
inline float tube (float x) { return x >= 0 ? 1 - std::exp (-x) : -(1 - std::exp (x * .7f)) * (1.f / .7f) * .8f; }

struct Distortion final : Effect {
    float past[2] {}; Over4 os; OnePole tone[2], tone2[2], dc[2]; LR4 x1, x2, ap; Ramp drv, wet, out;
    void allocate (float) override { reset(); }
    void reset() override { past[0] = past[1] = 0; os.reset(); x1.reset(); x2.reset(); ap.reset(); for (int c = 0; c < 2; ++c) tone[c].z = tone2[c].z = dc[c].z = 0; }
    static float curve (int algo, float in, float d, float extra) {
        switch (algo) {
            case 0: return tanhf_ (in);
            case 1: return hardClip (in);
            case 2: return sin01 (.25f * (in + extra));
            case 3: return tube (in * 1.1f + .15f) - .14f;
            case 4: return in > 0 ? tanhf_ (in * 1.6f) : .55f * hardClip (in * .8f) + .1f * sin01 (in * .5f);
            case 6: return tanhf_ (lerp (in, std::fabs (in) * 1.4f - .4f, .35f + .4f * d) * 1.2f);
            default: { const float s = tanhf_ (in); return .75f * s + .45f * sin01 (s * (1 + 2.5f * d)) * (.4f + .6f * std::fabs (s)); }  // Bark: rough woody growl
        }
    }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        using namespace fx::dist;
        const int algo = (int) p[Algo]; const float d = p[Drive], gain = std::pow (10.f, d * 2.1f), inv = 1.f / (float) n, bias = p[Bias] * .6f, fs4 = c.fs * 4;
        drv.to (gain, inv); wet.to (mix, inv); out.to (dbToGain (p[Out]) / std::pow (gain, .22f), inv);
        for (int k = 0; k < 2; ++k) { tone[k].hz (p[Tone], fs4); tone2[k].hz (p[Tone] * 1.3f, fs4); dc[k].hz (12, fs4); }
        x1.set (220, fs4); x2.set (2400, fs4); ap.set (2400, fs4);
        float* ch[2] { L, R };
        for (int i = 0; i < n; ++i) {
            const float g = drv.next(), w = wet.next(), o = out.next();
            for (int k = 0; k < 2; ++k) ch[k][i] = os.run (k, ch[k][i], [&] (float x) {
                const float now = x * g + bias; float y;
                if (algo == 5) {
                    float lo, hi, mid, top; x1.split (k, x, lo, hi); x2.split (k, hi, mid, top); lo = ap.allpass (k, lo);
                    y = .9f * tanhf_ (lo * (1 + (g - 1) * .25f)) + .8f * tanhf_ (mid * g + bias) + .7f * hardClip (top * g * .6f);
                } else {                                         // the curve is averaged over the path since the last sample: far less folds back
                    const float step = (now - past[k]) * .25f; float in = now; y = 0; past[k] = now;
                    for (int j = 0; j < 4; ++j, in -= step) y += curve (algo, in, d, .2f * x);
                    y *= .25f;
                }
                y = tone2[k].lp (tone[k].lp (dc[k].hp (y))) * o;
                return x + w * (y - x);
            });
        }
    }
};

struct Saturation final : Effect {
    Over4 os; OnePole lp[2], dc[2], air[2]; Ramp drv, wet;
    void allocate (float) override { reset(); }
    void reset() override { os.reset(); for (int c = 0; c < 2; ++c) lp[c].z = dc[c].z = air[c].z = 0; }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        const float d = p[fx::satu::Drive], g = 1 + 7 * d * d, warm = p[fx::satu::Warmth], inv = 1.f / (float) n, fs4 = c.fs * 4;
        drv.to (g, inv); wet.to (mix, inv);
        for (int k = 0; k < 2; ++k) { lp[k].hz (260, fs4); dc[k].hz (10, fs4); air[k].hz (20000.f - 11000.f * warm, fs4); }
        float* ch[2] { L, R };
        for (int i = 0; i < n; ++i) {
            const float gg = drv.next(), w = wet.next(), norm = std::pow (gg, -.6f);
            for (int k = 0; k < 2; ++k) ch[k][i] = os.run (k, ch[k][i], [&] (float x) {
                const float low = lp[k].lp (x), pre = x + warm * low;               // lows hit the curve harder
                const float b = .18f * warm, y = (tanhf_ (pre * gg + b) - tanhf_ (b)) * norm;
                return x + w * (air[k].lp (dc[k].hp (y)) - x);
            });
        }
    }
};

struct Crusher final : Effect {
    float ph = 0, hold[2] {}, step = 1; Rng rng; Ramp wet;
    void allocate (float) override { reset(); }
    void reset() override { ph = 0; hold[0] = hold[1] = 0; }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        const float lv = std::exp2 (p[fx::crush::Bits] - 1), inc = std::min (1.f, p[fx::crush::Rate] / c.fs), jit = p[fx::crush::Jitter];
        wet.to (mix, 1.f / (float) n);
        for (int i = 0; i < n; ++i) {
            ph += inc * step;
            if (ph >= 1) { ph -= 1; step = 1 + jit * .9f * rng.bi(); hold[0] = std::round (L[i] * lv) / lv; hold[1] = std::round (R[i] * lv) / lv; }
            const float w = wet.next(); L[i] += w * (hold[0] - L[i]); R[i] += w * (hold[1] - R[i]);
        }
    }
};

struct Reverb final : Effect {
    static constexpr int N = 8;
    static constexpr int D = 8; DelayLine line[N], diff[D], pre[2]; OnePole damp[N], low[N], cutL, cutR; float ph[N] {}, size = -1; Ramp wet, len[N], preD;
    void allocate (float fs) override {
        for (int i = 0; i < N; ++i) line[i].alloc ((int) (fs * .24f));
        for (auto& d : diff) d.alloc ((int) (fs * .03f));
        for (auto& d : pre) d.alloc ((int) (fs * .27f));
        reset();
    }
    void reset() override { for (auto& l : line) l.clear(); for (auto& d : diff) d.clear(); for (auto& d : pre) d.clear(); for (int i = 0; i < N; ++i) { damp[i].z = low[i].z = 0; ph[i] = (float) i / N; } cutL.z = cutR.z = 0; size = -1; }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        using namespace fx::rev;
        static const float ms[N] { 29.7f, 37.1f, 41.9f, 47.3f, 53.9f, 61.7f, 71.3f, 83.9f };
        static const float df[D] { 4.77f, 3.59f, 12.73f, 9.31f, 7.13f, 8.23f, 1.61f, 2.03f }, dg[D] { .62f, .62f, .62f, .62f, .55f, .55f, .5f, .5f };
        const float inv = 1.f / (float) n, sz = lerp (.35f, 2.2f, p[Size]);
        float g[N], depth = p[Mod] * p[Mod] * .0016f * c.fs;
        const float cut = 18000.f * std::exp2 (-p[Damp] * 4.6f);
        for (int i = 0; i < N; ++i) {
            const float d = ms[i] * .001f * sz * c.fs; if (size < 0) len[i].snap (d); else len[i].to (lerp (len[i].v, d, .02f), inv);
            g[i] = std::pow (10.f, -3.f * ms[i] * .001f * sz / p[Decay]);
            damp[i].hz (cut, c.fs); low[i].hz (p[LowCut] * .5f, c.fs);
            ph[i] = wrap01 (ph[i] + (.11f + .07f * (float) i) * c.dt);
        }
        const float pd = std::max (1.f, p[PreDelay] * c.fs); if (size < 0) preD.snap (pd); else preD.to (lerp (preD.v, pd, .05f), inv);
        size = sz; wet.to (mix, inv); cutL.hz (p[LowCut], c.fs); cutR.hz (p[LowCut], c.fs);
        int dn[D]; for (int k = 0; k < D; ++k) dn[k] = (int) (df[k] * .001f * c.fs);
        float md[N]; for (int i = 0; i < N; ++i) md[i] = depth * (1 + sin01 (ph[i]));
        for (int s = 0; s < n; ++s) {
            pre[0].push (cutL.hp (L[s])); pre[1].push (cutR.hp (R[s]));
            const float pv = preD.next(); float in[2] { pre[0].lin (pv), pre[1].lin (pv) };
            for (int k = 0; k < D; ++k) { auto& x = in[k & 1]; const float del = diff[k].at (dn[k]), v = x - dg[k] * del; diff[k].push (v); x = del + dg[k] * v; }
            float v[N], sum = 0;
            for (int i = 0; i < N; ++i) { const float o = line[i].cubic (len[i].next() + md[i]); v[i] = low[i].hp (damp[i].lp (o)) * g[i]; sum += v[i]; }
            sum *= 2.f / N;                                                              // Householder feedback matrix
            for (int i = 0; i < N; ++i) line[i].push (v[i] - sum + in[i & 1] * ((i & 2) ? -.5f : .5f));
            const float a = .55f * (v[0] - v[2] + v[4] - v[6] + .4f * (v[1] - v[5])), b = .55f * (v[1] - v[3] + v[5] - v[7] + .4f * (v[2] - v[6]));
            const float m = .5f * (a + b), sd = .5f * (a - b) * p[Width], w = wet.next(), dry = 1 - w * w;  // dry stays present until high settings
            L[s] = L[s] * dry + w * (m + sd) * 1.6f; R[s] = R[s] * dry + w * (m - sd) * 1.6f;
        }
    }
};

struct Delay final : Effect {
    DelayLine d[2]; OnePole lp[2], hp[2]; Ramp wet, t[2], fb; float ph = 0; bool fresh = true;
    void allocate (float fs) override { for (auto& x : d) x.alloc ((int) (fs * 3.1f)); reset(); }
    void reset() override { for (auto& x : d) x.clear(); lp[0].z = lp[1].z = hp[0].z = hp[1].z = 0; fresh = true; }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        using namespace fx::dly;
        const float inv = 1.f / (float) n; float sec = p[Sync] > .5f ? divisionBeats ((int) p[Div]) * 60.f / c.bpm : p[Time];
        while (sec > 2.f) sec *= .5f;
        ph = wrap01 (ph + .6f * c.dt);
        const float wow = p[Mod] * p[Mod] * .004f * c.fs * (sin01 (ph) + .4f * sin01 (ph * 3));
        for (int k = 0; k < 2; ++k) {
            const float tgt = clampf (sec * (1 + (k ? p[Offset] : -p[Offset]) * .5f) * c.fs + (k ? -wow : wow), 2.f, d[k].maxDelay());
            if (fresh) t[k].snap (tgt); else t[k].to (lerp (t[k].v, tgt, 1 - std::exp (-c.dt * 14)), inv);  // tape-like glide on time changes
            lp[k].hz (p[Tone], c.fs); hp[k].hz (p[LowCut], c.fs);
        }
        fresh = false; wet.to (mix, inv); fb.to (p[Feedback], inv);
        const bool pp = p[PingPong] > .5f;
        for (int i = 0; i < n; ++i) {
            float a = hp[0].hp (lp[0].lp (d[0].cubic (t[0].next()))), b = hp[1].hp (lp[1].lp (d[1].cubic (t[1].next())));
            const float f = fb.next(), w = wet.next(), fa = tanhf_ (a * f * .8f) * 1.25f, fbk = tanhf_ (b * f * .8f) * 1.25f;
            if (pp) { d[0].push (.5f * (L[i] + R[i]) + fbk); d[1].push (fa); } else { d[0].push (L[i] + fa); d[1].push (R[i] + fbk); }
            const float dry = 1 - w * w; L[i] = L[i] * dry + a * w; R[i] = R[i] * dry + b * w;
        }
    }
};

struct Chorus final : Effect {
    DelayLine d[2]; float ph = 0; Ramp wet, tap[4][2]; bool fresh = true;
    void allocate (float fs) override { for (auto& x : d) x.alloc ((int) (fs * .06f)); reset(); }
    void reset() override { for (auto& x : d) x.clear(); fresh = true; }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        ph = wrap01 (ph + p[fx::cho::Rate] * c.dt); wet.to (mix, 1.f / (float) n);
        const int v = (int) p[fx::cho::Voices];
        for (int k = 0; k < v; ++k) for (int s = 0; s < 2; ++s) {
            const float t = (.009f + .0045f * (float) k + p[fx::cho::Depth] * .006f * (1 + sin01 (ph + .25f * (float) k + .37f * (float) s))) * c.fs;
            if (fresh) tap[k][s].snap (t); else tap[k][s].to (t, 1.f / (float) n);
        }
        fresh = false; const float g = 1.f / std::sqrt ((float) v);
        for (int i = 0; i < n; ++i) {
            d[0].push (L[i]); d[1].push (R[i]); float a = 0, b = 0;
            for (int k = 0; k < v; ++k) { a += d[k & 1].cubic (tap[k][0].next()); b += d[(k + 1) & 1].cubic (tap[k][1].next()); }
            const float w = wet.next() * .7f; L[i] += w * (a * g * 1.1f - L[i] * .5f); R[i] += w * (b * g * 1.1f - R[i] * .5f);
        }
    }
};

struct Phaser final : Effect {
    float ph = 0, z[2][12] {}, last[2] {}; Ramp wet, co[2], fb;
    void allocate (float) override { reset(); }
    void reset() override { std::memset (z, 0, sizeof z); last[0] = last[1] = 0; }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        using namespace fx::pha; const float inv = 1.f / (float) n;
        ph = wrap01 (ph + p[Rate] * c.dt); wet.to (mix, inv); fb.to (p[Feedback], inv);
        for (int k = 0; k < 2; ++k) { const float g = svfG (std::min (p[Center] * std::exp2 (2.4f * p[Depth] * sin01 (ph + .2f * (float) k)), c.fs * .4f), c.fs); co[k].to ((g - 1) / (g + 1), inv); }
        const int st = (int) p[Stages]; float* ch[2] { L, R };
        for (int i = 0; i < n; ++i) {
            const float w = wet.next() * .5f, f = fb.next();
            for (int k = 0; k < 2; ++k) {
                const float a = co[k].next(); float x = ch[k][i] + tanhf_ (last[k] * f);
                for (int s = 0; s < st; ++s) { const float y = a * x + z[k][s]; z[k][s] = x - a * y; x = y; }
                last[k] = x; ch[k][i] = ch[k][i] * (1 - w) + x * w;
            }
        }
    }
};

struct Flanger final : Effect {
    DelayLine d[2]; float ph = 0; Ramp wet, t[2], fb; bool fresh = true;
    void allocate (float fs) override { for (auto& x : d) x.alloc ((int) (fs * .035f)); reset(); }
    void reset() override { for (auto& x : d) x.clear(); fresh = true; }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        using namespace fx::fla; const float inv = 1.f / (float) n;
        ph = wrap01 (ph + p[Rate] * c.dt); wet.to (mix, inv); fb.to (p[Feedback], inv);
        for (int k = 0; k < 2; ++k) { const float s = p[Manual] * std::exp2 (1.8f * p[Depth] * sin01 (ph + .25f * (float) k)) * c.fs; const float v = clampf (s, 1.5f, d[k].maxDelay()); if (fresh) t[k].snap (v); else t[k].to (v, inv); }
        fresh = false; float* ch[2] { L, R };
        for (int i = 0; i < n; ++i) { const float w = wet.next(), f = fb.next();
            for (int k = 0; k < 2; ++k) { const float o = d[k].cubic (t[k].next()); d[k].push (ch[k][i] + tanhf_ (o * f * .8f) * 1.2f); ch[k][i] = ch[k][i] * (1 - .35f * w) + o * w * .65f; } }
    }
};

struct Width final : Effect {
    Svf s1; Svf::Coef k; Ramp wid, wet;
    void allocate (float) override { reset(); }
    void reset() override { s1.reset(); }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        k.set (svfG (p[fx::wid::MonoBass], c.fs), 1.41421356f); wid.to (p[fx::wid::Width], 1.f / (float) n); wet.to (mix, 1.f / (float) n);
        for (int i = 0; i < n; ++i) {
            const float m = .5f * (L[i] + R[i]), s = .5f * (L[i] - R[i]); float lp, bp; s1.run (k, s, lp, bp);
            const float side = (s - k.k * bp - lp) * wid.next(), w = wet.next(); L[i] += w * (m + side - L[i]); R[i] += w * (m - side - R[i]);
        }
    }
};

struct Eq final : Effect {
    Biquad lo, mid, hi; Svf hp[2], lp[2]; Svf::Coef kh, kl; Ramp wet;
    void allocate (float) override { reset(); }
    void reset() override { lo.reset(); mid.reset(); hi.reset(); for (int c = 0; c < 2; ++c) { hp[c].reset(); lp[c].reset(); } }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        using namespace fx::eq;
        lo.shelf (p[LowFreq], p[LowGain], c.fs, false); mid.peak (p[MidFreq], p[MidQ], p[MidGain], c.fs); hi.shelf (p[HighFreq], p[HighGain], c.fs, true);
        kh.set (svfG (p[LowCut], c.fs), 1.41421356f); kl.set (svfG (std::min (p[HighCut], c.fs * .45f), c.fs), 1.41421356f); wet.to (mix, 1.f / (float) n);
        const bool useLp = p[HighCut] < 19900.f; float* ch[2] { L, R };
        for (int i = 0; i < n; ++i) { const float w = wet.next();
            for (int k = 0; k < 2; ++k) { float l, b, x = hi.run (mid.run (lo.run (ch[k][i], k), k), k); hp[k].run (kh, x, l, b); x = x - kh.k * b - l; if (useLp) { lp[k].run (kl, x, l, b); x = l; } ch[k][i] += w * (x - ch[k][i]); } }
    }
};

struct Compressor final : Effect {
    float env = 0; Ramp gain, wet;
    void allocate (float) override { reset(); }
    void reset() override { env = 0; gain.snap (1); }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        using namespace fx::cmp;
        const float at = 1 - std::exp (-1.f / (p[Attack] * c.fs)), rl = 1 - std::exp (-1.f / (p[Release] * c.fs)), th = p[Threshold], sl = 1 - 1 / p[Ratio], mk = dbToGain (p[Makeup]);
        wet.to (mix, 1.f / (float) n);
        for (int i = 0; i < n; ++i) {
            const float pk = std::max (std::fabs (L[i]), std::fabs (R[i])); env += (pk > env ? at : rl) * (pk - env);
            if ((i & 3) == 0) { const float over = 20 * std::log10 (env + 1e-6f) - th, knee = 6; const float red = over <= -knee ? 0 : over >= knee ? over : (over + knee) * (over + knee) / (4 * knee); gain.to (dbToGain (-red * sl) * mk, .25f); }
            const float g = 1 + wet.next() * (gain.next() - 1); L[i] *= g; R[i] *= g;
        }
    }
};

struct Multiband final : Effect {
    Over4 os; LR4 a, b, ap; Ramp g[3], v[3], wet;
    void allocate (float) override { reset(); }
    void reset() override { os.reset(); a.reset(); b.reset(); ap.reset(); }
    void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) override {
        using namespace fx::mul; const float inv = 1.f / (float) n, fs4 = c.fs * 4;
        a.set (p[Split1], fs4); b.set (p[Split2], fs4); ap.set (p[Split2], fs4); wet.to (mix, inv);
        for (int k = 0; k < 3; ++k) { const float d = p[LowDrive + k], gg = std::pow (10.f, d * 1.7f); g[k].to (gg, inv); v[k].to (std::pow (gg, -.62f) * (k == 0 ? dbToGain (p[LowGain]) : k == 2 ? dbToGain (p[HighGain]) : 1.f), inv); }
        float* ch[2] { L, R };
        for (int i = 0; i < n; ++i) {
            const float g0 = g[0].next(), g1 = g[1].next(), g2 = g[2].next(), v0 = v[0].next(), v1 = v[1].next(), v2 = v[2].next(), w = wet.next();
            for (int k = 0; k < 2; ++k) ch[k][i] = os.run (k, ch[k][i], [&] (float x) {
                float lo, hi, mid, top; a.split (k, x, lo, hi); b.split (k, hi, mid, top); lo = ap.allpass (k, lo);
                return x + w * (tanhf_ (lo * g0) * v0 + tanhf_ (mid * g1 + .08f) * v1 - .08f * v1 + hardClip (top * g2) * v2 - x);
            });
        }
    }
};
} // namespace

std::unique_ptr<Effect> makeEffect (int id) {
    switch (id) {
        case fx::Dist: return std::make_unique<Distortion>();
        case fx::Sat: return std::make_unique<Saturation>();
        case fx::Crush: return std::make_unique<Crusher>();
        case fx::Reverb: return std::make_unique<Reverb>();
        case fx::Delay: return std::make_unique<Delay>();
        case fx::Chorus: return std::make_unique<Chorus>();
        case fx::Phaser: return std::make_unique<Phaser>();
        case fx::Flanger: return std::make_unique<Flanger>();
        case fx::Width: return std::make_unique<Width>();
        case fx::Eq: return std::make_unique<Eq>();
        case fx::Comp: return std::make_unique<Compressor>();
        default: return std::make_unique<Multiband>();
    }
}

float distortionLevel (const float* p, float drive, float mix, float rms) {
    using namespace fx::dist;
    const int algo = (int) p[Algo]; const float gain = std::pow (10.f, drive * 2.1f), bias = p[Bias] * .6f, out = dbToGain (p[Out]) / std::pow (gain, .22f);
    float sum = 0, mean = 0; constexpr int N = 12;                          // one turn of a sine
    for (int i = 0; i < N; ++i) {
        const float x = rms * 1.41421f * sin01 (((float) i + .5f) / N), in = x * gain + bias;
        const float y = (algo == 5 ? .85f * tanhf_ (in) : Distortion::curve (algo, in, drive, .2f * x)) * out, m = x + mix * (y - x); sum += m * m; mean += m;
    }
    return std::sqrt (std::max (1e-10f, sum / N - mean * mean / (N * N)));
}

} // namespace singular

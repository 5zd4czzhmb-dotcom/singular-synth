// One oscillator: up to 7 unison phases reading band-limited tables, phase shaping, folding,
// FM / PM / AM / ring modulation and band-limited hard sync from any other source.
#pragma once
#include "Wavetable.h"
#include "singular/Params.h"

namespace singular {

struct Tables { const TableBank* bank = nullptr; const Wavetable* user[kUserTables] {};
    const Wavetable* get (int i) const {
        if (i < kFactoryTables) return &bank->factory[i];
        const auto* u = user[std::min (i - kFactoryTables, kUserTables - 1)];
        return u != nullptr ? u : &bank->silentUser;
    } };

struct ShapeSettings { int mode = 0; float amt = 0, fold = 0; };

inline float shapePhase (int mode, float a, float p) {
    switch (mode) {
        case 1: { const float k = .5f - .47f * a; return p < k ? .5f * p / k : .5f + .5f * (p - k) / (1 - k); }              // Bend (phase distortion)
        case 2: { const float r = 1 + 7 * a; return std::min (p * r, 1.f - 1e-6f); }                                         // Squeeze (formant window)
        case 3: { const float m = p < .5f ? 2 * p : 2 - 2 * p; const float q = lerp (p, m, a); return q >= 1 ? q - 1 : q; }  // Mirror
        case 4: { const float n = 2 + 30 * (1 - a) * (1 - a); return lerp (p, std::floor (p * n) / n, std::min (1.f, a * 4)); } // Stairs
        default: return p;
    }
}
inline float shapeAmp (int mode, float a, float x) {
    switch (mode) {
        case 5: { const float g = 1 + 12 * a * a; return tanhf_ (x * g) * (1 / (.35f + .65f * tanhf_ (g))); }                // Drive
        case 6: { const float g = 1 + 5 * a, b = .55f * a; return tanhf_ (x * g + b) - tanhf_ (b); }                          // Asym
        case 7: { const float n = 1.5f + 30 * (1 - a) * (1 - a); return lerp (x, std::round (x * n) / n, std::min (1.f, a * 6)); } // Crush
        default: return x;
    }
}
inline float foldWave (float f, float x) { return f <= 0.f ? x : lerp (x, sin01 (.25f * x * (1 + 6 * f)), std::min (1.f, f * 5)); }

constexpr int kMaxUnison = 16;

class Oscillator {
public:
    void start (const float* p, Rng& rng, bool resetPhases) {
        for (int u = 0; u < 7; ++u) {
            const float r = rng.uni();
            if (resetPhases) phase[u] = wrap01 (p[osc::Phase] + p[osc::PhaseRand] * r + (u ? .137f * (float) u * std::min (1.f, p[osc::PhaseRand] * 4) : 0));
            nHeld[u] = rng.bi(); nPrev[u] = rng.bi();
        }
        for (int u = 7; u < kMaxUnison; ++u) {
            const float r = rng.uni();
            if (resetPhases) phase[u] = wrap01 (p[osc::Phase] + p[osc::PhaseRand] * r + .137f * (float) u * std::min (1.f, p[osc::PhaseRand] * 4));
            nHeld[u] = rng.bi(); nPrev[u] = rng.bi();
        }
        if (resetPhases) { dl = dr = 0; fresh = true; primed = false; level = -1; opPhase = 0; }
        driftPh = rng.uni(); driftVal = rng.bi() * .6f; driftTo = rng.bi();
    }

    // Called once per control tick with real-unit parameters.
    // sourceInc: cycles per sample of the modulating oscillator, 0 when it has no pitch.
    void prepare (const float* p, const Tables& t, float hz, float fsOs, int n, float drift, Rng& rng, float sourceInc = 0) {
        const float inv = 1.f / (float) n;
        on = p[osc::On] > .5f;
        if (! on) { gl.snap (0); gr.snap (0); sig = 0; return; }
        wave = (int) p[osc::Wave]; source = (int) p[osc::Source]; sync = p[osc::Sync] > .5f;
        uni = std::clamp ((int) p[osc::Unison], 1, kMaxUnison);
        driftPh += .004f + .003f * std::fabs (driftTo);
        if (driftPh >= 1) { driftPh = 0; driftTo = rng.bi(); }
        driftVal += .002f * (driftTo - driftVal);
        hz *= std::exp2 (p[osc::Octave] + (p[osc::Semi] + p[osc::Fine] * .01f + drift * driftVal * .45f) * (1.f / 12.f));
        const float base = std::min (hz / fsOs, .45f), det = p[osc::Detune] * .01f * (1.f / 12.f);
        const float norm = 1.f / std::sqrt ((float) uni), width = p[osc::Spread];
        opInc = std::min (base * p[osc::Ratio], .45f);
        for (int u = 0; u < uni; ++u) {
            const float x = uni > 1 ? 2.f * (float) u / (float) (uni - 1) - 1.f : 0.f;
            const float bend = x * (.82f + .18f * std::fabs (x));        // slightly uneven spacing sounds denser
            inc[u] = base * std::exp2 (bend * det);
            const float pan = x * width * ((u & 1) ? 1.f : -1.f) * (uni > 2 ? 1.f : -1.f);
            ul[u] = norm * std::sqrt (.5f * (1 - pan)) * 1.41421356f; ur[u] = norm * std::sqrt (.5f * (1 + pan)) * 1.41421356f;
        }
        fm.to (p[osc::FM] * p[osc::FM] * 12.f, inv);
        if (source == 5) sourceInc = opInc;
        // Phase modulation widens the spectrum to about base + modulator x (index + 1): deep modulation of very high notes is held below the point where it would fold back.
        float index = p[osc::PM] * p[osc::PM] * 2.f;
        if (sourceInc > 0) index = std::min (index, std::max (.02f, ((.62f - base) / sourceInc - 1.f) * (1.f / kTwoPi)));
        pm.to (index, inv);
        am.to (p[osc::AM], inv); rm.to (p[osc::RM], inv);
        shape.mode = (int) p[osc::Shape]; shape.amt = p[osc::ShapeAmt]; shape.fold = p[osc::Fold];
        const float lev = p[osc::Level] * p[osc::Level], ang = (p[osc::Pan] + 1) * .25f * kPi;
        gl.to (lev * std::cos (ang) * 1.41421356f, inv); gr.to (lev * std::sin (ang) * 1.41421356f, inv);
        pw.to (p[osc::PulseWidth], inv);

        // Highest harmonic that keeps aliases above the audible band at the oversampled rate: what counts is how fast the table is read at its fastest.
        float slope = 1.f + .35f * p[osc::FM] * p[osc::FM] * 12.f; if (source == 5 && p[osc::Ratio] > 1.f) slope += p[osc::Ratio] * std::min (1.f, 2.f * p[osc::FM]);
        slope += kTwoPi * index * (sourceInc > 0 ? sourceInc / base : 1.f) * .8f;
        switch (shape.mode) { case 1: slope *= .5f / (.5f - .47f * shape.amt); break; case 2: slope *= 1 + 7 * shape.amt; break; case 3: slope *= 1 + shape.amt; break; default: break; }
        if (shape.mode >= 5 || shape.fold > 0) slope *= 3.f; else if (shape.mode >= 2) slope *= 1.5f;                         // room for the partials the shaping adds
        const float top = base * std::exp2 (det) * slope, limit = fsOs > 80000.f ? 1.f - 20000.f / fsOs : .5f;
        int want = 0; while (want < kMipLevels - 1 && (float) Wavetable::harmonics (want) * top > limit) ++want;
        old = level; level = want; if (old < 0) old = level;                            // a change of level is cross-faded over this tick
        blend = old == level ? 1.f : 0.f; blendStep = inv;

        const Wavetable* a = nullptr, *b = nullptr; float mixT = 0, posT = 0;
        switch (wave) {
            case WSaw: case WPulse: a = &t.bank->saw; break;
            case WSquare: a = &t.bank->square; break;
            case WTriangle: a = &t.bank->triangle; break;
            case WTable: a = t.get ((int) p[osc::TableA]); b = t.get ((int) p[osc::TableB]); mixT = a == b ? 0.f : p[osc::TableMix]; posT = p[osc::Position]; break;
            default: break;
        }
        tabA = a; tabB = b;
        if (a) { nSize = a->size[level]; one = a->read (level, 0); if (blend < 1) { nOld = a->size[old]; oneOld = a->read (old, 0); } }
        tmix.to (mixT, inv); pos.to (posT, inv);
        if (fresh) { fresh = false; for (auto* r : { &fm, &pm, &am, &rm, &pw, &tmix, &pos }) r->snap (r->v + r->d * (float) n); }
    }

    // src: modulator sample, srcWrap: >= 0 when the modulator wrapped inside this sample (fraction of a sample elapsed since)
    void process (float src, float srcWrap, Rng& rng, float& outL, float& outR) {
        if (! on) { sig = 0; wrapped = -1; return; }
        const float f = fm.next(), pmv = pm.next() * src, a = am.next(), r = rm.next(), w = pw.next(), tm = tmix.next(), ps = pos.next();
        const float warp = 1.f + f * src;
        const float cl = gl.next(), cr = gr.next();
        frameSetup (ps, tm); if (blend < 1) blend = std::min (1.f, blend + blendStep);
        const float pmNow = pmv, pmWas = primed ? pmPrev : pmv; pmPrev = pmv;
        const float modGain = (1.f - a + a * (.5f + .5f * src)) * (1.f - r + r * src);
        float l = 0, rr = 0; wrapped = -1;
        if (sync && srcWrap >= 0) {
            float ol = 0, orr = 0, nl = 0, nr = 0;
            evaluate (pmNow, pmNow - pmWas, w, warp, rng, ol, orr, false);
            const float reset = syncPhase;
            for (int u = 0; u < uni; ++u) phase[u] = wrap01 (reset + inc[u] * warp * srcWrap);
            evaluate (pmNow, pmNow - pmWas, w, warp, rng, nl, nr, true);
            // two-point polyBLEP around the discontinuity
            const float d = srcWrap, jl = nl - ol, jr = nr - orr;
            dl += jl * .5f * d * d; dr += jr * .5f * d * d;
            l = nl - jl * .5f * (1 - d) * (1 - d); rr = nr - jr * .5f * (1 - d) * (1 - d);
        } else evaluate (pmNow, pmNow - pmWas, w, warp, rng, l, rr, true);
        if (sync) { std::swap (l, dl); std::swap (rr, dr); }             // one sample of delay leaves room for the correction
        l *= modGain; rr *= modGain;
        primed = true;
        sig = clampf (.5f * (l + rr), -1.6f, 1.6f);                       // bounded: mutual ring modulation must not run away
        outL += l * cl; outR += rr * cr;
    }

    // The oscillator's own modulator: a sine at `ratio` times its pitch, used as source and as sync master.
    float operatorTick (float& wrap) {
        const float s = sin01 (opPhase); wrap = -1;
        opPhase += opInc; if (opPhase >= 1) { opPhase -= 1; wrap = opPhase / opInc; }
        return s;
    }

    float sig = 0, wrapped = -1, syncPhase = 0;
    bool on = false;

private:
    void frameSetup (float ps, float tm) {
        if (wave != WTable) return;
        auto pick = [&] (const Wavetable* t, int lv, const float*& p0, const float*& p1, float& fr) {
            const float x = clampf (ps, 0, 1) * (float) (t->frames - 1); const int i = std::min ((int) x, std::max (0, t->frames - 2));
            fr = x - (float) i; p0 = t->read (lv, i); p1 = fr > 1e-3f ? t->read (lv, i + 1) : nullptr;
        };
        pick (tabA, level, a0, a1, fa); mixB = tm;
        if (tm > 1e-3f) pick (tabB, level, b0, b1, fb);
        if (blend < 1) { pick (tabA, old, a0o, a1o, fa); if (tm > 1e-3f) pick (tabB, old, b0o, b1o, fb); }
    }
    static float interp (const float* a, const float* b, float f, int n, float p) { const float x = Wavetable::sample (a, n, p); return b ? lerp (x, Wavetable::sample (b, n, p), f) : x; }
    float wavAt (float p, float w) const {
        switch (wave) {
            case WSine: return sin01 (p);
            case WPulse: { const float q = p + w >= 1 ? p + w - 1 : p + w;
                float x = Wavetable::sample (one, nSize, p) - Wavetable::sample (one, nSize, q);
                if (blend < 1) x = lerp (Wavetable::sample (oneOld, nOld, p) - Wavetable::sample (oneOld, nOld, q), x, blend);
                return .8f * x; }
            case WTable: {
                float x = interp (a0, a1, fa, nSize, p); if (mixB > 1e-3f) x = lerp (x, interp (b0, b1, fb, nSize, p), mixB);
                if (blend < 1) { float y = interp (a0o, a1o, fa, nOld, p); if (mixB > 1e-3f) y = lerp (y, interp (b0o, b1o, fb, nOld, p), mixB); x = lerp (y, x, blend); }
                return x;
            }
            default: { const float x = Wavetable::sample (one, nSize, p); return blend < 1 ? lerp (Wavetable::sample (oneOld, nOld, p), x, blend) : x; }
        }
    }
    /** Shaping creates partials far above the original ones. The curve is therefore averaged over the path travelled since the last sample
        (four points), which removes most of what would fold back; the plain oscillator needs none of this. */
    void evaluate (float pmv, float pmd, float w, float warp, Rng& rng, float& l, float& r, bool advance) {
        const int m = shape.mode; const bool amp = m >= 5 || shape.fold > 0, bent = m >= 1 && m <= 4;
        for (int u = 0; u < uni; ++u) {
            float x;
            if (wave == WNoise) {                                        // pitched noise: 16 random values per cycle, interpolated
                const float q = phase[u] * 16.f; const float fr = q - std::floor (q);
                x = foldWave (shape.fold, shapeAmp (m, shape.amt, lerp (nPrev[u], nHeld[u], clampf (fr / std::max (.02f, w * 2), 0, 1))));
            } else if (bent) {
                const float d = (inc[u] * warp + pmd) * .25f; float p = phase[u] + pmv; x = 0;
                for (int k = 0; k < 4; ++k, p -= d) { float q = p - std::floor (p); if (q >= 1) q = 0; const float v = wavAt (shapePhase (m, shape.amt, q), w); x += amp ? foldWave (shape.fold, v) : v; }
                x *= .25f;
            } else {
                float p = phase[u] + pmv; p -= std::floor (p); if (p >= 1) p = 0;
                x = wavAt (p, w);
                if (amp) {
                    const float from = primed ? past[u] : x, d = (x - from) * .25f; if (advance) past[u] = x;
                    float v = x, s = 0; for (int k = 0; k < 4; ++k, v -= d) s += foldWave (shape.fold, shapeAmp (m, shape.amt, v)); x = s * .25f;
                }
            }
            l += x * ul[u]; r += x * ur[u];
            if (advance) {
                const float before = phase[u]; float p = before + inc[u] * warp;
                if (wave == WNoise && (int) (p * 16) != (int) (before * 16)) { nPrev[u] = nHeld[u]; nHeld[u] = rng.bi() * 1.2f; }
                if (p >= 1) { p -= std::floor (p); if (u == 0) wrapped = clampf (p / std::max (inc[0] * warp, 1e-9f), 0, 1); }
                else if (p < 0) p -= std::floor (p);
                phase[u] = p >= 0 && p < 1 ? p : 0;
            }
        }
    }

    int wave = 0, source = 0, uni = 1, level = -1, old = 0, nSize = 0, nOld = 0;
public:
    int sourceIndex() const { return source; }
    float increment() const { return on && wave != WNoise ? inc[0] : 0.f; }
    void setSyncPhase (float p) { syncPhase = p; }
private:
    bool sync = false, fresh = true, primed = false;
    float phase[kMaxUnison] {}, inc[kMaxUnison] {}, ul[kMaxUnison] {}, ur[kMaxUnison] {}, nHeld[kMaxUnison] {}, nPrev[kMaxUnison] {}, past[kMaxUnison] {}, blend = 1, blendStep = 0, pmPrev = 0, dl = 0, dr = 0, opPhase = 0, opInc = 0;
    float driftPh = 0, driftVal = 0, driftTo = 0, mixB = 0, fa = 0, fb = 0;
    const Wavetable* tabA = nullptr, *tabB = nullptr;
    const float* one = nullptr, *a0 = nullptr, *a1 = nullptr, *b0 = nullptr, *b1 = nullptr, *oneOld = nullptr, *a0o = nullptr, *a1o = nullptr, *b0o = nullptr, *b1o = nullptr;
    Ramp fm, pm, am, rm, gl, gr, pw, tmix, pos;
    ShapeSettings shape;
};

class NoiseGen {
public:
    void prepare (const float* p, float fsOs, int n) {
        type = (int) p[noise::Type]; const float l = p[noise::Level]; gain.to (l * l * .9f, 1.f / (float) n); width = p[noise::Width];
        const float t = p[noise::Tone];
        for (int c = 0; c < 2; ++c) { lpf[c].hz (t < 0 ? 18000.f * std::exp2 (t * 7.f) : 20000.f, fsOs); hpf[c].hz (t > 0 ? 20.f * std::exp2 (t * 8.f) : 10.f, fsOs); }
        density = 14.f / fsOs; rain = 220.f / fsOs; digi = 5500.f / fsOs; active = l > 1e-4f || gain.v > 1e-5f;
    }
    void process (Rng& r, float& l, float& rr) {
        if (! active) { sig = 0; return; }
        const float a = raw (r, 0), b = raw (r, 1), g = gain.next();
        float x = a, y = lerp (a, b, width);
        x = hpf[0].hp (lpf[0].lp (x)); y = hpf[1].hp (lpf[1].lp (y));
        sig = x; l += x * g; rr += y * g;
    }
    float sig = 0;
private:
    float raw (Rng& r, int c) {
        const float w = r.bi();
        switch (type) {
            case 1: { auto& b = pk[c]; b[0] = .99765f * b[0] + w * .0990460f; b[1] = .963f * b[1] + w * .2965164f; b[2] = .57f * b[2] + w * 1.0526913f; return (b[0] + b[1] + b[2] + w * .1848f) * .22f; }
            case 2: { auto& b = pk[c]; b[0] = .9985f * b[0] + w * .045f; return b[0] * 1.8f; }
            case 3: { auto& b = pk[c]; b[0] *= .90f; if (r.uni() < density) b[0] = r.bi() * 2.2f; return b[0]; }
            case 4: { auto& b = pk[c]; b[1] *= .986f; if (r.uni() < rain) b[1] = .3f + r.uni() * .9f; b[0] += .35f * (w * b[1] - b[0]); return b[0] * 2.f; }
            case 5: { auto& b = pk[c]; b[1] += digi; if (b[1] >= 1) { b[1] -= 1; b[0] = w > 0 ? .7f : -.7f; } return b[0]; }
            default: return w * .7f;
        }
    }
    int type = 0; bool active = false; float width = .5f, density = 0, rain = 0, digi = 0, pk[2][3] {};
    Ramp gain; OnePole lpf[2], hpf[2];
};

} // namespace singular

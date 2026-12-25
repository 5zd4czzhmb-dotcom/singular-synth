// Stereo voice filter with thirteen responses. Coefficients are interpolated between control ticks for smooth sweeps.
#pragma once
#include "Dsp.h"
#include "singular/Params.h"

namespace singular {

class VoiceFilter {
public:
    void allocate (float* combMemory, int size) { comb[0] = combMemory; comb[1] = combMemory ? combMemory + size : nullptr; combMask = size - 1; }
    void reset() {
        for (auto& c : st) for (auto& s : c) s.reset();
        std::memset (lad, 0, sizeof lad); std::memset (was, 0, sizeof was); std::memset (fbHp, 0, sizeof fbHp); std::memset (combLp, 0, sizeof combLp); std::memset (combHp, 0, sizeof combHp);
        if (comb[0]) std::memset (comb[0], 0, sizeof (float) * 2 * (size_t) (combMask + 1));
        fresh = true;
    }

    void prepare (int type_, float hz, float res, float drive, float sat, float mix, float morph, float fs_, int n) {
        const float inv = 1.f / (float) n; fs = fs_;
        if (type_ != type) { const bool wasComb = type == FCombP || type == FCombN; type = type_; if (! wasComb && (type == FCombP || type == FCombN)) fresh = true; std::memset (lad, 0, sizeof lad); }
        hz = clampf (hz, 16.f, fs * .45f); res = clampf (res, 0, 1);
        const float acidShift = 1.f / lerp (1.f, 1.185f, res);
        g.to (svfG (type == FAcid ? hz * acidShift : hz, fs), inv);
        rs.to (res, inv);
        const float open = 1.f - .985f * res;                       // damping of the resonant section, per filter order
        dampK.to (type == FLP24 || type == FHP24 || type == FBP24 ? .765f * std::pow (open, 1.2f) + .012f
                  : type == FLP36 ? .518f * std::pow (open, 1.1f) + .012f : 2.f * std::pow (open, 1.3f) + .01f, inv);
        feed.to (std::pow (res, .35f) * .985f, inv);
        const float dg = 1.f + 14.f * drive * drive; dr.to (dg, inv); drN.to (1.f / std::pow (dg, .55f), inv); driven = drive > .002f || dr.v > 1.01f;
        const float sg = 1.f + 9.f * sat * sat; sa.to (sg, inv); saN.to (1.f / std::pow (sg, .6f), inv); saturated = sat > .002f || sa.v > 1.01f;
        wet.to (mix, inv);
        delay.to (clampf (fs / hz, 2.f, (float) (combMask > 0 ? combMask - 4 : 64)), inv);
        damp = 1.f - .97f * morph * morph;
        if (type == FFormant) {
            // vowels A E I O U: frequency, level of four resonances
            static const float F[5][4] = { { 730, 1090, 2440, 3400 }, { 530, 1840, 2480, 3500 }, { 270, 2290, 3010, 3700 }, { 500, 850, 2410, 3300 }, { 300, 640, 2240, 3200 } };
            static const float A[5][4] = { { 1.f, .65f, .28f, .12f }, { 1.f, .5f, .35f, .15f }, { 1.f, .4f, .3f, .18f }, { 1.f, .6f, .12f, .06f }, { 1.f, .45f, .08f, .04f } };
            const float v = clampf (morph, 0, 1) * 4; const int i = std::min ((int) v, 3); const float t = v - (float) i, shift = std::pow (hz / 1000.f, .6f), k = 1.f / (2.5f + 16.f * res);
            for (int b = 0; b < 4; ++b) {
                fc[b].set (svfG (std::exp (lerp (std::log (F[i][b]), std::log (F[i + 1][b]), t)) * shift, fs), k);
                fa[b] = lerp (A[i][b], A[i + 1][b], t) * k * (1.3f + 1.6f * res) * 2.f;
            }
        }
        if (fresh) { for (auto* r : { &g, &rs, &dampK, &feed, &dr, &drN, &sa, &saN, &wet, &delay }) r->snap (r->v + r->d * (float) n); fresh = false; }
    }

    void process (float* L, float* R, int n) {
        float* ch[2] { L, R };
        for (int i = 0; i < n; ++i) {
            const float gg = g.next(), r = rs.next(), dg = dr.next(), dn = drN.next(), sg = sa.next(), sn = saN.next(), w = wet.next(), d = delay.next(), q = dampK.next(), fb = feed.next();
            struct { Svf::Coef a, b, c; } k;
            float ladK = 0, G = 0, D = 0;
            switch (type) {
                case FLP12: case FHP12: case FBP12: case FNotch: k.a.set (gg, q); break;
                case FLP24: case FHP24: case FBP24: k.a.set (gg, 1.848f - .75f * r); k.b.set (gg, q); break;
                case FLP36: k.a.set (gg, 1.932f - .5f * r); k.b.set (gg, 1.414f - .5f * r); k.c.set (gg, q); break;
                case FLadder: G = gg / (1 + gg); ladK = 4.25f * r; break;
                case FAcid: { G = gg / (1 + gg); const float g2 = 2.f * gg; D = g2 / (1 + g2); ladK = 4.7f * r; break; }
                default: break;
            }
            for (int c = 0; c < 2; ++c) {
                const float dry = ch[c][i];
                float x = driven ? smoothTanh (dry * dg, was[0][c]) * dn : dry, y = 0, lp, bp;
                switch (type) {
                    case FLP12: st[c][0].run (k.a, x, lp, bp); tame (st[c][0]); y = lp; break;
                    case FHP12: st[c][0].run (k.a, x, lp, bp); tame (st[c][0]); y = x - k.a.k * bp - lp; break;
                    case FBP12: st[c][0].run (k.a, x, lp, bp); tame (st[c][0]); y = bp * (k.a.k * .5f + .5f); break;
                    case FNotch: st[c][0].run (k.a, x, lp, bp); y = x - k.a.k * bp; break;
                    case FLP24: st[c][0].run (k.a, x, lp, bp); st[c][1].run (k.b, lp, y, bp); tame (st[c][1]); break;
                    case FHP24: st[c][0].run (k.a, x, lp, bp); y = x - k.a.k * bp - lp; x = y; st[c][1].run (k.b, x, lp, bp); tame (st[c][1]); y = x - k.b.k * bp - lp; break;
                    case FBP24: st[c][0].run (k.a, x, lp, bp); x = bp * k.a.k; st[c][1].run (k.b, x, lp, bp); tame (st[c][1]); y = bp * (k.b.k * .4f + .6f); break;
                    case FLP36: st[c][0].run (k.a, x, lp, bp); x = lp; st[c][1].run (k.b, x, lp, bp); x = lp; st[c][2].run (k.c, x, y, bp); tame (st[c][2]); break;
                    case FLadder: {
                        float* s = lad[c]; const float b = 1 - G;
                        const float S = ((s[0] * b * G + s[1] * b) * G + s[2] * b) * G + s[3] * b;
                        float u = (x * (1 + .45f * ladK) - ladK * S) / (1 + ladK * G * G * G * G);
                        u = tanhf_ (u * .7f) * 1.42857f;
                        for (int p = 0; p < 4; ++p) { const float v = (u - s[p]) * G; u = v + s[p]; s[p] = u + v; }
                        y = u; break;
                    }
                    case FAcid: {
                        // Diode-style ladder: first pole an octave higher, high-passed feedback, output between 18 and 24 dB per octave.
                        float* s = lad[c]; const float b = 1 - G, b0 = 1 - D;
                        const float S = ((s[0] * b0 * G + s[1] * b) * G + s[2] * b) * G + s[3] * b;
                        const float hpS = S - fbHp[c]; fbHp[c] += (45.f * kTwoPi / fs) * hpS;
                        float u = (x * (1 + .42f * ladK * r) - ladK * hpS) / (1 + ladK * D * G * G * G);
                        u = tanhf_ (u * .9f) * 1.1111f;
                        float v = (u - s[0]) * D; u = v + s[0]; s[0] = u + v;
                        v = (u - s[1]) * G; u = v + s[1]; s[1] = u + v;
                        v = (u - s[2]) * G; u = v + s[2]; s[2] = u + v; const float y3 = u;
                        v = (u - s[3]) * G; u = v + s[3]; s[3] = u + v;
                        y = .55f * u + .5f * y3; break;
                    }
                    case FCombP: case FCombN: {
                        if (! comb[c]) { y = x; break; }
                        const int di = (int) d; const float f = d - (float) di;
                        const float del = lerp (comb[c][(cw - di) & combMask], comb[c][(cw - di - 1) & combMask], f);
                        combLp[c] += damp * (del - combLp[c]);
                        combHp[c] += (30.f * kTwoPi / fs) * (combLp[c] - combHp[c]);
                        const float loop = tanhf_ ((combLp[c] - combHp[c]) * .8f) * 1.25f;
                        comb[c][cw] = x + (type == FCombP ? fb : -fb) * loop;
                        y = comb[c][cw] * (1.f - .45f * fb); break;
                    }
                    case FFormant: { for (int b = 0; b < 4; ++b) { st[c][b].run (fc[b], x, lp, bp); y += bp * fa[b] * 3.2f; } y += x * .03f; break; }
                    default: y = x;
                }
                if (saturated) y = smoothTanh (y * sg, was[1][c]) * sn;
                ch[c][i] = dry + w * (y - dry);
            }
            cw = (cw + 1) & (combMask > 0 ? combMask : 0xffff);
        }
        // flush runaway states so that one bad sample can never poison a voice
        if (! std::isfinite (L[n - 1] + R[n - 1])) { reset(); std::fill (L, L + n, 0.f); std::fill (R, R + n, 0.f); }
    }

private:
    /** tanh averaged over the path since the last sample: its new partials fold back far less */
    static float smoothTanh (float x, float& last) { const float d = (x - last) * .25f; last = x; return .25f * (tanhf_ (x) + tanhf_ (x - d) + tanhf_ (x - 2 * d) + tanhf_ (x - 3 * d)); }
    static void tame (Svf& s) { if (std::fabs (s.s1) > 1.f) s.s1 = s.s1 > 0 ? 1.f + 1.6f * tanhf_ ((s.s1 - 1.f) * .625f) : -1.f + 1.6f * tanhf_ ((s.s1 + 1.f) * .625f); }
    int type = -1, cw = 0, combMask = 0;
    bool driven = false, saturated = false, fresh = true;
    float fs = 96000, damp = 1, lad[2][4] {}, was[2][2] {}, fbHp[2] {}, combLp[2] {}, combHp[2] {}, fa[4] {};
    float* comb[2] { nullptr, nullptr };
    Svf st[2][4]; Svf::Coef fc[4];
    Ramp g, rs, dampK, feed, dr, drN, sa, saN, wet, delay;
};

} // namespace singular

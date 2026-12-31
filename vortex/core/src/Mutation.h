#pragma once
// The glitch sequencer: writes the sound into a circular memory and, step by step, reads it back in another order, at another speed or in fragments.
// Runs after the voices, at the output rate. Nothing is allocated after prepare().
#include "Dsp.h"
#include "vortex/Pattern.h"
#include "Shred.h"
#include <atomic>

namespace vortex {
struct Pair { float l = 0, r = 0; };

/** Moves every frequency by the same number of hertz, up or down (single sideband, two all-pass chains 90 degrees apart). */
struct FreqShift {
    double x[2][2][4][2] {}, y[2][2][4][2] {}; double late[2] {}; double phase = 0;
    void reset() { *this = {}; }
    static double chain (double in, const double (&a)[4], double (&x)[4][2], double (&y)[4][2]) { for (int k = 0; k < 4; ++k) { const double out = a[k] * (in + y[k][1]) - x[k][1]; x[k][1] = x[k][0]; x[k][0] = in; y[k][1] = y[k][0]; y[k][0] = out; in = out; } return in; }
    Pair run (Pair in, double hz, double rate) {
        static constexpr double A[4] { .6923878 * .6923878, .9360654322959 * .9360654322959, .9882295226860 * .9882295226860, .9987488452737 * .9987488452737 }, B[4] { .4021921162426 * .4021921162426, .8561710882420 * .8561710882420, .9722909545651 * .9722909545651, .9952884791278 * .9952884791278 };
        phase += hz / rate; phase -= std::floor (phase); const double c = std::cos (2 * 3.14159265358979 * phase), s = std::sin (2 * 3.14159265358979 * phase); double out[2];
        for (int ch = 0; ch < 2; ++ch) { const double v = (ch ? in.r : in.l) + 1e-20, i = late[ch], q = chain (v, B, x[ch][1], y[ch][1]); late[ch] = chain (v, A, x[ch][0], y[ch][0]); out[ch] = i * c + q * s; }
        return { (float) out[0], (float) out[1] };
    }
};

/** Cuts the sound in three. The three parts together give the sound back, with every frequency at its level. */
struct Split {
    struct Coef { float lo, hi, k, aLo, aHi; static Coef make (float low, float high, float rate) { Coef c {}; c.k = 1.41421356f; c.lo = std::tan (kPi * std::min (low / rate, .45f)); c.hi = std::tan (kPi * std::min (std::max (high, low * 1.2f) / rate, .45f)); c.aLo = 1 / (1 + c.lo * (c.lo + c.k)); c.aHi = 1 / (1 + c.hi * (c.hi + c.k)); return c; } };
    Svf f[2][7]; Pair low, mid, high;
    void run (Pair x, const Coef& c) {
        for (int ch = 0; ch < 2; ++ch) {
            auto& q = f[ch]; const auto a = q[0].run ((ch ? x.r : x.l) + 1e-20f, c.lo, c.k, c.aLo); const float under = q[1].run (a.lp, c.lo, c.k, c.aLo).lp, over = q[2].run (a.hp, c.lo, c.k, c.aLo).hp;
            const auto b = q[3].run (over, c.hi, c.k, c.aHi); const float m = q[4].run (b.lp, c.hi, c.k, c.aHi).lp, h = q[5].run (b.hp, c.hi, c.k, c.aHi).hp, l = under - 2 * c.k * q[6].run (under, c.hi, c.k, c.aHi).bp; (ch ? low.r : low.l) = l; (ch ? mid.r : mid.l) = m; (ch ? high.r : high.l) = h;
        }
    }
};

struct Mutation {
    double rate = 48000, bpm = 150, beat = 0, origin = 0; bool playing = false;
    std::array<Step, kSteps> steps {};
    std::atomic<float> shownStep { -1 }, shownAction { 0 };

    void prepare (double sr) {
        rate = sr; size_t n = 4096; while ((double) n < 4.2 * sr && n < (1u << 20)) n *= 2; mask = (int64_t) n - 1; for (auto& h : hist) h.assign (n, 0.f);
        double at = 0; for (int k = 0; k < 4; ++k) { static constexpr double ms[4] { 2.13, 4.71, 8.93, 13.37 }; delay[(size_t) k] = std::max (1, (int) (ms[k] * .001 * sr)); at += delay[(size_t) k]; } (void) at; for (auto& w : wide) w.assign (8192, 0.f); while ((double) wide[0].size() < .015 * sr) for (auto& w : wide) w.assign (w.size() * 2, 0.f);
        reset();
    }
    void reset() { for (auto& h : hist) std::fill (h.begin(), h.end(), 0.f); for (auto& w : wide) std::fill (w.begin(), w.end(), 0.f); now = 0; live = {}; jumped = true; whole = {}; widePos = 0; cur = old = {}; fade = 1; wet = 0; cut = true; low[0] = low[1] = {}; shifter.reset(); shiftIn = 0; beat = origin = 0; asleep = true; shownStep = -1; shownAction = 0; quiet = 0; shred.reset(); shredding = false; }
    double position() const { return beat; }
    double tempo() const { return bpm; }
    void transport (double tempo, double ppq, bool rolling) {
        if (std::isfinite (tempo) && tempo > 1) bpm = std::clamp (tempo, 20., 999.);
        if (rolling && std::isfinite (ppq)) { const double off = ppq - beat; if (! playing || std::abs (off) > .02) { beat = ppq; jump(); } else if (std::abs (off) > 1e-4) beat = ppq; }     // a loop or a jump of the song: start the step again
        if (rolling && ! playing) origin = 0; playing = rolling;
    }
    /** A note after silence. */
    void firstNote (bool withNote) { if (withNote || ! playing) { origin = beat; jump(); } else if (origin != 0) { origin = 0; jump(); } }

    struct Settings { bool on; float mix, amount, chance, chaos; int length, rate; float swing, human, smooth, low, decay, rise, width, shift; float reso = .4f, sweep = 0; bool notes = false, again = false; float lo = 180, hi = 2500; Shred::Settings shred {}; };
    Shred shred;

    /** What the step about to be played asks of the voices. Called before them, for the n samples to come. */
    struct Live { bool on = false, fired = false; float fm = 0, pitch = 0; };
    Live begin (int n, const Settings& s) {
        if (s.shred.on != shredding) { shredding = s.shred.on; shred.reset(); jump(); }
        if (shredding) {
            live.fired = false; const double at = beat - origin + (n - .01) * bpm / 60 / rate; live.fm = passes ? Shred::fmAt (at, s.shred, origin) * std::min (s.amount, 1.f) : 0;
            if (live.on && ! jumped && at >= shred.now.from && at < shred.now.to) return live;                         // knobs turned in the middle of a piece wait for the next one
            const auto was = shred.now; shred.now = shred.find (at, s.shred, origin); if (! jumped && shred.now.from < was.to - 1e-6) shred.now.from = was.to;
            live.on = true; jumped = false; const auto& st = shred.now.step; passes = chance() < s.chance; live.pitch = passes ? st.pitch : 0; live.fired = ! passes || st.volume > 0 || st.band != AllBands; return live;
        }
        const int count = 16 << s.length; bool any = s.again; for (int i = 0; i < count && ! any; ++i) any = steps[(size_t) i].fm != 0 || (s.notes && steps[(size_t) i].pitch != 0);
        if (! s.on || ! any) { live = {}; return live; }
        live.fired = false; const double size = stepSize (s), at = beat - origin + (n - .01) * bpm / 60 / rate; const auto k = locate (at, size, s); if (live.on && ! jumped && k == ahead) return live;
        live.on = true; jumped = false; ahead = k; const auto& st = steps[(size_t) (((k % count) + count) % count)]; passes = chance() < (float) st.chance * .01f * s.chance;
        live.fm = passes ? (float) st.fm * .01f * std::min (s.amount, 1.f) : 0; live.pitch = passes && s.notes ? st.pitch : 0; live.fired = passes && s.again && st.volume > 0 && st.gate > 0; return live;
    }
    /** n samples in place. `w0` and `w1`: values at the start and at the end of the chunk are close enough to take the last one, the smoothing is upstream. */
    void run (float* L, float* R, int n, const Settings& s) {
        const double perSample = bpm / 60 / rate, size = stepSize (s); const int count = 16 << s.length;
        bool work = s.chaos > .001f, banded = false; for (int i = 0; i < count; ++i) { auto st = steps[(size_t) i]; if (s.notes) st.pitch = 0; work |= ! st.plain(); banded |= st.band != AllBands; }
        work |= shredding; banded |= shredding;
        const bool sequence = s.on && work, extra = s.on && (std::abs (s.shift) > .05f || s.width > .001f || shiftIn > 0); const float target = sequence ? s.mix : 0;
        if (! sequence && wet <= 0 && ! extra) { for (int i = 0; i < n; ++i) write (L[i], R[i]); beat += n * perSample; asleep = true; shownStep = s.on ? place (size, s, count) : -1.f; shownAction = 0; return; }
        if (asleep) { asleep = false; cut = true; cur = old = {}; fade = 1; low[0] = low[1] = {}; whole = {}; } if (size != lastSize || count != lastCount) { lastSize = size; lastCount = count; cut = true; }
        const float slew = 1 / (float) (.005 * rate); const bool split = s.low > 20.5f; const auto coef = Svf::Coef::make (std::clamp (s.low, 20.f, (float) rate * .2f), 0, (float) rate); const float kq = 1.41421356f, a1 = 1 / (1 + coef.g * (coef.g + kq)); bandCoef = Split::Coef::make (s.lo, s.hi, (float) rate);
        for (int i = 0; i < n; ++i) {
            const Pair in { L[i], R[i] }; Pair bass; if (split) { bass = { low[0].run (in.l, coef.g, kq, a1).lp, low[1].run (in.r, coef.g, kq, a1).lp }; } const Pair top { in.l - bass.l, in.r - bass.r }; write (top.l, top.r); if (banded) whole.run (top, bandCoef);
            const double at = beat - origin; if (cut || at >= nextAt) { if (shredding) nextPiece (at, s, perSample); else next (at, size, count, s, perSample); } beat += perSample;
            Pair y = shape (cur, s); if (fade < 1) { const Pair o = shape (old, s); y = { o.l + fade * (y.l - o.l), o.r + fade * (y.r - o.r) }; fade = std::min (1.f, fade + fadeStep); }
            if (shredding) shred.filter (y.l, y.r, at, s.shred, origin, s.reso, rate);
            wet += std::clamp (target - wet, -slew, slew); y = { top.l + wet * (y.l - top.l), top.r + wet * (y.r - top.r) };
            if (extra) {
                const float want = std::abs (s.shift) > .05f ? 1.f : 0.f; shiftIn += std::clamp (want - shiftIn, -slew, slew); if (shiftIn > 0) { const Pair z = shifter.run (y, s.shift, rate); const float g = shiftIn * s.mix; y = { y.l + g * (z.l - y.l), y.r + g * (z.r - y.r) }; }
                y = widen (y, s.width);
            }
            L[i] = y.l + bass.l; R[i] = y.r + bass.r; if (std::abs (L[i]) < 1e-15f) L[i] = 0; if (std::abs (R[i]) < 1e-15f) R[i] = 0;
        }
        shownStep = (float) index + (float) std::min (.999, (double) cur.t / cur.length); shownAction = sequence ? (float) cur.action : 0.f; if (shredding) shred.show (std::max (0., beat - origin - .5 * perSample), s.shred, origin);
    }

private:
    std::vector<float> hist[2]; int64_t mask = 0, now = 0; bool cut = true, asleep = true; double nextAt = 0, lastSize = 0; int lastCount = 0, index = 0; int64_t stepNo = 0;
    float fade = 1, fadeStep = 1, wet = 0, shiftIn = 0, quiet = 0; Svf low[2]; FreqShift shifter; std::array<int, 4> delay {}; std::vector<float> wide[4]; size_t widePos = 0; uint32_t seed = 0x9e3779b9;
    struct Grain { double at = 0; float speed = 1, l = 0, r = 0; int age = 0, size = 0; };
    struct Head { int action = Thru; int64_t start = 0, t = 0; double length = 1e9, piece = 1; int repeats = 1, back = 1; float amount = 0, ratio = 1, gain = 1, left = 1, right = 1, gate = 1, open = 1; double phase = 0; float tone = 0, g = 0, dg = 0; int mask = 7, tick = 0; Svf filter[2][2]; Split split; std::array<Grain, 4> grains {}; FreqShift shift; } cur, old;

    float chance() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float) (seed >> 8) * (1.f / 16777216.f); }
    static float hash (int64_t k, int salt) { auto x = (uint64_t) k * 0x9E3779B97F4A7C15ull + (uint64_t) salt * 0xD1B54A32D192ED03ull; x ^= x >> 31; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 29; return (float) (x >> 40) * (1.f / 16777216.f); }
    void write (float l, float r) { ++now; hist[0][(size_t) (now & mask)] = l; hist[1][(size_t) (now & mask)] = r; }
    /** the memory at a place between two samples */
    Pair take (double at) const {
        at = std::clamp (at, (double) (now - mask + 4), (double) now); const auto i = (int64_t) std::floor (at); const auto f = (float) (at - (double) i); if (f == 0) return { hist[0][(size_t) (i & mask)], hist[1][(size_t) (i & mask)] }; float o[2];
        for (int c = 0; c < 2; ++c) { const auto& h = hist[c]; const float a = h[(size_t) ((i - 1) & mask)], b = h[(size_t) (i & mask)], d = h[(size_t) (std::min (i + 1, now) & mask)], e = h[(size_t) (std::min (i + 2, now) & mask)], c1 = .5f * (d - a), c2 = a - 2.5f * b + 2 * d - .5f * e, c3 = .5f * (e - a) + 1.5f * (b - d); o[c] = ((c3 * f + c2) * f + c1) * f + b; }
        return { o[0], o[1] };
    }
    static double stepSize (const Settings& s) { static constexpr double beats[] { 1, .5, 1. / 3, .25, 1. / 6, .125 }; return beats[(size_t) std::clamp (s.rate, 0, 5)]; }
    void jump() { cut = jumped = true; }
    Live live; bool jumped = true, passes = true, shredding = false; int64_t ahead = 0; Split whole; Split::Coef bandCoef {};
    static double border (int64_t k, double size, const Settings& s) { return size * ((double) k + ((k & 1) ? .5 * s.swing : 0) + (s.human > .001f ? .22 * s.human * hash (k, 1) : 0)); }
    static int64_t locate (double at, double size, const Settings& s) { auto k = (int64_t) std::floor (at / size); if (at < border (k, size, s) - 1e-9) --k; else if (at >= border (k + 1, size, s) - 1e-9) ++k; return k; }
    float place (double size, const Settings& s, int count) const { const double at = beat - origin; const auto k = locate (at, size, s); const double a = border (k, size, s), b = border (k + 1, size, s); return (float) (((k % count) + count) % count) + (float) std::clamp ((at - a) / (b - a), 0., .999); }

    void next (double at, double size, int count, const Settings& s, double perSample) {
        const auto k = locate (at, size, s); nextAt = border (k + 1, size, s); if (! cut && k == stepNo) return;            // the song went back by a hair
        const double from = border (k, size, s); stepNo = k; index = (int) (((k % count) + count) % count); auto st = steps[(size_t) index];
        if (live.on && k == ahead ? ! passes : chance() >= (float) st.chance * .01f * s.chance) st = {};                                                     // this time the step lets the sound through
        strike (st, k, at, from, s, perSample);
    }
    void nextPiece (double at, const Settings& s, double perSample) {
        const auto& p = shred.now; nextAt = p.to; if (! cut && p.id == stepNo && at < p.from + 1e-9) return; stepNo = p.id; index = p.index; strike (passes ? p.step : Step {}, p.id, at, p.from, s, perSample);
    }
    /** Starts playing a step that lasts from `from` to nextAt. */
    void strike (Step st, int64_t k, double at, double from, const Settings& s, double perSample) {
        const float amount = s.amount; if (s.notes) st.pitch = 0;                                                         // the voices play it
        if (s.chaos > .001f && chance() < s.chaos * s.chaos * .3f + s.chaos * .5f) { st.action = (std::int8_t) (1 + (int) (chance() * ((float) kActions - 1.001f))); st.amount = (std::int8_t) (20 + 75 * chance()); static constexpr int leaps[] { 0, 0, 0, 0, 12, -12, 7, -5 }; if (st.pitch == 0) st.pitch = (std::int8_t) leaps[(int) (chance() * 7.99f)]; if (chance() < .15f * s.chaos) st.gate = 45; }
        old = cur; Head h; h.action = st.action; h.length = std::max (32., (nextAt - from) / perSample); h.t = std::clamp ((int64_t) ((at - from) / perSample), (int64_t) 0, (int64_t) h.length); h.start = now - h.t; h.amount = std::clamp ((float) st.amount * .01f * amount, 0.f, 1.f); h.ratio = std::exp2 ((float) st.pitch / 12.f);
        if (h.amount <= 0) h.action = Thru; h.gain = (float) st.volume * .01f; h.gain *= h.gain; if (s.human > .001f) h.gain *= 1 - .45f * s.human * hash (k, 2); const float pan = (float) st.pan * .01f; h.left = std::min (1.f, 1 - pan); h.right = std::min (1.f, 1 + pan); h.gate = (float) st.gate * .01f; h.open = h.gate > 0 ? 1.f : 0.f; h.tone = (float) st.tone * .01f; static constexpr int masks[kBands] { 7, 1, 2, 4, 3, 6, 5 }; h.mask = masks[(size_t) st.band];
        static constexpr int repeats[] { 2, 3, 4, 6, 8, 12, 16, 24, 32 };
        switch (h.action) {
            case Stutter: h.repeats = repeats[(int) (h.amount * 8.99f)]; h.piece = h.length / h.repeats; if (h.piece < 48) { h.repeats = std::max (2, (int) (h.length / 48)); h.piece = h.length / h.repeats; } break;
            case Roll: h.repeats = 2 + (int) (h.amount * 4.99f); break;                                                   // each repeat is half the one before
            case MicroLoop: h.piece = std::max (24., rate * .045 * std::pow (.035, h.amount)); break;
            case Shuffle: h.back = 1 + (int) (chance() * (1 + h.amount * 6.99f)); while (h.back > 1 && (h.back + 1) * h.length > (double) mask - 64) --h.back; break;
            case Grains: for (int g = 0; g < 4; ++g) { spawn (h, h.grains[(size_t) g], s); h.grains[(size_t) g].age = h.grains[(size_t) g].size * g / 4; } break;
            case Shift: h.shift = cur.action == Shift ? cur.shift : FreqShift {}; break;
            default: break;
        }
        cur = h; fade = 0; fadeStep = 1 / (float) std::max (1., std::min (s.smooth * rate, h.length * .5)); cut = false;
    }
    void spawn (Head& h, Grain& g, const Settings&) {
        g.age = 0; g.size = (int) (rate * (.028 + .05 * chance())); static constexpr float leaps[] { 0, 0, 12, -12, 7, 19 }; const float st = chance() < h.amount * .8f ? leaps[(int) (chance() * 5.99f)] : 0; g.speed = h.ratio * std::exp2 (st / 12);
        g.at = (double) now - 4 - g.size * std::max (0.f, g.speed - 1) - chance() * h.length * (.1 + 1.9 * h.amount); const float p = (chance() * 2 - 1) * h.amount * .8f; g.l = std::min (1.f, 1 - p); g.r = std::min (1.f, 1 + p);
    }
    static float edge (double at, double size, double width) { width = std::min (width, size * .25); return width < 1 ? 1.f : (float) std::clamp (std::min (at, size - at) / width, 0., 1.); }

    /** the step, through its filter, on the frequencies it touches */
    Pair shape (Head& h, const Settings& s) {
        Pair y = read (h, s);
        if (h.tone != 0) {
            if (h.tick++ % 16 == 0) {                                                                     // the filter moves along the step: positive sweep, from open to its place; negative, back to open
                const float u = 1 - (float) std::min (1., (double) (h.t + (h.tick > 1 ? 16 : 0)) / h.length), move = s.sweep >= 0 ? 1 - s.sweep * u * u : 1 + s.sweep * (1 - u * u), depth = std::abs (h.tone) * move, hz = h.tone < 0 ? 18000 * std::pow (70.f / 18000, depth) : 20 * std::pow (7000.f / 20, depth);
                const float to = std::tan (kPi * std::min (hz / (float) rate, .45f)); if (h.tick == 1) h.g = to; h.dg = (to - h.g) / 16;
            }
            h.g += h.dg; const float k = 1.6f - 1.45f * s.reso, a = 1 / (1 + h.g * (h.g + k)), b = 1 / (1 + h.g * (h.g + 1.6f)), trim = 1 - .4f * s.reso;
            for (int c = 0; c < 2; ++c) { auto& x = c ? y.r : y.l; const auto o = h.filter[c][0].run (x + 1e-20f, h.g, k, a); x = trim * (h.tone < 0 ? h.filter[c][1].run (o.lp, h.g, 1.6f, b).lp : h.filter[c][1].run (o.hp, h.g, 1.6f, b).hp); }
        }
        if (h.mask != 7) { h.split.run (y, bandCoef); const auto& a = h.split; const Pair l = h.mask & 1 ? a.low : whole.low, m = h.mask & 2 ? a.mid : whole.mid, t = h.mask & 4 ? a.high : whole.high; y = { l.l + m.l + t.l, l.r + m.r + t.r }; }
        return y;
    }
    Pair read (Head& h, const Settings& s) {
        const double t = (double) h.t++, L = h.length, r = h.ratio, S = (double) h.start, soft = s.smooth * rate; Pair y; float g = 1;
        const auto fadeOf = [&] { return s.decay > .001f ? std::exp (-3.5f * s.decay * (float) (t / L)) : 1.f; }; const auto rise = [&] (int j) { return std::abs (s.rise) > .01f ? r * std::exp2 (std::clamp (s.rise * (float) j, -36.f, 36.f) / 12) : r; };
        switch (h.action) {
            case Stutter: { const int j = (int) (t / h.piece); const double in = t - j * h.piece, q = rise (j);
                if (j == 0 && r == 1) { y = take ((double) now); g = h.piece - in < soft ? edge (h.piece, h.piece * 2, 1) * (float) std::min (1., (h.piece - in) / std::max (1., std::min (soft, h.piece * .25))) : 1; }
                else { const double x = std::fmod (in * q, h.piece); y = take ((j == 0 ? S - h.piece : S) + x); g = edge (x, h.piece, soft) * edge (in, h.piece, soft); } g *= fadeOf(); break; }
            case Roll: { double from = 0, piece = L * .5; int j = 0; while (j < h.repeats && t >= from + piece) { from += piece; if (++j < h.repeats) piece *= .5; } if (j >= h.repeats) { const double last = L * std::pow (.5, h.repeats); from += last * std::floor ((t - from) / last); piece = last; } piece = std::max (piece, 48.); const double in = std::fmod (t - from, piece), q = rise (j) * (j ? 1.f : 1.f);
                if (j == 0 && r == 1) { y = take ((double) now); g = piece - in < soft ? (float) std::min (1., (piece - in) / std::max (1., std::min (soft, piece * .25))) : 1; } else { const double x = std::fmod (in * q, piece); y = take ((j == 0 ? S - piece : S) + x); g = edge (x, piece, soft) * edge (in, piece, soft); } g *= fadeOf(); break; }
            case Reverse: { const double span = L * (.25 + .75 * h.amount) , x = std::fmod (t * r, span); y = take (S - x); g = span < L || r > 1 ? edge (x, span, soft) : 1; break; }
            case TapeStop: { const double T = L / std::max (.05f, h.amount), u = std::min (t, T), x = u - u * u / (2 * T); y = take (S - std::max (0., r - 1) * L + r * x); const float left = (float) (1 - u / T); g = std::min (1.f, left * 8); break; }
            case Scratch: { const int turns = 1 + (int) (h.amount * 3.4f); const double d = h.amount * .45 * L * .5 * (1 - std::cos (2 * 3.14159265358979 * turns * t / L)); y = r == 1 ? take ((double) now - d) : glide (h, r, d); break; }
            case MicroLoop: { const double q = r, x = std::fmod (t * q, h.piece); y = take (S - h.piece + x); g = edge (x, h.piece, std::min (soft, h.piece * .12)) * fadeOf(); break; }
            case Grains: for (auto& k : h.grains) { if (k.age >= k.size) spawn (h, k, s); const float w = .5f - .5f * std::cos (2 * kPi * (float) k.age / (float) k.size); const Pair z = take (k.at); y.l += .7f * w * k.l * z.l; y.r += .7f * w * k.r * z.r; k.at += k.speed; ++k.age; } break;
            case Shuffle: { const double x = std::fmod (t * r, L); y = take (S - h.back * L + x); g = r > 1 ? edge (x, L, soft) : 1; break; }
            case Shift: y = h.shift.run (r == 1 ? take ((double) now) : r > 1 || r < 1 ? take ((double) now) : Pair {}, (r < 1 ? -1 : 1) * 8. * std::pow (250., h.amount), rate); break;
            default: y = r == 1 ? take ((double) now) : glide (h, r, 0);
        }
        const float want = h.gate >= 1 || t < h.gate * L ? 1.f : 0.f, step = 1 / (float) std::max (1., soft); h.open += std::clamp (want - h.open, -step, step); g *= h.gain * h.open; return { y.l * g * h.left, y.r * g * h.right };
    }
    /** another pitch at the same speed: two heads that take turns */
    Pair glide (Head& h, double r, double behind) {
        const double span = rate * .055; h.phase += (1 - r) / span; h.phase -= std::floor (h.phase); Pair y; for (int k = 0; k < 2; ++k) { double p = h.phase + .5 * k; p -= std::floor (p); const auto w = (float) std::sin (3.14159265358979 * p); const Pair z = take ((double) now - 2 - behind - p * span); y.l += w * w * z.l; y.r += w * w * z.r; } return y;
    }
    /** adds a difference between left and right that cancels out in mono */
    Pair widen (Pair in, float width) {
        const size_t m = wide[0].size() - 1; float x = .5f * (in.l + in.r); for (size_t k = 0; k < 4; ++k) { auto& w = wide[k]; const float d = w[(widePos - (size_t) delay[k]) & m], v = x - .6f * d; w[widePos & m] = v; x = d + .6f * v; } ++widePos;
        const float side = .75f * width * x; return { in.l + side, in.r - side };
    }
};
}

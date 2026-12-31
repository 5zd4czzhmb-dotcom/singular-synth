#pragma once
// Shred: one held note, cut at random into pieces of different lengths, while its frequencies move on patterns of their own.
// Everything in a passage (1 to 4 bars) follows from its number: the same number gives the same passage again, so a passage that pleases can be kept, saved and automated.
#include "Dsp.h"
#include "Modulation.h"
#include "vortex/Pattern.h"
#include <atomic>

namespace vortex {
struct Shred {
    static constexpr int kMost = kShredSlices, kNumbers = 1000;
    struct Lane { float amount = 1; int steps = 8, shape = 0, take = 0; bool operator== (const Lane&) const = default; };      // steps: length of the pattern in sixteenths; take: which version of it
    struct Settings {
        bool on = false, keep = false; float cut = .5f, move = .6f; int number = 0, bars = 1, take = 0; float notes = .3f, swing = 0, human = 0; Lane tone, fm, bands;
        bool operator== (const Settings&) const = default;
    };
    struct Slice { double from = 0, to = 1e9; Step step; int index = 0; int64_t id = 0; };      // in quarter notes from the start of the note

    enum Shape { Mixed, Hold, Glide, Fall, Rise, Bounce };
    static uint32_t dice (uint32_t key, uint32_t salt, int i) { return scatter (key * 2654435761u + scatter (salt * 7919u + (uint32_t) i * 104729u + 1u)); }
    static float unit (uint32_t key, uint32_t salt, int i) { return (float) (dice (key, salt, i) >> 8) * (1.f / 16777216.f); }

    /** The number of passage p of a note that starts at `origin` in the song: the same place gives the same cuts, so an export sounds like what was heard. */
    static int numberOf (const Settings& s, double origin, int64_t p) { return s.keep ? s.number : (int) (scatter (scatter ((uint32_t) (int64_t) std::llround (origin * 24) + 17u) + (uint32_t) p * 7321u) % (uint32_t) kNumbers); }

    /** A pattern of targets, from -1 to 1, and the way from one to the next. `at`: sixteenths since the start of the passage. */
    static float curve (const Lane& l, uint32_t key, double at, float down) {
        const int n = std::max (l.steps, 1); const uint32_t k = key + (uint32_t) l.take * 977u; const double turn = std::floor (at / n), x = at - turn * n; const int j = std::min ((int) x, n - 1);
        const auto starts = [&] (int i) { return i == 0 || unit (k, 1, i) > .38f; }; const auto target = [&] (int i) { const float size = .3f + .7f * unit (k, 2, i); return unit (k, 3, i) < down ? -size : size; };
        int a = j, b = j + 1; while (! starts (a)) --a; while (b < n && ! starts (b)) ++b; const float u = (float) std::clamp ((x - a) / (b - a), 0., 1.), v = target (a);
        int shape = l.shape; if (shape == Mixed) { const float r = unit (k, 4, a); shape = r < .3f ? Glide : r < .55f ? Fall : r < .75f ? Rise : r < .9f ? Bounce : Hold; }
        switch (shape) { case Glide: return v + (target (b % n) - v) * u * u * (3 - 2 * u); case Fall: return v * (1 - u) * (1 - u); case Rise: return v * u * u; case Bounce: return v * std::sin (kPi * u); default: return v; }
    }

    struct Passage { bool made = false; Settings by; int number = -1, count = 0; std::array<int, kMost + 1> tick {}; std::array<Step, kMost> step {}; };
    std::array<Passage, 2> made;
    void reset() { for (auto& p : made) p.made = false; now = {}; wide = {}; fresh = true; shownPlace = -1; shownCount = 0; lastShown = -1; shownNumber = 0; shownTone = shownFm = 0; }

    static void make (Passage& p, const Settings& s, int number) {
        if (p.made && p.number == number && p.by == s) return;
        p.made = true; p.number = number; p.by = s; p.count = 0; const uint32_t key = (uint32_t) number * 31u + 7u, cuts = key + (uint32_t) s.take * 613u; const int beats = 4 * s.bars;
        // how a beat is cut, from whole to eight pieces: 24 ticks to a quarter note
        static constexpr int ways[16][9] { { 24 }, { 12, 12 }, { 18, 6 }, { 6, 18 }, { 6, 6, 12 }, { 12, 6, 6 }, { 6, 12, 6 }, { 8, 8, 8 }, { 6, 6, 6, 6 }, { 12, 3, 3, 6 }, { 6, 3, 3, 6, 6 }, { 3, 3, 6, 6, 6 }, { 6, 6, 3, 3, 3, 3 }, { 4, 4, 4, 4, 4, 4 }, { 3, 3, 3, 3, 6, 3, 3 }, { 3, 3, 3, 3, 3, 3, 3, 3 } };
        static constexpr int all[] { Stutter, Stutter, Roll, Reverse, MicroLoop, Grains, Shuffle, Shift, TapeStop, Scratch }; int family[3]; for (int i = 0; i < 3; ++i) family[i] = all[dice (cuts, 20, i) % 10];
        std::array<int, 16> from {}; for (int b = 0; b < beats; ++b) { const float r = unit (cuts, 21, b); from[(size_t) b] = b >= 4 && r < .5f ? from[(size_t) b - 4] : b >= 2 && b % 4 >= 2 && r < .75f ? from[(size_t) b - 2] : b; }      // a cell that comes back, with changes
        bool gap = false;
        for (int b = 0, at = 0; b < beats; ++b) {
            const int src = from[(size_t) b]; const bool last = b == beats - 1; const int way = std::clamp ((int) std::lround (-2 + 18 * s.cut + 8 * (unit (cuts, 22, src) - .5f) + (last ? 3 * s.cut : 0)), 0, 15);
            if (way == 0 && b % 4 && ! last && p.count > 0 && p.step[(size_t) p.count - 1].plain() && at - p.tick[(size_t) p.count - 1] < 48 && p.tick[(size_t) p.count - 1] % 24 == 0 && unit (cuts, 23, b) < .6f * (1 - s.cut)) { at += 24; continue; }      // calm: two beats in one piece
            for (int q = 0; q < 9 && ways[way][q] > 0; ++q) {
                const int length = ways[way][q], i = src * 16 + q; const bool strong = q == 0; const auto r = [&] (uint32_t salt) { return unit (cuts, salt, i); }; Step st;
                const bool act = p.count > 0 && r (30) < (.1f + .5f * s.cut) * (strong ? .4f : 1.f), fill = last && ways[way][q + 1] == 0 && r (31) < .35f + .5f * s.cut;
                if (act || fill) {
                    int a = fill ? (r (32) < .5f ? Roll : Stutter) : family[(int) (r (32) * 2.99f)]; if (length < 12 && (a == TapeStop || a == Scratch || a == Roll)) a = Stutter; st.action = (std::int8_t) a;
                    const float top = a == Shift ? 45.f : a == Stutter && length <= 6 ? 35.f : 90.f; st.amount = (std::int8_t) (12 + (top - 12) * r (33));
                } else if (! strong && ! gap && r (34) < .06f + .2f * s.cut) st.volume = 0;
                if (st.volume && ! fill && length >= 6 && r (35) < .2f + .4f * s.cut) st.gate = (std::int8_t) (35 + 40 * r (36));
                if (p.count > 0 && st.volume && r (37) < .55f * s.notes * (strong ? .5f : 1.f)) { static constexpr int near[] { 12, 12, 12, -12, 7, 12, 3, 10 }; st.pitch = (std::int8_t) near[(int) (r (38) * (s.notes > .5f ? 7.99f : 4.99f))]; }
                if (r (39) < .15f) st.pan = (std::int8_t) (r (40) < .5f ? -45 : 45);
                // the bands: a piece that touches only some frequencies, or takes them away; the others go on
                if (const uint32_t k = key + 5000u + (uint32_t) s.bands.take * 977u; p.count > 0 && unit (k, 50, (at / 6) % std::max (s.bands.steps, 1)) < .6f * s.bands.amount * s.move) {
                    static constexpr int some[] { MidBand, HighBand, MidHigh, HighBand, LowBand, LowMid }; st.band = (std::int8_t) some[dice (k, 51, (at / 6) % std::max (s.bands.steps, 1)) % 6]; if (st.action == Thru && st.gate == 100) st.volume = 0;
                }
                gap = st.volume == 0 && st.band == AllBands; p.tick[(size_t) p.count] = at; p.step[(size_t) p.count++] = st; at += length;
            }
        }
        p.tick[(size_t) p.count] = beats * 24;
    }

    /** Where a cut falls, in quarter notes: swing delays every other sixteenth, humanize delays the weak ones a little more. */
    static double place (const Passage& p, int i, const Settings& s) {
        const int t = p.tick[(size_t) i]; if (i >= p.count || t % 24 == 0) return t / 24.; const int half = t % 12; const double pushed = half <= 6 ? half * (1 + .5 * s.swing) : 12 - (12 - half) * (1 - .5 * s.swing);
        return (t - half + pushed + (s.human > .001f ? 1.2 * s.human * unit ((uint32_t) p.number, 60, t) : 0)) / 24.;
    }
    /** The piece that holds `at`, in quarter notes since the start of the note. */
    Slice find (double at, const Settings& s, double origin) {
        const double length = 4. * s.bars; const auto p = (int64_t) std::floor (at / length); auto& q = made[(size_t) (p & 1)]; make (q, s, numberOf (s, origin, p)); const double in = at - (double) p * length; int i = 0; while (i + 1 < q.count && place (q, i + 1, s) <= in + 1e-9) ++i;
        return { (double) p * length + place (q, i, s), (double) p * length + place (q, i + 1, s), q.step[(size_t) i], i, p * 1024 + i };
    }
    /** What the filter and the FM do there: tone under zero closes a low-pass, over zero raises a high-pass. */
    static float toneAt (double at, const Settings& s, double origin) { const double length = 4. * s.bars, p = std::floor (at / length); return s.tone.amount * s.move * curve (s.tone, (uint32_t) numberOf (s, origin, (int64_t) p) * 31u + 1000u, (at - p * length) * 4, .7f); }
    static float fmAt (double at, const Settings& s, double origin) { const double length = 4. * s.bars, p = std::floor (at / length); const float v = curve (s.fm, (uint32_t) numberOf (s, origin, (int64_t) p) * 31u + 3000u, (at - p * length) * 4, .35f); return s.fm.amount * s.move * (v < 0 ? .5f * v : v); }

    // ------------------------------------------------------------ the filter that follows the tone, all along the note
    struct Two { Svf f[2][4]; float low = 0, high = 0, dLow = 0, dHigh = 0, mixLow = 0, mixHigh = 0, value = 0; int tick = 0; } wide; bool fresh = true; Slice now;
    void filter (float& l, float& r, double at, const Settings& s, double origin, float reso, double rate) {
        auto& w = wide; if (w.tick++ % 16 == 0) {
            const float want = toneAt (at, s, origin); w.value = fresh ? want : w.value + (1 - std::exp (-16.f / (float) (.002 * rate))) * (want - w.value); const float down = .72f * std::max (0.f, -w.value), up = .6f * std::max (0.f, w.value);
            const auto to = [&] (float hz) { return std::tan (kPi * std::min (hz / (float) rate, .45f)); }; const float a = to (18000 * std::pow (70.f / 18000, down)), b = to (20 * std::pow (350.f, up)); if (fresh) { w.low = a; w.high = b; } w.dLow = (a - w.low) / 16; w.dHigh = (b - w.high) / 16; w.mixLow = std::min (1.f, down * 12); w.mixHigh = std::min (1.f, up * 12); fresh = false;
        }
        w.low += w.dLow; w.high += w.dHigh; const float k = 1.6f - 1.35f * reso, trim = 1 - .35f * reso, a0 = 1 / (1 + w.low * (w.low + k)), a1 = 1 / (1 + w.low * (w.low + 1.6f)), b0 = 1 / (1 + w.high * (w.high + k)), b1 = 1 / (1 + w.high * (w.high + 1.6f));
        for (int c = 0; c < 2; ++c) { auto& x = c ? r : l; auto& f = w.f[c]; const float in = x + 1e-20f, lp = trim * f[1].run (f[0].run (in, w.low, k, a0).lp, w.low, 1.6f, a1).lp, y = in + w.mixLow * (lp - in), hp = trim * f[3].run (f[2].run (y, w.high, k, b0).hp, w.high, 1.6f, b1).hp; x = y + w.mixHigh * (hp - y); }
    }

    // ------------------------------------------------------------ for the display
    std::atomic<float> shownPlace { -1 }, shownNumber { 0 }, shownTone { 0 }, shownFm { 0 }, shownCount { 0 }; std::array<std::atomic<float>, kMost> shown {}; int lastShown = -1; Settings lastBy;
    void show (double at, const Settings& s, double origin) {
        const double length = 4. * s.bars; const auto p = (int64_t) std::floor (at / length); const auto& q = made[(size_t) (p & 1)]; if (! q.made) return; shownPlace = (float) (at / length - (double) p); shownTone = wide.value; shownFm = fmAt (at, s, origin);
        if (q.number == lastShown && q.by == lastBy) return;
        lastShown = q.number; lastBy = q.by; shownNumber = (float) q.number; for (int i = 0; i < q.count; ++i) { const auto& e = q.step[(size_t) i]; shown[(size_t) i] = (float) (q.tick[(size_t) i] + 512 * (e.action + 16 * (e.band + 8 * ((e.volume ? e.gate : 0) + 128 * (e.pitch != 0))))); } shownCount = (float) q.count;
    }
};
}

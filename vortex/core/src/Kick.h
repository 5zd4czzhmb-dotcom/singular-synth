#pragma once
// The kick that lives with the bass. It lands on the note of the bass, ends when its length says, and always completes whole turns:
// it starts and ends at zero, rising, exactly where a bass that starts at phase zero takes over.
#include "Dsp.h"

namespace vortex {
struct Kick {
    struct Settings { int note = 0, length = 1; float drop = 42, time = .014f, click = .35f, drive = .25f, level = .85f, duck = 1; };      // note: 0 follows the bass, 1 to 12 from E to D#
    static constexpr double beats[5] { .125, .25, .375, .5, .75 };

    void prepare (double sr) { rate = sr; rise = 1 - (float) std::exp (-1 / (.0008 * sr)); reset(); }
    void reset() { at = total = wait = 0; pending = false; hold = 0; for (auto& c : low) for (auto& f : c) f = {}; }
    bool sounding() const { return pending || at < total || hold > 1e-4f; }
    /** The key it lands on: the bass moved by octaves between E1 and D#2. */
    static int landing (int setting, int bass) { if (setting > 0) return 27 + setting; int k = bass < 0 ? 29 : bass; while (k > 39) k -= 12; while (k < 28) k += 12; return k; }
    /** Asks for a kick `after` samples from now. */
    void strike (int after, int key, double bpm, const Settings& s) { wait = after; pending = true; nextKey = key; nextTempo = bpm; next = s; }
    double turnsInAll() const { const double T = total / rate; return base * T + reach * tau * (1 - std::exp (-T / tau)); }

    /** Clears the lows of L and R while the kick sounds, and writes the kick alone into `out`. */
    void run (float* L, float* R, float* out, int n, float duck) {
        const auto c = Svf::Coef::make (std::min (150.f, (float) rate * .2f), 0, (float) rate); constexpr float k1 = 1.8477591f, k2 = .7653669f; const float a1 = 1 / (1 + c.g * (c.g + k1)), a2 = 1 / (1 + c.g * (c.g + k2));
        for (int i = 0; i < n; ++i) {
            if (pending && wait-- <= 0) begin(); float y = 0, want = 0;
            if (at < total) {
                const double t = at / rate, turns = base * t + reach * tau * (1 - fall); const float x = (float) (at / total), end = x * x * x, body = 1 - end * end; fall *= fallStep; spark *= sparkStep; seed = seed * 1664525u + 1013904223u; const float n1 = (float) (std::int32_t) seed * (1.f / 2147483648.f), hiss = n1 - lastNoise; lastNoise = n1;
                y = std::sin (2 * kPi * (float) (turns - std::floor (turns))); if (set.drive > 0) { const float g = 1 + 5 * set.drive * set.drive, w = std::min (set.drive * 6, 1.f); y += w * (softTanh (y * g) / softTanh (std::min (g, 3.f)) - y); }
                y = set.level * (.92f * y * body + .3f * set.click * spark * hiss); want = std::min (1.f, body * 1.6f); ++at;
            }
            hold += (want > hold ? rise : rise * .5f) * (want - hold); if (want == 0 && hold < 1e-5f) hold = 0; out[i] = y; const float w = duck * hold;
            for (int s = 0; s < 2; ++s) { float& v = (s ? R : L)[i]; const float high = low[s][1].run (low[s][0].run (v, c.g, k1, a1).hp, c.g, k2, a2).hp; if (w > 0) v += w * (high - v); }
        }
    }
private:
    void begin() {
        pending = false; set = next; at = 0; base = 440 * std::exp2 ((nextKey - 69) / 12.f); total = std::floor (beats[std::clamp (set.length, 0, 4)] * 60 / std::max (nextTempo, 20.) * rate); const double T = total / rate; reach = base * (std::exp2 (set.drop / 12) - 1); tau = set.time;
        const auto swept = [&] (double u) { return reach * u * (1 - std::exp (-T / u)); }; const double plain = base * T, now = plain + swept (tau); double goal = std::round (now); if (goal - plain < .25) goal = std::ceil (plain + .25);
        for (int k = 0; k < 80; ++k) tau = std::clamp (tau * (goal - plain) / swept (tau), .0005, .2);                                      // the speed of the fall is nudged until the turns are whole
        fall = 1; fallStep = std::exp (-1 / (tau * rate)); spark = 1; sparkStep = (float) std::exp (-1 / (.0012 * rate)); seed = 77; lastNoise = 0;
    }
    double rate = 48000, at = 0, total = 0, tau = .014, reach = 0, fall = 1, fallStep = 1, nextTempo = 190; float base = 43.65f, spark = 0, sparkStep = 0, lastNoise = 0, hold = 0, rise = .01f; int wait = 0, nextKey = 29; bool pending = false; std::uint32_t seed = 77; Settings set, next; Svf low[2][2];
};
}

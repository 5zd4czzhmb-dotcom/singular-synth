#pragma once
#include "Dsp.h"
#include <cstdint>
#include <vector>

namespace kbb {

/** What hollows, sings and shatters the bass, at the host's rate: a comb resonator tuned on the note, a vowel, and real grains read back from a buffer.
    The lows go round all of it (two poles at 110 Hz): the weight stays under the kick's control. At 0 each part is out of the path. */
class Space {
public:
    struct Settings { float comb = 0, combRatio = 2, vowel = 0, vowelAt = 0, grain = 0, grainMs = 30, grainPitch = 0, noteHz = 50; };
    void prepare (float r) { rate = r; past.assign ((size_t) (r * .1f) + 8, 0); tape.assign ((size_t) (r * .5f) + 8, 0); reset(); }
    void reset() { std::fill (past.begin(), past.end(), 0.f); std::fill (tape.begin(), tape.end(), 0.f); edge.reset(); for (auto& f : throat) f.reset(); damp.z = 0; at = head = 0; delay = 0; on = false; strike(); }
    /** A note starts: the grains fall in the same places each time. */
    void strike() { seed = 20011; for (int k = 0; k < 2; ++k) grains[k] = { k * .5f, 0 }; }
    bool active() const { return on; }
    void tune (const Settings& s) {
        const bool wanted = s.comb > 1e-4f || s.vowel > 1e-4f || s.grain > 1e-4f; if (wanted && ! on) reset(); on = wanted; if (! on) return; now = s;
        edge.high (110, rate, 1.4142f); damp.tune (6500, rate); goal = std::clamp (rate / std::max (20.f, s.noteHz * s.combRatio), 2.f, (float) past.size() - 4); if (delay <= 0) delay = goal;
        feedback = std::min (.93f, .6f + .36f * s.comb);                 // never reaches 1, and the loop is bent as well
        static constexpr float kVowels[5][3] { { 700, 1220, 2600 }, { 400, 2000, 2550 }, { 270, 2300, 3000 }, { 400, 800, 2600 }, { 300, 870, 2250 } };      // a e i o u
        const float v = std::clamp (s.vowelAt, 0.f, 1.f) * 4; const int k = std::min (3, (int) v); for (int f = 0; f < 3; ++f) throat[f].band (kVowels[k][f] * std::pow (kVowels[k + 1][f] / kVowels[k][f], v - (float) k), rate, .11f + .02f * (float) f);
        length = std::max (32.f, s.grainMs * .001f * rate); speed = std::exp2 (s.grainPitch / 12);
    }
    float process (float x) {
        float high = edge.process (x); const float low = x - high;
        if (now.grain > 1e-4f) {                                        // two grains, each fading in while the other fades out
            tape[(size_t) head] = high; float sum = 0; const int size = (int) tape.size();
            for (auto& g : grains) {
                if (g.phase >= 1) { g.phase -= 1; seed = seed * 1664525u + 1013904223u; g.back = .6f * (float) (seed >> 8) / 16777216.f; }
                const float behind = std::min (length * (std::max (0.f, speed - 1) + g.back) + length * g.phase * (1 - speed), (float) size - 3), place = (float) head - std::max (0.f, behind); const float p = place < 0 ? place + (float) size : place; const int i = (int) p; const float part = p - (float) i;
                const float a = tape[(size_t) (i % size)], b = behind < 1 ? a : tape[(size_t) ((i + 1) % size)]; sum += (.5f - .5f * std::cos (kTwoPi * g.phase)) * (a + part * (b - a)); g.phase += 1 / length;
            }
            head = head + 1 == size ? 0 : head + 1; high += now.grain * (sum - high);
        }
        if (now.comb > 1e-4f) {
            delay += .002f * (goal - delay); const int size = (int) past.size(); float p = (float) at - delay; if (p < 0) p += (float) size; const int i = (int) p; const float a = past[(size_t) (i % size)], echo = a + (p - (float) i) * (past[(size_t) ((i + 1) % size)] - a);
            const float ringing = high + feedback * std::tanh (damp.low (echo)); past[(size_t) at] = ringing; at = at + 1 == size ? 0 : at + 1; high += now.comb * ((1.15f - .75f * feedback) * ringing - high);
        }
        if (now.vowel > 1e-4f) { const float v = 1.5f * throat[0].process (high) + 1.2f * throat[1].process (high) + .8f * throat[2].process (high); high += now.vowel * (1.3f * v - high); }
        return low + high;
    }
private:
    struct Grain { float phase = 0, back = 0; } grains[2]; Settings now; std::vector<float> past, tape; Svf edge, throat[3]; Split damp;
    float rate = 48000, delay = 0, goal = 100, feedback = 0, length = 1000, speed = 1; int at = 0, head = 0; bool on = false; std::uint32_t seed = 1;
};

} // namespace kbb

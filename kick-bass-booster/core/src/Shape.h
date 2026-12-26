#pragma once
#include "Dsp.h"

namespace kbb {

/** Every kind of distortion of one bus, at the oversampled rate. All amounts from 0 (untouched) to 1; each stage fades in, so none clicks when it starts. */
struct Dirt {
    float fold = 0, sat = 0, clip = 0, hard = 0, aggression = 0, crush = 0, multi = 0; Drive drive;
    void prepare (float r) { rate = r; edge.tune (700, r); top.tune (5000, r); dc.tune (5, r); lowSplit.tune (200, r); highSplit.tune (2000, r); reset(); }
    void reset() { edge.z = top.z = dc.z = lowSplit.z = highSplit.z = 0; count = 0; kept = 0; }
    float process (float x) {
        if (fold > 1e-5f) x += in (fold) * (.9f * std::sin (1.5708f * x * (1 + 3.5f * fold)) - x);
        if (sat > 1e-5f) { const float g = 1 + 3 * sat, lean = .35f * sat; x += in (sat) * ((std::tanh (x * g + lean) - std::tanh (lean)) / std::tanh (g) - x); }      // leans to one side: even harmonics
        x = drive.process (x);
        if (multi > 1e-5f) { const float low = lowSplit.low (x), rest = x - low, mid = highSplit.low (rest), high = rest - mid, g = 1 + 11 * multi; x = low + .55f * std::tanh (mid * g) / std::sqrt (std::min (g, 4.f)) * 1.4f * in (multi) + mid * (1 - in (multi)) + high + in (multi) * (.3f * std::tanh (high * g * 1.5f) - high); }
        if (aggression > 1e-5f) { const float band = edge.low (x), mid = top.low (x - band); x += aggression * .55f * std::tanh (mid * (2 + 9 * aggression)); }
        if (clip > 1e-5f) {
            const float u = x * (1 + 5 * clip), ceiling = 1 - .25f * clip, v = u / ceiling, soft = std::tanh (v), firm = std::clamp (v, -1.f, 1.f); x += in (clip) * (ceiling * (soft + hard * (firm - soft)) - x);
        }
        if (crush > 1e-5f) {                                            // fewer samples and fewer levels
            const float hold = rate / (44100 * std::exp2 (-4.5f * crush)); if ((count += 1) >= hold) { count -= hold; if (count > hold) count = 0; const float levels = std::exp2 (11 - 8.5f * crush); kept = std::round (x * levels) / levels; }
            x += in (crush) * (kept - x);
        }
        const float still = dc.low (x); return x - in (sat) * still;
    }
private:
    static float in (float a) { return std::min (1.f, a * 8); }
    float rate = 192000, count = 0, kept = 0; Split edge, top, dc, lowSplit, highSplit;
};

/** The linear part of one bus, at the host's rate, and its stereo image. */
struct Tone {
    struct Settings { float bodyHz = 140, body = 0, weightHz = 50, weight = 0, warm = 0, bright = 0, width = 0, pan = 0, mono = 250; };
    void prepare (float r) { rate = r; reset(); }
    void reset() { for (auto* f : { &body, &weight, &warmLow, &warmHigh, &bright }) f->reset(); edge.z = one.z = two.z = 0; }
    void tune (const Settings& s) {
        body.bell (s.bodyHz, rate, .8f, 9 * s.body); weight.bell (s.weightHz, rate, .7f, 6 * s.weight); warmLow.lowShelf (220, rate, 3.5f * s.warm); warmHigh.highShelf (3500, rate, -9 * s.warm); bright.highShelf (2800, rate, s.bright);
        edge.tune (s.mono, rate); one.tune (420, rate); two.tune (2600, rate); width = s.width; left = std::min (1.f, 1 - s.pan); rightGain = std::min (1.f, 1 + s.pan);
    }
    /** `side` is what the left has more than the right: left = mid + side. Width never changes the mono sum; under `mono` Hz the sound stays in the middle. */
    float process (float x, float& side) {
        x = bright.process (warmHigh.process (warmLow.process (weight.process (body.process (x))))); const float low = edge.low (x), high = x - low;
        const float a = 2 * one.low (high) - high, b = 2 * two.low (a) - a, spread = width * .8f * b, l = (high + spread) * left, r = (high - spread) * rightGain;
        side = (l - r) * .5f; return left == rightGain ? x : low + (l + r) * .5f;
    }
private:
    float rate = 48000, width = 0, left = 1, rightGain = 1; Svf body, weight, warmLow, warmHigh, bright; Split edge, one, two;
};

} // namespace kbb

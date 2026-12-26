#pragma once
#include "Dsp.h"

namespace kbb {

/** The equaliser of a channel, for one of its signals: a shelf on each side, a bell that moves in between. At 0 dB it does nothing at all. */
struct ThreeBand {
    Svf low, mid, high;
    void reset() { low.reset(); mid.reset(); high.reset(); }
    void tune (float rate, float lowHz, float lowDb, float midHz, float midDb, float highHz, float highDb) { low.lowShelf (lowHz, rate, lowDb); mid.bell (midHz, rate, .9f, midDb); high.highShelf (highHz, rate, highDb); }
    float process (float x) { return high.process (mid.process (low.process (x))); }
};

/** Makes the start of each hit stand out (amount above 0) or softens it (below). At 0 the gain is exactly 1. Follows both sides together: the image does not move. */
struct Transient {
    float fast = 0, slow = 0, up = 1, down = 1, late = 1;
    void prepare (float rate) { const auto k = [rate] (float seconds) { return 1 - std::exp (-1 / (rate * seconds)); }; up = k (.0008f); late = k (.022f); down = k (.07f); fast = slow = 0; }
    float gain (float level, float amount) {
        fast += (level > fast ? up : down) * (level - fast) + kHush; slow += (fast > slow ? late : down) * (fast - slow) + kHush; if (amount == 0) return 1;
        return std::exp2 (1.6f * amount * std::clamp (1 - slow / fast, 0.f, 1.f));
    }
};

/** Bends the whole mix, at the host's rate. What bending adds is computed as the slope of its integral between two samples: high notes hardly fold back. */
class Bend {
public:
    void reset() { last = 0; }
    /** From clean (0) to a thick 8 dB (1); the loudest point stays where it is. */
    float saturate (float x, float amount) {
        if (amount < 1e-4f) { last = x; return x; }
        const double g = 2.5 * amount, t = std::tanh (g); return x + step (x, [=] (double u) { return std::tanh (g * u) / t - u; }, [=] (double u) { return lnCosh (g * u) / (g * t) - u * u / 2; });
    }
    /** Rounds off what goes over a knee that comes down with the amount: never above 1 once it is fully in. */
    float clip (float x, float amount) {
        if (amount < 1e-4f) { last = x; return x; }
        const double knee = 1 - .7 * amount, room = 1 - knee, in = std::min (1.f, amount * 8);
        const float y = x + (float) in * step (x, [=] (double u) { const double a = std::abs (u); return a <= knee ? 0. : std::copysign (knee + room * std::tanh ((a - knee) / room) - a, u); },
            [=] (double u) { const double a = std::abs (u); return a <= knee ? 0. : knee * knee / 2 + knee * (a - knee) + room * room * lnCosh ((a - knee) / room) - a * a / 2; });
        return in < 1 ? y : std::clamp (y, -1.f, 1.f);
    }
private:
    static double lnCosh (double x) { x = std::abs (x); return x + std::log1p (std::exp (-2 * x)) - std::numbers::ln2; }
    template <typename F, typename I> float step (float x, F f, I integral) { const double a = last, b = x, d = b - a; last = x; return (float) (std::abs (d) < 1e-3 ? f ((a + b) / 2) : (integral (b) - integral (a)) / d); }
    float last = 0;
};

} // namespace kbb

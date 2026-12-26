#include "kbb/Groove.h"
#include <algorithm>
#include <cmath>

namespace kbb {

int Groove::steps (int pattern, std::array<double, 4>& at, double& length) {
    switch (pattern) {
        case 1: at = { .5 };                     length = .5;      return 1;    // offbeat
        case 2: at = { .25, .5, .75 };           length = .25;     return 3;    // rolling sixteenths
        case 3: at = { .5, .75 };                length = .25;     return 2;    // two notes per beat
        case 4: at = { 1. / 3, 2. / 3 };         length = 1. / 3;  return 2;    // eighth-note triplets: a real ternary grid
        default: length = .25; return 0;
    }
}

int Groove::run (int pattern, float gate, double quarters, double perSample, int samples, std::array<GrooveEvent, kMax>& out) {
    int n = 0; double from = quarters - perSample / 2; const double to = quarters + perSample * (samples - 1 + 1e-3);      // from the last sample already played (excluded) to the last of this block
    const auto add = [&] (GrooveEvent::Kind k, double q, float v) {
        if (n < kMax) out[(size_t) n++] = { k, std::clamp ((int) std::ceil ((q - quarters) / perSample - 1e-6), 0, samples - 1), v };
    };
    const auto close = [&] (double q) { if (sounding) { add (GrooveEvent::bassOff, q, 0); sounding = false; } };

    // Hosts round the position, and tempo changes stretch it: small gaps are bridged, so that no hit is lost or played twice. A real jump starts afresh.
    if (running && std::abs (quarters - next) < .05) from = next; else close (quarters);
    running = true; next = std::max (from, to);
    if (pattern == 0) close (quarters);

    std::array<double, 4> at {}; double length = 0; const int count = steps (pattern, at, length);
    const auto hit = [&] (GrooveEvent::Kind kind, double q, float velocity) {
        if (q <= from || q > to) return;
        if (sounding && offAt <= q + perSample * .01) close (std::max (offAt, from));
        add (kind, q, velocity);
        if (kind == GrooveEvent::bass) { sounding = true; offAt = q + length * gate; }
    };
    if (pattern != 0) for (double beat = std::floor (from); beat <= to; ++beat) {
        hit (GrooveEvent::kick, beat, 1);
        for (int i = 0; i < count; ++i) hit (GrooveEvent::bass, beat + at[(size_t) i], i + 1 == count ? 1.f : .9f);
    }
    if (sounding && offAt <= to) close (std::max (offAt, from));
    return n;
}

} // namespace kbb

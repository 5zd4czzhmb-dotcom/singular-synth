#include "kbb/Pattern.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kbb {

static Pattern everyBeat (std::vector<Note> basses) {
    Pattern p; for (int beat = 0; beat < 4; ++beat) { p.notes.push_back ({ Note::kick, beat * Pattern::kBeat, 240, 1, 0, 1 }); for (auto n : basses) { n.at += beat * Pattern::kBeat; p.notes.push_back (n); } }
    return p;
}
const Pattern& Pattern::basic (int groove) {
    static const Pattern list[] {
        {},
        everyBeat ({ { Note::bass, 480, 480, 1, 0, 1 } }),                                                                  // offbeat
        everyBeat ({ { Note::bass, 240, 240, .9f, 0, 1 }, { Note::bass, 480, 240, .9f, 0, 1 }, { Note::bass, 720, 240, 1, 0, 1 } }),    // rolling sixteenths
        everyBeat ({ { Note::bass, 480, 240, .9f, 0, 1 }, { Note::bass, 720, 240, 1, 0, 1 } }),                             // two notes per beat
        everyBeat ({ { Note::bass, 320, 320, .9f, 0, 1 }, { Note::bass, 640, 320, 1, 0, 1 } }),                             // eighth-note triplets: a real ternary grid
    };
    return list[std::clamp (groove, 0, 4)];
}

PatternPtr Pattern::read (const double* d, int count) {
    if (count < 1 || (count - 1) % 6 != 0) return {};
    for (int i = 0; i < count; ++i) if (! std::isfinite (d[i])) return {};
    const int bars = (int) d[0]; if (bars < 1 || bars > kMostBars) return {};
    auto p = std::make_shared<Pattern>(); p->bars = bars;
    for (int i = 1; i < count && (int) p->notes.size() < kMostNotes; i += 6) {
        const int at = (int) std::lround (std::clamp (d[i + 1], -1., 1e9)); if (at < 0 || at >= p->ticks()) continue;
        p->notes.push_back ({ d[i] > .5 ? Note::bass : Note::kick, at, (int) std::lround (std::clamp (d[i + 2], 20., (double) p->ticks())), (float) std::clamp (d[i + 3], .05, 1.), (int) std::lround (std::clamp (d[i + 4], -24., 24.)), (float) std::clamp (d[i + 5], 0., 1.) });
    }
    std::stable_sort (p->notes.begin(), p->notes.end(), [] (const Note& a, const Note& b) { return a.at != b.at ? a.at < b.at : a.lane < b.lane; }); return p;
}
std::vector<double> Pattern::write() const { std::vector<double> d { (double) bars }; for (const auto& n : notes) d.insert (d.end(), { (double) n.lane, (double) n.at, (double) n.length, n.velocity, (double) n.pitch, n.chance }); return d; }

/** The same number for the same note of the same turn of the loop, so that a project always plays the same. 0 to 1. */
static float dice (int index, long long cycle, int what) {
    auto x = (std::uint64_t) index * 0x9E3779B97F4A7C15ull ^ (std::uint64_t) (cycle + 1000003) * 0xC2B2AE3D27D4EB4Full ^ (std::uint64_t) what * 0x165667B19E3779F9ull; x ^= x >> 33; x *= 0xff51afd7ed558ccdull; x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ull; x ^= x >> 33;
    return (float) (x >> 40) / (float) (1 << 24);
}
bool Sequencer::plays (const Note& n, int index, long long cycle) { return n.chance >= 1 || dice (index, cycle, 1) < n.chance; }
double Sequencer::delay (const Note& n, int index, long long cycle, const Feel& f, double perSecond) {
    double d = 0; const int sixteenth = n.at % 480; if (sixteenth >= 240 && sixteenth < 320) d += f.swing * .125;        // every second sixteenth comes later, by half a sixteenth at most; triplets keep their place
    if (f.human > 0) d += f.human * dice (index, cycle, 2) * std::min (.1, .012 * perSecond);                            // up to 12 ms
    return d;
}

int Sequencer::run (const Pattern& p, const Feel& feel, double quarters, double perSample, int samples, std::array<GrooveEvent, kMax>& out) {
    int n = 0; double from = quarters - perSample / 2; const double to = quarters + perSample * (samples - 1 + 1e-3);      // from the last sample already played (excluded) to the last of this block
    const auto add = [&] (GrooveEvent::Kind k, double q, float v, int pitch) { if (n < kMax) out[(size_t) n++] = { k, std::clamp ((int) std::ceil ((q - quarters) / perSample - 1e-6), 0, samples - 1), v, pitch }; };
    const auto close = [&] (double q) { if (sounding) { add (GrooveEvent::bassOff, q, 0, 0); sounding = false; } };

    // Hosts round the position, and tempo changes stretch it: small gaps are bridged, so that no hit is lost or played twice. A real jump starts afresh.
    if (running && std::abs (quarters - next) < .05) from = next; else close (quarters);
    running = true; next = std::max (from, to);
    if (p.notes.empty()) { close (quarters); return n; }

    // every note whose moment falls in this window, whatever turn of the loop it belongs to
    struct Due { double q; const Note* note; float velocity; }; std::array<Due, kMax> due; int found = 0;
    const double turn = p.ticks() / (double) Pattern::kBeat, perSecond = perSample * feel.rate;
    for (auto cycle = std::max (0ll, (long long) std::floor ((from - kLatest) / turn)); (double) cycle * turn <= to; ++cycle) {
        const double start = (double) cycle * turn; const int first = (int) std::floor ((from - kLatest - start) * Pattern::kBeat) - 1;
        for (auto it = std::lower_bound (p.notes.begin(), p.notes.end(), first, [] (const Note& a, int t) { return a.at < t; }); it != p.notes.end(); ++it) {
            const double plain = start + it->at / (double) Pattern::kBeat; if (plain > to) break;
            const int index = (int) (it - p.notes.begin()); const double q = plain + delay (*it, index, cycle, feel, perSecond); if (q <= from || q > to || found == kMax || ! plays (*it, index, cycle)) continue;
            due[(size_t) found++] = { q, &*it, it->velocity * (1 - .3f * feel.human * dice (index, cycle, 3)) };
        }
    }
    for (int i = 1; i < found; ++i) for (int k = i; k > 0 && due[(size_t) k].q < due[(size_t) k - 1].q; --k) std::swap (due[(size_t) k], due[(size_t) k - 1]);

    for (int i = 0; i < found; ++i) {
        const auto& d = due[(size_t) i]; if (sounding && offAt <= d.q + perSample * .01) close (std::max (offAt, from));
        if (d.note->lane == Note::kick) add (GrooveEvent::kick, d.q, d.velocity, 0);
        else { add (GrooveEvent::bass, d.q, d.velocity, d.note->pitch); sounding = true; offAt = d.q + d.note->length / (double) Pattern::kBeat * feel.gate; }
    }
    if (sounding && offAt <= to) close (std::max (offAt, from));
    return n;
}

} // namespace kbb

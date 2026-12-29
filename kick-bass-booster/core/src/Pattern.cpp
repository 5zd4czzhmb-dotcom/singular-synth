#include "kbb/Pattern.h"
#include "kbb/Drum.h"
#include "kbb/Params.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kbb {

static Pattern everyBeat (std::vector<Note> basses) {
    Pattern p; for (int beat = 0; beat < 4; ++beat) { p.notes.push_back ({ Note::kick, beat * Pattern::kBeat, 240, 1, 0, 1 }); for (auto n : basses) { n.at += beat * Pattern::kBeat; p.notes.push_back (n); } }
    p.settle(); return p;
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

static bool addNote (Pattern& p, const double* d) {
    const int at = (int) std::lround (std::clamp (d[1], -1., 1e9)); if (at < 0 || at >= p.ticks()) return false;
    p.notes.push_back ({ d[0] > 1.5 ? Note::drum : d[0] > .5 ? Note::bass : Note::kick, at, (int) std::lround (std::clamp (d[2], 20., (double) p.ticks())), (float) std::clamp (d[3], .05, 1.), (int) std::lround (std::clamp (d[4], -24., 24.)), (float) std::clamp (d[5], 0., 1.) }); if (d[0] > 1.5) p.notes.back().kind = (int) std::clamp (d[0] - 2, 0., (double) DrumKind::count - 1); return true;
}
static PatternPtr readNow (const double* d, int count) {
    const bool filled = d[0] == -3; const int each = filled ? 9 : 8;
    int i = 1; bool good = true; const auto next = [&] { if (i >= count) { good = false; return 0.; } return d[i++]; }; const auto size = [&] (int most) { const double v = next(); if (v < 0 || v > most) good = false; return good ? (int) v : 0; };
    auto p = std::make_shared<Pattern>(); p->bars = size (Pattern::kMostBars); if (p->bars < 1) return {};
    const int notes = size (Pattern::kMostNotes); if (! good || i + each * notes > count) return {};
    for (int k = 0; k < notes; ++k, i += each) if (addNote (*p, d + i)) { p->notes.back().repeat = (int) std::clamp (d[i + 6], 1., 8.); p->notes.back().look = (int) std::clamp (d[i + 7], 0., (double) Pattern::kMostNotes); if (filled) p->notes.back().fill = (int) std::clamp (d[i + 8], 0., 1e6); }
    const int looks = size (Pattern::kMostNotes); for (int k = 0; k < looks && good; ++k) { Look l; const int n = size (Look::kMost); for (int v = 0; v < n && good; ++v) { const double which = next(), value = next(); if (good && which >= 0 && which < (double) P_COUNT) l.values.push_back ({ (int) which, sanitise ((int) which, (float) value) }); } p->looks.push_back (std::move (l)); }
    const int motions = size (P_COUNT); for (int k = 0; k < motions && good; ++k) {
        const double which = next(); Motion m; m.values.assign ((size_t) (p->ticks() / Motion::kCell), -1.f); const int n = size ((int) m.values.size()); for (int v = 0; v < n && good; ++v) { const double cell = next(), value = next(); if (good && cell >= 0 && cell < (double) m.values.size()) m.values[(size_t) cell] = (float) std::clamp (value, 0., 1.); }
        if (which >= 0 && which < (double) P_COUNT && paramTable()[(size_t) which].curve != Curve::choice) { m.param = (int) which; p->motions.push_back (std::move (m)); }
    }
    const int fills = filled ? size (Pattern::kMostNotes) : 0; for (int k = 0; k < fills && good; ++k) {
        Fill f; f.at = (int) std::clamp (next(), 0., (double) p->ticks()); f.length = (int) std::clamp (next(), 20., (double) p->ticks()); f.replace = next() > .5; for (auto& a : f.about) a = next(); p->fills.push_back (f);
    }
    if (! good) return {};
    for (auto& n : p->notes) if (n.fill > (int) p->fills.size()) n.fill = 0;
    for (auto& n : p->notes) if (n.look > (int) p->looks.size()) n.look = 0;
    for (auto& n : p->notes) if (n.lane == Note::drum) n.look = 0; else if (n.look > 0) for (const auto& [which, value] : p->looks[(size_t) n.look - 1].values) if (which < (n.lane == Note::kick ? (int) K_START : (int) B_TYPE) || which > (n.lane == Note::kick ? (int) K_LEVEL : (int) B_LEVEL)) { n.look = 0; break; }      // a note only changes the sound of its own lane
    p->settle(); return p;
}

PatternPtr Pattern::read (const double* d, int count) {
    for (int i = 0; i < count; ++i) if (! std::isfinite (d[i])) return {};
    if (count > 0 && (d[0] == -2 || d[0] == -3)) return readNow (d, count);
    if (count < 1 || (count - 1) % 6 != 0) return {};
    const int bars = (int) d[0]; if (bars < 1 || bars > kMostBars) return {};
    auto p = std::make_shared<Pattern>(); p->bars = bars;
    for (int i = 1; i < count && (int) p->notes.size() < kMostNotes; i += 6) {
        addNote (*p, d + i);
    }
    p->settle(); return p;
}
void Pattern::settle() {
    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.at != b.at ? a.at < b.at : a.lane < b.lane; }); hits.clear();
    for (size_t i = 0; i < notes.size(); ++i) { const auto& n = notes[i]; const int cut = std::clamp (n.repeat, 1, 8); for (int k = 0; k < cut; ++k) { const double each = n.length / (double) cut, at = n.at + k * each; if (at >= ticks()) break;
        Hit h { at, each, n.velocity, (int) i, false, each }; if (n.fill == 0) for (const auto& f : fills) if (f.replace) { if (at >= f.at - .5 && at < f.at + f.length - .5) h.covered = true; else if (at < f.at) h.cut = std::min (h.cut, f.at - at); }
        hits.push_back (h); } }
    std::stable_sort (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.at < b.at; });
}
float Pattern::valueAt (const Motion& m, double tick) {
    const auto n = m.values.size(); if (n == 0) return -1; const double x = tick / Motion::kCell; const auto c = (size_t) std::max (0., x) % n; const float a = m.values[c], b = m.values[(c + 1) % n]; if (a < 0) return -1;
    return b < 0 ? a : a + (float) (x - std::floor (x)) * (b - a);
}
std::vector<double> Pattern::write() const {
    std::vector<double> d { -3, (double) bars, (double) notes.size() }; for (const auto& n : notes) d.insert (d.end(), { (double) (n.lane == Note::drum ? 2 + n.kind : (int) n.lane), (double) n.at, (double) n.length, n.velocity, (double) n.pitch, n.chance, (double) n.repeat, (double) n.look, (double) n.fill });
    d.push_back ((double) looks.size()); for (const auto& l : looks) { d.push_back ((double) l.values.size()); for (auto [which, value] : l.values) { d.push_back (which); d.push_back (value); } }
    d.push_back ((double) motions.size()); for (const auto& m : motions) { d.push_back (m.param); d.push_back ((double) std::count_if (m.values.begin(), m.values.end(), [] (float v) { return v >= 0; })); for (size_t i = 0; i < m.values.size(); ++i) if (m.values[i] >= 0) { d.push_back ((double) i); d.push_back (m.values[i]); } }
    d.push_back ((double) fills.size()); for (const auto& f : fills) { d.insert (d.end(), { (double) f.at, (double) f.length, f.replace ? 1. : 0. }); d.insert (d.end(), f.about.begin(), f.about.end()); }
    return d;
}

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
    const auto add = [&] (GrooveEvent::Kind k, double q, float v, int pitch, double length = 0, int look = 0) { if (n < kMax) out[(size_t) n++] = { k, std::clamp ((int) std::ceil ((q - quarters) / perSample - 1e-6), 0, samples - 1), v, pitch, (float) length, look }; };
    const auto close = [&] (double q) { if (sounding) { add (GrooveEvent::bassOff, q, 0, 0); sounding = false; } };

    // Hosts round the position, and tempo changes stretch it: small gaps are bridged, so that no hit is lost or played twice. A real jump starts afresh.
    if (running && std::abs (quarters - next) < .05) from = next; else close (quarters);
    running = true; next = std::max (from, to);
    if (p.hits.empty()) { close (quarters); return n; }

    // every note whose moment falls in this window, whatever turn of the loop it belongs to
    struct Due { double q, length; const Note* note; float velocity; }; std::array<Due, kMax> due; int found = 0;
    const double turn = p.ticks() / (double) Pattern::kBeat, perSecond = perSample * feel.rate;
    for (auto cycle = std::max (0ll, (long long) std::floor ((from - kLatest) / turn)); (double) cycle * turn <= to; ++cycle) {
        const double start = (double) cycle * turn; const int first = (int) std::floor ((from - kLatest - start) * Pattern::kBeat) - 1;
        for (auto it = std::lower_bound (p.hits.begin(), p.hits.end(), first, [] (const Pattern::Hit& a, int t) { return a.at < t; }); it != p.hits.end(); ++it) {
            const double plain = start + it->at / (double) Pattern::kBeat; if (plain > to) break;
            const int index = it->note; const auto& note = p.notes[(size_t) index]; const double q = plain + delay (note, index, cycle, feel, perSecond); if (q <= from || q > to || found == kMax || ! plays (note, index, cycle)) continue;
            if (feel.fill > 0 ? it->covered || (note.fill > 0 && feel.fill < 1 && dice (index, 0, 4) >= feel.fill) : note.fill > 0) continue;
            due[(size_t) found++] = { q, (feel.fill > 0 ? it->cut : it->length) / Pattern::kBeat * feel.gate, &note, it->velocity * (1 - .3f * feel.human * dice (index, cycle, 3)) };
        }
    }
    for (int i = 1; i < found; ++i) for (int k = i; k > 0 && due[(size_t) k].q < due[(size_t) k - 1].q; --k) std::swap (due[(size_t) k], due[(size_t) k - 1]);

    for (int i = 0; i < found; ++i) {
        const auto& d = due[(size_t) i]; if (d.note->lane == Note::drum) { if (n < kMax) { add (GrooveEvent::drum, d.q, d.velocity, d.note->pitch, d.length / feel.gate); out[(size_t) n - 1].drumKind = d.note->kind; } continue; }
        if (sounding && offAt <= d.q + perSample * .01) close (std::max (offAt, from));
        if (d.note->lane == Note::kick) add (GrooveEvent::kick, d.q, d.velocity, 0, 0, d.note->look);
        else { add (GrooveEvent::bass, d.q, d.velocity, d.note->pitch, d.length, d.note->look); sounding = true; offAt = d.q + d.length; }
    }
    if (sounding && offAt <= to) close (std::max (offAt, from));
    return n;
}

} // namespace kbb

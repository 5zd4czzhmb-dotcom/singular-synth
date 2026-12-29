// The audit of a style: durations, collision of the low ends, DC, aliasing and how readable each hit is, at the tempo of the pair and at another one.
// Usage: kbb_audit <style, or - for pairs on the standard input> [bpm, 200 by default]. Prints JSON.
#include "kbb/Engine.h"
#include "kbb/Match.h"
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <numbers>
#include <sstream>
#include <string>
using namespace kbb; using V = std::vector<float>; using Wave = std::vector<double>;
static constexpr double kRate = 48000;
static double db (double power) { return 10 * std::log10 (power + 1e-14); }
static double hertz (double note) { return 440 * std::exp2 ((note - 69) / 12); }
/** Four one-pole low passes, forwards then backwards: nothing is late. */
static Wave under (Wave x, double hz) {
    const double k = 1 - std::exp (-2 * std::numbers::pi * hz / kRate);
    for (int way = 0; way < 2; ++way) { for (int pole = 0; pole < 2; ++pole) { double z = 0; for (double& s : x) s = z += k * (s - z); } std::reverse (x.begin(), x.end()); }
    return x;
}
static Wave power (const Wave& x, double ms) { const int n = std::max (1, (int) (ms / 1000 * kRate)); Wave y (x.size()); double sum = 0; for (size_t i = 0; i < x.size() + (size_t) n / 2; ++i) { if (i < x.size()) sum += x[i] * x[i]; if (i >= (size_t) n) sum -= x[i - (size_t) n] * x[i - (size_t) n]; if (i >= (size_t) n / 2) y[i - (size_t) n / 2] = std::max (0., sum) / n; } return y; }
/** Four beats of the pair, or of one of its two sounds. The Booster still acts. */
static Wave beats (V v, double bpm, bool kick, bool bass) {
    v[M_LIMIT] = 0; v[M_KMUTE] = kick ? 0.f : 1.f; v[M_BMUTE] = bass ? 0.f : 1.f; v[M_LEVEL] = -12; Engine e; e.loadState (v.data()); e.prepare (kRate); e.transport (bpm, 0, true);
    const int beat = (int) std::lround (60 / bpm * kRate), skip = Engine::latency (kRate) + 4 * beat, n = 4 * beat; std::vector<float> l ((size_t) (skip + n)), r (l.size()); e.render (l.data(), r.data(), skip + n); Wave x; for (int i = skip; i < skip + n; ++i) x.push_back (.5 * (l[(size_t) i] + r[(size_t) i]) * std::pow (10., .6)); return x;
}
/** The power spectrum of a piece of sound, Blackman-Harris window. */
static Wave spectrum (const Wave& x, size_t from, int size) {
    std::vector<std::complex<double>> a ((size_t) size); for (int i = 0; i < size; ++i) { const double t = 2 * std::numbers::pi * i / size; a[(size_t) i] = (from + (size_t) i < x.size() ? x[from + (size_t) i] : 0) * (.35875 - .48829 * std::cos (t) + .14128 * std::cos (2 * t) - .01168 * std::cos (3 * t)); }
    for (int i = 1, j = 0; i < size; ++i) { int bit = size >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[(size_t) i], a[(size_t) j]); }
    for (int len = 2; len <= size; len <<= 1) { const std::complex<double> w = std::polar (1., -2 * std::numbers::pi / len); for (int i = 0; i < size; i += len) { std::complex<double> c = 1; for (int k = 0; k < len / 2; ++k) { const auto u = a[(size_t) (i + k)], t = a[(size_t) (i + k + len / 2)] * c; a[(size_t) (i + k)] = u + t; a[(size_t) (i + k + len / 2)] = u - t; c *= w; } } }
    Wave p; for (int i = 0; i < size / 2; ++i) p.push_back (std::norm (a[(size_t) i]) / ((double) size * size)); return p;
}
/** What folds back, against the whole: a long, still note two octaves up is made at 48 kHz and again at 192 kHz. Partials that are really there, however strange, are in both; folded ones move. */
static double folded (V v) {
    if (v[B_TYPE] == 1) v[B_TYPE] = 0;                                  // the analog type drifts by itself; the other one draws the same waves and goes through the same distortion
    v[G_GROOVE] = v[B_PENV] = v[B_MOVE] = v[B_ORGANIC] = v[B_DETUNE] = v[B_CRUSH] = v[B_GRAIN] = v[M_LIMIT] = 0; v[B_SUSTAIN] = 1; v[B_FTIME] = std::min (v[B_FTIME], 60.f); v[B_CUTOFF] = std::min (18000.f, v[B_CUTOFF] * std::exp2 (v[B_FENV] * .5f)); v[M_LEVEL] = -12;       // the crusher and the grains break the wave on purpose
    if (v[B_TYPE] == 5) v[B_TYPE] = 0;                                  // the breath of the organic type is noise
    const auto still = [&] (double rate, int size) { Engine e; e.loadState (v.data()); e.prepare (rate); std::vector<float> l ((size_t) (size + rate)), r (l.size()); e.noteOn ((int) v[B_ROOT] + 24, 1); e.render (l.data(), r.data(), (int) l.size()); return spectrum (Wave (l.begin(), l.end()), (size_t) (rate * .7), size); };
    const auto a = still (48000, 1 << 16), b = still (192000, 1 << 18); double all = 0, beside = 0; for (int i = 40; i < (1 << 16) * 20000 / 48000; ++i) { double there = 0; for (int k = -10; k <= 10; ++k) there = std::max (there, b[(size_t) (i + k)]); all += a[(size_t) i]; beside += std::max (0., a[(size_t) i] - 4 * there); } return db (beside / all);
}
struct Report { double mud = 0, hard = 0, ring = 0;  double collision = 0, together = 0, dc = 0, peak = 0, readable = 99, contrast = 99, kickLead = 0; };
static Report look (const V& v, double bpm) {
    Report o; const auto k = beats (v, bpm, true, false), b = beats (v, bpm, false, true), both = beats (v, bpm, true, true); const auto kp = power (under (k, 120), 6), bp = power (under (b, 120), 6); const double kt = *std::max_element (kp.begin(), kp.end()), bt = *std::max_element (bp.begin(), bp.end());
    const int beat = (int) std::lround (60 / bpm * kRate); int run = 0, longest = 0; for (size_t i = 0; i < kp.size(); ++i) { run = kp[i] > kt * .01 && bp[i] > bt * .01 ? run + 1 : 0; longest = std::max (longest, run); } o.collision = longest / kRate * 1000;       // both within 20 dB of their top
    double mean = 0, rms = 0; for (double x : both) { mean += x; rms += x * x; o.peak = std::max (o.peak, std::abs (x)); } mean /= (double) both.size(); rms /= (double) both.size(); o.dc = db (mean * mean / rms); o.peak = db (o.peak * o.peak);
    Wave high = under (both, 250); for (size_t i = 0; i < both.size(); ++i) high[i] = both[i] - high[i]; const auto hp = power (high, 3); const int ms = (int) (kRate / 1000);       // a bass note is read by its start: how far it stands, in the whole and above 250 Hz, over the few milliseconds before it
    const auto loop = Pattern::basic ((int) v[G_GROOVE]); for (const auto& n : loop.notes) if (n.lane == Note::bass && n.at < 3 * Pattern::kBeat) { const int at = beat + (int) (n.at * (double) beat / Pattern::kBeat); double before = 1, top = 0; for (int i = at - 12 * ms; i < at; ++i) before = std::min (before, hp[(size_t) i]); for (int i = at; i < at + 15 * ms; ++i) top = std::max (top, hp[(size_t) i]); o.readable = std::min ({ o.readable, 60., db (top) - db (before) }); }
    // mud: 160 to 450 Hz against what is under 130 Hz; hardness: 2.5 to 6 kHz against the whole; ringing: the partial of the bass that stands highest over its third of an octave, above 500 Hz
    { const int size = 1 << 16; const auto p = spectrum (both, 0, size), q = spectrum (b, 0, size); const double bin = kRate / size; const auto sum = [&] (const Wave& x, double lo, double hi) { double t = 0; for (int i = (int) (lo / bin); i < (int) (hi / bin); ++i) t += x[(size_t) i]; return t; };
      o.mud = db (sum (p, 160, 450) / sum (p, 25, 130)); o.hard = db (sum (p, 2500, 6000) / sum (p, 25, 20000)); const double whole = sum (q, 25, 20000); for (double hz = 500; hz < 8000; hz *= 1.03) { const double here = sum (q, hz * .985, hz * 1.015), round = sum (q, hz * .84, hz * 1.19) - here; if (here > whole * 1e-4) o.ring = std::max (o.ring, db (here / (round / 11 + 1e-15))); } }
    const auto m = Match::measure (v.data(), bpm); o.contrast = m.kickTop - m.bassTop; o.kickLead = m.kickRms - m.bassRms; o.together = m.together; return o;
}
static double top (const auto& x) { double t = 0; for (float s : x) t = std::max (t, (double) std::abs (s)); return t; }
/** How loud the loop is as it plays, in dB RMS. */
static double loud (const V& v, double bpm) {
    Engine e; e.loadState (v.data()); e.prepare (48000); e.transport (bpm, 0, false); e.preview (true); std::vector<float> l (96000), r (96000); double sum = 0;
    for (int i = 0; i < 96000; i += 256) e.render (&l[(size_t) i], &r[(size_t) i], std::min (256, 96000 - i));
    for (float x : l) sum += x * x;
    return 10 * std::log10 (sum / 96000);
}
static void print (const std::string& kick, const std::string& bass, double bpm, const V& v, double fast, bool first) {
    const double step = 60000 / bpm / 4, tail = v[K_TAIL] + v[K_RELEASE], note = step * v[G_GATE] + v[B_RELEASE]; const auto a = look (v, bpm), b = look (v, fast); const auto m = Match::of (v.data(), bpm);
    std::printf ("%s{\"kick\":\"%s\",\"bass\":\"%s\",\"bpm\":%g,\"step_ms\":%.1f,\"kick_ms\":%.1f,\"kick_steps\":%.2f,\"bass_ms\":%.1f,\"bass_steps\":%.2f,\"collision_ms\":%.1f,\"collision_fast_ms\":%.1f,\"dc_db\":%.0f,\"alias_db\":%.0f,\"readable_db\":%.1f,\"readable_fast_db\":%.1f,\"kick_attack_over_bass_db\":%.1f,\"kick_over_bass_db\":%.1f,\"peak_db\":%.1f,\"mud_db\":%.1f,\"hard_db\":%.1f,\"ring_db\":%.1f,\"kick_top\":%.2f,\"bass_top\":%.2f,\"apart_st\":%.2f,\"together_db\":%.2f,\"shared\":%.3f,\"loud_db\":%.1f,\"advice\":%d}\n",
        first ? "" : ",", kick.c_str(), bass.c_str(), bpm, step, tail, tail / step, note, note / step, a.collision, b.collision, a.dc, folded (v), a.readable, b.readable, a.contrast, a.kickLead, a.peak, a.mud, a.hard, a.ring, top (previewKick (v.data()).wave), top (previewBass (v.data(), bpm).wave), (double) m.now.apart, (double) m.now.together, (double) m.now.shared, loud (v, bpm), (int) m.advice.size());
}
int main (int argc, char** argv) {
    if (argc < 2) return 2;
    const double fast = argc > 2 ? std::atof (argv[2]) : 200; bool first = true; std::puts ("[");
    if (std::string (argv[1]) == "-") for (std::string line; std::getline (std::cin, line); first = false) {           // pairs that are not in the bank yet: "name|bpm|id=value|..."
        std::istringstream s (line); std::string name, bpm, set; std::getline (s, name, '|'); std::getline (s, bpm, '|'); V v; for (const auto& p : paramTable()) v.push_back (p.def);
        while (std::getline (s, set, '|')) { const auto e = set.find ('='); const int i = findParam (set.substr (0, e)); if (i < 0) return 3; v[(size_t) i] = sanitise (i, std::stof (set.substr (e + 1))); } print (name, "", std::stod (bpm), v, fast, first);
    }
    else for (size_t i = 0; i < starters().size(); ++i) { const auto& s = starters()[i]; if (s.style != argv[1]) continue; print (std::string (s.kick), std::string (s.bass), s.bpm, starterValues ((int) i), fast, first); first = false; }
    std::puts ("]");
}

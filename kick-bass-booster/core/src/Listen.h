#pragma once
// Ears for the assistants: renders a loop with the real engine, piece by piece, and measures what comes out. Not for the audio thread.
#include "kbb/Engine.h"
#include "Dsp.h"
#include <complex>
#include <map>

namespace kbb::ears {

inline constexpr double kRate = 48000; inline constexpr float kApart = 24;       // rendered that much lower, far from the safety of the output, then brought back
using Wave = std::vector<float>; using Values = std::vector<float>;
inline float db (double power) { return (float) (10 * std::log10 (power + 1e-12)); }
enum Who { kickOnly, bassOnly, whole };                                  // one sound alone, the other running unheard so that the Booster does what it does in the mix, and without the master; or everything but the drums, through the master
struct Take { Wave mid, side; };

/** Everything under `hz`. Every sound goes through the same filter: their phases stay comparable. */
inline Wave low (const Wave& x, float hz, bool round) {
    Wave y = x; const float k = 1 - std::exp (-kTwoPi * hz / (float) kRate); float z[4] {};
    for (int turn = round ? 0 : 1; turn < 2; ++turn) for (size_t i = 0; i < x.size(); ++i) { float s = x[i]; for (float& m : z) s = m += k * (s - m); y[i] = s; }
    return y;
}
inline Wave high (Wave x, float hz) { const float k = 1 - std::exp (-kTwoPi * hz / (float) kRate); float z[4] {}; for (float& v : x) for (float& l : z) v -= l += k * (v - l); return x; }
inline double power (const Wave& x, int from, int n) { double sum = 0; const int a = std::max (0, from), b = std::min ((int) x.size(), from + n); for (int i = a; i < b; ++i) sum += (double) x[(size_t) i] * x[(size_t) i]; return sum / std::max (1, b - a); }
inline double power (const Wave& x) { return power (x, 0, (int) x.size()); }
inline double loudest (const Wave& x, int n) { double top = 0; for (int i = 0; i < (int) x.size(); i += std::max (1, n / 4)) top = std::max (top, power (x, i, n)); return top; }
inline float peak (const Wave& x) { double p = 0; for (float s : x) p = std::max (p, (double) std::abs (s)); return db (p * p); }
inline double partial (const Wave& x, int from, int n, double hz) {     // power at one frequency, in a window that fades at both ends
    n = std::min (n, (int) x.size() - from); if (n < 8) return 0; const double w = 2 * std::numbers::pi * hz / kRate, cw = std::cos (w), sw = std::sin (w); double c = 1, s = 0, re = 0, im = 0, weight = 0;
    for (int i = 0; i < n; ++i) { const double u = .5 - .5 * std::cos (2 * std::numbers::pi * (i + .5) / n), a = u * x[(size_t) (from + i)]; re += a * c; im += a * s; weight += u; const double t = c * cw - s * sw; s = s * cw + c * sw; c = t; }
    return 2 * (re * re + im * im) / (weight * weight);
}
inline float semitones (float from, float to) { const float d = 12 * std::log2 (to / from); return d - 12 * std::round (d / 12); }       // whatever the octave

/** Power in each of a number of bands of equal musical width from 20 Hz to 20 kHz, averaged over the sound. */
inline void addBands (const Wave& x, std::vector<double>& out, double weight) {
    constexpr int n = 8192; using C = std::complex<float>; const int count = (int) out.size();
    static const std::vector<C> turn = [] { std::vector<C> t (n / 2); for (int i = 0; i < n / 2; ++i) t[(size_t) i] = std::polar (1.f, -2 * std::numbers::pi_v<float> * (float) i / n); return t; }();
    std::vector<double> bins (n / 2, 0.); int frames = 0; std::vector<C> a (n);
    for (int at = 0; at == 0 || at < (int) x.size() - n / 4; at += n / 2, ++frames) {
        for (int i = 0, j = 0; i < n; ++i) { a[(size_t) j] = (at + i < (int) x.size() ? x[(size_t) (at + i)] : x[(size_t) ((at + i) % (int) x.size())]) * (.5f - .5f * std::cos (kTwoPi * ((float) i + .5f) / n)); int bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; }
        for (int size = 2; size <= n; size *= 2) for (int from = 0; from < n; from += size) for (int k = 0; k < size / 2; ++k) { auto& p = a[(size_t) (from + k)]; auto& q = a[(size_t) (from + k + size / 2)]; const C w = turn[(size_t) (k * (n / size))], t { q.real() * w.real() - q.imag() * w.imag(), q.real() * w.imag() + q.imag() * w.real() }; q = p - t; p += t; }
        for (int i = 1; i < n / 2; ++i) bins[(size_t) i] += std::norm (a[(size_t) i]);
    }
    const double scale = weight * 2 / (.375 * n * (double) n) / std::max (1, frames);      // a sound of power P adds up to P over all bands
    for (int i = 1; i < n / 2; ++i) {                                    // each bin is spread over the bands it covers: low down, one bin is wider than a band
        const auto band = [&] (double bin) { return std::log (std::max (1e-3, bin * kRate / n) / 20) / std::log (1000.) * (count - 1) + .5; }; const double p = bins[(size_t) i] * scale, from = band (i - .5), to = band (i + .5);
        for (int b = std::max (0, (int) std::floor (from)); b <= std::min (count - 1, (int) std::floor (to)); ++b) { const double part = std::min (to, b + 1.) - std::max (from, (double) b); if (part > 0) out[(size_t) b] += p * part / (to - from); }
    }
}
inline double bandHz (int b, int count) { return 20 * std::pow (1000.0, b / (count - 1.0)); }

/** A loop as pieces that differ: bars that repeat are rendered once. The basic loops are one beat. */
class Loop {
public:
    struct Piece { int at = 0, times = 1; std::vector<int> all; };       // ticks from the start of the loop; how often it comes back, and where
    struct Hit { int lane, at; double start; int length, pitch; float velocity; int look; };      // start: in samples from the start of the piece
    Loop (PatternPtr p, int groove, bool everyBar) : pattern (std::move (p)) {
        const auto& l = this->pattern ? *this->pattern : Pattern::basic (groove); shape = &l; unit = this->pattern ? Pattern::kBar : Pattern::kBeat;
        if (! this->pattern) { pieces.push_back ({ 0, 1, { 0 } }); return; }
        const auto text = [&l] (int bar) { std::string s; char t[96]; for (const auto& n : l.notes) if (n.at / Pattern::kBar == bar) { std::snprintf (t, sizeof t, "%d,%d,%d,%.3f,%d,%.2f,%d,%d,%d,%d;", (int) n.lane, n.at % Pattern::kBar, n.length, (double) n.velocity, n.pitch, (double) n.chance, n.repeat, n.look, n.kind, n.fill > 0); s += t; }
            for (const auto& f : l.fills) if (f.at < (bar + 1) * Pattern::kBar && f.at + f.length > bar * Pattern::kBar) { std::snprintf (t, sizeof t, "f%d,%d,%d;", f.at - bar * Pattern::kBar, f.length, f.replace); s += t; }
            for (const auto& m : l.motions) for (int c = bar * 32; c < bar * 32 + 32 && c < (int) m.values.size(); ++c) { std::snprintf (t, sizeof t, "m%d,%.3f;", m.param, (double) m.values[(size_t) c]); s += t; } return s; };
        std::map<std::string, size_t> seen; std::vector<std::string> bars; for (int b = 0; b < l.bars; ++b) bars.push_back (text (b));
        for (int b = 0; b < l.bars; ++b) { const auto key = everyBar ? std::to_string (b) : bars[(size_t) ((b + l.bars - 1) % l.bars)] + "/" + bars[(size_t) b]; if (auto f = seen.find (key); f != seen.end()) { ++pieces[f->second].times; pieces[f->second].all.push_back (b * unit); } else { seen[key] = pieces.size(); pieces.push_back ({ b * unit, 1, { b * unit } }); } }
    }
    PatternPtr pattern; const Pattern* shape; int unit; std::vector<Piece> pieces;
    int samples (double bpm) const { return (int) std::lround (unit / (double) Pattern::kBeat * 60 / bpm * kRate); }
    /** The notes that play in a piece, at their real place. */
    std::vector<Hit> hits (const Piece& p, const Values& v, double bpm) const {
        std::vector<Hit> out; const Feel feel { v[G_GATE], v[G_SWING], v[G_HUMAN], kRate, v[G_FILL] }; const double perTick = 60 / bpm * kRate / Pattern::kBeat;
        for (const auto& h : shape->hits) { const auto& n = shape->notes[(size_t) h.note]; if (h.at < p.at || h.at >= p.at + unit || n.lane > Note::bass || ! Sequencer::plays (n, h.note, 1)) continue; if (v[G_FILL] > 0 ? h.covered : n.fill > 0) continue;
            out.push_back ({ n.lane, (int) h.at, (h.at - p.at + Pattern::kBeat * Sequencer::delay (n, h.note, 1, feel, bpm / 60)) * perTick, (int) (h.length * v[G_GATE] * perTick), n.pitch, h.velocity, n.look }); }
        std::stable_sort (out.begin(), out.end(), [] (const Hit& a, const Hit& b) { return a.start < b.start; }); return out;
    }
    /** One piece as it sounds after a beat of what comes before. `v`: as heard, macros applied. */
    Take play (const Piece& p, Values v, double bpm, Who who, const SamplePtr& ks, const SamplePtr& bs) const {
        v[M_LIMIT] = 0; const float out = who == whole ? v[M_LEVEL] : 0; v[M_LEVEL] = -kApart; v[W_KICK] = v[W_BASS] = v[W_GROOVE] = v[W_ENERGY] = v[W_KMORPH] = v[W_BMORPH] = 0; if (who != whole) for (int i : { M_LOW, M_MID, M_HIGH, M_TRANS, M_SAT, M_CLIP }) v[(size_t) i] = 0;
        if (! pattern && v[G_GROOVE] < 1) v[G_GROOVE] = 2;
        const int slot = pattern ? (int) v[G_SLOT] : 0; if (! pattern) v[G_SLOT] = 0; Engine e; e.loadState (v.data()); e.setSample (Engine::kickSample, ks); e.setSample (Engine::bassSample, bs); if (pattern) e.setPattern (pattern, slot); e.mute (who == bassOnly, who == kickOnly, true); e.prepare (kRate);
        const int before = (int) std::lround (60 / bpm * kRate), skip = Engine::latency (kRate) + before, n = samples (bpm); e.transport (bpm, shape->ticks() / (double) Pattern::kBeat * 1 + p.at / (double) Pattern::kBeat - before * bpm / 60 / kRate, true);
        Wave l ((size_t) (skip + n)), r (l.size()); e.render (l.data(), r.data(), skip + n); Take t; t.mid.resize ((size_t) n); t.side.resize ((size_t) n); const float up = dbToGain (kApart) * (who == whole ? dbToGain (out) : 1.f);
        for (int i = 0; i < n; ++i) { t.mid[(size_t) i] = .5f * up * (l[(size_t) (skip + i)] + r[(size_t) (skip + i)]); t.side[(size_t) i] = .5f * up * (l[(size_t) (skip + i)] - r[(size_t) (skip + i)]); }
        return t;
    }
};

} // namespace kbb::ears

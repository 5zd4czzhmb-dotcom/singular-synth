// Measures what the ear would call "digital": energy between the harmonics (aliasing, zipper noise), tuning, level of each block.
// Limits apply up to F5, the range these sounds are played in.
//   singular_quality            -> table on stdout, exit code 1 when a limit is exceeded
#include "singular/Engine.h"
#include "../src/Wavetable.h"
#include <cstdio>
#include <functional>
#include <map>
using namespace singular;
namespace {
constexpr int N = 1 << 16; const double fs = 48000;
struct Patch { std::vector<float> v; Patch() { for (auto& p : paramTable()) v.push_back (p.def); set ({ { "voice.drift", 0 }, { "filter1.on", 0 }, { "env1.sustain", 1 }, { "master.limiter", 0 }, { "voice.velsens", 0 }, { "master.volume", -12 } }); }
    Patch& set (std::map<std::string, float> m) { for (auto& [k, x] : m) { const int i = paramIndex (k); if (i < 0) { std::printf ("unknown %s\n", k.c_str()); std::exit (2); } v[(size_t) i] = x; } return *this; } };
float quality_ = 1;
struct Result { double residue, high, cents, rms; };
/** residue: energy away from multiples of the played note, 20 Hz to 16 kHz, in dB relative to the whole. high: the same from 16 to 20 kHz */
Result measure (const Patch& p, int note, double sub = 1) {
    Engine e; e.prepare (fs); auto v = p.v; v[(size_t) paramIndex ("master.quality")] = quality_; e.loadState (v.data()); std::vector<float> l (512), r (512); for (int i = 0; i < 20; ++i) e.render (l.data(), r.data(), 512); e.noteOn (note, 1); for (int i = 0; i < 30; ++i) e.render (l.data(), r.data(), 512);
    std::vector<float> re (N), im (N, 0.f), b (N); e.render (b.data(), re.data(), N); double rms = 0;
    for (int i = 0; i < N; ++i) { rms += b[(size_t) i] * b[(size_t) i]; const double x = 2 * 3.14159265358979 * i / N; re[(size_t) i] = b[(size_t) i] * (float) (.27105140069342 - .43329793923448 * std::cos (x) + .21812299954311 * std::cos (2 * x) - .06592544638803 * std::cos (3 * x) + .01081174209837 * std::cos (4 * x) - .00077658482522 * std::cos (5 * x) + .00001388721735 * std::cos (6 * x)); }
    fft (re.data(), im.data(), N, false); const double f0 = 440 * std::exp2 ((note - 69) / 12.), d = f0 * sub; double tot = 1e-20, res = 0, hi = 0;
    for (int k = 27; k < N * 20000 / (int) fs; ++k) { const double hz = k * fs / N, q = hz / d, off = std::fabs (q - std::round (q)) * d * N / fs, w = (double) re[(size_t) k] * re[(size_t) k] + (double) im[(size_t) k] * im[(size_t) k]; tot += w; if (off > 9) (hz < 16000 ? res : hi) += w; }
    int c = (int) std::round (f0 * N / fs), bk = c; for (int k = c - 6; k <= c + 6; ++k) if (std::hypot (re[(size_t) k], im[(size_t) k]) > std::hypot (re[(size_t) bk], im[(size_t) bk])) bk = k;
    auto lg = [&] (int k) { return std::log (std::hypot (re[(size_t) k], im[(size_t) k]) + 1e-12); }; const double a = lg (bk - 1), m = lg (bk), z = lg (bk + 1), at = bk + .5 * (a - z) / (a - 2 * m + z);
    return { 10 * std::log10 (res / tot + 1e-15), 10 * std::log10 (hi / tot + 1e-15), 1200 * std::log2 (at * fs / N / f0), 10 * std::log10 (rms / N + 1e-15) };
}
int bad = 0;
void row (const char* name, const Patch& p, double limit, double sub = 1) {
    std::printf ("%-26s", name); double worst = -200, cents = 0;
    for (int n : { 29, 41, 53, 65, 77, 89, 100 }) { const auto r = measure (p, n, sub); if (n < 80) worst = std::max (worst, r.residue); if (sub == 1) cents = std::max (cents, std::fabs (r.cents)); std::printf (" %6.0f/%-4.0f", r.residue, r.high); }
    const bool ok = worst <= limit; if (! ok) ++bad; std::printf ("  %s  limit %.0f  tuning %.2f ct\n", ok ? "ok  " : "HIGH", limit, cents);
}
}
int main (int argc, char**) {
    if (argc > 1) quality_ = 2;                               // any argument: the same table in "Ultra 4x"
    const auto keep = TableBank::shared();                    // one set of tables for every engine below
    std::printf ("inharmonic energy in dB, below / above 16 kHz\n%-26s", "note"); for (const char* n : { "F1", "F2", "F3", "F4", "F5", "F6", "E7" }) std::printf (" %-11s", n); std::puts ("");
    auto P = [] (std::map<std::string, float> m) { Patch p; p.set (m); return p; };
    row ("Sine", P ({ { "osc1.wave", 0 } }), -90); row ("Saw", P ({}), -75); row ("Square", P ({ { "osc1.wave", 2 } }), -75); row ("Triangle", P ({ { "osc1.wave", 3 } }), -90); row ("Pulse 20%", P ({ { "osc1.wave", 4 }, { "osc1.pw", .2f } }), -75);
    row ("Wavetable Wormhole", P ({ { "osc1.wave", 6 }, { "osc1.tableA", 12 }, { "osc1.position", .53f } }), -75); row ("Wavetable Cicada", P ({ { "osc1.wave", 6 }, { "osc1.tableA", 7 }, { "osc1.position", .8f } }), -55);
    for (float a : { .3f, .6f, .9f }) { char n[40]; std::snprintf (n, 40, "Sine PM x3, %.0f%%", a * 100); row (n, P ({ { "osc1.wave", 0 }, { "osc1.source", 5 }, { "osc1.ratio", 3 }, { "osc1.pm", a } }), -70); }
    row ("Sine FM x2, 40%", P ({ { "osc1.wave", 0 }, { "osc1.source", 5 }, { "osc1.ratio", 2 }, { "osc1.fm", .4f } }), -70); row ("Saw PM x2, 50%", P ({ { "osc1.source", 5 }, { "osc1.ratio", 2 }, { "osc1.pm", .5f } }), -50);
    const double sl[] { 0, -58, -52, -52, -37, -54, -57, -41 }; const char* sh[] { "", "Bend", "Squeeze", "Mirror", "Stairs", "Drive", "Asym", "Crush" }; for (int s = 1; s < 8; ++s) { char n[40]; std::snprintf (n, 40, "Saw warp %s", sh[s]); row (n, P ({ { "osc1.shape", (float) s }, { "osc1.shapeamt", .6f } }), sl[s]); }
    row ("Sine fold 60%", P ({ { "osc1.wave", 0 }, { "osc1.fold", .6f } }), -70); row ("Saw fold 60%", P ({ { "osc1.fold", .6f } }), -38);
    row ("Saw hard sync x1.5", P ({ { "osc1.sync", 1 }, { "osc1.source", 5 }, { "osc1.ratio", .5f } }), -55, .5);
    const double dl[] { -60, -56, -45, -62, -57, -58, -48, -38 }; const char* al[] { "Soft", "Hard", "Fold", "Tube", "Asym", "Multi", "Rectify", "Bark" }; for (int s = 0; s < 8; ++s) { char n[40]; std::snprintf (n, 40, "Saw > dist %s 60%%", al[s]); row (n, P ({ { "fx.dist.on", 1 }, { "fx.dist.algo", (float) s }, { "fx.dist.drive", .6f }, { "master.volume", -18 } }), dl[s]); }
    row ("Saw > saturation", P ({ { "fx.sat.on", 1 }, { "fx.sat.drive", .7f } }), -70); row ("Saw > multiband", P ({ { "fx.multi.on", 1 }, { "fx.multi.highdrive", .6f } }), -55);
    row ("Saw > ladder driven", P ({ { "filter1.on", 1 }, { "filter1.type", 12 }, { "filter1.cutoff", 2500 }, { "filter1.drive", .7f }, { "filter1.resonance", .4f } }), -53); row ("Saw > acid driven", P ({ { "filter1.on", 1 }, { "filter1.type", 11 }, { "filter1.cutoff", 1500 }, { "filter1.drive", .7f }, { "filter1.resonance", .5f } }), -55);
    row ("Saw > LP24 driven", P ({ { "filter1.on", 1 }, { "filter1.type", 1 }, { "filter1.cutoff", 3000 }, { "filter1.drive", .7f }, { "filter1.saturation", .5f } }), -55);
    std::printf ("%d above their limit\n", bad); return bad ? 1 : 0;
}

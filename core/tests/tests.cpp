// Engine test-suite: numerical safety, note handling, clicks, tuning, aliasing, filters, sequencer timing, performance.
#include "singular/Engine.h"
#include "../src/Dsp.h"
#include "../src/Wavetable.h"
#include <array>
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <functional>
using namespace singular;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL %s:%d  ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Audio { std::vector<float> l, r;
    float peak (size_t a = 0, size_t b = ~size_t (0)) const { float p = 0; for (size_t i = a; i < std::min (b, l.size()); ++i) p = std::max ({ p, std::fabs (l[i]), std::fabs (r[i]) }); return p; }
    double rms (size_t a = 0, size_t b = ~size_t (0)) const { double e = 0; b = std::min (b, l.size()); for (size_t i = a; i < b; ++i) e += l[i] * l[i] + r[i] * r[i]; return std::sqrt (e / (2.0 * (double) std::max<size_t> (1, b - a))); }
    bool finite() const { for (size_t i = 0; i < l.size(); ++i) if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) return false; return true; } };
static void run (Engine& e, Audio& a, int n, int block = 256) {
    const size_t s = a.l.size(); a.l.resize (s + (size_t) n); a.r.resize (s + (size_t) n);
    for (int i = 0; i < n; i += block) e.render (a.l.data() + s + i, a.r.data() + s + i, std::min (block, n - i));
}
static int P (const char* id) { const int i = paramIndex (id); if (i < 0) { std::printf ("unknown id %s\n", id); ++failures; } return i; }
static void set (Engine& e, const char* id, float v) { e.setParam (P (id), v); }
static void set (Engine& e, const std::string& id, float v) { set (e, id.c_str(), v); }
static std::vector<double> spectrum (const Audio& a, size_t start, int n) {
    std::vector<float> re ((size_t) n), im ((size_t) n, 0.f);
    for (int i = 0; i < n; ++i) { const double w = 2 * 3.141592653589793 * i / n; re[(size_t) i] = a.l[start + (size_t) i] * (float) (.35875 - .48829 * std::cos (w) + .14128 * std::cos (2 * w) - .01168 * std::cos (3 * w)); }
    fft (re.data(), im.data(), n, false);
    std::vector<double> m ((size_t) n / 2); for (int i = 0; i < n / 2; ++i) m[(size_t) i] = std::hypot (re[(size_t) i], im[(size_t) i]); return m;
}
static Rng rng (std::getenv ("SEED") ? (uint32_t) std::atoi (std::getenv ("SEED")) : 99);
static std::vector<float> randomState (float amount = 1) {
    std::vector<float> v; for (int i = 0; i < P_COUNT; ++i) { const auto& p = paramTable()[(size_t) i]; v.push_back (rng.uni() < amount ? toReal (i, rng.uni()) : p.def); }
    for (int m = 0; m < kNumModSlots; ++m) v[(size_t) (P_MOD + m * 3 + 1)] = (float) (rng.next() % (P_MACRO));
    v[(size_t) P ("master.volume")] = 0; v[(size_t) P ("master.limiter")] = 1; v[(size_t) P ("env1.attack")] = .002f; sanitise (v.data()); return v;
}

static void testTable() {
    std::printf ("parameters: %d\n", P_COUNT);
    const auto& t = paramTable();
    for (int i = 0; i < P_COUNT; ++i) {
        const auto& p = t[(size_t) i]; CHECK (! p.id.empty(), "param %d has no id", i); CHECK (paramIndex (p.id) == i, "duplicate id %s", p.id.c_str());
        CHECK (p.def >= p.min && p.def <= p.max, "%s default out of range", p.id.c_str());
        CHECK (std::fabs (toReal (i, toNorm (i, p.def)) - p.def) < 1e-3f * (p.max - p.min) + 1e-5f, "%s norm round trip", p.id.c_str());
    }
}
static void testNotes() {
    Engine e; e.prepare (48000); Audio a; run (e, a, 9600); CHECK (a.peak() < 1e-6f, "not silent at rest: %g", (double) a.peak());
    e.noteOn (60, .9f); run (e, a, 24000); CHECK (a.rms (12000, 30000) > .02, "note is silent"); CHECK (e.activeVoices() == 1, "voices %d", e.activeVoices());
    e.noteOff (60); run (e, a, 48000); CHECK (e.activeVoices() == 0, "voice hangs"); CHECK (a.peak (70000) < 1e-4f, "tail after note off");
    for (int i = 0; i < 40; ++i) e.noteOn (30 + i, 1); run (e, a, 4800); CHECK (e.activeVoices() <= 24, "polyphony"); CHECK (a.finite() && a.peak() <= .97f, "peak %g", (double) a.peak());
    e.allNotesOff(); run (e, a, 48000); CHECK (e.activeVoices() == 0, "all notes off");
    set (e, "voice.mode", 1); e.noteOn (50, 1); run (e, a, 4800); e.noteOn (55, 1); run (e, a, 9600); CHECK (e.activeVoices() == 1, "mono %d", e.activeVoices());
    e.noteOff (55); run (e, a, 9600); CHECK (e.activeVoices() == 1, "mono fallback"); e.noteOff (50); run (e, a, 48000); CHECK (e.activeVoices() == 0, "mono release");
    { std::vector<float> st; for (auto& p : paramTable()) st.push_back (p.def); Engine f; f.prepare (48000); Audio b; f.loadState (st.data()); f.noteOn (60, 1); run (f, b, 9600); CHECK (f.activeVoices() == 1 && b.peak() > .02f, "note played right after a preset change is lost");
      f.loadState (st.data()); f.noteOn (62, 1); f.noteOff (62); run (f, b, 48000); CHECK (f.activeVoices() == 0, "note stuck after a preset change"); }
}
static void testTuning() {
    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        Engine e; e.prepare (sr); set (e, "osc1.wave", WSine); set (e, "voice.drift", 0); set (e, "env1.sustain", 1); e.noteOn (69, 1); Audio a; run (e, a, 90000);
        const auto m = spectrum (a, 20000, 65536); size_t k = 1; for (size_t i = 1; i < m.size() - 1; ++i) if (m[i] > m[k]) k = i;
        const double la = std::log (m[k - 1]), lb = std::log (m[k]), lc = std::log (m[k + 1]), hz = ((double) k + .5 * (la - lc) / (la - 2 * lb + lc)) * sr / 65536;
        CHECK (std::fabs (1200 * std::log2 (hz / 440)) < 1, "A4 = %.3f Hz at %.0f", hz, sr);
    }
}
static void testAliasing() {
    // Anything that is not a harmonic of a high saw must stay far below the fundamental.
    for (const char* mode : { "saw", "sync", "fold" }) {
        Engine e; e.prepare (48000); set (e, "voice.drift", 0); set (e, "env1.sustain", 1); set (e, "master.limiter", 0); set (e, "master.volume", -12);
        const int note = 93; const double f0 = 440 * std::pow (2, (note - 69) / 12.0);
        if (mode[1] == 'y') { set (e, "osc1.source", 1); set (e, "osc1.sync", 1); set (e, "osc1.coarse", 7); set (e, "osc2.on", 1); set (e, "osc2.level", 0); }
        if (mode[0] == 'f') { set (e, "osc1.wave", WSine); set (e, "osc1.fold", .5f); }
        e.noteOn (note, 1); Audio a; run (e, a, 60000); const auto m = spectrum (a, 20000, 32768);
        double top = 0, bad = 0, badHz = 0; const double bin = 48000.0 / 32768;
        for (size_t i = 30; i < m.size(); ++i) { const double hz = (double) i * bin, h = hz / f0, off = std::fabs (h - std::round (h)) * f0; top = std::max (top, m[i]); if (off > 12 && hz < 18000 && m[i] > bad) { bad = m[i]; badHz = hz; } }
        const double db = 20 * std::log10 (bad / top); std::printf ("  aliasing %-5s %.1f dB at %.0f Hz\n", mode, db, badHz); CHECK (db < (mode[0] == 's' && mode[1] == 'a' ? -70 : -38), "%s aliasing %.1f dB", mode, db);
    }
}
static void testFilters() {
    std::vector<float> r (400); auto at = [&] (float hz) { return r[(size_t) std::lround (std::log (hz / 20) / std::log (1000.0) * 399)]; };
    filterResponse (FLP24, 1000, 0, 1, .3f, r.data(), 400); CHECK (std::fabs (at (100)) < .5f, "LP24 passband %g", (double) at (100)); CHECK (std::fabs (at (1000) + 3) < 2, "LP24 cutoff %g", (double) at (1000)); CHECK (at (4000) < -44 && at (4000) > -52, "LP24 slope %g", (double) at (4000));
    filterResponse (FLP12, 1000, 0, 1, .3f, r.data(), 400); CHECK (at (4000) < -20 && at (4000) > -28, "LP12 slope %g", (double) at (4000));
    filterResponse (FLP36, 1000, 0, 1, .3f, r.data(), 400); CHECK (at (4000) < -66, "LP36 slope %g", (double) at (4000));
    filterResponse (FHP24, 1000, 0, 1, .3f, r.data(), 400); CHECK (at (250) < -44 && std::fabs (at (8000)) < 1, "HP24 %g %g", (double) at (250), (double) at (8000));
    filterResponse (FNotch, 1000, .3f, 1, .3f, r.data(), 400); CHECK (at (1000) < -18, "notch %g", (double) at (1000));
    for (int t : { FLadder, FAcid }) for (float hz : { 200.f, 1000.f, 5000.f }) { filterResponse (t, hz, .85f, 1, .3f, r.data(), 400); int k = 0; for (int i = 0; i < 400; ++i) if (r[(size_t) i] > r[(size_t) k]) k = i;
        const double pk = 20 * std::pow (1000.0, k / 399.0); CHECK (std::fabs (std::log2 (pk / hz)) < .2, "type %d resonance at %.0f instead of %.0f", t, pk, (double) hz); }
    for (int t = 0; t < FTypeCount; ++t) for (float hz : { 20.f, 80.f, 1000.f, 20000.f }) for (float q : { 0.f, .5f, 1.f }) { filterResponse (t, hz, q, 1, .5f, r.data(), 400); for (float x : r) if (! std::isfinite (x)) { CHECK (false, "filter %d not finite", t); break; } }
}
static void testCutoffSweep() {
    // 80 Hz -> 20 kHz on every filter type: audible, bounded, and free of zipper steps
    for (int t = 0; t < FTypeCount; ++t) {
        Engine e; e.prepare (48000); set (e, "filter1.type", (float) t); set (e, "filter1.resonance", .6f); set (e, "filter1.cutoff", 80); set (e, "env1.sustain", 1); e.noteOn (40, 1); Audio a; run (e, a, 24000);
        for (int i = 0; i < 200; ++i) { e.setParam (P ("filter1.cutoff"), 80 * std::pow (250.f, (float) i / 199)); run (e, a, 480); }
        CHECK (a.finite() && a.peak() <= .97f, "sweep type %d peak %g", t, (double) a.peak()); CHECK (std::fabs (a.rms (20000, 24000) - a.rms (110000, 118000)) > 1e-3 || a.rms (110000) > .005, "type %d: cutoff has no influence", t);
    }
}
static float worstClick (const Audio& a, size_t from, size_t to) { // largest 2nd difference
    float w = 0; for (size_t i = from + 2; i < std::min (to, a.l.size()); ++i) w = std::max (w, std::fabs (a.l[i] - 2 * a.l[i - 1] + a.l[i - 2])); return w; }
static void testClicks() {
    Engine e; e.prepare (48000); set (e, "osc1.wave", WSine); set (e, "env1.sustain", 1); set (e, "env1.attack", .01f); set (e, "voice.mode", 1); Audio a;
    e.noteOn (45, 1); run (e, a, 9600); const float ref = worstClick (a, 4800, 9600); size_t s = a.l.size();
    e.noteOn (47, 1); run (e, a, 9600); CHECK (worstClick (a, s, s + 2000) < ref * 6 + .002f, "mono retrigger click %g vs %g", (double) worstClick (a, s, s + 2000), (double) ref);
    s = a.l.size(); std::vector<float> st; for (auto& p : paramTable()) st.push_back (p.def); st[(size_t) P ("osc1.wave")] = WSine; e.loadState (st.data()); run (e, a, 9600);
    CHECK (worstClick (a, s, s + 4000) < ref * 6 + .002f, "preset change click %g vs %g", (double) worstClick (a, s, s + 4000), (double) ref); CHECK (a.peak (s + 4000) < 1e-3f, "old preset still sounding");
    set (e, "env1.sustain", 1); e.noteOn (45, 1); run (e, a, 9600);
    for (int f = 0; f < kNumFx; ++f) { s = a.l.size(); e.setParam (fxp (f, 0), 1); run (e, a, 9600); const float on = worstClick (a, s, s + 3000), steady = worstClick (a, s + 6000, s + 9600); s = a.l.size(); e.setParam (fxp (f, 0), 0); run (e, a, 9600); const float off = worstClick (a, s, s + 3000);
        CHECK (on < steady * 3 + ref * 6 + .003f, "fx %d on click %g (steady %g)", f, (double) on, (double) steady); CHECK (off < steady * 3 + ref * 6 + .003f, "fx %d off click %g (steady %g)", f, (double) off, (double) steady); }
}
static void testSequencer() {
    Engine e; e.prepare (48000); set (e, "seq.on", 1); set (e, "osc1.wave", WSine); set (e, "env1.decay", .03f); set (e, "env1.sustain", 0); set (e, "env1.release", .01f); set (e, "voice.mode", 1); set (e, "seq.root", 60);
    e.setTransport (150, true, 0); Audio a; run (e, a, 48000 * 4, 64);
    const double step = 48000 * 60.0 / 150 / 4; int hits = 0; // on-times: silence before, sound after
    for (int k = 0; k < 40; ++k) { const size_t t = (size_t) (k * step) + 63; const float before = t > 200 ? a.peak (t - 100, t - 4) : 0, after = a.peak (t + 20, t + 500); const bool on = k % 4 != 0; if (on) { ++hits; CHECK (after > .05f && before < after * .2f, "step %d late or missing (%g -> %g)", k, (double) before, (double) after); } else CHECK (after < .02f, "step %d should be silent (%g)", k, (double) after); }
    e.setTransport (150, false, 0); run (e, a, 24000); CHECK (e.activeVoices() == 0, "sequencer note hangs after stop");
    { const size_t t = a.l.size(); e.noteOn (60, 1); run (e, a, 9600); CHECK (a.peak (t) > .02f, "keys are mute while the transport is stopped"); e.setTransport (150, true, 0); run (e, a, 9600); e.noteOff (60); e.setTransport (150, false, 0); run (e, a, 48000); CHECK (e.activeVoices() == 0, "key held across start hangs"); }
    set (e, "seq.mode", 1); e.noteOn (36, 1); run (e, a, 48000); CHECK (a.rms (a.l.size() - 48000) > .003, "key-held mode silent"); e.noteOff (36); run (e, a, 48000); CHECK (e.activeVoices() == 0, "key-held mode hangs");
    // slides must keep a single voice; host loops and jumps must not hang notes
    for (int i = 0; i < 16; ++i) { e.setParam (seqp (i, seq::On), 1); e.setParam (seqp (i, seq::Slide), (float) (i & 1)); e.setParam (seqp (i, seq::Pitch), (float) (i % 5)); e.setParam (seqp (i, seq::Time), .3f * (float) ((i % 3) - 1)); }
    // one key, one note: during an audition and while the transport runs, unless the pattern mode is chosen
    {
        Engine k; k.prepare (48000); Audio b; set (k, "seq.on", 1); set (k, "voice.mode", 1);
        auto steps = [&] { int n = 0; for (int i = 0; i < 100; ++i) { run (k, b, 480); n += k.currentStep() >= 0; } return n; };
        k.preview (29, 3, true); run (k, b, 24000); CHECK (k.currentStep() >= 0, "audition plays the pattern"); k.noteOn (36, 1); CHECK (steps() == 0 && k.activeVoices() == 1, "a key pressed during an audition plays the pattern"); k.noteOff (36);
        k.setTransport (148, true, -1); CHECK (steps() > 90, "transport does not run the pattern"); k.noteOn (40, 1); CHECK (steps() == 0 && k.activeVoices() >= 1, "a key pressed during playback plays the pattern"); k.noteOff (40); CHECK (steps() > 90, "the pattern does not resume after the key");
    }
    set (e, "seq.mode", 0); double beat = 0; for (int i = 0; i < 400; ++i) { e.setTransport (170, true, beat); run (e, a, 512); beat += 512.0 / 48000 * 170 / 60; if (i % 90 == 89) beat = rng.uni() * 32; }
    e.setTransport (170, false, 0); run (e, a, 48000); CHECK (e.activeVoices() == 0, "hang after host jumps"); CHECK (a.finite(), "finite");
}
/** the notes a held key (or chord) plays, in order */
static std::vector<int> played (const std::function<void (Engine&)>& setup, std::vector<int> keys, int count, double* beats = nullptr) {
    Engine e; e.prepare (48000); set (e, "seq.on", 1); set (e, "seq.mode", 1); set (e, "voice.mode", 1); for (int i = 0; i < 16; ++i) { e.setParam (seqp (i, seq::On), 1); e.setParam (seqp (i, seq::Pitch), (float) ((i * 3) % 8)); } setup (e);
    Audio a; for (int k : keys) e.noteOn (k, 1); std::vector<int> out; int last = (int) e.noteStarts()[0]; int blocks = 0;
    while ((int) out.size() < count && blocks < 20000) { run (e, a, 64, 64); ++blocks; const int now = (int) e.noteStarts()[0]; for (; last < now; ++last) out.push_back ((int) e.noteStarts()[1 + 2 * (last % 8)]); }
    if (beats) *beats = blocks * 64 / 48000. * 145 / 60; return out;
}
static void testVariations() {
    const auto plain = played ([] (Engine&) {}, { 48 }, 32); for (size_t i = 0; i < 32; ++i) CHECK (plain[i] == 48 + (int) (i % 16 * 3) % 8, "a neutral pattern changed at %d: %d", (int) i, plain[i]);
    double a = 0, b = 0; played ([] (Engine&) {}, { 48 }, 32, &a); played ([] (Engine& e) { set (e, "seq.chance", .5f); }, { 48 }, 32, &b); CHECK (b > a * 1.4, "step chance removes nothing (%g, %g beats)", a, b);
    played ([] (Engine& e) { set (e, "seq.chance", 0); }, { 48 }, 4, &b); CHECK (std::fabs (b - 12) < .2, "only the first step is left at chance 0 (%g beats)", b);
    const auto w1 = played ([] (Engine& e) { set (e, "seq.wander", .6f); set (e, "seq.cycle", 1); }, { 48 }, 64), w2 = played ([] (Engine& e) { set (e, "seq.wander", .6f); set (e, "seq.cycle", 1); set (e, "seq.seed", 7); }, { 48 }, 64);
    int moved = 0, seeds = 0; for (size_t i = 0; i < 32; ++i) { moved += w1[i] != plain[i % 16]; seeds += w1[i] != w2[i]; CHECK (w1[i] == w1[i + 32], "the variation does not repeat after two passes"); CHECK (w1[i] >= 48 && w1[i] < 56, "a varied pitch left the pattern: %d", w1[i]); } CHECK (moved > 6 && seeds > 6, "pitch variation too rare (%d, %d)", moved, seeds);
    played ([] (Engine& e) { set (e, "seq.ratchet", 1); }, { 48 }, 32, &b); CHECK (b < a * .55, "ratchets add no notes (%g, %g beats)", a, b);
    auto arp = [] (int kind, int span) { return played ([=] (Engine& e) { set (e, "seq.arp", (float) kind); set (e, "seq.span", (float) span); for (int i = 0; i < 16; ++i) { e.setParam (seqp (i, seq::Pitch), 0); e.setParam (seqp (i, seq::On), i % 4 != 3); } }, { 55, 48, 52 }, 14); };
    const std::vector<int> up { 48, 52, 55, 60, 64, 67, 48 }, down { 55, 52, 48, 55 }, both { 48, 52, 55, 52, 48 }, order { 55, 48, 52, 55 }; const auto u = arp (1, 2), d = arp (2, 1), ud = arp (3, 1), o = arp (5, 1);
    CHECK (std::equal (up.begin(), up.end(), u.begin()), "arpeggio up"); CHECK (std::equal (down.begin(), down.end(), d.begin()), "arpeggio down"); CHECK (std::equal (both.begin(), both.end(), ud.begin()), "arpeggio up-down"); CHECK (std::equal (order.begin(), order.end(), o.begin()), "arpeggio as played");
    for (int n : arp (4, 1)) CHECK (n == 48 || n == 52 || n == 55, "random arpeggio left the chord: %d", n);
    { Engine e; e.prepare (48000); set (e, "seq.on", 1); set (e, "seq.mode", 1); set (e, "seq.ratchet", 1); set (e, "seq.arp", 4); e.noteOn (48, 1); e.noteOn (55, 1); Audio x; run (e, x, 50000); e.noteOff (48); e.noteOff (55); run (e, x, 60000); CHECK (e.activeVoices() == 0, "a ratchet hangs after the keys are released"); }
}
static void testBlockSizes() {
    auto take = [] (int block) { Engine e; e.prepare (44100); set (e, "fx.delay.on", 1); set (e, "fx.dist.on", 1); e.noteOn (50, .8f); Audio a; run (e, a, 30000, block); return a; };
    const auto a = take (512); for (int b : { 1, 7, 16, 33, 1024, 4096 }) { const auto x = take (b); float d = 0; for (size_t i = 0; i < a.l.size(); ++i) d = std::max (d, std::fabs (a.l[i] - x.l[i])); CHECK (d == 0, "block %d differs by %g", b, (double) d); }
}
static void testOperator() {
    // The built-in FM operator puts its sidebands where the ratio says, and at depth 0 changes nothing.
    auto take = [] (float ratio, float pm) { Engine e; e.prepare (48000); set (e, "osc1.wave", WSine); set (e, "osc1.source", 5); set (e, "osc1.ratio", ratio); set (e, "osc1.pm", pm); set (e, "voice.drift", 0); set (e, "env1.sustain", 1); set (e, "master.volume", -12); set (e, "master.limiter", 0);
        e.noteOn (57, 1); Audio a; run (e, a, 60000); return spectrum (a, 20000, 32768); };
    auto at = [] (const std::vector<double>& m, double hz) { const size_t k = (size_t) std::lround (hz * 32768 / 48000); double v = 0; for (size_t i = k - 3; i <= k + 3; ++i) v = std::max (v, m[i]); return v; };
    const auto dry = take (3, 0), three = take (3, .4f), half = take (2.5f, .4f);
    CHECK (at (dry, 880) < at (dry, 220) * 1e-3, "no sideband without depth");
    CHECK (at (three, 880) > at (three, 220) * .05, "3:1 sideband at 880 Hz (%g of %g)", at (three, 880), at (three, 220));
    CHECK (at (half, 770) > at (half, 220) * .05 && at (half, 440) < at (half, 770) * .05, "2.5:1 sideband at 770 Hz");
}
static void testMeters() {
    auto take = [] (float pan, float spread, float volume) { Engine e; e.prepare (48000); set (e, "osc1.pan", pan); set (e, "osc1.unison", spread > 0 ? 7 : 1); set (e, "osc1.spread", spread); set (e, "osc1.detune", 60); set (e, "env1.sustain", 1); set (e, "master.volume", volume); e.noteOn (45, 1); Audio a; run (e, a, 60000); return std::array<float, 3> { e.correlation(), e.lowCorrelation(), e.gainReduction() }; };
    const auto mono = take (0, 0, -12), wide = take (0, 1, -12), loud = take (0, 0, 12);
    CHECK (mono[0] > .999f && mono[1] > .999f && mono[2] < .05f, "mono sound: %g %g %g", mono[0], mono[1], mono[2]); CHECK (wide[0] < .9f, "wide sound: %g", wide[0]); CHECK (loud[2] > 1.f, "limiter works: %g dB", loud[2]);
}
static void testMacros() {
    for (int m = 0; m < kNumMacros; ++m) {
        auto take = [&] (float v) { Engine e; e.prepare (48000); set (e, "filter1.cutoff", 1500); set (e, "filter1.env", .1f); set (e, "osc1.wave", WTable); set (e, "osc2.on", 1); e.setParam (P_MACRO + m, v); e.noteOn (45, .9f); Audio a; run (e, a, 48000); return a; };
        const auto a = take (0), b = take (1); double d = 0, n = 0; for (size_t i = 0; i < a.l.size(); ++i) { d += (a.l[i] - b.l[i]) * (a.l[i] - b.l[i]); n += a.l[i] * a.l[i]; }
        CHECK (d / n > .02, "macro %d barely changes the sound (%g)", m, d / n); CHECK (b.finite(), "finite");
        int links = 0; for (auto& l : macroLinks()) links += l.macro == m; CHECK (links >= 4, "macro %d has only %d targets", m, links);
    }
}
static void testFuzz (double seconds) {
    const auto t0 = std::chrono::steady_clock::now(); int patches = 0; double worst = 0;
    while (std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() < seconds) {
        const double rates[] { 44100, 48000, 88200, 96000, 192000 }; Engine e; e.prepare (rates[patches % 5]); Audio a;
        for (int k = 0; k < 12; ++k, ++patches) {
            const auto s = randomState (k & 1 ? 1.f : .3f); e.loadState (s.data()); e.setTransport (80 + 120 * rng.uni(), rng.uni() > .5f, -1);
            for (int j = 0; j < 6; ++j) { const int n = 24 + (int) (rng.next() % 70); e.noteOn (n, rng.uni() + .01f); run (e, a, 1500, 1 + (int) (rng.next() % 700)); if (rng.uni() > .3f) e.noteOff (n); const int p = (int) (rng.next() % P_COUNT); e.setParam (p, toReal (p, rng.uni())); }
            set (e, "master.limiter", 1);
            e.allNotesOff(); run (e, a, 500); if (! a.finite()) { CHECK (false, "patch %d not finite", patches); break; } a.l.clear(); a.r.clear();
        }
        (void) worst;
    }
    std::printf ("  %d random patches\n", patches); CHECK (patches > 50, "too few");
}
static void testPerformance() {
    for (int heavy = 0; heavy < 2; ++heavy) {
        Engine e; e.prepare (48000); if (heavy) { for (int o = 0; o < 3; ++o) { e.setParam (oscp (o, osc::On), 1); e.setParam (oscp (o, osc::Wave), WTable); e.setParam (oscp (o, osc::Unison), 5); e.setParam (oscp (o, osc::Position), .4f); } set (e, "filter2.on", 1); for (int f = 0; f < kNumFx; ++f) e.setParam (fxp (f, 0), 1); }
        for (int i = 0; i < 8; ++i) e.noteOn (40 + i * 3, 1); set (e, "env1.sustain", 1); Audio a; run (e, a, 4800); const auto t = std::chrono::steady_clock::now(); run (e, a, 48000 * 3);
        const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / 3 * 100; std::printf ("  %s: %.1f %% of one core (8 voices)\n", heavy ? "15 wavetable phases per voice, 2 filters, 12 effects" : "default patch", cpu); CHECK (cpu < 60, "too slow");
    }
}
// ---------------------------------------------------------------- the three stages after the effects
static Audio stage (const std::function<void (Engine&)>& f, double secs = 4, float bpm = 150, int note = 45) {
    Engine e; e.prepare (48000); set (e, "osc1.wave", WSaw); set (e, "env1.sustain", 1); set (e, "filter1.cutoff", 3000); set (e, "master.limiter", 0); f (e);
    e.setTransport (bpm, true, 0); Audio a; run (e, a, 4800); a.l.clear(); a.r.clear(); e.noteOn (note, .8f); run (e, a, (int) (secs * 48000)); return a;
}
static double level (const Audio& a, size_t from, size_t to) { double s = 0; for (size_t i = from; i < to; ++i) s += a.l[i] * a.l[i]; return std::sqrt (s / (double) (to - from)); }
static double apart (const Audio& a, const Audio& b, size_t from, size_t to) { double s = 0, q = 0; for (size_t i = from; i < to; ++i) { s += (a.l[i] - b.l[i]) * (a.l[i] - b.l[i]); q += a.l[i] * a.l[i]; } return std::sqrt (s / std::max (q, 1e-12)); }
static void testAtmosphere() {
    const char* names[] { "Forest", "Deep", "Organic", "Alien", "Dark", "Mystical", "Chaotic", "Experimental" }; const auto dry = stage ([] (Engine&) {}, 6); std::vector<Audio> wet; std::vector<std::vector<double>> bands;
    for (int c = 0; c < 8; ++c) {
        const auto t0 = std::chrono::steady_clock::now(); wet.push_back (stage ([c] (Engine& e) { set (e, "atmos.on", 1); set (e, "atmos.character", (float) c); set (e, "atmos.mix", 1); }, 6)); const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 6 * 100;
        auto& a = wet.back(); const size_t A = 96000, B = 280000; double m = 0, s = 0, l = 0, r = 0; for (size_t i = A; i < B; ++i) { m += std::pow (a.l[i] + a.r[i], 2); s += std::pow (a.l[i] - a.r[i], 2); l += a.l[i] * a.l[i]; r += a.r[i] * a.r[i]; }
        std::vector<double> b (10, 0.0); for (size_t at = A; at + 16384 < B; at += 16384) { const auto sp = spectrum (a, at, 16384); for (int k = 4; k < 8192; ++k) b[(size_t) std::clamp ((int) (std::log2 (k * 48000. / 16384 / 30)), 0, 9)] += sp[(size_t) k] * sp[(size_t) k]; } double tot = 0; for (double v : b) tot += v; for (double& v : b) v = std::max (-60., 10 * std::log10 (v / tot + 1e-9));
        const double db = 20 * std::log10 (level (a, A, B) / level (dry, A, B)); std::printf ("  %-12s %+5.1f dB, peak %.2f, side %.0f %%, balance %+.1f dB, %.1f %% of a core  |", names[c], db, (double) a.peak(), 100 * std::sqrt (s / (m + s)), 10 * std::log10 (l / r), cpu); for (double v : b) std::printf (" %.0f", v); std::puts ("");
        CHECK (std::fabs (db) < 5 && a.peak() < 2 && a.finite(), "%s: %.1f dB, peak %.2f", names[c], db, (double) a.peak()); CHECK (s < m, "%s collapses in mono", names[c]); CHECK (std::fabs (10 * std::log10 (l / r)) < 3, "%s leans to one side", names[c]);
        for (size_t o = 0; o < bands.size(); ++o) { double d = 0; for (int k = 0; k < 10; ++k) d += std::fabs (bands[o][(size_t) k] - b[(size_t) k]) / 10; CHECK (d > 1, "%s and %s have the same colour (%.1f dB)", names[o], names[c], d); } bands.push_back (b);
    }
    // every control does something, nothing plays without a note, the scene dies away after the last one, and mix 0 is the original
    const auto same = [] (Engine& e) { set (e, "atmos.on", 1); set (e, "atmos.mix", 1); set (e, "atmos.character", 5); }; const auto ref = stage (same, 4);
    for (const char* id : { "intensity", "movement", "density", "texture", "space", "darkness", "organic", "width", "speed", "harmonic", "granular", "reverb", "depth", "keep" }) { const auto x = stage ([&] (Engine& e) { same (e); set (e, std::string ("atmos.") + id, id == std::string ("keep") ? 300 : e.getParam (P ((std::string ("atmos.") + id).c_str())) > .5f ? 0 : 1); }, 4); const double d = apart (ref, x, 48000, 190000); CHECK (d > .08, "atmos.%s does nothing (%.3f)", id, d); }
    CHECK (apart (ref, stage (same, 4), 0, 190000) < 1e-6, "the scene does not render the same way twice");
    CHECK (apart (dry, stage ([] (Engine& e) { set (e, "atmos.on", 1); set (e, "atmos.mix", 0); }, 4), 0, 190000) < .02, "mix 0 is not the original");
    { Engine e; e.prepare (48000); same (e); Audio a; run (e, a, 48000 * 2); CHECK (a.peak() < 1e-6f, "sound without a note"); e.noteOn (45, 1); run (e, a, 48000 * 2); e.noteOff (45); run (e, a, 48000); const float tail = a.peak (48000 * 45 / 10, 48000 * 5); CHECK (tail > .002f, "no tail"); run (e, a, 48000 * 40); CHECK (a.peak (48000 * 44) < 1e-3f, "the scene never ends: %g", (double) a.peak (48000 * 44)); }
}
static void testStages() {
    { std::vector<float> c (2 * 512); for (int i = 0; i < 512; ++i) { c[(size_t) i] = std::sin (kTwoPi * (float) i / 512); c[(size_t) (512 + i)] = .25f * c[(size_t) i]; }       // user tables: levelled frame by frame, or as recorded
      for (bool keep : { false, true }) { const auto w = tableFromFrames (c.data(), 2, 512, keep); const Wavetable* u[6] { w.get() }; std::vector<float> a (64), b (64); tablePreview (16, 0, u, a.data(), 64); tablePreview (16, 1, u, b.data(), 64); const float r = b[16] / a[16]; CHECK (std::fabs (r - (keep ? .25f : 1.f)) < .02f, "frame levels, keep %d: %.2f", keep, r); } }
    const auto dry = stage ([] (Engine&) {});
    // Psychedelic Engine
    std::vector<Audio> wet;
    for (int c = 0; c < 6; ++c) {
        wet.push_back (stage ([c] (Engine& e) { set (e, "psy.on", 1); set (e, "psy.character", (float) c); set (e, "psy.mix", 1); set (e, "psy.intensity", 1); set (e, "psy.motion", 1); }));
        const double db = 20 * std::log10 (level (wet.back(), 24000, 190000) / level (dry, 24000, 190000)), d = apart (dry, wet.back(), 24000, 190000); float pk = 0; for (float x : wet.back().l) pk = std::max (pk, std::fabs (x));
        std::printf ("  psy %d: %+.1f dB, change %.2f, peak %.2f\n", c, db, d, pk);
        CHECK (std::fabs (db) < 4 && d > .5 && pk < 3, "character %d: %.1f dB, change %.2f, peak %.2f", c, db, d, pk);
        for (int o = 0; o < c; ++o) CHECK (apart (wet[(size_t) o], wet.back(), 24000, 190000) > .4, "characters %d and %d sound alike", o, c);
    }
    CHECK (apart (dry, stage ([] (Engine& e) { set (e, "psy.on", 1); set (e, "psy.mix", 0); }), 0, 190000) < 1e-3, "psy mix 0 is not the original");
    CHECK (apart (wet[4], stage ([] (Engine& e) { set (e, "psy.on", 1); set (e, "psy.character", 4); set (e, "psy.mix", 1); set (e, "psy.intensity", 1); set (e, "psy.motion", 1); }), 0, 190000) < 1e-6, "psy does not render the same way twice");
    // Time & Volume: 150 BPM, one bar = 76800 samples, one cell = 2400
    CHECK (apart (dry, stage ([] (Engine& e) { set (e, "warp.on", 1); }), 0, 190000) < 1e-3, "a flat pattern changes the sound");
    const auto pitched = [] (Engine& e) { set (e, "env3.decay", 3); set (e, "voice.pitchenv", 24); };
    const auto moving = stage (pitched), still = stage ([&] (Engine& e) { pitched (e); set (e, "warp.on", 1); set (e, "warp.smooth", .001f); for (int c = 0; c < 32; ++c) { const std::string n = std::to_string (c + 1); set (e, "warp.t" + n, (float) (c % 4)); set (e, "warp.u" + n, (float) (c % 4)); } });
    { double s = 0, q = 0; const size_t a = 76800 - 4800 + 2400 * 4 + 63; for (size_t i = 300; i < 2200; ++i) { s += std::pow (still.l[a + i] - still.l[a + i + 2400], 2); q += std::pow (still.l[a + i], 2); } CHECK (std::sqrt (s / q) < .02, "stutter does not repeat: %.3f", std::sqrt (s / q)); CHECK (apart (moving, still, 80000, 150000) > .3, "stutter changes nothing"); }
    { const auto gate = stage ([] (Engine& e) { set (e, "warp.on", 1); for (int c = 0; c < 32; c += 2) for (const char* k : { "warp.v", "warp.w" }) set (e, k + std::to_string (c + 1), 0); });
      const size_t a = 76800 - 4800 + 63; const double shut = level (gate, a + 1200, a + 2300), open = level (gate, a + 3600, a + 4700); CHECK (shut < .02 * open, "gate leaks: %.4f against %.4f", shut, open); }
    { Audio s = stage ([] (Engine& e) { set (e, "warp.on", 1); set (e, "warp.mode", 1); for (int c = 0; c < 32; ++c) { set (e, "warp.t" + std::to_string (c + 1), c * .5f); set (e, "warp.u" + std::to_string (c + 1), (c + 1) * .5f); } }); CHECK (level (s, 24000, 190000) > .4 * level (dry, 24000, 190000), "time stretch loses the sound"); }
    // Random Triggers: heard exactly where the timeline announces them
    for (int kind = 0; kind < 12; ++kind) {
        const auto setup = [kind] (Engine& e) { set (e, "trig.on", 1); for (int s = 1; s <= 6; ++s) set (e, "trig" + std::to_string (s) + ".on", s == 1); set (e, "trig1.effect", (float) kind); set (e, "trig1.every", 1); set (e, "trig1.probability", 1); set (e, "trig1.intensity", 1); set (e, "trig1.duration", 1); set (e, "trig1.randomness", 0); };
        const auto a = stage (setup, 6); const auto d = stage ([] (Engine&) {}, 6); Engine e; setup (e); std::vector<float> v (P_COUNT); for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = e.getParam (i);
        float ev[40]; const int n = triggerPreview (v.data(), 0, 0, 15, ev, 10); CHECK (n == 3, "%d events announced instead of 3", n);
        const size_t at = (size_t) (ev[0] * 19200) - 4800 + 63; const double in = apart (d, a, at + 200, at + 19000), out = apart (d, a, 9600, at - 100), after = apart (d, a, at + 19200 + 800, at + 38000); float pk = 0; for (float x : a.l) pk = std::max (pk, std::fabs (x));
        CHECK (in > .1 && out < 1e-3 && after < 2e-2 && pk < 3, "effect %d: inside %.3f, before %.4f, after %.4f, peak %.2f", kind, in, out, after, pk);
    }
    { int fired = 0, all = 0; std::vector<float> v (P_COUNT); for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = paramTable()[(size_t) i].def; const int k = P_TRIG + trig::Slots; v[(size_t) (k + trig::Every)] = 0; v[(size_t) (k + trig::Probability)] = .3f; v[(size_t) (k + trig::Duration)] = .25f;
      for (int b = 1; b < 2000; b += 50) { float ev[400]; const int n = triggerPreview (v.data(), 0, b, b + 49.5, ev, 100); for (int i = 0; i < n; ++i) { ++all; fired += ev[i * 4 + 3] > .5f; } } const double share = (double) fired / all; CHECK (std::fabs (share - .3) < .05, "probability .3 gives %.2f", share); }
}

static void testSteady() {                                        // version 3.2: macros without the jump in level, and older projects as they were
    const auto take = [] (const char* macro, float v, float steady, float quality = 1, float trim = 0) { return stage ([&] (Engine& e) { set (e, "filter1.cutoff", 1500); set (e, "env1.sustain", .7f); set (e, "master.volume", -18); set (e, "macro.steady", steady); set (e, "master.quality", quality); set (e, std::string ("macro.") + macro, v); set (e, std::string ("trim.") + macro, trim); }, 2); };
    const auto db = [] (const Audio& a, const Audio& b) { return 20 * std::log10 (level (a, 24000, 90000) / level (b, 24000, 90000)); };
    for (const char* m : { "aggression", "acid", "darkness" }) {
        const auto rest = take (m, 0, 1), off = take (m, 0, 0), full = take (m, 1, 1), loud = take (m, 1, 0); const double now = db (full, rest), was = db (loud, off);
        CHECK (apart (rest, off, 0, 90000) == 0, "%s at rest: the correction changes nothing", m); CHECK (std::fabs (now) < 4.5 && std::fabs (now) < std::fabs (was) + 1, "%s at its maximum: %+.1f dB, without the correction %+.1f", m, now, was);
        CHECK (worstClick (full, 24000, 90000) < 1.5f * worstClick (loud, 24000, 90000) + .02f, "%s: no new clicks", m); CHECK (full.finite(), "finite");
    }
    CHECK (std::fabs (db (take ("chaos", 1, 1, 1, -6), take ("chaos", 1, 1)) + 6) < .7, "a trim of -6 dB is 6 dB at the maximum"); CHECK (apart (take ("chaos", 1, 0, 1, -6), take ("chaos", 1, 0), 0, 90000) == 0, "and nothing in an older project");
    const auto two = take ("acid", 0, 0, 1), four = take ("acid", 0, 0, 2); CHECK (std::fabs (db (four, two)) < .3 && apart (four, two, 24000, 90000) > 0, "Ultra 4x keeps the level: %.2f dB", db (four, two));
}

int main (int argc, char** argv) {
    const std::string only = argc > 1 ? argv[1] : "";
    const std::pair<const char*, std::function<void()>> all[] { { "table", testTable }, { "notes", testNotes }, { "tuning", testTuning }, { "aliasing", testAliasing }, { "filters", testFilters }, { "sweep", testCutoffSweep }, { "clicks", testClicks },
        { "sequencer", testSequencer }, { "variations", testVariations }, { "blocks", testBlockSizes }, { "operator", testOperator }, { "meters", testMeters }, { "macros", testMacros }, { "steady", testSteady }, { "stages", testStages }, { "atmosphere", testAtmosphere }, { "fuzz", [] { testFuzz (20); } }, { "performance", testPerformance } };
    for (auto& [n, f] : all) if (only.empty() || only == n) { std::printf ("[%s]\n", n); f(); }
    std::printf ("%d checks, %d failures\n", checks, failures); return failures ? 1 : 0;
}

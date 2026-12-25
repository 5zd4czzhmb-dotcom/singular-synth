// Engine test-suite: numerical safety, note handling, clicks, tuning, aliasing, filters, sequencer timing, performance.
#include "singular/Engine.h"
#include "../src/Dsp.h"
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
int main (int argc, char** argv) {
    const std::string only = argc > 1 ? argv[1] : "";
    const std::pair<const char*, std::function<void()>> all[] { { "table", testTable }, { "notes", testNotes }, { "tuning", testTuning }, { "aliasing", testAliasing }, { "filters", testFilters }, { "sweep", testCutoffSweep }, { "clicks", testClicks },
        { "sequencer", testSequencer }, { "blocks", testBlockSizes }, { "operator", testOperator }, { "meters", testMeters }, { "macros", testMacros }, { "fuzz", [] { testFuzz (20); } }, { "performance", testPerformance } };
    for (auto& [n, f] : all) if (only.empty() || only == n) { std::printf ("[%s]\n", n); f(); }
    std::printf ("%d checks, %d failures\n", checks, failures); return failures ? 1 : 0;
}

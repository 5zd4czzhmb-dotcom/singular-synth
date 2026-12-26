// Tests of the engine alone. Each one measures the sound that comes out.
#include "kbb/Engine.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <numbers>
#include <random>
using namespace kbb;

static long allocations = 0;
void* operator new (std::size_t n) { ++allocations; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

static int failures = 0;
template <typename... A> static void check (bool ok, const char* format, A... a) { if (! ok) ++failures; std::printf (ok ? "ok   " : "FAIL "); if constexpr (sizeof... (a) == 0) std::printf ("%s", format); else std::printf (format, a...); std::printf ("\n"); }
using Audio = std::vector<float>;
static Audio play (Engine& e, int n, int block = 256) { Audio l ((size_t) n), r ((size_t) n); for (int i = 0; i < n; i += block) e.render (&l[(size_t) i], &r[(size_t) i], std::min (block, n - i)); return l; }
static float peak (const Audio& x, size_t from = 0, size_t to = ~size_t {}) { float p = 0; for (size_t i = from; i < std::min (to, x.size()); ++i) p = std::max (p, std::abs (x[i])); return p; }
static double pitch (const Audio& x, double sr, size_t from, size_t to) {
    double first = -1, last = 0; int n = 0; for (size_t i = from + 1; i < std::min (to, x.size()); ++i) if (x[i - 1] < 0 && x[i] >= 0) { last = (double) i - 1 + x[i - 1] / (double) (x[i - 1] - x[i]); if (first < 0) first = last; else ++n; }
    return n ? n * sr / (last - first) : 0;
}
static double level (const Audio& x, double hz, double sr, size_t from, size_t n) {      // amplitude of one partial, very low leakage
    double re = 0, im = 0, total = 0; for (size_t i = 0; i < n; ++i) { const double t = 2 * std::numbers::pi * (double) i / (double) n, w = .35875 - .48829 * std::cos (t) + .14128 * std::cos (2 * t) - .01168 * std::cos (3 * t), a = 2 * std::numbers::pi * hz * (double) i / sr; re += w * x[from + i] * std::cos (a); im += w * x[from + i] * std::sin (a); total += w; } return 2 * std::hypot (re, im) / total;
}
static void plainKick (Engine& e) { for (int i : { K_PUNCH, K_CLICK, K_DRIVE, K_SUB }) e.setParam (i, 0); e.setParam (K_LOWPASS, 20000); e.setParam (K_SUSTAIN, 1); e.setParam (K_LEVEL, -6); }
static void plainBass (Engine& e) { for (int i : { B_SUB, B_FM, B_FENV, B_DRIVE, B_RES, B_PENV }) e.setParam (i, 0); e.setParam (B_CUTOFF, 18000); e.setParam (B_SUSTAIN, 1); e.setParam (B_LEVEL, -6); }
static void settle (Engine& e) { play (e, 4096); }

static void kickTests() {
    for (double sr : { 44100., 48000., 96000. }) {
        Engine e; e.prepare (sr); plainKick (e); e.setParam (K_END, 50); e.setParam (K_SWEEP, 60); e.setParam (K_TAIL, 600); settle (e); e.noteOn (60, 1); const auto x = play (e, (int) sr);
        const double hz = pitch (x, sr, (size_t) (.08 * sr), (size_t) (.58 * sr)); check (std::abs (hz - 50) < .1, "kick ends on 50 Hz at %.0f Hz: %.3f", sr, hz);
        check (peak (x, (size_t) ((.6 + .035) * sr) + (size_t) Engine::latency (sr) + 40) < 1e-4f, "kick is over when tail and release are over");
    }
    Engine e; plainKick (e); e.setParam (K_START, 1000); e.setParam (K_END, 100); e.setParam (K_SWEEP, 400); e.setParam (K_CURVE, 0); e.setParam (K_TAIL, 600); settle (e); e.noteOn (60, 1); const auto x = play (e, 48000);
    const size_t mid = 9600 + (size_t) Engine::latency (48000); const double hz = pitch (x, 48000, mid - 480, mid + 480); check (std::abs (hz - 316.2) < 8, "even sweep: half way in octaves after half the time (316 Hz): %.1f", hz);
    e.noteOn (72, 1); const auto up = play (e, 48000); check (std::abs (pitch (up, 48000, 21000, 28000) - 200) < .5, "the key an octave up plays the kick an octave up");
    { Engine a; settle (a); a.noteOn (60, 1); auto one = play (a, 24000); a.noteOn (60, 1); auto two = play (a, 24000); float worst = 0; for (size_t i = 0; i < one.size(); ++i) worst = std::max (worst, std::abs (one[i] - two[i])); check (worst < 1e-4f, "every hit is the same: %g", (double) worst); }
}

static void bassTests() {
    const char* names[] { "sine", "triangle", "saw", "square" };
    for (int w = 0; w < 4; ++w) for (int note : { 24, 29, 41 }) {
        Engine e; plainBass (e); e.setParam (B_WAVE, (float) w); settle (e); e.noteOn (note, 1); const auto x = play (e, 72000); const double hz = pitch (x, 48000, 12000, 72000), want = 440 * std::exp2 ((note - 69) / 12.);
        check (std::abs (1200 * std::log2 (hz / want)) < 1, "%s, note %d in tune: %.2f Hz", names[w], note, hz);
    }
    for (int w = 1; w < 4; ++w) {       // a very high note, far above any bass: anything that is not a harmonic is folding
        Engine e; plainBass (e); e.setParam (B_WAVE, (float) w); e.setParam (B_PITCH, 24); e.setParam (B_FINE, 37); settle (e); e.noteOn (59, .5f); const auto x = play (e, 60000); const double f = 440 * std::exp2 ((59 + 24 + .37 - 69) / 12); double worst = 0;
        for (double hz = 100; hz < 18000; hz += 23.7) { const double near = hz / f - std::round (hz / f); if (std::abs (near * f) > 25) worst = std::max (worst, level (x, hz, 48000, 9000, 48000)); }
        const double db = 20 * std::log10 (worst / level (x, f, 48000, 9000, 48000)); check (db < -70, "%s without folding at %.0f Hz: %.1f dB", names[w], f, db);
    }
    { Engine e; plainBass (e); e.setParam (B_WAVE, 3); e.setParam (B_CUTOFF, 200); settle (e); e.noteOn (45, 1); const auto x = play (e, 60000); const double a = level (x, 110, 48000, 9000, 48000), b = level (x, 990, 48000, 9000, 48000); Engine o; plainBass (o); o.setParam (B_WAVE, 3); settle (o); o.noteOn (45, 1); const auto y = play (o, 60000);
      const double cut = 20 * std::log10 (b / a) - 20 * std::log10 (level (y, 990, 48000, 9000, 48000) / level (y, 110, 48000, 9000, 48000)); check (cut < -45 && cut > -60, "filter: 990 Hz lowered by %.1f dB more than 110 Hz with a 200 Hz cutoff", -cut); }
    { Engine e; plainBass (e); settle (e); e.noteOn (29, 1); play (e, 12000); e.noteOff (29); const auto x = play (e, 12000); check (peak (x, 2400) < 1e-4f, "bass stops after its release"); }
}

/** The seven generators, and what the shaping does to them. */
static void typeTests() {
    const char* names[] { "Psy", "Analog", "FM", "Wavetable", "Distorted", "Organic", "Sub" }; std::vector<Audio> all;
    for (int t = 0; t < 7; ++t) {
        const auto make = [&] (int note, float velocity) { Engine e; plainBass (e); e.setParam (B_TYPE, (float) t); if (note > 50) { e.setParam (B_PITCH, t == 1 || t == 4 ? 0.f : 24.f); e.setParam (B_FINE, 37); } settle (e); e.noteOn (note, velocity); return play (e, 72000); };
        const auto x = make (33, 1); double in = 0, out = 0; for (int h = 1; h < 12; ++h) { in += std::pow (level (x, 55. * h, 48000, 14400, 48000), 2); out += std::pow (level (x, 55. * h + 27.5, 48000, 14400, 48000), 2); } const double around = std::max (level (x, 55 * std::exp2 (1 / 6.), 48000, 14400, 48000), level (x, 55 * std::exp2 (-1 / 6.), 48000, 14400, 48000)) / level (x, 55, 48000, 14400, 48000);
        check (10 * std::log10 (out / in) < -30 && around < .1 && peak (x) > .1f && peak (x) < 1, "%s: A1 in tune, %.0f dB between the harmonics, peak %.2f", names[t], 10 * std::log10 (out / in), (double) peak (x)); all.push_back (x);
        if (t == 5) continue;                                           // Organic breathes: there is noise in it on purpose
        const auto y = make (59, .5f); const double f = 440 * std::exp2 ((59 + (t == 1 || t == 4 ? 0 : 24) + .37 - 69) / 12); double worst = 0; for (double hz = 100; hz < (t == 1 ? 9 * f : 18000); hz += 23.7) { const double near = hz / f - std::round (hz / f); if (std::abs (near * f) > (t == 1 ? 40 : 25)) worst = std::max (worst, level (y, hz, 48000, 9000, 48000)); }
        const double db = 20 * std::log10 (worst / (t == 1 ? .5 * peak (y) : level (y, f, 48000, 9000, 48000))); check (db < -50, "%s without folding at %.0f Hz: %.1f dB", names[t], f, db);
    }
    double closest = 1e9; for (size_t a = 0; a < all.size(); ++a) for (size_t b = a + 1; b < all.size(); ++b) { double d = 0; for (int h = 1; h <= 12; ++h) { const auto db = [&] (const Audio& x) { return std::max (-60., 20 * std::log10 (level (x, 55. * h, 48000, 14400, 24000) / level (x, 55, 48000, 14400, 24000) + 1e-9)); }; d = std::max (d, std::abs (db (all[a]) - db (all[b]))); } if (d < 6) std::printf ("     %s and %s: %.1f dB\n", names[a], names[b], d); closest = std::min (closest, d); } check (closest > 4, "every two types have different harmonics, by at least %.1f dB", closest);
    { Engine e; plainBass (e); e.setParam (B_TYPE, 6); e.setParam (B_GLIDE, 120); settle (e); e.noteOn (33, 1); play (e, 24000); e.noteOn (45, 1); const auto x = play (e, 48000); const double early = pitch (x, 48000, 700, 2400), late = pitch (x, 48000, 24000, 48000); check (early > 57 && early < 100 && std::abs (late - 110) < .1, "glide: from 55 Hz through %.0f Hz to %.2f Hz", early, late); }
    { Engine e; plainBass (e); e.setParam (B_WIDTH, 1); e.setParam (B_MONO, 150); settle (e); e.noteOn (33, 1); std::vector<float> l (48000), r (48000); e.render (l.data(), r.data(), 48000); Audio side, sum; for (size_t i = 0; i < l.size(); ++i) { side.push_back (l[i] - r[i]); sum.push_back (l[i] + r[i]); }
      Engine o; plainBass (o); settle (o); o.noteOn (33, 1); const auto m = play (o, 48000); float worst = 0; for (size_t i = 0; i < m.size(); ++i) worst = std::max (worst, std::abs (sum[i] / 2 - m[i])); const double deep = 20 * std::log10 (level (side, 55, 48000, 9600, 36000) / level (sum, 55, 48000, 9600, 36000)), high = 20 * std::log10 (level (side, 660, 48000, 9600, 36000) / level (sum, 660, 48000, 9600, 36000));
      check (worst < .002f, "width leaves the mono sum as it was: %g apart", (double) worst); check (high > -8 && deep < -10, "width acts at 660 Hz (%.1f dB) more than at 55 Hz (%.1f dB)", high, deep); }
    { Engine e; plainKick (e); e.setParam (K_HIGHPASS, 200); settle (e); e.noteOn (60, 1); const auto x = play (e, 24000); Engine o; plainKick (o); settle (o); o.noteOn (60, 1); const auto y = play (o, 24000); const double db = 20 * std::log10 (level (x, 49, 48000, 4800, 4800) / level (y, 49, 48000, 4800, 4800)); check (db < -20 && db > -28, "kick high pass at 200 Hz: 49 Hz lowered by %.1f dB", -db); }
}

static float roughest (const Audio& x);
static SamplePtr tone (double hz, double seconds, double rate, bool dying = true) { Audio x; for (int i = 0; i < seconds * rate; ++i) { const double t = i / rate; x.push_back ((float) ((std::sin (2 * std::numbers::pi * hz * t) + .3 * std::sin (6 * std::numbers::pi * hz * t)) * (dying ? std::exp (-4 * t) : 1))); } const float* one = x.data(); return Sample::make (&one, 1, (long) x.size(), rate); }
static void onlySample (Engine& e) { plainKick (e); e.setParam (KS_SYNTH, 0); e.setParam (KS_LEVEL, 1); }
static void sampleTests() {
    for (double rate : { 22050., 44100., 96000. }) { Engine e; onlySample (e); e.setSample (Engine::kickSample, tone (100, .6, rate, false)); settle (e); e.noteOn (60, 1); const auto x = play (e, 48000); const double hz = pitch (x, 48000, 2400, 24000); check (std::abs (hz - 100) < .05 && peak (x, 0, 24000) > .3f && peak (x, 29400) < 1e-4f, "kick sample at %.0f Hz: 100 Hz comes out at %.2f Hz, and lasts as long as the file", rate, hz); }
    { Engine e; onlySample (e); e.setSample (Engine::kickSample, tone (100, .6, 44100, false)); e.setParam (KS_TUNE, 12); settle (e); e.noteOn (60, 1); const auto x = play (e, 48000); check (std::abs (pitch (x, 48000, 2400, 12000) - 200) < .1 && peak (x, 14900) < 1e-4f, "an octave up: %.2f Hz, half as long", pitch (x, 48000, 2400, 12000)); }
    for (float longer : { .5f, 1.5f, 2.f }) { Engine e; onlySample (e); e.setSample (Engine::kickSample, tone (55, .5, 44100, false)); e.setParam (KS_STRETCH, longer); settle (e); e.noteOn (60, 1); const auto x = play (e, 72000); const size_t end = (size_t) (24000 * longer); const double hz = pitch (x, 48000, 2000, end - 1500); float least = 9; for (size_t i = 2400; i + 3400 < end; i += 900) least = std::min (least, peak (x, i, i + 900));
      check (std::abs (hz - 55) < 1.2 && peak (x, end + 700) < 1e-4f && least > .7f * peak (x), "stretched %.1f times: still %.1f Hz, level never under %.0f %%", (double) longer, hz, (double) (100 * least / peak (x))); }
    { const auto take = [] (bool back) { Engine e; onlySample (e); e.setSample (Engine::kickSample, tone (100, .5, 48000)); e.setParam (KS_REVERSE, back); settle (e); e.noteOn (60, 1); return play (e, 26000); }; const auto a = take (false), b = take (true); check (peak (a, 0, 4000) > 2.5f * peak (a, 20000, 24000) && peak (b, 20000, 24000) > 2.5f * peak (b, 0, 4000), "reverse: the loud end comes last"); }
    { Engine e; onlySample (e); e.setSample (Engine::kickSample, tone (100, 1, 48000, false)); e.setParam (KS_START, .25f); e.setParam (KS_END, .5f); settle (e); e.noteOn (60, 1); const auto x = play (e, 30000); check (peak (x, 0, 11000) > .3f && peak (x, 12200) < 1e-4f, "start and end keep a quarter of the file"); }
    { Engine e; plainBass (e); e.setSample (Engine::bassSample, tone (110, .5, 44100, false)); e.setParam (B_TYPE, 7); e.setParam (BS_KEY, 45); e.setParam (BS_LOOP, 1); settle (e); e.noteOn (33, 1); const auto x = play (e, 144000); check (std::abs (pitch (x, 48000, 4800, 40000) - 55) < .2 && peak (x, 130000) > .2f, "bass sample recorded on A2, played on A1: %.2f Hz, and looped", pitch (x, 48000, 4800, 40000)); const float seams = roughest (play (e, 144000)); check (seams < .05f, "no click where the loop closes: %.4f", (double) seams); }
    { bool ok = true; for (int note : { 24, 33, 41, 52, 60 }) { const int found = detectNote (*tone (440 * std::exp2 ((note - 69) / 12.), .8, 44100), -1); ok = ok && found == note; if (found != note) std::printf ("     %d heard as %d\n", note, found); } check (ok, "the key of a sound is recognised"); }
    { std::mt19937 dice (2); Audio x; for (int i = 0; i < 30000; ++i) x.push_back ((float) (dice() % 2001) / 1000 - 1); const float* one = x.data(); check (detectNote (*Sample::make (&one, 1, 30000, 44100), -7) == -7, "noise has no key"); Audio zero (3000); one = zero.data(); check (Sample::make (&one, 1, 3000, 44100) == nullptr && Sample::make (&one, 1, 3, 44100) == nullptr, "silent and empty files are refused"); }
    { Engine e; onlySample (e); std::weak_ptr<const Sample> old; { auto s = tone (60, .4, 44100, false); old = s; e.setSample (Engine::kickSample, std::move (s)); } settle (e); e.noteOn (60, 1); Audio all = play (e, 9000); e.setSample (Engine::kickSample, tone (60, .4, 44100, false)); const bool alive = ! old.expired(); Audio l (512), r (512); const long before = allocations; e.render (l.data(), r.data(), 512); const bool calm = allocations == before; settle (e); e.setSample (Engine::kickSample, {}); check (alive && old.expired() && calm, "a sound is replaced while it plays: kept as long as it is heard, freed afterwards, nothing allocated"); check (roughest (l) < .02f, "without a click: %.4f", (double) roughest (l)); }
}

static float roughest (const Audio& x) { float m = 0; for (size_t i = 3; i < x.size(); ++i) m = std::max (m, std::abs (x[i] - 3 * x[i - 1] + 3 * x[i - 2] - x[i - 3])); return m; }
static void clickTests() {
    { Engine e; plainBass (e); e.setParam (B_WAVE, 0); e.setParam (B_ATTACK, 5); settle (e); e.noteOn (36, 1); const float calm = roughest (play (e, 9600)); float worst = 0; for (int k = 0; k < 40; ++k) { e.noteOn (30 + k % 9, 1); worst = std::max (worst, roughest (play (e, 1000 + 37 * k))); } check (worst < .004f, "a bass note cut by the next one does not click: %.5f (one note alone %.5f)", (double) worst, (double) calm); }
    { Engine e; plainKick (e); e.setParam (K_START, 100); e.setParam (K_END, 60); e.setParam (K_ATTACK, 5); settle (e); float worst = 0; for (int k = 0; k < 40; ++k) { e.noteOn (60, 1); worst = std::max (worst, roughest (play (e, 1500 + 61 * k))); } check (worst < .004f, "a kick cut by the next one does not click: %.5f", (double) worst); }
    { Engine e; plainBass (e); e.setParam (B_WAVE, 0); settle (e); e.noteOn (36, 1); play (e, 9600); float worst = 0; std::mt19937 dice (3); for (int k = 0; k < 80; ++k) { const int i = std::array { B_CUTOFF, B_RES, B_LEVEL, B_BODY, B_BRIGHT, B_WARM, B_WIDTH, B_PAN, B_MONO, B_SAT, B_PUNCH, B_POLARITY, B_DRIVE, M_LEVEL, X_FREQ, X_BOOST, X_PHASE, M_LIMIT, B_FDRIVE }[(size_t) (k % 19)]; e.setParam (i, toReal (i, (float) (dice() % 1000) / (i == B_DRIVE || i == B_SAT ? 3000 : 1000))); const float now = roughest (play (e, 960)); if (now > .015f) std::printf ("     %s %.4f\n", std::string (paramTable()[(size_t) i].id).c_str(), (double) now); worst = std::max (worst, now); } check (worst < .02f, "knobs turned at random while a note plays do not click: %.5f", (double) worst); }
}

static std::vector<int> onsets (const std::vector<std::pair<long, GrooveEvent>>& all, GrooveEvent::Kind k) { std::vector<int> v; for (auto& [at, e] : all) if (e.kind == k) v.push_back ((int) at); return v; }
static void grooveTests() {
    std::array<GrooveEvent, Sequencer::kMax> out {}; const int perBeat[] { 0, 1, 3, 2, 2 };
    for (double bpm : { 138., 145.37, 200. }) for (int pattern = 1; pattern <= 4; ++pattern) for (int block : { 1, 64, 441, 1024 }) {
        const double sr = 44100, step = bpm / 60 / sr; Sequencer g; std::vector<std::pair<long, GrooveEvent>> all; const long total = (long) (32 / step) - 8;
        std::mt19937 dice (9); for (long at = 0; at < total; at += block) { const double noise = ((double) (dice() % 2001) / 1000 - 1) * 1e-6; const int n = (int) std::min<long> (block, total - at); const int c = g.run (Pattern::basic (pattern), { .75f }, (double) at * step + noise, step, n, out); for (int i = 0; i < c; ++i) all.push_back ({ at + out[(size_t) i].offset, out[(size_t) i] }); }
        const auto kicks = onsets (all, GrooveEvent::kick), bass = onsets (all, GrooveEvent::bass), offs = onsets (all, GrooveEvent::bassOff); bool ok = kicks.size() == 32 && (int) bass.size() == 32 * perBeat[pattern] && offs.size() == bass.size(); int worst = 0;
        std::vector<double> steps; double length = 0; for (const auto& n : Pattern::basic (pattern).notes) if (n.lane == Note::bass && n.at < 960) { steps.push_back (n.at / 960.); length = n.length / 960.; }
        for (size_t i = 0; ok && i < kicks.size(); ++i) worst = std::max (worst, std::abs (kicks[i] - (int) std::ceil ((double) i / step - 1e-6)));
        for (size_t i = 0; ok && i < bass.size(); ++i) { const double q = (double) (i / (size_t) perBeat[pattern]) + steps[i % (size_t) perBeat[pattern]]; worst = std::max (worst, std::abs (bass[i] - (int) std::ceil (q / step - 1e-6))); worst = std::max (worst, std::abs (offs[i] - (int) std::ceil ((q + length * .75) / step - 1e-6))); }
        for (size_t i = 1; i < all.size(); ++i) ok = ok && all[i].first >= all[i - 1].first;
        if (! ok || worst > 1 || (bpm == 200 && block == 441)) check (ok && worst <= 1, "groove %d, %.2f BPM, blocks of %d: %zu kicks, %zu basses, at most %d sample away", pattern, bpm, block, kicks.size(), bass.size(), worst);
    }
    { Sequencer g; int kicks = 0; double q = 0; const double sr = 48000; for (int b = 0; b < 4000; ++b) { const double bpm = 140 + 40 * std::sin (b * .01), step = bpm / 60 / sr; const int c = g.run (Pattern::basic (2), { .75f }, q, step, 256, out); for (int i = 0; i < c; ++i) kicks += out[(size_t) i].kind == GrooveEvent::kick; q += step * 256 * (1 + .0005 * std::sin (b)); } check (kicks == (int) std::ceil (q), "moving tempo: %d kicks for %.2f beats", kicks, q); }
    { Sequencer g; int kicks = 0; const double step = 150. / 60 / 48000; for (int loop = 0; loop < 5; ++loop) for (int b = 0; b < 300; ++b) { const int c = g.run (Pattern::basic (2), { .75f }, 4 + b * 256 * step, step, 256, out); for (int i = 0; i < c; ++i) kicks += out[(size_t) i].kind == GrooveEvent::kick; } check (kicks == 5 * 4, "host loop of 4 beats, 5 times: %d kicks", kicks); }
    { auto take = [] (int block) { Engine e; e.loadState (starterValues (2).data()); e.prepare (48000); Audio all; for (int i = 0; i < 96000; i += block) { e.transport (150, i * 150. / 60 / 48000, true); const auto x = play (e, block, block); all.insert (all.end(), x.begin(), x.end()); } all.resize (96000); return all; };
      const auto a = take (512), b = take (37); float worst = 0; for (size_t i = 0; i < a.size(); ++i) worst = std::max (worst, std::abs (a[i] - b[i])); check (worst < 2e-3f && peak (a) > .2f, "same loop with blocks of 512 and 37: %g apart", (double) worst); }
    { Engine e; e.loadState (starterValues (0).data()); e.prepare (48000); e.transport (138, 3.2, true); play (e, 24000); e.transport (138, 3.9, false); play (e, 24000); check (peak (play (e, 4800)) < 1e-4f, "silence once the host stops"); e.preview (true); const auto x = play (e, 48000); check (peak (x) > .2f, "Play works with the host stopped"); e.preview (false); play (e, 24000); check (peak (play (e, 4800)) < 1e-4f, "and stops"); }
    { Engine e; e.loadState (starterValues (0).data()); e.prepare (48000); e.setParam (K_LEVEL, -60); e.noteOn (45, 1); e.preview (true); play (e, 9600); const auto x = play (e, 48000); check (std::abs (pitch (x, 48000, 0, 48000) - 110) < 1, "a held key takes the bass over from the groove: %.1f Hz", pitch (x, 48000, 0, 48000)); }
}

static void patternTests() {
    std::array<GrooveEvent, Sequencer::kMax> out {}; std::mt19937 dice (4);
    { Pattern p; p.bars = 3; for (int i = 0; i < 90; ++i) p.notes.push_back ({ i % 3 ? Note::bass : Note::kick, (int) (dice() % (3 * 3840)), 60 + (int) (dice() % 400), .5f, (int) (dice() % 25) - 12, 1 }); const auto d = p.write(); const auto q = Pattern::read (d.data(), (int) d.size()); const auto again = q->write(); check (q->notes.size() == 90 && again == Pattern::read (again.data(), (int) again.size())->write(), "a loop survives being written and read");
      for (int block : { 1, 100, 512 }) for (const Feel feel : { Feel { 1, 0, 0 }, Feel { .5f, 1, 1 } }) {
          Sequencer s; const double step = 170. / 60 / 48000; const long total = (long) (24 / step); std::vector<int> kicks, basses; int offs = 0, last = -1; bool order = true;      // two turns of three bars
          for (long at = 0; at < total; at += block) { const int n = (int) std::min<long> (block, total - at), c = s.run (*q, feel, at * step, step, n, out); for (int i = 0; i < c; ++i) { const int when = (int) at + out[(size_t) i].offset; order = order && when >= last; last = when; if (out[(size_t) i].kind == GrooveEvent::kick) kicks.push_back (when); else if (out[(size_t) i].kind == GrooveEvent::bass) basses.push_back (when); else ++offs; } }
          std::vector<int> dueKick, dueBass; for (int turn = 0; turn < 2; ++turn) for (size_t i = 0; i < q->notes.size(); ++i) { const auto& n = q->notes[i]; const double when = turn * 12 + n.at / 960. + Sequencer::delay (n, (int) i, turn, feel, step * 48000); if (when < 24 - step) (n.lane == Note::kick ? dueKick : dueBass).push_back ((int) std::ceil (when / step - 1e-6)); }
          std::sort (dueKick.begin(), dueKick.end()); std::sort (dueBass.begin(), dueBass.end()); int worst = 0; const bool all = dueKick.size() == kicks.size() && dueBass.size() == basses.size(); if (all) { for (size_t i = 0; i < kicks.size(); ++i) worst = std::max (worst, std::abs (kicks[i] - dueKick[i])); for (size_t i = 0; i < basses.size(); ++i) worst = std::max (worst, std::abs (basses[i] - dueBass[i])); }
          check (all && worst <= 1 && order && offs <= (int) basses.size(), "random loop, blocks of %d%s: %zu kicks and %zu basses, at most %d sample away", block, feel.swing > 0 ? ", swing and humanize" : "", kicks.size(), basses.size(), worst);
      } }
    { const double a = Sequencer::delay ({ Note::bass, 240, 240, 1, 0, 1 }, 0, 0, { 1, 1, 0 }, 2.5), b = Sequencer::delay ({ Note::bass, 480, 240, 1, 0, 1 }, 0, 0, { 1, 1, 0 }, 2.5), c = Sequencer::delay ({ Note::bass, 320, 240, 1, 0, 1 }, 0, 0, { 1, 1, 0 }, 2.5), d = Sequencer::delay ({ Note::bass, 640, 240, 1, 0, 1 }, 0, 0, { 1, 1, 0 }, 2.5); check (a == .125 && b == 0 && c == 0 && d == 0, "swing moves every second sixteenth, never a triplet"); }
    { Note n { Note::bass, 0, 240, 1, 0, .3f }; int hits = 0; for (int c = 0; c < 20000; ++c) hits += Sequencer::plays (n, 5, c); check (std::abs (hits / 20000. - .3) < .015, "chance of 30 %%: played %.1f %% of the time", hits / 200.); }
    { const double bad[] { 1, 0, 0 }, wild[] { 1, 0, 1e30, -5, 9, 99, 7, 1, 100, -1e30, 9, 99, 7 }, many[] { 40 }; const auto w = Pattern::read (wild, 13); check (! Pattern::read (bad, 3) && ! Pattern::read (many, 1) && ! Pattern::read (nullptr, 0) && w && w->notes.size() == 1 && w->notes[0].length == 20 && w->notes[0].velocity == 1 && w->notes[0].pitch == 24, "a damaged loop is refused or repaired"); }
    { const auto one = [] (std::vector<Note> notes, int bars) { auto p = std::make_shared<Pattern>(); p->bars = bars; p->notes = std::move (notes); return p; }; Engine e; plainBass (e); e.setParam (B_WAVE, 0); e.setParam (G_GATE, 1); e.setParam (B_ROOT, 33); e.setPattern (one ({ { Note::bass, 0, 3840, 1, 12, 1 } }, 2)); e.prepare (48000); e.transport (120, 0, true); const auto x = play (e, 192000 + 48000);
      check (std::abs (pitch (x, 48000, 9600, 90000) - 110) < .1 && peak (x, 100000, 190000) < 1e-4f && peak (x, 192000 + 2000) > .2f, "a loop of two bars, its note an octave up: %.2f Hz, silent in bar 2, back at the start", pitch (x, 48000, 9600, 90000));
      std::weak_ptr<const Pattern> old; { auto p = one ({}, 1); old = p; e.setPattern (p); } play (e, 512); e.setPattern ({}); play (e, 512); e.setPattern ({}); check (old.expired(), "loops no longer used are freed"); }
    for (double bpm : { 138., 145.37 }) for (double sr : { 44100., 48000. }) {
        const auto v = starterValues (1); const auto both = renderLoop (v.data(), bpm, sr, Export::both, {}, {}, {}), kick = renderLoop (v.data(), bpm, sr, Export::kick, {}, {}, {}), bass = renderLoop (v.data(), bpm, sr, Export::bass, {}, {}, {}); double sum = 0, off = 0; for (size_t i = 0; i < both.left.size(); ++i) { sum += both.left[i] * both.left[i]; const double d = both.left[i] - kick.left[i] - bass.left[i]; off += d * d; }
        Audio twice = both.left; twice.insert (twice.end(), both.left.begin(), both.left.end()); const size_t n = both.left.size(); const float seam = roughest (Audio (twice.begin() + (long) n - 40, twice.begin() + (long) n + 1)), beat = roughest (Audio (twice.begin() + (long) n + (long) std::lround (60 / bpm * sr) - 40, twice.begin() + (long) n + (long) std::lround (60 / bpm * sr) + 1));
        check (n == (size_t) std::lround (240 / bpm * sr) && peak (kick.left) > .3f && peak (bass.left) > .1f && std::abs (both.left[0]) < .1f && 10 * std::log10 (off / sum) < -40 && seam < beat + .02f, "export at %.2f BPM, %.0f Hz: %zu samples, kick and bass add up to the whole (%.0f dB), closes like any other beat", bpm, sr, n, 10 * std::log10 (off / sum));
    }
}

static void blendTests() {
    const auto plain = [] (Engine& e) { plainKick (e); plainBass (e); e.setParam (B_WAVE, 0); e.setParam (G_GROOVE, 0); };
    { const auto take = [&] (float degrees) { Engine e; plain (e); e.setParam (X_PHASE, degrees); e.prepare (48000); e.noteOn (31, 1); return play (e, 48000); }; const auto zero = take (0), half = take (180), some = take (90); double same = 0, all = 0; for (size_t i = 9600; i < zero.size(); ++i) { same += (zero[i] + half[i]) * (zero[i] + half[i]); all += zero[i] * zero[i]; }
      check (10 * std::log10 (same / all) < -40, "bass phase at 180 degrees turns the wave upside down: %.1f dB left over", 10 * std::log10 (same / all)); double dot = 0, a2 = 0, b2 = 0; for (size_t i = 9600; i < zero.size(); ++i) { dot += zero[i] * some[i]; a2 += zero[i] * zero[i]; b2 += some[i] * some[i]; } const double angle = std::acos (dot / std::sqrt (a2 * b2)) * 180 / std::numbers::pi; check (std::abs (angle - 90) < 4 && std::abs (a2 / b2 - 1) < .01, "at 90 degrees, a 49 Hz bass is turned by %.1f degrees at the same level", angle); }
    { const auto lows = [&] (float boost, bool kick, int note) { Engine e; plain (e); e.setParam (X_BOOST, boost); e.setParam (B_LEVEL, -14); e.setParam (K_LEVEL, kick ? -60.f : -6.f); e.setParam (K_TAIL, 1000); e.setParam (K_DECAY, 800); e.prepare (48000); e.noteOn (note, 1); if (kick) e.noteOn (60, 1); const auto x = play (e, 48000); return level (x, 440 * std::exp2 ((note - 69) / 12.), 48000, 12000, 24000); };
      const double up = 20 * std::log10 (lows (1, false, 31) / lows (0, false, 31)), high = 20 * std::log10 (lows (1, false, 59) / lows (0, false, 59)), room = 20 * std::log10 (lows (1, true, 31) / lows (0, true, 31));
      check (up > 3.5 && up < 6.5 && high < up - 2, "Booster lifts a 49 Hz bass by %.1f dB, a 247 Hz one by %.1f dB", up, high); check (room < -4, "and lowers it by %.1f dB while the kick sounds", -room); }
    { float top = 0; Engine e; e.loadState (starterValues (5).data()); e.setParam (M_LIMIT, 1); e.setParam (M_LEVEL, 6); e.prepare (48000); e.preview (true); const auto x = play (e, 96000); top = peak (x); float m[Engine::kMeters]; e.meters (m); check (top <= .895f && m[Engine::limiting] > .1f, "limiter pushed to the end: peak %.3f, %.0f %% taken away", (double) top, (double) m[Engine::limiting] * 100); }
    { Engine a, b; for (auto* e : { &a, &b }) { plain (*e); e->setParam (K_LEVEL, -12); } b.setParam (M_LIMIT, .0001f); a.prepare (48000); b.prepare (48000); a.noteOn (60, 1); b.noteOn (60, 1); const auto x = play (a, 24000), y = play (b, 24000); float worst = 0; for (size_t i = 0; i < x.size(); ++i) worst = std::max (worst, std::abs (x[i] - y[i])); check (worst < 1e-3f, "a quiet sound goes through the limiter untouched: %g", (double) worst); }
}

static Audio song (const std::vector<float>& v, double sr = 48000, bool keys = false) { Engine e; e.loadState (v.data()); for (auto slot : { Engine::kickSample, Engine::bassSample }) e.setSample (slot, tone (80, .3, 44100)); e.prepare (sr); if (keys) { e.noteOn (30, 1); Audio x = play (e, (int) sr / 8); e.noteOn (40, 1); const auto y = play (e, (int) sr / 4); x.insert (x.end(), y.begin(), y.end()); return x; } e.transport (150, 0, false); e.preview (true); Audio x = play (e, (int) (sr * 1.6)); e.preview (false); e.bend (0); return x; }
static void parameterTests() {
    std::vector<float> base = starterValues (3); base[B_PENV] = 7; base[G_GROOVE] = 2; int silent = 0;
    base[K_CLIP] = base[B_CLIP] = .4f; base[K_FENV] = 2; base[K_LOWPASS] = 1500; base[B_MOVE] = base[B_WIDTH] = .4f; const std::vector<float> plain = base; auto tables = base; tables[B_TYPE] = 3; auto sampled = base; sampled[B_TYPE] = 7; sampled[BS_END] = .1f;
    for (int i = 0; i < P_COUNT; ++i) { const auto& from = i == B_TABLE ? tables : i >= BS_KEY && i <= BS_LOOP ? sampled : plain; const bool keys = i == B_GLIDE; auto v = from; const auto a = song (from, 48000, keys); const float n = toNormalised (i, v[(size_t) i]); const auto& info = paramTable()[(size_t) i]; const float by = info.curve == Curve::choice ? std::max (.3f, 1 / (info.max - info.min)) : .3f; v[(size_t) i] = toReal (i, n > .5f ? n - by : n + by); const auto b = song (v, 48000, keys); double d = 0, s = 0; for (size_t k = 1; k < a.size(); ++k) { const double x = a[k] - a[k - 1], y = b[k] - b[k - 1]; d += (x - y) * (x - y); s += x * x; } const double db = 10 * std::log10 (d / s + 1e-12); if (db < -45) { ++silent; std::printf ("     %s barely changes the sound: %.1f dB\n", std::string (paramTable()[(size_t) i].id).c_str(), db); } }
    check (silent == 0, "all %d parameters change the sound", (int) P_COUNT);
    bool round = true; for (int i = 0; i < P_COUNT; ++i) for (float n : { 0.f, .21f, .5f, 1.f }) { const float r = toReal (i, n); round = round && std::abs (toReal (i, toNormalised (i, r)) - r) <= 1e-3f * std::max (1.f, std::abs (r)); round = round && findParam (paramTable()[(size_t) i].id) == i; } check (round, "values survive the trip to the host and back");
}
static void safetyTests() {
    std::mt19937 dice (11); const auto roll = [&] { return (float) (dice() % 10001) / 10000; }; float top = 0; bool finite = true;
    for (int k = 0; k < 150; ++k) { Engine e; e.setSample (Engine::kickSample, tone (90, .2, 44100)); e.setSample (Engine::bassSample, tone (90, .2, 44100)); for (int i = 0; i < P_COUNT; ++i) e.setParam (i, toReal (i, k % 3 ? roll() : std::round (roll()))); e.prepare (k % 2 ? 44100 : 96000); e.transport (60 + 200 * roll(), 0, false); e.preview (true); for (int j = 0; j < 12; ++j) { const int i = (int) (dice() % P_COUNT); e.setParam (i, toReal (i, roll())); e.noteOn ((int) (dice() % 128), roll()); for (float v : play (e, 1500, 1 + (int) (dice() % 600))) { finite = finite && std::isfinite (v); top = std::max (top, std::abs (v)); } } }
    check (finite && top <= 1, "150 random sounds, knobs and keys: always finite, peak %.3f", (double) top);
    { Engine e; e.setParam (B_CUTOFF, std::nanf ("")); check (std::isfinite (e.param (B_CUTOFF)), "a value that is not a number is refused"); }
    { Engine e; e.loadState (starterValues (5).data()); e.prepare (48000); Audio l (512), r (512); const long before = allocations; e.preview (true); for (int k = 0; k < 400; ++k) { e.setParam (k % P_COUNT, toReal (k % P_COUNT, .4f)); e.noteOn (30 + k % 60, .8f); e.transport (150, k, k % 7 == 0); e.render (l.data(), r.data(), 512); e.noteOff (30 + k % 60); } check (allocations == before, "no memory allocated while playing: %ld", allocations - before); }
}
static void starterTests() {
    for (int k = 0; k < (int) starters().size(); ++k) {
        const auto& s = starters()[(size_t) k]; const auto v = starterValues (k); const auto kick = previewKick (v.data()), bass = previewBass (v.data(), s.bpm); float a = 0, b = 0; for (float x : kick.wave) a = std::max (a, std::abs (x)); for (float x : bass.wave) b = std::max (b, std::abs (x));
        const float root = 440 * std::exp2 ((v[B_ROOT] - 69) / 12); check (std::abs (1200 * std::log2 (v[K_END] / root)) < 3, "%s: the kick ends on the root note of the bass, %.2f and %.2f Hz", std::string (s.style).c_str(), (double) v[K_END], (double) root);
        Engine e; e.loadState (v.data()); e.prepare (48000); e.transport (s.bpm, 0, false); e.preview (true); const auto x = play (e, 96000); double rms = 0; for (float y : x) rms += y * y; rms = 10 * std::log10 (rms / (double) x.size());
        const double beat = 60 / s.bpm; check (a > .45f && a < .95f && b > .2f && b < .75f && a > b && peak (x) < 1 && rms > -16 && rms < -7 && kick.seconds / 1.05 < beat * .75, "%s: kick %.2f, bass %.2f, loop peak %.2f, %.1f dB RMS, kick %.0f ms at %.1f Hz, bass at %.1f Hz", std::string (s.style).c_str(), (double) a, (double) b, (double) peak (x), rms, kick.seconds / 1.05 * 1000, (double) kick.strongest, (double) bass.strongest);
    }
    for (double sr : { 44100., 96000., 192000. }) { const auto a = song (starterValues (0), 48000), b = song (starterValues (0), sr); check (std::abs (peak (a) - peak (b)) < .03f, "same level at %.0f Hz: %.3f and %.3f", sr, (double) peak (b), (double) peak (a)); }
}
static void speedTest() {
    Engine e; e.loadState (starterValues (3).data()); e.prepare (48000); e.preview (true); const auto t = std::chrono::steady_clock::now(); play (e, 48000 * 10); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); check (s < 2, "processor: %.1f %% of one core at 48 kHz", s * 10);
}
int main (int argc, char** argv) {                                      // without a name, everything runs
    const std::pair<const char*, void (*)()> all[] { { "kick", kickTests }, { "bass", bassTests }, { "types", typeTests }, { "samples", sampleTests }, { "clicks", clickTests }, { "groove", grooveTests }, { "pattern", patternTests }, { "blend", blendTests }, { "parameters", parameterTests }, { "safety", safetyTests }, { "starters", starterTests }, { "speed", speedTest } };
    for (auto& [name, run] : all) if (argc < 2 || std::string_view (argv[1]) == name) run();
    std::printf (failures ? "%d failure(s)\n" : "all good\n", failures); return failures ? 1 : 0;
}

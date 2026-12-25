// Measures the engine: pitch, aliasing, clicks, voices, stability. "tests wav <folder>" also writes each demo sound.
#include "vortex/Engine.h"
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
using namespace vortex;
static int failures = 0; static long allocations = 0; static bool counting = false;
void* operator new (size_t n) { if (counting) ++allocations; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, size_t) noexcept { std::free (p); }
template <typename... A> static void check (bool ok, const char* f, A... a) { if (! ok) ++failures; std::printf ("%s ", ok ? "ok  " : "FAIL"); if constexpr (sizeof... (a) > 0) std::printf (f, a...); else std::printf ("%s", f); std::printf ("\n"); std::fflush (stdout); }

using Buf = std::vector<float>;
static const SampleRef* demo() { static const SampleRef r { demoSample(), gridSlices (demoSample()->frames, 8) }; return &r; }
struct Rig {
    Engine e; double sr; std::vector<float> v; Buf L, R;
    explicit Rig (double rate = 48000, int preset = -1) : sr (rate), v ((size_t) P_COUNT) { presetState (preset, v.data()); e.loadState (v.data()); e.prepare (rate); if (preset >= 0 && demoPresets()[(size_t) preset].sample) e.setSample (demo()); }
    Rig& set (int i, float x) { e.setParam (i, x); return *this; }
    Rig& run (double seconds, int block = 256) { for (int left = (int) (seconds * sr); left > 0;) { const int n = std::min (left, block); const auto at = L.size(); L.resize (at + (size_t) n); R.resize (at + (size_t) n); e.render (L.data() + at, R.data() + at, n); left -= n; } return *this; }
    void clear() { L.clear(); R.clear(); }
};
struct Take { Buf L, R; Take (const Rig& r) : L (r.L), R (r.R) {} };
static float peak (const Buf& b, size_t from = 0) { float p = 0; for (size_t i = from; i < b.size(); ++i) p = std::max (p, std::abs (b[i])); return p; }
static float rms (const Buf& b, size_t from = 0) { double s = 0; for (size_t i = from; i < b.size(); ++i) s += (double) b[i] * b[i]; return (float) std::sqrt (s / (double) std::max<size_t> (1, b.size() - from)); }
static bool finite (const Buf& b) { for (float x : b) if (! std::isfinite (x)) return false; return true; }
static double db (double x) { return 20 * std::log10 (x + 1e-12); }
static std::vector<double> spectrum (const Buf& b, size_t from, int n) {
    std::vector<std::complex<double>> x ((size_t) n); for (int i = 0; i < n; ++i) { const double t = 2 * M_PI * i / n; x[(size_t) i] = b[from + (size_t) i] * (.35875 - .48829 * std::cos (t) + .14128 * std::cos (2 * t) - .01168 * std::cos (3 * t)); }
    for (int i = 1, j = 0; i < n; ++i) { int k = n >> 1; for (; j & k; k >>= 1) j ^= k; j ^= k; if (i < j) std::swap (x[(size_t) i], x[(size_t) j]); }
    for (int len = 2; len <= n; len <<= 1) for (int k = 0; k < len / 2; ++k) { const auto w = std::polar (1., -2 * M_PI * k / len); for (int i = k; i < n; i += len) { const auto a = x[(size_t) i], c = x[(size_t) (i + len / 2)] * w; x[(size_t) i] = a + c; x[(size_t) (i + len / 2)] = a - c; } }
    std::vector<double> m ((size_t) n / 2); for (size_t i = 0; i < m.size(); ++i) m[i] = std::abs (x[i]) / n / .35875 * 2; return m;
}
/** Loudest component that is not a multiple of f0, in dB under the loudest one. */
static double inharmonic (const Buf& b, double sr, double f0, double upTo = 20000) {
    constexpr int n = 65536; const auto m = spectrum (b, 4800, n); double top = 0, bad = 0; const double bin = sr / n;
    for (size_t i = 8; i < m.size() && (double) i * bin < upTo; ++i) { top = std::max (top, m[i]); const double f = (double) i * bin, d = std::abs (f - std::round (f / f0) * f0); if (d > 6 * bin) bad = std::max (bad, m[i]); }
    return db (bad) - db (top);
}
static double frequency (const Buf& b, double sr, size_t from) { double first = -1, last = 0; int n = 0; for (size_t i = from + 1; i < b.size(); ++i) if (b[i - 1] < 0 && b[i] >= 0) { last = (double) (i - 1) + b[i - 1] / (b[i - 1] - b[i]); if (first < 0) first = last; else ++n; } return n * sr / (last - first); }
/** Largest second difference: a click is a jump that a smooth sound does not have. */
static float roughness (const Buf& b, size_t from, size_t to) { float r = 0; for (size_t i = std::max<size_t> (from, 2); i < std::min (to, b.size()); ++i) r = std::max (r, std::abs (b[i] - 2 * b[i - 1] + b[i - 2])); return r; }
static void wav (const std::string& path, const Rig& r) {
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return; const auto n = (uint32_t) r.L.size() * 4, sr = (uint32_t) r.sr; const auto u32 = [&] (uint32_t x) { std::fwrite (&x, 4, 1, f); }; const auto u16 = [&] (uint16_t x) { std::fwrite (&x, 2, 1, f); };
    std::fwrite ("RIFF", 4, 1, f); u32 (36 + n); std::fwrite ("WAVEfmt ", 8, 1, f); u32 (16); u16 (1); u16 (2); u32 (sr); u32 (sr * 4); u16 (4); u16 (16); std::fwrite ("data", 4, 1, f); u32 (n);
    for (size_t i = 0; i < r.L.size(); ++i) for (float x : { r.L[i], r.R[i] }) u16 ((uint16_t) (int16_t) std::lround (x * 32767)); std::fclose (f);
}

int main (int argc, char** argv) {
    const auto& t = paramTable();
    { // table
        bool ok = true; for (int i = 0; i < P_COUNT; ++i) { ok = ok && ! t[(size_t) i].id.empty() && findParam (t[(size_t) i].id) == i; for (float n : { 0.f, .37f, 1.f }) { const float r = toReal (i, n); ok = ok && std::abs (toReal (i, toNorm (i, r)) - r) <= 1e-3f * std::max (1.f, std::abs (r)) && ! formatValue (i, r).empty(); } ok = ok && std::abs (toReal (i, toNorm (i, t[(size_t) i].def)) - t[(size_t) i].def) < 1e-3f; }
        check (ok, "%d parameters: unique ids, conversions both ways", (int) P_COUNT);
        bool order = true; for (int a = 0; a < kAlgorithms; ++a) for (int o = 0; o < kOps; ++o) order = order && ! (algorithm (a).mod[o] & ((2 << o) - 1)); check (order, "%d algorithms: modulators run before their targets", kAlgorithms);
    }
    for (double sr : { 44100., 48000., 96000., 192000. }) { // Init: a clean sine, in tune
        Rig r (sr); r.e.noteOn (69, 1); r.run (1.2); const double f = frequency (r.L, sr, (size_t) (sr * .2)); check (std::abs (1200 * std::log2 (f / 440)) < .1, "A4 at %.0f Hz: %.3f Hz", sr, f);
        if (sr <= 48000) { const auto m = spectrum (r.L, (size_t) (sr * .2), 32768); double top = 0, rest = 0; const double bin = sr / 32768; for (size_t i = 4; i < m.size(); ++i) { if (std::abs ((double) i * bin - 440) < 8 * bin) top = std::max (top, m[i]); else rest = std::max (rest, m[i]); } check (db (rest) - db (top) < -90, "Init is a pure sine, everything else at %.1f dB", db (rest) - db (top)); }
    }
    { // tuning over the keyboard with ratio, fine, bend
        double worst = 0; for (int n = 24; n <= 108; n += 7) { Rig r; r.e.noteOn (n, 1); r.run (1.5); worst = std::max (worst, std::abs (1200 * std::log2 (frequency (r.L, 48000, 9600) / (440 * std::pow (2, (n - 69) / 12.))))); } check (worst < .5, "keyboard in tune, worst %.3f cents", worst);
        Rig r; r.set (opParam (0, op::Ratio), 2).set (opParam (0, op::Fine), 50).set (P_BEND, 12); r.e.pitchBend (.5f); r.e.noteOn (57, 1); r.run (1.2); const double c = 1200 * std::log2 (frequency (r.L, 48000, 9600) / 220); check (std::abs (c - 1850) < 1, "ratio 2 + 50 cents + bend of 6 semitones: %.1f cents", c);
    }
    { // aliasing: every wave high on the keyboard, then hard FM, by oversampling
        const char* names[] { "sine", "triangle", "saw", "square" };
        for (int w = 0; w < 4; ++w) { Rig r; r.set (opParam (0, op::Wave), (float) w).set (opParam (0, op::D), .01f); r.e.noteOn (91, 1); r.run (1.6); const double a = inharmonic (r.L, 48000, 440 * std::pow (2, 22 / 12.)); check (a < -75, "%s at 1568 Hz, aliasing %.1f dB", names[w], a); }
        double by[4]; for (int q = 0; q < 4; ++q) { Rig r; r.set (P_QUALITY, (float) q).set (opParam (1, op::On), 1).set (opParam (1, op::Ratio), 3).set (opParam (1, op::Mod), 6).set (P_DRIVE, .4f); r.e.noteOn (84, 1); r.run (1.6); by[q] = inharmonic (r.L, 48000, 440 * std::pow (2, 15 / 12.)); }
        check (by[2] < -48 && by[3] < -80 && by[2] < by[0] - 25, "hard FM + drive at 1046 Hz, aliasing 1x %.1f, 2x %.1f, 4x %.1f, 8x %.1f dB", by[0], by[1], by[2], by[3]);
    }
    { // every modulation type and algorithm changes the sound; feedback, cross, fold, drive, sub, noise and pan too
        const auto sound = [] (std::initializer_list<std::pair<int, float>> set) { Rig r; for (int o = 0; o < kOps; ++o) { r.set (opParam (o, op::On), 1).set (opParam (o, op::Ratio), (float) (o + 1)); } r.set (P_ALGO, 0); for (auto [i, x] : set) r.set (i, x); r.e.noteOn (48, .8f); r.run (.3); return Take (r); };
        const auto differ = [] (const Take& a, const Take& b) { double s = 0; for (size_t i = 0; i < a.L.size(); ++i) s += std::pow (a.L[i] - b.L[i], 2) + std::pow (a.R[i] - b.R[i], 2); return std::sqrt (s / (double) a.L.size()); };
        std::vector<Take> a; for (int i = 0; i < kAlgorithms; ++i) a.push_back (sound ({ { P_ALGO, (float) i } })); double least = 9; for (size_t i = 0; i < a.size(); ++i) for (size_t k = i + 1; k < a.size(); ++k) least = std::min (least, differ (a[i], a[k])); check (least > .01, "the %d algorithms all sound different (%.3f)", kAlgorithms, least);
        const auto base = sound ({}); int silent = 0; std::string which;
        for (int i = 0; i < P_COUNT; ++i) { // no control without effect
            const auto& p = t[(size_t) i]; if (i == P_GLIDE || i == P_BEND || i == P_WHEELFM || i == P_TOUCHCUT || i == P_PLAY || i == P_VOICES || i == P_QUALITY) continue;     // checked elsewhere
            const auto with = [&] (float x) { Rig r; const bool smp = i > P_FMOUT; if (smp) { r.e.setSample (demo()); r.set (P_SON, 1).set (P_SS, .5f).set (P_SLOOP, i == P_SLOOP ? 0 : 1).set (P_SLSTART, .1f).set (P_SLEND, .22f).set (P_SEND, .4f).set (P_SROOT, i == P_STRACK ? 55 : 48); } for (int o = 0; o < kOps; ++o) r.set (opParam (o, op::On), ! smp).set (opParam (o, op::Ratio), (float) (o + 1)).set (opParam (o, op::S), .5f); r.set (P_ALGO, 8).set (P_SUB, smp ? 0 : .5f).set (P_NOISE, smp ? 0 : .4f).set (P_CUT, 900).set (P_FENV, 20).set (P_FS, .3f).set (P_PENV, 12).set (opParam (0, op::Mod), 3); if (i < P_ALGO && (i % op::Count == op::Pan)) r.set (P_ALGO, 6); r.set (i, x); r.e.noteOn (48, .6f); r.run (.4); r.e.noteOff (48); r.run (.3); return Take (r); };
            if (i == P_SUBWAVE || p.curve == Curve::List) { if (differ (with (0), with (1)) < 1e-4) { ++silent; which += " " + p.id; } } else if (differ (with (toReal (i, .15f)), with (toReal (i, .8f))) < 1e-4) { ++silent; which += " " + p.id; }
        }
        check (silent == 0, "every sound parameter is audible%s", which.c_str());
    }
    { // wheel, aftertouch, sustain pedal, glide
        Rig a, b; for (auto* r : { &a, &b }) { r->set (opParam (1, op::On), 1).set (P_TOUCHCUT, -48).set (P_CUT, 3000); r->e.noteOn (48, 1); r->run (.3); } a.clear(); b.clear(); b.e.modWheel (1); a.run (.2); b.run (.2); const float d1 = std::abs (rms (a.L) - rms (b.L)) + std::abs (peak (a.L) - peak (b.L)); a.clear(); b.clear(); b.e.modWheel (0); b.e.pressure (1); a.run (.3); b.run (.3); check (d1 > .001f && rms (b.L, 7200) < .5f * rms (a.L, 7200), "wheel and aftertouch act");
        Rig s; s.e.noteOn (60, 1); s.e.sustain (true); s.run (.1); s.e.noteOff (60); s.run (.5); const int held = s.e.activeVoices(); s.e.sustain (false); s.run (.5); check (held == 1 && s.e.activeVoices() == 0, "sustain pedal");
        Rig g; g.set (P_PLAY, Legato).set (P_GLIDE, .2f); g.e.noteOn (57, 1); g.run (.3); g.e.noteOn (69, 1); g.clear(); g.run (.05); const double early = frequency (g.L, 48000, 0); g.run (.6); const double late = frequency (g.L, 48000, 20000); check (early > 225 && early < 430 && std::abs (late - 440) < 1, "glide from 220: %.0f then %.1f Hz", early, late); g.e.noteOff (69); g.run (.8); g.clear(); g.run (.3); check (std::abs (frequency (g.L, 48000, 2000) - 220) < 1, "mono returns to the key still held");
    }
    { // polyphony and voice stealing
        Rig r; for (int i = 0; i < 6; ++i) r.e.noteOn (40 + 5 * i, .8f); r.run (.2); check (r.e.activeVoices() == 6, "6 notes, %d voices", r.e.activeVoices()); for (int i = 0; i < 40; ++i) { r.e.noteOn (30 + i, .8f); r.run (.01); } r.run (.05); check (r.e.activeVoices() == 8, "limited to 8 voices: %d", r.e.activeVoices()); r.e.allNotesOff(); r.run (1); check (r.e.activeVoices() == 0 && peak (r.L, r.L.size() - 480) < 1e-5f, "silent and free after release");
        Rig held; held.set (opParam (0, op::S), 0).set (opParam (0, op::D), .1f); held.e.noteOn (60, 1); held.run (2); check (held.e.activeVoices() == 0, "a finished percussive note frees its voice");
    }
    { // clicks: with a 110 Hz sine the second difference stays tiny unless something jumps
        const double w = 2 * M_PI * 110 / 48000; const auto limit = [&] (float amp) { return (float) (amp * w * w); };
        Rig r; r.e.noteOn (45, 1); r.run (.4); const float amp = peak (r.L); const size_t from = 9600; const auto test = [&] (const char* what, auto&& change, float allow) { Rig x; x.e.noteOn (45, 1); x.run (.4); change (x); x.run (.4); const float c = roughness (x.L, from, x.L.size()); check (c < allow, "no click: %s (%.5f, steady %.5f)", what, c, limit (amp)); };
        test ("volume jump", [] (Rig& x) { x.set (P_VOLUME, -60); }, .004f); test ("algorithm", [] (Rig& x) { x.set (P_ALGO, 6); }, .004f); test ("wave", [] (Rig& x) { x.set (opParam (0, op::Wave), 1); }, .007f); test ("oversampling", [] (Rig& x) { x.set (P_QUALITY, 3); }, .004f); test ("release", [] (Rig& x) { x.set (opParam (0, op::R), .003f); x.e.noteOff (45); }, .008f);
        test ("operator on", [] (Rig& x) { x.set (opParam (2, op::On), 1); }, .004f); test ("pan", [] (Rig& x) { x.set (opParam (0, op::Pan), 1); }, .004f); test ("cutoff jump", [] (Rig& x) { x.set (P_CUT, 200); }, .004f); test ("voice stolen", [] (Rig& x) { x.set (P_VOICES, 0); x.e.noteOn (45, 1); }, .012f); test ("mono retrigger", [] (Rig& x) { x.set (P_PLAY, Mono); x.e.noteOn (45, 1); x.run (.1); x.e.noteOn (45, 1); }, .012f);
    }
    { // same result whatever the block size; same latency at every oversampling
        Rig a (48000, 0), b (48000, 0); a.e.noteOn (50, .9f); b.e.noteOn (50, .9f); a.run (.5, 16); b.run (.5, 512); float d = 0; for (size_t i = 0; i < a.L.size(); ++i) d = std::max (d, std::abs (a.L[i] - b.L[i])); check (d == 0, "blocks of 16 and 512 give identical sound"); Rig c (48000, 0); c.e.noteOn (50, .9f); c.run (.5, 1); check (finite (c.L) && std::abs (rms (c.L) / rms (a.L) - 1) < .1f, "blocks of 1 sample");
        std::vector<double> ph; for (int q = 0; q < 4; ++q) { Rig r; r.set (P_QUALITY, (float) q); r.e.noteOn (69, 1); r.run (.5); double s = 0, k = 0; for (int i = 4800; i < 4800 + 4800 * 3; ++i) { s += r.L[(size_t) i] * std::sin (2 * M_PI * 440 * i / 48000); k += r.L[(size_t) i] * std::cos (2 * M_PI * 440 * i / 48000); } ph.push_back (std::atan2 (k, s) / (2 * M_PI * 440) * 48000); } double spread = 0; for (double x : ph) spread = std::max (spread, std::abs (x - ph[2])); check (spread < 1 && std::abs (std::remainder (-ph[2] - 21, 48000 / 440.)) < 1.6, "delay %.2f samples, spread %.2f between oversamplings", std::fmod (-ph[2] + 48000 / 440., 48000 / 440.), spread);
    }
    { // abuse: random settings, notes and automation. Never NaN, never above full scale, no allocation while playing
        std::mt19937 g (7); const auto rnd = [&] { return std::uniform_real_distribution<float> (0, 1) (g); }; bool ok = true; float top = 0; std::vector<float> L (512), R (512); long total = 0;
        for (int round = 0; round < 150; ++round) { Rig r (round % 3 ? 44100 : 96000); if (round % 2) r.e.setSample (demo()); for (int i = 0; i < P_COUNT; ++i) r.set (i, toReal (i, rnd())); r.set (P_QUALITY, (float) (round % 3)); allocations = 0; counting = true;
            for (int b = 0; b < 60; ++b) { if (rnd() < .4f) r.e.noteOn ((int) (rnd() * 127), rnd()); if (rnd() < .3f) r.e.noteOff ((int) (rnd() * 127)); for (int k = 0; k < 6; ++k) { const int i = (int) (rnd() * (P_COUNT - 1)); if (i != P_QUALITY) r.e.setParam (i, toReal (i, rnd())); } r.e.pitchBend (rnd() * 2 - 1); const int n = 1 + (int) (rnd() * 511); r.e.render (L.data(), R.data(), n); for (int i = 0; i < n; ++i) { ok = ok && std::isfinite (L[(size_t) i]) && std::isfinite (R[(size_t) i]); top = std::max ({ top, std::abs (L[(size_t) i]), std::abs (R[(size_t) i]) }); } }
            counting = false; total += allocations; r.e.panic(); r.e.render (L.data(), R.data(), 512); ok = ok && peak (L) == 0; }
        check (ok && top <= 1, "150 random patches under random automation, highest peak %.3f", top); check (total == 0, "%ld allocations on the audio thread", total); Rig bad; bad.set (P_CUT, NAN).set (-4, 1).set (9999, 1); bad.e.noteOn (60, 1); bad.e.noteOn (400, 1); bad.run (.1); check (finite (bad.L), "invalid values ignored");
    }
    { // sample engine
        const auto tone = [] (double hz, double rate, double seconds, float amp = .5f) { Buf x ((size_t) (rate * seconds)); for (size_t i = 0; i < x.size(); ++i) x[i] = amp * (float) std::sin (2 * M_PI * hz * (double) i / rate); return x; };
        const auto load = [] (Rig& r, const Buf& x, double rate, std::vector<int> cuts = {}) { auto* ref = new SampleRef { SampleData::make (x.data(), nullptr, (int) x.size(), rate), std::move (cuts) }; r.e.setSample (ref); r.set (P_SON, 1).set (opParam (0, op::On), 0).set (P_SLEVEL, 1); };      // kept until the end of the test on purpose
        double worst = 0; for (double rate : { 22050., 44100., 48000., 96000. }) for (int n : { 48, 60, 67, 84 }) { Rig r; load (r, tone (1000, rate, 3), rate); r.set (P_SLOOP, 0); r.e.noteOn (n, 1); r.run (.35); const double want = 1000 * std::pow (2, (n - 60) / 12.); r.L.erase (r.L.begin(), r.L.begin() + 2400); worst = std::max (worst, std::abs (1200 * std::log2 (frequency (r.L, 48000, 0) / want))); } check (worst < .5, "sample in tune at 4 file rates and 4 keys, worst %.3f cents", worst);
        { Rig r; load (r, tone (997, 44100, 4), 44100); r.e.noteOn (60, 1); r.run (1.7); const double c = inharmonic (r.L, 48000, 997); check (c < -80, "reading between samples is clean: %.1f dB", c); Rig h; load (h, tone (15000, 44100, 2), 44100); Rig lo; load (lo, tone (1000, 44100, 2), 44100); for (auto* q : { &h, &lo }) { q->e.noteOn (60, 1); q->run (.5); } const double loss = db (rms (h.L, 4800)) - db (rms (lo.L, 4800)); check (loss > -1.0, "15 kHz keeps its level: %.2f dB", loss); }
        { Rig r; Buf saw ((size_t) 44100 * 6); for (size_t i = 0; i < saw.size(); ++i) for (int h = 1; h < 98; ++h) saw[i] += .3f * (float) std::sin (2 * M_PI * 220.5 * h * (double) i / 44100) / (float) h; load (r, saw, 44100); r.set (P_STUNE, 24); r.e.noteOn (60, 1); r.run (1.45); const double a = inharmonic (r.L, 48000, 882, 18000); check (a < -60, "saw played two octaves up, aliasing %.1f dB", a); }
        { Buf ramp (44100); for (size_t i = 0; i < ramp.size(); ++i) ramp[i] = .6f * (float) i / 44100.f * (float) std::sin (2 * M_PI * 500 * (double) i / 44100); Rig f, b; load (f, ramp, 44100); load (b, ramp, 44100); b.set (P_SREV, 1); for (auto* q : { &f, &b }) { q->e.noteOn (60, 1); q->run (1.1); } const auto part = [] (const Buf& x, double from) { double s = 0; for (int i = 0; i < 4800; ++i) s += std::pow (x[(size_t) (from * 48000) + (size_t) i], 2); return s; }; check (part (f.L, .8) > 20 * part (f.L, .1) && part (b.L, .1) > 20 * part (b.L, .8), "reverse plays backwards"); check (f.e.activeVoices() == 0 && b.e.activeVoices() == 0, "a finished sample frees its voice"); }
        { // loops: a steady 100 Hz tone through any loop must stay free of jumps
            float base = 0; for (int mode : { Forward, PingPong }) for (float fade : { .1f, 1.f }) for (int back : { 0, 1 }) { Rig r; load (r, tone (100, 44100, 1), 44100); r.set (P_SLOOP, (float) mode).set (P_SLFADE, fade).set (P_SREV, (float) back).set (P_SLSTART, .31f).set (P_SLEND, .537f); r.e.noteOn (60, 1); r.run (3); base = std::max (base, roughness (r.L, 4800, r.L.size())); check (rms (r.L, r.L.size() - 9600) > .05f, "loop %d, fade %.1f, reverse %d still sounds after 3 s", mode, fade, back); } /* turning round bends the wave: up to 0.0046 for this tone */ check (base < .006f, "loops without clicks: %.5f", base); }
        { std::vector<int> cuts; Buf x; for (int k = 0; k < 6; ++k) { cuts.push_back ((int) x.size()); const auto t = tone (300 + 200 * k, 44100, .2); x.insert (x.end(), t.begin(), t.end()); } double off = 0; for (int k = 0; k < 6; ++k) { Rig r; load (r, x, 44100, cuts); r.set (P_SMODE, Slices).set (P_SROOT, 48); r.e.noteOn (48 + k, 1); r.run (.18); off = std::max (off, std::abs (frequency (r.L, 48000, 1000) - (300 + 200 * k))); r.run (.1); off += r.e.activeVoices(); } Rig q; load (q, x, 44100, cuts); q.set (P_SMODE, Slices).set (P_SROOT, 48); q.e.noteOn (47, 1); q.e.noteOn (54, 1); q.run (.1); check (off < 3 && peak (q.L) == 0, "each slice on its key, at its own length (%.2f)", off);
            const auto data = SampleData::make (x.data(), nullptr, (int) x.size(), 44100); const int want = 44100; Buf hits ((size_t) want * 2, 0.f); std::mt19937 g (3); std::vector<int> at { 0, 5000, 14000, 21000, 40000, 43000, 60000, 80000 }; for (int a : at) for (int i = 0; i < 3000; ++i) hits[(size_t) (a + i)] += .7f * std::exp (-(float) i / 500) * std::uniform_real_distribution<float> (-1, 1) (g); const auto s = SampleData::make (hits.data(), nullptr, (int) hits.size(), 44100); const auto found = transientSlices (*s, .5f); int good = 0; for (int a : at) for (int b : found) good += std::abs (a - b) < 130; check (good == (int) at.size() && found.size() == at.size(), "attacks found: %d of %d, %d in all", good, (int) at.size(), (int) found.size()); check (transientSlices (*demo()->data, .5f).size() >= 7, "demo sample: %d attacks", (int) transientSlices (*demo()->data, .5f).size()); check (gridSlices (1000, 4) == std::vector<int> { 0, 250, 500, 750 } && cleanSlices ({ 500, -4, 500, 9999, 510 }, 1000) == std::vector<int> { 0, 500 }, "grid and cleaning"); (void) data; }
        { Rig r; load (r, tone (100, 44100, 2), 44100); r.e.noteOn (60, 1); r.run (.4); const SampleRef other { SampleData::make (tone (100, 44100, 2).data(), nullptr, 88200, 44100), {} }; r.e.setSample (&other); const bool wait = ! r.e.readyForSample(); r.run (.1); const auto* old = r.e.takeRetired(); check (wait && old != nullptr && old != &other && r.e.readyForSample() && roughness (r.L, 9600, r.L.size()) < .004f, "sample replaced under a note, without a click (%.5f)", roughness (r.L, 9600, r.L.size())); r.e.setSample (nullptr); r.run (.1); r.e.noteOn (62, 1); r.run (.1); check (finite (r.L), "no sample, no crash"); }
        { Rig r; load (r, tone (100, 44100, 2), 44100); r.set (P_PLAY, Mono); r.e.noteOn (60, 1); r.run (.4); r.e.noteOn (60, 1); r.run (.1); r.e.noteOn (72, 1); r.run (.1); r.e.noteOff (72); r.run (.2); check (roughness (r.L, 9600, r.L.size()) < .015f && r.e.activeVoices() == 1, "mono retrigger of a sample (%.5f)", roughness (r.L, 9600, r.L.size())); }
        { Buf L (256), R (256); Rig r; r.e.setSample (demo()); r.set (P_SON, 1).set (P_SLOOP, 1).set (opParam (0, op::On), 0); for (int i = 0; i < 8; ++i) r.e.noteOn (55 + i, 1); r.run (.1); const auto a = std::chrono::steady_clock::now(); for (int i = 0; i < 48000 * 2 / 256; ++i) r.e.render (L.data(), R.data(), 256); std::printf ("     cpu: 8 sample voices, 4x: %.1f %% of one core\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count() * 50); }
    }
    for (int i = 0; i < (int) demoPresets().size(); ++i) { // demo sounds
        const auto& p = demoPresets()[(size_t) i]; Rig r (48000, i); const bool low = std::string (p.category) == "Psy Bass"; const int root = low ? 29 : 41; const bool cut = std::string (p.name) == "Cut Voices"; const int plain[] { 0, 0, 12, 0, 3, 0, 7, 10 }, order[] { 0, 1, 2, 3, 4, 5, 6, 7 }; const auto& line = cut ? order : plain; const bool lng = std::string (p.category) == "Texture";
        if (lng) { for (int n : { 0, 7, 12 }) r.e.noteOn (root + n, .8f); r.run (3); r.e.allNotesOff(); } else for (int n : line) { r.e.noteOn (root + n, .9f); r.run (.075); r.e.noteOff (root + n); r.run (.026); } r.run (1.5);
        float end = peak (r.L, r.L.size() - 4800); double mono = 0, side = 0; for (size_t k = 0; k < r.L.size(); ++k) { mono += std::pow (r.L[k] + r.R[k], 2); side += std::pow (r.L[k] - r.R[k], 2); }
        const float pk = std::max (peak (r.L), peak (r.R)); check (finite (r.L) && pk > .15f && pk < .99f && end < .02f && mono > side, "%-16s peak %.2f, level %.1f dB, left at the end %.5f", p.name, pk, db (rms (r.L, 0)), end);
        if (argc > 2 && ! std::strcmp (argv[1], "wav")) wav (std::string (argv[2]) + "/" + std::to_string (i + 1) + " " + p.name + ".wav", r);
    }
    { // cost
        for (auto [q, n] : { std::pair { 1, 8 }, { 2, 1 }, { 2, 8 }, { 3, 8 } }) { Rig r (48000, 0); r.set (P_PLAY, Poly).set (P_QUALITY, (float) q); for (int o = 0; o < kOps; ++o) r.set (opParam (o, op::On), 1); for (int i = 0; i < n; ++i) r.e.noteOn (40 + i * 3, .8f); r.run (.1); std::vector<float> L (256), R (256); const auto a = std::chrono::steady_clock::now(); for (int i = 0; i < 48000 * 2 / 256; ++i) r.e.render (L.data(), R.data(), 256); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count(); std::printf ("     cpu: %d voice(s), 6 operators, %dx: %.1f %% of one core\n", n, 1 << q, s / 2 * 100); }
    }
    std::printf (failures ? "%d failure(s)\n" : "all good\n", failures); return failures != 0;
}

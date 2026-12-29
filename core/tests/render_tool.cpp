// Offline renderer used by the preset builder and for quality control.
//   singular_render table                      -> parameter table as JSON
//   singular_render render < jobs > stats      -> one statistics line per job, optional WAV
// job line:  outfile|- seconds holdSeconds bpm note forceSeq  index=value index=value ...
#include "singular/Engine.h"
#include "../src/Dsp.h"
#include <ctime>
#include <cstdio>
#include <iostream>
#include <sstream>
using namespace singular;
static void wav (const std::string& f, const std::vector<float>& l, const std::vector<float>& r, int sr) {
    FILE* o = std::fopen (f.c_str(), "wb"); if (! o) return; const uint32_t n = (uint32_t) l.size() * 4; auto w32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, o); }; auto w16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, o); };
    std::fwrite ("RIFF", 1, 4, o); w32 (36 + n); std::fwrite ("WAVEfmt ", 1, 8, o); w32 (16); w16 (1); w16 (2); w32 ((uint32_t) sr); w32 ((uint32_t) sr * 4); w16 (4); w16 (16); std::fwrite ("data", 1, 4, o); w32 (n);
    for (size_t i = 0; i < l.size(); ++i) { w16 ((uint16_t) (int16_t) (clampf (l[i], -1, 1) * 32767)); w16 ((uint16_t) (int16_t) (clampf (r[i], -1, 1) * 32767)); } std::fclose (o);
}
/** ITU-R BS.1770 weighting for 44.1 kHz */
struct KWeight {
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, v1 = 0, v2 = 0;
    double operator() (double x) {
        const double y = 1.5308412300503478 * x - 2.6509799951547297 * x1 + 1.1690790799215869 * x2 + 1.6636551132560204 * y1 - .7125954280732254 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y;
        const double v = y - 2 * u1 + u2 + 1.9891696736297957 * v1 - .9891990357870394 * v2; u2 = u1; u1 = y; v2 = v1; v1 = v; return v;
    }
};
int main (int argc, char** argv) {
    if (argc > 1 && std::string (argv[1]) == "table") { std::puts (paramTableJson().c_str()); return 0; }
    std::string line; const int sr = 44100;
    while (std::getline (std::cin, line)) {
        if (line.empty()) continue;
        std::istringstream in (line); std::string out, kv; float secs, hold, bpm; int note, seq; in >> out >> secs >> hold >> bpm >> note >> seq;
        float wheel = 0, velocity = -1; int sweep = -1; std::vector<float> v; for (auto& p : paramTable()) v.push_back (p.def);
        while (in >> kv) { const auto e = kv.find ('='); const int k = std::stoi (kv.substr (0, e)); const float x = std::stof (kv.substr (e + 1)); if (k == -1) wheel = x; else if (k == -2) velocity = x; else if (k == -3) sweep = (int) x; else if (k == -4) sweep = -2; else v[(size_t) k] = x; }     // -1: mod wheel, -2: a played key of that velocity instead of an audition, -3: this parameter rises to its maximum along the way, -4: the wheel does
        sanitise (v.data()); Engine e; e.prepare (sr); e.setTransport (bpm, false, 0); e.loadState (v.data()); e.modWheel (wheel); if (velocity < 0) e.preview (note, hold, seq != 0);
        const int n = (int) (secs * sr); std::vector<float> l ((size_t) n), r ((size_t) n); std::clock_t t0 = 0; for (int i = 0; i < n; i += 512) { if (sweep != -1) { const float u = clampf ((float) i / (hold * sr) * 1.6f - .3f, 0, 1); if (sweep == -2) e.modWheel (u); else { const auto& p = paramTable()[(size_t) sweep]; e.setParam (sweep, v[(size_t) sweep] + u * (p.max - v[(size_t) sweep])); } }
            if (velocity > 0 && i == 512) e.noteOn (note, velocity); if (velocity > 0 && i >= (int) (hold * sr) && i < (int) (hold * sr) + 512) e.noteOff (note); e.render (l.data() + i, r.data() + i, std::min (512, n - i)); if (i == 0) t0 = std::clock(); }   // the first block also loads the sound
        const double spent = (double) (std::clock() - t0) / CLOCKS_PER_SEC;
        if (out != "-") wav (out, l, r, sr);
        // statistics: peak, loudest-400ms RMS (dB), attack position, 16 log-band energies (dB rel.), stereo width, tail level, temporal movement
        float peak = 0; double best = 0; const int win = sr * 4 / 10; std::vector<double> env; double e2 = 0, sd = 0, md = 0;
        for (int i = 0; i < n; ++i) { peak = std::max ({ peak, std::fabs (l[(size_t) i]), std::fabs (r[(size_t) i]) }); const double p = .5 * (l[(size_t) i] * l[(size_t) i] + r[(size_t) i] * r[(size_t) i]); e2 += p; md += std::pow (l[(size_t) i] + r[(size_t) i], 2); sd += std::pow (l[(size_t) i] - r[(size_t) i], 2); if ((i + 1) % 2205 == 0) { env.push_back (std::sqrt (e2 / 2205)); e2 = 0; } }
        const size_t k = (size_t) (win / 2205); for (size_t i = 0; i + k <= env.size(); ++i) { double s = 0; for (size_t j = 0; j < k; ++j) s += env[i + j] * env[i + j]; best = std::max (best, std::sqrt (s / (double) k)); }
        std::vector<double> bands (16, 0.0), flux; std::vector<double> prev; const int N = 4096;
        for (int s = 0; s + N <= n; s += N) { std::vector<float> re (N), im (N, 0.f); for (int i = 0; i < N; ++i) re[(size_t) i] = (l[(size_t) (s + i)] + r[(size_t) (s + i)]) * (.5f - .5f * std::cos (kTwoPi * i / N)); fft (re.data(), im.data(), N, false);
            std::vector<double> b (16, 0.0); for (int i = 1; i < N / 2; ++i) { const double hz = (double) i * sr / N; const int q = std::clamp ((int) (std::log2 (hz / 25) * 1.68), 0, 15); b[(size_t) q] += re[(size_t) i] * re[(size_t) i] + im[(size_t) i] * im[(size_t) i]; }
            for (int q = 0; q < 16; ++q) bands[(size_t) q] += b[(size_t) q]; if (! prev.empty()) { double d = 0; for (int q = 0; q < 16; ++q) d += std::fabs (std::log10 (b[(size_t) q] + 1e-3) - std::log10 (prev[(size_t) q] + 1e-3)); flux.push_back (d); } prev = b; }
        double tot = 1e-12, fl = 0; for (double b : bands) tot += b; for (double f : flux) fl += f; 
        std::printf ("%g %g %g %g", (double) peak, 20 * std::log10 (best + 1e-9), std::sqrt (sd / (md + 1e-12)), fl / (double) std::max<size_t> (1, flux.size()));
        for (double b : bands) std::printf (" %.2f", 10 * std::log10 (b / tot + 1e-7)); 
        for (size_t i = 0; i < 16; ++i) { const size_t a = i * env.size() / 16; std::printf (" %.4f", env[a]); }
        // quality control: loudness (loudest 400 ms, K-weighted), what is left of it in mono, stereo below 120 Hz, offset, level at the very end, share above 5 kHz, sharpest step, load
        const auto loud = [&] (auto&& pick) { KWeight k[2]; std::vector<double> q; double acc = 0; for (int i = 0; i < n; ++i) { for (int c = 0; c < 2; ++c) { const double y = k[c] (pick (i, c)); acc += y * y; } if ((i + 1) % 2205 == 0) { q.push_back (acc / 2205); acc = 0; } }
            double top = 0; for (size_t i = 0; i + 8 <= q.size(); ++i) { double x = 0; for (size_t j = 0; j < 8; ++j) x += q[i + j]; top = std::max (top, x / 8); } return -.691 + 10 * std::log10 (top + 1e-12); };
        const double stereo = loud ([&] (int i, int c) { return (double) (c ? r : l)[(size_t) i]; }), mono = loud ([&] (int i, int) { return .5 * (l[(size_t) i] + r[(size_t) i]); });
        double lm = 0, ls = 0, ms = 0, sds = 0, dcL = 0, dcR = 0, step = 0, high = 0, all = 1e-12, hz = 0; const double a1 = 1 - std::exp (-2 * 3.14159265 * 120 / sr), a5 = 1 - std::exp (-2 * 3.14159265 * 5000 / sr); double m2 = 0, s2 = 0, h2 = 0;
        for (int i = 0; i < n; ++i) { const double a = l[(size_t) i], b = r[(size_t) i], m = a + b, d = a - b; ms += a1 * (m - ms); m2 += a1 * (ms - m2); sds += a1 * (d - sds); s2 += a1 * (sds - s2); lm += m2 * m2; ls += s2 * s2; dcL += a; dcR += b;
            hz += a5 * (m - hz); h2 += a5 * (m - hz - h2); high += (m - hz) * (m - hz); all += m * m; if (i > 1) step = std::max (step, std::fabs (a - 2 * l[(size_t) i - 1] + l[(size_t) i - 2])); }
        std::printf (" %.2f %.2f %.2f %.4f %.1f %.1f %.3f %.2f\n", stereo, mono - stereo, 10 * std::log10 ((ls + 1e-9) / (lm + 1e-9)), std::max (std::fabs (dcL), std::fabs (dcR)) / n, 20 * std::log10 (env.back() + 1e-6), 10 * std::log10 (high / all + 1e-9), step, 100 * spent / secs); std::fflush (stdout);
    }
}

// Offline renderer used by the preset builder and for quality control.
//   singular_render table                      -> parameter table as JSON
//   singular_render render < jobs > stats      -> one statistics line per job, optional WAV
// job line:  outfile|- seconds holdSeconds bpm note forceSeq  index=value index=value ...
#include "singular/Engine.h"
#include "../src/Dsp.h"
#include <cstdio>
#include <iostream>
#include <sstream>
using namespace singular;
static void wav (const std::string& f, const std::vector<float>& l, const std::vector<float>& r, int sr) {
    FILE* o = std::fopen (f.c_str(), "wb"); if (! o) return; const uint32_t n = (uint32_t) l.size() * 4; auto w32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, o); }; auto w16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, o); };
    std::fwrite ("RIFF", 1, 4, o); w32 (36 + n); std::fwrite ("WAVEfmt ", 1, 8, o); w32 (16); w16 (1); w16 (2); w32 ((uint32_t) sr); w32 ((uint32_t) sr * 4); w16 (4); w16 (16); std::fwrite ("data", 1, 4, o); w32 (n);
    for (size_t i = 0; i < l.size(); ++i) { w16 ((uint16_t) (int16_t) (clampf (l[i], -1, 1) * 32767)); w16 ((uint16_t) (int16_t) (clampf (r[i], -1, 1) * 32767)); } std::fclose (o);
}
int main (int argc, char** argv) {
    if (argc > 1 && std::string (argv[1]) == "table") { std::puts (paramTableJson().c_str()); return 0; }
    std::string line; const int sr = 44100;
    while (std::getline (std::cin, line)) {
        if (line.empty()) continue;
        std::istringstream in (line); std::string out, kv; float secs, hold, bpm; int note, seq; in >> out >> secs >> hold >> bpm >> note >> seq;
        std::vector<float> v; for (auto& p : paramTable()) v.push_back (p.def);
        while (in >> kv) { const auto e = kv.find ('='); v[(size_t) std::stoi (kv.substr (0, e))] = std::stof (kv.substr (e + 1)); }
        sanitise (v.data()); Engine e; e.prepare (sr); e.setTransport (bpm, false, 0); e.loadState (v.data()); e.preview (note, hold, seq != 0);
        const int n = (int) (secs * sr); std::vector<float> l ((size_t) n), r ((size_t) n); for (int i = 0; i < n; i += 512) e.render (l.data() + i, r.data() + i, std::min (512, n - i));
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
        for (size_t i = 0; i < 16; ++i) { const size_t a = i * env.size() / 16; std::printf (" %.4f", env[a]); } std::printf ("\n"); std::fflush (stdout);
    }
}

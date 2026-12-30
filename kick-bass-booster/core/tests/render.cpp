// Writes the groove of every pair as WAV files, "style - kick.wav". Usage: kbb_render <folder>, kbb_render --table for the list of parameters,
// or kbb_render --styles for what Smart Mix hears in each pair of the bank (tab separated): the ranges of Style.cpp come from there
#include "kbb/Smart.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>
using namespace kbb;
int main (int argc, char** argv) {
    if (argc < 2) return 2;
    if (std::string (argv[1]) == "--table") { std::puts (describeJson().c_str()); return 0; }
    if (std::string (argv[1]) == "--styles") {
        const int count = (int) starters().size(); std::vector<std::string> rows ((size_t) count); std::vector<std::thread> crew;
        for (int t = 0; t < 4; ++t) crew.emplace_back ([&, t] { for (int k = t; k < count; k += 4) {
            const auto& s = starters()[(size_t) k]; const auto h = Hearing::of (starterValues (k).data(), s.bpm); const auto o = h.score (styleNamed (s.style)); char line[400];
            std::snprintf (line, sizeof line, "%s\t%s + %s\t%.2f\t%.2f\t%.3f\t%.2f\t%.2f\t%.0f\t%.2f\t%.2f\t%.1f\t%.2f\t%.2f\t%.1f\t%.1f\t%.1f\t%.0f\t%zu", std::string (s.style).c_str(), std::string (s.kick).c_str(), std::string (s.bass).c_str(), (double) h.lead, (double) h.attack, (double) h.shared, (double) h.mud, (double) h.bass.air, (double) h.kick.length, (double) h.apart, (double) h.together, (double) h.bassLeft, (double) h.kick.ring, (double) h.bass.ring, (double) h.kick.rumble, (double) h.bass.lowSide, (double) h.peak, (double) o.total, h.moments.size()); rows[(size_t) k] = line; } });
        for (auto& c : crew) c.join(); std::puts ("style\tname\tlead\tattack\tshared\tmud\tair\tlength\tapart\ttogether\tbassLeft\tkring\tbring\trumble\tlowSide\tpeak\tscore\tmoments"); for (auto& r : rows) std::puts (r.c_str()); return 0;
    }
    for (int k = 0; k < (int) starters().size(); ++k) {
        const auto& s = starters()[(size_t) k]; Engine e; e.loadState (starterValues (k).data()); e.prepare (48000); e.transport (s.bpm, 0, false); e.preview (true);
        const int skip = Engine::latency (48000), n = (int) std::lround (16 * 60 / s.bpm * 48000); std::vector<float> l ((size_t) (n + skip)), r (l.size()); e.render (l.data(), r.data(), n + skip);
        const std::string path = std::string (argv[1]) + "/" + std::string (s.style) + " - " + std::string (s.kick) + ".wav"; std::FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return 1;
        const auto u32 = [&] (std::uint32_t v) { std::fwrite (&v, 4, 1, f); }; const auto u16 = [&] (std::uint16_t v) { std::fwrite (&v, 2, 1, f); };
        std::fwrite ("RIFF", 1, 4, f); u32 (36 + (std::uint32_t) n * 4); std::fwrite ("WAVEfmt ", 1, 8, f); u32 (16); u16 (1); u16 (2); u32 (48000); u32 (192000); u16 (4); u16 (16); std::fwrite ("data", 1, 4, f); u32 ((std::uint32_t) n * 4);
        for (int i = 0; i < n; ++i) for (const auto* c : { &l, &r }) { const auto v = (std::int16_t) std::lround ((*c)[(size_t) (i + skip)] * 32767); std::fwrite (&v, 2, 1, f); }
        std::fclose (f); std::printf ("%s\n", path.c_str());
    }
}

// Writes the groove of every pair as WAV files, "style - kick.wav". Usage: kbb_render <folder>, or kbb_render --table for the list of parameters
#include "kbb/Engine.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
using namespace kbb;
int main (int argc, char** argv) {
    if (argc < 2) return 2;
    if (std::string (argv[1]) == "--table") { std::puts (describeJson().c_str()); return 0; }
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

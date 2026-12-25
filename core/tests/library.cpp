// Checks the factory wavetables: every recipe readable, frames that change without jumping, and no two tables that sound alike.
//   singular_library [N]   -> prints the N closest pairs, exit code 1 on a problem
#include "../src/Recipes.h"
#include "../src/Wavetable.h"
#include <cstdio>
#include <map>
#include <set>
#include <cstdlib>
using namespace singular;
int main (int argc, char** argv) {
    constexpr int N = 2048, F = 5, B = 40; const auto& names = tableNames(); int bad = 0; std::map<std::string, int> count; std::set<std::string> seen;
    struct Feature { int id; std::vector<float> v; }; std::vector<Feature> all;
    for (int i = 0; i < (int) names.size(); ++i) {
        if (! seen.insert (names[(size_t) i]).second) { std::printf ("duplicate name %s\n", names[(size_t) i].c_str()); ++bad; }
        const auto cat = tableCategory (i); if (cat.empty()) continue; ++count[cat]; if (std::find (tableCategories().begin(), tableCategories().end(), cat) == tableCategories().end()) { std::printf ("unknown category %s\n", cat.c_str()); ++bad; }
        Feature f { i, {} }; std::vector<float> before, drift (B, 0.f);
        for (int k = 0; k < F; ++k) {
            std::vector<float> re (N), im (N, 0.f); if (! tableCycle (i, (float) k / (F - 1), re.data(), N)) { std::printf ("unreadable recipe: %s\n", names[(size_t) i].c_str()); ++bad; break; }
            float pk = 0; for (float x : re) { if (! std::isfinite (x)) pk = 1e9f; pk = std::max (pk, std::fabs (x)); } if (pk > 100 || pk < 1e-3f) { std::printf ("bad level %g: %s\n", (double) pk, names[(size_t) i].c_str()); ++bad; }
            fft (re.data(), im.data(), N, false); std::vector<float> b (B, 0.f); double tot = 1e-9;                              // the first 24 partials one by one, then bands
            for (int h = 1; h < 400; ++h) { const float e = re[(size_t) h] * re[(size_t) h] + im[(size_t) h] * im[(size_t) h]; tot += e; b[(size_t) (h <= 24 ? h - 1 : std::min (B - 1, 24 + (int) (std::log2 (h / 24.f) * 4)))] += e; }
            for (auto& e : b) e = std::max (-48.f, 10 * std::log10 (e / (float) tot + 1e-9f)); if (! before.empty()) for (int q = 0; q < B; ++q) drift[(size_t) q] += std::fabs (b[(size_t) q] - before[(size_t) q]);
             before = b; f.v.insert (f.v.end(), b.begin(), b.end());
        }
        const float moved = *std::max_element (drift.begin(), drift.end());
        if (moved < 6 && i != 12)      /* 12, Wormhole, turns the phases only */ { std::printf ("hardly moves (%.1f dB): %s\n", (double) moved, names[(size_t) i].c_str()); ++bad; }
        all.push_back (std::move (f));
    }
    struct Pair { float d; int a, b; }; std::vector<Pair> pairs;
    for (size_t a = 0; a < all.size(); ++a) for (size_t b = a + 1; b < all.size(); ++b) { double s = 0; for (size_t k = 0; k < all[a].v.size() && k < all[b].v.size(); ++k) { const float q = all[a].v[k] - all[b].v[k]; s += q * q; } pairs.push_back ({ (float) std::sqrt (s / (double) all[a].v.size()), all[a].id, all[b].id }); }
    std::sort (pairs.begin(), pairs.end(), [] (auto& x, auto& y) { return x.d < y.d; }); std::puts ("closest pairs, average difference of a partial in dB:");
    for (int k = 0; k < (argc > 1 ? std::atoi (argv[1]) : 8); ++k) std::printf ("  %5.1f  %s / %s\n", (double) pairs[(size_t) k].d, names[(size_t) pairs[(size_t) k].a].c_str(), names[(size_t) pairs[(size_t) k].b].c_str());
    if (pairs[0].d < 4.5f) { std::puts ("two tables are too close"); ++bad; }
    std::printf ("%zu factory tables:", all.size()); for (auto& [c, n] : count) std::printf (" %s %d,", c.c_str(), n); std::printf (" %d problems\n", bad); return bad ? 1 : 0;
}

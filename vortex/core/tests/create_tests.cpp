// Generate, Mutate and the locks: every kind of sound is made many times and listened to by the engine. "create_tests 200" makes 200 of each.
#include "vortex/Create.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace vortex;
static int failures = 0;
template <typename... A> static void check (bool ok, const char* f, A... a) { if (! ok) ++failures; std::printf ("%s ", ok ? "ok  " : "FAIL"); if constexpr (sizeof... (a) > 0) std::printf (f, a...); else std::printf ("%s", f); std::printf ("\n"); std::fflush (stdout); }
/** How far two sounds are from each other, all knobs together. */
static double apart (const Patch& a, const Patch& b) { double q = 0; for (int i = 0; i < P_COUNT; ++i) if (i != P_VOLUME) q += std::abs (toNorm (i, a.values[(size_t) i]) - toNorm (i, b.values[(size_t) i])); for (int i = 0; i < kSteps; ++i) q += .05 * ! (a.steps[(size_t) i] == b.steps[(size_t) i]); for (int i = 0; i < kLinks; ++i) q += .5 * ! (a.links[(size_t) i] == b.links[(size_t) i]); return q; }
static bool same (const Patch& a, const Patch& b) { return a.values == b.values && a.steps == b.steps && a.routes == b.routes && a.links == b.links; }

int main (int argc, char** argv) {
    const int many = argc > 1 ? std::atoi (argv[1]) : 24; Creator c; const Patch init = Patch::init();
    { bool ok = true; for (int i = -1; i < (int) demoPresets().size(); ++i) { const auto p = Patch::preset (i); std::vector<float> flat ((size_t) Patch::kFloats); p.write (flat.data()); ok = ok && same (p, Patch::read (flat.data())); } check (ok, "every factory sound survives the trip to the interface and back"); }
    { bool ok = true; int n[kAreas + 1] {}; for (int i = 0; i < P_COUNT; ++i) ++n[areaOf (i)]; for (int x : n) ok = ok && x > 0; check (ok && areaOf (opParam (5, op::R)) == AreaFm && areaOf (P_FR) == AreaTone && areaOf (P_SROUTE) == AreaSample && areaOf (P_BHI) == AreaGlitch && areaOf (P_SPCDENS) == AreaSpectral && areaOf (P_REVDUCK) == AreaFx && areaOf (P_DEPTH_LAST) == AreaMove && areaOf (P_MACRO) == AreaMacros, "every knob belongs to one part"); }

    // ---- generate
    for (int k = 0; k < kRecipes; ++k) {
        int silent = 0, weak = 0, hot = 0, slow = 0, endless = 0, flat = 0, wrong = 0; double close = 1e9, ms = 0; std::vector<Patch> all;
        for (int i = 0; i < many; ++i) {
            const auto t = std::chrono::steady_clock::now(); all.push_back (c.generate (init, k, (std::uint32_t) (i * 977 + k))); ms += std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t).count(); const auto& p = all.back(); const auto h = c.listen (p, k == 6); const float v = p.values[P_VOLUME];
            silent += h.rms + v < -40; weak += h.rms + v < -23; hot += h.rms + v > -13 || h.peak + v > 3; slow += h.attack > (k == 8 || k == 9 || k == 11 ? .07f : .015f); endless += h.tail > -9; flat += k != 6 && k != 7 && k != 10 && k != 1 && h.move < .12f; wrong += k == 6 && (h.centre > 500 || h.empty < .1f); for (size_t j = 0; j + 1 < all.size(); ++j) close = std::min (close, apart (p, all[j]));
        }
        check (! silent && weak <= many / 24 && ! hot && slow <= many / 24 && endless <= many / 24 && ! flat && ! wrong && close > (k == 4 || k == 6 || k == 7 || k == 10 ? .4 : 1.5), "%-18s %d sounds: %d silent, %d weak, %d too loud, %d slow, %d without end, %d still, %d off range; the two closest are %.1f apart; %.0f ms each", recipe (k).name, many, silent, weak, hot, slow, endless, flat, wrong, close, ms / many);
    }
    { const auto a = c.generate (init, 0, 5), b = Creator().generate (init, 0, 5), other = c.generate (init, 0, 6); check (same (a, b) && ! same (a, other), "the same number gives the same sound, another one gives another"); }

    // ---- locks
    const auto start = Patch::preset (26);                                       // Worm Squelch: a pattern, an LFO, a filter
    for (int a = 0; a < kAreas; ++a) {
        Locks k; k.areas = 1u << a; bool kept = true; int moved = 0; for (int i = 0; i < 6; ++i) for (const auto& p : { c.generate (start, i * 2, (std::uint32_t) i, k), c.mutate (start, { 1, i, 0, 1, 1 }, (std::uint32_t) i, k) }) {
            for (int j = 0; j < P_COUNT; ++j) { const bool eq = p.values[(size_t) j] == start.values[(size_t) j]; if (areaOf (j) == a) kept = kept && eq; else moved += ! eq; } if (a == AreaGlitch) kept = kept && p.steps == start.steps; if (a == AreaMacros) kept = kept && p.routes == start.routes; if (a == AreaMove) kept = kept && p.links == start.links;
            else for (const auto& l : p.links) if (l.on() && areaOf (l.param) == a) { bool was = false; for (const auto& o : start.links) was = was || l == o; kept = kept && was; } }
        check (kept && moved > 100, "%s locked: not one of its knobs moves, the rest does (%d changes)", areaName (a), moved);
    }
    { Locks k; k.params.set (P_CUT); k.params.set (P_VOLUME); bool ok = true; for (int i = 0; i < 8; ++i) for (const auto& p : { c.generate (start, i, 3, k), c.mutate (start, { 1, i % kCharacters, 1, 1, 1 }, 3, k) }) ok = ok && p.values[P_CUT] == start.values[P_CUT] && p.values[P_VOLUME] == start.values[P_VOLUME] && p.values[P_RES] != start.values[P_RES]; check (ok, "single knobs locked: cutoff and volume stay, resonance moves"); }
    { Locks k; k.areas = (1u << kAreas) - 1; k.params.set (P_VOLUME); check (same (c.generate (start, 3, 1, k), start) && same (c.mutate (start, { 1, 0, 1, 1, 1 }, 1, k), start), "everything locked: nothing moves"); }
    { bool ok = true; for (int i = 0; i < kRecipes; ++i) { const auto p = c.generate (start, i, 9); for (int j : { P_QUALITY, P_BEND, P_WHEELFM, P_TOUCHCUT, P_VELAMP }) ok = ok && p.values[(size_t) j] == start.values[(size_t) j]; } check (ok, "quality, bend range and playing response stay the player's"); }

    // ---- mutate
    { check (same (c.mutate (start, { 0, 3, 1, 1, 1 }, 1), start), "amount at zero changes nothing"); double by[3] {}, few = 0, lots = 0; for (int i = 0; i < 16; ++i) { int n = 0; for (float a : { .1f, .4f, .95f }) by[n++] += apart (start, c.mutate (start, { a, 0, 0, .4f, .5f }, (std::uint32_t) i)) / 16; const auto count = [&] (float d) { int k = 0; const auto p = c.mutate (start, { .5f, 0, 0, .3f, d }, (std::uint32_t) i); for (int j = 0; j < P_COUNT; ++j) k += p.values[(size_t) j] != start.values[(size_t) j]; return k; }; few += count (.05f) / 16.; lots += count (1) / 16.; }
      check (by[0] < by[1] * .6 && by[1] < by[2] * .75, "amount: the sound goes further and further (%.1f, %.1f, %.1f)", by[0], by[1], by[2]); check (few * 2 < lots, "density: from %.0f to %.0f knobs moved", few, lots); }
    { const auto mean = [&] (int ch, int i, float speed = 0) { double s = 0; for (int k = 0; k < 16; ++k) s += toNorm (i, c.mutate (start, { .7f, ch, speed, .5f, .8f }, (std::uint32_t) k).values[(size_t) i]) / 16; return s; };
      check (mean (1, P_COMBMIX) > mean (0, P_COMBMIX) + .15 && mean (2, P_RES) > mean (6, P_RES) + .2 && mean (4, P_DRIVE) > mean (6, P_DRIVE) + .2 && mean (4, P_CRUSHMIX) > mean (0, P_CRUSHMIX) + .1 && mean (5, P_MCHAOS) > mean (0, P_MCHAOS) + .1, "the characters pull their own way: Metal rings, Acid resonates, Dirty saturates, Broken disturbs, Clean cleans");
      check (mean (0, lfoParam (0, lfo::Speed), 1) > mean (0, lfoParam (0, lfo::Speed), -1) + .15 && mean (0, P_FD, 1) < mean (0, P_FD, -1) - .05, "speed: LFOs and envelopes get quicker or slower"); }
    { int dead = 0, loud = 0, slow = 0, still = 0, n = 0; for (int i = 0; i < (int) demoPresets().size(); ++i) { const auto from = Patch::preset (i); const bool bass = std::string (demoPresets()[(size_t) i].category) == "Psy Bass"; for (int j = 0; j < std::max (3, many / 8); ++j, ++n) { const auto p = c.mutate (from, { .25f * (float) (1 + j % 4), (i + j) % kCharacters, (float) (j % 3) - 1, .6f, .6f }, (std::uint32_t) (i * 100 + j), {}, bass); const auto h = c.listen (p, bass); const float v = p.values[P_VOLUME]; if (h.rms + v < (std::string (demoPresets()[(size_t) i].category) == "Digital Percussion" ? -33 : -26)) { ++dead; std::printf ("     %s, mutation %d: %.1f dB, from %.1f\n", demoPresets()[(size_t) i].name, j, h.rms + v, c.listen (from, bass).rms + from.values[P_VOLUME]); } loud += h.rms + v > -11; slow += h.attack > std::max (.03f, c.listen (from, bass).attack + .015f); still += same (p, from); } }
      check (! dead && ! loud && slow <= n / 50 && still <= n / 25, "%d mutations of the factory sounds: %d silent, %d too loud, %d slow, %d refused", n, dead, loud, slow, still); }
    { int dead = 0; for (int k = 0; k < kRecipes; ++k) { auto p = c.generate (init, k, 42); for (int i = 0; i < 12; ++i) p = c.mutate (p, { .5f, i % kCharacters, 0, .6f, .6f }, (std::uint32_t) i, {}, k == 6); const auto h = c.listen (p, k == 6); if (h.rms + p.values[P_VOLUME] < -25 || ! h.finite) { ++dead; std::printf ("     %s: %.1f dB, volume %.1f\n", recipe (k).name, h.rms + p.values[P_VOLUME], p.values[P_VOLUME]); } } check (! dead, "twelve mutations in a row: still a sound at the right level, for the %d kinds", kRecipes); }
    std::printf (failures ? "%d failure(s)\n" : "all good\n", failures); return failures != 0;
}

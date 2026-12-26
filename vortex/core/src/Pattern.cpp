#include "vortex/Pattern.h"
#include "vortex/Params.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace vortex {
static const ActionInfo actions[kActions] {
    { "thru", "Thru", "Not used" }, { "stutter", "Stutter", "Number of repeats" }, { "roll", "Roll", "How fast it ends" }, { "reverse", "Reverse", "How far back" }, { "tape", "Tape stop", "How slow it ends" },
    { "scratch", "Scratch", "Width of the movement" }, { "micro", "Micro loop", "How short the loop" }, { "grains", "Grains", "Disorder" }, { "shuffle", "Shuffle", "How far it looks for a slice" }, { "shift", "Shift", "Shift in hertz" } };
const ActionInfo& actionInfo (int i) { return actions[std::clamp (i, 0, kActions - 1)]; }

Step cleanStep (const int* f) {
    const auto to = [] (int v, int lo, int hi) { return (std::int8_t) std::clamp (v, lo, hi); };
    return { to (f[0], 0, kActions - 1), to (f[1], 0, 100), to (f[2], -24, 24), to (f[3], -100, 100), to (f[4], 0, 100), to (f[5], 0, 100), to (f[6], 0, 100), 0 };
}
void stepFields (const Step& s, int* o) { o[0] = s.action; o[1] = s.volume; o[2] = s.pitch; o[3] = s.pan; o[4] = s.chance; o[5] = s.amount; o[6] = s.gate; }

bool routable (int i) { return i >= 0 && i < P_COUNT && ! (i >= P_MACRO && i < P_MACRO + kMacros) && paramTable()[(size_t) i].smoothed(); }
Route cleanRoute (int param, float depth) { if (! routable (param) || ! std::isfinite (depth)) return {}; return { param, std::clamp (depth, -1.f, 1.f) }; }
const std::array<Route, kRoutes>& defaultRoutes() {
    static const auto all = [] {
        std::array<Route, kRoutes> r {}; const auto fill = [&r] (int macro, std::initializer_list<std::pair<int, float>> l) { int k = 0; for (auto [p, d] : l) r[(size_t) (macro * 8 + k++)] = { p, d }; };
        fill (0, { { P_FM, .4f }, { opParam (0, op::Feedback), .55f }, { opParam (1, op::Mod), .2f }, { opParam (1, op::Feedback), .3f }, { opParam (0, op::Mod), .2f } });                       // FM
        fill (1, { { P_MSHIFT, .12f }, { P_MAMT, .3f }, { P_MRISE, .15f }, { P_FOLD, .3f }, { opParam (1, op::Ratio), .12f }, { opParam (2, op::Ratio), -.1f } });                                        // Mutation
        fill (2, { { P_MCHAOS, .85f }, { P_MAMT, .2f }, { P_MDECAY, .25f }, { P_MRISE, .08f } });                                                                                                      // Glitch
        fill (3, { { P_CUT, -.55f }, { P_RES, .6f }, { P_FENV, .12f } });                                                                                                                                // Filter
        fill (4, { { P_DRIVE, .75f }, { P_FOLD, .35f }, { P_VOLUME, -.05f } });                                                                                                                          // Drive
        fill (5, { { opParam (0, op::R), .4f }, { opParam (0, op::D), .3f }, { opParam (1, op::R), .4f }, { opParam (1, op::D), .3f }, { opParam (2, op::D), .3f }, { P_FD, .3f }, { P_FR, .4f }, { P_SR, .4f } });   // Length
        fill (6, { { P_MCHAOS, .35f }, { opParam (0, op::Mod), .4f }, { opParam (0, op::Feedback), .7f }, { P_NOISE, .45f }, { P_MHUMAN, .6f }, { opParam (1, op::Ratio), .27f }, { P_PENV, .1f } });             // Chaos
        fill (7, { { P_MWIDTH, .9f }, { opParam (1, op::Pan), -.3f }, { opParam (2, op::Pan), .3f }, { opParam (0, op::R), .3f }, { P_SR, .3f } });                                                        // Space
        return r; }();
    return all;
}

/** One letter a step: . thru  s stutter  o roll  r reverse  t tape stop  w scratch  m micro loop  g grains  x shuffle  f shift  - silent  ! short gate. Amounts: 0 to 9, or a space for half. */
static Pattern build (const char* name, int length, int rate, const char* letters, const char* amounts = "", std::initializer_list<std::pair<int, int>> pitches = {}) {
    Pattern p { name, length, rate, {} }; const int n = (int) std::strlen (letters), na = (int) std::strlen (amounts); static constexpr char keys[] = ".sortwmgxf";
    for (int i = 0; i < kSteps; ++i) { auto& s = p.steps[(size_t) i]; const char c = letters[i % n], a = na ? amounts[i % na] : ' ';
        if (const char* k = std::strchr (keys, c)) s.action = (std::int8_t) (k - keys);
        if (c == '-') s.volume = 0; if (c == '!') s.gate = 45; if (a != ' ') s.amount = (std::int8_t) ((a - '0') * 11 + 1); }
    for (auto [i, st] : pitches) for (int k = i; k < kSteps; k += 16 << length) p.steps[(size_t) k].pitch = (std::int8_t) st;
    return p;
}
const std::vector<Pattern>& patterns() {                                    // rates: 0 1/4, 1 1/8, 2 1/8T, 3 1/16, 4 1/16T, 5 1/32
    static const std::vector<Pattern> all {
        build ("Clean", 0, 3, "."),
        build ("Rhythmic slices", 0, 3, "!.-!.!-!!-.!-!.!"),
        build ("Hi-tech stutter", 0, 3, ".s..s..o.s..r.so", " 3  5  7 4    68"),
        build ("Relay fill", 1, 3, "............s.so....s...s...r.so", "            3 57    4   5   9 78"),
        build ("Reverse talk", 0, 3, ".r..r..r.r.xr.rx", "", { { 4, 12 }, { 12, -12 } }),
        build ("Broken tape", 0, 3, "...t..w.t..w.r.t", "   9  5 6  7   9"),
        build ("Micro machine", 0, 3, ".mm-m.mm.m-mmsmm", " 35 7 24 6 853 9", { { 2, 7 }, { 6, 12 }, { 11, -5 }, { 14, 12 } }),
        build ("Grain storm", 0, 3, ".g.gg..g.xg.ggso", " 3 58  7  6 795 "),
        build ("Zap shift", 0, 3, ".f.s.f-f.rf.sfff", " 2 5 6 8  4 3579", { { 5, -1 }, { 10, -1 }, { 14, -1 } }),
        build ("Random relay", 0, 3, ".x.xx.xs.xx.xrxo", " 3 57 2  84 6 8 "),
        build ("Core gate 32", 1, 5, "!-!-!!-!s-!-r-!!!-!-!!-!m-m-oo-!", "        5               57  46  "),
        build ("Total mutation", 2, 3, ".s..r..o.x.sm.wt.g.sf.xr.o.s-mso..xr.s.tg.fw.rso.mm-x.sgr.woosot", " 3 5  7  5 64 78 4 63 5  6 5 789"),
    };
    return all;
}
}

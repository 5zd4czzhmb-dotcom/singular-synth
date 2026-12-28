#include "vortex/Pattern.h"
#include "vortex/Params.h"
#include "Modulation.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace vortex {
static const ActionInfo actions[kActions] {
    { "thru", "Thru", "Not used" }, { "stutter", "Stutter", "Number of repeats" }, { "roll", "Roll", "How fast it ends" }, { "reverse", "Reverse", "How far back" }, { "tape", "Tape stop", "How slow it ends" },
    { "scratch", "Scratch", "Width of the movement" }, { "micro", "Micro loop", "How short the loop" }, { "grains", "Grains", "Disorder" }, { "shuffle", "Shuffle", "How far it looks for a slice" }, { "shift", "Shift", "Shift in hertz" } };
const ActionInfo& actionInfo (int i) { return actions[std::clamp (i, 0, kActions - 1)]; }

Step cleanStep (const int* given, int count) {
    int f[kStepFields]; stepFields ({}, f); for (int i = 0; i < std::min (count, kStepFields); ++i) f[i] = given[i];
    const auto to = [] (int v, int lo, int hi) { return (std::int8_t) std::clamp (v, lo, hi); };
    return { to (f[0], 0, kActions - 1), to (f[1], 0, 100), to (f[2], -24, 24), to (f[3], -100, 100), to (f[4], 0, 100), to (f[5], 0, 100), to (f[6], 0, 100), to (f[7], -100, 100), to (f[8], -100, 100), to (f[9], 0, kBands - 1) };
}
void stepFields (const Step& s, int* o) { o[0] = s.action; o[1] = s.volume; o[2] = s.pitch; o[3] = s.pan; o[4] = s.chance; o[5] = s.amount; o[6] = s.gate; o[7] = s.tone; o[8] = s.fm; o[9] = s.band; }

bool routable (int i) { return i >= 0 && i < P_COUNT && ! (i >= P_MACRO && i < P_MACRO + kMacros) && i != P_MORPH && paramTable()[(size_t) i].smoothed(); }
bool linkable (int i) { return routable (i) && (i < P_LFO || i == P_PITCH || (i >= P_VOWMIX && i <= P_VOWENV)); }
Link cleanLink (int source, int param, int via) { if (source <= NoSource || source >= kSources || ! linkable (param)) return {}; return { (std::int8_t) source, (std::int8_t) (via > NoSource && via < kSources ? via : NoSource), (std::int16_t) param }; }
static const SourceInfo sources[kSources] { { "", "-" }, { "lfo1", "LFO 1" }, { "lfo2", "LFO 2" }, { "lfo3", "LFO 3" }, { "lfo4", "LFO 4" }, { "env", "Mod Env" }, { "vel", "Velocity" }, { "wheel", "Mod Wheel" }, { "touch", "Aftertouch" }, { "bend", "Pitch Bend" }, { "key", "Key" }, { "random", "Random" } };
const SourceInfo& sourceInfo (int i) { return sources[i > 0 && i < kSources ? i : 0]; }
int findSource (const char* id) { for (int i = 1; i < kSources; ++i) if (std::string (id) == sources[i].id) return i; return NoSource; }
double lfoBeats (int speed) { static constexpr double b[] { 0, 32, 16, 8, 4, 2, 1.5, 1, .75, .5, 1. / 3, .25, 1. / 6, .125 }; return b[std::clamp (speed, 0, 13)]; }
float lfoShape (int shape, double turns, uint32_t seed) {
    const double whole = std::floor (turns); const float x = (float) (turns - whole); const auto k = (uint32_t) (int64_t) whole * 2654435761u + seed;
    switch (shape) {
        case LSine: return std::sin (2 * kPi * x);
        case LTriangle: return x < .25f ? 4 * x : x < .75f ? 2 - 4 * x : 4 * x - 4;
        case LRampUp: return 2 * x - 1;
        case LRampDown: return 1 - 2 * x;
        case LSquare: return x < .5f ? 1.f : -1.f;
        case LSteps: return chosen (k);
        default: { const float a = chosen (k), b = chosen (k + 2654435761u); return a + (b - a) * x * x * (3 - 2 * x); }
    }
}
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
        fill (7, { { P_MWIDTH, .9f }, { opParam (1, op::Pan), -.3f }, { opParam (2, op::Pan), .3f }, { opParam (0, op::R), .3f }, { P_SR, .3f }, { P_DLYMIX, .35f }, { P_REVMIX, .45f } });                                                        // Space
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
/** Adds the filter, the FM and the bands. Filter: 1 to 9 low-pass, more and more closed; a to i high-pass. FM: 1 to 9 more, a to i less. Bands: L M H, l low + mid, h mid + high, x low + high. */
static Pattern shade (Pattern p, const char* tone, const char* fm, const char* bands = "", bool held = false) {
    const auto at = [] (const char* s, int i) { const int n = (int) std::strlen (s); return n ? s[i % n] : '.'; }; const auto level = [] (char c) { return c >= '1' && c <= '9' ? (c - '0') * 11 + 1 : c >= 'a' && c <= 'i' ? -((c - 'a' + 1) * 11 + 1) : 0; };
    static constexpr char names[] = ".LMHlhx"; p.held = held; for (int i = 0; i < kSteps; ++i) { auto& s = p.steps[(size_t) i]; s.tone = (std::int8_t) -level (at (tone, i)); s.fm = (std::int8_t) level (at (fm, i)); if (const char* k = std::strchr (names, at (bands, i))) s.band = (std::int8_t) (k - names); }
    return p;
}
/** Three busy bars, then one where the low band is muted; the FM keeps the rest moving until the two closing steps bring everything back. */
static Pattern lowBreak() {
    static constexpr int bar = 16; auto p = build ("Low break", 2, 3, "......s.......o.......s.....s.o.......s.......o...............so", " 4 6  3 7");
    for (int i = 0; i < kSteps; ++i) { auto& s = p.steps[(size_t) i]; if (i % (4 * bar) < 3 * bar || s.action != Thru) continue; s.volume = 0; s.band = LowBand; s.fm = (std::int8_t) (i % 2 ? 45 : i % 4 ? 25 : 0); }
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
        shade (build ("Frequency cuts", 0, 3, ".--.-s.--.-o.-ss", "     5     4  68"), "", "", ".HM.lhH.xM.H.LhM"),
        shade (build ("Filter relay", 0, 3, "......s....r..so", "      4       58"), "5.3a7.2c6.4d.b13", ""),
        shade (build ("Long note lead", 0, 3, "..!.s.!...!s..!o", "    2      4   5", { { 3, 12 }, { 5, 3 }, { 7, 7 }, { 9, 12 }, { 10, 10 }, { 13, 3 }, { 14, 12 } }), "3.5.1.4.2.5.3.1.", "a.3.6.b.4.8.2.59", "", true),
        shade (build ("Long note acid", 0, 3, "..!-..!..-!..s.!", "             2  ", { { 2, 12 }, { 5, 3 }, { 6, 12 }, { 8, 0 }, { 11, 10 }, { 14, 7 } }), "6358472653847153", "", "", true),
        shade (build ("Long note cutter", 0, 3, "!-!.s-!r!-m.!-so", "    3     6   48", { { 3, 12 }, { 8, 7 }, { 11, 12 } }), "4.c.2.e.6.b.d.1.", "2.7.4.b.9.3.6.8.", "....h......h..M.", true),
        shade (build ("Long note rush", 1, 5, "!.!!-.!.!-!!.!-!!.!!-s!.m!-!o!.o", "                     3  7   4  4", { { 6, 12 }, { 13, 7 }, { 19, 12 }, { 22, 3 }, { 27, 10 }, { 30, 12 } }), "2.4..5.3.b..6.2.3.a..4.1.5..c.2.", "3.5..8.2.6..4.9.", "", true),
        lowBreak(),        // four bars, the bass leaves for the last one
        shade (build ("Long note binary", 0, 3, "!.!-!.!!!-!.!s!o", "             4 6", { { 2, 12 }, { 4, 7 }, { 7, 12 }, { 10, 7 }, { 12, 12 }, { 14, 24 } }), "3.5.2.6.4.5.2.4.", "4.7.2.8.5.6.3.9.", "", true),
        // for the 200: dry cuts, bursts, bands at war; the "Long note" ones are drawn with a single note
        build ("Surgeon bar", 0, 3, "!!-!s!-!m!-!!so-", "    6   8    57 "),
        build ("Triplet collapse", 0, 4, "!!-!s!-!!-o!!-!r", "    5     7    6"),
        build ("Grain cutter", 0, 3, ".g-g.gm-g.g-mgg-", " 6 8 47 5 9 638 "),
        build ("Tape crash", 0, 3, "......t..r.t.woo", "      7  5 6 868"),
        build ("Data burst", 1, 5, "!-!!-!s-!-m!-!!-f-!-!!s-m-!x!-!!", "      7   6     4     8 5  6    "),
        build ("Shift relay", 0, 3, "f.-f.f-ff.s-f.fo", "3  5 7 28 6 4 97"),
        build ("Bone rattle", 0, 3, "m.-mm-s.m-mmso-m", "4  68 5 7 3967 8"),
        build ("Scramble 64", 2, 3, "x..s.m-.x.o.f.-s!.m.x-.g..s.r.oo..f.m-x.s.!-g.m.t..w!-s.x.oosom-", "5  6 7  4 8 3  7  6 5  8  4 6 57"),
        shade (build ("Long note scalpel", 0, 3, "!!-!!.-!m!-!s!-!", "        6   7   ", { { 1, 12 }, { 4, 3 }, { 7, 12 }, { 9, 7 }, { 13, 15 }, { 15, 12 } }), "2.8.4.6.1.7.3.9.", "6.3.8.2.7.4.9.1.", "", true),
        shade (build ("Long note swarm", 1, 5, "!!-!!!-!!-!!s!-!!!-!-!!!-!!-m!!o", "            6               8  7", { { 4, 12 }, { 7, 1 }, { 11, 13 }, { 15, 12 }, { 20, 7 }, { 23, 19 }, { 27, 12 }, { 30, 24 } }), "4.7.2.9.5.3.8.6.", "", "", true),
        shade (build ("Long note mouth", 0, 3, "!.!.!!.!.!!.!s!.", "             5  ", { { 5, 12 }, { 10, 3 }, { 15, 12 } }), "8c5a7f3b6e4d9a5c", "3.7.5.2.8.4.6.9.", "", true),
        shade (build ("Long note void", 0, 3, "!--!-s--!-m--!o-", "     8    5   7 ", { { 3, 12 }, { 8, 1 }, { 13, 13 } }), "2..5.7..3.6..41.", "7..4.8..5.9..63.", "", true),
        shade (build ("Long note triplet", 0, 4, "!!!-!!!s!!-!!!!o", "       6       8", { { 2, 12 }, { 5, 7 }, { 8, 12 }, { 11, 3 }, { 14, 24 } }), "2.5.8.3.6.9.4.7.", "5.2.7.3.8.4.6.1.", "", true),
        shade (build ("Band war", 0, 3, ".s-m.s-x.m-s.xs-", " 5 7 6 4 8 5 763"), "", "", ".hLH.MHh.HLM.hHL"),
    };
    return all;
}
}

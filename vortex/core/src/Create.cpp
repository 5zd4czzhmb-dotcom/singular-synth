#include "vortex/Create.h"
#include "vortex/Bass.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace vortex {
// ---------------------------------------------------------------- a sound as data
Patch Patch::init() { return preset (-1); }
Patch Patch::preset (int index) {
    Patch p; presetState (index, p.values.data()); p.routes = defaultRoutes(); const auto& all = demoPresets(); if (index < 0 || index >= (int) all.size()) return p;
    const auto& from = all[(size_t) index]; p.steps = patterns()[(size_t) from.pattern].steps; for (size_t k = 0; k < std::min (from.links.size(), p.links.size()); ++k) p.links[k] = cleanLink (from.links[k].source, from.links[k].param, from.links[k].via); return p;
}
void Patch::write (float* o) const {
    o = std::copy (values.begin(), values.end(), o); for (auto& s : steps) { int f[kStepFields]; stepFields (s, f); o = std::copy (f, f + kStepFields, o); }
    for (auto& r : routes) { *o++ = (float) r.param; *o++ = r.depth; } for (auto& l : links) { *o++ = l.source; *o++ = l.param; *o++ = l.via; }
}
Patch Patch::read (const float* in) {
    Patch p; const auto whole = [&] { const float x = *in++; return std::isfinite (x) ? (int) std::clamp (x, -1e6f, 1e6f) : 0; };
    for (int i = 0; i < P_COUNT; ++i) p.values[(size_t) i] = sanitise (i, *in++); for (auto& s : p.steps) { int f[kStepFields]; for (int& x : f) x = whole(); s = cleanStep (f); }
    for (auto& r : p.routes) { const int i = whole(); r = cleanRoute (i, *in++); } for (auto& l : p.links) { const int s = whole(), i = whole(), v = whole(); l = cleanLink (s, i, v); } return p;
}

const char* areaName (int a) { static constexpr const char* n[] { "FM", "Shape & filter", "Sample", "Glitch", "Spectral", "FX", "LFO & matrix", "Macros" }; return a >= 0 && a < kAreas ? n[a] : ""; }
int areaOf (int i) {
    if (i <= P_NOISECOL || i == P_PENV || i == P_PDEC || i == P_PLAY || i == P_VOICES || i == P_GLIDE || i == P_VELFM || i == P_FMOUT || i == P_PITCH || (i >= P_CURVE && i <= P_CURVE_LAST) || i == P_PCURVE) return AreaFm; if ((i >= P_VOWMIX && i <= P_VOWENV) || i == P_FCURVE) return AreaTone; if (i == P_SCURVE) return AreaSample; if (i == P_MCURVE) return AreaMove; if (i >= P_CRUSHCLEAN && i <= P_PLACE_LAST) return AreaFx; if (ofPlayer (i)) return NoArea;
    if (i <= P_FR) return AreaTone; if (i <= P_VOLUME) return NoArea; if (i <= P_SROUTE) return AreaSample; if (i <= P_MSHIFT) return AreaGlitch; if (i <= P_MACRO_LAST) return AreaMacros; if (i <= P_BHI) return AreaGlitch; if (i <= P_SPCDENS) return AreaSpectral; if (i <= P_REVDUCK) return AreaFx; return AreaMove;
}
static const Recipe recipes[kRecipes] { { "FM Screech", "FM Screech" }, { "Metallic", "Metallic" }, { "Alien", "Alien" }, { "Neuro", "Neuro" }, { "Acid", "Acid" }, { "Glitch", "Glitch" }, { "Psy Bass", "Psy Bass" }, { "Hi-Tech Stab", "Hi-Tech Stab" }, { "Vocal Mutation", "Vocal Mutation" }, { "Experimental FX", "Experimental FX" }, { "Digital Percussion", "Digital Percussion" }, { "Rhythmic Texture", "Texture" } };
enum { RScreech, RMetallic, RAlien, RNeuro, RAcid, RGlitch, RBass, RStab, RVocal, RFx, RPerc, RTexture };
const Recipe& recipe (int i) { return recipes[std::clamp (i, 0, kRecipes - 1)]; }
static const Character characters[kCharacters] { { "Free" }, { "Metal" }, { "Acid" }, { "Alien" }, { "Dirty" }, { "Broken" }, { "Clean" } };
enum { CFree, CMetal, CAcid, CAlien, CDirty, CBroken, CClean };
const Character& character (int i) { return characters[std::clamp (i, 0, kCharacters - 1)]; }

// ---------------------------------------------------------------- tools of the recipes
namespace {
struct Dice {
    std::uint64_t s; explicit Dice (std::uint32_t seed) : s (seed * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull) {}
    std::uint32_t next() { s += 0x9E3779B97F4A7C15ull; auto z = s; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return (std::uint32_t) ((z ^ (z >> 31)) >> 32); }
    float one() { return (float) (next() >> 8) / 16777216.f; }
    float in (float a, float b) { return a + (b - a) * one(); }
    float times (float a, float b) { return a * std::pow (b / a, one()); }        // even in octaves
    bool maybe (float chance) { return one() < chance; }
    int below (int n) { return (int) (one() * (float) n); }
    float swing() { return one() + one() - 1; }                                    // -1 to 1, mostly small
    float of (std::initializer_list<float> l) { return l.begin()[below ((int) l.size())]; }
    int whole (std::initializer_list<int> l) { return l.begin()[below ((int) l.size())]; }
};
enum Pace { S2 = 5, S4 = 7, S8 = 9, S8T, S16, S16T, S32 };                        // choices of the speed of an LFO
enum Cutting { Uncut, Light, Heavy, Held };                                        // how much the glitch sequencer does

struct Maker {
    Patch p = Patch::init(); Dice& d; int nextLink = 0;
    explicit Maker (Dice& dice) : d (dice) { for (int o = 0; o < kOps; ++o) set (opParam (o, op::On), 0); }
    void set (int i, float v) { p.values[(size_t) i] = sanitise (i, v); }
    float get (int i) const { return p.values[(size_t) i]; }
    int choice (int i) const { return (int) get (i); }
    struct Env { float a, d, s, r; };
    void op_ (int n, float ratio, float level, float mod, Env e, int wave = Sine, float fb = 0, int mode = PM, float pan = 0, float fine = 0) {
        const auto at = [&] (int f, float v) { set (opParam (n - 1, f), v); }; at (op::On, 1); at (op::Ratio, ratio); at (op::Level, level); at (op::Mod, mod); at (op::A, e.a); at (op::D, e.d); at (op::S, e.s); at (op::R, e.r); at (op::Wave, (float) wave); at (op::Feedback, fb); at (op::Mode, (float) mode); at (op::Pan, pan); at (op::Fine, fine);
    }
    void filter (int type, float cut, float res, float env, float decay, float sustain = 0) { set (P_FTYPE, (float) type); set (P_CUT, cut); set (P_RES, res); set (P_FENV, env); set (P_FD, decay); set (P_FS, sustain); }
    void lfo_ (int l, int shape, int speed, int start) { set (lfoParam (l - 1, lfo::Shape), (float) shape); set (lfoParam (l - 1, lfo::Speed), (float) speed); set (lfoParam (l - 1, lfo::Start), (float) start); }
    void link (int source, int param, float depth, int via = NoSource) { if (nextLink >= kLinks) return; p.links[(size_t) nextLink] = cleanLink (source, param, via); set (P_DEPTH + nextLink++, depth); }
    int fast() { return d.whole ({ S16, S16, S16, S32, S32, S8, S16T }); }
    void echo (float mix) { set (P_DLYMIX, mix); set (P_DLYTIME, (float) d.whole ({ 3, 5, 5, 6, 8 })); set (P_DLYFB, d.in (.25f, .5f)); set (P_DLYTONE, d.in (.05f, .4f)); set (P_DLYDUCK, d.in (.3f, .6f)); }
    void room (float mix) { set (P_REVMIX, mix); set (P_REVSIZE, d.in (.2f, .5f)); set (P_REVDECAY, d.in (.35f, 1)); set (P_REVCUT, d.in (300, 600)); set (P_REVDUCK, d.in (.4f, .7f)); }
    void crush (float mix) { set (P_CRUSHMIX, mix); set (P_CRUSHBITS, d.in (5, 10)); set (P_CRUSHRATE, d.times (6000, 20000)); }
    void comb (float mix, std::initializer_list<float> tunes) { set (P_COMBMIX, mix); set (P_COMBTUNE, d.of (tunes)); set (P_COMBRING, d.in (.3f, .65f)); set (P_COMBTONE, d.times (4000, 11000)); }
    /** Rhythm: a motif of eight steps that comes back, strong beats mostly left alone, a fill at the end of the bar. Held: one long note is enough, each step plays it again at its own pitch. */
    void cut (int how) {
        if (how == Uncut) return; const bool held = how == Held; const float busy = how == Light ? .3f : how == Heavy ? .62f : .42f;
        static constexpr int families[8][4] { { Stutter, Stutter, Roll, Reverse }, { Stutter, MicroLoop, MicroLoop, Shift }, { Reverse, Shuffle, Stutter, MicroLoop }, { Grains, Stutter, Shuffle, Reverse }, { Stutter, Roll, TapeStop, Shift }, { MicroLoop, Stutter, Reverse, Grains }, { Scratch, Reverse, Stutter, Roll }, { Shuffle, Stutter, Stutter, Shift } };
        const auto& family = families[d.below (8)]; const float third = d.of ({ 3, 3, 4, 1 }), scale[] { 12, 12, 7, third, 10, -12, 0, 24 };
        const auto one = [&] (int k) {
            Step s; const bool strong = k % 4 == 0; if (held && ! strong && d.maybe (.16f)) { s.volume = 0; return s; }
            if (d.maybe (strong ? busy * .3f : busy)) { s.action = (std::int8_t) family[d.below (4)]; s.amount = (std::int8_t) d.in (20, 88); } else if (d.maybe (held ? .42f : .15f)) s.gate = (std::int8_t) d.of ({ 35, 45, 55, 65 });
            if (held && ! strong && d.maybe (.5f)) s.pitch = (std::int8_t) scale[d.below (8)]; if (held ? d.maybe (.75f) : how == Heavy && d.maybe (.3f)) s.tone = (std::int8_t) (d.maybe (.78f) ? -d.in (12, 68) : d.in (12, 48));
            if (d.maybe (held ? .6f : .25f)) s.fm = (std::int8_t) d.in (-45, 85); if (s.action != Thru && d.maybe (.2f)) s.band = (std::int8_t) d.whole ({ MidBand, HighBand, MidHigh }); if (how == Heavy && d.maybe (.15f)) s.chance = (std::int8_t) d.of ({ 60, 80 }); return s;
        };
        std::array<Step, 8> motif; for (int k = 0; k < 8; ++k) motif[(size_t) k] = one (k); if (motif[0].volume < 100) motif[0] = {};
        for (int i = 0; i < 32; ++i) p.steps[(size_t) i] = i % 16 > 8 && i % 8 && d.maybe (i > 15 ? .4f : .25f) ? one (i) : motif[(size_t) (i % 8)];
        for (int i : { 15, 31 }) { auto& s = p.steps[(size_t) i]; s = {}; s.action = d.maybe (.6f) ? Roll : Stutter; s.amount = (std::int8_t) d.in (45, 95); s.fm = (std::int8_t) d.in (0, 60); } for (int i = 32; i < kSteps; ++i) p.steps[(size_t) i] = p.steps[(size_t) (i % 32)];
        set (P_MLEN, d.maybe (.6f) ? 1.f : 0.f); set (P_MRATE, 3); set (P_MRES, d.in (.35f, .7f)); if (d.maybe (.35f)) set (P_MSWEEP, d.in (-.4f, .5f)); if (d.maybe (.3f)) set (P_MRISE, d.of ({ 1, 2, -1, 3, 12 })); if (d.maybe (.3f)) set (P_MDECAY, d.in (.1f, .4f)); if (how == Heavy) set (P_MCHAOS, d.in (.05f, .3f));
        if (held) { set (P_MRETRIG, 1); set (P_MNOTES, 1); set (P_MSTART, WithNote); }
    }
};

/** A hi-tech lead: short attack, one main tone, modulators that move on the grid. */
void lead (Maker& m, float hard) {
    auto& d = m.d; const int algo = d.whole ({ 0, 0, 3, 4, 8, 9 }); m.set (P_ALGO, (float) algo); const float body = d.in (.6f, .9f);
    m.op_ (1, 1, 1, 0, { .0005f, d.in (.15f, .4f), body, d.in (.03f, .06f) }, d.whole ({ Sine, Sine, Saw, Square }));
    m.op_ (2, d.of ({ 1, 2, 2, 3, 4, 1.5f, 5 }), d.in (.85f, 1), d.in (2.6f, 6) * hard, { .0005f, d.in (.08f, .3f), d.in (.3f, .65f), .04f }, Sine, d.in (0, .35f));
    m.op_ (3, d.of ({ 3, 5, 6, 7, 9, 11 }), d.in (.7f, .95f), d.in (1.4f, 3.8f) * hard, { .0005f, d.in (.05f, .16f), d.in (.12f, .4f), .04f }, Sine, d.in (.1f, .55f));
    if (algo == 9) { m.op_ (4, d.of ({ 1, 2, .5f }), d.in (.6f, .9f), 0, { .0005f, .3f, body, .04f }, d.whole ({ Sine, Saw }), 0, PM, 0, d.in (3, 9)); m.op_ (5, d.of ({ 2, 3, 7 }), .85f, d.in (2, 5) * hard, { .0005f, d.in (.06f, .2f), d.in (.2f, .5f), .04f }); }
    else if (d.maybe (.4f)) m.op_ (4, d.of ({ .5f, 8, 13, 4 }), d.in (.5f, .85f), d.in (.8f, 2.6f), { .0005f, d.in (.04f, .12f), d.in (0, .3f), .04f }, Sine, d.in (0, .3f));
    m.set (P_PLAY, Mono); m.set (P_GLIDE, d.in (0, .045f)); if (d.maybe (.35f)) { m.set (P_PENV, d.of ({ 12, 12, 24, 7, -12 })); m.set (P_PDEC, d.in (.012f, .04f)); }
}
void screech (Maker& m) {
    auto& d = m.d; lead (m, 1); m.set (P_FOLD, d.maybe (.7f) ? d.in (.08f, .35f) : 0); m.set (P_DRIVE, d.in (.22f, .55f)); m.filter (d.whole ({ LP24, LP24, LP24, LP12, BP }), d.times (1500, 5600), d.in (.35f, .68f), d.in (10, 34), d.in (.05f, .2f), d.in (.1f, .4f));
    m.lfo_ (1, LSteps, m.fast(), WithSong); m.lfo_ (2, d.whole ({ LRampDown, LRampDown, LSquare, LTriangle }), d.whole ({ S16, S32, S8 }), d.whole ({ WithSong, WithNote }));
    m.link (Lfo1, opParam (1, op::Mod), d.in (.14f, .34f)); m.link (Lfo2, P_CUT, d.in (.1f, .24f)); if (d.maybe (.5f)) m.link (Lfo1, opParam (2, op::Ratio), d.in (.08f, .24f)); if (d.maybe (.35f)) m.link (Lfo2, opParam (2, op::Feedback), d.in (.15f, .35f));
    if (d.maybe (.3f)) m.echo (d.in (.08f, .2f)); if (d.maybe (.2f)) m.crush (d.in (.15f, .4f)); if (d.maybe (.25f)) m.comb (d.in (.15f, .35f), { 0, 7, 12, 19 }); m.cut (d.whole ({ Uncut, Uncut, Light, Held, Held }));
}
void metallic (Maker& m) {
    auto& d = m.d; m.set (P_ALGO, (float) d.whole ({ 7, 2, 11, 1 })); const float ring = d.times (.05f, .45f), strange[] { 1.41f, 2.76f, 3.53f, 5.41f, 6.27f, 7.13f, 8.77f, 11.3f }; const auto odd = [&] { return strange[d.below (8)]; };
    m.op_ (1, 1, 1, 0, { .0003f, ring, 0, ring * .5f }, d.whole ({ Sine, Sine, Square, Triangle })); m.op_ (2, odd(), .95f, d.in (2.5f, 6), { .0003f, ring * d.in (.3f, .8f), 0, .05f }, Sine, d.in (0, .45f), d.whole ({ PM, PM, PM, Ring }));
    m.op_ (3, odd(), .85f, d.in (1.2f, 4), { .0003f, ring * d.in (.2f, .5f), 0, .04f }, Sine, d.in (0, .4f)); m.op_ (4, odd(), .8f, d.in (1.5f, 4), { .0003f, ring * .4f, 0, .04f }); m.op_ (5, odd(), .6f, d.in (0, 2), { .0003f, ring * .6f, 0, .05f }, Sine, 0, PM, d.in (-.4f, .4f)); m.op_ (6, odd(), .8f, d.in (1, 3.5f), { .0003f, ring * .35f, 0, .04f });
    m.comb (d.in (.2f, .65f), { 0, 7, 12, 19, -12, 24 }); m.set (P_NOISE, d.maybe (.4f) ? d.in (.1f, .28f) : 0); m.set (P_DRIVE, d.in (0, .35f)); if (d.maybe (.5f)) m.filter (HP, d.times (90, 260), d.in (.1f, .4f), 0, .1f); m.set (P_VELFM, d.in (.2f, .5f));
    m.lfo_ (1, LSteps, m.fast(), WithSong); m.link (Lfo1, P_COMBTUNE, d.in (.08f, .3f)); m.link (d.maybe (.5f) ? FromRandom : Lfo1, opParam (1, op::Ratio), d.in (.05f, .25f)); if (d.maybe (.4f)) m.link (Lfo1, opParam (0, op::D), d.in (.06f, .18f)); if (d.maybe (.5f)) m.echo (d.in (.1f, .24f)); m.cut (d.whole ({ Uncut, Uncut, Light, Heavy }));
}
void alien (Maker& m) {
    auto& d = m.d; m.set (P_ALGO, (float) d.whole ({ 10, 11, 5 })); const float hold = d.in (.6f, .95f); const int wave = d.whole ({ Sine, Saw, Triangle, Square });
    m.op_ (1, 1, 1, 0, { .001f, .3f, hold, .05f }, wave, 0, PM, -.3f); m.op_ (2, d.of ({ 1, 1.5f, 2, .5f }), .9f, 0, { .001f, .3f, hold, .05f }, d.whole ({ Sine, Square, Saw }), 0, PM, .3f, d.in (4, 11)); if (m.get (P_ALGO) != 11) m.op_ (3, d.of ({ 2, 3, 1.25f }), .5f, 0, { .001f, .2f, hold * .7f, .05f }); else m.op_ (3, d.of ({ .5f, 1.5f, 2.5f, 3 }), .9f, d.in (2, 6), { .001f, .25f, .5f, .05f }, d.whole ({ Sine, Triangle }));
    m.op_ (4, d.of ({ .5f, .75f, 1.5f, 2.5f }), .95f, d.in (2.5f, 6.5f), { .001f, .3f, d.in (.4f, .8f), .05f }, d.whole ({ Triangle, Sine })); m.op_ (6, d.of ({ .5f, 1.5f, 3.5f }), .9f, d.in (2, 5), { .001f, .25f, .5f, .05f }, Sine, d.in (0, .3f)); if (d.maybe (.6f)) m.op_ (5, d.of ({ 1.5f, 2, 4.5f }), .8f, d.in (1, 3), { .001f, .2f, .4f, .05f }, Sine, d.in (.1f, .4f), d.whole ({ PM, FM }));
    m.filter (d.whole ({ BP, BP, LP24, Notch }), d.times (600, 1700), d.in (.4f, .68f), d.in (6, 20), d.in (.06f, .2f), .3f); m.set (P_DRIVE, d.in (.25f, .6f)); m.set (P_PLAY, Mono); m.set (P_GLIDE, d.in (.02f, .1f));
    m.lfo_ (1, LSteps, d.whole ({ S16, S8, S16T, S8T }), WithSong); m.lfo_ (2, d.whole ({ LDrift, LTriangle, LSine }), d.whole ({ S4, S8, S2 }), WithSong); m.link (Lfo1, P_CUT, d.in (.1f, .22f)); m.link (Lfo2, opParam (3, op::Mod), d.in (.12f, .4f)); m.link (Lfo1, opParam (3, op::Ratio), d.in (.05f, .2f)); if (d.maybe (.4f)) m.link (Lfo2, P_PITCH, d.in (.01f, .05f));
    if (d.maybe (.3f)) { m.set (P_SPC, 1); m.set (P_SPCSIZE, 1); m.set (P_SPCFORM, d.of ({ -9, -7, 5, 7, 12 })); m.set (P_SPCSTRETCH, d.in (-.25f, .3f)); m.link (Lfo1, P_SPCFORM, d.in (.08f, .25f)); } else if (d.maybe (.5f)) m.comb (d.in (.2f, .45f), { 0, 5, 12, -5 }); if (d.maybe (.35f)) m.echo (d.in (.08f, .2f)); m.cut (d.whole ({ Uncut, Light, Held, Held }));
}
void neuro (Maker& m) {
    auto& d = m.d; m.set (P_ALGO, 11); const float hold = d.in (.8f, 1); m.op_ (1, 1, 1, 0, { .0008f, .3f, hold, .04f }, d.whole ({ Saw, Saw, Square }), d.in (0, .2f), PM, -.25f, -d.in (4, 10)); m.op_ (2, d.of ({ 1, 1, .5f, 2 }), .9f, 0, { .0008f, .3f, hold, .04f }, d.whole ({ Saw, Square, Sine }), 0, PM, .25f, d.in (4, 10));
    m.op_ (3, d.of ({ .5f, 1, 1, 2, 3 }), .9f, d.in (.8f, 3), { .0008f, .3f, d.in (.6f, .9f), .04f }, Sine, d.in (0, .4f)); if (d.maybe (.5f)) m.op_ (4, d.of ({ 1, 2, 5 }), .8f, d.in (.8f, 2.4f), { .0008f, .2f, .6f, .04f });
    m.set (P_FOLD, d.in (.05f, .3f)); m.set (P_DRIVE, d.in (.45f, .72f)); m.filter (d.whole ({ LP24, Notch, BP, LP12 }), d.times (500, 1900), d.in (.45f, .75f), d.in (0, 14), .12f); m.set (P_SUB, d.in (.15f, .4f)); m.set (P_PLAY, d.whole ({ Mono, Legato })); m.set (P_GLIDE, d.in (.02f, .07f)); m.set (P_PITCH, d.of ({ 0, 0, -12 }));
    m.lfo_ (1, d.whole ({ LSine, LTriangle, LRampDown, LSteps }), d.whole ({ S8, S8T, S16, S16T }), d.whole ({ WithSong, WithNote })); m.lfo_ (2, LSteps, m.fast(), WithSong); m.link (Lfo1, P_CUT, d.in (.12f, .28f)); m.link (Lfo2, opParam (2, op::Mod), d.in (.15f, .35f)); if (d.maybe (.5f)) m.link (Lfo1, P_FOLD, d.in (.1f, .3f));
    m.set (P_PUNCHAMT, d.in (.25f, .55f)); m.set (P_EQLOW, d.in (0, 2.5f)); m.set (P_EQHIGH, d.in (0, 4)); m.set (P_WIDEMONO, d.in (120, 220)); if (d.maybe (.6f)) { m.set (P_PHASMIX, d.in (.25f, .55f)); m.set (P_PHASRATE, d.in (.3f, 3)); m.set (P_PHASRES, d.in (.4f, .7f)); } if (d.maybe (.25f)) m.crush (d.in (.12f, .3f)); m.cut (d.whole ({ Uncut, Light, Held, Held }));
}
void acid (Maker& m) {
    auto& d = m.d; m.set (P_ALGO, 2); const float hold = d.in (.4f, .8f); m.op_ (1, 1, 1, 0, { .0005f, d.in (.15f, .4f), hold, .03f }, d.whole ({ Saw, Saw, Square })); m.op_ (2, d.of ({ 1, 2, 3, .5f }), d.in (.6f, .95f), d.in (.5f, 2.2f), { .0005f, d.in (.08f, .25f), d.in (0, .3f), .03f }, Sine, d.in (0, .3f));
    if (d.maybe (.35f)) { m.op_ (3, d.of ({ 1, .5f, 2 }), .6f, 0, { .0005f, .25f, hold, .03f }, Square, 0, PM, 0, d.in (3, 8)); m.op_ (4, d.of ({ 2, 3 }), .7f, d.in (.5f, 2), { .0005f, .15f, .2f, .03f }); }
    m.filter (d.whole ({ LP24, LP24, LP24, LP12 }), d.times (260, 900), d.in (.66f, .88f), d.in (26, 48), d.in (.07f, .24f), d.in (0, .2f)); m.set (P_DRIVE, d.in (.38f, .66f)); m.set (P_FOLD, d.maybe (.35f) ? d.in (.05f, .2f) : 0); m.set (P_PLAY, d.whole ({ Mono, Legato })); m.set (P_GLIDE, d.in (.03f, .085f)); m.set (P_FKEY, d.in (0, .5f));
    m.lfo_ (1, d.whole ({ LSteps, LSteps, LRampDown }), d.whole ({ S16, S16, S8, S16T }), WithSong); m.link (Lfo1, P_CUT, d.in (.08f, .22f)); m.link (Lfo1, opParam (1, op::Mod), d.in (.05f, .2f)); if (d.maybe (.5f)) { m.lfo_ (2, LDrift, S2, WithSong); m.link (Lfo2, P_RES, d.in (.04f, .12f)); } m.link (FromVelocity, P_CUT, d.in (.02f, .1f)); if (d.maybe (.45f)) m.echo (d.in (.08f, .22f)); if (d.maybe (.2f)) m.crush (d.in (.12f, .3f)); m.cut (d.whole ({ Uncut, Uncut, Held, Held, Light }));
}
void glitch (Maker& m) {
    auto& d = m.d; lead (m, d.in (.6f, 1.2f)); m.set (P_FOLD, d.in (0, .3f)); m.set (P_DRIVE, d.in (.15f, .5f)); m.filter (d.whole ({ LP24, LP12, BP, HP, FOff }), d.times (900, 4500), d.in (.3f, .6f), d.in (0, 26), d.in (.04f, .12f), .2f); if (m.choice (P_FTYPE) == HP) m.set (P_CUT, d.times (200, 700));
    m.lfo_ (1, LSteps, d.whole ({ S16, S32, S32, S16T }), WithSong); m.lfo_ (2, LSquare, d.whole ({ S32, S16, S16T }), WithSong); m.link (Lfo1, d.whole ({ opParam (1, op::Ratio), opParam (2, op::Ratio) }), d.in (.12f, .4f)); m.link (Lfo1, opParam (1, op::Mod), d.in (.1f, .3f)); if (d.maybe (.5f)) { m.set (P_FMOUT, d.in (.6f, .75f)); m.link (Lfo2, P_FMOUT, d.in (.22f, .4f)); } if (d.maybe (.4f)) m.link (Lfo2, P_PITCH, d.of ({ .125f, .125f, .073f, -.125f }));
    m.crush (d.in (.2f, .6f)); m.set (P_MWIDTH, d.in (0, .4f)); if (d.maybe (.3f)) m.echo (d.in (.08f, .18f)); m.cut (d.whole ({ Heavy, Heavy, Heavy, Held })); if (d.maybe (.35f)) m.set (P_MRATE, (float) d.whole ({ 4, 5 }));
}
void bass (Maker& m) {
    auto& d = m.d; m.set (P_ALGO, 2); const float len = d.in (.085f, .16f); const int style = d.below (4);                                              // plucked, FM, hollow, split
    m.op_ (1, 1, 1, 0, { .0005f, len, 0, .02f }, style == 1 ? Sine : style == 2 ? Square : d.whole ({ Saw, Saw, Triangle })); m.op_ (2, style == 1 ? d.of ({ 1, 2, 3 }) : d.of ({ 1, 1, 2, .5f }), .9f, style == 1 ? d.in (2.4f, 5) : d.in (.4f, 1.9f), { .0005f, d.in (.025f, .075f), 0, .02f }, Sine, d.in (0, .4f));
    if (style == 3) { m.op_ (3, d.of ({ 2, 3, 4 }), d.in (.35f, .6f), 0, { .0005f, len * .4f, 0, .02f }, d.whole ({ Saw, Square })); m.op_ (4, d.of ({ 1, 3, 5 }), .8f, d.in (.8f, 3), { .0005f, .03f, 0, .02f }); }
    m.set (P_DRIVE, d.in (.2f, .55f)); if (d.maybe (.35f)) m.set (P_FOLD, d.in (.04f, .14f)); m.filter (LP24, d.times (110, 260), d.in (.15f, .48f), d.in (26, 48), d.in (.045f, .11f)); m.set (P_SUB, d.maybe (.35f) ? d.in (.1f, .35f) : 0); m.set (P_PLAY, Mono);
    if (d.maybe (.45f)) { m.set (P_PENV, d.of ({ 12, 24, 36 })); m.set (P_PDEC, d.in (.005f, .014f)); } m.lfo_ (1, d.whole ({ LSteps, LSteps, LRampUp, LTriangle }), d.whole ({ S16, S16, S4, S8 }), WithSong); m.link (Lfo1, P_CUT, d.in (.02f, .07f)); if (d.maybe (.6f)) m.link (Lfo1, opParam (1, op::Mod), d.in (.04f, .15f)); m.set (P_WIDEMONO, 220); m.set (P_EQLOW, d.in (0, 3)); if (d.maybe (.5f)) m.set (P_EQHIGH, d.in (0, 6)); m.set (P_PUNCHAMT, d.in (0, .4f));
}
void stab (Maker& m) {
    auto& d = m.d; m.set (P_ALGO, (float) d.whole ({ 9, 1 })); const float len = d.in (.06f, .2f); m.op_ (1, 1, 1, 0, { .0005f, len, 0, .05f }, d.whole ({ Square, Saw, Saw, Sine }), 0, PM, -.15f); m.op_ (2, d.of ({ 2, 3, 1 }), .9f, d.in (1.5f, 4), { .0005f, len * .45f, 0, .04f }, Sine, d.in (0, .3f)); m.op_ (3, d.of ({ 5, 7, 4 }), .7f, d.in (1, 3), { .0005f, len * .25f, 0, .04f });
    m.op_ (4, d.of ({ 1.5f, 1.1892f, 1.3348f, 2, 1 }), .8f, 0, { .0005f, len * .85f, 0, .05f }, d.whole ({ Saw, Square }), 0, PM, .25f, d.in (0, 8)); m.op_ (5, d.of ({ 3, 9, 4 }), .75f, d.in (1, 3.4f), { .0005f, len * .25f, 0, .04f }); m.set (P_DRIVE, d.in (.1f, .4f)); m.filter (d.whole ({ LP12, LP24 }), d.times (800, 2600), d.in (.2f, .5f), d.in (20, 42), d.in (.05f, .11f)); if (d.maybe (.35f)) { m.set (P_PENV, d.of ({ 12, 24, -12 })); m.set (P_PDEC, d.in (.008f, .025f)); }
    m.lfo_ (1, LSteps, d.whole ({ S16, S8 }), WithSong); m.link (Lfo1, P_CUT, d.in (.05f, .16f)); m.link (Lfo1, opParam (1, op::Mod), d.in (.08f, .24f)); m.echo (d.in (.1f, .26f)); if (d.maybe (.5f)) m.room (d.in (.06f, .16f)); if (d.maybe (.25f)) m.comb (d.in (.15f, .3f), { 0, 12, 7 }); m.cut (d.whole ({ Uncut, Uncut, Light }));
}
void vocal (Maker& m) {
    auto& d = m.d; m.set (P_SON, 1); const bool slices = d.maybe (.6f); m.set (P_SMODE, slices ? Slices : Keys); m.set (P_SROOT, slices ? 41.f : d.of ({ 45, 48, 53 })); m.set (P_SREV, d.maybe (.25f)); m.set (P_STUNE, d.of ({ 0, 0, 5, 7, 12, -5, -12 })); if (! slices) { m.set (P_SSTART, d.in (0, .7f)); m.set (P_SEND, std::min (1.f, m.get (P_SSTART) + d.in (.08f, .25f))); m.set (P_SLOOP, d.maybe (.5f) ? Forward : PingPong); m.set (P_SLSTART, m.get (P_SSTART)); m.set (P_SLEND, m.get (P_SEND)); }
    if (d.maybe (.45f)) { m.set (P_ALGO, 2); m.op_ (1, d.of ({ .5f, 1 }), .5f, 0, { .0005f, .2f, .5f, .04f }, d.whole ({ Sine, Saw })); m.op_ (2, d.of ({ 2, 3, 5 }), .85f, d.in (1.5f, 4), { .0005f, .12f, .3f, .04f }, Sine, d.in (0, .4f)); m.set (P_FMOUT, d.in (.4f, .65f)); m.link (Lfo1, opParam (1, op::Mod), d.in (.1f, .3f)); }
    m.set (P_DRIVE, d.in (.2f, .5f)); m.set (P_FOLD, d.maybe (.35f) ? d.in (.05f, .25f) : 0); m.filter (d.whole ({ HP, LP24, BP }), d.times (900, 3000), d.in (.3f, .6f), d.in (0, 14), .12f, .3f); if (m.choice (P_FTYPE) == HP) { m.set (P_CUT, d.times (110, 260)); m.set (P_FENV, 0); m.set (P_RES, .2f); }
    m.lfo_ (1, LSteps, m.fast(), WithSong); if (m.choice (P_FTYPE) != HP) m.link (Lfo1, P_CUT, d.in (.08f, .2f)); if (d.maybe (.5f)) m.link (Lfo1, P_STUNE, d.in (.03f, .16f)); if (d.maybe (.4f)) { m.set (P_SPC, 1); m.set (P_SPCFORM, d.of ({ -8, -5, 5, 8, 12 })); m.link (Lfo1, P_SPCFORM, d.in (.06f, .22f)); if (d.maybe (.4f)) m.set (P_SPCSCRAM, d.in (.1f, .35f)); }
    if (d.maybe (.4f)) m.comb (d.in (.2f, .5f), { 0, 12, 7, -12 }); if (d.maybe (.35f)) m.crush (d.in (.15f, .4f)); if (d.maybe (.4f)) m.echo (d.in (.1f, .22f)); m.cut (d.whole ({ Light, Heavy, Heavy }));
    if (d.maybe (.6f)) { m.set (P_VOWMIX, d.in (.45f, .9f)); m.set (P_VOWEL, d.in (.3f, .7f)); m.set (P_VOWSIZE, d.of ({ 0, 0, -5, 4, 7 })); m.set (P_VOWSHARP, d.in (.3f, .75f)); m.link (Lfo1, P_VOWEL, d.in (.15f, .4f)); }      // a mouth that moves on the beat
}
void effects (Maker& m) {
    auto& d = m.d; m.set (P_ALGO, (float) d.whole ({ 0, 4, 8 })); m.op_ (1, 1, 1, d.maybe (.4f) ? d.in (.5f, 2.6f) : 0, { .001f, .5f, .9f, .08f }, d.whole ({ Saw, Sine, Square, Triangle })); m.op_ (2, d.of ({ 1.41f, 2, .5f, 3.27f, 7.1f }), .95f, d.in (2, 6), { .001f, .6f, .8f, .08f }, Sine, d.in (0, .5f)); m.op_ (3, d.of ({ .25f, .37f, 3, 5.3f, 11 }), .95f, d.in (1.5f, 5), { .001f, .8f, .8f, .08f }, d.whole ({ Sine, Triangle, Square }), 0, d.whole ({ PM, FM }));
    m.set (P_PLAY, Mono); m.set (P_FOLD, d.in (0, .35f)); m.set (P_DRIVE, d.in (.2f, .5f)); m.filter (d.whole ({ LP24, LP12, BP }), d.times (900, 4500), d.in (.35f, .7f), 0, .2f); const bool rise = d.maybe (.6f);
    m.lfo_ (1, rise ? LRampUp : LRampDown, d.whole ({ 4, S2, S2, S4 }), WithNote); m.lfo_ (2, d.whole ({ LSquare, LSteps, LRampDown }), d.whole ({ S16, S32, S32, S16T }), WithSong); m.link (Lfo1, P_PITCH, d.in (.1f, .24f)); m.link (Lfo1, P_CUT, d.in (.12f, .3f)); m.set (P_FMOUT, .7f); m.link (Lfo2, P_FMOUT, d.in (.2f, .42f)); m.link (Lfo2, opParam (1, op::Mod), d.in (.1f, .35f)); if (d.maybe (.5f)) m.link (Lfo1, P_MSHIFT, d.in (.06f, .25f));
    if (d.maybe (.3f)) { m.set (P_SPC, 1); m.set (P_SPCSCRAM, d.in (.15f, .5f)); m.set (P_SPCSTRETCH, d.in (-.3f, .3f)); } m.echo (d.in (.14f, .32f)); if (d.maybe (.5f)) m.room (d.in (.08f, .22f)); if (d.maybe (.35f)) m.crush (d.in (.2f, .5f)); m.set (P_MWIDTH, d.in (.1f, .6f)); m.cut (d.whole ({ Uncut, Light, Heavy }));
}
void percussion (Maker& m) {
    auto& d = m.d; m.set (P_ALGO, (float) d.whole ({ 2, 3, 0 })); const float len = d.times (.035f, .17f); m.op_ (1, d.of ({ 1, 1, 2, .5f }), 1, 0, { .0003f, len, 0, .03f }, d.whole ({ Sine, Sine, Square, Triangle })); m.op_ (2, d.of ({ 1.41f, 2.37f, 3.7f, 6.7f, 5.19f }), .9f, d.in (1.5f, 7), { .0003f, len * d.in (.2f, .7f), 0, .02f }, Sine, d.in (0, .8f), d.whole ({ PM, PM, Ring })); if (d.maybe (.6f)) m.op_ (3, d.of ({ 11.3f, 7.7f, 9.1f }), .9f, d.in (2, 8), { .0003f, len * .3f, 0, .02f }, Sine, d.in (.2f, 1));
    if (d.maybe (.75f)) { m.set (P_PENV, d.of ({ 24, 36, 48, 19, -24 })); m.set (P_PDEC, d.times (.012f, .08f)); } m.set (P_NOISE, d.maybe (.6f) ? d.in (.15f, .5f) : 0); m.set (P_NOISECOL, d.in (.6f, 1)); m.set (P_DRIVE, d.in (.1f, .45f)); if (d.maybe (.5f)) m.filter (HP, d.times (120, 700), d.in (.1f, .4f), 0, .1f); else m.filter (FOff, 20000, 0, 0, .1f);
    m.link (FromRandom, opParam (1, op::Ratio), d.in (.03f, .2f)); m.lfo_ (1, LSteps, S16, WithSong); m.link (Lfo1, d.whole ({ opParam (1, op::Mod), P_PITCH }), d.in (.03f, .12f)); if (d.maybe (.35f)) m.crush (d.in (.2f, .5f)); if (d.maybe (.4f)) m.comb (d.in (.2f, .5f), { 0, 7, 12 }); if (d.maybe (.3f)) m.echo (d.in (.08f, .18f)); m.cut (d.whole ({ Uncut, Uncut, Light }));
}
void texture (Maker& m) {
    auto& d = m.d; const bool sampled = d.maybe (.3f); m.set (P_ALGO, (float) d.whole ({ 10, 1, 11 })); m.op_ (1, 1, 1, 0, { .001f, .5f, 1, .06f }, d.whole ({ Saw, Square, Triangle }), 0, PM, -.5f, -d.in (3, 9)); m.op_ (2, d.of ({ 1, 1.5f, 2.01f, 3 }), .8f, d.in (1, 4), { .001f, .5f, 1, .06f }, Sine, d.in (0, .4f), PM, .5f, d.in (3, 9)); m.op_ (4, d.of ({ 1.41f, 2.5f, 7.1f, .5f }), .9f, d.in (1.5f, 6), { .001f, .5f, .9f, .06f }, Sine, d.in (0, .5f));
    if (sampled) { m.set (P_SON, 1); m.set (P_SROOT, 53); m.set (P_SSTART, d.in (0, .6f)); m.set (P_SEND, m.get (P_SSTART) + d.in (.05f, .3f)); m.set (P_SLOOP, PingPong); m.set (P_SLSTART, m.get (P_SSTART)); m.set (P_SLEND, m.get (P_SEND)); m.set (P_SLEVEL, .7f); } m.set (P_NOISE, d.in (.1f, .4f)); m.set (P_DRIVE, d.in (.15f, .45f)); m.filter (d.whole ({ BP, LP24, Notch }), d.times (700, 2600), d.in (.35f, .65f), d.in (0, 12), .1f);
    m.lfo_ (1, LSquare, d.whole ({ S16, S32, S16T, S16 }), WithSong); m.lfo_ (2, LSteps, m.fast(), WithSong); m.lfo_ (3, LDrift, d.whole ({ S2, 4 }), WithSong); m.set (P_FMOUT, .62f); m.link (Lfo1, P_FMOUT, d.in (.28f, .38f)); if (sampled) m.link (Lfo1, P_SLEVEL, -.35f); m.link (Lfo2, P_CUT, d.in (.12f, .28f)); m.link (Lfo3, opParam (3, op::Mod), d.in (.15f, .4f)); m.link (Lfo2, opParam (3, op::Ratio), d.in (.05f, .25f));
    m.comb (d.in (.15f, .5f), { 0, 7, 12, 19 }); if (d.maybe (.5f)) { m.set (P_PHASMIX, d.in (.2f, .5f)); m.set (P_PHASRATE, d.in (.2f, 2)); } m.echo (d.in (.1f, .26f)); m.set (P_MWIDTH, d.in (.2f, .7f)); m.cut (d.whole ({ Light, Heavy, Held }));
}
constexpr void (*making[kRecipes]) (Maker&) { screech, metallic, alien, neuro, acid, glitch, bass, stab, vocal, effects, percussion, texture };

float db (double x) { return (float) (20 * std::log10 (x + 1e-9)); }
constexpr float kTarget = -15.5f, kTop = -2;                                      // the level of the factory sounds; peaks stay under the limiter, unless chance plays them louder
/** How far a sound is from what it should be; 0: fine. */
float fault (const Heard& h, int kind) {
    if (! h.finite || h.rms < -60) return 1000; const auto over = [] (float x, float most, float scale) { return std::max (0.f, x - most) / scale; }; const auto under = [] (float x, float least, float scale) { return std::max (0.f, least - x) / scale; }; const float reach = std::min ({ kTarget - h.rms, kTop - h.peak, 6.f });      // the volume it will get
    const bool hit = kind == RPerc || kind == RStab || kind == RMetallic || kind == RBass; float f = under (h.rms + reach, -20.5f, 2) + over (h.attack, kind == RVocal || kind == RFx || kind == RTexture ? .06f : .014f, .02f);
    f += over (h.peak - h.rms, hit ? 24.f : 19.f, 4) + over (h.air, kind == RPerc ? .75f : .45f, .15f) + over (h.empty, kind == RBass ? .3f : hit ? .45f : .42f, .1f);
    if (kind == RBass) f += over (h.centre, 300, 100) + over (h.tail, -42, 6); else if (kind != RPerc) f += under (h.centre, kind == RNeuro ? 130.f : 260.f, 100) + over (h.centre, 6500, 1000);
    if (kind == RScreech || kind == RAcid || kind == RNeuro || kind == RPerc) f += over (h.tail, -20, 6); if (! hit) f += under (h.move, .16f, .05f); return f;
}
/** Sets the volume so that the sound comes out at the same level as the others, without leaning on the limiter. */
void level (Patch& p, const Heard& h, float aim, const Locks& k) { if (! k.holds (P_VOLUME)) p.values[P_VOLUME] = std::clamp (std::min (aim - h.rms, kTop - h.peak), -36.f, 6.f); }
}

// ---------------------------------------------------------------- listening
Heard Creator::listen (const Patch& given, bool bass, const SampleRef* sample, const BassMap* song) {
    static constexpr double rate = 44100; static constexpr int step = 3480, steps = 20, tail = 20000, latency = 2200;      // a sixteenth at 190 BPM
    Heard h; const bool sampled = given.values[P_SON] > 0; if (sampled && sample == nullptr) { if (! demo) { const auto s = demoSample(); demo.reset (new SampleRef { s, gridSlices (s->frames, 8) }); } sample = demo.get(); }
    auto v = given.values; v[P_VOLUME] = -24; v[P_QUALITY] = 0; v[P_KICK] = NoKick; v[P_MORPH] = 0; v[P_SHRED] = 0; if (! engine) engine = std::make_unique<Engine>(); auto& e = *engine;       // low enough for the limiter to stay out of it
    e.panic(); e.loadState (v.data()); e.prepare (rate); e.setSample (sampled ? sample : nullptr); e.takeRetired(); for (int i = 0; i < kSteps; ++i) e.setStep (i, given.steps[(size_t) i]); for (int i = 0; i < kRoutes; ++i) e.setRoute (i, given.routes[(size_t) i]); for (int i = 0; i < kLinks; ++i) e.setLink (i, given.links[(size_t) i]);
    const bool held = v[P_MON] > 0 && (v[P_MRETRIG] > 0 || v[P_MNOTES] > 0), slices = sampled && (int) v[P_SMODE] == Slices && v[opParam (0, op::On)] == 0; const auto& scale = scaleSteps (song && song->scale >= 0 ? song->scale : 0); const int notes = (int) scale.size(), root = bass ? 29 : slices ? (int) v[P_SROOT] : song ? 48 + (song->root < 4 ? 12 : 0) + song->root : 53, lag = std::min (latency, e.latencySamples()); static constexpr int riff[16] { 0, 0, 12, -1, 3, 0, -1, 7, 0, 24, 12, 1, -1, 10, 12, 15 };
    const int total = step * steps + tail + latency; l.assign ((size_t) total, 0); r.assign ((size_t) total, 0); int last = -1; const auto render = [&] (int from, int n) { while (n > 0) { const int k = std::min (n, 512); e.render (l.data() + from, r.data() + from, k); from += k; n -= k; } };
    for (int k = 0; k < steps; ++k) {
        e.transport (190, k / 4., true); const int on = step * 6 / 10, at = k * step; int n = bass ? (k % 4 ? 0 : -1) : slices ? k % 8 : riff[k % 16]; if (song && ! bass && ! slices && n > 0 && n % 12) { static constexpr int degrees[16] { 0, 0, 7, 0, 2, 0, 0, 4, 0, 14, 7, 1, 0, 5, 7, 9 }; const int g = degrees[k % 16]; n = scale[(size_t) (g % notes)] + 12 * (g / notes); } if (held) n = k ? -1 : 0; if (n >= 0 && root + n < 128) { if (last >= 0) e.noteOff (last); last = root + n; e.noteOn (last, .9f); }
        render (at, on); if (! held && last >= 0) { e.noteOff (last); last = -1; } render (at + on, step - on);
    }
    if (last >= 0) e.noteOff (last); render (step * steps, tail + latency); e.panic(); e.setSample (nullptr); e.takeRetired();
    const auto power = [&] (int from, int n) { double q = 0; for (int i = from; i < from + n; ++i) q += .5 * ((double) l[(size_t) i] * l[(size_t) i] + (double) r[(size_t) i] * r[(size_t) i]); return q / n; };
    static const auto tone = [] { std::array<float, 3000> w {}; for (int i = 0; i < 3000; ++i) w[(size_t) i] = std::cos (2 * 3.14159265f * (float) i / 3000); return w; }();
    double top = 0; for (int i = 0; i < total; ++i) { const float a = std::abs (l[(size_t) i]), b = std::abs (r[(size_t) i]); if (! std::isfinite (a) || ! std::isfinite (b)) { h.finite = false; return h; } top = std::max ({ top, (double) a, (double) b }); }
    h.peak = db (top) + 24; h.rms = db (std::sqrt (power (lag, step * steps))) + 24;
    { const int first = lag + (bass ? step : 0), piece = 110; double most = 0; for (int i = 0; i < 30; ++i) most = std::max (most, power (first + i * piece, piece)); int at = 0; while (at < 30 && power (first + at * piece, piece) < most * .25) ++at; h.attack = (float) (at * piece / rate); }
    double loudest = 0, each[steps]; for (int k = 0; k < steps; ++k) loudest = std::max (loudest, each[k] = power (lag + k * step, step)); int quiet = 0; for (double x : each) quiet += x < loudest * .001; h.empty = (float) quiet / steps; h.tail = db (std::sqrt (power (total - 4000, 4000) / (loudest + 1e-20)));
    // the spectrum of each sixteenth, in 18 bands
    static constexpr int bands = 18, window = 1024; static const auto shape = [] { std::array<float, window> w {}; for (int i = 0; i < window; ++i) w[(size_t) i] = .5f - .5f * std::cos (2 * 3.14159265f * (float) i / window); return w; }(); double sum = 0, centre = 0, air = 0, moved = 0; std::array<double, bands> was {}; int compared = 0; bool have = false;
    for (int k = 0; k < steps; ++k) { if (each[k] < loudest * .01) continue; std::array<double, bands> now {}; double all = 0; const int from = lag + k * step + 250;
        for (int b = 0; b < bands; ++b) { const double hz = 45 * std::pow (330., b / (bands - 1.)); double q = 0; for (double f : { hz, hz * 1.18 }) { const double c = 2 * std::cos (2 * 3.14159265358979 * f / rate); double s1 = 0, s2 = 0; for (int i = 0; i < window; ++i) { const double s0 = (l[(size_t) (from + i)] + r[(size_t) (from + i)]) * shape[(size_t) i] + c * s1 - s2; s2 = s1; s1 = s0; } q += s1 * s1 + s2 * s2 - c * s1 * s2; } now[(size_t) b] = q; all += q; centre += q * std::log2 (hz); if (hz > 7000) air += q; }
        sum += all; if (all > 0) { double diff = 0; for (auto& x : now) x = std::log10 (x / all + 1e-4); if (have) { for (int b = 0; b < bands; ++b) diff += std::abs (now[(size_t) b] - was[(size_t) b]); moved += diff / bands; ++compared; } was = now; have = true; } }
    if (song && ! bass) {                                                              // what it does to a bass: how much of it lies under 140 Hz, and how much of its middle falls on notes of the scale
        static constexpr int longer = 3000; double under = 0, whole = 0, inside = 0, every = 0; const double lowest = 440 * std::exp2 ((song->root + 60 - 69) / 12.);
        for (int k = 0; k < steps; k += 2) { const int from = lag + k * step + 200; if (each[k] < loudest * .01) continue; double lowed = 0, y1 = 0, y2 = 0; static const double w = 2 * 3.14159265358979 * 140 / rate, c = std::cos (w), s = std::sin (w) * .7071, b0 = (1 - c) / 2 / (1 + s), a1 = -2 * c / (1 + s), a2 = (1 - s) / (1 + s); double x1 = 0, x2 = 0; for (int i = from; i < from + longer; ++i) { const double x = l[(size_t) i] + r[(size_t) i], y = b0 * (x + 2 * x1 + x2) - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; lowed += y * y; whole += x * x; } under += lowed;
            for (int n = 0; n < 30; ++n) { const double hz = lowest * std::exp2 (n / 12.), q = 2 * std::cos (2 * 3.14159265358979 * hz / rate); double s1 = 0, s2 = 0; for (int i = 0; i < longer; ++i) { const double s0 = (l[(size_t) (from + i)] + r[(size_t) (from + i)]) * (.5 - .5 * tone[(size_t) i]) + q * s1 - s2; s2 = s1; s1 = s0; } const double e = s1 * s1 + s2 * s2 - q * s1 * s2; every += e; if (std::find (scale.begin(), scale.end(), n % 12) != scale.end()) inside += e; } }
        if (whole > 0) h.low = (float) (under / whole); if (every > 0) h.tuned = (float) (inside / every);
    }
    if (sum > 0) { h.centre = (float) std::exp2 (centre / sum); h.air = (float) (air / sum); } if (compared) h.move = (float) (moved / compared); return h;
}

// ---------------------------------------------------------------- generate
static void keep (Patch& to, const Patch& now, const Locks& k) {                  // puts back what is locked
    for (int i = 0; i < P_COUNT; ++i) if (k.holds (i)) to.values[(size_t) i] = now.values[(size_t) i];
    if (k.areas >> AreaGlitch & 1) to.steps = now.steps; if (k.areas >> AreaMacros & 1) to.routes = now.routes; if (k.areas >> AreaMove & 1) to.links = now.links;
    else for (int i = 0; i < kLinks; ++i) { auto& l = to.links[(size_t) i]; if (k.holds (P_DEPTH + i)) l = now.links[(size_t) i]; else if (l.on() && l.param != P_VOLUME && k.holds (l.param)) l = {}; }      // nothing new may move a locked knob
}
/** Brings a new sound into a song whose bass is known: out of its low end, in its key, short enough for the tempo, its cuts where the bass leaves room. */
static void settle (Maker& m, int kind, const BassMap& song) {
    auto& d = m.d; const bool pitched = kind != RPerc && kind != RFx; static constexpr float even[] { .5f, 1, 2, 3, 4, 5, 6, 8, 9, 10, 12 };
    for (int o = 0; o < kOps; ++o) if (m.get (opParam (o, op::On)) > 0) {
        const auto& algo = algorithm (m.choice (P_ALGO)); const bool heard = algo.carriers >> o & 1; const float ratio = m.get (opParam (o, op::Ratio)); if (heard && ratio < 1) m.set (opParam (o, op::Ratio), ratio < .75f ? 1.f : 1.5f);
        if (pitched && ! heard && kind != RMetallic && ratio > .75f) { float best = ratio, far = 99; for (float e : even) if (std::abs (std::log2 (e / ratio)) < far) { far = std::abs (std::log2 (e / ratio)); best = e; } if (far > .01f && d.maybe (.7f)) m.set (opParam (o, op::Ratio), best); }      // whole ratios keep the sidebands on the note
        if (heard) m.set (opParam (o, op::R), std::min (m.get (opParam (o, op::R)), .035f));
    }
    m.set (P_SUB, 0); m.set (P_EQLOW, std::min (m.get (P_EQLOW), -d.in (9, 14))); m.set (P_WIDEMONO, 200); m.set (P_PITCH, std::max (0.f, m.get (P_PITCH))); if (m.choice (P_FTYPE) == FOff || m.choice (P_FTYPE) == HP) { m.set (P_FTYPE, HP); m.set (P_CUT, std::clamp (m.get (P_CUT) > 15000 ? 0 : m.get (P_CUT), 180.f, 900.f)); m.set (P_FENV, 0); }
    if (pitched) { const float fit[] { 0, 7, 12, 19, 24 }; const float was = m.get (P_COMBTUNE); float best = 12; for (float f : fit) if (std::abs (f - was) < std::abs (best - was)) best = f; m.set (P_COMBTUNE, best); }
    m.set (P_GLIDE, std::min (m.get (P_GLIDE), .035f)); m.set (P_DLYMIX, std::min (m.get (P_DLYMIX), .16f)); m.set (P_DLYFB, std::min (m.get (P_DLYFB), .35f)); if (const int t = m.choice (P_DLYTIME); t == 4 || t == 7) m.set (P_DLYTIME, 5); m.set (P_DLYDUCK, std::max (m.get (P_DLYDUCK), .45f)); m.set (P_REVMIX, std::min (m.get (P_REVMIX), .08f));
    for (int k = 0; k < kLinks; ++k) if (const auto& l = m.p.links[(size_t) k]; l.on() && pitched && (l.param == P_COMBTUNE || l.param == P_PITCH)) m.set (P_DEPTH + k, m.get (P_DEPTH + k) * .25f);      // no wandering out of the key
    const auto busy = song.busy(); float least = 1, most = 0; for (float b : busy) { least = std::min (least, b); most = std::max (most, b); } auto& s = m.p.steps; bool any = false; for (const auto& x : s) any = any || ! (x == Step {}); if (! any) return; m.set (P_MSTART, WithSong);
    for (auto& x : s) if (x.pitch && pitched) { const auto& scale = scaleSteps (song.scale >= 0 ? song.scale : 0); const int up = ((x.pitch % 12) + 12) % 12; if (std::find (scale.begin(), scale.end(), up) == scale.end()) x.pitch = (std::int8_t) (x.pitch - up + 7); }
    if (most - least > .4f) for (int beat = 0; beat < kSteps; beat += 4) for (int turn = 0; turn < 3; ++turn) for (int k = beat + 1; k < beat + 3; ++k) { auto& x = s[(size_t) k]; auto& y = s[(size_t) k + 1]; if (x.action != Thru && y.action == Thru && busy[(size_t) (k % 16)] > busy[(size_t) (k + 1) % 16] + .4f) std::swap (x, y); else if (y.action != Thru && x.action == Thru && busy[(size_t) ((k + 1) % 16)] > busy[(size_t) (k % 16)] + .4f) std::swap (x, y); }
}
/** How far a sound is from belonging to this song. */
static float stranger (const Heard& h, int kind) { if (kind == RBass) return 0; const bool pitched = kind != RPerc && kind != RFx && kind != RGlitch; return std::max (0.f, h.low - .012f) * 16 + (pitched ? std::max (0.f, .86f - h.tuned) * 5 : 0) + std::max (0.f, h.tail + 26) * .04f; }
Patch Creator::generate (const Patch& now, int kind, std::uint32_t seed, const Locks& locks, const SampleRef* sample, const BassMap* song) {
    kind = std::clamp (kind, 0, kRecipes - 1); if (song && ! song->known()) song = nullptr; Patch best = now; float least = 1e9f; const float enough = song ? .12f : 0; if (song) engine.reset();      // several sounds are compared: each time from the same start, so that a seed always gives the same one
    for (int attempt = 0; attempt < (song ? 14 : 8) && least > enough; ++attempt) {
        Dice dice (seed + (std::uint32_t) attempt * 7919u); Maker m (dice); making[kind] (m); if (song && kind != RBass) settle (m, kind, *song); auto p = m.p; keep (p, now, locks);
        const auto h = listen (p, kind == RBass, sample, song); if (const float f = fault (h, kind) + (song ? stranger (h, kind) : 0); f < least) { least = f; level (p, h, kTarget, locks); best = p; }
    }
    return least >= 1000 ? now : best;                                             // everything that sounds is locked and silent: leave it
}

// ---------------------------------------------------------------- mutate
Patch Creator::mutate (const Patch& now, const Change& c, std::uint32_t seed, const Locks& locks, bool bass, const SampleRef* sample) {
    const float amount = std::clamp (c.amount, 0.f, 1.f), speed = std::clamp (c.speed, -1.f, 1.f), complexity = std::clamp (c.complexity, 0.f, 1.f), density = std::clamp (c.density, 0.f, 1.f); if (amount <= 0) return now;
    const auto before = listen (now, bass, sample); const int kind = std::clamp (c.character, 0, kCharacters - 1);
    for (int attempt = 0; attempt < 5; ++attempt) {
        const float far = amount * std::pow (.7f, (float) attempt); Dice d (seed + (std::uint32_t) attempt * 104729u); Patch p = now; auto& v = p.values;
        const auto put = [&] (int i, float x) { v[(size_t) i] = sanitise (i, x); }; const auto at = [&] (int i) { return v[(size_t) i]; }; const auto on = [&] (int i) { return at (i) > 0; }; const float often = .12f + .75f * density; const bool deep = d.maybe (complexity);
        const auto stir = [&] (int i, float width) { if (d.maybe (often)) put (i, toReal (i, toNorm (i, at (i)) + d.swing() * width * far)); };                               // around its value
        const auto pull = [&] (int i, float to, float force = 1) { if (d.maybe (.3f + .7f * density)) { const float n = toNorm (i, at (i)); put (i, toReal (i, n + (toNorm (i, to) - n) * std::min (1.f, far * force * d.in (.6f, 1.2f)))); } };        // towards the character
        const auto& algo = algorithm ((int) at (P_ALGO));
        for (int o = 0; o < kOps; ++o) if (on (opParam (o, op::On))) {
            const auto q = [o] (int f) { return opParam (o, f); }; const bool carrier = algo.carriers >> o & 1;
            if (! (carrier && o == 0) && d.maybe (often * far * 1.3f)) put (q (op::Ratio), kind == CMetal ? d.of ({ 1.41f, 2.76f, 3.53f, 5.41f, 7.13f, 8.77f }) : kind == CAlien ? d.of ({ .5f, .75f, 1.5f, 2.5f, 3.5f, 4.5f }) : carrier ? d.of ({ 1, 1, 2, .5f, 1.5f }) : d.of ({ 1, 2, 3, 4, 5, 7, 9, 1.5f, .5f }));
            if (carrier) { stir (q (op::Pan), .3f); if (at (q (op::S)) > .05f) stir (q (op::S), .25f); } else { stir (q (op::Mod), .55f); stir (q (op::Level), .25f); stir (q (op::S), .5f); }
            stir (q (op::D), .3f); stir (q (op::Feedback), .45f); if (complexity > .3f && d.maybe (often * far * complexity * .6f)) put (q (op::Wave), (float) d.below (4)); if (! carrier && d.maybe (far * complexity * .12f)) put (q (op::Mode), (float) d.whole ({ PM, FM, Ring }));
        }
        if (deep && ! bass && d.maybe (far)) { for (int o = 1; o < kOps; ++o) if (! on (opParam (o, op::On))) { const auto q = [o] (int f) { return opParam (o, f); }; put (q (op::On), 1); put (q (op::Ratio), d.of ({ 2, 3, 5, 7, 1.5f, 11 })); put (q (op::Level), d.in (.4f, .8f)); put (q (op::Mod), d.in (.8f, 3)); put (q (op::D), d.in (.05f, .2f)); put (q (op::S), d.in (0, .4f)); put (q (op::R), .04f); put (q (op::A), .0005f); break; } if (d.maybe (.35f)) put (P_ALGO, (float) d.below (kAlgorithms)); }
        if (on (P_VOWMIX)) { stir (P_VOWMIX, .2f); stir (P_VOWEL, .4f); stir (P_VOWSIZE, .25f); stir (P_VOWSHARP, .25f); } stir (P_FM, .25f); stir (P_FOLD, .3f); stir (P_DRIVE, .3f); if ((int) at (P_FTYPE) != FOff) { stir (P_CUT, bass ? .12f : .3f); stir (P_RES, .4f); stir (P_FENV, bass ? .1f : .25f); stir (P_FD, .25f); if (! bass && d.maybe (far * complexity * .4f)) put (P_FTYPE, (float) d.whole ({ LP24, LP12, BP, Notch })); } if (at (P_PENV) != 0) { stir (P_PENV, .15f); stir (P_PDEC, .25f); } if (on (P_NOISE)) stir (P_NOISE, .3f); if (on (P_GLIDE)) stir (P_GLIDE, .25f);
        if (on (P_SON)) { if ((int) at (P_SMODE) != Slices) { stir (P_SSTART, .5f); stir (P_SEND, .4f); if (std::abs (at (P_SEND) - at (P_SSTART)) < .03f) put (P_SEND, at (P_SSTART) + (at (P_SSTART) < .9f ? .08f : -.08f)); } if (d.maybe (often * far)) put (P_STUNE, at (P_STUNE) + d.of ({ 12, -12, 7, -5, 3 })); if (d.maybe (far * complexity * .5f)) put (P_SREV, on (P_SREV) ? 0.f : 1.f); stir (P_SD, .2f); }
        // the pattern: some steps change, the rest of the rhythm stays
        const bool plain = std::all_of (p.steps.begin(), p.steps.end(), [] (const Step& s) { return s.plain() && s.fm == 0; }); const int length = 16 << (int) at (P_MLEN); const bool held = on (P_MRETRIG) || on (P_MNOTES);
        if (! (locks.areas >> AreaGlitch & 1)) {
            if (plain && ! bass && (kind == CBroken || (kind != CClean && deep && d.maybe (far)))) { Maker m (d); m.cut (far > .6f ? Heavy : Light); p.steps = m.p.steps; for (int i : { P_MLEN, P_MRATE, P_MRES, P_MSWEEP, P_MRISE, P_MDECAY }) v[(size_t) i] = m.p.values[(size_t) i]; put (P_MON, 1); put (P_MMIX, 1); }
            else if (! plain) for (int i = 0; i < length; ++i) if (d.maybe (often * far * .8f)) { auto& s = p.steps[(size_t) i]; const bool strong = i % 4 == 0;
                if (kind == CClean) { if (! held || d.maybe (.5f)) s.action = Thru; } else if (! strong && d.maybe (kind == CBroken ? .7f : .35f)) { s.action = (std::int8_t) d.whole ({ Thru, Stutter, Stutter, Roll, Reverse, MicroLoop, Grains, Shuffle, Shift }); s.volume = 100; } if (s.action) s.amount = (std::int8_t) std::clamp (s.amount + d.swing() * 60, 0.f, 100.f);
                if (held && ! strong && d.maybe (.4f)) s.pitch = (std::int8_t) d.whole ({ 0, 12, 7, 3, 10, -12 }); if (held || s.tone) s.tone = (std::int8_t) std::clamp (s.tone + d.swing() * 60, -75.f, 55.f); s.fm = (std::int8_t) std::clamp (s.fm + d.swing() * 70, -60.f, 95.f); }
            for (int i = length; i < kSteps && ! plain; ++i) p.steps[(size_t) i] = p.steps[(size_t) (i % length)];
        }
        if (on (P_MSHIFT) || at (P_MSHIFT) < 0) stir (P_MSHIFT, .1f); if (! plain) { stir (P_MRISE, .15f); stir (P_MSWEEP, .3f); } if (on (P_MCHAOS)) stir (P_MCHAOS, .3f);
        if (on (P_SPC)) { stir (P_SPCFORM, .35f); stir (P_SPCSTRETCH, .3f); if (on (P_SPCSCRAM)) stir (P_SPCSCRAM, .4f); if (on (P_SPCBLUR)) stir (P_SPCBLUR, .3f); }
        const auto open = [&] (int mix, float to) { if (! on (mix)) put (mix, to * far); };                                             // brings a new effect in, more or less
        if (on (P_CRUSHMIX)) { stir (P_CRUSHMIX, .4f); stir (P_CRUSHBITS, .3f); stir (P_CRUSHRATE, .3f); } if (on (P_COMBMIX)) { stir (P_COMBMIX, .4f); stir (P_COMBRING, .3f); if (d.maybe (often * far)) put (P_COMBTUNE, d.of ({ 0, 7, 12, 19, 5, -12 })); } if (on (P_PHASMIX)) { stir (P_PHASMIX, .4f); stir (P_PHASRATE, .3f); } if (on (P_DLYMIX)) { stir (P_DLYMIX, .2f); stir (P_DLYFB, .25f); if (d.maybe (often * far)) put (P_DLYTIME, (float) d.whole ({ 3, 5, 6, 8, 9 })); } if (on (P_REVMIX)) stir (P_REVMIX, .2f); if (on (P_PUNCHAMT)) stir (P_PUNCHAMT, .3f);
        if (deep && ! bass && kind != CClean) switch (d.below (4)) { case 0: open (P_CRUSHMIX, .5f); break; case 1: open (P_COMBMIX, .5f); break; case 2: open (P_PHASMIX, .6f); break; default: open (P_DLYMIX, .25f); }
        for (int i = 0; i < kLinks; ++i) if (p.links[(size_t) i].on()) stir (P_DEPTH + i, .2f);
        const auto moves = [&] (int l) { return std::any_of (p.links.begin(), p.links.end(), [&] (const Link& x) { return x.on() && (x.source == Lfo1 + l || x.via == Lfo1 + l); }); };
        for (int l = 0; l < kLfos; ++l) if (moves (l)) { if (d.maybe (often * far * .7f)) put (lfoParam (l, lfo::Shape), (float) d.whole ({ LSteps, LSteps, LRampDown, LSquare, LTriangle, LDrift })); if (d.maybe (often * far * .5f)) put (lfoParam (l, lfo::Speed), (float) d.whole ({ S16, S8, S32, S16T, S8T })); }
        if (complexity > .25f && kind != CClean && d.maybe (far * complexity * 1.4f)) {                                                // one more thing that moves
            int line = 0, l = 0; while (line < kLinks && p.links[(size_t) line].on()) ++line; while (l < kLfos && moves (l)) ++l; const int target = bass ? opParam (1, op::Mod) : kind == CBroken ? d.whole ({ P_PITCH, opParam (1, op::Ratio) }) : d.whole ({ P_CUT, opParam (1, op::Mod), opParam (2, op::Mod), opParam (1, op::Ratio), P_FOLD, opParam (1, op::Feedback) });
            if (line < kLinks && ! locks.holds (P_DEPTH + line) && ! locks.holds (target)) { if (l == kLfos) l = 0; else { put (lfoParam (l, lfo::Shape), (float) d.whole ({ LSteps, LRampDown, LSquare })); put (lfoParam (l, lfo::Speed), (float) d.whole ({ S16, S16T, S32, S8 })); } p.links[(size_t) line] = cleanLink (Lfo1 + l, target, NoSource); put (P_DEPTH + line, (target == P_PITCH ? .125f : .3f) * far * d.in (.6f, 1)); }
        }
        switch (kind) {
            case CMetal: open (P_COMBMIX, .1f); pull (P_COMBMIX, .55f); pull (P_COMBRING, .6f); pull (opParam (1, op::Mod), 5); pull (P_NOISE, .2f, .6f); if (! bass) pull (P_CUT, 6000, .7f); break;
            case CAcid: if (d.maybe (far * 1.5f)) put (P_FTYPE, LP24); if (d.maybe (far)) put (opParam (0, op::Wave), Saw); pull (P_RES, bass ? .6f : .84f); pull (P_CUT, bass ? 180.f : 520.f); pull (P_FENV, 42); pull (P_FD, .14f); pull (P_DRIVE, .5f); if (! bass) pull (P_GLIDE, .06f); break;
            case CAlien: if (! bass && d.maybe (far)) put (P_FTYPE, BP); if (! bass) { pull (P_CUT, 1000); pull (P_RES, .6f); if (complexity > .5f && far > .3f && ! on (P_SPC)) { put (P_SPC, 1); put (P_SPCFORM, 0); } if (on (P_SPC)) { pull (P_SPCFORM, d.of ({ -10, 9, 14 })); pull (P_SPCSTRETCH, d.of ({ .35f, -.35f })); } } pull (P_FOLD, .2f, .6f); break;
            case CDirty: pull (P_DRIVE, .72f); pull (P_FOLD, bass ? .15f : .4f); if (! bass) { pull (P_CRUSHMIX, .5f); pull (P_CRUSHBITS, 5); } pull (opParam (1, op::Feedback), .55f); pull (P_PUNCHAMT, .5f, .8f); break;
            case CBroken: if (! bass) pull (P_MCHAOS, .4f, .8f); pull (P_MAMT, 1.4f, .8f); if (! bass) pull (P_CRUSHMIX, .3f, .6f); break;
            case CClean: pull (P_DRIVE, .08f); for (int i : { P_FOLD, P_CRUSHMIX, P_NOISE, P_MCHAOS, P_SPCSCRAM }) pull (i, 0); for (int o = 0; o < kOps; ++o) pull (opParam (o, op::Feedback), 0); pull (P_RES, .25f); break;
            default: break;
        }
        if (speed != 0) {                                                          // everything on the grid gets quicker or slower together
            const float turn = speed * std::min (1.f, far * 1.4f), shrink = std::exp2 (-1.3f * turn); const int shift = (int) std::lround (turn * 4);
            for (int l = 0; l < kLfos; ++l) { const int i = lfoParam (l, lfo::Speed); if (on (i)) put (i, (float) std::clamp ((int) at (i) + shift, 2, (int) S32)); else put (lfoParam (l, lfo::Rate), at (lfoParam (l, lfo::Rate)) / shrink); }
            for (int o = 0; o < kOps; ++o) if (! (bass && o == 0)) put (opParam (o, op::D), at (opParam (o, op::D)) * shrink); for (int i : { P_FD, P_PDEC, P_MENVD }) put (i, at (i) * shrink); if (! plain && std::abs (turn) > .45f) put (P_MRATE, turn > 0 ? 5.f : 1.f); if (on (P_DLYMIX)) put (P_DLYTIME, (float) std::clamp ((int) at (P_DLYTIME) + shift, 1, 10));
        }
        // what must stay true whatever the dice say
        for (int o = 0; o < kOps; ++o) if (on (opParam (o, op::On)) && algorithm ((int) at (P_ALGO)).carriers >> o & 1) { put (opParam (o, op::Level), std::max (at (opParam (o, op::Level)), std::min (now.values[(size_t) opParam (o, op::Level)], .5f))); if (at (opParam (o, op::A)) > .01f) put (opParam (o, op::A), std::min (at (opParam (o, op::A)), now.values[(size_t) opParam (o, op::A)])); }
        const auto routes = p.routes; keep (p, now, locks); if (! (locks.areas >> AreaMacros & 1)) { p.routes = routes; for (int k = P_MACRO; k <= P_MACRO_LAST; ++k) v[(size_t) k] = now.values[(size_t) k]; }        // the macros are the player's hands
        const auto h = listen (p, bass, sample); const float was = before.rms + now.values[P_VOLUME], aim = before.rms > -60 ? std::clamp (was, -20.f, -13.f) : kTarget;
        if (! h.finite || h.rms + std::min ({ aim - h.rms, kTop - h.peak, 6.f }) < std::min (was, -20.f) - 1.5f || h.empty > std::max (.5f, before.empty + .1f) || h.attack > std::max (.025f, before.attack + .01f) || h.air > std::max (.6f, before.air + .2f) || (bass && h.centre > std::max (500.f, before.centre * 1.6f))) continue;
        level (p, h, aim, locks); return p;
    }
    return now;
}

// ---------------------------------------------------------------- resampling
Recording record (const Patch& p, const MorphSound* morph, const SampleRef* sample, const Phrase& given, double bpm, double rate) {
    auto phrase = cleanPhrase (given); if (phrase.bars > kRecordBars) { phrase.bars = kRecordBars; phrase = cleanPhrase (std::move (phrase)); } bpm = std::isfinite (bpm) ? std::clamp (bpm, 40., 400.) : 190;
    auto v = p.values; v[P_KICK] = NoKick; const auto e = std::make_unique<Engine>(); e->loadState (v.data()); for (int i = 0; i < kSteps; ++i) e->setStep (i, p.steps[(size_t) i]); for (int i = 0; i < kRoutes; ++i) e->setRoute (i, p.routes[(size_t) i]); for (int i = 0; i < kLinks; ++i) e->setLink (i, p.links[(size_t) i]);
    if (morph) e->setMorph (morph); e->prepare (rate); if (sample && sample->data) e->setSample (sample);
    const auto player = std::make_unique<PhrasePlayer>(); player->set (phrase.notes.data(), (int) phrase.notes.size(), phrase.bars); player->play (true);
    const int turn = (int) std::lround (phrase.bars * 240. / bpm * rate), late = e->latencySamples() + (v[P_CRUSHCLEAN] > 0 ? 10 : 0), total = 2 * turn + late; Recording out; out.rate = rate; std::vector<float> l ((size_t) total), r ((size_t) total);
    for (int at = 0; at < total;) { const int n = std::min (512, total - at); player->render (*e, l.data() + at, r.data() + at, n, rate, bpm, at * bpm / 60 / rate, true); at += n; }
    e->panic(); e->setSample (nullptr); e->takeRetired(); out.left.assign (l.begin() + turn + late, l.end()); out.right.assign (r.begin() + turn + late, r.end()); float top = 0; for (const auto* b : { &out.left, &out.right }) for (float x : *b) top = std::max (top, std::abs (x));
    if (top > .79f) { out.gain = .79f / top; for (auto* b : { &out.left, &out.right }) for (float& x : *b) x *= out.gain; } return out;                                       // under the limiter, which has already worked once
}
Patch replay (const Patch& before, float gain, int root) {
    auto p = Patch::init(); const auto set = [&] (int i, float x) { p.values[(size_t) i] = sanitise (i, x); }; p.routes = before.routes; for (int i = 0; i < P_COUNT; ++i) if (areaOf (i) == NoArea) p.values[(size_t) i] = before.values[(size_t) i];
    for (int o = 0; o < kOps; ++o) set (opParam (o, op::On), 0); set (P_FTYPE, FOff); set (P_SON, 1); set (P_SMODE, Slices); set (P_SROOT, (float) root); set (P_SLEVEL, 1); set (P_SA, .0002f); set (P_SR, .006f); set (P_VELAMP, 0); set (P_PLAY, Poly); set (P_VOICES, 7); set (P_VOLUME, 20 * std::log10 (1 / std::max (gain, .5f))); set (P_MORPH, 0); set (P_SHRED, 0); return p;       // the cuts are in the recording
}
Patch blend (const Patch& a, const MorphSound& b, float amount) {
    const auto e = std::make_unique<Engine>(); auto v = a.values; v[P_MORPH] = sanitise (P_MORPH, amount); e->loadState (v.data()); for (int i = 0; i < kSteps; ++i) e->setStep (i, a.steps[(size_t) i]); for (int i = 0; i < kLinks; ++i) e->setLink (i, a.links[(size_t) i]);
    e->setMorph (&b); const auto s = e->blended(); Patch p = a; p.values = s.values; p.steps = s.steps; p.links = s.links; p.values[P_MORPH] = 0; return p;
}
Phrase inOrder (int bars, int root) { Phrase p; p.bars = std::clamp (bars, 1, kRecordBars); for (int k = 0; k < p.bars * 16 && root + k < 128; ++k) p.notes.push_back ({ (std::int16_t) (k * kSixteenth), kSixteenth, (std::uint8_t) (root + k), 110 }); return cleanPhrase (std::move (p)); }
}

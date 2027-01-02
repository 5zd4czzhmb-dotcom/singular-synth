#include "kbb/Make.h"
#include "Ear.h"
#include <atomic>
#include <cstdio>
#include <random>
#ifndef __EMSCRIPTEN__
 #include <thread>
#endif

namespace kbb {
using namespace ears;
namespace {
struct Parent { std::string_view style, name; Values v; };
/** Every kick or bass of the bank, once. */
const std::vector<Parent>& parents (bool kick) {
    static const auto all = [] { std::array<std::vector<Parent>, 2> a; for (int k = 0; k < 12; ++k) { const auto& s = starters()[(size_t) k]; a[0].push_back ({ s.style, s.kick, starterValues (k) }); a[1].push_back ({ s.style, s.bass, starterValues (k) }); } for (const auto& s : kickSounds()) a[0].push_back ({ s.style, s.name, soundValues (s, true) }); for (const auto& s : bassSounds()) a[1].push_back ({ s.style, s.name, soundValues (s, false) }); return a; }();
    return all[kick ? 0 : 1];
}
struct Range { float low = 1, high = 0; };
/** What a style does with each control, from its quietest to its strongest sound. */
std::vector<Range> ranges (std::string_view style, bool kick) { std::vector<Range> r ((size_t) P_COUNT); for (const auto& p : parents (kick)) if (style.empty() || p.style == style) for (int i = kick ? K_START : B_TYPE; i <= (kick ? K_LEVEL : B_LEVEL); ++i) { const float n = toNormalised (i, p.v[(size_t) i]); auto& x = r[(size_t) i]; x.low = std::min (x.low, n); x.high = std::max (x.high, n); } return r; }
bool fixed (int i) { return i == K_REVERSE || i == K_POLARITY || i == K_PHASE || (i >= KS_SYNTH && i <= KS_LOWCUT) || (i >= KL_SUB && i <= KL_NOISE) || (i >= BS_KEY && i <= BS_LOOP) || i == B_ROOT || i == B_PITCH || i == B_FINE || i == B_POLARITY || i == B_REVERSE || i == B_DC || i == B_PAN || i == B_PHASE; }
/** Which controls belong together: crossing keeps them together, so that an envelope or a filter stays one thought. */
int groupOf (int i) { static constexpr int starts[] { K_START, K_ATTACK, K_PUNCH, K_DRIVE, K_LOWPASS, K_WARM, KL_SUB, K_WIDTH, B_TYPE, B_PITCH, B_FMODE, B_NOTCH, B_COMB, B_ATTACK, B_BODY, B_ORGANIC, B_DRIVE, B_WIDTH }; int g = 0; for (int s : starts) if (i >= s) ++g; return g; }
struct Push { int param; float amount; };
void push (Values& v, float by, std::initializer_list<Push> list) { if (by != 0) for (auto [i, a] : list) v[(size_t) i] = toReal (i, toNormalised (i, v[(size_t) i]) + by * a); }

std::string nameFor (std::string_view style, bool kick, std::mt19937& dice) {
    struct Words { std::string_view style; std::vector<const char*> first, kick, bass; };
    static const std::vector<Words> words {
        { "Progressive", { "Clear", "Even", "Long", "Silver", "Tidal", "Open", "Polished", "Level" }, { "Pillar", "Step", "Anchor", "Harbour", "Floor", "Pulse" }, { "Current", "Runner", "Line", "Glide", "Coast", "Wheel" } },
        { "Twilight", { "Late", "Burnt", "Violet", "Iron", "Night", "Ember", "Restless", "Dusk" }, { "Gate", "Hammer", "Shift", "Piston", "March", "Toll" }, { "Engine", "Serpent", "Drive", "Chain", "Mill", "Voltage" } },
        { "Forest", { "Wet", "Moss", "Hollow", "Root", "Fern", "Bark", "Damp", "Crooked" }, { "Log", "Stump", "Knock", "Drum", "Trunk", "Seed" }, { "Creature", "Swamp", "Vine", "Croak", "Burrow", "Spore" } },
        { "Darkpsy", { "Black", "Buried", "Sunken", "Grave", "Blind", "Cold", "Rotten", "Silent" }, { "Vault", "Cellar", "Bell", "Shroud", "Pit", "Slab" }, { "Throat", "Nerve", "Descent", "Whisper", "Crawler", "Abyss" } },
        { "Hi-Tech", { "Micro", "Laser", "Quartz", "Vector", "Static", "Chrome", "Zero", "Needle" }, { "Tap", "Switch", "Pin", "Relay", "Snap", "Spark" }, { "Circuit", "Scalpel", "Glitch", "Ion", "Splinter", "Cursor" } },
        { "Psycore", { "Broken", "Rust", "Feral", "Savage", "Torn", "Molten", "Rabid", "Bone" }, { "Press", "Breaker", "Skull", "Anvil", "Fist", "Crusher" }, { "Saw", "Swarm", "Grinder", "Fever", "Riot", "Venom" } },
        { "Hypnotic", { "Deep", "Slow", "Inner", "Still", "Lunar", "Folded", "Distant", "Under" }, { "Chamber", "Stone", "Basin", "Orbit", "Breath", "Hinge" }, { "Spiral", "Tide", "Loom", "Thread", "Drift", "Mantra" } },
        { "Classic", { "Goa", "Solar", "Acid", "Temple", "Desert", "Astral", "Neon", "Full" }, { "Stomp", "Sunrise", "Beacon", "Totem", "Heart", "Signal" }, { "Offbeat", "Caravan", "Gallop", "Mirage", "Trance", "Comet" } },
        { "Experimental", { "Odd", "Lost", "Bent", "False", "Alien", "Seventh", "Inverse", "Loose" }, { "Object", "Fault", "Atom", "Cube", "Error", "Event" }, { "Machine", "Theorem", "Artefact", "Signal", "Mutation", "Orbit" } } };
    const Words* w = &words[0]; for (const auto& x : words) if (x.style == style) w = &x; const auto pick = [&] (const std::vector<const char*>& l) { return std::string (l[dice() % l.size()]); };
    const auto taken = [&] (const std::string& n) { for (const auto& p : parents (kick)) if (p.name == n) return true; return false; }; std::string n; for (int k = 0; k < 20; ++k) if (n = pick (w->first) + " " + pick (kick ? w->kick : w->bass); ! taken (n)) break; return n;
}
struct Try { Values v; std::string name[2], from; Hearing heard; Hearing::Score score; bool good = false; };
float distance (const Hearing& a, const Hearing& b, bool kick, bool bass) {      // how different two sounds are: spectra without their level, and how the low end moves
    double d = 0; int n = 0; const auto spectra = [&] (const Hearing::Voice& x, const Hearing::Voice& y) { for (int i = 0; i < Hearing::kBands; ++i) { const float p = std::max (-48.f, x.bands[(size_t) i] - x.rms), q = std::max (-48.f, y.bands[(size_t) i] - y.rms); d += std::abs (p - q); ++n; } };
    if (kick) spectra (a.kick, b.kick); if (bass) spectra (a.bass, b.bass); double t = 0; const size_t cells = std::min (a.timeline.size(), b.timeline.size()); for (size_t i = 0; i < cells; ++i) for (int s = kick ? 0 : 1; s < (bass ? 2 : 1); ++s) t += std::abs (std::max (-36.f, a.timeline[i][(size_t) s]) - std::max (-36.f, b.timeline[i][(size_t) s]));
    return (float) (d / std::max (1, n) + .5 * t / std::max<size_t> (1, cells));
}
} // namespace

std::vector<Make::Result> Make::of (const float* params, double bpm, const Wish& w, SamplePtr ks, SamplePtr bs, std::function<bool()> going) {
    auto here = clean (params); if (here[G_GROOVE] < 1) here[G_GROOVE] = 2; const auto& style = styleNamed (w.style);
    if (w.alone && w.kick != w.bass) {
        int k = 0; while (k < 11 && starters()[(size_t) k].style != style.id) ++k; const auto typical = starterValues (k); const float note = here[B_ROOT] + here[B_PITCH] + here[B_FINE] / 100;
        for (int i = w.kick ? B_TYPE : K_START; i <= (w.kick ? B_LEVEL : K_LEVEL); ++i) here[(size_t) i] = typical[(size_t) i];
        if (w.kick) { here[B_PITCH] = here[B_FINE] = 0; here[B_ROOT] = sanitise (B_ROOT, std::round (69 + 12 * std::log2 (here[K_END] / 440))); } else { float hz = noteToHz (note); while (hz > 66) hz /= 2; while (hz < 33) hz *= 2; here[K_END] = sanitise (K_END, hz); } here[X_PHASE] = 0;
    }
    const Hearing now = Hearing::of (here.data(), bpm, {}, ks, bs); if (! w.kick && ! w.bass) return {};
    const int tries = std::clamp (w.count * 4, 8, 24); std::vector<Try> all ((size_t) tries); const std::array<std::vector<Range>, 2> spans { ranges (w.wild ? std::string_view {} : style.id, true), ranges (w.wild ? std::string_view {} : style.id, false) }; std::atomic<int> next { 0 }; std::atomic<bool> stop { false };
    const auto make = [&] (int number) {
        auto& t = all[(size_t) number]; std::mt19937 dice (w.seed * 7919u + (unsigned) number * 104729u); const auto chance = [&] { return (float) (dice() % 100000) / 100000.f; }; const auto bell = [&] { return chance() + chance() + chance() - 1.5f; }; t.v = here; auto& v = t.v; const float reach = std::clamp (w.variation, 0.f, 1.f);
        for (int side = 0; side < 2; ++side) {
            const bool kick = side == 0; if (! (kick ? w.kick : w.bass)) continue; const auto& bank = parents (kick); std::vector<const Parent*> fit; for (const auto& p : bank) if ((w.wild || p.style == style.id) && (kick || w.type < 0 || (int) p.v[B_TYPE] == w.type)) fit.push_back (&p);
            if (fit.empty()) for (const auto& p : bank) if (kick || w.type < 0 || (int) p.v[B_TYPE] == w.type) fit.push_back (&p); if (fit.empty()) for (const auto& p : bank) fit.push_back (&p);
            const Parent* a = fit[dice() % fit.size()]; std::vector<const Parent*> same; for (const auto* p : fit) if (p != a && (kick || w.wild || p->v[B_TYPE] == (w.near ? here[B_TYPE] : a->v[B_TYPE]))) same.push_back (p); const Parent* b = same.empty() ? a : same[dice() % same.size()];
            const Values& first = w.near ? here : a->v; const int from = kick ? K_START : B_TYPE, to = kick ? K_LEVEL : B_LEVEL; std::array<float, 32> way; for (float& x : way) x = chance() * (w.near ? .5f * reach : .25f + .75f * reach); const auto& span = spans[(size_t) side];
            for (int i = from; i <= to; ++i) {
                if (fixed (i)) { if (! w.near && (i == K_REVERSE || i == B_REVERSE || i == B_DC || (i >= KL_SUB && i <= KL_NOISE))) v[(size_t) i] = i == B_DC ? 1.f : 0.f; continue; } const float x = first[(size_t) i], y = b->v[(size_t) i];
                if (paramTable()[(size_t) i].curve == Curve::choice) { v[(size_t) i] = way[(size_t) groupOf (i)] > .6f && i != B_TYPE ? y : x; continue; }
                const float p = toNormalised (i, x), q = toNormalised (i, y); float n = p + way[(size_t) groupOf (i)] * (q - p); const bool used = x != paramTable()[(size_t) i].def || y != paramTable()[(size_t) i].def; if (used) n += bell() * (w.near ? .03f + .12f * reach : .02f + .1f * reach) * (w.wild ? 1.8f : 1.f);
                const auto& r = span[(size_t) i]; const float slack = .02f + .06f * reach; v[(size_t) i] = r.low > r.high ? x : toReal (i, std::clamp (n, std::min (r.low, p) - slack, std::max (r.high, p) + slack));
                if (! used) v[(size_t) i] = x;
            }
            if (kick) { v[KS_LEVEL] = 0; v[KS_SYNTH] = 1; } else if (v[B_TYPE] == 7 && ! (w.near && bs)) v[B_TYPE] = 0;
            t.name[side] = nameFor (style.id, kick, dice); t.from += (t.from.empty() ? "" : ". ") + (w.near ? std::string (kick ? "Kick" : "Bass") + ": yours, towards " + std::string (b->name) : a == b ? std::string (a->name) : std::string (a->name) + " x " + std::string (b->name));
        }
        if (w.kick) { push (v, w.aggression, { { K_DRIVE, .2f }, { K_AGGR, .3f }, { K_CLIP, .15f }, { K_CLICK, .1f } }); push (v, w.organic, { { K_TEXTURE, .2f }, { K_BODY, .25f }, { K_HARM, .15f } }); push (v, w.complexity, { { K_HARM, .2f }, { K_FENV, .1f }, { K_TEXTURE, .1f } }); push (v, w.intensity, { { K_PUNCH, .25f }, { K_TRANS, .15f }, { K_SUB, .15f } }); }
        if (w.bass) { push (v, w.aggression, { { B_DRIVE, .2f }, { B_AGGR, .3f }, { B_FDRIVE, .25f }, { B_RES, .08f } }); push (v, w.organic, { { B_ORGANIC, .4f }, { B_MOVE, .2f }, { B_WARM, .15f } }); push (v, w.complexity, { { B_FM, .2f }, { B_RES, .12f }, { B_FENV, .08f }, { B_MOVE, .2f } }); push (v, w.intensity, { { B_PUNCH, .35f }, { B_FENV, .06f }, { B_BODY, .15f } }); if (w.complexity > .4f && chance() < w.complexity) { v[B_FLFO] = .4f + 1.4f * chance() * w.complexity; v[B_FSYNC] = (float) (4 + (int) (dice() % 5)); v[B_FSHAPE] = (float) (dice() % 3); } }
        if (w.clean != 0) for (int i : { K_DRIVE, K_SAT, K_CLIP, K_FOLD, K_AGGR, B_DRIVE, B_SAT, B_CLIP, B_FOLD, B_CRUSH, B_MULTI, B_AGGR, B_FDRIVE }) if (Scene::ofKick (i) ? w.kick : w.bass) v[(size_t) i] = sanitise (i, v[(size_t) i] * (1 - .8f * w.clean));
        // the pair has to work: one note, a kick that leaves room at this tempo, balance, phase
        if (w.kick) { float hz = w.alone ? here[K_END] : noteToHz (v[B_ROOT] + v[B_PITCH] + v[B_FINE] / 100); while (hz > 66) hz /= 2; while (hz < 33) hz *= 2; v[K_END] = sanitise (K_END, hz); const float most = std::min (style.length.high, 60000 / (float) bpm * (v[G_GROOVE] == 1 ? .56f : .42f)); if (const float l = v[K_TAIL] + v[K_RELEASE]; l > most) { v[K_TAIL] *= most / l; v[K_RELEASE] *= most / l; v[K_DECAY] *= most / l; } v[K_SWEEP] = std::min (v[K_SWEEP], .55f * (v[K_TAIL] + v[K_RELEASE])); }
        Ear ear ({}, v, bpm, ks, bs); auto h = hear (ear); if (h.kick.rms < -60 || h.bass.rms < -60) return;
        const float wanted = .5f * (style.lead.low + style.lead.high), by = h.lead - wanted; auto x = ear.v; if (w.kick && w.bass) { const float down = h.peak + 1.2f; x[K_LEVEL] -= std::max (0.f, by) + std::max (-6.f, down); x[B_LEVEL] += std::min (0.f, by) - std::max (-6.f, down); } else if (w.kick) x[K_LEVEL] -= by; else x[B_LEVEL] += by;
        if (! w.alone && h.shared > .03f) { const auto ways = phases (ear); if (ways[0].gain > h.together + .5f) { x[X_PHASE] = ways[0].degrees; if (ways[0].flip) { const int flip = w.bass ? B_POLARITY : K_POLARITY; x[(size_t) flip] = 1 - x[(size_t) flip]; } } }
        for (int i : { K_LEVEL, B_LEVEL }) x[(size_t) i] = sanitise (i, x[(size_t) i]); ear = ear.with (x); h = hear (ear);
        if (h.bassLeft > -18 && w.bass) { x[B_RELEASE] = std::max (4.f, x[B_RELEASE] * .4f); ear = ear.with (x); h = hear (ear); }
        if (h.peak > -.8f) { const float down = h.peak + 1.2f; if (w.kick) x[K_LEVEL] -= down; if (w.bass) x[B_LEVEL] -= down; ear = ear.with (x); h = hear (ear); }
        t.v = ear.v; t.heard = std::move (h); t.score = t.heard.score (style); t.good = true;
    };
    const auto work = [&] (bool mine) { for (int k; (k = next++) < tries && ! stop;) { make (k); if (mine && going && ! going()) stop = true; } };
   #ifdef __EMSCRIPTEN__
    work (true);
   #else
    { std::vector<std::thread> crew; for (int k = 1; k < (int) std::clamp (std::thread::hardware_concurrency() / 2, 1u, 4u); ++k) crew.emplace_back (work, false); work (true); for (auto& c : crew) c.join(); }
   #endif
    if (stop) return {};
    std::stable_sort (all.begin(), all.end(), [] (const Try& a, const Try& b) { return a.good != b.good ? a.good : std::round (a.score.total / 3) > std::round (b.score.total / 3); });
    std::vector<Result> out; std::vector<const Try*> kept; const float apart = w.near ? .8f : 3.f;
    for (int pass = 0; pass < 2; ++pass) for (const auto& t : all) {     // different from what is there and from one another; a second look is less strict
        if ((int) out.size() >= w.count || ! t.good || t.score.total < (pass ? 45 : 65)) continue; const float need = pass ? apart * .4f : apart; bool fresh = distance (t.heard, now, w.kick, w.bass) > need; for (const auto* k : kept) fresh = fresh && k != &t && distance (t.heard, k->heard, w.kick, w.bass) > need; if (! fresh) continue;
        kept.push_back (&t); Result r; r.name[0] = t.name[0]; r.name[1] = t.name[1]; r.from = t.from; r.score = t.score; for (int i = 0; i < P_COUNT; ++i) if (t.v[(size_t) i] != here[(size_t) i]) r.values.push_back ({ i, t.v[(size_t) i] }); out.push_back (std::move (r));
    }
    return out;
}
std::string Make::json (const std::vector<Result>& all) {
    std::string s = "["; char t[64]; for (const auto& r : all) { s += s.size() > 1 ? ",{" : "{"; s += "\"kick\":\"" + r.name[0] + "\",\"bass\":\"" + r.name[1] + "\",\"from\":\"" + r.from + "\",\"score\":"; std::snprintf (t, sizeof t, "%.1f,\"parts\":[", (double) r.score.total); s += t; for (size_t i = 0; i < r.score.parts.size(); ++i) { std::snprintf (t, sizeof t, "%s%.0f", i ? "," : "", (double) (100 * r.score.parts[i])); s += t; } s += "],\"values\":["; for (size_t i = 0; i < r.values.size(); ++i) { std::snprintf (t, sizeof t, "%s[%d,%.6g]", i ? "," : "", r.values[i].first, (double) r.values[i].second); s += t; } s += "]}"; }
    return s + "]";
}

} // namespace kbb

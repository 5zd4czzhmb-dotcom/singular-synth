#include "kbb/Smart.h"
#include "Ear.h"
#include <cstdio>
#include <set>

namespace kbb {
using namespace ears;
namespace {
float settled (const Wave& kick, int from, int to) {                    // the pitch a kick ends on: the strongest frequency of what follows its sweep, while there is still something to hear
    Wave x (kick.begin() + from, kick.begin() + to); x = low (x, 200, false); const int piece = (int) (.01 * kRate); const double top = loudest (x, piece); if (top < 1e-7) return 0;
    int end = 0; for (int i = 0; i + piece <= (int) x.size(); i += piece) if (power (x, i, piece) > top * .02) end = i + piece;
    const int begin = std::max ((int) (end * .4), end - (int) (.06 * kRate)), n = std::max ((int) (.05 * kRate), end - begin); if (begin + n > (int) x.size()) x.resize ((size_t) (begin + n)); double best = 0, hz = 0;
    const auto look = [&] (double a, double b, double step) { for (double f = a; f <= b; f *= step) if (const double p = partial (x, begin, n, f); p > best) { best = p; hz = f; } };
    look (25, 160, 1.02); const double near = hz; look (near / 1.02, near * 1.02, 1.002); return (float) hz;
}
void voice (Hearing::Voice& o, const Ear& e, bool kick, float hz) {
    double all = 0, lows = 0, sides = 0, lowSides = 0, times = 0; std::vector<double> bands (Hearing::kBands, 0.); const int five = (int) (.005 * kRate);
    for (size_t i = 0; i < e.heard.size(); ++i) {
        const auto& t = kick ? e.heard[i].kick : e.heard[i].bass; const double w = e.loop.pieces[i].times; times += w; o.peak = std::max (o.peak, peak (t.mid)); all += w * power (t.mid); lows += w * power (low (t.mid, 150, true)); sides += w * power (t.side); lowSides += w * power (low (t.side, 120, true)); o.top = std::max (o.top, db (loudest (high (t.mid, 2000), five))); addBands (t.mid, bands, w);
    }
    all /= times; o.rms = db (all); o.low = db (lows / times); o.crest = o.peak - o.rms; o.side = db (sides / times) - o.rms; o.lowSide = db (lowSides / times) - o.low; if (o.rms < -80) { o.bands.fill (-90); return; }
    double under = 0, over = 0, sum = 1e-12; const int n = Hearing::kBands; for (int b = 0; b < n; ++b) { const double p = bands[(size_t) b] / times, f = bandHz (b, n); sum += p; if (f < std::max (24.f, .62f * hz)) under += p; if (f > 1000) over += p; o.bands[(size_t) b] = db (p); }
    o.rumble = db (under / sum); o.air = db (over / sum);
    // what stands out: a band against the average of an octave and a half around it, once the partials of the note are smoothed together
    std::vector<double> soft (n); for (int b = 0; b < n; ++b) { double s = 0; int c = 0; for (int k = std::max (0, b - 1); k <= std::min (n - 1, b + 1); ++k, ++c) s += bands[(size_t) k]; soft[(size_t) b] = s / c + 1e-14; }
    for (int b = 0; b < n; ++b) { const double f = bandHz (b, n); if (f < 170 || f > 7000 || db (soft[(size_t) b] / times) < o.rms - 24) continue; double s = 0; int c = 0; for (int k = b - 14; k <= b + 14; ++k) if (k >= 0 && k < n && std::abs (k - b) > 4) { s += 10 * std::log10 (soft[(size_t) k]); ++c; } const float out = (float) (10 * std::log10 (soft[(size_t) b]) - s / c); if (out > o.ring) { o.ring = out; o.ringHz = (float) f; } }
}
} // namespace
Hearing ears::hear (const Ear& e) {
    Hearing h; const auto& v = e.v; h.bars = e.loop.shape->bars; const int ms20 = (int) (.02 * kRate), size = e.loop.samples (e.bpm); double times = 0; for (auto& p : e.loop.pieces) times += p.times;
    // the note of the kick, on its first hit with room to land
    for (size_t i = 0; i < e.heard.size() && h.kick.hz == 0; ++i) { const auto hits = e.loop.hits (e.loop.pieces[i], v, e.bpm); for (size_t k = 0; k < hits.size(); ++k) if (hits[k].lane == Note::kick) {
        const auto& x = e.heard[i].kick.mid; int from = std::clamp ((int) hits[k].start, 0, size - 1), to = size; for (size_t m = k + 1; m < hits.size(); ++m) if (hits[m].lane == Note::kick) { to = std::min (to, (int) hits[m].start); break; } if (to - from < (int) (.06 * kRate)) continue;
        h.kick.hz = settled (x, from, to); const Wave one (x.begin() + from, x.begin() + to); const int five = (int) (.005 * kRate); const double top = loudest (one, five); int last = 0; for (int s = 0; s + five <= (int) one.size(); s += five) if (power (one, s, five) > top * .001) last = s + five; h.kick.length = (float) (1000. * last / kRate);
        double cross = -1; for (int s = 1; s < last; ++s) if (one[(size_t) s - 1] < 0 && one[(size_t) s] >= 0) { const double at = s - 1 + one[(size_t) s - 1] / (double) (one[(size_t) s - 1] - one[(size_t) s]); if (cross >= 0 && h.pitch.size() < 80) h.pitch.push_back ({ (float) (500 * (at + cross) / kRate), (float) (kRate / (at - cross)) }); cross = at; }
        break; } }
    const float note = v[B_ROOT] + v[B_PITCH] + v[B_FINE] / 100; h.bass.hz = noteToHz (note); h.apart = h.kick.hz > 0 ? semitones (h.kick.hz, h.bass.hz) : 0;
    voice (h.kick, e, true, h.kick.hz > 0 ? h.kick.hz : 40); voice (h.bass, e, false, h.bass.hz); h.lead = h.kick.rms - h.bass.rms; h.attack = h.kick.top - h.bass.top;
    { double p = 0; std::vector<double> bands ((size_t) Hearing::kBands, 0.); for (size_t i = 0; i < e.heard.size(); ++i) { const double w = e.loop.pieces[i].times / times; for (int s = 0; s < size; ++s) { const auto& b = e.heard[i].both; const float l = b.mid[(size_t) s] + b.side[(size_t) s], r = b.mid[(size_t) s] - b.side[(size_t) s]; h.peak = std::max (h.peak, std::max (std::abs (l), std::abs (r))); p += w * .5 * (l * l + r * r) / size; } addBands (e.heard[i].both.mid, bands, w); }
      h.peak = 0; for (auto& x : e.heard) for (size_t s = 0; s < x.both.mid.size(); ++s) h.peak = std::max (h.peak, std::abs (x.both.mid[s]) + std::abs (x.both.side[s])); h.peak = db (h.peak * (double) h.peak); h.rms = db (p); double mud = 0, all = 1e-12; for (int b = 0; b < Hearing::kBands; ++b) { h.bands[(size_t) b] = db (bands[(size_t) b]); all += bands[(size_t) b]; if (const double f = bandHz (b, Hearing::kBands); f > 180 && f < 450) mud += bands[(size_t) b]; } h.mud = db (mud / all); }
    if (h.kick.rms < -60 || h.bass.rms < -60) return h;                  // one of them is silent: nothing to compare

    // the low end, piece by piece of 5 ms: who is there, and what they make together
    struct Low { Wave k, b; }; std::vector<Low> lows; double kickTop = 0, bassTop = 0; for (auto& x : e.heard) { lows.push_back ({ low (x.kick.mid, 150, true), low (x.bass.mid, 150, true) }); kickTop = std::max (kickTop, loudest (lows.back().k, ms20)); bassTop = std::max (bassTop, loudest (lows.back().b, ms20)); }
    double over = 0, all = 0, sum = 0, apart = 0; std::vector<float> levels; std::map<int, std::vector<float>> byPitch; h.timeline.assign ((size_t) (e.loop.shape->ticks() / h.cell), { -72, -72, -72 }); const double perTick = size / (double) e.loop.unit;
    struct Bass { int at, pitch; float level; }; std::vector<Bass> notes; const double top = std::max (kickTop, bassTop);
    for (size_t i = 0; i < lows.size(); ++i) {
        const auto& piece = e.loop.pieces[i]; const auto& l = lows[i]; const auto hits = e.loop.hits (piece, v, e.bpm); const double w = piece.times;
        for (int s = 0; s < size; s += ms20) { const double k = power (l.k, s, ms20), b = power (l.b, s, ms20); all += w * b; if (k < kickTop * .01 || b < bassTop * .01) continue; over += w * std::min (k, b); double t = 0; const int end = std::min (size, s + ms20); for (int j = s; j < end; ++j) { const double x = l.k[(size_t) j] + l.b[(size_t) j]; t += x * x; } sum += w * t / (end - s); apart += w * (k + b); }
        const int cells = e.loop.unit / h.cell, wide = std::max (1, (int) (perTick * h.cell)); for (int c = 0; c < cells; ++c) { const int s = (int) (c * perTick * h.cell); double both = 0; for (int j = s; j < std::min (size, s + wide); ++j) { const double x = l.k[(size_t) j] + l.b[(size_t) j]; both += x * x; } const std::array<float, 3> f { std::max (-72.f, db (power (l.k, s, wide) / top)), std::max (-72.f, db (power (l.b, s, wide) / top)), std::max (-72.f, db (both / wide / top)) };
            for (int at : piece.all) for (int more = e.loop.unit == Pattern::kBeat ? 0 : 0; more < 1; ++more) h.timeline[(size_t) ((at / h.cell + c) % (int) h.timeline.size())] = f; }
        for (const auto& hit : hits) {
            const int from = std::clamp ((int) hit.start, 0, size - 1);
            if (hit.lane == Note::kick) {
                const float left = std::max (-60.f, db (power (l.b, from + ms20 / 8, ms20 / 2)) - db (bassTop)); h.bassLeft = std::max (h.bassLeft, left); if (left > -15) h.moments.push_back ({ Hearing::Moment::tail, hit.at, left });
            } else {
                const int n = std::max (ms20, std::min (hit.length, size - from)); const double b = power (l.b, from, n), k = power (l.k, from, n); double shared = 0, mine = 0, s = 0, t = 0; for (int j = from; j < from + n && j < size; j += ms20) { const double kk = power (l.k, j, ms20), bb = power (l.b, j, ms20); mine += bb; if (kk < kickTop * .01 || bb < bassTop * .01) continue; shared += std::min (kk, bb); s += kk + bb; double x = 0; const int end = std::min (size, j + ms20); for (int q = j; q < end; ++q) { const double y = l.k[(size_t) q] + l.b[(size_t) q]; x += y * y; } t += x / (end - j); }
                const float part = mine > 0 ? (float) (shared / mine) : 0; if (part > .5f) h.moments.push_back ({ Hearing::Moment::overlap, hit.at, part, hit.pitch }); if (part > .12f && s > 0 && db (t / s) < -2) h.moments.push_back ({ Hearing::Moment::cancel, hit.at, db (t / s), hit.pitch });
                if (h.kick.hz > 0 && part > .2f) { const float d = std::abs (semitones (h.kick.hz, noteToHz (note + (float) hit.pitch))); if (d > .7f && d < 2.6f) h.moments.push_back ({ Hearing::Moment::clash, hit.at, d, hit.pitch }); }
                if (hit.look == 0 && hit.length > .03 * kRate) { const float level = db (loudest (Wave (l.b.begin() + from, l.b.begin() + std::min (size, from + n)), ms20)); notes.push_back ({ hit.at, hit.pitch, level - 20 * std::log10 (std::max (.05f, hit.velocity)) }); } (void) b; (void) k;
            }
        }
    }
    if (e.loop.unit == Pattern::kBeat) for (int c = 0; c < (int) h.timeline.size(); ++c) h.timeline[(size_t) c] = h.timeline[(size_t) (c % (Pattern::kBeat / h.cell))];
    h.shared = all > 0 ? (float) (over / all) : 0; h.together = apart > 0 ? db (sum / apart + 1e-6) : 0;
    if (notes.size() > 1) { auto sorted = notes; std::sort (sorted.begin(), sorted.end(), [] (auto& a, auto& b) { return a.level < b.level; }); const float middle = sorted[sorted.size() / 2].level; h.uneven = sorted.back().level - sorted.front().level; std::set<int> told; for (auto& n : notes) if (std::abs (n.level - middle) > 4.5f && told.insert (n.pitch).second) h.moments.push_back ({ n.level > middle ? Hearing::Moment::loud : Hearing::Moment::weak, n.at, n.level - middle, n.pitch }); }
    std::sort (h.moments.begin(), h.moments.end(), [] (auto& a, auto& b) { return a.at < b.at; }); if (h.moments.size() > 200) h.moments.resize (200);
    return h;
}
/** 1 in the middle of the range, .88 at its edges, then down to 0 over `fade`. A range open on one side is as good anywhere in it. */
static float inside (float x, Style::Range r, float fade) {
    if (x < r.low || x > r.high) return .88f * std::clamp (1 - std::max (r.low - x, x - r.high) / fade, 0.f, 1.f); if (r.low <= -90 || r.high >= 90) return 1; return 1 - .12f * std::abs (2 * x - r.low - r.high) / (r.high - r.low);
}
Values ears::clean (const float* p) { Values v (p, p + P_COUNT); for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = sanitise (i, v[(size_t) i]); return v; }

std::vector<Way> ears::phases (const Ear& ear) {
    std::vector<Way> ways; std::vector<std::pair<Wave, Wave>> lows; const int ms20 = (int) (.02 * kRate); double kt = 0, bt = 0; for (auto& x : ear.heard) { lows.push_back ({ low (x.kick.mid, 150, true), x.bass.mid }); kt = std::max (kt, loudest (lows.back().first, ms20)); bt = std::max (bt, loudest (low (x.bass.mid, 150, true), ms20)); }
    for (int by = 0; by < 180; by += 30) {
        double apart = 0, cross = 0;
        for (const auto& [k, bass] : lows) { Turn there; Wave b = bass; there.set ((float) by, (float) kRate); for (float& x : b) x = there.process (x); b = low (b, 150, true); for (int s = 0; s < (int) k.size(); s += ms20) { if (power (k, s, ms20) < kt * .01 || power (b, s, ms20) < bt * .01) continue; for (int j = s; j < std::min ((int) k.size(), s + ms20); ++j) { apart += k[(size_t) j] * k[(size_t) j] + b[(size_t) j] * b[(size_t) j]; cross += 2 * k[(size_t) j] * b[(size_t) j]; } } }
        const float to = ear.v[X_PHASE] + (float) by; const bool round = to >= 180; const float at = round ? to - 180 : to; ways.push_back ({ db ((apart + cross) / (apart + 1e-12)), at, round }); ways.push_back ({ db ((apart - cross) / (apart + 1e-12)) - .1f, at, ! round });      // half a turn is the other polarity
    }
    std::sort (ways.begin(), ways.end(), [] (auto& a, auto& b) { return a.gain > b.gain; }); return ways;
}

Hearing Hearing::of (const float* params, double bpm, PatternPtr p, SamplePtr ks, SamplePtr bs) { return hear (Ear (std::move (p), clean (params), bpm, std::move (ks), std::move (bs))); }

Hearing::Score Hearing::score (const Style& s) const {
    Score o; auto& p = o.parts; if (kick.rms < -60 || bass.rms < -60) return o;
    p[Score::tune] = kick.hz > 0 ? std::clamp (1.12f - std::abs (apart) * .8f, 0.f, 1.f) : .8f;
    p[Score::room] = std::min (shared < s.overlap ? 1 - .12f * shared / s.overlap : .88f * std::clamp (1 - (shared - s.overlap) / .45f, 0.f, 1.f), bassLeft < -14 ? std::clamp (1 - (bassLeft + 26) / 100, .88f, 1.f) : .88f * std::clamp (1 - (bassLeft + 14) / 16, 0.f, 1.f));
    p[Score::phase] = shared < .03f ? 1.f : together > .3f ? std::min (1.f, .88f + .12f * (together - .3f) / 2.2f) : .88f * std::clamp (1 + (together - .3f) / 4.5f, 0.f, 1.f);
    p[Score::balance] = inside (lead, s.lead, 7);
    p[Score::punch] = std::min (inside (attack, { s.attack.low, 90 }, 10), inside (kick.length, { s.length.low * .8f, s.length.high * 1.2f }, 140));
    p[Score::tone] = .5f * inside (mud, { -90, s.mud.high }, 7) + .5f * inside (bass.air, s.air, 16);
    static constexpr float weights[] { .2f, .2f, .14f, .2f, .14f, .12f }; for (int i = 0; i < Score::kParts; ++i) o.total += 100 * weights[i] * p[(size_t) i];
    return o;
}

Smart Smart::of (const float* params, double bpm, const Style& style, PatternPtr pattern, SamplePtr ks, SamplePtr bs, std::function<bool()> going) {
    Smart m; Ear ear (std::move (pattern), clean (params), bpm, ks, bs); m.was = m.now = hear (ear); m.before = m.after = m.was.score (style); if (m.was.kick.rms < -60 || m.was.bass.rms < -60) return m;
    using Set = std::initializer_list<std::pair<int, float>>; using Of = float (*) (const Hearing&);
    const auto alive = [&] { return ! going || going(); };
    /** Tries settings from the lightest to the strongest until `enough`; keeps the best one when it helps `figure` by `least` and costs the score nothing. `better`: lower or higher is better. */
    const auto fix = [&] (const char* id, const std::vector<Values>& tries, Of figure, float least, auto cost, auto enough, int at = -1) {
        if (! alive()) return false; const float before = figure (m.now), start = cost (m.now), total = m.after.total; std::unique_ptr<Ear> best; Hearing heard; float lowest = start;
        for (const auto& t : tries) { if (! alive()) return false; auto e = std::make_unique<Ear> (ear.with (t)); auto h = hear (*e); const float c = cost (h); if (c < lowest - 1e-4f && h.score (style).total > total - 1.f) { lowest = c; best = std::move (e); heard = std::move (h); if (enough (heard)) break; } }
        if (! best || start - lowest < least) return false;
        Fix f { id, {}, before, figure (heard), 0, at }; for (int i = 0; i < P_COUNT; ++i) if (best->v[(size_t) i] != ear.v[(size_t) i]) f.values.push_back ({ i, ear.v[(size_t) i], best->v[(size_t) i] }); m.after = heard.score (style); f.gain = m.after.total - total; ear = std::move (*best); m.now = std::move (heard); m.fixes.push_back (std::move (f)); return true;
    };
    const auto with = [&] (Set l) { auto w = ear.v; for (auto [i, x] : l) w[(size_t) i] = sanitise (i, x); return w; }; const auto worst = [&] (Hearing::Moment::Kind k) { int at = -1; float most = 0; for (auto& x : m.now.moments) if (x.kind == k && std::abs (x.amount) > most) { most = std::abs (x.amount); at = x.at; } return at; };
    const auto& v = ear.v; const bool synth = v[KS_SYNTH] > 0 || ks == nullptr;

    if (m.now.kick.rumble > -20) { std::vector<Values> t; for (float hz : { 26.f, 30.f, 34.f }) if (hz > v[K_HIGHPASS] && hz < .8f * std::max (30.f, m.now.kick.hz)) t.push_back (with ({ { K_HIGHPASS, hz } })); fix ("rumble", t, [] (const Hearing& h) { return h.kick.rumble; }, 1.5f, [] (const Hearing& h) { return h.kick.rumble; }, [] (const Hearing& h) { return h.kick.rumble < -24; }); }
    if (m.now.kick.hz > 0 && std::abs (m.now.apart) > .3f) {              // the kick moves, by the shortest way: the bass follows the key of the track
        float to = v[K_END] * std::exp2 (m.now.apart / 12); if (to > 120) to /= 2; if (to < 25) to *= 2;
        fix ("tune", { synth ? with ({ { K_END, to } }) : with ({ { KS_TUNE, v[KS_TUNE] + m.now.apart } }) }, [] (const Hearing& h) { return h.apart; }, .2f, [] (const Hearing& h) { return std::abs (h.apart); }, [] (const Hearing& h) { return std::abs (h.apart) < .1f; });
    }
    if (m.now.bassLeft > -16) { std::vector<Values> t; for (float f = .88f; f > .4f; f *= .88f) t.push_back (with ({ { G_GATE, v[G_GATE] * f }, { B_RELEASE, std::min (v[B_RELEASE], std::max (6.f, v[B_RELEASE] * f * f)) } })); fix ("gate", t, [] (const Hearing& h) { return h.bassLeft; }, 2.5f, [] (const Hearing& h) { return h.bassLeft; }, [] (const Hearing& h) { return h.bassLeft < -22; }, worst (Hearing::Moment::tail)); }
    if (m.now.shared > style.overlap + .03f && synth) {                   // no more than a third off the kick, then the Booster does the rest
        const float goal = style.overlap; std::vector<Values> t; for (float f = .9f; f > .62f; f *= .9f) t.push_back (with ({ { K_TAIL, std::max (45.f, v[K_TAIL] * f) }, { K_DECAY, v[K_DECAY] * f }, { K_RELEASE, v[K_RELEASE] * f } }));
        fix ("tail", t, [] (const Hearing& h) { return h.shared; }, .04f, [] (const Hearing& h) { return h.shared; }, [goal] (const Hearing& h) { return h.shared <= goal; }, worst (Hearing::Moment::overlap));
    }
    if (m.now.shared > style.overlap + .03f) { const float goal = style.overlap; std::vector<Values> t; for (float x = std::max (.25f, v[X_BOOST] + .15f); x < .72f; x += .15f) t.push_back (with ({ { X_BOOST, x } })); fix ("share", t, [] (const Hearing& h) { return h.shared; }, .04f, [] (const Hearing& h) { return h.shared; }, [goal] (const Hearing& h) { return h.shared <= goal; }, worst (Hearing::Moment::overlap)); }
    if (m.now.shared > .03f && m.now.together < .5f && std::abs (m.now.apart) <= .6f && alive()) {       // turning the bass and flipping it go through every phase there is. Tried on the recorded sounds first, then heard for real
        const auto ways = phases (ear); std::vector<Values> t; for (size_t i = 0; i < 3 && ways[i].gain > m.now.together + 1; ++i) t.push_back (with ({ { X_PHASE, ways[i].degrees }, { B_POLARITY, ways[i].flip ? 1 - v[B_POLARITY] : v[B_POLARITY] } }));
        fix ("phase", t, [] (const Hearing& h) { return h.together; }, 1, [] (const Hearing& h) { return -h.together; }, [&ways] (const Hearing& h) { return h.together > ways[0].gain - .5f; }, worst (Hearing::Moment::cancel));
    }
    // equalising comes before the balance: a cut changes the level
    const auto cut = [&] (const char* id, bool kick, float hz, float over, Of figure, auto cost, auto enough) { const int f = kick ? M_KFREQ : M_BFREQ, g = kick ? M_KMID : M_BMID; if (v[(size_t) g] != 0 && std::abs (std::log2 (v[(size_t) f] / hz)) > .5f) return; std::vector<Values> t; for (float x : { .45f, .75f }) t.push_back (with ({ { f, hz }, { g, std::max (-9.f, v[(size_t) g] - over * x) } })); fix (id, t, figure, 1.2f, cost, enough); };
    if (m.now.bass.ring > style.ring + 1) cut ("bassring", false, m.now.bass.ringHz, m.now.bass.ring - style.ring + 5, [] (const Hearing& h) { return h.bass.ring; }, [] (const Hearing& h) { return h.bass.ring; }, [] (const Hearing& h) { return h.bass.ring < 9; });
    if (m.now.kick.ring > 11) cut ("kickring", true, m.now.kick.ringHz, m.now.kick.ring - 6, [] (const Hearing& h) { return h.kick.ring; }, [] (const Hearing& h) { return h.kick.ring; }, [] (const Hearing& h) { return h.kick.ring < 8; });
    if (const float goal = style.mud.high; m.now.mud > goal + 1) {        // whoever holds more of it gives way
        const auto part = [] (const Hearing::Voice& x) { double p = 0; for (int b = 0; b < Hearing::kBands; ++b) if (const double f = bandHz (b, Hearing::kBands); f > 180 && f < 450) p += std::pow (10, x.bands[(size_t) b] / 10); return p; };
        cut ("mud", part (m.now.kick) > part (m.now.bass), 290, std::min (9.f, 2 * (m.now.mud - goal) + 2), [] (const Hearing& h) { return h.mud; }, [] (const Hearing& h) { return h.mud; }, [goal] (const Hearing& h) { return h.mud < goal; });
    }
    if (m.now.bass.air < style.air.low - 3) { const float goal = style.air.low; std::vector<Values> t; for (float x : { .2f, .35f, .5f }) t.push_back (with ({ { B_SAT, v[B_SAT] + x } })); fix ("speak", t, [] (const Hearing& h) { return h.bass.air; }, 1.5f, [goal] (const Hearing& h) { return std::max (0.f, goal - h.bass.air); }, [goal] (const Hearing& h) { return h.bass.air > goal; }); }
    if (m.now.attack < style.attack.low - 1) {
        const float need = style.attack.low - m.now.attack, goal = style.attack.low; std::vector<Values> t; t.push_back (with ({ { M_BHIGH, std::max (-9.f, v[M_BHIGH] - std::clamp (need * .8f, 1.5f, 5.f)) } })); if (synth) t.push_back (with ({ { M_BHIGH, std::max (-9.f, v[M_BHIGH] - std::clamp (need * .6f, 1.5f, 4.f)) }, { K_CLICK, v[K_CLICK] + .2f }, { KL_CLICK, 0 } })); t.push_back (with ({ { M_BHIGH, std::max (-9.f, v[M_BHIGH] - std::clamp (need * .6f, 1.5f, 5.f)) }, { K_TRANS, v[K_TRANS] + .3f } }));
        fix ("attack", t, [] (const Hearing& h) { return h.attack; }, 1.2f, [goal] (const Hearing& h) { return std::max (0.f, goal - h.attack); }, [goal] (const Hearing& h) { return h.attack >= goal; });
    }
    if (m.now.bass.lowSide > -22) { std::vector<Values> t; for (float hz : { 180.f, 250.f, 350.f }) if (hz > v[B_MONO]) t.push_back (with ({ { B_MONO, hz } })); fix ("mono", t, [] (const Hearing& h) { return h.bass.lowSide; }, 3, [] (const Hearing& h) { return h.bass.lowSide; }, [] (const Hearing& h) { return h.bass.lowSide < -28; }); }
    if (m.now.lead < style.lead.low - .4f || m.now.lead > style.lead.high + .4f) {      // to the nearest edge of what the style does, and a little inside. The louder of the two comes down: nothing gets louder
        const float to = m.now.lead < style.lead.low ? style.lead.low + .5f : style.lead.high - .5f, by = to - m.now.lead; const bool bass = by > 0; const auto w = with ({ { bass ? B_LEVEL : K_LEVEL, v[bass ? B_LEVEL : K_LEVEL] - std::abs (by) } });
        fix ("level", { w }, [] (const Hearing& h) { return h.lead; }, .4f, [to] (const Hearing& h) { return std::abs (h.lead - to); }, [] (const Hearing&) { return true; });
    }
    if (m.now.peak > -.8f && v[M_LIMIT] <= 0) fix ("headroom", { with ({ { M_LEVEL, v[M_LEVEL] - m.now.peak - 1 } }) }, [] (const Hearing& h) { return h.peak; }, .2f, [] (const Hearing& h) { return h.peak; }, [] (const Hearing&) { return true; });
    return m;
}

std::vector<Hearing::Score> scoreAgainst (const float* params, bool kicks, const std::vector<std::vector<std::pair<int, float>>>& sounds, double bpm, const Style& style) {
    auto v = clean (params); if (kicks) v[KS_LEVEL] = 0; else if (v[B_TYPE] == 7) v[B_TYPE] = 0; const Ear ear ({}, v, bpm, {}, {}); std::vector<Hearing::Score> out;
    for (const auto& s : sounds) { auto w = v; for (auto [i, x] : s) if (i >= 0 && i < P_COUNT) w[(size_t) i] = sanitise (i, x); out.push_back (hear (ear.with (w)).score (style)); }
    return out;
}

// ---------------------------------------------------------------- for the interface
static void put (std::string& s, const char* name, float x) { char t[64]; std::snprintf (t, sizeof t, "\"%s\":%.3f,", name, (double) x); s += t; }
template <typename L> static void list (std::string& s, const char* name, const L& l) { s += std::string ("\"") + name + "\":["; char t[32]; bool first = true; for (float x : l) { std::snprintf (t, sizeof t, "%s%.1f", first ? "" : ",", (double) x); s += t; first = false; } s += "],"; }
static std::string toJson (const Hearing::Score& o) { std::string s = "{"; put (s, "total", o.total); list (s, "parts", [&] { std::vector<float> p; for (float x : o.parts) p.push_back (100 * x); return p; }()); s.back() = '}'; return s; }
static std::string toJson (const Hearing::Voice& o) { std::string s = "{"; put (s, "peak", o.peak); put (s, "rms", o.rms); put (s, "crest", o.crest); put (s, "hz", o.hz); put (s, "low", o.low); put (s, "top", o.top); put (s, "length", o.length); put (s, "rumble", o.rumble); put (s, "air", o.air); put (s, "side", o.side); put (s, "lowSide", o.lowSide); put (s, "ringHz", o.ringHz); put (s, "ring", o.ring); list (s, "bands", o.bands); s.back() = '}'; return s; }
std::string toJson (const Hearing& h, const Style& style) {
    std::string s = "{\"kick\":" + toJson (h.kick) + ",\"bass\":" + toJson (h.bass) + ",\"score\":" + toJson (h.score (style)) + ","; put (s, "peak", h.peak); put (s, "rms", h.rms); put (s, "apart", h.apart); put (s, "lead", h.lead); put (s, "attack", h.attack); put (s, "shared", h.shared); put (s, "together", h.together); put (s, "bassLeft", h.bassLeft); put (s, "mud", h.mud); put (s, "uneven", h.uneven); put (s, "bars", (float) h.bars); put (s, "cell", (float) h.cell); list (s, "bands", h.bands);
    std::vector<float> flat; for (auto& c : h.timeline) for (float x : c) flat.push_back (x); list (s, "timeline", flat); flat.clear(); for (auto& c : h.pitch) for (float x : c) flat.push_back (x); list (s, "pitch", flat); s += "\"moments\":["; char t[96]; static const char* const kinds[] { "overlap", "cancel", "tail", "loud", "weak", "clash" };
    for (size_t i = 0; i < h.moments.size(); ++i) { const auto& m = h.moments[i]; std::snprintf (t, sizeof t, "%s{\"kind\":\"%s\",\"at\":%d,\"amount\":%.2f,\"pitch\":%d}", i ? "," : "", kinds[m.kind], m.at, (double) m.amount, m.pitch); s += t; }
    return s + "]}";
}
std::string Smart::json() const {
    std::string s = "{\"before\":" + kbb::toJson (before) + ",\"after\":" + kbb::toJson (after) + ",\"fixes\":["; char t[96];
    for (size_t i = 0; i < fixes.size(); ++i) { const auto& a = fixes[i]; std::snprintf (t, sizeof t, "%s{\"id\":\"%s\",\"before\":%.3f,\"after\":%.3f,\"gain\":%.2f,\"at\":%d,\"values\":[", i ? "," : "", a.id, (double) a.before, (double) a.after, (double) a.gain, a.at); s += t; for (size_t k = 0; k < a.values.size(); ++k) { std::snprintf (t, sizeof t, "%s[%d,%.6g,%.6g]", k ? "," : "", a.values[k].param, (double) a.values[k].from, (double) a.values[k].to); s += t; } s += "]}"; }
    return s + "]}";
}

} // namespace kbb

// Hearing the bass of a song: made here by the engine itself, with a kick, breaks and leads over it, then listened to.
#include "vortex/Bass.h"
#include "vortex/Create.h"
#include "vortex/Phrase.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <future>
#include <set>
#include <string>
using namespace vortex;
static int failures = 0; template <typename... A> static void check (bool ok, const char* f, A... a) { if (! ok) ++failures; std::printf ("%s ", ok ? "ok  " : "FAIL"); if constexpr (sizeof... (a) > 0) std::printf (f, a...); else std::printf ("%s", f); std::printf ("\n"); }
constexpr double rate = 22050;
/** One sound playing `p` from the start of a song of `bars` bars; `on` says which bars it plays in. */
static std::vector<float> part (int preset, const Phrase& p, int bars, double bpm, const std::string& on, bool kick, bool notes = true) {
    auto e = std::make_unique<Engine>(); const auto s = Patch::preset (preset); auto v = s.values; v[P_QUALITY] = 0; v[P_KICK] = kick ? 1.f : 0.f; e->loadState (v.data()); for (int i = 0; i < kSteps; ++i) e->setStep (i, s.steps[(size_t) i]); for (int i = 0; i < kRoutes; ++i) e->setRoute (i, s.routes[(size_t) i]); for (int i = 0; i < kLinks; ++i) e->setLink (i, s.links[(size_t) i]); e->prepare (rate);
    const int total = (int) std::lround (bars * 240 / bpm * rate); std::vector<float> l ((size_t) total), r ((size_t) total); PhrasePlayer pl; pl.set (p.notes.data(), (int) p.notes.size(), p.bars); int at = 0;
    for (int b = 0; b < bars; ++b) { const int end = (int) std::lround ((b + 1) * 240 / bpm * rate); const bool plays = on[(size_t) b] != '.'; pl.play (plays && notes); while (at < end) { const int n = std::min (256, end - at); pl.render (*e, l.data() + at, r.data() + at, n, rate, bpm, at / rate * bpm / 60, plays); at += n; } }
    for (int i = 0; i < total; ++i) l[(size_t) i] = .5f * (l[(size_t) i] + r[(size_t) i]); return l;
}
static void add (std::vector<float>& to, const std::vector<float>& x, float g) { for (size_t i = 0; i < to.size() && i < x.size(); ++i) to[i] += g * x[i]; }
static std::string picture (const BassMap& m) { std::string s; for (int b = 0; b < m.bars(); ++b) s += m.rest (b) ? '.' : '#'; return s; }

int main (int argc, char** argv) {
    const bool talk = argc > 1; const int only = argc > 2 ? std::atoi (argv[2]) : -1, one = argc > 3 ? std::atoi (argv[3]) : -1; static const char* const song = "####...#####..###.######"; const int bars = (int) std::strlen (song);
    std::vector<int> basses, leads; for (int k = 0; k < (int) demoPresets().size(); ++k) { const std::string c = demoPresets()[(size_t) k].category; if (c == "Psy Bass") basses.push_back (k); if (c == "FM Screech" || c == "Hi-Tech Stab") leads.push_back (k); }
    for (const int how : { 0, 1, 2 }) {                                               // the bass alone, kick and bass, the whole song
        int tried = 0, roots = 0, maps = 0, tempos = 0; double right = 0, steps = 0;
        if (only >= 0 && how != only) continue;
        struct Result { bool root, tempo, map; int good, all; std::string say; }; std::vector<std::future<Result>> jobs; for (int t = 0; t < 14; ++t) if (one < 0 || t == one) jobs.push_back (std::async (std::launch::async, [&, t] {
            const int root = (t * 5 + 1) % 12; const double bpm = (t % 4 == 3) ? 186.5 : 150 + 10 * (t % 8); const auto line = compose ({ RoleBass, t % kMoods, root, t % 3, 2, .8f, .25f }, (std::uint32_t) t + 9); const int which = basses[(size_t) (t * 7) % basses.size()];
            auto mix = part (which, line, bars, bpm, song, false); if (how) add (mix, part (which, line, bars, bpm, song, true, false), 1); if (how == 2) { add (mix, part (leads[(size_t) (t * 11) % leads.size()], compose ({ RoleLead, t % kMoods, root, 0, 4, .6f, .4f }, (std::uint32_t) t), bars, bpm, std::string ((size_t) bars, '#'), false), .6f); }
            const auto m = hearBass (mix.data(), (int) mix.size(), rate, t % 2 ? bpm : 0); const bool rootOk = m.root == root, tempoOk = std::abs (m.bpm - bpm) < .02; const auto seen = picture (m); const bool mapOk = seen == song; int good = 0, all = 0; if (mapOk) for (int b = 0; b < bars; ++b) if (song[b] == '#') for (int k = 0; k < 16; ++k) { int want = -1; for (auto& n : line.notes) if (n.at == ((b % 2) * 16 + k) * kSixteenth) want = n.key; ++all; const int got = m.steps[(size_t) (b * 16 + k)]; good += (want < 0) == (got < 0) && (want < 0 || (got - want) % 12 == 0); }
            char line2[400]; std::snprintf (line2, sizeof line2, "     %d/%d %-22s bpm %.1f -> %.2f root %d -> %d scale %d  %s  steps %d/%d\n", how, t, demoPresets()[(size_t) which].name, bpm, m.bpm, root, m.root, m.scale, seen.c_str(), good, all); return Result { rootOk, tempoOk, mapOk, good, all, talk || ! rootOk || ! tempoOk || ! mapOk ? line2 : "" };
        }));
        for (auto& j : jobs) { const auto r = j.get(); ++tried; roots += r.root; tempos += r.tempo; maps += r.map; right += r.good; steps += r.all; std::printf ("%s", r.say.c_str()); }
        static const char* const names[] { "a bass alone", "kick and bass", "a whole song" }; check (tempos == tried && roots >= tried * 7 / 10 && maps == tried, "%s: tempo %d, key %d, breaks %d of %d; %.0f %% of the sixteenths read right", names[how], tempos, roots, maps, tried, 100 * right / std::max (1., steps));
    }
    { // the map as text, and what is not one
        BassMap m; m.bpm = 187.5; for (int b = 0; b < 12; ++b) for (int k = 0; k < 16; ++k) m.steps.push_back (b == 11 ? BassMap::Unknown : b >= 4 && b < 8 ? BassMap::None : k % 4 == 0 ? BassMap::None : k == 6 ? 34 : k == 15 ? 73 : 33); m.tune(); const auto back = BassMap::read (m.write()); const auto plan = m.plan();
        check (back.steps == m.steps && back.bpm == m.bpm && back.root == m.root && back.scale == m.scale && m.root == 9, "the map survives being written: %s", m.write().substr (0, 40).c_str());
        check (m.breaks() == 1 && m.barsAway() == 4 && plan[3] == 0 && plan[4] == 1 && plan[6] == 1 && plan[7] == 2 && plan[8] == 0 && plan[11] == 0, "one break of four bars, its last bar brings the bass back, what was not heard is not a break");
        int bad = 0; for (const char* t : { "", "1|", "2|19000|5|0|................", "1|19000|5|0|...", "1|19000|5|0|{}{}{}{}{}{}{}{}", "1|1|5|0|................", "x|19000|5|0|................" }) bad += BassMap::read (t).bars() > 0; check (bad == 0, "nonsense is refused"); std::vector<float> none (40000, 0.f), noise (40000); std::uint32_t z = 1; for (float& x : noise) { z = z * 1664525u + 1013904223u; x = (float) (z >> 8) / 16777216.f - .5f; } check (! hearBass (none.data(), 40000, 44100, 190).known() && ! hearBass (none.data(), 10, 44100, 0).known(), "silence has no bass"); hearBass (noise.data(), 40000, 44100, 0);
    }
    const auto songOf = [] (int root, int holes) { BassMap m; for (int b = 0; b < 32; ++b) for (int k = 0; k < 16; ++k) { const bool on = holes ? (k % 8 == 1 || k % 8 == 2 || k % 8 == 5) : k % 4 != 0; m.steps.push_back (b >= 16 && b < 20 ? BassMap::None : on ? (std::int8_t) ((root < 4 ? 36 : 24) + root + (b % 2 && k > 12 ? 1 : 0)) : BassMap::None); } m.tune(); return m; };
    { // phrases over a bass
        int rubs = 0, strong = 0, outside = 0, longOnes = 0, awayNotes = 0, holes = 0, plain = 0, all = 0, allPlain = 0, same = 0, unlike = 0, tried = 0;
        for (int t = 0; t < 360; ++t) { const int root = t % 12; const auto song = songOf (root, t % 2); const PhraseAsk a { t % 2, t % kMoods, root, t % 5, 1 << (t % 4), .6f, .4f }; const auto p = compose (a, (std::uint32_t) t, song); const auto again = compose (a, (std::uint32_t) t, song); const auto old = compose (a, (std::uint32_t) t); same += again.with.notes == p.with.notes && again.away.notes == p.away.notes; unlike += p.away.notes != p.with.notes; ++tried; const auto bass = song.under (a.bars); const auto& s = scaleSteps (a.scale);
            for (const auto* q : { &p.with, &p.away, &p.back }) for (auto& n : q->notes) outside += std::find (s.begin(), s.end(), ((n.key - root) % 12 + 12) % 12) == s.end();
            for (auto& n : p.with.notes) { const int b = bass[(size_t) (n.at / kSixteenth)]; if (n.velocity >= 100) { ++strong; const int g = b < 0 ? 0 : ((n.key - b) % 12 + 12) % 12; rubs += g == 1 || g == 11; } if (t % 2) { ++all; holes += b < 0; } } if (t % 2) for (auto& n : old.notes) { ++allPlain; plain += bass[(size_t) (n.at / kSixteenth)] < 0; } for (auto& n : p.away.notes) { ++awayNotes; longOnes += n.length > kSixteenth; } }
        check (outside == 0 && rubs == 0 && strong > 500, "%d phrases over a bass: all in the scale, no strong note a semitone away from it (%d strong notes)", tried, strong); check (same == tried && unlike == tried, "same seed, same phrases; a break never gets the phrase of the bass"); check (holes * 1. / all > plain * 1. / allPlain + .08, "notes in the holes of the bass: %.0f %% instead of %.0f %%", 100. * holes / all, 100. * plain / allPlain); check (longOnes * 2 > awayNotes, "longer notes in the breaks (%d of %d)", longOnes, awayNotes);
        const auto song = songOf (5, 0); const auto p = compose ({ 0, 0, 5, 0, 4, .6f, .4f }, 3, song); const auto line = alongSong (p, song.plan()); bool placed = true; int with = 0, away = 0, back = 0; for (auto& n : line) { const int b = n.at / 384; placed = placed && n.at + n.length <= (b + 1) * 384; (b < 16 || b >= 20 ? with : b == 19 ? back : away)++; } int want = 0; for (int b = 16; b < 19; ++b) for (auto& n : p.away.notes) want += n.at / 384 == b % p.away.bars; check (placed && away == want && back == (int) p.back.notes.size() && with > 100, "the whole song as notes: %d with the bass, %d in the break, %d to come back", with, away, back); const auto file = midiFile (line, 32 * 384, 190, "song"); check (file.size() > line.size() * 7 && file[0] == 'M', "and as a MIDI file (%d bytes)", (int) file.size());
        // the player follows the plan, whatever the block
        for (int block : { 64, 441, 5000 }) { auto e = std::make_unique<Engine>(); e->prepare (48000); auto pl = std::make_unique<PhrasePlayer>(); Phrase one; one.bars = 1; one.notes = { { 0, 20, 60, 100 } }; Note two { 96, 20, 70, 100 }, three { 192, 20, 80, 100 }; pl->set (one.notes.data(), 1, 1); pl->setAway (&two, 1, 1, &three, 1); const std::uint8_t plan[] { 0, 1, 2, 0 }; pl->setPlan (plan, 4); pl->play (true); std::vector<float> l (5000), r (5000); const double quarter = 48000 * 60 / 190.; std::string places; double was = -1; for (long at = 0; at < (long) (quarter * 20); at += block) { pl->render (*e, l.data(), r.data(), block, 48000, 190, at / quarter, true); const double here = pl->place(), songAt = (at + block) / quarter * 96; if (std::abs (std::remainder (here - songAt, 384)) > 2) places += "!"; was = here; } (void) was; pl->play (false); pl->render (*e, l.data(), r.data(), block, 48000, 190, 0, false); check (places.empty(), "the player stays with the song across breaks, blocks of %d", block); }
    }
    { // sounds made for a song, next to sounds made alone
        auto c = std::make_unique<Creator>(); double low[2] {}, tuned[2] {}; int n = 0, wrong = 0, bad = 0; const auto now = Patch::preset (3); for (int k = 0; k < 12; ++k) { const int kind = k % 6 == 5 ? 7 : k % 6; const auto song = songOf ((k * 7) % 12, k % 2); const auto plain = c->generate (now, kind, (std::uint32_t) k * 31 + 1), fits = c->generate (now, kind, (std::uint32_t) k * 31 + 1, {}, nullptr, &song); const auto again = c->generate (now, kind, (std::uint32_t) k * 31 + 1, {}, nullptr, &song); wrong += ! (again.values == fits.values);
            int i = 0; for (const auto* p : { &plain, &fits }) { const auto h = c->listen (*p, false, nullptr, &song); low[i] += h.low; tuned[i] += h.tuned; if (i) { const float v = p->values[P_VOLUME]; bad += ! h.finite || h.peak + v > 0 || h.rms + v > -14 || h.rms + v < -26; } ++i; } ++n; if (talk) { const auto a = c->listen (plain, false, nullptr, &song), b = c->listen (fits, false, nullptr, &song); std::printf ("     %-12s low %.3f -> %.3f tuned %.2f -> %.2f tail %.0f -> %.0f rms %.1f\n", recipe (kind).name, a.low, b.low, a.tuned, b.tuned, a.tail, b.tail, b.rms); } }
        check (wrong == 0 && bad == 0, "%d sounds made for a song: same seed same sound (%d not), at the right level (%d not)", n, wrong, bad); check (low[1] < low[0] * .5 && low[1] / n < .03, "they leave the low end to the bass: %.1f %% of them under 140 Hz instead of %.1f %%", 100 * low[1] / n, 100 * low[0] / n); check (tuned[1] > tuned[0] + .04 * n, "they are in its key: %.0f %% of their middle on the scale instead of %.0f %%", 100 * tuned[1] / n, 100 * tuned[0] / n);
        Locks k; k.params.set (P_CUT); k.areas = 1 << AreaGlitch; const auto song = songOf (5, 0); const auto p = c->generate (now, 0, 5, k, nullptr, &song); check (p.values[P_CUT] == now.values[P_CUT] && p.steps == now.steps, "what is locked stays locked"); BassMap nothing; check (c->generate (now, 2, 9, {}, nullptr, &nothing).values == c->generate (now, 2, 9).values, "without a bass, Generate is what it was");
    }
    std::printf (failures ? "%d failure(s)\n" : "all good\n", failures); return failures != 0;
}

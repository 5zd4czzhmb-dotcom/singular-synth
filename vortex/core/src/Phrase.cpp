#include "vortex/Phrase.h"
#include "vortex/Bass.h"
#include "vortex/Engine.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace vortex {
static const char* const roles[kRoles] { "Lead", "Glitch", "Bass" };
static const char* const scales[kScales] { "Phrygian", "Phrygian dominant", "Harmonic minor", "Minor", "Locrian", "Double harmonic", "Chromatic" };
static const std::vector<int> steps[kScales] { { 0, 1, 3, 5, 7, 8, 10 }, { 0, 1, 4, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 8, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 1, 3, 5, 6, 8, 10 }, { 0, 1, 4, 5, 7, 8, 11 }, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } };

/** What a mood is made of. Shares are chances from 0 to 1. */
struct Mood { const char* name; float home, octave, leap, slide, roll, run, rest; int cell, width; };      // home: back to the root; cell: length of the repeated motif in sixteenths, 0 for a whole bar; width: scale steps a line may cover
static const Mood moods[kMoods] {
    { "Dark",      .50f, .10f, .12f, .10f, .08f, .15f, .10f, 0,  5 },
    { "Acid",      .34f, .34f, .14f, .36f, .04f, .10f, .08f, 0,  7 },
    { "Alien",     .18f, .22f, .50f, .18f, .12f, .10f, .18f, 0, 14 },
    { "Frantic",   .22f, .14f, .20f, .04f, .26f, .50f, .00f, 0, 10 },
    { "Hypnotic",  .40f, .16f, .10f, .08f, .02f, .00f, .06f, 3,  5 },
    { "Machine",   .72f, .12f, .10f, .00f, .34f, .06f, .16f, 0,  3 } };
const char* roleName (int i) { return roles[std::clamp (i, 0, kRoles - 1)]; }
const char* moodName (int i) { return moods[std::clamp (i, 0, kMoods - 1)].name; }
const char* scaleName (int i) { return scales[std::clamp (i, 0, kScales - 1)]; }
const std::vector<int>& scaleSteps (int i) { return steps[std::clamp (i, 0, kScales - 1)]; }

namespace {
struct Dice {
    std::uint64_t s; explicit Dice (std::uint32_t seed) : s (seed * 0x9E3779B97F4A7C15ull + 0x2545F4914F6CDD1Dull) {}
    float one() { s += 0x9E3779B97F4A7C15ull; auto z = s; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return (float) ((z ^ (z >> 31)) >> 40) / 16777216.f; }
    bool maybe (float chance) { return one() < chance; }
    int below (int n) { return std::min (n - 1, (int) (one() * (float) n)); }
};
/** One sixteenth of a motif: how many strikes it holds, and which step of the scale. */
struct Slot { int strikes = 0, degree = 0; bool accent = false, slide = false, climb = false; };
using Bar = std::array<Slot, 16>;
struct Place { int base, degrees; const std::vector<int>& scale; int low, high; };
int keyOf (const Place& p, int degree) {                       // any degree, even below the root, as a key inside the register
    const int n = (int) p.scale.size(), turn = degree >= 0 ? degree / n : -((-degree + n - 1) / n); int key = p.base + 12 * turn + p.scale[(size_t) (degree - turn * n)];
    while (key > p.high) key -= 12; while (key < p.low) key += 12; return key;
}
Place placeOf (const PhraseAsk& a) {
    const int base = a.role == RoleBass ? (a.root < 4 ? 24 + 12 + a.root : 24 + a.root) : a.role == RoleGlitch ? 48 + a.root : 48 + (a.root < 4 ? 12 : 0) + a.root;     // basses from E, leads from E in the middle of the keyboard
    return { base, (int) scaleSteps (a.scale).size(), scaleSteps (a.scale), base - (a.role == RoleBass ? 0 : 12), base + (a.role == RoleBass ? 12 : 31) };
}

/** Strong places first, but hi-tech lives between them: the sixteenths that follow a beat weigh nearly as much. */
float weight (int role, int k) { static constexpr float lead[4] { 1, .72f, .86f, .78f }, glitch[4] { .7f, .85f, .75f, .95f }; return role == RoleGlitch ? glitch[k % 4] : lead[k % 4]; }

Bar bassBar (Dice& d, const PhraseAsk& a, const Mood& m, bool last) { // the beat belongs to the kick; the three sixteenths after it roll
    Bar b; const int n = (int) scaleSteps (a.scale).size(); const float dense = .55f + .45f * a.density * 1.4f;
    for (int k = 0; k < 16; ++k) if (k % 4) { auto& s = b[(size_t) k]; s.strikes = d.maybe (dense) || k % 4 == 2 ? 1 : 0; s.accent = k % 4 == 2; if (d.maybe (a.wild * .22f)) s.degree = d.maybe (.5f) ? 1 : d.maybe (m.octave + .2f) ? n : d.maybe (.5f) ? -1 : n > 6 ? 4 : 5; if (s.strikes && d.maybe (m.roll * a.wild * .7f)) s.strikes = 2; s.slide = d.maybe (m.slide * a.wild * .6f); }
    if (last) for (int k = 13; k < 16; ++k) if (d.maybe (.25f + .6f * a.wild)) { b[(size_t) k].strikes = std::max (1, b[(size_t) k].strikes); b[(size_t) k].degree = k - 12 - (d.maybe (.5f) ? 0 : 3); }
    return b;
}
Bar freeBar (Dice& d, const PhraseAsk& a, const Mood& m) {
    Bar b; const bool glitch = a.role == RoleGlitch; const int n = (int) scaleSteps (a.scale).size(), width = std::max (2, (int) ((float) m.width * (.5f + a.wild)));
    const float dense = std::clamp (.12f + 1.05f * a.density - m.rest * .5f, .1f, 1.f); int at = 0, turn = d.maybe (.5f) ? 1 : -1;
    for (int k = 0; k < 16; ++k) {
        auto& s = b[(size_t) k]; s.strikes = k == 0 ? (d.maybe (glitch ? .6f : .95f) ? 1 : 0) : d.maybe (std::min (1.f, dense * weight (a.role, k) * 1.12f)) ? 1 : 0;
        if (d.maybe (m.home)) at = 0; else if (d.maybe (m.leap * (.5f + a.wild))) { at = d.below (2 * width) - width / 2; turn = -turn; } else { at += turn * (1 + d.below (2)); if (std::abs (at) > width) { turn = -turn; at = turn > 0 ? -width + 1 : width - 1; } }
        s.degree = at + (d.maybe (m.octave) ? n : 0); if (glitch && d.maybe (.25f + .4f * a.wild)) s.degree += (d.maybe (.5f) ? 1 : -1) * n;
        if (s.strikes && k && d.maybe ((m.roll + (glitch ? .16f : 0)) * (.35f + a.wild))) { s.strikes = d.maybe (.6f) ? 2 : glitch && d.maybe (.5f) ? 4 : 3; s.climb = d.maybe (.3f + .4f * a.wild); }
        s.accent = d.maybe (k % 4 == 0 ? .55f : .28f); s.slide = d.maybe (m.slide);
    }
    if (m.run > 0 && d.maybe (m.run)) { const int from = 12 - 4 * d.below (2), way = d.maybe (.6f) ? -1 : 1, first = way < 0 ? n : 0; for (int k = from; k < 16; ++k) { auto& s = b[(size_t) k]; s.strikes = 1; s.degree = first + way * (k - from); s.slide = false; } }
    if (m.cell > 0) { Bar c; for (int k = 0; k < 16; ++k) c[(size_t) k] = b[(size_t) (k % m.cell)]; for (int k = 0; k < m.cell; ++k) if (! c[(size_t) k].strikes && ! k) for (int j = 0; j < 16; j += m.cell) c[(size_t) j].strikes = 1; b = c; }
    if (glitch) { const int hole = d.below (4) * 4; for (int k = hole; k < hole + 1 + d.below (3); ++k) b[(size_t) (k + 1) % 16].strikes = 0; }      // silence is part of a glitch line
    return b;
}
/** The end of a sentence: the last beat breaks out of the motif. */
void turnAround (Dice& d, Bar& b, const PhraseAsk& a, const Mood& m) {
    const int n = (int) scaleSteps (a.scale).size(), way = d.maybe (.5f) ? 1 : -1, from = d.maybe (.4f) ? 8 : 12; for (int k = from; k < 16; ++k) { auto& s = b[(size_t) k]; if (d.maybe (.35f + .5f * a.wild)) { s.strikes = std::max (s.strikes, d.maybe (.2f + m.roll) ? 2 : 1); s.degree = way * (k - from) + (d.maybe (.3f) ? n : 0); s.accent = k == 15 || d.maybe (.3f); } }
}
void write (Phrase& p, const Bar& b, int bar, const Place& place, const PhraseAsk& a, Dice& d) {
    for (int k = 0; k < 16; ++k) {
        const auto& s = b[(size_t) k]; if (! s.strikes) continue; const int at = (bar * 16 + k) * kSixteenth, size = kSixteenth / s.strikes;
        for (int r = 0; r < s.strikes; ++r) {
            const int key = keyOf (place, s.degree + (s.climb ? r : 0)), loud = a.role == RoleBass ? (s.accent ? 112 : 98) : s.accent ? 122 : 84 + d.below (18); const bool tied = s.slide && s.strikes == 1 && k < 15 && b[(size_t) k + 1].strikes > 0;
            const int length = tied ? size + 4 : std::max (4, (int) ((float) size * (s.strikes > 1 ? .7f : a.role == RoleBass ? .78f : s.accent ? .9f : .55f)));
            p.notes.push_back ({ (at + r * size), length, (std::uint8_t) key, (std::uint8_t) std::clamp (loud - (s.strikes > 2 ? 10 * (s.strikes - 1 - r) : 0), 30, 127) });
        }
    }
}
}

PhraseAsk cleanAsk (PhraseAsk a) {
    a.role = std::clamp (a.role, 0, kRoles - 1); a.mood = std::clamp (a.mood, 0, kMoods - 1); a.root = ((a.root % 12) + 12) % 12; a.scale = std::clamp (a.scale, 0, kScales - 1); a.bars = a.bars >= 8 ? 8 : a.bars >= 4 ? 4 : a.bars >= 2 ? 2 : 1;
    const auto unit = [] (float x) { return std::isfinite (x) ? std::clamp (x, 0.f, 1.f) : .5f; }; a.density = unit (a.density); a.wild = unit (a.wild); return a;
}
Phrase cleanPhrase (Phrase p) {
    p.bars = cleanAsk ({ 0, 0, 0, 0, p.bars, 0, 0 }).bars; const int end = p.ticks(); auto& n = p.notes; n.erase (std::remove_if (n.begin(), n.end(), [&] (const Note& x) { return x.at < 0 || x.at >= end || x.length < 1 || x.key > 127 || x.velocity < 1 || x.velocity > 127; }), n.end());
    for (auto& x : n) x.length = std::min<int> (x.length, end - x.at); std::sort (n.begin(), n.end(), [] (const Note& a, const Note& b) { return a.at != b.at ? a.at < b.at : a.key < b.key; }); n.erase (std::unique (n.begin(), n.end(), [] (const Note& a, const Note& b) { return a.at == b.at && a.key == b.key; }), n.end()); if (n.size() > kMaxNotes) n.resize (kMaxNotes); return p;
}

Phrase compose (const PhraseAsk& asked, std::uint32_t seed) {
    const auto a = cleanAsk (asked); const auto& m = moods[a.mood]; Dice d (seed); const auto place = placeOf (a); Phrase p; p.bars = a.bars;
    const auto fresh = [&] (bool last) { return a.role == RoleBass ? bassBar (d, a, m, last) : freeBar (d, a, m); };
    const Bar first = fresh (a.bars == 1); Bar answer = first; { const Bar other = fresh (false); for (int k = 8; k < 16; ++k) if (d.maybe (.35f + .5f * a.wild)) answer[(size_t) k] = other[(size_t) k]; }       // the answer keeps the first half of the motif
    const Bar second = fresh (false);
    for (int bar = 0; bar < a.bars; ++bar) {
        Bar b = bar % 4 == 2 ? (a.bars == 8 && bar > 3 && a.wild > .3f ? second : first) : bar % 2 ? answer : first; const bool closing = bar == a.bars - 1 || bar % 4 == 3;
        if (closing && a.role == RoleBass) { const Bar end = bassBar (d, a, m, true); for (int k = 12; k < 16; ++k) b[(size_t) k] = end[(size_t) k]; } else if (closing && a.role != RoleBass) turnAround (d, b, a, m);
        write (p, b, bar, place, a, d);
    }
    if (p.notes.empty()) p.notes.push_back ({ 0, kSixteenth, (std::uint8_t) place.base, 110 }); return cleanPhrase (std::move (p));
}
/** Moves the rhythm into the holes the bass leaves. A bass that fills everything leaves none: the line is then written as usual, and only its notes give way. */
static void around (Dice& d, Bar& b, const std::int8_t* bass, const PhraseAsk& a) {
    int full = 0; for (int k = 0; k < 16; ++k) full += bass[k] >= 0; if (full < 2 || full > 13 || a.role == RoleBass) return; const bool beatsFree = bass[0] < 0 && bass[4] < 0 && bass[8] < 0 && bass[12] < 0;      // the kick is there: the beat is not really a hole
    for (int k = 0; k < 16; ++k) { auto& s = b[(size_t) k]; const bool hole = bass[k] < 0 && ! (beatsFree && k % 4 == 0); if (hole && ! s.strikes && d.maybe (.35f + .5f * a.density)) { s.strikes = 1; s.accent = d.maybe (.6f); } else if (! hole && s.strikes && full < 11 && k % 4 && d.maybe (.5f)) s.strikes = 0; if (hole && s.strikes) s.accent = s.accent || d.maybe (.4f); }
}
/** No semitone, either way, against the bass that sounds with a note; quick unaccented notes may touch it, they are heard as colour. */
static void agree (Phrase& p, const std::vector<std::int8_t>& bass, const Place& place, int keep) {
    const int n = place.degrees; for (auto& x : p.notes) {
        const int at = x.at / kSixteenth, until = std::min ((x.at + x.length - 1) / kSixteenth, (int) bass.size() - 1); const auto rubs = [&] (int key) { for (int k = at; k <= until; ++k) if (bass[(size_t) k] >= 0) { const int gap = ((key - bass[(size_t) k]) % 12 + 12) % 12; if (gap == 1 || gap == 11) return true; } return false; };
        if (! rubs (x.key) || (x.velocity < keep && x.length < kSixteenth)) continue; int best = x.key, far = 99; for (int k = -n; k < 3 * n; ++k) { const int key = keyOf (place, k), off = std::abs (key - x.key); if (off < far && ! rubs (key)) { far = off; best = key; } } x.key = (std::uint8_t) best;
    }
}
Parts compose (const PhraseAsk& asked, std::uint32_t seed, const BassMap& song) {
    const auto a = cleanAsk (asked); const auto& m = moods[a.mood]; const auto place = placeOf (a); const auto bass = song.under (a.bars); Dice d (seed ^ 0x5bd1e995u); Parts out; if (a.role == RoleBass) out.with = compose (a, seed); 
    // with the bass: one bar that comes back, and a bar that answers it
    std::array<Bar, 2> cell; cell[0] = freeBar (d, a, m); cell[1] = cell[0]; { const Bar other = freeBar (d, a, m); for (int k = 8; k < 16; ++k) if (d.maybe (.3f + .5f * a.wild)) cell[1][(size_t) k] = other[(size_t) k]; } if (a.role != RoleBass) {
        auto& p = out.with; p.bars = a.bars; for (int bar = 0; bar < a.bars; ++bar) { Bar b = cell[(size_t) (bar % 2)]; Dice same (seed + 77u + (std::uint32_t) (bar % 2)); around (same, b, bass.data() + bar * 16, a); if (a.bars == 1 || bar % 4 == 3 || bar == a.bars - 1) turnAround (d, b, a, m); write (p, b, bar, place, a, d); }
        if (p.notes.empty()) p.notes.push_back ({ 0, kSixteenth, (std::uint8_t) place.base, 110 }); agree (p, bass, place, 100); p = cleanPhrase (std::move (p)); }
    // in a break: the strong notes of the same motif, long, higher in the second half, with room around them
    { auto& p = out.away; p.bars = std::max (2, a.bars); const auto up = placeOf ({ a.role == RoleBass ? (int) RoleLead : a.role, a.mood, a.root, a.scale, a.bars, a.density, a.wild }); const int every = a.density > .55f ? 2 : 3;
      for (int bar = 0; bar < p.bars; ++bar) { const auto& b = cell[(size_t) (bar % 2)]; std::vector<int> at; for (int k = 0; k < 16; ++k) if (k == 0 || (b[(size_t) k].strikes && k - at.back() >= every && (b[(size_t) k].accent || k % 4 == 2 || d.maybe (.35f)))) at.push_back (k);
        for (size_t i = 0; i < at.size(); ++i) { const int k = at[i], next = i + 1 < at.size() ? at[i + 1] : 16; const bool held = next - k >= 3 || d.maybe (.5f); p.notes.push_back ({ (bar * 16 + k) * kSixteenth, std::max (kSixteenth / 2, (next - k) * kSixteenth * (held ? 15 : 8) / 16), (std::uint8_t) keyOf (up, b[(size_t) k].degree + (bar >= p.bars / 2 && p.bars > 1 ? up.degrees : 0)), (std::uint8_t) (k ? 92 : 112) }); } }
      p = cleanPhrase (std::move (p)); }
    // the bass comes back: the scale climbs, faster and faster, then a short silence so that the kick lands alone
    { auto& p = out.back; p.bars = 1; const auto up = placeOf ({ RoleLead, a.mood, a.root, a.scale, 1, a.density, a.wild }); const bool high = d.maybe (.5f); int degree = high ? 0 : -up.degrees; const auto strike = [&] (int at, int size, int loud) { p.notes.push_back ({ at, std::max (4, size * 7 / 10), (std::uint8_t) keyOf (up, degree), (std::uint8_t) std::clamp (loud, 40, 127) }); };
      for (int k = 0; k < 8; ++k) { strike (k * kSixteenth, kSixteenth, k % 2 ? 76 + k : 90 + k); if (k % 2) ++degree; else if (d.maybe (.3f)) degree += 2; } for (int k = 16; k < 24; ++k) { strike (k * kSixteenth / 2, kSixteenth / 2, 84 + 2 * k); degree += k % 2; } for (int k = 48; k < 60; ++k) { strike (k * kSixteenth / 4, kSixteenth / 4, 60 + k); ++degree; }
      p = cleanPhrase (std::move (p)); }
    return out;
}
std::vector<Note> alongSong (const Parts& parts, const std::vector<std::uint8_t>& plan) {
    std::vector<Note> out; constexpr int bar = 4 * kTicks; for (int b = 0; b < (int) plan.size(); ++b) { const auto& p = plan[(size_t) b] == 1 ? parts.away : plan[(size_t) b] == 2 ? parts.back : parts.with; const int from = b % std::max (1, p.bars) * bar; for (auto n : p.notes) if (n.at >= from && n.at < from + bar) { n.length = std::min (n.length, from + bar - n.at); n.at += b * bar - from; out.push_back (n); } } return out;
}
Phrase vary (const Phrase& from, const PhraseAsk& asked, std::uint32_t seed) {
    auto a = cleanAsk (asked); a.bars = from.bars; const auto place = placeOf (a); Dice d (seed); Phrase p; p.bars = from.bars; const int n = place.degrees; bool changed = false; const float often = .16f + .3f * a.wild;
    for (auto x : from.notes) {
        const float pick = d.one(); const bool open = x.at % (4 * kSixteenth) != 0 || a.role != RoleBass; if (pick > often || ! open) { p.notes.push_back (x); continue; } changed = true;
        if (pick < often * .16f && from.notes.size() > 3) continue;                                              // a hole
        if (pick < often * .34f && x.length >= 12) { const int half = std::min<int> (x.length, kSixteenth) / 2; x.length = (half - 2); auto y = x; y.at = (x.at + half); y.velocity = (std::uint8_t) std::max (30, x.velocity - 14); p.notes.push_back (x); p.notes.push_back (y); continue; }
        int degree = 0, best = 999; for (int k = -n; k < 3 * n; ++k) if (const int off = std::abs (keyOf (place, k) - x.key); off < best) { best = off; degree = k; }
        const auto was = x.key; for (int go = 0; go < 6 && x.key == was; ++go) x.key = (std::uint8_t) keyOf (place, degree + (d.maybe (.2f) ? (d.maybe (.5f) ? n : -n) : 1 + d.below (3)) * (d.maybe (.5f) ? 1 : -1)); p.notes.push_back (x);
    }
    if (! changed && ! p.notes.empty()) { auto& x = p.notes[(size_t) d.below ((int) p.notes.size())]; x.key = (std::uint8_t) keyOf (place, x.key == keyOf (place, 1) ? 2 : 1); }
    return cleanPhrase (std::move (p));
}

std::vector<std::uint8_t> midiFile (const Phrase& phrase, double bpm, const char* name) { auto p = cleanPhrase (phrase); const int ticks = p.ticks(); return midiFile (std::move (p.notes), ticks, bpm, name); }
std::vector<std::uint8_t> midiFile (std::vector<Note> notes, int ticks, double bpm, const char* name) {
    for (size_t i = 0; i < notes.size(); ++i) for (size_t j = i + 1; j < notes.size() && notes[j].at < notes[i].at + notes[i].length; ++j) if (notes[j].key == notes[i].key) notes[i].length = notes[j].at - notes[i].at;      // the same key cannot start before it has ended
    struct Event { int at, order; std::uint8_t a, b, c; }; std::vector<Event> all; for (auto& n : notes) { all.push_back ({ n.at, 1, 0x90, n.key, n.velocity }); all.push_back ({ n.at + n.length, 0, 0x80, n.key, 0 }); }      // an end before a start at the same place
    std::stable_sort (all.begin(), all.end(), [] (const Event& x, const Event& y) { return x.at != y.at ? x.at < y.at : x.order < y.order; });
    std::vector<std::uint8_t> track; const auto put = [] (std::vector<std::uint8_t>& o, std::uint32_t v, int bytes) { for (int k = bytes; k-- > 0;) o.push_back ((std::uint8_t) (v >> (8 * k))); };
    const auto wait = [&] (int ticks) { std::uint8_t b[4]; int k = 0; auto v = (std::uint32_t) std::max (0, ticks); do { b[k++] = (std::uint8_t) (v & 127); v >>= 7; } while (v); while (k-- > 0) track.push_back ((std::uint8_t) (b[k] | (k ? 128 : 0))); };
    const std::string text (name ? name : "VORTEX"); const auto size = (int) std::min<size_t> (text.size(), 100); wait (0); put (track, 0xFF03, 2); track.push_back ((std::uint8_t) size); for (int k = 0; k < size; ++k) track.push_back ((std::uint8_t) text[(size_t) k]);
    wait (0); put (track, 0xFF5103, 3); put (track, (std::uint32_t) std::lround (60e6 / std::clamp (bpm, 20., 999.)), 3); wait (0); put (track, 0xFF5804, 3); put (track, 0x04021808, 4);
    int now = 0; for (auto& e : all) { wait (e.at - now); now = e.at; track.push_back (e.a); track.push_back (e.b); track.push_back (e.c); } wait (ticks - now); put (track, 0xFF2F00, 3);
    std::vector<std::uint8_t> out { 'M', 'T', 'h', 'd' }; put (out, 6, 4); put (out, 0, 2); put (out, 1, 2); put (out, kTicks, 2); for (char c : { 'M', 'T', 'r', 'k' }) out.push_back ((std::uint8_t) c); put (out, (std::uint32_t) track.size(), 4); out.insert (out.end(), track.begin(), track.end()); return out;
}

// ---------------------------------------------------------------- player
Phrase foldKeys (Phrase p, int root, int count) { root = std::clamp (root, 0, 127); count = std::clamp (count, 1, 128 - root); for (auto& n : p.notes) n.key = (std::uint8_t) (root + ((n.key - root) % count + count) % count); return cleanPhrase (std::move (p)); }
void PhrasePlayer::set (const Note* n, int c, int bars) { auto& p = parts[0]; p.count = std::clamp (c, 0, kMaxNotes); std::copy (n, n + p.count, p.list.begin()); p.length = std::max (1, bars) * 4 * kTicks; if (now_) return; if (now >= p.length) now = std::fmod (now, (double) p.length); cursor = 0; while (cursor < p.count && p.list[(size_t) cursor].at < now) ++cursor; }
void PhrasePlayer::setAway (const Note* a, int c, int bars, const Note* b, int d) { const auto fill = [] (Part& p, const Note* n, int many, int length) { p.count = std::clamp (many, 0, kMaxNotes); std::copy (n, n + p.count, p.list.begin()); p.length = length; }; fill (parts[1], a, c, std::max (1, bars) * 4 * kTicks); fill (parts[2], b, d, 4 * kTicks); if (now_) { now = -1e9; cursor = 0; } }
void PhrasePlayer::setPlan (const std::uint8_t* p, int bars) { planned = std::clamp (bars, 0, (int) plan.size()); std::copy (p, p + planned, plan.begin()); }
void PhrasePlayer::quiet (Engine& e) { if (sounding > 0) for (int k = 0; k < 128; ++k) if (until[(size_t) k] > 0) e.noteOff (k); until.fill (0); sounding = 0; }
void PhrasePlayer::render (Engine& e, float* L, float* R, int n, double rate, double bpm, double quarters, bool rolling) {
    if (! (bpm > 0)) bpm = 190; const auto turn = [&] (int to) { if (to != now_) { quiet (e); now_ = to; now = -1e9; cursor = 0; } };
    if (! rolling || planned == 0) { if (const int to = rolling ? 0 : shown; now_ != to) { turn (to); now = 0; } piece (e, L, R, n, rate, bpm, quarters, rolling); return; }
    const double perFrame = bpm / 240 / rate; for (int pos = 0; pos < n;) {                          // bar by bar: each has its part
        const double at = quarters / 4 + pos * perFrame, bar = std::floor (at + perFrame * .5); const int frames = std::clamp ((int) std::ceil ((bar + 1 - at) / perFrame - .5), 1, n - pos); int want = bar >= 0 && bar < planned ? plan[(size_t) bar] : 0; if (want > 2) want = 0;
        turn (want); piece (e, L + pos, R + pos, frames, rate, bpm, quarters + pos * bpm / 60 / rate, true); pos += frames;
    }
}
void PhrasePlayer::piece (Engine& e, float* L, float* R, int n, double rate, double bpm, double quarters, bool rolling) {
    const auto& list = parts[(size_t) now_].list; const int count = parts[(size_t) now_].count, length = parts[(size_t) now_].length;
    const double step = bpm / 60 * kTicks / rate;       // ticks per sample
    if (! wanted || count == 0) { if (running) { running = false; quiet (e); } e.transport (bpm, quarters, rolling); e.render (L, R, n); return; }
    const auto find = [&] (double at) { now = at; cursor = 0; while (cursor < count && list[(size_t) cursor].at < at - .5) ++cursor; };
    if (! running) { running = true; find (0); }
    if (rolling) { double at = std::fmod (quarters * kTicks, (double) length); if (at < 0) at += length; const double off = std::abs (at - now); if (off < 1) now = at; else if (std::abs (off - length) > 1) { quiet (e); find (at); } }        // the song jumped; around the end of the loop, its own time is right
    for (int pos = 0; pos < n;) {
        for (; cursor < count && list[(size_t) cursor].at <= now + 1e-6; ++cursor) { const auto& x = list[(size_t) cursor]; auto& u = until[x.key]; if (u > 0) { e.noteOff (x.key); --sounding; } e.noteOn (x.key, (float) x.velocity / 127.f); u = x.length; ++sounding; }
        double run = (cursor < count ? list[(size_t) cursor].at : length) - now; for (int k = 0; k < 128 && sounding > 0; ++k) if (until[(size_t) k] > 0) run = std::min (run, until[(size_t) k]);
        const int frames = std::clamp ((int) std::ceil (run / step), 1, n - pos); e.transport (bpm, rolling ? quarters + pos * bpm / 60 / rate : now / kTicks, true); e.render (L + pos, R + pos, frames); pos += frames; const double went = frames * step; now += went;
        if (sounding > 0) for (int k = 0; k < 128; ++k) if (auto& u = until[(size_t) k]; u > 0 && (u -= went) <= 1e-9) { u = 0; --sounding; e.noteOff (k); }
        if (now >= length - 1e-6) { now = std::max (0., now - length); cursor = 0; }
    }
}
}

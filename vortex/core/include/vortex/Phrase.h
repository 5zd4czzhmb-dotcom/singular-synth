#pragma once
// Writes short phrases for hi-tech: rhythm first, then pitch, always inside a scale. Same seed and same request: same phrase.
// The composer allocates and is never called from the audio thread; the player is made for it.
#include <array>
#include <cstdint>
#include <vector>

namespace vortex {
class Engine;
constexpr int kTicks = 96, kSixteenth = kTicks / 4, kMaxNotes = 1024;      // ticks in a quarter note; also the resolution of the MIDI file

struct Note { std::int16_t at = 0, length = 0; std::uint8_t key = 60, velocity = 100; bool operator== (const Note&) const = default; };      // at and length in ticks
enum PhraseRole { RoleLead, RoleGlitch, RoleBass, kRoles };
constexpr int kMoods = 6, kScales = 7;
const char* roleName (int); const char* moodName (int); const char* scaleName (int);
const std::vector<int>& scaleSteps (int);                                  // semitones above the root

struct PhraseAsk { int role = RoleLead, mood = 0, root = 5, scale = 0, bars = 2; float density = .6f, wild = .4f; };      // root: 0 is C
struct Phrase { int bars = 2; std::vector<Note> notes; int ticks() const { return bars * 4 * kTicks; } };
PhraseAsk cleanAsk (PhraseAsk);
Phrase compose (const PhraseAsk&, std::uint32_t seed);
/** The same phrase with some of its notes changed: moved in the scale, doubled, dropped or added. */
Phrase vary (const Phrase&, const PhraseAsk&, std::uint32_t seed);
/** Sorted, inside the phrase, no more than kMaxNotes. */
Phrase cleanPhrase (Phrase);
/** Brings every key into `count` keys from `root`: for a sound whose keys are slices. */
Phrase foldKeys (Phrase, int root, int count);
/** A standard MIDI file (type 0) with the tempo, ready for a piano roll. */
std::vector<std::uint8_t> midiFile (const Phrase&, double bpm, const char* name);

/** Plays a phrase in a loop through an engine, on exact samples. */
class PhrasePlayer {
public:
    void set (const Note* notes, int count, int bars);                     // no allocation; a note that sounds ends
    void play (bool on) { wanted = on; }
    bool playing() const { return running; }
    double place() const { return running ? now : -1; }                    // in ticks
    /** Adds the phrase to what the engine plays. With the song rolling it follows the song; otherwise it has its own time, which it gives to the engine. */
    void render (Engine&, float* left, float* right, int frames, double rate, double bpm, double quarters, bool rolling);
private:
    void quiet (Engine&);
    std::array<Note, kMaxNotes> list {}; int count = 0, length = 0, cursor = 0; bool wanted = false, running = false; double now = 0; std::array<double, 128> until {}; int sounding = 0;
};
}

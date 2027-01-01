#pragma once
// Writes short phrases for hi-tech: rhythm first, then pitch, always inside a scale. Same seed and same request: same phrase.
// The composer allocates and is never called from the audio thread; the player is made for it.
#include <array>
#include <cstdint>
#include <vector>

namespace vortex {
class Engine; struct BassMap;
constexpr int kTicks = 96, kSixteenth = kTicks / 4, kMaxNotes = 1024;      // ticks in a quarter note; also the resolution of the MIDI file

struct Note { std::int32_t at = 0, length = 0; std::uint8_t key = 60, velocity = 100; bool operator== (const Note&) const = default; };      // at and length in ticks
enum PhraseRole { RoleLead, RoleGlitch, RoleBass, kRoles };
constexpr int kMoods = 6, kScales = 7;
const char* roleName (int); const char* moodName (int); const char* scaleName (int);
const std::vector<int>& scaleSteps (int);                                  // semitones above the root

struct PhraseAsk { int role = RoleLead, mood = 0, root = 5, scale = 0, bars = 2; float density = .6f, wild = .4f; };      // root: 0 is C
struct Phrase { int bars = 2; std::vector<Note> notes; int ticks() const { return bars * 4 * kTicks; } };
PhraseAsk cleanAsk (PhraseAsk);
Phrase compose (const PhraseAsk&, std::uint32_t seed);
/** Three phrases made of one motif, for a song whose bass is known: with the bass (in the holes it leaves, never a semitone against it), in a break, and the bar that brings the bass back. */
struct Parts { Phrase with, away, back; };
Parts compose (const PhraseAsk&, std::uint32_t seed, const BassMap&);
/** The parts laid along the song, bar after bar: times in ticks from its start. */
std::vector<Note> alongSong (const Parts&, const std::vector<std::uint8_t>& plan);
/** The same phrase with some of its notes changed: moved in the scale, doubled, dropped or added. */
Phrase vary (const Phrase&, const PhraseAsk&, std::uint32_t seed);
/** Sorted, inside the phrase, no more than kMaxNotes. */
Phrase cleanPhrase (Phrase);
/** Brings every key into `count` keys from `root`: for a sound whose keys are slices. */
Phrase foldKeys (Phrase, int root, int count);
/** A standard MIDI file (type 0) with the tempo, ready for a piano roll. */
std::vector<std::uint8_t> midiFile (const Phrase&, double bpm, const char* name);
std::vector<std::uint8_t> midiFile (std::vector<Note>, int ticks, double bpm, const char* name);

/** Plays a phrase in a loop through an engine, on exact samples. */
class PhrasePlayer {
public:
    void set (const Note* notes, int count, int bars);                     // no allocation; a note that sounds ends
    /** What to play in the breaks, and in the last bar of each: used only while the song rolls and has a plan (see BassMap::plan). No allocation. */
    void setAway (const Note* away, int count, int bars, const Note* back, int backCount); void setPlan (const std::uint8_t* plan, int bars);
    void show (int part) { shown = part < 0 || part > 2 ? 0 : part; }          // which one is heard while the song is stopped
    int part() const { return now_; }
    void play (bool on) { wanted = on; }
    bool playing() const { return running; }
    double place() const { return running ? now : -1; }                    // in ticks
    /** Adds the phrase to what the engine plays. With the song rolling it follows the song; otherwise it has its own time, which it gives to the engine. */
    void render (Engine&, float* left, float* right, int frames, double rate, double bpm, double quarters, bool rolling);
private:
    void quiet (Engine&); void piece (Engine&, float*, float*, int, double, double, double, bool);
    struct Part { std::array<Note, kMaxNotes> list {}; int count = 0, length = 4 * kTicks; }; std::array<Part, 3> parts; std::array<std::uint8_t, 1024> plan {}; int planned = 0, now_ = 0, shown = 0;
    int cursor = 0; bool wanted = false, running = false; double now = 0; std::array<double, 128> until {}; int sounding = 0;
};
}

#pragma once
#include <array>
#include <memory>
#include <vector>

namespace kbb {

/** One hit of the loop. Times in ticks, 960 to a quarter note: sixteenths (240) and triplets (320) are both exact. */
struct Note {
    enum Lane { kick, bass, drum } lane = kick;
    int at = 0, length = 240; float velocity = 1; int pitch = 0;        // semitones; the kick ignores it
    float chance = 1;                                                    // how often it plays, 0 to 1
    int repeat = 1, look = 0;                                            // equal hits it is cut into; its own sound, counted from 1 in Pattern::looks, 0: the sound of the knobs
    int kind = 0, fill = 0;                                              // drums: which one, see DrumKind; the fill it belongs to, counted from 1 in Pattern::fills, 0: the loop itself
};
/** A fill lies on the loop without changing it: its notes play in its place or on top, and taking it away brings the loop back. `about` is for the interface: how it was made. */
struct Fill { int at = 0, length = 960; bool replace = true; std::array<double, 5> about {}; };
/** What makes the sound of one note its own: parameters (of its lane only) that take another value from this note to the next one. */
struct Look { static constexpr int kMost = 96; std::vector<std::pair<int, float>> values; };
/** A parameter that moves along the loop. One value (0 to 1, as the host sees it) each 32nd, straight lines in between; below 0: the knob decides there. */
struct Motion { static constexpr int kCell = 120; int param = 0; std::vector<float> values; };

/** A loop of kicks and basses. Never changes once made: an edit makes a new one. */
struct Pattern {
    static constexpr int kBeat = 960, kBar = 4 * kBeat, kMostBars = 16, kMostNotes = 2048;
    int bars = 1; std::vector<Note> notes;                               // in order of time
    std::vector<Look> looks; std::vector<Motion> motions; std::vector<Fill> fills;
    int ticks() const { return bars * kBar; }

    struct Hit { double at, length; float velocity; int note; bool covered; double cut; }; std::vector<Hit> hits;      // what is played: the notes, cut into their repeats, in order of time. covered: silent while a fill plays in its place; cut: its length when a fill starts under it
    void settle();                                                       // sorts the notes and fills `hits`; read() has done it
    /** The value of a motion, from 0 to 1, or below 0 where there is none. */
    static float valueAt (const Motion&, double tick);

    /** From and to a plain list of numbers. Null when the list makes no sense; what is out of range is dropped.
        -3, bars, count of notes, 9 per note (lane, at, length, velocity, pitch, chance, repeat, look, fill), lanes from 2 on being the drums, count of looks, for each its size and pairs (parameter, value), count of motions, for each its parameter, its size and pairs (cell, value), count of fills, 8 for each (at, length, replaces, five about it).
        Version 0.4 wrote -2, without fill and fills.
        Version 0.3 wrote: bars, 6 per note. */
    static std::shared_ptr<const Pattern> read (const double* data, int count);
    std::vector<double> write() const;
    static const Pattern& basic (int groove);                            // the choices of `g_groove`; the first is empty
};
using PatternPtr = std::shared_ptr<const Pattern>;

/** Something to play, `offset` samples after the start of the block. */
struct GrooveEvent { enum Kind { kick, bass, bassOff, drum } kind; int offset; float velocity; int pitch; float length = 0; int look = 0, drumKind = 0; };      // length in quarter notes

/** How strictly the loop is played. */
struct Feel { float gate = 1, swing = 0, human = 0; double rate = 48000; float fill = 1; };                    // fill: 0 without the fills, 1 with all of their notes

/** Follows a position given in quarter notes and gives each note its exact sample. The loop always starts at multiples of its length, wherever the playback starts. */
class Sequencer {
public:
    static constexpr int kMax = 128;                                    // events per call
    static constexpr double kLatest = .25;                              // swing and Humanize only ever delay a note, by less than this, in quarter notes
    void reset() { running = false; sounding = false; next = 0; }
    /** `quarters`: position of the first sample; `perSample`: quarter notes per sample. Returns the number of events written, in order. */
    int run (const Pattern&, const Feel&, double quarters, double perSample, int samples, std::array<GrooveEvent, kMax>& out);
    bool bassSounding() const { return sounding; }
    static double delay (const Note&, int index, long long cycle, const Feel&, double perSecond);     // in quarter notes
    static bool plays (const Note&, int index, long long cycle);
private:
    double next = 0, offAt = 0; bool running = false, sounding = false;
};

} // namespace kbb

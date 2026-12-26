#pragma once
#include <array>
#include <memory>
#include <vector>

namespace kbb {

/** One hit of the loop. Times in ticks, 960 to a quarter note: sixteenths (240) and triplets (320) are both exact. */
struct Note {
    enum Lane { kick, bass } lane = kick;
    int at = 0, length = 240; float velocity = 1; int pitch = 0;        // semitones, bass only
    float chance = 1;                                                    // how often it plays, 0 to 1
};

/** A loop of kicks and basses. Never changes once made: an edit makes a new one. */
struct Pattern {
    static constexpr int kBeat = 960, kBar = 4 * kBeat, kMostBars = 16, kMostNotes = 2048;
    int bars = 1; std::vector<Note> notes;                               // in order of time
    int ticks() const { return bars * kBar; }

    /** From and to a plain list of numbers: bars, then six per note (lane, at, length, velocity, pitch, chance). Null when the list makes no sense; notes out of range are dropped. */
    static std::shared_ptr<const Pattern> read (const double* data, int count);
    std::vector<double> write() const;
    static const Pattern& basic (int groove);                            // the choices of `g_groove`; the first is empty
};
using PatternPtr = std::shared_ptr<const Pattern>;

/** Something to play, `offset` samples after the start of the block. */
struct GrooveEvent { enum Kind { kick, bass, bassOff } kind; int offset; float velocity; int pitch; };

/** How strictly the loop is played. */
struct Feel { float gate = 1, swing = 0, human = 0; double rate = 48000; };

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

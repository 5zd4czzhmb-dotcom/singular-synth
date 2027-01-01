#pragma once
// What the bass of the song does, sixteenth by sixteenth: its notes, its key, and the bars where it is silent (the breaks).
// It comes from audio (a bass, or the whole song) or from notes another plugin shares. Everything here allocates: never on the audio thread.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace vortex {
struct BassMap {
    static constexpr int kMostBars = 1024, kLow = 24, kKeys = 52; static constexpr std::int8_t None = -1, Unknown = -2;
    double bpm = 190; int root = 5, scale = -1; std::vector<std::int8_t> steps;        // root: 0 is C; scale: see scaleSteps, -1 when the bass plays too few notes to tell; steps: 16 a bar, a key, None or Unknown (not heard yet)
    int bars() const { return (int) steps.size() / 16; }
    bool known() const;                                                                // is there a bass at all
    /** A bar without bass. What was not heard yet is not a break. */
    bool rest (int bar) const;
    int breaks() const;                                                                // how many times the bass leaves for a bar or more, and something was there before or comes after
    int barsAway() const;
    /** What each bar of the song is for a phrase: 0 with the bass, 1 in a break, 2 the last bar of a break, where the bass is about to come back. */
    std::vector<std::uint8_t> plan() const;
    /** The bass a phrase of `length` bars is heard with: the key most often played at each place. */
    std::vector<std::int8_t> under (int length) const;
    std::array<float, 16> busy() const;                                                // how often each sixteenth of a bar has bass, breaks left out
    void tune();                                                                       // finds root and scale from the steps
    /** One line of plain text: version, tempo x 100, root, scale, then a character a sixteenth ('.' none, '?' unknown, letters from C1). */
    std::string write() const; static BassMap read (const std::string&);               // what makes no sense gives an unknown bass
};
/** Listens to a bass, a kick and bass, or a whole song that starts on a bar. bpm: the tempo of the project, or 0 to look for it. 8 to 48 kHz; the low end is all it needs. */
BassMap hearBass (const float* mono, int frames, double rate, double bpm);
}

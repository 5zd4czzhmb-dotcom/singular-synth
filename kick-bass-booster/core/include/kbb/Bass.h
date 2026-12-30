#pragma once
#include "Sample.h"

namespace kbb {

/** How the wave of a note is made. The order is the one of the `b_type` parameter. */
enum class BassType { psy, analog, fm, wavetable, distorted, organic, sub, sample };

/** The controls of a note that arrive smoothed. */
struct BassMotion { float cutoff = 320, resonance = 0, bend = 0, lfo = 0, drive = 0, osc = 1, sub = 0, sweep = 0; };     // bend in semitones, lfo from -1 to 1, sweep: what the filter LFO adds, in octaves

/** One bass note: one of the eight generators, sub, four-pole filter, envelopes. The phases restart at every note, so all notes sound the same unless Organic is up. */
class BassVoice {
public:
    BassVoice(); ~BassVoice();
    static void warmUp();                                               // builds the wavetables, once; not on the audio thread
    void start (float note, float from, float velocity, unsigned count, const float* params, const Sample*, float rate, float hold);     // hold: how long the note will be, in seconds, for Reverse; 0 when nobody knows; from: the note it glides from; count: which note of the performance this is
    void release();
    void stop();                                                        // short fade, for a note that replaces this one
    void reset();                                                       // silence at once
    bool active() const;
    float age() const;                                                  // seconds since the start
    const Sample* source() const;
    float pitch() const;                                                // the note it is on right now
    float next (const float* params, const BassMotion&);
private:
    struct State; std::unique_ptr<State> state;
};

/** Cutoff in Hz, t seconds after the start of a note. */
float bassCutoffAt (const float* params, float t);
/** The LFO of the filter: how often it turns in a quarter note, and its value from -1 to 1 at a point of its turn. */
double filterTurns (int sync);
float filterLfo (int shape, double turn);
/** What the filter of these settings really does to a quiet sound: gain in dB at `count` frequencies from 20 Hz to 20 kHz, in equal musical steps, with the cutoff at `hz`. Measured on the filter itself. Not for the audio thread. */
std::vector<float> filterResponse (const float* params, float hz, int count);

} // namespace kbb

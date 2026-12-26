#pragma once
#include <memory>

namespace kbb {

/** One bass note: oscillator with FM, sub, four-pole filter, envelopes. The phases restart at every note, so all notes sound the same. */
class BassVoice {
public:
    BassVoice(); ~BassVoice();
    void start (float note, float velocity, const float* params, float rate);
    void release();
    void stop();                                                        // short fade, for a note that replaces this one
    void reset();                                                       // silence at once
    bool active() const;
    float next (const float* params, float cutoff, float resonance, float bend);    // these controls arrive smoothed; bend in semitones
private:
    struct State; std::unique_ptr<State> state;
};

/** Cutoff in Hz, t seconds after the start of a note. */
float bassCutoffAt (const float* params, float t);

} // namespace kbb

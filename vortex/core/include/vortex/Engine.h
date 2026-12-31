#pragma once
// The VORTEX audio engine. No dependency, no allocation, lock or file access after prepare().
// Everything here is called from the audio thread, except the display getters (values may be a block old).
#include "Params.h"
#include "Pattern.h"
#include "Sample.h"
#include <atomic>
#include <memory>

namespace vortex {
/** What Morph goes to: a sound without its macros, which stay those of the first one. */
struct MorphSound { std::array<float, P_COUNT> values {}; std::array<Step, kSteps> steps {}; std::array<Link, kLinks> links {}; };

class Engine {
public:
    static constexpr int kMaxVoices = 16, kScope = 2048, kSound = 7 + kOps, kShown = kSound + 2 * kLfos + 1 + kLinks, kMeters = kShown + 5 + kShredSlices;   // left, right, voices, limiter, the envelope of each operator, where the last note reads the sample (0 to 1, or -1), the step being played plus how far into it (-1: off), what it does; then the place in the turn of each LFO, its value, the modulation envelope and what each line of the matrix adds; then Shred: its place in the passage (-1: off), the number of the passage, the tone, the FM, how many pieces, and each piece packed in one number
    Engine(); ~Engine();
    void prepare (double sampleRate);
    int latencySamples() const;                                // the spectral engine adds its window; it changes with P_SPC and P_SPCSIZE
    static int latencyFor (double sampleRate, bool spectral, int size);
    /** Whether the spectral engine must run, and with which window, for a sound and where it may morph to. */
    static std::pair<bool, int> spectralFor (const float* values, const float* morph);
    void setParam (int index, float real);
    void loadState (const float* real);
    float param (int index) const;
    float effective (int index) const;                         // with what the macros add
    void setStep (int index, const Step&);
    void setRoute (int index, const Route&);                   // [macro * 8 + place]
    void setLink (int index, const Link&);                     // a line of the matrix
    /** The second sound, for the Morph knob. Null: none. Everything is copied. */
    void setMorph (const MorphSound*);
    /** What the Morph knob makes of the two sounds where it stands, as one sound. */
    MorphSound blended() const;
    /** Tempo and place in the song, in quarter notes, at the start of the next render(). */
    void transport (double bpm, double quarters, bool playing);
    void noteOn (int note, float velocity);
    void noteOff (int note);
    void sustain (bool down);
    void pitchBend (float minusOneToOne);
    void modWheel (float zeroToOne);
    void pressure (float zeroToOne);
    void allNotesOff();
    void panic();
    /** Hands over a sample. The old one comes back from takeRetired() once no voice reads it; only then may another be set. */
    void setSample (const SampleRef*);
    const SampleRef* takeRetired();                            // null: nothing to give back
    bool readyForSample() const;
    void setSlices (const int* starts, int count);             // for the next notes
    void render (float* left, float* right, int frames);
    int activeVoices() const;
    // display
    void meters (float* out) const;
    const std::atomic<float>* scope() const;
    int scopePos() const;
private:
    struct Impl; std::unique_ptr<Impl> d;
};
}

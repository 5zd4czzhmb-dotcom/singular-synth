#pragma once
// The VORTEX audio engine. No dependency, no allocation, lock or file access after prepare().
// Everything here is called from the audio thread, except the display getters (values may be a block old).
#include "Params.h"
#include "Sample.h"
#include <atomic>
#include <memory>

namespace vortex {
class Engine {
public:
    static constexpr int kMaxVoices = 16, kScope = 2048, kMeters = 5 + kOps;   // left, right, voices, limiter, the envelope of each operator, then where the last note reads the sample (0 to 1, or -1)
    Engine(); ~Engine();
    void prepare (double sampleRate);
    int latencySamples() const;
    void setParam (int index, float real);
    void loadState (const float* real);
    float param (int index) const;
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

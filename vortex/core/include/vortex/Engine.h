#pragma once
// The VORTEX audio engine. No dependency, no allocation, lock or file access after prepare().
// Everything here is called from the audio thread, except the display getters (values may be a block old).
#include "Params.h"
#include <atomic>
#include <memory>

namespace vortex {
class Engine {
public:
    static constexpr int kMaxVoices = 16, kScope = 2048, kMeters = 4 + kOps;   // left, right, voices, limiter, then the envelope of each operator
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

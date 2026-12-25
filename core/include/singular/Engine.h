// SINGULAR audio engine. No dependencies, no locks, no allocation after prepare().
// All methods below "audio thread" must be called from the thread that calls render().
#pragma once
#include "Params.h"
#include <cstdint>
#include <memory>

namespace singular {

struct Wavetable;

class Engine {
public:
    Engine();
    ~Engine();

    void prepare (double sampleRate);                       // allocates; call before rendering
    int latencySamples() const;

    // ---- audio thread
    void render (float* left, float* right, int numSamples);  // replaces the buffers
    void setParam (int index, float realValue);
    void loadState (const float* realValues);               // P_COUNT values: click-free preset change
    float getParam (int index) const;
    void noteOn (int note, float velocity);
    void noteOff (int note);
    void allNotesOff();
    void panic();
    void preview (int note, float seconds, bool forceSequencer);  // library audition; stops by itself
    void pitchBend (float minusOneToOne);
    void modWheel (float zeroToOne);
    void pressure (float zeroToOne);
    // beats < 0: free-running internal clock (web), otherwise the host's position at the next sample
    void setTransport (double bpm, bool playing, double beats);
    // Installs a user wavetable (slot 0 to 5: A to F) and hands back the previous one, to be freed off the audio thread.
    const Wavetable* swapUserTable (int slot, const Wavetable* table);
    // Factory tables are built when first needed. By default the engine does it on the spot, which suits offline rendering; a real-time host
    // switches that off and has another thread build what missingTable() names (-1: nothing). Until then the oscillator plays a sine.
    void buildTablesHere (bool);
    int missingTable() const;

    // ---- metering (written by the audio thread, plain reads are fine for display)
    float peakL() const, peakR() const;
    float correlation() const;                              // -1 .. 1, about 300 ms; 1 = mono
    float lowCorrelation() const;                           // the same below 120 Hz
    float gainReduction() const;                            // of the limiter, in dB (0 or more)
    int activeVoices() const;
    int currentStep() const;                                // -1 when the sequencer is idle
    double beatPosition() const;
    const float* liveNorms() const;                         // P_COUNT modulated, normalised values for the display
    const float* liveSources() const;                       // SrcCount
    static constexpr int kMeters = 24;
    void meters (float* out) const;                         // everything above plus the state of the last three stages, in the order of web/src/engine/host.ts
    const float* noteStarts() const;                        // 17 values: notes begun so far (modulo 4096), then note and velocity of the last eight, the k-th at k modulo 8
    const float* noteLights() const;                        // 128 values, 0 .. 1: velocity and amplitude envelope of the notes sounding on each key
    const float* scope() const; int scopePos() const;       // mono ring of kScopeSize samples
    static constexpr int kScopeSize = 4096;

private:
    struct Impl; std::unique_ptr<Impl> d;
};

void needTables (const float* realValues);                  // builds the factory tables a state uses; not on the audio thread

// ---- display helpers, not for the audio thread
void oscillatorPreview (const float* realValues, int osc, const Wavetable* const userTables[], float* out, int n);
// The next events of a trigger slot from a position in beats: { start, length, amount, fires } per event; returns how many were written
int triggerPreview (const float* realValues, int slot, double from, double to, float* out, int maxEvents);
void tablePreview (int table, float position, const Wavetable* const userTables[], float* out, int n);
// magnitude in dB at n log-spaced frequencies between 20 Hz and 20 kHz, measured on the real filter code
void filterResponse (int type, float cutoff, float reso, float mix, float morph, float* outDb, int n);

} // namespace singular

// A complete voice: 3 oscillators + sub + noise -> 2 filters -> amplifier, with its own modulation sources.
#pragma once
#include "Filter.h"
#include "Modulation.h"
#include "Oscillator.h"

namespace singular {

struct ModRoute { int src, dst; float amt; int macro; };        // macro >= 0: scaled by that macro

// Everything a voice needs to know about the current tick.
struct TickContext {
    const float* norm;            // smoothed normalised values of all parameters, global modulation applied
    const float* real;            // the same in real units
    const ModRoute* routes; int numRoutes;
    const float* globals;         // SrcCount values; only wheel, pressure, bend and macros are meaningful
    const LfoState* lfos;         // free-running LFOs
    const float* lfoValues;
    Tables tables;
    float fs, fsOs, dt, bpm, bend, tune;
    double beats; bool playing;
    int os;
};

class Voice {
public:
    void allocate (float* combMemory, int combSize);
    void start (int note, float velocity, bool accent, float fromPitch, const TickContext& c, uint32_t seed);
    void legato (int note, float velocity, bool accent);
    void release();
    void kill (float fs);                    // fast fade, used for stealing
    void hardStop();
    bool active() const { return running; }
    bool held() const { return gateOn; }
    bool dying() const { return killing; }
    float loudness() const { return env[0].value(); }
    float pitch() const { return curPitch; }
    int note() const { return noteNum; }
    /** how strongly the key of this voice shines: the velocity, following the amplitude envelope; a key still held never goes dark */
    float light() const { return (.25f + .75f * vel) * std::max (env[0].value(), gateOn && ! killing ? .35f : 0.f); }
    void process (const TickContext& c, float* L, float* R, int n);   // n = kTick * os, adds to L / R
    const float* sources() const { return src; }
    const float* values() const { return real; }
    const float* norms() const { return nrm; }
    uint32_t order = 0;

private:
    void modulate (const TickContext& c);
    Oscillator oscs[kNumOsc]; NoiseGen noiseGen; VoiceFilter filters[kNumFilters];
    Envelope env[kNumEnvs]; LfoState lfoState[kNumLfos]; RandomWalk walk; Rng rng;
    float src[SrcCount] {}, real[P_VOICE_END] {}, nrm[P_VOICE_END] {}, acc[P_VOICE_END] {};
    int noteNum = 60; float vel = 1, curPitch = 60, noteRandom = 0, subPh = 0, subSig = 0, subSmooth = 0;
    float shT = 1, shV = 0, shS = 0, stepS = 0, killGain = 1, killStep = 0; double age = 0;
    bool running = false, gateOn = false, killing = false, firstTick = true;
    Ramp amp, subGain; 
};

} // namespace singular

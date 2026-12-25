// Atmospheric Engine: grows an environment out of whatever is played. Drones follow the note, grains are cut from the sound itself,
// tuned resonators answer from a distance, small creatures and wind live on top, and all of it moves through filters into a space of its own.
#pragma once
#include "Mutation.h"

namespace singular {

class AtmosphereEngine {
public:
    void allocate (float fs);
    void reset();
    /** p: real values from P_ATMOS on. gate: 0..1, the smoothed on switch. */
    void process (const float* p, float gate, const MutationClock& c, float* L, float* R, int n);
    float activity = 0, drift[2] { .5f, .5f }; int grainsAlive = 0;      // for the display
private:
    static constexpr int kTones = 6, kGrains = 28, kBells = 6, kCreatures = 8, kLines = 8, kWalks = 16;
    struct Walk { float from = 0, to = 0, t = 0, v = 0, speed = 1; };
    struct Tone { float ph = 0, mod = 0; Ramp l, r, inc, index; };
    struct Grain { bool on = false; double pos = 0, step = 1; float w = 0, dw = 0, l = 0, r = 0; };
    struct Creature { bool on = false; int kind = 0; float t = 0, len = 1, hz = 1000, ph = 0, l = 0, r = 0, z = 0; };
    void spawnGrain (const struct AtmosphereMood&, const float* p);
    void spawnCreature (const struct AtmosphereMood&, const float* p);
    float fs = 48000; Rng rng { 4242 }; bool fresh = true;
    StereoHistory hist; Walk walks[kWalks]; Tone tones[kTones]; Grain grains[kGrains]; Creature creatures[kCreatures];
    Svf bell[kBells][2], wind[2], body[2][2]; Svf::Coef bellCo[kBells];
    DelayLine lines[kLines], diffuse[4], ahead[2]; OnePole damp[kLines], thin[kLines], low[2][2], sideLow[2], dc[2]; float linePh[kLines] {};
    Ramp env, wet, dry, level, rev, wide, len[kLines], cut[2]; float follow = 0, hz = 110, grainClock = 0, creatureClock = 0, wetPow = 0, dryPow = 0, gain = 1;
};

} // namespace singular

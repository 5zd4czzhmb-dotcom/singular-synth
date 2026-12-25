// The three stages after the effect chain: Psychedelic Engine, Time & Volume patterns, Random Triggers.
// All of them read one clock in beats (the host position while it plays), so a project always renders the same way.
#pragma once
#include "Dsp.h"
#include "singular/Params.h"

namespace singular {

struct MutationClock {
    double beats = 0, secs = 0;      // at the start of the tick
    float fs = 48000, bpm = 145, noteHz = 110;
    double beatsPerSample() const { return bpm / 60.0 / fs; }
};

/** Repeatable random numbers in [0,1): the same event always gets the same dice. */
uint32_t hash32 (uint32_t a, uint32_t b, uint32_t c);
inline float hashUni (uint32_t h, int k) { return (float) (hash32 (h, (uint32_t) k, 0x51D7u) >> 8) * 5.960464478e-8f; }

struct StereoHistory {               // ring buffer addressed by absolute sample position
    std::vector<float> d[2]; int mask = 0; int64_t w = 0;
    void alloc (int n) { int s = 1024; while (s < n + 8) s <<= 1; for (auto& c : d) c.assign ((size_t) s, 0.f); mask = s - 1; w = 0; }
    void clear() { for (auto& c : d) std::fill (c.begin(), c.end(), 0.f); w = 0; }
    void push (float l, float r) { d[0][(size_t) (w & mask)] = l; d[1][(size_t) (w & mask)] = r; ++w; }
    /** Reads at an absolute position, kept between the oldest sample and the newest one (w - 1). */
    void read (double pos, float& l, float& r) const {
        pos = std::clamp (pos, (double) (w - mask + 4), (double) (w - 1));
        const int64_t i = (int64_t) std::floor (pos); const float f = (float) (pos - (double) i);
        float out[2];
        for (int c = 0; c < 2; ++c) {
            const float* b = d[c].data(); auto at = [&] (int64_t k) { return b[(size_t) (std::min (k, w - 1) & mask)]; };
            const float a = at (i - 1), x = at (i), y = at (i + 1), z = at (i + 2);
            const float c1 = .5f * (y - a), c2 = a - 2.5f * x + 2.f * y - .5f * z, c3 = .5f * (z - a) + 1.5f * (x - y);
            out[c] = f == 0 ? x : ((c3 * f + c2) * f + c1) * f + x;
        }
        l = out[0]; r = out[1];
    }
};

class PsyEngine {
public:
    void allocate (float fs);
    void reset();
    /** p: real values from P_PSY on. gate: 0..1, the smoothed on switch. */
    void process (const float* p, float gate, const MutationClock& c, float* L, float* R, int n);
    float activity = 0, cutoff[2] { .5f, .5f };          // for the display
private:
    float fs = 48000; DelayLine fmLine[2], comb[2], echo[2]; OnePole low[2][2], combLp[2], echoHp[2]; Svf svf[2][2]; Svf::Coef co[2];
    Ramp rIndex, rDrive, rFold, rRing, rMix, rPan, rTrem, rComb, rEcho, rCrush, rBand; float smoothCut[2] { 0, 0 }, phase = 0, ringPhase = 0, holdPh = 0, held[2] {}, envIn = 0, dryPow = 0, wetPow = 0, gain = 1, stepV = 0; bool fresh = true;
};

class WarpEngine {
public:
    void allocate (float fs);
    void reset();
    void trigger (double beats) { origin = beats; }       // a new note restarts a pattern that does not loop
    void process (const float* p, float gate, const MutationClock& c, float* L, float* R, int n);
    float cell = -1, delay = 0, level = 1;                // for the display
private:
    struct Head { double delay = 0, slope = 0; };         // in samples, and samples per sample
    void readAt (const Head& h, bool stretch, float& l, float& r);
    StereoHistory hist; float fs = 48000, gainZ = 1; double origin = 0; int lastCell = -1; Head head, old; float fadeLeft = 0, fadeLen = 1; float grain = 0; double grainDelay[2] {}; bool grainsFresh = true;
};

struct TriggerEvent { double start = 0; float length = 0, amount = 0; uint32_t dice = 0; bool fires = false; };
/** Event number k of a slot. p: the slot's values. The interface calls this too, so its timeline shows exactly what will be heard. */
TriggerEvent triggerEvent (const float* p, int slot, int seed, int64_t k);
double triggerInterval (const float* p);                  // in beats

class TriggerEngine {
public:
    void allocate (float fs);
    void reset();
    void process (const float* p, float gate, const MutationClock& c, float* L, float* R, int n);
    int active = 0;                                       // one bit per slot
private:
    struct Slot { int64_t key = -1; bool on = false; float fade = 0; int64_t from = 0; double age = 0, length = 0, spb = 1; float amount = 0; int kind = 0; uint32_t dice = 0;
                  Svf svf[2]; float phase = 0, held[2] {}, hold = 0; };
    void render (Slot& s, float& l, float& r, float noteHz);
    StereoHistory hist; Slot slots[kNumTriggers]; float fs = 48000;
};

} // namespace singular

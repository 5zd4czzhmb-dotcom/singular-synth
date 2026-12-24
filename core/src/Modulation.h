// Envelopes, LFOs and random generators. All run at control rate (one value per tick); the audio path interpolates.
#pragma once
#include "Dsp.h"
#include "singular/Params.h"

namespace singular {

class Envelope {
public:
    enum Stage { Idle, Attack, Decay, Release };
    void gate (bool legato) { if (! legato || stage == Idle || stage == Release) { stage = Attack; } }
    void restart() { stage = Attack; v = 0; }
    void release() { if (stage != Idle) stage = Release; }
    void kill() { stage = Idle; v = 0; }
    bool active() const { return stage != Idle; }
    float value() const { return v; }
    float tick (const float* p, float dt) {
        const float shape = p[env::Shape], over = .0005f + 1.2f * (1 - shape) * (1 - shape) * (1 - shape);
        switch (stage) {
            case Attack: {
                const float o = .25f + 2.f * (1 - shape);                  // convex attack
                approach (1 + o, o, p[env::Attack], dt);
                if (v >= 1.f) { v = 1; stage = Decay; }
                break;
            }
            case Decay: {
                const float s = p[env::Sustain];
                if (v > s) { approach (s - over * (1 - s + .001f), over, p[env::Decay], dt); if (v < s) v = s; }
                else v += (s - v) * std::min (1.f, dt * 60.f);             // follows sustain automation
                break;
            }
            case Release:
                approach (-over, over, p[env::Release], dt);
                if (v <= 1e-4f) { v = 0; stage = Idle; }
                break;
            default: v = 0;
        }
        return v;
    }
private:
    // Exponential segment that would cover the full 0..1 range in `time` seconds.
    void approach (float target, float o, float time, float dt) { v = target + (v - target) * std::exp (-std::log ((1 + o) / o) * dt / std::max (time, dt)); }
    Stage stage = Idle; float v = 0;
};

struct LfoState {
    float phase = 0, held = 0, next = 0, smoothed = 0;
    void restart (Rng& r) { phase = 0; held = r.bi(); next = r.bi(); fresh = true; }
    bool fresh = true;
};

inline float lfoShape (int wave, float p, const float* pts, const LfoState& s) {
    switch (wave) {
        case 0: return sin01 (p);
        case 1: { const float q = wrap01 (p + .25f); return 1 - 4 * std::fabs (q - .5f); }
        case 2: return 2 * p - 1;
        case 3: return 1 - 2 * p;
        case 4: return p < .5f ? 1.f : -1.f;
        case 5: { const float t = p * p * (3 - 2 * p); return lerp (s.held, s.next, t); }
        default: { const float x = p * kLfoPoints; const int i = (int) x & (kLfoPoints - 1); return lerp (pts[i], pts[(i + 1) & (kLfoPoints - 1)], x - std::floor (x)); }
    }
}
// Advances an LFO by one tick. `lock` >= 0 forces the phase to the song position.
inline float lfoTick (LfoState& s, const float* p, const float* pts, float bpm, float dt, double lock, Rng& r) {
    const float hz = p[lfo::Sync] > .5f ? bpm / 60.f / divisionBeats ((int) p[lfo::Div]) : p[lfo::Rate];
    float np = s.phase + hz * dt;
    if (lock >= 0 && p[lfo::Sync] > .5f) { const double c = lock / divisionBeats ((int) p[lfo::Div]); np = (float) (c - std::floor (c)); if (np < s.phase - .5f) np += 1; }
    if (np >= 1) { np -= std::floor (np); s.held = s.next; s.next = r.bi(); }
    s.phase = np;
    const float raw = lfoShape ((int) p[lfo::Wave], wrap01 (np + p[lfo::Phase]), pts, s), sm = p[lfo::Smooth];
    if (s.fresh || sm < .001f) { s.smoothed = raw; s.fresh = false; }
    else s.smoothed += (raw - s.smoothed) * (1 - std::exp (-dt / (.25f * sm * sm)));
    return s.smoothed * p[lfo::Amount];
}

struct RandomWalk {                     // smooth organic wandering
    float t = 0, from = 0, to = 0;
    float tick (float hz, float smooth, float dt, Rng& r) {
        t += hz * dt;
        if (t >= 1) { t -= std::floor (t); from = to; to = r.bi(); }
        const float e = std::max (.02f, smooth), x = std::min (1.f, t / e);
        return lerp (from, to, x * x * (3 - 2 * x));
    }
};

} // namespace singular

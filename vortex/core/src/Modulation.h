#pragma once
// What moves by itself in one note: its place in each LFO, its modulation envelope, what the player gave it.
#include "vortex/Modulation.h"
#include "Dsp.h"

namespace vortex {
struct Mover {
    std::array<double, kLfos> turns {}; Envelope env; float age = 0, velocity = 0, note = 60; uint32_t seed = 1;
    void strike (uint32_t s) { turns = {}; age = 0; seed = s; env.trigger(); }
};
inline uint32_t scatter (uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16); }
inline float chosen (uint32_t x) { return (float) (int32_t) scatter (x) * (1.f / 2147483648.f); }           // -1 to 1, always the same for the same number
}

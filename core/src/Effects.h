// Twelve reorderable stereo effects. Each one reads its parameters in real units once per control tick.
#pragma once
#include "Dsp.h"
#include "singular/Params.h"
#include <memory>

namespace singular {

struct FxContext { float fs, dt, bpm; };

class Effect {
public:
    virtual ~Effect() = default;
    virtual void allocate (float fs) = 0;
    virtual void reset() = 0;
    // p points at { On, Mix, ... }; mix is the effective wet amount after modulation.
    virtual void process (const float* p, float mix, const FxContext& c, float* L, float* R, int n) = 0;
};

std::unique_ptr<Effect> makeEffect (int id);
/** Expected level behind the distortion for a signal of the given RMS level */
float distortionLevel (const float* p, float drive, float mix, float rms);

} // namespace singular

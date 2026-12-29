#pragma once
#include <memory>
#include <vector>

namespace kbb {

/** An imported sound, one channel. Never changes once made. */
struct Sample {
    static constexpr double kMaxSeconds = 10;
    std::vector<float> data; double rate = 44100;
    /** Averages the channels, cuts after kMaxSeconds, brings the peak to 0.9. Null when there is nothing to hear. */
    static std::shared_ptr<const Sample> make (const float* const* channels, int count, long frames, double rate);
};
using SamplePtr = std::shared_ptr<const Sample>;

/** The key closest to the pitch of a sound, or `otherwise` when it has none. Not for the audio thread. */
int detectNote (const Sample&, int otherwise);

/** Reads a part of a sample at any speed, forwards, backwards, in a loop, or longer without changing its pitch. */
class SamplePlayer {
public:
    /** Start and end from 0 to 1. speed: 1 plays at the original pitch. stretch: how many times longer. */
    void start (const Sample*, float from, float to, bool reverse, bool loop, float speed, float stretch, float rate);
    void setSpeed (float speed) { step = base * (double) speed; }
    void stop() { sample = nullptr; }
    bool active() const { return sample != nullptr; }
    const Sample* source() const { return sample; }
    float next();
    static double seconds (const Sample&, float from, float to, float speed, float stretch);
private:
    float read (double at) const;                                       // frames from the start of the part, always forwards
    float piece (double at) const;                                      // the same, with faded ends
    double align (double wanted, double like) const;
    const Sample* sample = nullptr; double first = 0, length = 0, at = 0, step = 1, base = 1, edge = 1; bool backwards = false, looping = false; float longer = 1;
    double grain[2] {}; int hop = 0, inHop = 0; bool firstHop = true; double played = 0;
};

} // namespace kbb

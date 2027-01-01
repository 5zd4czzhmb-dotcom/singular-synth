#pragma once
#include "Sample.h"
#include <algorithm>
#include <cstdint>

namespace kbb {

/** Everything about one hit that is decided when it starts. Times in seconds. */
struct KickShape {
    float start = 2200, end = 49, sweep = .07f, curve = .5f, round = 0;
    float attack = .0003f, decay = .18f, sustain = .35f, sub = .2f, tail = .19f, release = .035f;
    float punch = .4f, click = .2f, harmonics = 0, texture = 0, phase = 0, velocity = 1;
    bool hasSub = true, hasBody = true; float subLength = 1, subPhase = 0, clickTime = .0016f, clickTone = 1800, clickDrive = 0, noiseTime = 2, metal = 0; int clickType = 0;      // the layers
    float synth = 1, layer = 0, tune = 1, first = 0, last = 1, stretch = 1, lowCut = 20; bool reverse = false;      // the sample
    bool backwards = false;                                             // the whole hit, from its end to its start
    static KickShape from (const float* params, float velocity, float semitones);
    float pitchAt (float t) const;                                      // Hz, t seconds after the hit
    float ampAt (float t) const;                                        // 0 to 1, exactly 0 from length() on
    float length() const { return tail + release; }
};

/** One hit: a sine that falls from the start pitch to the end pitch, plus a click, and an imported sample next to it. */
class KickVoice {
public:
    void start (const KickShape&, const Sample*, float rate);
    void stop();                                                        // short fade, for a hit that replaces this one
    bool active() const { return playing; }
    float next();
    float clean() const { return under; }                               // the low end that goes around the distortion: same wave, so the two never fight
    float age() const { return playing ? moment ((float) sample * step) : 1e9f; }      // seconds since the hit, or to it when it goes backwards
    const Sample* source() const { return playing ? player.source() : nullptr; }
    float loudness() const { return playing ? std::max (amount * shape.synth, follow) : 0; }             // 0 to 1, without the wave: what the bass makes room for
private:
    KickShape shape; float rate = 48000, step = 0, punchFall = 1, punchLevel = 0, clickFall = 1, clickLevel = 0, clickLow = 0, clickEdge = 0, fade = 1, fadeStep = 0;
    float cycle = 0, cycleStep = 0; double phase = 0; int sample = 0; std::uint32_t seed = 1; bool playing = false; float under = 0, amount = 0;
    float moment (float t) const { return shape.backwards ? std::max (0.f, shape.length() - t) : t; }
    float body (float t); double tone = 0; SamplePlayer player; float follow = 0, followFall = 1, cutLow = 0, cutEdge = 0;
};

} // namespace kbb

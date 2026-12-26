#include "kbb/Bass.h"
#include "kbb/Params.h"
#include "Dsp.h"

namespace kbb {

/** Rounds the corner of a jump in a wave. `t` is the position in the cycle, `width` how far one sample goes. */
static float corner (float t, float width) {
    if (t < width) { const float x = t / width; return x + x - x * x - 1; }
    if (t > 1 - width) { const float x = (t - 1) / width; return x * x + x + x + 1; }
    return 0;
}
static float wave (int kind, float t, float width) {
    switch (kind) {
        case 0: return std::sin (kTwoPi * t);
        case 1: { float u = t + .25f; u -= std::floor (u); return 1 - 4 * std::abs (u - .5f); }
        case 2: return .75f * (1 - 2 * t + corner (t, width));
        default: { float u = t + .5f; u -= std::floor (u); return .6f * ((t < .5f ? 1.f : -1.f) + corner (t, width) - corner (u, width)); }
    }
}
float bassCutoffAt (const float* p, float t) { return std::min (20000.f, p[B_CUTOFF] * std::exp2 (p[B_FENV] * std::exp (-3000 * t / p[B_FTIME]))); }

struct BassVoice::State {
    static constexpr int kControl = 8;                                  // the slow parts are computed once every 8 oversampled samples
    float rate = 48000, note = 29, velocity = 1, level = 0, pitchEnv = 1, filterEnv = 1, fade = 1, fadeStep = 0;
    double carrier = 0, modulator = 0, sub = 0; float before = 0;
    enum { attack, decay, release } stage = attack; int tick = 0; bool playing = false;
    double step = 0, modStep = 0, subStep = 0; float attackStep = 1, decayFall = 0, releaseFall = 0, pitchFall = 0, filterFall = 0;
    Ladder ladder;

    void control (const float* p, float cutoff, float bend) {
        const auto fall = [this] (float ms, float depth, float samples) { return std::exp (-depth * 1000 * samples / (ms * rate)); };
        const float hz = noteToHz (note + p[B_PITCH] + p[B_FINE] / 100 + p[B_PENV] * pitchEnv + bend);
        step = hz / rate; modStep = step * p[B_RATIO]; subStep = noteToHz (note + p[B_PITCH] + p[B_FINE] / 100 + bend) / rate;
        attackStep = 1000 / (p[B_ATTACK] * rate); decayFall = fall (p[B_DECAY], 3, 1); releaseFall = fall (p[B_RELEASE], 6.9f, 1);
        pitchEnv = pitchEnv * fall (p[B_PTIME], 3, kControl) + kHush; filterEnv = filterEnv * fall (p[B_FTIME], 3, kControl) + kHush;
        ladder.tune (std::min (20000.f, cutoff * std::exp2 (p[B_FENV] * filterEnv)), rate);
    }
};
BassVoice::BassVoice() : state (std::make_unique<State>()) {}
BassVoice::~BassVoice() = default;
bool BassVoice::active() const { return state->playing; }
void BassVoice::start (float note, float velocity, const float* p, float rate) {
    *state = {}; auto& s = *state; s.rate = rate; s.note = note; s.velocity = velocity; s.playing = true;
    s.carrier = p[B_PHASE] / 360; s.before = (float) s.carrier;
}
void BassVoice::release() { state->stage = State::release; }
void BassVoice::reset() { *state = {}; }
void BassVoice::stop() { auto& s = *state; if (s.playing && s.fadeStep == 0) s.fadeStep = 1 / (.002f * s.rate); }

float BassVoice::next (const float* p, float cutoff, float resonance, float bend) {
    auto& s = *state; if (! s.playing) return 0;
    if (s.tick == 0) s.control (p, cutoff, bend);
    s.tick = (s.tick + 1) % State::kControl;

    if (s.stage == State::attack) { s.level += s.attackStep; if (s.level >= 1) { s.level = 1; s.stage = State::decay; } }
    else if (s.stage == State::decay) s.level = p[B_SUSTAIN] + (s.level - p[B_SUSTAIN]) * s.decayFall + kHush;
    else { s.level *= s.releaseFall; if (s.level < 3e-5f) s.playing = false; }
    s.fade -= s.fadeStep; if (s.fade <= 0) { s.playing = false; return 0; }

    // phase modulation, whatever the wave: the corner is as wide as the distance really travelled
    const float index = p[B_FM] * p[B_FM] * 1.2f, moved = (float) s.carrier + (index > 0 ? index * std::sin (kTwoPi * (float) s.modulator) : 0.f), t = moved - std::floor (moved);
    const float width = std::clamp (std::abs (moved - s.before), 1e-6f, .5f), main = wave ((int) p[B_WAVE], t, width);
    s.before = moved; s.carrier += s.step; if (s.carrier >= 1) { s.carrier -= 1; s.before -= 1; }
    s.modulator += s.modStep; s.modulator -= std::floor (s.modulator);
    const float low = std::sin (kTwoPi * (float) s.sub); s.sub += s.subStep; s.sub -= std::floor (s.sub);
    const float x = s.ladder.process (main * (1 + 5 * p[B_FDRIVE] * p[B_FDRIVE]), resonance) / (1 + 2.2f * p[B_FDRIVE] * p[B_FDRIVE]) * (1 - .5f * p[B_SUB]) + low * p[B_SUB] * .7f;
    return x * s.level * s.velocity * s.fade;
}

} // namespace kbb

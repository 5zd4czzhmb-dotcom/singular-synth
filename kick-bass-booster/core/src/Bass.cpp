#include "kbb/Bass.h"
#include "kbb/Params.h"
#include "Dsp.h"
#include <cstdint>
#include <vector>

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

double filterTurns (int sync) { static constexpr double turns[] { 1 / 16., 1 / 8., 1 / 4., 1 / 2., 1, 2, 3, 4, 6, 8 }; return turns[std::clamp (sync, 0, 9)]; }
float filterLfo (int shape, double turn) {
    const float t = (float) (turn - std::floor (turn)); switch (shape) { case 0: return std::sin (kTwoPi * t); case 1: return t < .25f ? 4 * t : t < .75f ? 2 - 4 * t : 4 * t - 4; case 2: return 1 - 2 * t; default: return t < .5f ? 1.f : -1.f; }
}
std::vector<float> filterResponse (const float* p, float hz, int count) {
    constexpr float rate = 192000; const int mode = (int) p[B_FMODE]; const bool soft = p[B_SLOPE] > .5f, chain = p[B_CIRCUIT] > .5f; Ladder a; DiodeLadder d; a.tune (hz, rate); d.tune (hz, rate);
    std::vector<float> out ((size_t) count); constexpr float quiet = .001f;
    for (int i = 0; i < count; ++i) {                                   // a quiet sine through the real filter, once it has settled
        const double f = 20 * std::pow (1000.0, i / (count - 1.0)); const int turn = (int) std::lround (rate / f), warm = std::max (2 * turn, std::min (12000, (int) (rate * 6 / hz))), n = std::max (turn, 256 / turn * turn); a.reset(); d.reset(); double re = 0, im = 0;
        const double w = 2 * std::numbers::pi / turn, cw = std::cos (w), sw = std::sin (w); double c = 1, s = 0;
        for (int k = 0; k < warm + n; ++k) { const float x = quiet * (float) s, y = chain ? d.process (x, p[B_RES], mode, soft) : a.process (x, p[B_RES], mode, soft); if (k >= warm) { re += y * c; im += y * s; } const double t = c * cw - s * sw; s = s * cw + c * sw; c = t; }
        out[(size_t) i] = (float) std::max (-72.0, 20 * std::log10 (2 * std::hypot (re, im) / n / quiet + 1e-9));
    }
    return out;
}

/** Eight waves to travel through, from round to vocal to metallic. Each is kept in versions with fewer and fewer partials, so that high notes do not fold. */
struct Tables {
    static constexpr int kFrames = 8, kLevels = 10, kSize = 2048;       // level n holds 512 >> n partials
    std::vector<float> data;
    Tables() : data ((size_t) (kFrames * kLevels * (kSize + 1))) {
        std::vector<float> sine ((size_t) kSize); for (int i = 0; i < kSize; ++i) sine[(size_t) i] = (float) std::sin (2 * std::numbers::pi * i / kSize);
        const auto partial = [] (int frame, int n) {                    // amplitude of partial n
            const float f = (float) n; const auto hump = [f] (float at, float wide) { const float x = (f - at) / wide; return std::exp (-x * x); };
            switch (frame) {
                case 0: return n == 1 ? 1.f : n == 2 ? .15f : 0.f;                                       // round
                case 1: return n % 2 ? 1 / (f * f) : .25f / f / f;                                        // soft triangle
                case 2: return 1 / f;                                                                     // saw
                case 3: return (n == 1 ? .8f : 0.f) + .75f * hump (5, 1.6f) + .4f * hump (11, 2.2f);       // "o"
                case 4: return (n == 1 ? .8f : 0.f) + .6f * hump (9, 2) + .5f * hump (16, 3);              // "a"
                case 5: return (n == 1 ? .8f : 0.f) + .45f * hump (4, 1) + .6f * hump (26, 4);             // "i"
                case 6: return std::abs (std::sin (std::numbers::pi_v<float> * f * .13f)) / std::pow (f, .7f);  // narrow pulse
                default: return (n == 1 || n % 7 == 0 || n % 7 == 3 ? 1.f : .05f) / std::pow (f, .6f);     // metal
            }
        };
        for (int frame = 0; frame < kFrames; ++frame) {
            float scale = 0;
            for (int level = kLevels - 1; level >= 0; --level) {        // from the simplest version to the richest: each adds partials to the one before
                float* w = data.data() + at (frame, level); const int from = level == kLevels - 1 ? 1 : (512 >> (level + 1)) + 1, to = 512 >> level;
                if (level < kLevels - 1) std::copy_n (data.data() + at (frame, level + 1), kSize, w);
                for (int n = from; n <= to; ++n) { const float a = partial (frame, n); if (a > 1e-4f) for (int i = 0; i < kSize; ++i) w[i] += a * sine[(size_t) (i * n % kSize)]; }
                if (level == 0) { double power = 0; for (int i = 0; i < kSize; ++i) power += w[i] * w[i]; scale = .5f / (float) std::sqrt (power / kSize); }
            }
            for (int level = 0; level < kLevels; ++level) { float* w = data.data() + at (frame, level); for (int i = 0; i < kSize; ++i) w[i] *= scale; w[kSize] = w[0]; }
        }
    }
    static int at (int frame, int level) { return (frame * kLevels + level) * (kSize + 1); }
    float read (float position, float t, float width) const {           // width: cycles per sample
        const float where = std::clamp (position, 0.f, 1.f) * (kFrames - 1.001f), x = t * kSize; const int f = (int) where, i = std::min (kSize - 1, (int) x), level = std::clamp ((int) std::ceil (std::log2 (std::max (1e-6f, width) * 2048)), 0, kLevels - 1);     // the oversampled rate leaves room for 512 partials up to 1/2048
        const float k = x - (float) i, *a = data.data() + at (f, level), *b = data.data() + at (f + 1, level), u = a[i] + k * (a[i + 1] - a[i]), v = b[i] + k * (b[i + 1] - b[i]); return u + (where - (float) f) * (v - u);
    }
};
static const Tables& tables() { static const Tables t; return t; }
void BassVoice::warmUp() { tables(); }

struct BassVoice::State {
    static constexpr int kControl = 8;                                  // the slow parts are computed once every 8 oversampled samples
    float rate = 48000, note = 29, glide = 0, velocity = 1, level = 0, pitchEnv = 1, filterEnv = 1, fade = 1, fadeStep = 0, now = 29, tone = 1;
    struct Osc { double phase = 0, step = 0; float before = 0; } osc[2]; int layers = 1;
    double modulator = 0, sub = 0, modStep = 0, subStep = 0; float feedback = 0, index = 0, table = 0;
    enum { attack, decay, release } stage = attack; int tick = 0; long samples = 0; bool playing = false; BassType type = BassType::psy;
    float attackStep = 1, decayFall = 0, releaseFall = 0, wanderCut = 0, wanderPitch = 0, wanderGoal[2] {}; std::uint32_t seed = 1;
    Ladder ladder; DiodeLadder diode; Split droop; bool backwards = false; float hold = 0, goal = 1; Svf vowel[2]; float breath = 0; SamplePlayer player;

    float roll() { seed = seed * 1664525u + 1013904223u; return (float) (std::int32_t) seed / 2147483648.f; }
    void control (const float* p, const BassMotion& m) {
        const auto fall = [this] (float ms, float depth, float count) { return std::exp (-depth * 1000 * count / (ms * rate)); };
        const float t = (float) samples / rate, organic = p[B_ORGANIC];
        if (samples % (kControl * 128) == 0) for (float& g : wanderGoal) g = roll();                 // a new direction every few milliseconds
        wanderCut += .004f * (wanderGoal[0] * 2.2f - wanderCut); wanderPitch += .004f * (wanderGoal[1] * 1.6f - wanderPitch);
        float drift = organic * .22f * wanderPitch; if (type == BassType::analog) drift += .03f * std::sin (4.1f * t + (float) (seed % 7)) + .02f * wanderPitch;
        glide *= p[B_GLIDE] > .5f ? fall (p[B_GLIDE], 4, kControl) : 0.f; if (std::abs (glide) < 1e-4f) glide = 0;
        now = note + glide; const float base = now + p[B_PITCH] + p[B_FINE] / 100 + m.bend + drift, hz = noteToHz (base + p[B_PENV] * pitchEnv);
        const float spread = p[B_DETUNE] / 200 + (type == BassType::analog ? .025f : 0.f); layers = spread > 0 && type != BassType::sub && type != BassType::sample ? 2 : 1;
        osc[0].step = hz * std::exp2 (-spread / 12 * (layers > 1 ? 1.f : 0.f)) / rate; osc[1].step = hz * std::exp2 (spread / 12) / rate; modStep = (double) hz * p[B_RATIO] / rate; subStep = noteToHz (base) / rate;
        if (player.active()) player.setSpeed (std::exp2 ((base + p[B_PENV] * pitchEnv - p[BS_KEY]) / 12));
        attackStep = 1000 / (p[B_ATTACK] * rate); decayFall = fall (p[B_DECAY], 3, 1); releaseFall = fall (p[B_RELEASE], 6.9f, 1);
        pitchEnv = pitchEnv * fall (p[B_PTIME], 3, kControl) + kHush; filterEnv = filterEnv * fall (p[B_FTIME], 3, kControl) + kHush;
        if (backwards) { const float left = 3000 * std::max (0.f, hold - t); pitchEnv = std::exp (-left / p[B_PTIME]); filterEnv = std::exp (-left / p[B_FTIME]); goal = p[B_SUSTAIN] + (1 - p[B_SUSTAIN]) * std::exp (-left / p[B_DECAY]); goal *= std::min (1.f, .35f + .65f * t / std::max (.01f, hold)); }       // the envelopes end where they usually start
        const float amount = p[B_FM] * p[B_FM]; index = type == BassType::fm ? (.3f + .9f * p[B_FM]) * (.35f + .65f * filterEnv) : amount * 1.2f;      // in the FM type the brightness of the FM follows the filter envelope
        table = p[B_TABLE] + p[B_MOVE] * m.lfo * .35f;
        const float cut = std::min (20000.f, m.cutoff * std::exp2 (p[B_FENV] * filterEnv + p[B_MOVE] * m.lfo * 1.5f + organic * wanderCut + m.sweep)); if (p[B_CIRCUIT] > .5f) diode.tune (std::max (20.f, cut), rate); else ladder.tune (std::max (20.f, cut), rate);
        if (type == BassType::organic) {                                // a mouth that closes from "a" to "o" as the filter envelope falls, and moves with Movement
            const float open = std::clamp (.15f + .85f * filterEnv + .4f * p[B_MOVE] * m.lfo + .3f * organic * wanderCut, 0.f, 1.f); vowel[0].band (320 + 480 * open, rate, .22f); vowel[1].band (750 + 1100 * open, rate, .16f);
        }
    }
    float make (Osc& o, const float* p, float mod) {
        const float moved = (float) o.phase + mod, t = moved - std::floor (moved), width = std::clamp (std::abs (moved - o.before), 1e-6f, .5f); float x = 0; const int kind = (int) p[B_WAVE];
        switch (type) {
            case BassType::wavetable: x = tables().read (table, t, width); break;
            case BassType::sub: x = std::sin (kTwoPi * t); x = 1.1f * std::tanh (1.6f * x + .25f) - .27f; break;       // a sine with just enough harmonics to be heard on small speakers
            case BassType::distorted: { const float w = wave (kind, t, width); x = .8f * std::sin (4.2f * w + .4f); break; }      // the wave folded over itself before the filter
            default: x = wave (kind, t, width);
        }
        o.before = moved; o.phase += o.step; if (o.phase >= 1) { o.phase -= 1; o.before -= 1; }
        return x;
    }
};
BassVoice::BassVoice() : state (std::make_unique<State>()) {}
BassVoice::~BassVoice() = default;
bool BassVoice::active() const { return state->playing; }
float BassVoice::age() const { return state->playing ? (float) state->samples / state->rate : 1e9f; }
float BassVoice::pitch() const { return state->now; }
const Sample* BassVoice::source() const { return state->playing ? state->player.source() : nullptr; }
void BassVoice::start (float note, float from, float velocity, unsigned count, const float* p, const Sample* sound, float rate, float hold) {
    *state = {}; auto& s = *state; s.rate = rate; s.note = s.now = note; s.glide = from - note; s.velocity = velocity; s.playing = true; s.type = (BassType) (int) p[B_TYPE]; s.backwards = p[B_REVERSE] > .5f; s.hold = hold > 0 ? hold : (p[B_DECAY] + p[B_FTIME]) / 1000;
    for (auto& o : s.osc) { o.phase = p[B_PHASE] / 360; o.before = (float) o.phase; }
    s.seed = count * 2654435761u + 12345u; s.roll(); s.wanderCut = s.roll(); s.wanderPitch = s.roll(); s.tone = 1 + .25f * p[B_ORGANIC] * s.roll(); s.droop.tune (28, rate);
    if (s.type == BassType::sample) s.player.start (sound, p[BS_START], p[BS_END], (p[BS_REVERSE] > .5f) != s.backwards, p[BS_LOOP] > .5f, 1, 1, rate);
}
void BassVoice::release() { state->stage = State::release; }
void BassVoice::reset() { *state = {}; }
void BassVoice::stop() { auto& s = *state; if (s.playing && s.fadeStep == 0) s.fadeStep = 1 / (.002f * s.rate); }

float BassVoice::next (const float* p, const BassMotion& m) {
    auto& s = *state; if (! s.playing) return 0;
    if (s.tick == 0) s.control (p, m);
    s.tick = (s.tick + 1) % State::kControl; ++s.samples;

    if (s.stage == State::attack) { s.level += s.attackStep; if (s.level >= s.goal) { s.level = s.goal; s.stage = State::decay; } }
    else if (s.stage == State::decay && s.backwards) s.level += .01f * (s.goal - s.level);
    else if (s.stage == State::decay) s.level = p[B_SUSTAIN] + (s.level - p[B_SUSTAIN]) * s.decayFall + kHush;
    else { s.level *= s.releaseFall; if (s.level < 3e-5f) s.playing = false; }
    s.fade -= s.fadeStep; if (s.fade <= 0) { s.playing = false; return 0; }

    // phase modulation, whatever the wave: the corner is as wide as the distance really travelled
    float mod = 0; if (s.index > 0) { const float own = s.type == BassType::fm ? .12f * s.feedback : 0.f; s.feedback = std::sin (kTwoPi * ((float) s.modulator + own)); mod = s.index * s.feedback; }
    float main = s.type == BassType::sample ? s.player.next() : s.make (s.osc[0], p, mod); if (s.layers > 1) main = .5f * (main + s.make (s.osc[1], p, mod));
    s.modulator += s.modStep; s.modulator -= std::floor (s.modulator);
    if (s.type == BassType::analog) { main -= .8f * s.droop.low (main); main = 1.15f * (std::tanh (1.5f * main + .3f) - .2913f); }          // sagging, leaning waves: no straight lines
    if (s.type == BassType::organic) { s.breath += .08f * (s.roll() - s.breath); const float in = main + .5f * s.breath; main = .45f * main + 1.3f * s.vowel[0].process (in) + .9f * s.vowel[1].process (in); }
    const float low = std::sin (kTwoPi * (float) s.sub); s.sub += s.subStep; s.sub -= std::floor (s.sub);
    const float dirt = m.drive * m.drive, into = main * m.osc * (1 + 5 * dirt), x = (p[B_CIRCUIT] > .5f ? s.diode.process (into, m.resonance, (int) p[B_FMODE], p[B_SLOPE] > .5f) : s.ladder.process (into, m.resonance, (int) p[B_FMODE], p[B_SLOPE] > .5f)) / (1 + 2.2f * dirt) * (1 - .5f * m.sub) + low * m.sub * .7f;
    return x * s.level * s.velocity * s.fade * s.tone;
}

} // namespace kbb

#include "kbb/Kick.h"
#include "kbb/Params.h"
#include "Dsp.h"

namespace kbb {

KickShape KickShape::from (const float* p, float velocity, float semitones) {
    KickShape s; const float tune = std::exp2 (semitones / 12);
    s.start = p[K_START] * tune; s.end = p[K_END] * tune; s.sweep = p[K_SWEEP] / 1000; s.curve = p[K_CURVE];
    s.attack = p[K_ATTACK] / 1000; s.decay = p[K_DECAY] / 1000; s.sustain = p[K_SUSTAIN]; s.sub = p[K_SUB]; s.tail = p[K_TAIL] / 1000; s.release = p[K_RELEASE] / 1000;
    s.punch = p[K_PUNCH]; s.click = p[K_CLICK]; s.harmonics = p[K_HARM]; s.texture = p[K_TEXTURE]; s.phase = p[K_PHASE] / 360; s.velocity = velocity;
    s.synth = p[KS_SYNTH]; s.layer = p[KS_LEVEL]; s.tune = std::exp2 ((semitones + p[KS_TUNE]) / 12); s.first = p[KS_START]; s.last = p[KS_END]; s.reverse = p[KS_REVERSE] > .5f; s.stretch = p[KS_STRETCH]; s.lowCut = p[KS_LOWCUT]; s.backwards = p[K_REVERSE] > .5f;
    return s;
}
float KickShape::pitchAt (float t) const {
    // falls evenly in octaves when curve is 0, faster and faster at the beginning as it grows; the end pitch is reached exactly at `sweep`
    const float x = std::min (1.f, t / sweep), left = std::pow (1 - x, 1 + 7 * curve);
    return end * std::pow (start / end, left);
}
float KickShape::ampAt (float t) const {
    const auto held = [this] (float at) {
        if (at < attack) return at / attack;
        const float x = std::min (1.f, (at - attack) / decay); return sustain + (1 - sustain) * (1 - x) * (1 - x);
    };
    if (t < tail) return held (t);
    if (t >= tail + release) return 0;
    return held (tail) * (.5f + .5f * std::cos (std::numbers::pi_v<float> * (t - tail) / release));
}

void KickVoice::start (const KickShape& s, const Sample* sound, float r) {
    player.start (s.layer > 0 ? sound : nullptr, s.first, s.last, s.reverse != s.backwards, false, s.tune, s.stretch, r); follow = 0; followFall = std::exp (-1 / (r * .02f)); cutLow = 0; cutEdge = 1 - std::exp (-kTwoPi * s.lowCut / r);
    shape = s; rate = r; step = 1 / r; phase = s.phase; sample = 0; cycle = s.pitchAt (moment (0)) * step; seed = 0x2545F491u; playing = true; fade = 1; fadeStep = 0; clickLow = 0;
    punchLevel = s.punch; punchFall = std::exp (-1 / (r * .012f)); clickLevel = s.click; clickEdge = 1 - std::exp (-kTwoPi * 1800 / r); clickFall = std::exp (-1 / (r * .0016f));
    if (s.backwards) { punchLevel *= std::exp (-s.length() / .012f); punchFall = 1 / punchFall; clickLevel *= std::exp (-s.length() / .0016f); clickFall = 1 / clickFall; }      // they grow until the hit
}
void KickVoice::stop() { if (playing && fadeStep == 0) fadeStep = step / .002f; }

float KickVoice::next() {
    under = 0; if (! playing) return 0;
    const float t = (float) sample++ * step; const bool over = t >= shape.length();
    if (fade <= 0 || (over && ! player.active())) { playing = false; amount = 0; player.stop(); return 0; }
    float x = 0; if (over) amount = 0; else { x = body (t) * shape.synth; under *= shape.synth; }
    if (player.active()) {
        float s = player.next(); if (shape.lowCut > 21) { cutLow += cutEdge * (s - cutLow); s -= cutLow; }
        s *= shape.layer * shape.velocity * fade; follow = std::max (std::abs (s), follow * followFall); x += s;
    } else follow *= followFall;
    fade -= fadeStep; return x;
}
float KickVoice::body (float t) {
    float x = std::sin (kTwoPi * (float) phase); const float now = moment (t), amp = shape.ampAt (now), pure = x, c = shape.harmonics > 0 ? std::cos (kTwoPi * (float) phase) : 0.f;
    if ((sample & 7) == 1) cycleStep = (shape.pitchAt (moment (t + 8 * step)) * step - cycle) / 8;       // the pitch is computed every 8 samples, and straight in between
    phase += (double) cycle; cycle += cycleStep; phase -= std::floor (phase);
    if (shape.harmonics > 0) { x = (x + shape.harmonics * (1.1f * pure * c + .4f * pure * (4 * c * c - 1))) / (1 + .5f * shape.harmonics); }      // sines at two and three times the pitch
    if (punchLevel > 1e-4f) { x = std::tanh (x * (1 + 4 * punchLevel)) / std::tanh (1 + 4 * punchLevel) * (1 + .5f * punchLevel); }
    punchLevel *= punchFall;
    const bool clicking = clickLevel > 1e-4f;
    if (clicking || shape.texture > 0) {                                // the same noise at every hit, without its low end
        seed = seed * 1664525u + 1013904223u; const float n = (float) (std::int32_t) seed / 2147483648.f;
        clickLow += clickEdge * (n - clickLow); const float hiss = n - clickLow;
        if (clicking) { x += hiss * clickLevel * .9f; }
        x += hiss * shape.texture * 1.1f * std::abs (pure);             // grain that follows the wave
    }
    clickLevel *= clickFall; amount = amp * shape.velocity * fade; x *= amount;
    const float landed = std::min (1.f, now / shape.sweep); under = pure * amount * shape.sub * landed * landed * landed;        // comes in as the pitch lands
    return x;
}

} // namespace kbb

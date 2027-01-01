#include "kbb/Kick.h"
#include "kbb/Params.h"
#include "Dsp.h"

namespace kbb {

KickShape KickShape::from (const float* p, float velocity, float semitones) {
    KickShape s; const float tune = std::exp2 (semitones / 12);
    s.start = p[K_START] * tune; s.end = p[K_END] * tune; s.sweep = p[K_SWEEP] / 1000; s.curve = p[K_CURVE]; s.round = p[K_ROUND];
    s.attack = p[K_ATTACK] / 1000; s.decay = p[K_DECAY] / 1000; s.sustain = p[K_SUSTAIN]; s.sub = p[K_SUB]; s.tail = p[K_TAIL] / 1000; s.release = p[K_RELEASE] / 1000;
    s.punch = p[K_PUNCH]; s.click = p[K_CLICK]; s.harmonics = p[K_HARM]; s.texture = p[K_TEXTURE]; s.phase = p[K_PHASE] / 360; s.velocity = velocity;
    s.hasSub = p[KL_SUB] < .5f; s.hasBody = p[KL_BODY] < .5f; if (p[KL_CLICK] > .5f) s.click = 0; if (p[KL_NOISE] > .5f) s.texture = 0;
    s.subLength = p[K_SUBLEN]; s.subPhase = p[K_SUBPHASE] / 360; s.clickType = (int) p[K_CTYPE]; s.clickTime = p[K_CTIME] / 1000; s.clickTone = p[K_CTONE]; s.clickDrive = p[K_CDRIVE]; s.noiseTime = p[K_NTIME] / 1000; s.metal = p[K_METAL];
    s.synth = p[KS_SYNTH]; s.layer = p[KS_LEVEL]; s.tune = std::exp2 ((semitones + p[KS_TUNE]) / 12); s.first = p[KS_START]; s.last = p[KS_END]; s.reverse = p[KS_REVERSE] > .5f; s.stretch = p[KS_STRETCH]; s.lowCut = p[KS_LOWCUT]; s.backwards = p[K_REVERSE] > .5f;
    return s;
}
float KickShape::pitchAt (float t) const {
    // falls evenly in octaves when curve is 0, faster and faster at the beginning as it grows; the end pitch is reached exactly at `sweep`
    const float x = std::min (1.f, t / sweep), left = std::pow (1 - x, 1 + 7 * curve);
    const float f = end * std::pow (start / end, left); if (round <= 0) return f;
    // the fall of the kicks measured in real tracks: the pitch goes as one over the time, so that it turns as many times in each octave on its way down
    return f * std::pow (start / (1 + x * (start / end - 1)) / f, round);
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
    punchLevel = s.punch; punchFall = std::exp (-1 / (r * .012f)); clickLevel = s.click; clickEdge = 1 - std::exp (-kTwoPi * s.clickTone / r); clickFall = std::exp (-1 / (r * s.clickTime)); tone = 0;
    if (s.backwards) { punchLevel *= std::exp (-s.length() / .012f); punchFall = 1 / punchFall; clickLevel *= std::exp (-s.length() / s.clickTime); clickFall = 1 / clickFall; }      // they grow until the hit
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
    const float sineAt = shape.subPhase > 0 ? std::sin (kTwoPi * ((float) phase + shape.subPhase)) : 0.f;
    if ((sample & 7) == 1) cycleStep = (shape.pitchAt (moment (t + 8 * step)) * step - cycle) / 8;       // the pitch is computed every 8 samples, and straight in between
    phase += (double) cycle; cycle += cycleStep; phase -= std::floor (phase);
    if (shape.harmonics > 0) { x = (x + shape.harmonics * (1.1f * pure * c + .4f * pure * (4 * c * c - 1))) / (1 + .5f * shape.harmonics); }      // sines at two and three times the pitch
    if (punchLevel > 1e-4f) { x = std::tanh (x * (1 + 4 * punchLevel)) / std::tanh (1 + 4 * punchLevel) * (1 + .5f * punchLevel); }
    punchLevel *= punchFall;
    const bool clicking = clickLevel > 1e-4f;
    if (clicking || shape.texture > 0) {                                // the same noise at every hit, without its low end
        seed = seed * 1664525u + 1013904223u; const float n = (float) (std::int32_t) seed / 2147483648.f;
        clickLow += clickEdge * (n - clickLow); const float hiss = n - clickLow;
        if (! shape.hasBody) x = 0;
        // inharmonic partials around Click Tone: a tick, a piece of wood, a sheet of metal
        float ring = 0; if (shape.clickType > 0 || shape.metal > 0) {
            const float a = kTwoPi * (float) tone; tone += (double) shape.clickTone * step; tone -= std::floor (tone / 1000) * 1000;
            const float iron = std::sin (a) * std::sin (2.76f * a) + .6f * std::sin (5.4f * a) * std::sin (1.593f * a); ring = iron;
            if (clicking && shape.clickType > 0) { float c1 = shape.clickType == 1 ? std::sin (a) : shape.clickType == 2 ? .75f * std::sin (a) + .55f * std::sin (1.51f * a) : 1.2f * iron; c1 *= clickLevel; if (shape.clickDrive > 0) c1 = std::tanh (c1 * (1 + 9 * shape.clickDrive)) / std::tanh (1 + 9 * shape.clickDrive); x += c1; }
        }
        if (clicking && shape.clickType == 0) { float c1 = hiss * clickLevel * .9f; if (shape.clickDrive > 0) c1 += shape.clickDrive * (1.2f * std::tanh (c1 * 8) * std::min (1.f, clickLevel * 4) - c1); x += c1; }
        if (shape.texture > 0) { const float last = shape.noiseTime < 1.999f ? std::exp (-now / shape.noiseTime) : 1.f; x += (hiss + shape.metal * (.9f * ring - hiss)) * shape.texture * 1.1f * std::abs (pure) * last; }      // grain that follows the wave
    } else if (! shape.hasBody) { x = 0;
    }
    clickLevel *= clickFall; amount = amp * shape.velocity * fade; x *= amount;
    const float landed = std::min (1.f, now / shape.sweep); under = pure * amount * shape.sub * landed * landed * landed;        // comes in as the pitch lands
    if (! shape.hasSub) under = 0; else if (shape.sub > 0) {
        if (shape.subPhase > 0) under = sineAt * amount * shape.sub * landed * landed * landed;
        if (shape.subLength < 1) { const float end = shape.subLength * shape.tail, left = std::clamp ((now - end) / shape.release, 0.f, 1.f); under *= .5f + .5f * std::cos (std::numbers::pi_v<float> * left); }
    }
    return x;
}

} // namespace kbb

#include "kbb/Drum.h"
#include "Dsp.h"

namespace kbb {

/** How each sound is made. Times in seconds, pitches in Hz. */
struct DrumRecipe {
    float tone, fall, fallTime, toneDecay, toneLevel, second;           // tone: end pitch; fall: octaves it comes from; second: another partial, times the pitch, 0 for none
    float noise, noiseEnd, damp, noiseDecay, noiseLevel; int mode;      // noise: filter from one pitch to another; mode: 0 low, 1 band, 2 high pass
    float level, side;
};
static constexpr DrumRecipe kRecipes[(int) DrumKind::count] {
    { 185, 1.1f, .012f, .075f, .75f, 1.62f,   1500, 1500, 1.1f, .11f, .75f, 2,    .8f, .06f },        // snare
    { 0, 0, 1, 0, 0, 0,                       1250, 1250, .55f, .10f, 2.6f, 1,    .8f, -.12f },       // clap
    { 98, 1.0f, .035f, .20f, 1.05f, 1.5f,     900, 900, .8f, .012f, .5f, 1,       .85f, .2f },        // tom
    { 520, .35f, .008f, .05f, .8f, 1.48f,     2600, 2600, .35f, .018f, .6f, 1,    .8f, -.35f },       // percussion
    { 0, 0, 1, 0, 0, 0,                       7200, 7200, .5f, .035f, .75f, 2,    .6f, .3f },         // hat
    { 110, 5.2f, .05f, .10f, .9f, 0,          5000, 5000, .6f, .008f, .4f, 1,     .75f, 0 },          // zap
    { 38, 1.9f, .09f, .55f, 1, 0,             6000, 180, 1, .45f, .55f, 0,        .72f, 0 },           // impact
    { 220, 0, 1, 0, .16f, 1.5f,               350, 9000, .45f, 0, 1.3f, 1,        .7f, 0 },           // riser
};

struct DrumVoice::State {
    DrumRecipe r {}; DrumKind kind = DrumKind::snare; float rate = 48000, tune = 1, velocity = 1, length = .25f, longer = 1, fade = 1, fadeStep = 0; long samples = 0, last = 0; bool playing = false;
    double phase = 0, other = 0; std::uint32_t seed = 1; Svf filter; float tone = 0, hiss = 0, step = 0, stepOther = 0;
    void control (float t) {                                            // every 16 samples
        const bool rising = kind == DrumKind::riser; const float x = std::min (1.f, t / length);
        const float hz = rising ? r.tone * tune * std::exp2 (2 * x) : r.tone * tune * std::exp2 (r.fall * std::exp (-t / r.fallTime)); step = hz / rate; stepOther = hz * r.second / rate;
        tone = r.toneLevel * (rising ? x * x : r.toneDecay > 0 ? std::exp (-t / (r.toneDecay * longer)) : 0.f);
        const float open = rising ? x : 1 - std::exp (-t / .16f), cut = std::min (rate * .42f, r.noise * std::pow (r.noiseEnd / r.noise, open) * std::sqrt (tune));
        if (r.mode == 0) filter.low (cut, rate, r.damp); else if (r.mode == 1) filter.band (cut, rate, r.damp); else filter.high (cut, rate, r.damp);
        if (rising) hiss = x * x;
        else if (kind == DrumKind::clap) { const float late = t - .022f; hiss = late < 0 ? std::exp (-std::fmod (t, .011f) / .004f) : std::exp (-late / (r.noiseDecay * longer)); }     // three hands, then the room
        else hiss = std::exp (-t / (r.noiseDecay * longer));
        hiss *= r.noiseLevel;
    }
};
DrumVoice::DrumVoice() : state (std::make_unique<State>()) {}
DrumVoice::~DrumVoice() = default;
bool DrumVoice::active() const { return state->playing; }
DrumKind DrumVoice::kind() const { return state->kind; }
float DrumVoice::side() const { return state->r.side; }
void DrumVoice::reset() { *state = {}; }
void DrumVoice::stop() { auto& s = *state; if (s.playing && s.fadeStep == 0) s.fadeStep = 1 / (.002f * s.rate); }
void DrumVoice::start (DrumKind kind, float semitones, float velocity, float seconds, float longer, float rate) {
    *state = {}; auto& s = *state; s.kind = kind; s.r = kRecipes[(int) kind]; s.rate = rate; s.tune = std::exp2 (semitones / 12); s.velocity = velocity; s.longer = longer; s.length = std::max (.02f, seconds); s.playing = true; s.seed = 0x1B873593u + (std::uint32_t) kind;
    s.last = (long) (rate * (kind == DrumKind::riser ? s.length : 7 * longer * std::max (s.r.toneDecay, s.r.noiseDecay)));
}
float DrumVoice::next() {
    auto& s = *state; if (! s.playing) return 0;
    if (s.samples % 16 == 0) s.control ((float) s.samples / s.rate);
    if (++s.samples >= s.last) stop();
    s.fade -= s.fadeStep; if (s.fade <= 0) { s.playing = false; return 0; }
    s.seed = s.seed * 1664525u + 1013904223u; const float n = (float) (std::int32_t) s.seed / 2147483648.f;
    float x = std::sin (kTwoPi * (float) s.phase); if (s.r.second > 0) x = .68f * x + .4f * std::sin (kTwoPi * (float) s.other);
    s.phase += s.step; s.phase -= std::floor (s.phase); s.other += s.stepOther; s.other -= std::floor (s.other);
    const float in = std::min (1.f, (float) s.samples / (s.rate * .0004f)); return (x * s.tone + s.filter.process (n) * s.hiss) * s.r.level * s.velocity * s.fade * in;
}

} // namespace kbb

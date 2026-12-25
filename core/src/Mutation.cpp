#include "Mutation.h"

namespace singular {

uint32_t hash32 (uint32_t a, uint32_t b, uint32_t c) {
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u ^ (c + 0x165667B1u) * 0xC2B2AE3Du;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; return h ^ (h >> 15);
}
namespace {
inline float smoothstep (float t) { t = clampf (t, 0, 1); return t * t * (3 - 2 * t); }
/** Random value that glides from one beat division to the next, -1..1 */
float drift (double x, uint32_t seed) {
    const double f = std::floor (x); const int64_t i = (int64_t) f;
    return lerp (hashUni (hash32 (seed, (uint32_t) i, 1), 0), hashUni (hash32 (seed, (uint32_t) (i + 1), 1), 0), smoothstep ((float) (x - f))) * 2 - 1;
}

// What each character does to a sound, at full intensity. Frequencies follow the played note where a ratio is given.
struct Recipe {
    float index, ratio;                       // phase modulation by a sine at ratio x note
    float drive, fold;                        // organic distortion
    float centre, reso, band;                 // filter: Hz, 0..1, 0 low-pass .. 1 band-pass
    float slow, rhythm, random, follow;       // filter movement in octaves: eight-bar wave, sixteen steps, drift, envelope of the sound
    float ring, ringRatio, comb, combRatio;   // harmonic transformation
    float tremolo, pan, crush, echo;
    uint32_t steps;                           // dice of the sixteen steps
};
const Recipe kRecipes[] {
    // index ratio  drive fold  centre reso band   slow rhythm random follow  ring rRatio comb cRatio  trem  pan  crush echo steps
    { 1.6f, 1.f,    .35f, .15f,  900, .62f, .45f,  1.2f,  .9f,  .5f, 1.1f,    0.f, 1.f,   .28f, 1.f,   .25f, .45f, 0.f,  .28f, 11 },     // Forest
    { 1.1f, .5f,    .75f, .35f,  420, .55f, .10f,   .8f, 1.0f,  .3f, 1.5f,    .12f, .5f,  .20f, .5f,   .45f, .25f, .05f, .18f, 23 },     // Dark
    {  .7f, 2.f,    .30f, .10f, 1100, .70f, .75f,   .7f,  .4f, 1.6f,  .7f,    0.f, 1.f,   .55f, 2.f,   .10f, .55f, 0.f,  .22f, 37 },     // Organic
    {  .3f, 1.f,    .65f, 0.f,   380, .93f, .05f,  1.0f, 2.1f,  .2f, 2.0f,    0.f, 1.f,   0.f,  1.f,   .15f, .20f, 0.f,  .25f, 53 },     // Acid
    { 3.2f, 2.76f,  .25f, .30f, 1700, .66f, .60f,  1.3f, 1.2f,  .8f,  .6f,    .55f, 1.41f, .30f, 1.5f, .30f, .75f, 0.f,  .34f, 71 },     // Alien
    { 4.2f, 3.47f,  .60f, .55f, 1000, .74f, .40f,   .9f, 2.3f, 1.8f,  .8f,    .35f, .73f, .25f, .75f,  .60f, .85f, .35f, .30f, 97 },     // Chaotic
};
} // namespace

// ==================================================================== Psychedelic Engine
void PsyEngine::allocate (float f) {
    fs = f;
    for (auto& d : fmLine) d.alloc ((int) (fs * .05f));
    for (auto& d : comb) d.alloc ((int) (fs * .06f));
    for (auto& d : echo) d.alloc ((int) (fs * 1.6f));
    reset();
}
void PsyEngine::reset() {
    for (int c = 0; c < 2; ++c) { fmLine[c].clear(); comb[c].clear(); echo[c].clear(); for (auto& l : low[c]) l.z = 0; combLp[c].z = echoHp[c].z = 0; for (auto& s : svf[c]) s.reset(); held[c] = 0; }
    phase = ringPhase = holdPh = envIn = dryPow = wetPow = stepV = activity = 0; gain = 1; fresh = true;
}
void PsyEngine::process (const float* p, float gate, const MutationClock& c, float* L, float* R, int n) {
    const auto& k = kRecipes[std::clamp ((int) p[psy::Character], 0, (int) std::size (kRecipes) - 1)];
    const float amt = p[psy::Intensity], motion = p[psy::Motion], inv = 1.f / (float) n, note = clampf (c.noteHz, 25, 2000);
    const float rise = std::pow (amt, .8f), early = std::min (1.f, amt * 2.5f);

    // ---- movement, all of it derived from the clock
    const double cycle = c.beats / divisionBeats ((int) p[psy::Rate]), slow = c.beats / 32;
    const int64_t step = (int64_t) std::floor (cycle * 4);                             // four steps per division
    const float die = hashUni (hash32 (k.steps, (uint32_t) (step & 15), 7), 0) * 2 - 1;
    stepV += (die - stepV) * (1 - std::exp (-(float) n / (.012f * fs)));
    for (int s = 0; s < 2; ++s) {
        const float side = s ? .27f : 0.f;                                             // the right side moves a little later: that is the width
        const float oct = motion * (k.slow * sin01 ((float) (slow - std::floor (slow)) + side) + .55f * k.slow * sin01 (wrap01 ((float) (cycle * .25 - std::floor (cycle * .25)) + side))
                                    + k.rhythm * stepV + k.random * drift (cycle * 1.5 + side * 3, k.steps + (uint32_t) s)) + k.follow * std::min (1.f, envIn * 2.6f) * rise;
        const float keyed = k.centre * std::pow (note / 110.f, .4f), open = lerp (6000.f, keyed, early), hz = clampf (open * std::exp2 (oct * lerp (.4f, 1.f, amt)), 60, .42f * fs);
        if (fresh) smoothCut[s] = std::log2 (hz);
        smoothCut[s] += (std::log2 (hz) - smoothCut[s]) * (1 - std::exp (-(float) n / (.004f * fs)));
        const float res = k.reso * lerp (.45f, 1.f, amt) * (1 - .12f * motion * (1 + sin01 (wrap01 ((float) (cycle * .5 - std::floor (cycle * .5))))));
        co[s].set (svfG (std::exp2 (smoothCut[s]), fs), 2 * std::pow (1 - .97f * clampf (res, 0, 1), 1.2f) + .03f);
        cutoff[s] = clampf ((smoothCut[s] - 4.32f) / 9.97f, 0, 1);
    }

    rIndex.to (k.index * rise * (1 + .5f * motion * drift (cycle * .5, k.steps + 9)) * fs / (kTwoPi * note), inv);  // delay swing in samples for that phase index
    rDrive.to (1 + 11 * k.drive * rise * rise + 2 * k.drive * rise, inv); rFold.to (k.fold * rise, inv); rRing.to (k.ring * rise * (1 - .5f * motion + .5f * motion * drift (cycle, k.steps + 5)), inv);
    rBand.to (k.band * early, inv); rComb.to (k.comb * rise, inv); rEcho.to (k.echo * rise, inv); rCrush.to (k.crush * rise, inv);
    const float beat01 = (float) (cycle * 4 - std::floor (cycle * 4)), pulse = 1 - smoothstep ((beat01 - .55f) / .3f) + smoothstep ((beat01 - .94f) / .06f);
    rTrem.to (1 - k.tremolo * motion * rise * (1 - pulse), inv); rPan.to (k.pan * motion * rise * sin01 (wrap01 ((float) (cycle * .5 - std::floor (cycle * .5)))), inv);
    rMix.to (p[psy::Mix] * gate, inv);
    if (fresh) { for (auto* r : { &rIndex, &rDrive, &rFold, &rRing, &rMix, &rPan, &rTrem, &rComb, &rEcho, &rCrush, &rBand }) r->snap (r->v + r->d * (float) n); rMix.snap (0); rMix.to (p[psy::Mix] * gate, inv); fresh = false; }

    const float combLen = clampf (fs / (note * k.combRatio), 8, fs * .05f), echoLen = std::min ((float) (c.bpm > 0 ? .75 * 60 / c.bpm * fs : fs * .3), echo[0].maxDelay());
    for (int s = 0; s < 2; ++s) { for (auto& l : low[s]) l.hz (p[psy::Keep], fs); combLp[s].hz (3800, fs); echoHp[s].hz (260, fs); }
    const float inc = note * k.ratio / fs, ringInc = note * k.ringRatio / fs, att = 1 - std::exp (-1.f / (.002f * fs)), rel = 1 - std::exp (-1.f / (.09f * fs)), slowA = 1 - std::exp (-1.f / (.06f * fs));

    for (int i = 0; i < n; ++i) {
        const float in[2] { L[i], R[i] }, idx = rIndex.next(), dg = rDrive.next(), fo = rFold.next(), rg = rRing.next(), mx = rMix.next(), pn = rPan.next(), tr = rTrem.next(), cb = rComb.next(), ec = rEcho.next(), cr = rCrush.next(), bd = rBand.next();
        phase = wrap01 (phase + inc); ringPhase = wrap01 (ringPhase + ringInc);
        const float m = sin01 (phase), ringS = sin01 (ringPhase), swing = std::min (idx, fs * .012f);
        float hi[2], wet[2], lo[2];
        for (int s = 0; s < 2; ++s) {
            lo[s] = low[s][1].lp (low[s][0].lp (in[s])); hi[s] = in[s] - lo[s];
            fmLine[s].push (hi[s]);
            float x = fmLine[s].cubic (1 + swing * (1 + (s ? -m : m) * 1.f));             // opposite phase on the right: movement in the stereo field
            x += cb * comb[s].cubic (combLen); comb[s].push (combLp[s].lp (tanhf_ (x * .8f)) * .92f);
            x = tanhf_ (x * dg) / std::pow (dg, .55f);
            if (fo > .001f) x = lerp (x, sin01 (.25f * x * (1 + 5 * fo)), fo);
            x *= 1 - rg + rg * ringS * 1.6f;
            float lp, bp; svf[s][0].run (co[s], x, lp, bp); const float y = lerp (lp, bp * 1.3f, bd); svf[s][1].run (co[s], tanhf_ (y), lp, bp);
            wet[s] = lerp (y, lerp (lp, bp * 1.3f, bd), .5f);
        }
        if (cr > .001f) { holdPh += lerp (1.f, 5200.f / fs, cr); if (holdPh >= 1) { holdPh -= std::floor (holdPh); held[0] = wet[0]; held[1] = wet[1]; } wet[0] = lerp (wet[0], held[0], cr); wet[1] = lerp (wet[1], held[1], cr); }
        const float gl = tr * (1 - std::max (0.f, pn)), gr = tr * (1 + std::min (0.f, pn)); wet[0] *= gl; wet[1] *= gr;
        const float e0 = echo[0].lin (echoLen), e1 = echo[1].lin (echoLen);
        echo[0].push (echoHp[0].hp (tanhf_ (wet[1] + e1 * .55f))); echo[1].push (echoHp[1].hp (tanhf_ (wet[0] + e0 * .55f)));
        wet[0] += e0 * ec; wet[1] += e1 * ec;
        // the processed sound keeps the loudness of the original, so Intensity and Mix can be compared fairly
        const float dp = hi[0] * hi[0] + hi[1] * hi[1], wp = wet[0] * wet[0] + wet[1] * wet[1], lvl = std::sqrt (dp * .5f);
        envIn += (lvl - envIn) * (lvl > envIn ? att : rel); dryPow += (dp - dryPow) * slowA; wetPow += (wp - wetPow) * slowA;
        if (dryPow > 1e-7f && wetPow > 1e-8f) gain += (clampf (std::sqrt (dryPow / wetPow), .15f, 5.f) - gain) * slowA * .5f;
        L[i] = lo[0] + lerp (hi[0], wet[0] * gain, mx); R[i] = lo[1] + lerp (hi[1], wet[1] * gain, mx);
    }
    activity = std::max (activity * .93f, clampf (std::sqrt (dryPow) * 3 * rMix.v, 0, 1));
}

// ==================================================================== Time & Volume patterns
void WarpEngine::allocate (float f) { fs = f; hist.alloc ((int) (fs * 8.2f)); reset(); }
void WarpEngine::reset() { hist.clear(); gainZ = 1; lastCell = -1; head = old = {}; fadeLeft = 0; grainsFresh = true; cell = -1; delay = 0; level = 1; }
void WarpEngine::readAt (const Head& h, bool stretch, float& l, float& r) {
    if (! stretch) { hist.read ((double) (hist.w - 1) - std::max (0.0, h.delay), l, r); return; }
    // two overlapping grains, each playing at normal speed from where the curve was when it began: the timing bends, the pitch stays
    l = r = 0;
    for (int g = 0; g < 2; ++g) {
        const float ph = wrap01 (grain + .5f * (float) g), w = .5f - .5f * std::cos (kTwoPi * ph); float a, b;
        hist.read ((double) (hist.w - 1) - std::max (0.0, grainDelay[g]), a, b); l += a * w; r += b * w;
    }
}
void WarpEngine::process (const float* p, float gate, const MutationClock& c, float* L, float* R, int n) {
    static const float kLengths[] { 1, 2, 4, 8, 16 };
    const double bps = c.beatsPerSample(); const float beats = kLengths[std::clamp ((int) p[warp::Length], 0, 4)], cellBeats = beats / kWarpCells;
    const double cellSamples = cellBeats / bps, maxDelay = (double) fs * 8.1;
    const int first = std::min ((int) p[warp::LoopStart], kWarpCells - 1), last = std::max ((int) p[warp::LoopEnd], first + 1);
    const bool loop = p[warp::Loop] > .5f, stretch = p[warp::Mode] > .5f, time = p[warp::TimeOn] > .5f, vol = p[warp::VolumeOn] > .5f;
    const float ta = time ? p[warp::TimeAmount] * gate : 0.f, va = vol ? p[warp::VolumeAmount] * gate : 0.f, smooth = p[warp::Smooth];
    const float gs = 1 - std::exp (-1.f / (std::max (.0006f, smooth * .5f) * fs)), grainInc = 1.f / (.07f * fs);
    const float *t0 = p + warp::Time, *t1 = p + warp::TimeEnd, *v0 = p + warp::Volume, *v1 = p + warp::VolumeEnd;
    for (int i = 0; i < n; ++i) {
        hist.push (L[i], R[i]);
        double x = (c.beats + (double) i * bps - (loop ? 0 : origin)) / cellBeats; int k; float f;
        const bool idle = ! loop && (x < 0 || x >= last - first);
        if (idle) { k = -1; f = 0; }
        else { if (loop) { const double span = last - first; x -= std::floor (x / span) * span; } x = std::min (x + first, (double) last - 1e-9); k = (int) x; f = (float) (x - k); }
        const float a = k < 0 ? 0.f : t0[k], b = k < 0 ? 0.f : t1[k];
        const Head now { std::min (maxDelay, (double) lerp (a, b, f) * cellSamples), k < 0 ? 0.0 : (double) (b - a) };
        if (k != lastCell) {                                                          // a jump in the curve: cross-fade from where the old one was heading
            const double was = head.delay + head.slope;
            if (std::fabs (was - now.delay) > 2) { old = { was, head.slope }; fadeLen = fadeLeft = std::max (32.f, std::min (smooth * fs, (float) cellSamples * .8f)); }
            lastCell = k;
        } else if (fadeLeft > 0) old.delay = std::clamp (old.delay + old.slope, 0.0, maxDelay);
        head = now;
        if (stretch) {
            if (grainsFresh) { grainDelay[0] = grainDelay[1] = head.delay; grainsFresh = false; }
            const float before = grain; grain = wrap01 (grain + grainInc);
            if (grain < before) grainDelay[0] = head.delay;
            if (before < .5f && grain >= .5f) grainDelay[1] = head.delay;
        } else grainsFresh = true;
        float l = L[i], r = R[i];
        if (ta > 0) {
            float wl, wr; readAt (head, stretch, wl, wr);
            if (fadeLeft > 0 && ! stretch) { float ol, orr; readAt (old, false, ol, orr); const float g = smoothstep (1 - fadeLeft / fadeLen); wl = lerp (ol, wl, g); wr = lerp (orr, wr, g); }
            l = lerp (l, wl, ta); r = lerp (r, wr, ta);
        }
        if (fadeLeft > 0) fadeLeft -= 1;
        const float g = k < 0 ? 1.f : lerp (v0[k], v1[k], f); gainZ += (g - gainZ) * gs;
        const float vg = 1 - va * (1 - gainZ); L[i] = l * vg; R[i] = r * vg;
        if (i == n - 1) { cell = k < 0 ? -1.f : (float) x; delay = (float) (head.delay / cellSamples); level = gainZ; }
    }
}

// ==================================================================== Random Triggers
double triggerInterval (const float* p) {
    static const double kEvery[] { 1, 4, 8, 16, 32, 8 };
    const int e = (int) p[trig::Every]; return e >= 6 ? std::max (.5, (double) p[trig::Custom]) : kEvery[std::max (0, e)];
}
TriggerEvent triggerEvent (const float* p, int slot, int seed, int64_t k) {
    TriggerEvent e; const double every = triggerInterval (p); const bool random = (int) p[trig::Every] == 5, sync = p[trig::Sync] > .5f; const float wild = p[trig::Randomness];
    e.dice = hash32 ((uint32_t) (seed * 7919 + slot), (uint32_t) k, 0xA5u);
    double shift = random ? hashUni (e.dice, 1) * every * .85 : hashUni (e.dice, 1) * wild * every * .5;
    if (sync) shift = std::floor (shift * 4) / 4;                                     // stays on the sixteenth notes
    double len = p[trig::Duration] * (1 + wild * (hashUni (e.dice, 2) - .5f) * 1.2f);
    if (sync) len = std::max (.125, std::round (len * 8) / 8);
    e.start = (double) k * every + shift; e.length = (float) std::min (len, every * .95);
    e.amount = p[trig::Intensity] * (1 - wild * .5f * hashUni (e.dice, 3));
    e.fires = (k > 0 || random) && k >= 0 && hashUni (e.dice, 0) < p[trig::Probability];
    return e;
}
void TriggerEngine::allocate (float f) { fs = f; hist.alloc ((int) (fs * 6)); reset(); }
void TriggerEngine::reset() { hist.clear(); for (auto& s : slots) s = Slot(); active = 0; }

void TriggerEngine::render (Slot& s, float& l, float& r, float noteHz) {
    const double e = s.age; const float a = s.amount, t = (float) std::min (1.0, e / s.length), dryL = l, dryR = r; const double from = (double) s.from;
    float x = l, y = r;
    const auto window = [this] (double pos, double len) { const float edge = std::min (.0015f * fs, (float) len * .2f); return clampf ((float) std::min (pos, len - pos) / edge, 0, 1); };
    switch (s.kind) {
        case 0: {                                                                     // Glitch: thirty-seconds that repeat, turn back or run fast
            const double len = s.spb * .125; const int64_t q = (int64_t) (e / len); const double in = e - (double) q * len; const uint32_t d = hash32 (s.dice, (uint32_t) q, 3); const float pick = hashUni (d, 0);
            const double base = from + (double) q * len;
            const double back = len * (1 + std::floor (hashUni (d, 1) * 3));
            if (pick < .25f) break;
            hist.read (pick < .5f ? base - back + in : pick < .72f ? base - in : pick < .88f ? base - back + std::fmod (in, len * .25) : base - len + in * 1.5, x, y);
            const float w = window (in, len); x *= w; y *= w; break;
        }
        case 1: { const double len = s.spb * (a > .75f ? .125 : a > .4f ? .25 : .5), in = std::fmod (e, len); hist.read (from + in, x, y); if (e > len) { const float w = window (in, len); x *= w; y *= w; } break; }   // Stutter
        case 2: hist.read (from - e, x, y); break;                                    // Reverse
        case 3: hist.read (from + e - e * e / (2 * s.length), x, y); { const float g = 1 - smoothstep ((t - .8f) / .2f); x *= g; y *= g; } break;   // Tape stop
        case 4: hist.read (from + e * .5, x, y); break;                               // Half speed
        case 5: { const double depth = s.spb * (.12 + .5 * a), turns = 2 + std::floor (hashUni (s.dice, 5) * 3); hist.read (from + e - depth * (.5 - .5 * std::cos (kTwoPi * turns * t)), x, y); break; }   // Scratch
        case 6: {                                                                     // Filter sweep
            const bool up = hashUni (s.dice, 5) < .5f; const float u = up ? t : 1 - t, hz = 180 * std::exp2 (u * 5.6f); Svf::Coef k; k.set (svfG (hz, fs), lerp (.7f, .1f, a));
            float lp, bp; s.svf[0].run (k, l, lp, bp); x = lp + bp * .5f; s.svf[1].run (k, r, lp, bp); y = lp + bp * .5f; x = tanhf_ (x); y = tanhf_ (y); break;
        }
        case 7: { const float g = 1 + 26 * a * a + 3 * a, m = 1 / std::pow (g, .6f); x = tanhf_ (l * g) * m; y = tanhf_ (r * g) * m; x = lerp (x, sin01 (x * .7f), a * .5f); y = lerp (y, sin01 (y * .7f), a * .5f); break; }   // Distortion burst
        case 8: {                                                                     // Pitch shift, two crossing taps
            static const float kSteps[] { -12, 12, -7, 7, -5, 5, 3, -24 }; const float st = kSteps[(int) (hashUni (s.dice, 5) * 8) & 7] * (a > .5f ? 1.f : .5f), rate = std::exp2 (st / 12); const double span = .055 * fs;
            s.phase = wrap01 (s.phase + (1 - rate) / (float) span); x = y = 0;
            for (int g = 0; g < 2; ++g) { const float ph = wrap01 (s.phase + .5f * (float) g), w = .5f - .5f * std::cos (kTwoPi * ph); float p0, p1; hist.read ((double) (hist.w - 1) - (double) ph * span, p0, p1); x += p0 * w; y += p1 * w; }
            break;
        }
        case 9: { const double len = s.spb * (hashUni (s.dice, 5) < .5f ? .25 : .125), in = std::fmod (e, len) / len; const float g = 1 - a * smoothstep (((float) in - .5f) / .06f) * (1 - smoothstep (((float) in - .95f) / .05f)); x *= g; y *= g; break; }   // Gate
        case 10: s.hold += lerp (.5f, 2200.f / fs, std::sqrt (a)); if (s.hold >= 1) { s.hold -= 1; s.held[0] = std::round (l * 24) / 24; s.held[1] = std::round (r * 24) / 24; } x = s.held[0]; y = s.held[1]; break;   // Crush
        default: { static const float kRatio[] { .5f, 1.41f, 2.76f, 3.5f }; s.phase = wrap01 (s.phase + noteHz * kRatio[(int) (hashUni (s.dice, 5) * 4) & 3] / fs); const float m = sin01 (s.phase) * 1.5f; x = l * m; y = r * m; break; }   // Ring
    }
    const bool timed = s.kind <= 5, partial = s.kind != 9 && s.kind != 7;
    const float wet = s.fade * (timed ? std::min (1.f, .35f + a) : partial ? .25f + .75f * a : 1.f);
    l = lerp (dryL, x, wet); r = lerp (dryR, y, wet);
}

void TriggerEngine::process (const float* p, float gate, const MutationClock& c, float* L, float* R, int n) {
    const int seed = (int) p[trig::Seed]; active = 0; bool any = false;
    for (int s = 0; s < kNumTriggers; ++s) {
        auto& z = slots[s]; const float* q = p + trig::Slots + s * trig::Count; const bool on = q[trig::On] > .5f && gate > 0, sync = q[trig::Sync] > .5f;
        const double now = sync ? c.beats : c.secs * 2;                               // free slots count at a steady 120
        bool inside = false;
        if (on) {
            const int64_t k = (int64_t) std::floor (now / triggerInterval (q));
            for (int64_t j = k; j >= k - 1 && j >= 0 && ! inside; --j) {
                const auto e = triggerEvent (q, s, seed, j); if (! e.fires || now < e.start || now >= e.start + e.length) continue;
                inside = true;
                if (z.key != j || (! z.on && z.fade <= 0)) {
                    const double spb = sync ? 1 / c.beatsPerSample() : .5 * fs;
                    if (z.fade <= 0) { z = Slot(); }
                    z.key = j; z.from = hist.w; z.age = 0; z.spb = spb; z.length = std::max (64.0, e.length * spb); z.amount = e.amount; z.kind = (int) q[trig::Effect]; z.dice = e.dice;
                }
            }
        }
        z.on = inside; if (inside) active |= 1 << s; any = any || inside || z.fade > 0;
    }
    const float up = 1 / (.003f * fs), down = 1 / (.008f * fs);
    for (int i = 0; i < n; ++i) {
        hist.push (L[i], R[i]);
        if (! any) continue;
        for (auto& z : slots) {
            z.fade = clampf (z.fade + (z.on ? up : -down), 0, 1); if (z.fade <= 0) continue;
            render (z, L[i], R[i], c.noteHz); z.age += 1;
        }
    }
}

} // namespace singular

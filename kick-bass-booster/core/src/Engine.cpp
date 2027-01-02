#include "kbb/Engine.h"
#include "Dsp.h"
#include "Mix.h"
#include "Shape.h"
#include "Space.h"
#include <mutex>

namespace kbb {

/** Controls that go to the sound of a bus and move while it plays: each one is smoothed. */
static constexpr int kLive[] { B_NOTCH, B_NFREQ, B_DC, B_COMB, B_CTUNE, B_VOWEL, B_VPOS, B_GRAIN, B_GSIZE, B_GPITCH, K_BODY, K_BRIGHT, K_SAT, K_CLIP, K_HARD, K_FOLD, K_HIGHPASS, K_RES, K_FENV, K_WARM, K_AGGR, K_WEIGHT, K_TRANS, K_POLARITY, K_WIDTH,
    B_FDRIVE, B_OSC, B_SUB, B_BODY, B_PUNCH, B_BRIGHT, B_WARM, B_AGGR, B_SAT, B_CLIP, B_HARD, B_FOLD, B_CRUSH, B_MULTI, B_WIDTH, B_PAN, B_MONO, B_POLARITY,
    M_KLOW, M_KMID, M_KFREQ, M_KHIGH, M_KMUTE, M_BLOW, M_BMID, M_BFREQ, M_BHIGH, M_BMUTE, M_DMUTE, M_LOW, M_MID, M_FREQ, M_HIGH, M_TRANS, M_SAT, M_CLIP };

struct Engine::Impl {
    static constexpr int kChunk = 32;                                   // host samples computed at a time
    float knobs[P_COUNT] {}, p[P_COUNT] {}, before[P_COUNT] {};              // as set from outside; as heard now, with the motions of the loop and the look of each note; for the bass note that fades out
    struct Own { std::array<std::pair<int, float>, Look::kMost> values {}; int count = 0; } own[2]; double place = -1; bool muted[3] {}; int lane = -1; std::array<DrumVoice, 8> drums; int drumNow = 0; Smooth drumGain; Drive drumDirt; std::array<float, 2 * Decimator::kDelay> drumLate {}; int drumAt = 0; int hurry = 0; double rate = 48000; float fast = 192000;
    KickVoice kicks[2]; BassVoice basses[2]; int kickNow = 0, bassNow = 0, held = -1; unsigned notes = 0; double lfo = 0;
    Decimator kickDown, bassDown; Svf kickTone, kickCut; std::array<Smooth, P_COUNT> live {}; int tick = 0; float kickAir = 0, bassAir = 0;
    Dirt kickDirt, bassDirt; Tone kickShape, bassShape; Split kickLow1, bassLow1, roomSmooth, still; Svf hollow; Space space; Turn turn; Limiter limiter; Smooth crossover, boost, phase, push, limitOn; Smooth kickDrive, kickOpen, kickGain, bassDrive, bassGain, cutoff, resonance, master, bend;
    ThreeBand kickEq[2], bassEq[2], masterEq[2]; Transient hits; Bend warmth[2], roundOff[2]; float power[3] {}, slowly = 0; std::array<std::atomic<float>, kRecent> heard {}; std::atomic<unsigned> heardAt { 0 };
    Sequencer groove; std::array<GrooveEvent, Sequencer::kMax> events {};
    double bpm = 145, quarters = 0, ownClock = 0; bool hostPlaying = false; std::atomic<bool> wantPreview { false }; bool wasRolling = false;
    std::atomic<float> meter[kMeters] {};
    std::atomic<const Sample*> wanted[2] {}, settled[2] {}; const Sample* sound[2] {}; std::mutex shelf; std::vector<SamplePtr> kept[2]; std::atomic<const Pattern*> wantedLoop[kSlots] {}, settledLoop[kSlots] {}; const Pattern* loops[kSlots] {}; std::vector<PatternPtr> keptLoops[kSlots]; std::atomic<const Scene*> wantedScene { &Scene::standard() }, settledScene { nullptr }; const Scene* scene = &Scene::standard(); std::vector<ScenePtr> keptScenes; double sweepAt = 0; Smooth sweep;     // the audio thread only reads `wanted` and writes `settled`

    void changeSamples() {
        if (const auto* s = wantedScene.load (std::memory_order_acquire); s != scene) { scene = s; targets(); } settledScene.store (scene, std::memory_order_release);
        for (int k = 0; k < kSlots; ++k) { loops[k] = wantedLoop[k].load (std::memory_order_acquire); settledLoop[k].store (loops[k], std::memory_order_release); }
        for (int k = 0; k < 2; ++k) {
            const auto* s = wanted[k].load (std::memory_order_acquire);
            if (s != sound[k]) { sound[k] = s; if (k == 0) for (auto& v : kicks) { if (v.source()) v.stop(); } else for (auto& v : basses) if (v.source()) v.stop(); }
            const Sample* a = k == 0 ? kicks[0].source() : basses[0].source(); const Sample* b = k == 0 ? kicks[1].source() : basses[1].source();
            if ((a == nullptr || a == s) && (b == nullptr || b == s)) settled[k].store (s, std::memory_order_release);
        }
    }

    const Pattern& loop() const { const auto* l = loops[(size_t) knobs[G_SLOT]]; return l != nullptr && knobs[G_GROOVE] > 0 ? *l : Pattern::basic ((int) knobs[G_GROOVE]); }
    /** What each control is at this moment: the look of the note, or else the motion of the loop, or else the knob. */
    void targets() {
        std::copy_n (knobs, P_COUNT, p); if (place >= 0) for (const auto& m : loop().motions) if (const float v = Pattern::valueAt (m, place); v >= 0) p[m.param] = toReal (m.param, v);
        scene->apply (p);
        for (const auto& o : own) for (int i = 0; i < o.count; ++i) p[o.values[(size_t) i].first] = o.values[(size_t) i].second;
        drumGain.goal = dbToGain (p[D_LEVEL]); drumDirt.set (p[D_DRIVE]); kickDrive.goal = p[K_DRIVE]; kickOpen.goal = std::log2 (p[K_LOWPASS]); kickGain.goal = dbToGain (p[K_LEVEL]);
        bassDrive.goal = p[B_DRIVE]; bassGain.goal = dbToGain (p[B_LEVEL]); cutoff.goal = std::log2 (p[B_CUTOFF]); resonance.goal = p[B_RES]; master.goal = dbToGain (p[M_LEVEL]);
        crossover.goal = std::log2 (p[X_FREQ]); boost.goal = p[X_BOOST]; phase.goal = p[X_PHASE]; push.goal = dbToGain (12 * p[M_LIMIT]); limitOn.goal = p[M_LIMIT] > 0 ? 1.f : 0.f; for (int i : kLive) live[(size_t) i].goal = p[i];
    }

    void wear (int lane, const Pattern* from, int look) {               // copied, since the loop may be replaced while the note sounds
        auto& o = own[lane]; const int had = o.count; o.count = 0; if (from != nullptr && look > 0) for (auto v : from->looks[(size_t) look - 1].values) o.values[(size_t) o.count++] = v;
        if (had > 0 || o.count > 0) { targets(); hurry = (int) (rate * .005); }
    }
    void hitKick (float velocity, float semitones) {
        kicks[kickNow].stop(); kickNow ^= 1; kicks[kickNow].start (KickShape::from (p, velocity, semitones), sound[kickSample], fast);
    }
    void hitBass (float note, float velocity, float seconds = 0) {
        space.strike();
        const float from = basses[bassNow].active() ? basses[bassNow].pitch() : note; basses[bassNow].stop(); bassNow ^= 1; basses[bassNow].start (note, from, velocity, notes++, p, sound[bassSample], fast, seconds);
    }
    void hitDrum (DrumKind kind, float semitones, float velocity, float seconds) {
        for (auto& d : drums) if (d.active() && d.kind() == kind) d.stop();          // one skin of each: a roll does not pile up
        size_t free = 0; for (size_t i = 0; i < drums.size(); ++i) { const size_t k = ((size_t) drumNow + 1 + i) % drums.size(); if (i == 0 || ! drums[k].active()) { free = k; if (! drums[k].active()) break; } }
        drumNow = (int) free; drums[free].start (kind, semitones + p[D_TUNE], velocity, seconds, p[D_DECAY], (float) rate);
    }
    float at (int i) const { return live[(size_t) i].now; }
    void shape() {                                                      // the settings of the filters follow the knobs every 16 samples
        kickShape.tune ({ 2.8f * p[K_END], at (K_BODY), 1.05f * p[K_END], at (K_WEIGHT), at (K_WARM), at (K_BRIGHT), at (K_WIDTH), 0, 250 }); bassShape.tune ({ 150, at (B_BODY), 50, 0, at (B_WARM), at (B_BRIGHT), at (B_WIDTH), at (B_PAN), at (B_MONO) });
        kickCut.high (at (K_HIGHPASS), (float) rate, 1.4142f);
        kickDirt.fold = at (K_FOLD); kickDirt.sat = at (K_SAT); kickDirt.clip = at (K_CLIP); kickDirt.hard = at (K_HARD); kickDirt.aggression = at (K_AGGR);
        bassDirt.fold = at (B_FOLD); bassDirt.sat = at (B_SAT); bassDirt.clip = at (B_CLIP); bassDirt.hard = at (B_HARD); bassDirt.aggression = at (B_AGGR); bassDirt.crush = at (B_CRUSH); bassDirt.multi = at (B_MULTI);
        { const float sway = at (B_MOVE) * std::sin (kTwoPi * (float) lfo); space.tune ({ at (B_COMB), at (B_CTUNE) * std::exp2 (sway * .25f), at (B_VOWEL), at (B_VPOS) + .4f * sway, at (B_GRAIN), at (B_GSIZE), at (B_GPITCH), noteToHz (basses[bassNow].pitch() + p[B_PITCH] + p[B_FINE] / 100) }); }
        hollow.band (std::clamp (at (B_NFREQ) * std::exp2 (at (B_MOVE) * std::sin (kTwoPi * (float) lfo) * 1.5f), 40.f, 12000.f), (float) rate, .7f);        // Movement sweeps the notch as it does the filter
    }
    void equalise() {
        for (auto& q : kickEq) q.tune ((float) rate, 90, at (M_KLOW), at (M_KFREQ), at (M_KMID), 5000, at (M_KHIGH));
        for (auto& q : bassEq) q.tune ((float) rate, 90, at (M_BLOW), at (M_BFREQ), at (M_BMID), 4000, at (M_BHIGH));
        for (auto& q : masterEq) q.tune ((float) rate, 80, at (M_LOW), at (M_FREQ), at (M_MID), 8000, at (M_HIGH));
    }
    void endBass() { if (basses[bassNow].active()) basses[bassNow].release(); }

    void render (float* L, float* R, int n) {
        std::array<float, kOversample> k {}, b {}; const double sweepStep = filterTurns ((int) p[B_FSYNC]) * bpm / 60 / rate; const bool sweeping = p[B_FLFO] > 0 || sweep.now != 0; float topKick = 0, topBass = 0, topOut = 0, cut = 0, topL = 0, topR = 0, hot = 0; unsigned spot = heardAt.load (std::memory_order_relaxed); const double lfoStep = p[B_MRATE] / rate;
        for (int i = 0; i < n; ++i) {
            if (hurry > 0) {                                            // a note with its own sound has it from its first millisecond; the note before is fading out meanwhile
                --hurry; for (int more = 0; more < 6; ++more) { for (int l : kLive) live[(size_t) l].next(); for (auto* s : { &kickDrive, &kickOpen, &kickGain, &bassDrive, &bassGain, &cutoff, &resonance }) s->next(); }
            }
            for (int l : kLive) live[(size_t) l].next();
            if ((tick++ & 15) == 0) { shape(); equalise(); }
            const float low = kickOpen.next(), open = std::clamp ((low - 14.f) / .28f, 0.f, 1.f), age = kicks[kickNow].age();
            if (sweeping) { sweep.goal = p[B_FLFO] * filterLfo ((int) p[B_FSHAPE], sweepAt); sweep.next(); } sweepAt += sweepStep;
            const BassMotion motion { std::exp2 (cutoff.next()), resonance.next(), bend.next(), std::sin (kTwoPi * (float) lfo), at (B_FDRIVE), at (B_OSC), at (B_SUB), sweep.now }; lfo += lfoStep; lfo -= std::floor (lfo);
            const float kg = (muted[0] ? 0 : kickGain.next()) * (1 - 2 * at (K_POLARITY)), bg = (muted[1] ? 0 : bassGain.next()) * (1 - 2 * at (B_POLARITY)); kickDirt.drive.set (kickDrive.next()); bassDirt.drive.set (bassDrive.next());
            const float swing = at (K_FENV) > 0 ? at (K_FENV) * std::exp (-3000 * std::min (1.f, age) / p[K_FTIME]) : 0.f; kickTone.low (std::min (20000.f, std::exp2 (low + swing)), fast, 1.4142f * (1 - .92f * at (K_RES)));
            for (int o = 0; o < kOversample; ++o) {
                const float hit = kicks[0].next() + kicks[1].next(), x = kickDirt.process (hit) + kicks[0].clean() + kicks[1].clean(), toned = kickTone.process (x);
                k[(size_t) o] = (toned + open * (x - toned)) * kg;         // above 16 kHz the filter fades out, and is gone at its maximum
                float y = 0; for (int v = 0; v < 2; ++v) if (basses[v].active()) y += basses[v].next (v == bassNow ? p : before, motion);
                b[(size_t) o] = bassDirt.process (y) * bg;
            }
            // the first milliseconds of a note, louder or softer; the gain never jumps
            kickAir += .06f * (std::exp (-std::min (1.f, age) / .012f) - kickAir); bassAir += .06f * (std::exp (-std::min (1.f, basses[bassNow].age()) / .014f) - bassAir);
            float kickSide = 0, bassSide = 0, kick = kickDown.process (k.data()); const float tone = kickCut.process (kick); kick += std::clamp ((std::log2 (at (K_HIGHPASS)) - 4.33f) * 5, 0.f, 1.f) * (tone - kick);
            const float trans = at (K_TRANS); kick = kickShape.process (kick * (1 + kickAir * (trans > 0 ? 1.4f : .85f) * trans), kickSide);
            const float amount = boost.next(); turn.set (phase.next(), (float) rate); float dry = bassDown.process (b.data()); dry -= at (B_NOTCH) * hollow.process (dry); if (space.active()) dry = space.process (dry); dry -= at (B_DC) * still.low (dry);
            float bass = bassShape.process (turn.process (dry) * (1 + 1.4f * bassAir * at (B_PUNCH)), bassSide);
            kick = kickEq[0].process (kick) * (1 - at (M_KMUTE)); kickSide = kickEq[1].process (kickSide) * (1 - at (M_KMUTE)); bass = bassEq[0].process (bass) * (1 - at (M_BMUTE)); bassSide = bassEq[1].process (bassSide) * (1 - at (M_BMUTE));
            // Booster: under the crossover the bass steps back while the kick sounds, and the low end comes up by as much as 6 dB, bent softly so that it does not run away
            const float hzSplit = std::exp2 (crossover.next()); kickLow1.tune (hzSplit, (float) rate); bassLow1.tune (hzSplit, (float) rate);
            const float room = std::min (1.f, roomSmooth.low (std::max (kicks[0].loudness(), kicks[1].loudness()))), kickLow = kickLow1.low (kick), bassLow = bassLow1.low (bass);
            bass -= amount * room * bassLow; const float under = kickLow + bassLow * (1 - amount * room), lift = amount * .7f * std::tanh (under * 1.4f);
            float drum = 0, drumSide = 0; for (auto& d : drums) if (d.active()) { const float x = d.next(); drum += x; drumSide += x * d.side(); }
            { const float dg = muted[2] ? 0 : drumGain.next(), bent = drumDirt.process (drum) * dg, wide = drumSide * dg; auto* late = drumLate.data() + 2 * drumAt; drum = late[0]; drumSide = late[1]; late[0] = bent; late[1] = wide; drumAt = drumAt + 1 == Decimator::kDelay ? 0 : drumAt + 1; drum *= 1 - at (M_DMUTE); drumSide *= 1 - at (M_DMUTE); }      // as late as the filters make kick and bass
            const float on = limitOn.next(), gain = master.next(), mid = kick + bass + lift + drum, side = kickSide + bassSide + drumSide; float l = masterEq[0].process (mid + side), r = masterEq[1].process (mid - side);
            const float hit = hits.gain (std::max (std::abs (l), std::abs (r)), at (M_TRANS)), sat = at (M_SAT), round = at (M_CLIP); l = roundOff[0].clip (warmth[0].saturate (l * hit, sat), round) * gain; r = roundOff[1].clip (warmth[1].saturate (r * hit, sat), round) * gain;
            limiter.process (l, r, push.next(), on); hot = std::max ({ hot, std::abs (l), std::abs (r) }); L[i] = l = safety (l); R[i] = r = safety (r);
            heard[spot++ % kRecent].store (.5f * (l + r), std::memory_order_relaxed); topL = std::max (topL, std::abs (l)); topR = std::max (topR, std::abs (r)); power[0] += slowly * (kick * kick - power[0]) + kHush; power[1] += slowly * (bass * bass - power[1]) + kHush; power[2] += slowly * (.5f * (l * l + r * r) - power[2]) + kHush;
            topKick = std::max (topKick, std::abs (kick)); topBass = std::max (topBass, std::abs (bass)); topOut = std::max ({ topOut, std::abs (l), std::abs (r) });
            cut = std::max (cut, on * limiter.cut());
        }
        for (auto [m, v] : { std::pair { kickPeak, topKick }, { bassPeak, topBass }, { outPeak, topOut }, { limiting, cut }, { leftPeak, topL }, { rightPeak, topR }, { hottest, hot } }) if (v > meter[m].load (std::memory_order_relaxed)) meter[m].store (v, std::memory_order_relaxed);
        heardAt.store (spot, std::memory_order_release); for (int m = 0; m < 3; ++m) meter[kickRms + m].store (std::sqrt (std::max (0.f, power[m])), std::memory_order_relaxed);
    }
};

Engine::Engine() : impl (std::make_unique<Impl>()) { for (int i = 0; i < P_COUNT; ++i) impl->knobs[i] = impl->p[i] = paramTable()[(size_t) i].def; BassVoice::warmUp(); Pattern::basic (0); prepare (48000); }
Engine::~Engine() = default;
int Engine::latency (double sr) { return Decimator::kDelay + Limiter::latency (sr); }

void Engine::prepare (double sr) {
    auto& e = *impl; e.rate = sr; e.fast = (float) (sr * kOversample);
    for (auto* s : { &e.drumGain, &e.kickDrive, &e.kickGain, &e.bassDrive, &e.bassGain, &e.kickOpen, &e.cutoff, &e.resonance, &e.bend, &e.master, &e.crossover, &e.boost, &e.phase, &e.push, &e.limitOn }) s->prepare ((float) sr, .005f);
    e.targets(); for (auto* s : { &e.drumGain, &e.kickDrive, &e.kickGain, &e.bassDrive, &e.bassGain, &e.kickOpen, &e.cutoff, &e.resonance, &e.master, &e.crossover, &e.boost, &e.phase, &e.push, &e.limitOn }) s->jump (s->goal);
    for (int i : kLive) { auto& s = e.live[(size_t) i]; s.prepare ((float) sr, .005f); s.jump (s.goal); }
    for (auto* d : { &e.kickDirt, &e.bassDirt }) d->prepare (e.fast);
    for (auto* t : { &e.kickShape, &e.bassShape }) t->prepare ((float) sr);
    for (auto* q : { e.kickEq, e.bassEq, e.masterEq }) for (int k = 0; k < 2; ++k) q[k].reset();
    e.hits.prepare ((float) sr); for (int k = 0; k < 2; ++k) { e.warmth[k].reset(); e.roundOff[k].reset(); } std::fill (e.power, e.power + 3, 0.f); e.sweep.prepare ((float) sr, .0008f); e.sweep.jump (0); e.sweepAt = 0; e.slowly = 1 - std::exp (-1 / (float) (sr * .3));
    for (auto& x : e.heard) x.store (0, std::memory_order_relaxed);
    e.kickCut.reset(); e.tick = 0; e.notes = 0; e.lfo = 0; e.kickAir = e.bassAir = 0;
    e.bend.jump (0); e.kickDown.reset(); e.bassDown.reset(); e.kickTone.reset(); e.limiter.prepare (sr); e.roomSmooth.tune (80, (float) sr); e.still.tune (8, (float) sr); e.still.z = 0; e.hollow.reset(); e.space.prepare ((float) sr); for (auto* s : { &e.kickLow1, &e.bassLow1, &e.roomSmooth, &e.turn.split }) s->z = 0; e.groove.reset(); e.ownClock = 0; panic();
}
void Engine::panic() {
    auto& e = *impl; for (auto& k : e.kicks) k = {}; for (auto& b : e.basses) b.reset(); for (auto& d : e.drums) d.reset(); e.drumLate.fill (0);
    e.changeSamples();
}
void Engine::setParam (int i, float v) { if (i >= 0 && i < P_COUNT) { impl->knobs[i] = sanitise (i, v); impl->targets(); } }
void Engine::loadState (const float* v) { for (int i = 0; i < P_COUNT; ++i) impl->knobs[i] = sanitise (i, v[i]); impl->targets(); }
float Engine::param (int i) const { return impl->knobs[i]; }

void Engine::only (int lane) { impl->lane = lane; }
void Engine::noteOn (int note, float velocity) {
    if (velocity <= 0) { noteOff (note); return; }
    if (impl->lane < 0 ? note >= kKickFrom : impl->lane == 0) { impl->wear (0, nullptr, 0); impl->hitKick (velocity, (float) (note - kKickFrom)); } else { std::copy_n (impl->p, P_COUNT, impl->before); impl->wear (1, nullptr, 0); if (! impl->wasRolling) impl->sweepAt = 0; impl->hitBass ((float) note, velocity); impl->held = note; }
}
void Engine::noteOff (int note) { if (note == impl->held) { impl->endBass(); impl->held = -1; } }
void Engine::bend (float semitones) { impl->bend.goal = semitones; }
void Engine::releaseAll() { impl->endBass(); impl->held = -1; }
void Engine::mute (bool kick, bool bass, bool drums) { impl->muted[0] = kick; impl->muted[1] = bass; impl->muted[2] = drums; }
void Engine::setPattern (PatternPtr p, int slot) {
    if (slot < 0 || slot >= kSlots) return;
    auto& e = *impl; const std::lock_guard hold (e.shelf); auto& wanted = e.wantedLoop[slot]; auto& kept = e.keptLoops[slot]; const auto* now = wanted.load(); if (e.settledLoop[slot].load (std::memory_order_acquire) == now) std::erase_if (kept, [now] (const PatternPtr& k) { return k.get() != now; });
    wanted.store (p.get(), std::memory_order_release); if (p) kept.push_back (std::move (p));
}
void Engine::setScene (ScenePtr s) {
    auto& e = *impl; const std::lock_guard hold (e.shelf); const auto* now = e.wantedScene.load(); if (e.settledScene.load (std::memory_order_acquire) == now) std::erase_if (e.keptScenes, [now] (const ScenePtr& k) { return k.get() != now; });
    e.wantedScene.store (s ? s.get() : &Scene::standard(), std::memory_order_release); if (s) e.keptScenes.push_back (std::move (s));
}
void Engine::transport (double bpm, double quarters, bool playing) { if (bpm > 1 && bpm < 2000) impl->bpm = bpm; impl->quarters = quarters; impl->hostPlaying = playing && std::isfinite (quarters); }
void Engine::preview (bool on) { impl->wantPreview = on; }
bool Engine::previewing() const { return impl->wantPreview; }
void Engine::setSample (Slot slot, SamplePtr s) {
    auto& e = *impl; const std::lock_guard hold (e.shelf); auto& kept = e.kept[slot]; const auto* now = e.wanted[slot].load();
    if (e.settled[slot].load (std::memory_order_acquire) == now) std::erase_if (kept, [now] (const SamplePtr& p) { return p.get() != now; });       // nothing older sounds any more
    e.wanted[slot].store (s.get(), std::memory_order_release); if (s) kept.push_back (std::move (s));
}

void Engine::render (float* L, float* R, int total) {
    auto& e = *impl; e.changeSamples(); const double perSample = e.bpm / 60 / e.rate; const bool own = ! e.hostPlaying && e.wantPreview, rolling = own || e.hostPlaying;
    if (! rolling && e.wasRolling) { e.groove.reset(); for (auto& d : e.drums) if (d.kind() == DrumKind::riser) d.stop(); if (e.held < 0) e.endBass(); e.place = -1; e.own[0].count = e.own[1].count = 0; e.targets(); }
    if (own && ! e.wasRolling) e.ownClock = 0;
    e.wasRolling = rolling;
    for (int done = 0; done < total;) {
        const int n = std::min (Impl::kChunk, total - done); int count = 0; const double at = own ? e.ownClock : e.quarters;
        const auto& loop = e.loop(); if (rolling) { const double turn = loop.ticks(), tick = at * Pattern::kBeat, was = e.place; e.place = tick - std::floor (tick / turn) * turn; if (! loop.motions.empty()) e.targets(); else if (was < 0) e.targets(); }
        if (rolling) count = e.groove.run (loop, { e.p[G_GATE], e.p[G_SWING], e.p[G_HUMAN], e.rate, e.p[G_FILL] }, at, perSample, n, e.events);
        if (rolling) e.sweepAt = at * filterTurns ((int) e.p[B_FSYNC]);       // in step with the song, wherever it starts
        int pos = 0;
        for (int i = 0; i < count; ++i) {
            const auto& ev = e.events[(size_t) i];
            if (e.lane >= 0 && (e.lane == 0) != (ev.kind == GrooveEvent::kick || ev.kind == GrooveEvent::drum)) continue;
            if (ev.offset > pos) { e.render (L + done + pos, R + done + pos, ev.offset - pos); pos = ev.offset; }
            if (ev.kind == GrooveEvent::drum) e.hitDrum ((DrumKind) ev.drumKind, (float) ev.pitch, ev.velocity, (float) (ev.length * 60 / e.bpm));
            else if (ev.kind == GrooveEvent::kick) { e.wear (0, &loop, ev.look); e.hitKick (ev.velocity, 0); }
            else if (e.held < 0) { if (ev.kind == GrooveEvent::bass) { std::copy_n (e.p, P_COUNT, e.before); e.wear (1, &loop, ev.look); e.hitBass (e.p[B_ROOT] + (float) ev.pitch, ev.velocity, (float) (ev.length * 60 / e.bpm)); } else e.endBass(); }      // a key held on the keyboard takes the bass over
        }
        if (n > pos) e.render (L + done + pos, R + done + pos, n - pos);
        done += n; if (own) e.ownClock += perSample * n; else e.quarters += perSample * n;
    }
    e.meter[position] = rolling ? (float) std::fmod (own ? e.ownClock : e.quarters, 4096.0) : -1.f; e.meter[Engine::rolling] = rolling ? 1.f : 0.f;
}
void Engine::meters (float* out) {
    for (int i = 0; i < kMeters; ++i) out[i] = i <= limiting || (i >= leftPeak && i <= hottest) ? impl->meter[i].exchange (0, std::memory_order_relaxed) : impl->meter[i].load (std::memory_order_relaxed);
}

void Engine::recent (float* out, int n) const { const unsigned end = impl->heardAt.load (std::memory_order_acquire); n = std::min (n, kRecent); for (int i = 0; i < n; ++i) out[i] = impl->heard[(end - (unsigned) n + (unsigned) i) % kRecent].load (std::memory_order_relaxed); }

Export renderLoop (const float* params, double bpm, double sr, Export::What what, PatternPtr pattern, SamplePtr kickSample, SamplePtr bassSample, int lane) {
    Engine e; e.only (lane); e.loadState (params); e.setSample (Engine::kickSample, std::move (kickSample)); e.setSample (Engine::bassSample, std::move (bassSample)); const int bars = pattern ? pattern->bars : 1; e.setPattern (std::move (pattern));
    e.setParam (G_SLOT, 0); e.mute (what == Export::bass, what == Export::kick, what != Export::full);
    e.prepare (sr); const double exact = bars * 4 * 60 / bpm * sr; const auto n = (int) std::lround (exact); const int skip = n + Engine::latency (sr);       // the first turn is only there for what it leaves ringing
    Export x; x.left.resize ((size_t) (skip + n)); x.right.resize (x.left.size()); e.transport (bpm, 0, true); e.render (x.left.data(), x.right.data(), skip + n);
    for (auto* c : { &x.left, &x.right }) c->erase (c->begin(), c->begin() + skip);
    return x;
}

// ---------------------------------------------------------------- pictures for the interface
static void analyse (Preview& p, const std::vector<float>& x, double rate) {
    // one narrow measure per musical step; the window is long enough for low notes, and shorter higher up
    float top = 1e-9f, best = 0;
    for (int b = 0; b < Preview::kBands; ++b) {
        const double hz = 20 * std::pow (1000.0, b / (Preview::kBands - 1.0)); const int n = (int) std::min<double> ((double) x.size(), std::max (512.0, rate * 24 / hz)); double re = 0, im = 0, weight = 0;
        const double w = 2 * std::numbers::pi * hz / rate, cw = std::cos (w), sw = std::sin (w); double c = 1, s = 0;
        for (int i = 0; i < n; ++i) { const double u = .5 + .5 * std::cos (std::numbers::pi * i / n); re += x[(size_t) i] * u * c; im += x[(size_t) i] * u * s; weight += u; const double t = c * cw - s * sw; s = s * cw + c * sw; c = t; }
        const float m = (float) (std::sqrt (re * re + im * im) / std::sqrt (weight)); p.spectrum[(size_t) b] = m; if (m > top) { top = m; best = (float) hz; }
    }
    for (auto& m : p.spectrum) m = std::max (-72.f, 20 * std::log10 (m / top + 1e-9f));
    p.strongest = best;
}
static Preview draw (const float* params, int note, double seconds, double hold, Engine::Slot slot, SamplePtr sound) {
    constexpr double rate = 48000; Engine e; e.setSample (slot, std::move (sound)); e.loadState (params); e.setParam (G_GROOVE, 0); for (int i : { M_LEVEL, M_LIMIT, X_BOOST, M_KMUTE, M_BMUTE, M_LOW, M_MID, M_HIGH, M_TRANS, M_SAT, M_CLIP }) e.setParam (i, 0); e.prepare (rate); std::vector<float> l, r;
    const int n = (int) (seconds * rate), skip = Engine::latency (rate); l.resize ((size_t) (n + skip)); r.resize (l.size());
    e.noteOn (note, 1); const int off = std::min (n + skip, (int) (hold * rate)); e.render (l.data(), r.data(), off); e.noteOff (note); e.render (l.data() + off, r.data() + off, n + skip - off);
    Preview p; p.seconds = (float) seconds; l.erase (l.begin(), l.begin() + skip);
    for (int i = 0; i < Preview::kPoints; ++i) {                                         // the loudest sample of each slice, so that no peak disappears
        const int a = (int) ((long long) i * n / Preview::kPoints), b = std::max (a + 1, (int) ((long long) (i + 1) * n / Preview::kPoints)); float v = 0;
        for (int k = a; k < b; ++k) if (std::abs (l[(size_t) k]) > std::abs (v)) v = l[(size_t) k];
        p.wave[(size_t) i] = v;
    }
    analyse (p, l, rate); return p;
}
Preview previewKick (const float* params, SamplePtr sound) {
    const auto s = KickShape::from (params, 1, 0); double length = s.synth > 0 || ! sound ? s.length() : 0; if (sound && s.layer > 0) length = std::max (length, SamplePlayer::seconds (*sound, s.first, s.last, s.tune, s.stretch));
    auto p = draw (params, Engine::kKickFrom, std::clamp (length * 1.05, .05, 3.), 10, Engine::kickSample, std::move (sound));
    for (int i = 0; i < Preview::kPoints; ++i) { const float t = p.seconds * (float) i / Preview::kPoints; p.pitch[(size_t) i] = s.pitchAt (t); p.amp[(size_t) i] = s.ampAt (t); }
    return p;
}
Preview previewBass (const float* params, double bpm, SamplePtr sound) {
    double length = .25; for (const auto& n : Pattern::basic ((int) params[G_GROOVE]).notes) if (n.lane == Note::bass) length = n.length / (double) Pattern::kBeat;
    const double hold = length * params[G_GATE] * 60 / bpm; auto p = draw (params, (int) params[B_ROOT], std::max (.12, hold * 1.25), hold, Engine::bassSample, std::move (sound));
    for (int i = 0; i < Preview::kPoints; ++i) p.pitch[(size_t) i] = bassCutoffAt (params, p.seconds * (float) i / Preview::kPoints);
    return p;
}

} // namespace kbb

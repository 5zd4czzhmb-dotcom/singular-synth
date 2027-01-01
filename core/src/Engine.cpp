#include "singular/Engine.h"
#include "Effects.h"
#include "Atmosphere.h"
#include "Mutation.h"
#include "Voice.h"

namespace singular {

namespace {
constexpr int kVoicePool = 24;             // 16 playable + 8 for click-free stealing
constexpr int kLookahead = 64;

struct Limiter {
    // The gain falls in a straight line that ends exactly when the peak leaves the look-ahead buffer: nothing passes the ceiling, so nothing has to be clipped.
    float bufL[kLookahead] {}, bufR[kLookahead] {}, gain = 1, held = 1, hold[kLookahead] {}, line[kLookahead] {}; double sum = 0; int w = 0; bool fresh = true;
    void reset() { *this = Limiter(); }
    void run (float& l, float& r, float ceiling, float release, bool on) {
        const float pk = std::max (std::fabs (l), std::fabs (r)), need = on && pk > ceiling ? ceiling / pk : 1.f;
        if (fresh) { fresh = false; for (int i = 0; i < kLookahead; ++i) hold[i] = line[i] = 1; sum = kLookahead; }
        bufL[w] = l; bufR[w] = r; hold[w] = need;
        float mn = 1; for (float h : hold) mn = std::min (mn, h);
        held = std::min (mn, held + (1 - held) * release);
        sum += (double) held - line[w]; line[w] = held;
        w = (w + 1) % kLookahead; if (w == 0) { sum = 0; for (float x : line) sum += x; }
        gain = std::min (1.f, (float) (sum / kLookahead));
        l = bufL[w] * gain; r = bufR[w] * gain;
    }
};
} // namespace

struct Engine::Impl {
    float fs = 48000, dt = kTick / 48000.f;
    // parameters
    float target[P_COUNT] {}, cur[P_COUNT] {}, base[P_COUNT] {}, norm[P_COUNT] {}, real[P_COUNT] {}, live[P_COUNT] {}, pending[P_COUNT] {};
    float acc[P_COUNT] {};
    bool isSmooth[P_COUNT] {};
    int fxOn[kNumFx] {};
    // voices
    Voice voices[kVoicePool]; std::vector<float> combMem;
    HalfBandCoefs<8> hbc { .045 }; HalfBand<8> hb[4];
    std::shared_ptr<const TableBank> bank; Tables tables;
    std::vector<ModRoute> voiceRoutes, globalRoutes; bool routesDirty = true;
    uint32_t counter = 0; float lastPitch = 60;
    int heldNotes[128] {}, numHeld = 0; float heldVel[128] {};
    LfoState lfos[kNumLfos]; float lfoValues[kNumLfos] {}; Rng rng { 777 };
    float globals[SrcCount] {}, focus[SrcCount] {}; const Voice* focusVoice = nullptr;
    // effects
    std::unique_ptr<Effect> effects[kNumFx]; int fxIdle[kNumFx] {};
    AtmosphereEngine airStage; PsyEngine psyStage; WarpEngine warpStage; TriggerEngine trigStage; float stageGate[4] {}; double freeSecs = 0; float clockNow[2] {};
    // transport
    double bpm = 145, beats = 0, freeBeats = 0; bool playing = false, hostClock = false, wasPlaying = false;
    // sequencer
    int seqNote = -1, seqStep = -1; double seqOff = 0, seqBase = 0, lastPos = 0; bool seqRunning = false, seqTie = false; int seqVoiceNote = -1;
    // kick guide
    float kickT = 1, kickPh = 0; 
    // master
    Limiter lim; Ramp vol; OnePole tiltLo[2], dcb[2]; float fade = 1; int fadeState = 0;  // 0 idle, 1 fading out, 2 fading in
    float outBuf[2][kTick] {}; int outPos = kTick;
    float pkL = 0, pkR = 0; OnePole lowL[2], lowR[2]; float corr[2][3] {}, reduction = 0; float lights[128] {}, starts[17] {};   /* how many notes have begun, then the last eight: number, velocity */ float level = 0, lowLevel = 0, highLevel = 0; OnePole highSplit; float scopeBuf[Engine::kScopeSize] {}; int scopeW = 0; int voiceCount = 0;

    void prepare (double sr) {
        fs = (float) sr; dt = kTick / fs;
        if (! bank) bank = TableBank::shared();
        tables.bank = bank.get(); if (buildHere) needTables (target);
        int size = 1024; while ((float) size < (fs > 50000 ? 2.f : 4.f) * fs / 24.f) size <<= 1;
        combMem.assign ((size_t) (kVoicePool * kNumFilters * 2 * size), 0.f);
        for (int i = 0; i < kVoicePool; ++i) { voices[i].allocate (combMem.data() + (size_t) i * kNumFilters * 2 * (size_t) size, size); voices[i].hardStop(); }
        for (int i = 0; i < kNumFx; ++i) { if (! effects[i]) effects[i] = makeEffect (i); effects[i]->allocate (fs); fxIdle[i] = 1; }
        voiceRoutes.reserve (128); globalRoutes.reserve (128);
        airStage.allocate (fs); psyStage.allocate (fs); warpStage.allocate (fs); trigStage.allocate (fs);
        for (auto& h : hb) h.reset();
        lim.reset(); outPos = kTick; fade = 1; fadeState = 0; numHeld = 0; seqStop();
        for (auto& l : lfos) l.restart (rng);
        for (int i = 0; i < P_COUNT; ++i) { cur[i] = toNorm (i, target[i]); base[i] = target[i]; }
        routesDirty = true;
    }

    void rebuildRoutes() {
        voiceRoutes.clear(); globalRoutes.clear(); routesDirty = false;
        const auto& t = paramTable();
        auto add = [&] (int s, int dst, float a, int macro) {
            if (dst < 0 || dst >= P_COUNT || std::fabs (a) < 1e-5f || s < 0 || s >= SrcCount || ! t[(size_t) dst].modulatable) return;
            const bool global = dst >= P_VOICE_END;
            (global ? globalRoutes : voiceRoutes).push_back ({ s, dst, a, macro });
        };
        for (int m = 0; m < kNumModSlots; ++m) { const float* p = target + P_MOD + m * 3; if ((int) p[0] > 0) add ((int) p[0], (int) p[1], p[2], -1); }
        for (auto& l : macroLinks()) { if (target[P_MACRO + l.macro] > 0 || cur[P_MACRO + l.macro] > 1e-4f) add (l.src == 0 ? SrcMacro1 + l.macro : l.src, l.dst, l.amt, l.src == 0 ? -1 : l.macro); }
    }

    void set (int i, float v) {
        if (i < 0 || i >= P_COUNT || ! std::isfinite (v)) return;
        const auto& p = paramTable()[(size_t) i];
        v = clampf (v, p.min, p.max);
        if (target[i] == v) return;
        target[i] = v; if (buildHere && (isTable (i) || isWave (i))) needTables (target);
        if (i >= P_MOD && i < P_MOD + kNumModSlots * 3) routesDirty = true;
        if (i >= P_MACRO && i < P_MACRO + kNumMacros) routesDirty = true;
        if (i == P_GLOB + glob::SeqOn && v < .5f) seqStop();
    }

    static bool isTable (int i) { return i < P_SUB && (i % osc::Count == osc::TableA || i % osc::Count == osc::TableB); }
    static bool isWave (int i) { return i < P_SUB && (i % osc::Count == osc::Wave || i % osc::Count == osc::On); }
    bool buildHere = true;

    void applyPending() {
        for (auto& v : voices) v.hardStop();
        for (int i = 0; i < kNumFx; ++i) { effects[i]->reset(); fxIdle[i] = 1; fxFade[i] = 0; }
        resetStages(); beforeDist = distIn = distOut = .02f;
        seqStop(); numHeld = 0; previewNote = -1; forceSeq = false;
        std::copy (pending, pending + P_COUNT, target); sanitise (target);
        for (int i = 0; i < P_COUNT; ++i) { cur[i] = toNorm (i, target[i]); base[i] = target[i]; }
        for (auto& l : lfos) l.restart (rng);
        routesDirty = true;
    }

    // ---------------------------------------------------------------- notes
    TickContext context() {
        TickContext c {};
        c.norm = norm; c.real = real; c.routes = voiceRoutes.data(); c.numRoutes = (int) voiceRoutes.size(); c.globals = globals; c.lfos = lfos; c.lfoValues = lfoValues; c.tables = tables;
        c.os = 1 << (int) target[P_GLOB + glob::Quality]; if (fs > 100000) c.os = 1; else if (fs > 50000) c.os = std::min (c.os, 2);
        c.fs = fs; c.fsOs = fs * (float) c.os; c.dt = dt; c.bpm = (float) bpm; c.bend = globals[SrcBend] * target[P_GLOB + glob::BendRange]; c.tune = real[P_GLOB + glob::Tune] * .01f;
        c.beats = beats; c.playing = playing;
        return c;
    }
    void play (int note, float vel, bool accent, bool slide) {
        const int nth = (int) starts[0] % 8; starts[1 + 2 * nth] = (float) note; starts[2 + 2 * nth] = vel; starts[0] = (float) (((int) starts[0] + 1) % 4096);   // for the display
        const int mode = (int) target[P_GLOB + glob::VoiceMode];
        Voice* cur_ = nullptr;
        for (auto& v : voices) if (v.active() && ! v.dying() && (! cur_ || v.order > cur_->order)) cur_ = &v;
        const float glideFrom = (mode != 0 || slide) && cur_ ? cur_->pitch() : lastPitch;
        const bool glide = base[P_VOICE + vce::Glide] > .0008f;
        if (cur_ && cur_->held() && (slide || mode == 2)) { cur_->legato (note, vel, accent); lastPitch = (float) note; focusVoice = cur_; return; }
        const int limit = mode == 0 && ! slide ? (int) target[P_GLOB + glob::Voices] : 1;
        int count = 0; for (auto& v : voices) if (v.active() && ! v.dying()) ++count;
        while (count >= limit) {
            Voice* victim = nullptr; float best = 1e9f;
            for (auto& v : voices) if (v.active() && ! v.dying()) { const float score = (v.held() ? 10.f : 0.f) + v.loudness() + 1e-6f * (float) (v.order & 0xffff); if (score < best) { best = score; victim = &v; } }
            if (! victim) break;
            victim->kill (fs); --count;
        }
        Voice* slot = nullptr;
        for (auto& v : voices) if (! v.active()) { slot = &v; break; }
        if (! slot) { slot = &voices[0]; for (auto& v : voices) if (v.dying() && v.order < slot->order) slot = &v; }
        const auto c = context();
        slot->order = ++counter;
        if (target[P_WARP + warp::Loop] < .5f) warpStage.trigger (playing ? beats : freeBeats);
        slot->start (note, vel, accent, glide && counter > 1 ? glideFrom : (float) note, c, counter);
        lastPitch = (float) note; focusVoice = slot;
    }
    void stopNote (int note) { for (auto& v : voices) if (v.active() && v.held() && v.note() == note) v.release(); }

    bool seqOn() const { return forceSeq || target[P_GLOB + glob::SeqOn] > .5f; }
    bool seqKeyMode() const { return forceSeq || target[P_GLOB + glob::SeqMode] > .5f; }
    /** true while the sequencer owns the keys. In Transport mode a key always plays one note, and the pattern waits until it is released. */
    bool seqActive() const { return seqOn() && seqKeyMode(); }
    bool forceSeq = false; int previewNote = -1, pendingPreview = -1; float previewLeft = 0, pendingLen = 0; bool pendingForce = false;
    void endPreview() { if (previewNote < 0) return; const int n = previewNote; previewNote = -1; noteOff (n); if (forceSeq) { seqStop(); forceSeq = false; } }
    // Notes arriving during the 6 ms fade-out of a preset change belong to the new preset: they are replayed once it is in place.
    struct Deferred { int note; float vel; };                    // vel 0: note off
    Deferred deferred[64]; int numDeferred = 0;
    void event (int n, float vel) { if (fadeState == 1) { if (numDeferred < 64) deferred[numDeferred++] = { n, vel }; } else if (vel > 0) noteOn (n, vel); else noteOff (n); }
    void replayDeferred() { const int c = numDeferred; numDeferred = 0; for (int i = 0; i < c; ++i) if (deferred[i].vel > 0) noteOn (deferred[i].note, deferred[i].vel); else noteOff (deferred[i].note); }

    void noteOn (int n, float vel) {
        if (n < 0 || n > 127) return;
        removeHeld (n); if (numHeld < 128) { heldNotes[numHeld] = n; heldVel[numHeld++] = vel; }
        if (seqActive()) return;                                // the sequencer reads held keys itself
        if (seqRunning) seqStop();
        play (n, vel, false, false);
    }
    void removeHeld (int n) { for (int i = 0; i < numHeld; ++i) if (heldNotes[i] == n) { for (int k = i; k + 1 < numHeld; ++k) { heldNotes[k] = heldNotes[k + 1]; heldVel[k] = heldVel[k + 1]; } --numHeld; return; } }
    void noteOff (int n) {
        removeHeld (n);
        if (seqActive()) return;
        const int mode = (int) target[P_GLOB + glob::VoiceMode];
        if (mode != 0 && numHeld > 0) {                          // fall back to the previous held key
            bool sounding = false; for (auto& v : voices) if (v.active() && v.held() && v.note() == n) sounding = true;
            if (sounding) play (heldNotes[numHeld - 1], heldVel[numHeld - 1], false, mode == 2);
            return;
        }
        stopNote (n);
    }
    void seqStop() { if (seqVoiceNote >= 0) stopNote (seqVoiceNote); seqVoiceNote = -1; seqStep = -1; seqRunning = false; seqTie = false; }

    // ---------------------------------------------------------------- sequencer
    // Step k of the song always gets the same variation, so that a bounce sounds like what was heard.
    float dice (long long k, int what) const { Rng r ((uint32_t) (k * 92821 + what * 68917) ^ ((uint32_t) target[P_LIFE + life::Seed] * 2654435761u)); r.next(); r.next(); r.next(); return r.uni(); }
    struct Step { bool on, accent, slide; int pitch, hits; };
    Step stepAt (long long k) const {
        const float* f = target + P_LIFE; const int length = std::max (1, (int) target[P_GLOB + glob::SeqLength]); const float* st = target + seqp ((int) (k % length), 0);
        Step s { st[seq::On] > .5f, st[seq::Accent] > .5f, st[seq::Slide] > .5f, (int) st[seq::Pitch], 1 };
        if (! s.on) return s;
        static const int passes[] { 1, 2, 4, 8, 0 }; const int cycle = passes[(int) f[life::Cycle]] * length; const long long q = cycle ? k % cycle : k;
        if (f[life::Chance] < 1 && k % length != 0 && ! s.accent && dice (q, 1) >= f[life::Chance]) { s.on = false; return s; }   // the first step and the accents always play: they carry the pattern
        if (f[life::Wander] > 0 && dice (q, 2) < f[life::Wander]) {                                                                 // another note of the same pattern, so it stays in key
            int from = (int) (dice (q, 3) * (float) length); for (int n = 0; n < length; ++n, from = (from + 1) % length) if (target[seqp (from, seq::On)] > .5f) { s.pitch = (int) target[seqp (from, seq::Pitch)]; break; }
        }
        if (f[life::Jump] > 0 && dice (q, 4) < f[life::Jump]) s.pitch += s.pitch > 0 || dice (q, 5) < .3f ? -12 : 12;
        if (f[life::Ratchet] > 0 && dice (q, 6) < f[life::Ratchet]) { const float d = dice (q, 7); s.hits = d < .55f ? 2 : d < .8f ? 3 : 4; s.slide = false; }
        return s;
    }
    /** the key a step starts from: the last one held, or the place of the arpeggio */
    int rootAt (long long k) const {
        if (numHeld == 0) return (int) target[P_GLOB + glob::SeqRoot];
        const int arp = (int) target[P_LIFE + life::Arp]; if (arp == 0) return heldNotes[numHeld - 1];
        int keys[128]; std::copy (heldNotes, heldNotes + numHeld, keys); if (arp != 5) std::sort (keys, keys + numHeld);
        const int length = std::max (1, (int) target[P_GLOB + glob::SeqLength]), n = numHeld * (int) target[P_LIFE + life::Span]; int before = 0, all = 0;
        for (int s = 0; s < length; ++s) if (target[seqp (s, seq::On)] > .5f) { ++all; if (s < (int) (k % length)) ++before; }
        const long long at = (k / length) * all + before; int i = (int) (at % n);
        if (arp == 2) i = n - 1 - i; else if (arp == 3 && n > 1) { i = (int) (at % (2 * n - 2)); if (i >= n) i = 2 * n - 2 - i; } else if (arp == 4) i = std::min (n - 1, (int) (dice (at, 8) * (float) n));
        return keys[i % numHeld] + 12 * (i / numHeld);
    }
    int hitsLeft = 0, hitNote = 0; double hitNext = 0, hitGap = 0; float hitVel = 0, hitGate = 0;
    void sequencer (double b0, double b1) {
        const bool keyMode = seqKeyMode();
        const bool run = seqOn() && (keyMode ? numHeld > 0 : playing && numHeld == 0);
        if (! run) { if (seqRunning) seqStop(); return; }
        static const double divs[] { .5, 1.0 / 3, .25, 1.0 / 6, .125 };
        const double len = divs[(int) target[P_GLOB + glob::SeqDiv]];
        if (! seqRunning) { for (auto& v : voices) if (v.active() && v.held()) v.release();   // keys pressed before the start
            seqRunning = true; seqBase = playing ? 0 : b0; lastPos = (b0 - seqBase) / len - 1e-6; seqTie = false; hitsLeft = 0; }
        const double p1 = (b1 - seqBase) / len; double p0 = lastPos;
        if (p1 < p0 || p1 - p0 > 4) { p0 = p1 - (b1 - b0) / len; hitsLeft = 0; }      // the host jumped
        lastPos = p1;
        if (seqVoiceNote >= 0 && ! seqTie && p1 >= seqOff) { stopNote (seqVoiceNote); seqVoiceNote = -1; }
        while (hitsLeft > 0 && p1 > hitNext) {                                           // the repeats of a ratcheted step, a little softer each
            if (seqVoiceNote >= 0) stopNote (seqVoiceNote);
            hitVel *= .9f; play (hitNote, hitVel, false, false); seqVoiceNote = hitNote; seqOff = hitNext + hitGate; hitNext += hitGap; --hitsLeft;
        }
        const int length = std::max (1, (int) target[P_GLOB + glob::SeqLength]);
        for (long long k = (long long) std::floor (p0) - 1; k <= (long long) std::floor (p1) + 1; ++k) {
            if (k < 0) continue;
            const float* at = target + seqp ((int) (k % length), 0);
            const double on = (double) k + ((k & 1) ? target[P_GLOB + glob::SeqSwing] : 0.f) + at[seq::Time];
            const double onClamped = std::max (on, 0.0);
            if (! (onClamped > p0 - 1e-9 && onClamped <= p1 - 1e-9) && ! (k == 0 && onClamped == 0.0 && p0 < 0 && p1 >= 0)) continue;
            const Step st = stepAt (k); seqStep = (int) (k % length);
            if (! st.on) { if (seqTie && seqVoiceNote >= 0) { stopNote (seqVoiceNote); seqVoiceNote = -1; seqTie = false; } continue; }
            const int note = std::clamp (rootAt (k) + st.pitch, 0, 127);
            const bool slideIn = seqTie && seqVoiceNote >= 0;
            if (! slideIn && seqVoiceNote >= 0) stopNote (seqVoiceNote);
            play (note, at[seq::Vel], st.accent, slideIn);
            if (slideIn && real[P_VOICE + vce::Glide] < .01f && focusVoice) slideTime = .05f;
            seqVoiceNote = note;
            seqTie = st.slide && stepAt (k + 1).on;                      // slide: hold into the next step
            seqOff = onClamped + at[seq::Gate]; hitsLeft = st.hits - 1;
            if (hitsLeft > 0) { hitGap = 1.0 / st.hits; hitGate = at[seq::Gate] * (float) hitGap; seqOff = onClamped + hitGate; hitNext = onClamped + hitGap; hitNote = note; hitVel = at[seq::Vel]; }
        }
    }
    float slideTime = 0;

    /** A noise floor near -200 dB. Without it, filters and echoes that die away end up on denormal numbers, ten to twenty times slower to compute;
        a browser has no switch against them, unlike a plugin host. */
    void breathe (float* l, float* r, int n) {
        for (int i = 0; i < n; ++i) { floorSeed = floorSeed * 1664525u + 1013904223u; l[i] += (float) (int32_t) floorSeed * 4e-20f; r[i] += (float) (int32_t) (floorSeed * 69069u + 12345u) * 4e-20f; }
    }
    uint32_t floorSeed = 1;

    // ---------------------------------------------------------------- level of the macros
    // Drive, resonance and tone change the loudness along with the character. With "Steady Macro Level" what a macro adds is taken back
    // by a gain, worked out from the settings with and without that macro, so that the ear compares the sound and not the volume.
    Ramp voiceTrim { 1 }, distTrim { 1 }, toneTrim { 1 }; float beforeDist = .02f, distIn = .02f, distOut = .02f, distRatio = 1; bool trimmed = false;
    struct Pair { float with, without; };
    Pair pairOf (int dst, std::initializer_list<int> macros) const {
        float add = 0; for (auto& l : macroLinks()) if (l.dst == dst && l.src == 0) for (int m : macros) if (l.macro == m) add += l.amt * globals[SrcMacro1 + m];
        if (dst < P_VOICE_END) return { toReal (dst, clampf (cur[dst] + add, 0, 1)), toReal (dst, cur[dst]) };       // voice destinations are added up in the voice
        return { real[dst], toReal (dst, clampf (cur[dst] * gateOf (dst) + acc[dst] - add, 0, 1)) };
    }
    static float shaped (float gain, float norm_) { float s = 0; for (float a : { .05f, .15f, .25f, .33f, .38f, .4f }) { const float y = tanhf_ (a * gain) * norm_; s += y * y; } return std::sqrt (s); }
    static float drivenLevel (float d) { const float g = 1 + 14 * d * d; return shaped (g, 1 / std::pow (g, .55f)); }
    static float saturatedLevel (float d) { const float g = 1 + 9 * d * d; return shaped (g, 1 / std::pow (g, .6f)); }
    void steadyMacros() {
        constexpr int Darkness = 0, Acid = 3, Aggression = 4;
        const float dark = cur[P_MACRO + Darkness], acid = cur[P_MACRO + Acid], hard = cur[P_MACRO + Aggression];
        float rest = 0; if (target[P_STEADY] > .5f) for (int m = 0; m < kNumMacros; ++m) rest += target[P_TRIM + m] * cur[P_MACRO + m];
        const bool on = target[P_STEADY] > .5f && (dark + acid + hard > 1e-4f || rest != 0); float v = 1, d = 1, t = 1;
        if (on) {
            if (acid + hard > 1e-4f && target[filtp (0, filt::On)] > .5f) {
                const auto dr = pairOf (filtp (0, filt::Drive), { Acid, Aggression }), sa = pairOf (filtp (0, filt::Sat), { Aggression }), re = pairOf (filtp (0, filt::Reso), { Acid });
                const float g = drivenLevel (dr.without) / drivenLevel (dr.with) * saturatedLevel (sa.without) / saturatedLevel (sa.with) * dbToGain (-5.f * (re.with - re.without));
                v = lerp (1.f, g, real[filtp (0, filt::Mix)]);
            }
            v *= dbToGain (-1.2f * hard);                             // the folded waves
            if (hard > 1e-4f) {
                const int m = fxp (fx::Dist, fx::Mix), dv = fxp (fx::Dist, fx::dist::Drive); const auto mix = pairOf (m, { Aggression }), drv = pairOf (dv, { Aggression }); const float r = std::sqrt (beforeDist), *p = real + fxp (fx::Dist, 0);
                const float with = distortionLevel (p, drv.with, mix.with, r), found = std::sqrt (distOut / distIn);    // expected, then corrected by what is measured
                distRatio = with / r; d = clampf (distortionLevel (p, drv.without, mix.without, r) / with / clampf (found, .4f, 2.5f), .05f, 2.f);
            }
            t = dbToGain (rest - 3.f * dark);
        }
        for (auto [g, x] : { std::pair { &voiceTrim, v }, { &distTrim, d }, { &toneTrim, t } }) if (x == 1 && std::fabs (g->v - 1) < 1e-4f) g->snap (1);
        trimmed = on || voiceTrim.v != 1 || distTrim.v != 1 || toneTrim.v != 1;
        voiceTrim.to (v, 1.f / kTick); distTrim.to (d, 1.f / kTick); toneTrim.to (t, 1.f / kTick);
    }
    static float power (const float* L, const float* R) { float e = 0; for (int i = 0; i < kTick; ++i) e += L[i] * L[i] + R[i] * R[i]; return e / (2 * kTick); }
    void trim (Ramp& g, float* L, float* R) { if (trimmed) for (int i = 0; i < kTick; ++i) { const float x = g.next(); L[i] *= x; R[i] *= x; } }

    // ---------------------------------------------------------------- one control tick
    void tick() {
        const float fade0 = fade;
        if (previewNote >= 0 && (previewLeft -= dt) <= 0) endPreview();
        if (pendingPreview >= 0 && fadeState != 1) { endPreview(); forceSeq = pendingForce; previewNote = pendingPreview; previewLeft = pendingLen; pendingPreview = -1; noteOn (previewNote, .85f); }
        if (fadeState == 1) { fade -= dt / .006f; if (fade <= 0) { fade = 0; applyPending(); fadeState = 2; replayDeferred(); } }
        else if (fadeState == 2) { fade += dt / .004f; if (fade >= 1) { fade = 1; fadeState = 0; } }

        // smoothing: about 8 ms, in the normalised domain
        const float k = 1 - std::exp (-dt / .006f);
        for (int i = 0; i < P_COUNT; ++i) {
            if (! isSmooth[i]) { base[i] = target[i]; continue; }
            const float t = toNormFast (i);
            if (cur[i] != t) { const float df = t - cur[i]; cur[i] = std::fabs (df) < 1e-5f ? t : cur[i] + df * k; base[i] = cur[i] == t ? target[i] : toReal (i, cur[i]); }
        }
        // an effect that is switched off glides to zero wetness instead of being cut
        for (int f = 0; f < kNumFx; ++f) { fxGate[f] += ((target[fxp (f, fx::On)] > .5f ? 1.f : 0.f) - fxGate[f]) * k; if (fxGate[f] < 1e-4f && target[fxp (f, fx::On)] < .5f) fxGate[f] = 0; }
        if (routesDirty) rebuildRoutes();

        std::copy (cur, cur + P_COUNT, norm); std::copy (base, base + P_COUNT, real);
        for (int i = 0; i < kNumFx; ++i) norm[fxp (i, fx::Mix)] *= fxGate[i];
        for (int m = 0; m < kNumMacros; ++m) globals[SrcMacro1 + m] = cur[P_MACRO + m];

        const double b0 = beats, b1 = beats + bpm / 60.0 * dt;
        for (int i = 0; i < kNumLfos; ++i) lfoValues[i] = lfoTick (lfos[i], (focusVoice && focusVoice->active() ? focusVoice->values() : real) + lfop (i, 0), target + P_LFOPTS + i * kLfoPoints, (float) bpm, dt, playing ? b0 : -1, rng);

        // global destinations follow the most recent voice, or the free-running sources in silence
        const float* src = focusVoice && focusVoice->active() ? focusVoice->sources() : idleSources();
        for (auto& r : globalRoutes) acc[r.dst] = 0;
        for (auto& r : globalRoutes) acc[r.dst] += (r.src >= SrcWheel ? globals[r.src] : src[r.src]) * r.amt * (r.macro >= 0 ? globals[SrcMacro1 + r.macro] : 1.f);
        for (auto& r : globalRoutes) { norm[r.dst] = clampf (cur[r.dst] * gateOf (r.dst) + acc[r.dst], 0, 1); real[r.dst] = toReal (r.dst, norm[r.dst]); }

        steadyMacros();
        if (slideTime > 0) real[P_VOICE + vce::Glide] = std::max (real[P_VOICE + vce::Glide], slideTime);
        if (fadeState != 1) { if (playing) sequencer (b0, b1); else sequencer (freeBeats, freeBeats + b1 - b0); }
        freeBeats += b1 - b0;
        if (seqVoiceNote < 0) slideTime = 0;

        auto c = context();
        float L[kTick], R[kTick];
        const int n = kTick * c.os; float vl[kTick * 4] {}, vr[kTick * 4] {};
        breathe (vl, vr, n);
        voiceCount = 0;
        for (auto& v : voices) if (v.active()) { v.process (c, vl, vr, n); ++voiceCount; }
        {   // the piano on screen: up at once, down in about 90 ms, so that even the shortest note is seen between two pictures
            const float fall = std::exp (-dt / .09f);
            for (auto& x : lights) x = x > .002f ? x * fall : 0.f;
            for (auto& v : voices) if (v.active()) { auto& x = lights[std::clamp (v.note(), 0, 127)]; x = std::max (x, v.light()); }
        }
        if (c.os == 4) for (int i = 0; i < kTick * 2; ++i) { vl[i] = hb[2].down (hbc, vl[2 * i], vl[2 * i + 1]); vr[i] = hb[3].down (hbc, vr[2 * i], vr[2 * i + 1]); }
        if (c.os >= 2) for (int i = 0; i < kTick; ++i) { L[i] = hb[0].down (hbc, vl[2 * i], vl[2 * i + 1]); R[i] = hb[1].down (hbc, vr[2 * i], vr[2 * i + 1]); }
        else { std::copy (vl, vl + kTick, L); std::copy (vr, vr + kTick, R); }

        trim (voiceTrim, L, R);

        // ---- effects, in the order chosen by the user
        const FxContext fc { fs, dt, (float) bpm };
        for (int s = 0; s < kNumFx; ++s) {
            const int id = std::clamp ((int) target[P_ORDER + s], 0, kNumFx - 1);
            const float mix = norm[fxp (id, fx::Mix)];
            const bool want = mix > 1e-4f; breathe (L, R, kTick);
            if (! want && fxFade[id] <= 0) { if (! fxIdle[id]) { effects[id]->reset(); fxIdle[id] = 1; } continue; }
            fxIdle[id] = 0;
            const bool weigh = id == fx::Dist && trimmed; if (weigh) {   // the usual level of the notes, not their decay
                const float e = power (L, R); if (e > beforeDist * .1f) beforeDist += (e - beforeDist) * (1 - std::exp (-dt / (e > beforeDist ? .06f : .3f)));
                distIn += (e + 1e-9f - distIn) * dt / .4f;
            }
            const auto weighed = [&] { if (! weigh) return; distOut += ((power (L, R) + 1e-9f) / (distRatio * distRatio) - distOut) * dt / .4f; trim (distTrim, L, R); };
            const float f0 = fxFade[id], f1 = clampf (f0 + (want ? 1.f : -1.f) * dt / .008f, 0, 1); fxFade[id] = f1;
            if (f0 < 1 || f1 < 1) {                                   // entering or leaving the chain: cross-fade with the untouched signal
                float dl[kTick], dr[kTick]; std::copy (L, L + kTick, dl); std::copy (R, R + kTick, dr);
                effects[id]->process (real + fxp (id, 0), mix, fc, L, R, kTick); weighed();
                for (int i = 0; i < kTick; ++i) { const float t = f0 + (f1 - f0) * (float) (i + 1) / kTick, g = t * t * (3 - 2 * t); L[i] = lerp (dl[i], L[i], g); R[i] = lerp (dr[i], R[i], g); }
                continue;
            }
            effects[id]->process (real + fxp (id, 0), mix, fc, L, R, kTick); weighed();
        }
        trim (toneTrim, L, R);

        // ---- Atmospheric Engine, Psychedelic Engine, Time & Volume, Random Triggers
        {
            breathe (L, R, kTick); MutationClock mc; mc.fs = fs; mc.bpm = (float) bpm; mc.beats = playing ? b0 : freeBeats - (b1 - b0); mc.secs = playing ? b0 * 60 / bpm : freeSecs;
            if (focusVoice) mc.noteHz = 440 * std::exp2 ((focusVoice->pitch() - 69) / 12);
            freeSecs += dt; clockNow[0] = (float) mc.beats; clockNow[1] = (float) (mc.secs * 2);
            const int on[] { P_PSY + psy::On, P_WARP + warp::On, P_TRIG + trig::Active };
            {   // the Atmospheric Engine comes first, so that the other stages act on the whole scene
                const float want = target[P_ATMOS + atmos::On] > .5f ? 1.f : 0.f, before = stageGate[3];
                if (want > 0 || before > 0) { if (before == 0) airStage.reset(); stageGate[3] = clampf (before + (want > 0 ? dt : -dt) / .03f, 0, 1); airStage.process (real + P_ATMOS, stageGate[3], mc, L, R, kTick); }
            }
            for (int s = 0; s < 3; ++s) {
                const float want = target[on[s]] > .5f ? 1.f : 0.f; if (want == 0 && stageGate[s] == 0) continue;
                const float before = stageGate[s]; stageGate[s] = clampf (before + (want > 0 ? dt : -dt) / .012f, 0, 1);
                if (s == 0) { if (before == 0) psyStage.reset(); psyStage.process (real + P_PSY, stageGate[0], mc, L, R, kTick); }
                else if (s == 1) { if (before == 0) warpStage.reset(); warpStage.process (real + P_WARP, stageGate[1], mc, L, R, kTick); }
                else { if (before == 0) trigStage.reset(); trigStage.process (target + P_TRIG, stageGate[2], mc, L, R, kTick); }
            }
        }

        // ---- master
        const float tone = real[P_GLOB + glob::Tone], gLo = dbToGain (-5.f * tone), gHi = dbToGain (9.f * tone - (tone > 0 ? 2.f * tone : 0.f));
        vol.to (dbToGain (real[P_GLOB + glob::Volume]) * 2.2f, 1.f / kTick);
        for (int c2 = 0; c2 < 2; ++c2) { tiltLo[c2].hz (700, fs); dcb[c2].hz (6, fs); }
        const bool limiting = target[P_GLOB + glob::Limiter] > .5f; const float rel = 1 - std::exp (-1.f / (.09f * fs));
        const float follow = 1 - std::exp (-1.f / (.12f * fs)); for (int s = 0; s < 2; ++s) { lowL[s].hz (120, fs); lowR[s].hz (120, fs); }
        const float rise = 1 - std::exp (-1.f / (.004f * fs)), drop = 1 - std::exp (-1.f / (.07f * fs)); highSplit.hz (3000, fs);   // what is really heard, for the display
        const float kickLevel = target[P_GLOB + glob::KickLevel];
        if (playing && kickLevel > 0 && std::floor (b1 - 1e-9) != std::floor (b0 - 1e-9)) { kickT = 0; kickPh = 0; }
        breathe (L, R, kTick);
        for (int i = 0; i < kTick; ++i) {
            float l = dcb[0].hp (L[i]), r = dcb[1].hp (R[i]);
            const float a = tiltLo[0].lp (l), b = tiltLo[1].lp (r), ft = lerp (fade0, fade, (float) (i + 1) / kTick), g = vol.next() * ft * ft * (3 - 2 * ft);
            l = (a * gLo + (l - a) * gHi) * g; r = (b * gLo + (r - b) * gHi) * g;
            if (kickT < .3f) {                                  // reference kick to judge the bass against
                const float hz = 46 + 170 * std::exp (-kickT * 38) + 900 * std::exp (-kickT * 260);
                kickPh = wrap01 (kickPh + hz / fs); const float e = std::min (1.f, kickT * 2000) * std::exp (-kickT * 11) * std::min (1.f, (.3f - kickT) * 30), s = tanhf_ (sin01 (kickPh) * 1.6f) * e * kickLevel * .8f;
                l += s; r += s; kickT += 1.f / fs;
            }
            lim.run (l, r, .96f, rel, limiting);
            if (! std::isfinite (l + r)) { l = r = 0; panicNext = true; }
            outBuf[0][i] = l; outBuf[1][i] = r;
            pkL = std::max (std::fabs (l), pkL * .99994f); pkR = std::max (std::fabs (r), pkR * .99994f);
            const float a0 = lowL[1].lp (lowL[0].lp (l)), b0_ = lowR[1].lp (lowR[0].lp (r)), pairs[2][2] { { l, r }, { a0, b0_ } };
            const float mid = .5f * (l + r), now[3] { std::max (std::fabs (l), std::fabs (r)), std::fabs (.5f * (a0 + b0_)), std::fabs (highSplit.hp (mid)) };
            level += (now[0] > level ? rise : drop) * (now[0] - level); lowLevel += (now[1] > lowLevel ? rise : drop) * (now[1] - lowLevel); highLevel += (now[2] > highLevel ? rise : drop) * (now[2] - highLevel);
            for (int s = 0; s < 2; ++s) { const float x = pairs[s][0], y = pairs[s][1]; corr[s][0] += follow * (x * y - corr[s][0]); corr[s][1] += follow * (x * x - corr[s][1]); corr[s][2] += follow * (y * y - corr[s][2]); }
            reduction = std::max (1.f - lim.gain, reduction * .9998f);
            scopeBuf[scopeW] = .5f * (l + r); scopeW = (scopeW + 1) & (Engine::kScopeSize - 1);
        }
        if (panicNext) { panicNext = false; hardReset(); }
        if (playing) beats = b1; else beats = 0;

        // ---- display values
        std::copy (norm, norm + P_COUNT, live);
        if (focusVoice && focusVoice->active()) std::copy (focusVoice->norms(), focusVoice->norms() + P_VOICE_END, live);
        std::copy (src, src + SrcCount, focus);
    }
    float correlation (int s) const { const float p = corr[s][1] * corr[s][2]; return p > 1e-14f ? clampf (corr[s][0] / std::sqrt (p), -1, 1) : 1.f; }
    float fxGate[kNumFx] {}; float fxFade[kNumFx] {}; bool panicNext = false; float idle[SrcCount] {};
    float gateOf (int dst) const { for (int f = 0; f < kNumFx; ++f) if (dst == fxp (f, fx::Mix)) return fxGate[f]; return 1.f; }
    float normCache[P_COUNT] {}, normKey[P_COUNT] {};
    float toNormFast (int i) { if (normKey[i] != target[i]) { normKey[i] = target[i]; normCache[i] = toNorm (i, target[i]); } return normCache[i]; }
    const float* idleSources() { for (int i = 0; i < kNumLfos; ++i) idle[SrcLfo1 + i] = lfoValues[i]; return idle; }
    void resetStages() { airStage.reset(); psyStage.reset(); warpStage.reset(); trigStage.reset(); for (auto& g : stageGate) g = 0; }
    void hardReset() { resetStages(); for (auto& v : voices) v.hardStop(); for (int i = 0; i < kNumFx; ++i) { effects[i]->reset(); fxIdle[i] = 1; } lim.reset(); for (auto& h : hb) h.reset(); for (int c = 0; c < 2; ++c) { tiltLo[c].z = dcb[c].z = lowL[c].z = lowR[c].z = 0; for (auto& x : corr[c]) x = 0; } }
};

Engine::Engine() : d (std::make_unique<Impl>()) {
    const auto& t = paramTable();
    for (int i = 0; i < P_COUNT; ++i) { d->target[i] = d->base[i] = t[(size_t) i].def; d->isSmooth[i] = t[(size_t) i].smoothed(); d->normKey[i] = NAN; d->cur[i] = toNorm (i, t[(size_t) i].def); }
}
Engine::~Engine() = default;
void Engine::prepare (double sr) { d->prepare (sr); }
int Engine::latencySamples() const { return kLookahead - 1; }

void Engine::render (float* L, float* R, int n) {
    int i = 0;
    while (i < n) {
        if (d->outPos >= kTick) { d->tick(); d->outPos = 0; }
        const int m = std::min (n - i, kTick - d->outPos);
        std::copy_n (d->outBuf[0] + d->outPos, m, L + i); std::copy_n (d->outBuf[1] + d->outPos, m, R + i);
        d->outPos += m; i += m;
    }
}
void Engine::setParam (int i, float v) { if (d->fadeState == 1) { if (i >= 0 && i < P_COUNT) d->pending[i] = v; } else d->set (i, v); }
void needTables (const float* v) {
    const auto bank = TableBank::shared();
    for (int o = 0; o < kNumOsc; ++o) if (v[oscp (o, osc::On)] > .5f && (int) v[oscp (o, osc::Wave)] == WTable) for (int f : { osc::TableA, osc::TableB }) bank->need ((int) v[oscp (o, f)]);
}
void Engine::buildTablesHere (bool b) { d->buildHere = b; }
int Engine::missingTable() const {
    const auto* v = d->target; if (! d->bank) return -1;
    for (int o = 0; o < kNumOsc; ++o) if (v[oscp (o, osc::On)] > .5f && (int) v[oscp (o, osc::Wave)] == WTable) for (int f : { osc::TableA, osc::TableB }) { const int t = (int) v[oscp (o, f)]; if ((t < kFirstUser || t >= kFirstLibrary) && ! d->bank->get (t)) return t; }
    return -1;
}
void Engine::loadState (const float* v) { if (d->buildHere && d->bank) needTables (v); std::copy (v, v + P_COUNT, d->pending); d->fadeState = 1; }
float Engine::getParam (int i) const { return i >= 0 && i < P_COUNT ? d->target[i] : 0.f; }
void Engine::noteOn (int n, float v) { if (v <= 0) { noteOff (n); return; } d->pendingPreview = -1; d->endPreview(); d->event (n, std::min (v, 1.f));   /* a played key takes over from an audition */ }
void Engine::noteOff (int n) { d->event (n, 0); }
void Engine::allNotesOff() { d->numHeld = d->numDeferred = 0; d->seqStop(); for (auto& v : d->voices) if (v.active()) v.release(); }
void Engine::panic() { d->numHeld = d->numDeferred = 0; d->seqStop(); d->hardReset(); }
void Engine::preview (int n, float s, bool q) { d->pendingPreview = std::clamp (n, 0, 127); d->pendingLen = s; d->pendingForce = q; }
void Engine::pitchBend (float b) { d->globals[SrcBend] = clampf (b, -1, 1); }
void Engine::modWheel (float w) { d->globals[SrcWheel] = clampf (w, 0, 1); }
void Engine::pressure (float p) { d->globals[SrcPressure] = clampf (p, 0, 1); }
void Engine::setTransport (double bpm, bool playing, double beats) {
    if (bpm > 1) d->bpm = std::clamp (bpm, 20.0, 400.0);
    if (playing && ! d->playing) d->beats = std::max (0.0, beats);
    else if (playing && beats >= 0) {                               // follow the host; absorb the up-to-one-tick offset of the block buffer
        const double err = beats - d->beats, tickBeats = d->bpm / 60.0 * d->dt;
        if (std::fabs (err) > 2.5 * tickBeats) d->beats = beats;
    }
    if (! playing && d->playing) { if (d->target[P_GLOB + glob::SeqMode] < .5f) d->seqStop(); d->seqRunning = false; }
    d->playing = playing;
}
const Wavetable* Engine::swapUserTable (int s, const Wavetable* t) { if (s < 0 || s >= kUserTables) return t; const auto* o = d->tables.user[s]; d->tables.user[s] = t; return o; }
float Engine::peakL() const { return d->pkL; }
float Engine::peakR() const { return d->pkR; }
float Engine::correlation() const { return d->correlation (0); }
float Engine::lowCorrelation() const { return d->correlation (1); }
float Engine::gainReduction() const { return -20.f * std::log10 (std::max (.01f, 1.f - d->reduction)); }
void Engine::meters (float* o) const {
    const auto& w = d->warpStage; const auto& p = d->psyStage; const auto* g = d->stageGate;
    const float v[] { peakL(), peakR(), (float) activeVoices(), (float) currentStep(), (float) beatPosition(), correlation(), lowCorrelation(), gainReduction(),
                      g[0] > 0 ? p.activity : 0.f, p.cutoff[0], p.cutoff[1], g[1] > 0 ? w.cell : -1.f, w.delay, w.level, d->clockNow[0], d->clockNow[1], g[2] > 0 ? (float) d->trigStage.active : 0.f,
                      g[3] > 0 ? d->airStage.activity : 0.f, d->airStage.drift[0], d->airStage.drift[1], g[3] > 0 ? (float) d->airStage.grainsAlive : 0.f, d->level, d->lowLevel, d->highLevel };
    static_assert (std::size (v) == kMeters); std::copy (v, v + kMeters, o);
}
const float* Engine::noteLights() const { return d->lights; }
const float* Engine::noteStarts() const { return d->starts; }
int Engine::activeVoices() const { return d->voiceCount; }
int Engine::currentStep() const { return d->seqStep; }
double Engine::beatPosition() const { return d->beats; }
const float* Engine::liveNorms() const { return d->live; }
const float* Engine::liveSources() const { return d->focus; }
const float* Engine::scope() const { return d->scopeBuf; }
int Engine::scopePos() const { return d->scopeW; }

// -------------------------------------------------------------------- display helpers
int triggerPreview (const float* v, int slot, double from, double to, float* out, int maxEvents) {
    const float* p = v + P_TRIG + trig::Slots + std::clamp (slot, 0, kNumTriggers - 1) * trig::Count; const double every = triggerInterval (p); int n = 0;
    for (int64_t k = std::max<int64_t> (0, (int64_t) std::floor (from / every) - 1); n < maxEvents && (double) k * every < to; ++k) {
        const auto e = triggerEvent (p, slot, (int) v[P_TRIG + trig::Seed], k); if ((k == 0 && ! e.fires) || e.start + e.length < from || e.start > to) continue;
        const float r[] { (float) e.start, e.length, e.amount, e.fires ? 1.f : 0.f }; std::copy (r, r + 4, out + n * 4); ++n;
    }
    return n;
}
void tablePreview (int table, float pos, const Wavetable* const user[], float* out, int n) {
    static const auto bank = TableBank::shared();              // kept: rebuilding it takes most of a second
    Tables t; t.bank = bank.get(); if (user) for (int i = 0; i < kUserTables; ++i) t.user[i] = user[i];
    if (! (table >= kFirstUser && table < kFirstLibrary)) {
        constexpr int N = 1024; static float c[N]; if (tableCycle (table, clampf (pos, 0, 1), c, N)) { double m = 0, e = 0; float pk = 0; for (float x : c) m += x; m /= N; for (float& x : c) { x -= (float) m; e += x * x; pk = std::max (pk, std::fabs (x)); }
            const float g = (float) std::min (.55 / std::sqrt (e / N + 1e-12), 1.25 / std::max (pk, 1e-6f)); for (int i = 0; i < n; ++i) { const float p = (float) i * (float) N / (float) n; const int k = (int) p; out[i] = g * lerp (c[k], c[(k + 1) & (N - 1)], p - (float) k); } return; } }
    const auto* w = t.get (table); const float x = clampf (pos, 0, 1) * (float) (w->frames - 1); const int f = std::min ((int) x, std::max (0, w->frames - 2)); const float fr = x - (float) f;
    for (int i = 0; i < n; ++i) { const float p = (float) i / (float) n; const float a = Wavetable::sample (w->read (2, f), w->size[2], p); out[i] = fr > 0 ? lerp (a, Wavetable::sample (w->read (2, f + 1), w->size[2], p), fr) : a; }
}
void oscillatorPreview (const float* v, int o, const Wavetable* const user[], float* out, int n) {
    static const auto bank = TableBank::shared();              // kept: rebuilding it takes most of a second
    Tables t; t.bank = bank.get(); if (user) for (int i = 0; i < kUserTables; ++i) t.user[i] = user[i];
    float p[osc::Count]; std::copy (v + oscp (o, 0), v + oscp (o, 0) + osc::Count, p); if ((int) p[osc::Wave] == WTable) { bank->need ((int) p[osc::TableA]); bank->need ((int) p[osc::TableB]); }
    // a clean single cycle: keep the wave and its shaping, drop everything that moves
    p[osc::On] = 1; p[osc::Octave] = p[osc::Semi] = p[osc::Fine] = p[osc::PhaseRand] = p[osc::Pan] = 0; p[osc::Unison] = 1; p[osc::Level] = 1; p[osc::Sync] = 0; p[osc::RM] = p[osc::AM] = 0;
    Oscillator x; Rng r (42); x.start (p, r, true);
    x.prepare (p, t, 100.f, 100.f * (float) n, n, 0, r);
    for (int pass = 0; pass < 2; ++pass) {                     // the first cycle only lets the level and the band limit settle
        if (pass) x.prepare (p, t, 100.f, 100.f * (float) n, n, 0, r);
        for (int i = 0; i < n; ++i) { float l = 0, rr = 0; x.process (sin01 ((float) i / (float) n), -1, r, l, rr); out[i] = l; }
    }
}
void filterResponse (int type, float cutoff, float reso, float mix, float morph, float* out, int n) {
    constexpr int N = 8192, comb = 8192; const float fs = 96000;
    static thread_local std::vector<float> l, r, im, mem; l.assign (N, 0.f); r.assign (N, 0.f); im.assign (N, 0.f); mem.assign (comb * 2, 0.f);
    VoiceFilter f; f.allocate (mem.data(), comb); f.reset();
    f.prepare (type, cutoff, reso, 0, 0, mix, morph, fs, N);
    constexpr float amp = 1e-3f; l[0] = r[0] = amp;               // tiny impulse: the saturating stages stay linear
    f.process (l.data(), r.data(), N);
    for (int i = N / 2; i < N; ++i) l[(size_t) i] *= .5f + .5f * std::cos (kPi * (float) (i - N / 2) / (N / 2));
    fft (l.data(), im.data(), N, false);
    for (int i = 0; i < n; ++i) {
        const float hz = 20.f * std::pow (1000.f, (float) i / (float) (n - 1)), b = hz / fs * N; const int k = (int) b; const float t = b - (float) k;
        auto mag = [&] (int q) { return std::sqrt (l[(size_t) q] * l[(size_t) q] + im[(size_t) q] * im[(size_t) q]); };
        out[i] = 20.f * std::log10 (lerp (mag (k), mag (k + 1), t) / amp + 1e-6f);
    }
}

} // namespace singular

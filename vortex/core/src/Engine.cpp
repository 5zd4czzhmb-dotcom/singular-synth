#include "vortex/Engine.h"
#include "Dsp.h"
#include "Mutation.h"
#include "Spectral.h"
#include "Fx.h"
#include "Kick.h"
#include "Modulation.h"
#include <utility>

namespace vortex {
namespace {
constexpr int kSlots = Engine::kMaxVoices + 8;               // the extra ones let stolen voices fade out
constexpr int kMaxOs = 8, kBuf = kChunk * kMaxOs;
constexpr int kLatency = 21;                                 // the same at every oversampling setting, so the host never has to re-align

struct Voice {
    int note = -1; bool held = false, sustained = false; uint64_t age = 0;
    float velocity = 0, pitch = 60, fade = 1, fadeStep = 0, sweep = 0, swept = 0;     // fadeStep < 0: stolen, on its way out
    std::array<Envelope, kOps> env; Envelope fenv;
    std::array<uint32_t, kOps> phase {}; std::array<float, kOps> last {}, last2 {}, amp {}, index {}; uint32_t subPhase = 0;
    float subAmp = 0, noiseAmp = 0, crossMem = 0; std::array<float, 2> noiseLp {};
    Svf flt[2][2], mouth[2][4]; std::array<float, 4> mouthG {}, mouthA {}; float mouthK = 0; Svf::Coef coef { 0, 2, 1 }; bool fresh = true;
    Envelope senv; bool reading = false; double at = 0, from = 0, to = 0; bool sliced = false; float smpAmp = 0, open = 0;       // sample: position from the start of the region, in frames
    Mover mover; std::array<float, kLinks> push {}, was {};                 // the matrix: what each line adds, and where it had put its knob
    bool active() const { return note >= 0; }
};
bool needsDip (int i) {                                      // choices that would click if they changed under a sounding note
    if (i < P_ALGO) { const int f = i % op::Count; return f == op::On || f == op::Wave || f == op::Mode; }
    return i == P_ALGO || i == P_SUBWAVE || i == P_SUBOCT || i == P_FTYPE || i == P_QUALITY || i == P_SON || i == P_SREV || i == P_SLOOP || i == P_SROUTE || i == P_SPC || i == P_SPCSIZE || i == P_FXORDER || i == P_SHRED || (i >= P_CRUSHCLEAN && i <= P_PLACE_LAST);
}
}

/** Knobs that each note reads for itself: the matrix moves them note by note. The others follow the last note played. */
bool ofVoice (int i) { return i < P_QUALITY || (i > P_VOLUME && i < P_MON) || (i >= P_PITCH && i < P_MCURVE); }

struct Engine::Impl {
    double rate = 48000; std::array<float, P_COUNT> raw {}, target {}, now {}, before {};    // what was asked, the same with the macros, the smoothed value, the value a chunk ago
    std::array<Route, kRoutes> routes = defaultRoutes(); Mutation mutation; Spectral spectral; Fx fx; Kick kick; bool rolling = false; double lastKick = -1e9, lastBeat = 0; int lowest = -1, lowestBefore = -1; double lowSince = 0; std::array<float, kChunk> kickOut {};
    MorphSound own, other; bool morphs = false, there = false;                 // the two sounds of Morph; there: the pattern and the matrix are those of the second
    std::array<Link, kLinks> links {}; std::array<int, kLinks> places {}; int voiceLinks = 0, commonLinks = 0; Mover last; std::array<float, kLinks> push {}, was {}, keep {}, keepBefore {}; std::array<double, kLfos> songTurns {}, freeTurns {}; std::array<std::atomic<float>, 2 * kLfos + 1 + kLinks> shown {};
    std::array<Voice, kSlots> voices; uint64_t clock = 0, strikes = 0;
    std::array<int, 128> stack {}; int stackSize = 0; bool pedal = false; float lastPitch = -1;
    float bendTo = 0, bend = 0, wheelTo = 0, wheel = 0, touchTo = 0, touch = 0;
    float dip = 1, hold = 0; float stepFm = 0, stepPitch = 0;
    std::array<HalfBand, 3> down[2]; std::array<float, kBuf> bufL {}, bufR {}, monoA {}, noiseBuf {};
    std::array<std::array<float, kBuf + 1>, kOps> opOut {};                // [0] is the sample before the chunk
    std::array<std::array<float, 32>, 2> pad {}; int padPos = 0; float dcX[2] {}, dcY[2] {}, endX[2] {}, endY[2] {}, dcR = .999f, endR = .9999f, endFast = .99f;
    uint32_t seed = 0x1234567;
    const SampleRef *sample = nullptr, *next = nullptr, *retired = nullptr; bool pending = false; std::array<int, kMaxSlices> slices {}; int sliceCount = 1; std::array<float, kBuf> smpL {}, smpR {}; std::atomic<float> playhead { -1 };
    std::atomic<float> peakL { 0 }, peakR { 0 }, limit { 0 }; std::atomic<int> count { 0 }; std::array<std::atomic<float>, kOps> light {};
    std::array<std::atomic<float>, kScope> scope {}; std::atomic<int> scopePos { 0 };

    float p (int i) const { return now[(size_t) i]; }
    int choice (int i) const { return (int) now[(size_t) i]; }

    void reset() {
        for (auto& v : voices) v = Voice {}; for (auto& ch : down) for (auto& h : ch) h.reset(); for (auto& x : pad) x.fill (0);
        for (int c = 0; c < 2; ++c) dcX[c] = dcY[c] = endX[c] = endY[c] = 0; mutation.reset(); spectral.reset(); fx.reset(); kick.reset(); rolling = false; lastKick = -1e9; lowest = lowestBefore = -1; stackSize = 0; pedal = false; lastPitch = -1; last = {}; push = {}; freeTurns = {}; for (auto& x : shown) x = 0; dip = 1; hold = 0; stepFm = stepPitch = 0; peakL = peakR = limit = 0; count = 0;
    }
    bool sounding() const { for (auto& v : voices) if (v.active()) return true; return false; }
    bool ringing() const { return sounding() || spectral.sounding() || fx.sounding() || kick.sounding(); }
    /** the value of a parameter once the macros have moved it */
    void aim (int i) {
        float push = 0; for (int r = 0; r < kRoutes; ++r) if (routes[(size_t) r].param == i) push += raw[(size_t) (P_MACRO + r / 8)] * routes[(size_t) r].depth;
        const float from = morphs ? between (i) : raw[(size_t) i]; target[(size_t) i] = push == 0 ? from : toReal (i, std::clamp (toNorm (i, from) + push, 0.f, 1.f));
    }
    // ------------------------------------------------------------ morph: every knob travels at its own scale. What only one of the two sounds has fades out before the middle or in after it; the choices change there, at the middle
    static int switchOf (int i) {                              // the switch without which this level is silent
        if (i < P_ALGO) return i % op::Count == op::Level ? opParam (i / op::Count, op::On) : -1;
        switch (i) { case P_SLEVEL: return P_SON; case P_MMIX: return P_MON; case P_SPCMIX: return P_SPC; case P_CRUSHMIX: return P_CRUSH; case P_COMBMIX: return P_COMB; case P_PHASMIX: return P_PHAS; case P_PUNCHAMT: return P_PUNCH; case P_DLYMIX: return P_DLY; case P_REVMIX: return P_REV; default: return -1; }
    }
    float between (int i) const {
        const float a = raw[(size_t) i], b = other.values[(size_t) i], m = raw[P_MORPH]; if (i == P_QUALITY || i == P_BEND || ofPlayer (i) || (i >= P_MACRO && i <= P_MACRO_LAST)) return a;
        if (i == P_SPC || i == P_SPCSIZE) { const auto [on, size] = spectralFor (raw.data(), other.values.data()); return i == P_SPC ? (float) on : (float) size; }
        if (! paramTable()[(size_t) i].smoothed()) return m < .5f ? a : b;
        float na = toNorm (i, a), nb = toNorm (i, b); if (const int s = switchOf (i); s >= 0) { if (raw[(size_t) s] == 0) na = 0; if (other.values[(size_t) s] == 0) nb = 0; if (s != P_SPC && (na == 0) != (nb == 0) && (raw[(size_t) s] == 0) != (other.values[(size_t) s] == 0)) return toReal (i, m < .5f ? na * (1 - 2 * m) : nb * (2 * m - 1)); }
        if (i >= P_DEPTH && i <= P_DEPTH_LAST && ! (own.links[(size_t) (i - P_DEPTH)] == other.links[(size_t) (i - P_DEPTH)])) return m < .5f ? a * (1 - 2 * m) : b * (2 * m - 1);
        return m <= 0 ? a : m >= 1 ? b : toReal (i, na + m * (nb - na));
    }
    void aimAll() {
        for (int i = 0; i < P_COUNT; ++i) aim (i); const bool past = morphs && raw[P_MORPH] >= .5f; if (past == there) return; there = past; const auto& s = past ? other : own; mutation.steps = s.steps; for (int k = 0; k < kLinks; ++k) if (! (links[(size_t) k] == s.links[(size_t) k])) link (k, s.links[(size_t) k]);
    }
    void put (int i, float v) { raw[(size_t) i] = sanitise (i, v); if (morphs && (i == P_MORPH || ! paramTable()[(size_t) i].smoothed())) { aimAll(); return; } aim (i); if (i >= P_MACRO && i < P_MACRO + kMacros) for (int k = 0; k < 8; ++k) if (const int to = routes[(size_t) ((i - P_MACRO) * 8 + k)].param; to >= 0) aim (to); }
    static bool afterVoices (int i) { return (i >= P_SPC && i < P_LFO) || i == P_VOLUME || i >= P_CRUSHCLEAN; }                   // still heard when the last voice has gone, if a tail rings
    void settle() { const bool tail = ringing(); for (int i = 0; i < P_COUNT; ++i) if (! tail || ! afterVoices (i)) now[(size_t) i] = before[(size_t) i] = target[(size_t) i]; bend = bendTo; wheel = wheelTo; touch = touchTo; }

    // ------------------------------------------------------------ notes
    void start (Voice& v, int note, float vel, float from) {
        v = Voice {}; v.note = note; v.velocity = vel; v.held = true; v.age = ++clock; v.pitch = from >= 0 && p (P_GLIDE) > .0005f ? from : (float) note; v.sweep = 1; v.mover.velocity = vel; v.mover.note = (float) note; v.mover.strike ((uint32_t) v.age * 40503u); last = v.mover;
        for (int o = 0; o < kOps; ++o) { v.env[(size_t) o].trigger(); v.phase[(size_t) o] = (uint32_t) (int64_t) (atStart (v, opParam (o, op::Phase), p (opParam (o, op::Phase))) / 360.f * 4294967296.0); }
        v.fenv.trigger(); startSample (v);
    }
    const SampleData* audio() const { return sample != nullptr && sample->data != nullptr && sample->data->frames > 0 ? sample->data.get() : nullptr; }
    void startSample (Voice& v) {
        v.reading = false; v.smpAmp = 0; const auto* s = audio(); if (s == nullptr || ! choice (P_SON)) return; v.sliced = choice (P_SMODE) == Slices; v.at = 0;
        if (v.sliced) { const int k = v.note - choice (P_SROOT); if (k < 0 || k >= sliceCount) return; v.from = slices[(size_t) k]; v.to = k + 1 < sliceCount ? slices[(size_t) k + 1] : s->frames; }
        else { const float a = atStart (v, P_SSTART, target[P_SSTART]), b = atStart (v, P_SEND, target[P_SEND]); v.from = (double) std::min (a, b) * s->frames; v.to = (double) std::max (a, b) * s->frames; }
        if (v.to - v.from < 16) return; v.reading = true; v.senv.kill(); v.senv.trigger();
    }
    /** Mono with a sample that starts over at each note: a new voice, so that the old position can fade. */
    bool ownVoice() const { if (choice (P_KICK) != NoKick && choice (P_PLAY) == Mono) return true; return choice (P_SON) && audio() != nullptr && (choice (P_PLAY) == Mono || choice (P_SMODE) == Slices); }
    void swapSample() { if (! pending) return; pending = false; retired = sample; sample = next; next = nullptr; for (auto& v : voices) v.reading = false; if (sample) setSlices (sample->slices.data(), (int) sample->slices.size()); playhead = -1; }
    void setSlices (const int* s, int n) { const auto* a = audio(); const int frames = a ? a->frames : 0; sliceCount = 1; slices[0] = 0; for (int i = 0; i < n && sliceCount < kMaxSlices; ++i) if (s[i] > slices[(size_t) sliceCount - 1] && s[i] < frames) slices[(size_t) sliceCount++] = s[i]; }
    bool fromNote() const { return choice (P_MSTART) == WithNote || choice (P_SHRED); }
    void on (int note, float vel) {
        if (note < 0 || note > 127) return; if (vel <= 0) { off (note); return; }
        if (const int kicks = (int) target[P_KICK]; kicks != NoKick) { if (kicks == OnKeys && note < 24) { strikeKick (0); return; } const double at = mutation.position(); if (at - lowSince > 4 || at < lowSince) { lowestBefore = lowest; lowest = -1; lowSince = at; } if (lowest < 0 || note < lowest) lowest = note; }
        if (! sounding()) { spectral.firstNote(); settle(); mutation.firstNote (fromNote()); } else if (fromNote()) { bool down = false; for (auto& v : voices) down |= v.active() && (v.held || v.sustained); if (! down) mutation.firstNote (true); }
        const float from = lastPitch; lastPitch = (float) note;
        if (choice (P_PLAY) != Poly) {
            for (int i = 0; i < stackSize; ++i) if (stack[(size_t) i] == note) { std::copy (stack.begin() + i + 1, stack.begin() + stackSize, stack.begin() + i); --stackSize; break; }
            const bool overlapping = stackSize > 0; if (stackSize < 128) stack[(size_t) stackSize++] = note;
            Voice* current = nullptr; for (auto& v : voices) if (v.active() && v.fadeStep >= 0) current = &v;
            if (current && (current->held || current->sustained) && ! ownVoice()) {
                current->note = note; current->held = true; if (! overlapping || choice (P_PLAY) == Mono) { current->velocity = current->mover.velocity = vel; strike (*current); } current->mover.note = (float) note;
                return;
            }
            if (current) steal (*current); start (slot(), note, vel, from); return;
        }
        for (auto& v : voices) if (v.active() && v.note == note && v.fadeStep >= 0) steal (v);                                  // the same key again
        int used = 0; for (auto& v : voices) used += v.active() && v.fadeStep >= 0;
        for (const int most = choice (P_VOICES) + 1; used >= most; --used) {
            Voice* victim = nullptr; const auto rank = [] (const Voice& v) { return (v.held || v.sustained ? 1ull << 60 : 0) + v.age; };      // released notes first, then the oldest
            for (auto& v : voices) if (v.active() && v.fadeStep >= 0 && (! victim || rank (v) < rank (*victim))) victim = &v;
            if (! victim) break; steal (*victim);
        }
        start (slot(), note, vel, from);
    }
    void strike (Voice& v) { v.sweep = 1; v.swept = 0; for (auto& e : v.env) e.trigger(); v.fenv.trigger(); v.mover.strike ((uint32_t) ++strikes * 40503u + 7u); }
    /** A step of the sequencer plays the held notes again. */
    void again() {
        const bool sampled = choice (P_SON) && audio() != nullptr; const uint64_t last = clock;
        for (auto& v : voices) if (v.active() && (v.held || v.sustained) && v.fadeStep >= 0 && v.age <= last) {
            if (sampled) { if (v.fresh) continue; const int note = v.note; const float vel = v.velocity, from = v.pitch; const bool held = v.held, sus = v.sustained; steal (v); auto& w = slot(); start (w, note, vel, from); w.held = held; w.sustained = sus; }
            else if (! v.fresh) strike (v);
        }
    }
    void steal (Voice& v) { v.fadeStep = -1.f / (float) (.003 * rate); }
    Voice& slot() { Voice* best = &voices[0]; for (auto& v : voices) { if (! v.active()) return v; if (v.fadeStep < 0 && (best->fadeStep >= 0 || v.fade < best->fade)) best = &v; } return *best; }
    Kick::Settings kickSettings() const { return { choice (P_KNOTE), choice (P_KLENGTH), p (P_KDROP), p (P_KTIME), p (P_KCLICK), p (P_KDRIVE), p (P_KLEVEL), p (P_KDUCK) }; }
    /** As late as the voices, so that a kick and a bass asked for at the same time come out together. */
    void strikeKick (int after) { const int low = lowest < 0 ? lowestBefore : lowestBefore < 0 ? lowest : std::min (lowest, lowestBefore); kick.strike (after + latencyFor (rate, p (P_SPC) > 0, choice (P_SPCSIZE)) + (choice (P_CRUSHCLEAN) ? 10 : 0), Kick::landing (choice (P_KNOTE), low), mutation.tempo(), kickSettings()); }
    void letGo (Voice& v) { v.held = false; if (pedal) { v.sustained = true; return; } v.sustained = false; for (auto& e : v.env) e.release(); v.fenv.release(); v.mover.env.release(); if (choice (P_SMODE) != OneShot || choice (P_SLOOP) != NoLoop) v.senv.release(); }
    void off (int note) {
        if (stackSize > 0) {
            const bool top = stack[(size_t) (stackSize - 1)] == note; for (int i = 0; i < stackSize; ++i) if (stack[(size_t) i] == note) { std::copy (stack.begin() + i + 1, stack.begin() + stackSize, stack.begin() + i); --stackSize; break; }
            if (top && stackSize > 0 && choice (P_PLAY) != Poly) {                                                               // back to the key still held
                const int back = stack[(size_t) (stackSize - 1)]; lastPitch = (float) back;
                for (auto& v : voices) if (v.active() && v.held && v.fadeStep >= 0) { if (ownVoice()) { const float vel = v.velocity, from = v.pitch; steal (v); start (slot(), back, vel, from); break; } v.note = back; v.mover.note = (float) back; if (choice (P_PLAY) == Mono) strike (v); }
                return;
            }
        }
        for (auto& v : voices) if (v.active() && v.held && v.note == note) letGo (v);
    }
    void allOff() { pedal = false; stackSize = 0; for (auto& v : voices) if (v.active() && (v.held || v.sustained)) letGo (v); }

    // ------------------------------------------------------------ the matrix
    void sortLinks() {                                            // voice lines first in `places`, the others from the end; lines that move the same knob side by side
        voiceLinks = commonLinks = 0; const auto fill = [this] (bool own, int& count, int from) { for (int k = 0; k < kLinks; ++k) if (links[(size_t) k].on() && ofVoice (links[(size_t) k].param) == own) { bool first = true; for (int j = 0; j < k; ++j) first = first && links[(size_t) j].param != links[(size_t) k].param; if (first) for (int j = k; j < kLinks; ++j) if (links[(size_t) j].on() && links[(size_t) j].param == links[(size_t) k].param) places[(size_t) (from + count++)] = j; } };
        fill (true, voiceLinks, 0); fill (false, commonLinks, voiceLinks);
    }
    void link (int k, const Link& l) { links[(size_t) k] = l; sortLinks(); push[(size_t) k] = 0; was.fill (NAN); for (auto& v : voices) { v.push[(size_t) k] = 0; v.was.fill (NAN); } }
    using Values = std::array<float, kSources>;
    Values read (const Mover& m) const {
        Values x {}; for (int l = 0; l < kLfos; ++l) { const auto q = [&] (int f) { return now[(size_t) lfoParam (l, f)]; }; const float rise = q (lfo::Rise); const bool own = q (lfo::Start) > 0; x[(size_t) (Lfo1 + l)] = lfoShape ((int) q (lfo::Shape), (own ? m.turns[(size_t) l] : songTurns[(size_t) l]) + q (lfo::Phase) / 360.f, (own ? m.seed : 77u) + (uint32_t) l * 977u) * (rise > .0015f ? std::min (1.f, m.age / rise) : 1.f); }
        x[ModEnv] = m.env.v; x[FromVelocity] = m.velocity; x[FromWheel] = wheel; x[FromTouch] = touch; x[FromBend] = bend; x[FromKey] = std::clamp ((m.note - 60) / 36, -1.f, 1.f); x[FromRandom] = chosen (m.seed + 3u); return x;
    }
    float adds (int k, const Values& x) const { const auto& l = links[(size_t) k]; const float depth = now[(size_t) (P_DEPTH + k)] * x[(size_t) l.source]; if (l.via == NoSource) return depth; const float by = x[(size_t) l.via]; const bool both = l.via <= Lfo4 || l.via >= FromBend; return depth * (both ? .5f + .5f * by : by); }
    static float moved (int i, float real, float by) { return by == 0 ? real : toReal (i, std::clamp (toNorm (i, real) + by, 0.f, 1.f)); }
    float atStart (const Voice& v, int param, float real) const { float by = 0; for (int k = 0; k < voiceLinks; ++k) if (links[(size_t) places[(size_t) k]].param == param) by += adds (places[(size_t) k], read (v.mover)); return moved (param, real, by); }
    void advance (Mover& m, float dt) { m.age += dt; const double beats = mutation.tempo() / 60 * dt; for (int l = 0; l < kLfos; ++l) { const double length = lfoBeats (choice (lfoParam (l, lfo::Speed))); m.turns[(size_t) l] += length > 0 ? beats / length : p (lfoParam (l, lfo::Rate)) * dt; } m.env.step (dt, p (P_MENVA), p (P_MENVD), p (P_MENVS), p (P_MENVR), choice (P_MCURVE)); }
    /** Puts the moved values in place of the knobs, for the lines from..to of `places`; `putBack` gives them back. */
    void lay (int from, int to, const Values& x, std::array<float, kLinks>& smooth, std::array<float, kLinks>& past, bool fresh, float k) {
        for (int a = from; a < to;) {
            const int first = places[(size_t) a]; const auto i = (size_t) links[(size_t) first].param; float by = 0;
            for (; a < to && links[(size_t) places[(size_t) a]].param == (int) i; ++a) { const int j = places[(size_t) a]; auto& s = smooth[(size_t) j]; const float want = adds (j, x); s = fresh ? want : s + k * (want - s); if (std::abs (s - want) < 1e-5f) s = want; by += s; }
            keep[(size_t) first] = now[i]; keepBefore[(size_t) first] = before[i]; const float v = moved ((int) i, now[i], by); auto& w = past[(size_t) first]; before[i] = fresh || std::isnan (w) ? v : w; now[i] = w = v;
        }
    }
    void putBack (int from, int to) { int done = -1; for (int a = from; a < to; ++a) { const int j = places[(size_t) a], i = links[(size_t) j].param; if (i == done) continue; done = i; now[(size_t) i] = keep[(size_t) j]; before[(size_t) i] = keepBefore[(size_t) j]; } }

    // ------------------------------------------------------------ sound
    static bool heard (const Envelope& e, float sustain) { return e.stage == Envelope::Attack || (e.stage == Envelope::Decay && sustain > 0) || e.v > 2e-5f; }
    float noise() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float) (int32_t) seed * (1.f / 2147483648.f); }

    /** The sample of one voice into smpL and smpR. False when it has nothing left to play. */
    bool readSample (Voice& v, int n, int m, float srate, float st) {
        const auto* s = audio(); if (s == nullptr || ! v.reading) return false;
        const float dt = (float) (n / rate), env = v.senv.step (dt, p (P_SA), p (P_SD), p (P_SS), p (P_SR), choice (P_SCURVE)), level = p (P_SLEVEL) * p (P_SLEVEL); if (! v.sliced) v.to = std::max ((double) std::max (now[P_SSTART], now[P_SEND]) * s->frames, v.from + 16);
        const bool tracked = ! v.sliced && choice (P_STRACK); const double step = s->rate / srate * std::exp2 ((st - (tracked ? (float) choice (P_SROOT) : v.pitch) + p (P_STUNE) + p (P_SFINE) * .01f) / 12.);
        int lv = 0; for (double x = step; x > 1.0001 && lv + 1 < (int) s->levels.size(); x *= .5) ++lv; const auto& data = s->levels[(size_t) lv]; const double scale = 1. / (1 << lv);
        const double size = v.to - v.from; const bool back = choice (P_SREV); int loop = choice (P_SLOOP); double a = 0, b = size;
        if (loop != NoLoop && ! v.sliced) { const double la = std::clamp ((double) std::min (p (P_SLSTART), p (P_SLEND)) * s->frames - v.from, 0., size), lb = std::clamp ((double) std::max (p (P_SLSTART), p (P_SLEND)) * s->frames - v.from, 0., size); a = back ? size - lb : la; b = back ? size - la : lb; }
        if (b - a < 32) { if (b + 32 <= size) b = a + 32; else { a = std::max (0., size - 32); b = size; } } const double wide = b - a, fade = loop == Forward ? std::min (wide * .5, std::max (wide * .5 * p (P_SLFADE), 8.)) : 0, period = loop == PingPong ? 2 * wide : wide - fade;
        const auto& sinc = Sinc::get(); const float edge = (float) (std::min (.0015 * s->rate, size * .25)); float w[Sinc::kTaps]; const int channels = s->channels; const float *x0 = data.ch[0].data() + SampleData::kPad, *x1 = data.ch[channels - 1].data() + SampleData::kPad;
        const auto fetch = [&] (double u, float g, float& l, float& r) { const double q = (back ? v.to - 1 - u : v.from + u) * scale; const int i = (int) std::floor (q); if (i < -12 || i >= data.frames + 12) return; sinc.weights ((float) (q - i), w); l += g * Sinc::run (x0 + i, w); if (channels > 1) r += g * Sinc::run (x1 + i, w); };
        const bool done = loop == NoLoop && v.at + step * m >= size; const float a0 = v.smpAmp, a1 = done ? 0 : env * level, inv = 1.f / (float) m;
        const float b0 = before[P_SPAN], b1 = p (P_SPAN); double u = v.at;
        for (int i = 0; i < m; ++i) {
            float l = 0, r = 0, g = 1;
            if (loop == Forward) { while (u >= b) u -= period; const double into = u - (b - fade); if (into > 0) { const float f = (float) (into / fade); fetch (u, std::sqrt (1 - f), l, r); fetch (a + into, std::sqrt (f), l, r); } else fetch (u, 1, l, r); }
            else if (loop == PingPong) { while (u >= a + period) u -= period; fetch (u <= b ? u : 2 * b - u, 1, l, r); }
            else { if (u > size - edge) g = std::max (0.f, (float) ((size - u) / edge)); fetch (u, g, l, r); }
            if (channels == 1) r = l; const float t = (float) (i + 1) * inv, amp = a0 + (a1 - a0) * t, pan = b0 + (b1 - b0) * t; smpL[(size_t) i] = amp * std::min (1.f, 1 - pan) * l; smpR[(size_t) i] = amp * std::min (1.f, 1 + pan) * r; u += step;
        }
        v.at = u; v.smpAmp = a1; if (done || (! heard (v.senv, p (P_SS)))) v.reading = false; return true;
    }
    float where (const Voice& v) const { const auto* s = audio(); if (! s || ! v.reading) return -1; const double size = v.to - v.from; double u = v.at; if (choice (P_SLOOP) == PingPong) { const double la = v.sliced ? 0 : std::clamp ((double) std::min (p (P_SLSTART), p (P_SLEND)) * s->frames - v.from, 0., size), lb = v.sliced ? size : std::clamp ((double) std::max (p (P_SLSTART), p (P_SLEND)) * s->frames - v.from, 0., size), b = choice (P_SREV) ? size - la : lb; if (u > b) u = 2 * b - u; } return (float) std::clamp ((choice (P_SREV) ? v.to - u : v.from + u) / s->frames, 0., 1.); }

    /** The mouth: four resonances side by side, whose places glide from one vowel to the next. */
    void speak (Voice& v, float* L, float* R, int m, float srate, float env) {
        struct Vowel { float hz[4], db[4]; }; static constexpr Vowel vowels[5] { { { 325, 700, 2530, 3500 }, { 0, -8, -22, -26 } }, { { 430, 820, 2700, 3500 }, { 0, -6, -20, -24 } }, { { 800, 1200, 2900, 3900 }, { 0, -3, -14, -20 } }, { { 420, 1700, 2600, 3500 }, { 0, -6, -10, -17 } }, { { 280, 2200, 3000, 3900 }, { 0, -7, -9, -15 } } };
        const float at = 4 * std::clamp (p (P_VOWEL) + env * p (P_VOWENV), 0.f, 1.f), size = semis (p (P_VOWSIZE)), q = 4 * std::exp2 (2.6f * p (P_VOWSHARP)), k1 = 1 / q, make = .9f * std::sqrt (q), inv = 1.f / (float) m; const int i0 = std::min ((int) at, 3); const float f = at - (float) i0; const auto &a = vowels[i0], &b = vowels[i0 + 1];
        const bool first = v.mouthK <= 0; const float k0 = first ? k1 : v.mouthK, w0 = before[P_VOWMIX], w1 = p (P_VOWMIX); if (first) for (auto& c : v.mouth) for (auto& s : c) s = {};
        float g0[4], g1[4], l0[4], l1[4];
        for (size_t j = 0; j < 4; ++j) { g1[j] = std::tan (kPi * std::min (a.hz[j] * std::pow (b.hz[j] / a.hz[j], f) * size / srate, .45f)); l1[j] = make * std::pow (10.f, (a.db[j] + f * (b.db[j] - a.db[j])) / 20); g0[j] = first ? g1[j] : v.mouthG[j]; l0[j] = first ? l1[j] : v.mouthA[j]; v.mouthG[j] = g1[j]; v.mouthA[j] = l1[j]; } v.mouthK = k1;
        for (int i = 0; i < m; ++i) {
            const float t = (float) (i + 1) * inv, k = k0 + t * (k1 - k0), w = w0 + t * (w1 - w0); float y[2] {};
            for (int j = 0; j < 4; ++j) { const float g = g0[j] + t * (g1[j] - g0[j]), c = 1 / (1 + g * (g + k)), l = (l0[j] + t * (l1[j] - l0[j])) * k * (j & 1 ? -1.f : 1.f); y[0] += l * v.mouth[0][j].run (L[i], g, k, c).bp; y[1] += l * v.mouth[1][j].run (R[i], g, k, c).bp; }      // neighbours in opposite phase: no hole between them
            L[i] += w * (y[0] - L[i]); R[i] += w * (y[1] - R[i]);
        }
    }

    /** One voice, n output samples (n * os inner samples), added to bufL and bufR. */
    void voice (Voice& v, int n, int os, int algoMask) {
        const auto& waves = Waves::get(); const int m = n * os; const float dt = (float) (n / rate), srate = (float) (rate * os), inv = 1.f / (float) m;
        const auto& routing = algorithm (choice (P_ALGO));
        // pitch
        const float glide = p (P_GLIDE), aim = (float) v.note + stepPitch; v.pitch = glide > .0005f ? aim + (v.pitch - aim) * std::exp (-dt * 4 / glide) : aim;
        const float sweep = v.sweep; if (const int c = choice (P_PCURVE); c == Exp) { v.sweep *= std::exp (-dt * 5 / p (P_PDEC)); v.swept = 1; } else { v.swept = std::min (1.f, v.swept + dt / p (P_PDEC)); v.sweep = 1 - bent (c, v.swept); }
        const float st = v.pitch + p (P_PITCH) + bend * p (P_BEND) + p (P_PENV) * .5f * (sweep + v.sweep), hz = 440.f * semis (st - 69), base = hz / srate;
        // envelopes and levels, ramped over the chunk
        const float velAmp = 1 - p (P_VELAMP) * (1 - v.velocity * v.velocity), fm = p (P_FM) * (1 - p (P_VELFM) * (1 - v.velocity)) + wheel * p (P_WHEELFM) * 2, push = std::max (0.f, fm + stepFm * (stepFm > 0 ? 1.6f : fm));
        std::array<float, kOps> a0 = v.amp, a1; bool alive = false; float inc[kOps]; std::array<float, kOps> x0 = v.index, x1; int modes[kOps]; int carriers = 0;
        for (int o = 0; o < kOps; ++o) {
            const auto q = [&] (int f) { return p (opParam (o, f)); }; const size_t s = (size_t) o;
            const float e = v.env[s].step (dt, q (op::A), q (op::D), q (op::S), q (op::R), choice (P_CURVE + o)), l = q (op::Level); a1[s] = e * l * l; modes[o] = choice (opParam (o, op::Mode));
            inc[o] = std::min (base * q (op::Ratio) * semis (q (op::Fine) * .01f), .49f); x1[s] = q (op::Mod) * push;
            if ((algoMask >> o & 1) && (routing.carriers >> o & 1)) { ++carriers; alive |= heard (v.env[s], q (op::S)); }
        }
        alive |= heard (v.env[0], p (opParam (0, op::S))) && (p (P_SUB) > 0 || p (P_NOISE) > 0);
        if (v.fresh) { a0.fill (0); x0 = x1; }
        v.amp = a1; v.index = x1;
        // operators, from the last to the first: a modulator is always ready before what it modulates
        const bool crossed = (x0[0] > 0 || x1[0] > 0) && (algoMask & 3) == 3;      // operator 1 also modulates operator 2, one sample late
        opOut[0][0] = v.crossMem;
        struct Source { const float* x; float g, dg; int mode; };
        struct Run { float fb, mix, step; const float *t0, *t1; int shape, sources; Source list[kOps]; } runs[kOps];
        const auto setup = [&] (int o) {
            auto& r = runs[o]; const int shape = choice (opParam (o, op::Wave)); const float fbk = std::clamp (p (opParam (o, op::Feedback)) + (o == 0 ? .5f * stepFm : 0.f), 0.f, 1.f), fb = fbk * fbk * .35f;
            const int mods = (routing.mod[o] & algoMask) | (crossed && o == 1 ? 1 : 0); float spread = inc[o];
            for (int k = 0; k < kOps; ++k) if ((mods >> k & 1) && modes[k] <= FM) spread += .5f * std::max (x0[(size_t) k], x1[(size_t) k]) * std::max (a0[(size_t) k], a1[(size_t) k]) * inc[k];
            const float level = shape == Sine ? 0.f : std::clamp (std::log2 (2048.f * std::min (spread, .5f)) + 1, 0.f, (float) Waves::kLevels - 1.001f); const int lv = (int) level;
            r = { fb, level - (float) lv, inc[o] * 4294967296.f, waves.table (shape, lv), waves.table (shape, shape == Sine ? 0 : lv + 1), shape, 0, {} };
            for (int k = 0; k < kOps; ++k) if (mods >> k & 1) {
                const auto depth = [&] (float x) { return modes[k] == PM ? x / (2 * kPi) : modes[k] == FM ? x * inc[k] * 4294967296.f : std::min (x / 8, 1.f); }; const float g0 = depth (x0[(size_t) k]), g1 = depth (x1[(size_t) k]);
                r.list[r.sources++] = { opOut[(size_t) k].data() + (k < o ? 0 : 1), g0, (g1 - g0) * inv, modes[k] };
            }
        };
        const auto runOp = [&] (int o, int from, int to) {
            const size_t s = (size_t) o; const auto& r = runs[o]; auto* out = opOut[s].data() + 1; uint32_t ph = v.phase[s]; float y1 = v.last[s], y2 = v.last2[s];
            for (int i = from; i < to; ++i) {
                float pm = r.fb * (y1 + y2), step = r.step, am = 1;
                for (int c = 0; c < r.sources; ++c) { const auto& q = r.list[c]; const float x = q.x[i], depth = q.g + q.dg * (float) i; switch (q.mode) { case PM: pm += depth * x; break; case FM: step += depth * x; break; case AM: am *= 1 - depth * .5f * (1 - x); break; default: am *= 1 - depth + depth * x; } }
                const uint32_t at = ph + (uint32_t) (int64_t) (pm * 4294967296.f); float y = Waves::read (r.t0, at); if (r.shape != Sine) y += r.mix * (Waves::read (r.t1, at) - y);
                ph += (uint32_t) (int64_t) step; y2 = y1; y1 = y; const float a = a0[s] + (a1[s] - a0[s]) * (float) (i + 1) * inv; out[i] = y * am * a;
            }
            v.phase[s] = ph; v.last[s] = y1; v.last2[s] = y2;
        };
        for (int o = 0; o < kOps; ++o) if (algoMask >> o & 1) setup (o);
        for (int o = kOps - 1; o >= (crossed ? 2 : 0); --o) if (algoMask >> o & 1) runOp (o, 0, m);
        if (crossed) for (int i = 0; i < m; ++i) { runOp (1, i, i + 1); runOp (0, i, i + 1); }       // these two hear each other, one sample apart
        v.crossMem = (algoMask & 1) ? opOut[0][(size_t) m] : 0;
        const bool sampled = readSample (v, n, m, srate, st); alive |= v.reading;
        // carriers to stereo
        std::array<float, kBuf> L, R; std::fill_n (L.begin(), m, 0.f); std::fill_n (R.begin(), m, 0.f); const float norm = 1 / std::sqrt ((float) std::max (carriers, 1));  const float e0 = before[P_FMOUT] * before[P_FMOUT], e1 = p (P_FMOUT) * p (P_FMOUT);
        for (int o = 0; o < kOps; ++o) if ((algoMask & routing.carriers) >> o & 1) {
            const float b0 = before[(size_t) opParam (o, op::Pan)], b1 = p (opParam (o, op::Pan)), l0 = e0 * norm * std::min (1.f, 1 - b0), r0 = e0 * norm * std::min (1.f, 1 + b0), dl = (e1 * norm * std::min (1.f, 1 - b1) - l0) * inv, dr = (e1 * norm * std::min (1.f, 1 + b1) - r0) * inv; const auto* x = opOut[(size_t) o].data() + 1;
            for (int i = 0; i < m; ++i) { L[(size_t) i] += (l0 + dl * (float) i) * x[i]; R[(size_t) i] += (r0 + dr * (float) i) * x[i]; }
        }
        const auto addSample = [&] { for (int i = 0; i < m; ++i) { L[(size_t) i] += smpL[(size_t) i]; R[(size_t) i] += smpR[(size_t) i]; } }; if (sampled && choice (P_SROUTE) == 0) addSample();
        // fold, drive, then the sub (kept clean) and the noise. Both stages are transparent at zero.
        if (const float f1 = p (P_FOLD), f0 = before[P_FOLD]; f1 > 0 || f0 > 0) for (int i = 0; i < m; ++i) {
            const float f = f0 + (f1 - f0) * (float) i * inv, g = (1 + 9 * f * f) * .25f, w = std::min (f * 8, 1.f);
            for (auto* x : { &L[(size_t) i], &R[(size_t) i] }) { const float y = Waves::read (waves.sine.data(), (uint32_t) (int64_t) (*x * g * 4294967296.f)); *x += w * (y - *x); }
        }
        if (const float d1 = p (P_DRIVE), d0 = before[P_DRIVE]; d1 > 0 || d0 > 0) for (int i = 0; i < m; ++i) {
            const float d = d0 + (d1 - d0) * (float) i * inv, g = 1 + 30 * d * d * d, w = std::min (d * 8, 1.f), out = 1 / softTanh (std::min (g, 3.f) * .8f) * .8f;
            for (auto* x : { &L[(size_t) i], &R[(size_t) i] }) *x += w * (softTanh (*x * g) * out - *x);
        }
        const float subTo = p (P_SUB) * p (P_SUB) * v.env[0].v, noiseTo = p (P_NOISE) * p (P_NOISE) * v.env[0].v;
        if (subTo > 0 || v.subAmp > 0) {
            const float f = base * (choice (P_SUBOCT) ? .25f : .5f); const int shape = choice (P_SUBWAVE); const float lv = std::clamp (std::log2 (2048.f * f) + 1, 0.f, (float) Waves::kLevels - 1.f);
            const float* t = waves.table (shape, shape == Sine ? 0 : (int) std::ceil (lv)); const auto step = (uint32_t) (int64_t) (f * 4294967296.f);
            for (int i = 0; i < m; ++i) { const float y = Waves::read (t, v.subPhase) * (v.subAmp + (subTo - v.subAmp) * (float) (i + 1) * inv); v.subPhase += step; L[(size_t) i] += y; R[(size_t) i] += y; }
        }
        if (noiseTo > 0 || v.noiseAmp > 0) {
            const float hzn = 200.f * std::pow (110.f, p (P_NOISECOL)), c = 1 - std::exp (-2 * kPi * std::min (hzn / srate, .45f)), gain = std::sqrt ((float) os) * (1 + 3 * (1 - p (P_NOISECOL)));
            for (int i = 0; i < m; ++i) { const float a = gain * (v.noiseAmp + (noiseTo - v.noiseAmp) * (float) (i + 1) * inv); v.noiseLp[0] += c * (noise() - v.noiseLp[0]); v.noiseLp[1] += c * (noise() - v.noiseLp[1]); L[(size_t) i] += a * v.noiseLp[0]; R[(size_t) i] += a * v.noiseLp[1]; }
        }
        v.subAmp = subTo; v.noiseAmp = noiseTo;
        // filter
        const float fe = v.fenv.step (dt, p (P_FA), p (P_FD), p (P_FS), p (P_FR), choice (P_FCURVE));
        if (const int type = choice (P_FTYPE); type != FOff) {
            const float cut = p (P_CUT) * semis (std::clamp (fe * p (P_FENV) + p (P_FKEY) * (v.pitch - 60) + touch * p (P_TOUCHCUT), -120.f, 120.f)), res = p (P_RES);
            const auto to = Svf::Coef::make (std::clamp (cut, 16.f, 21000.f), res, srate); const auto from = v.fresh ? to : v.coef; v.coef = to; const float trim = 1 - .45f * res;
            const float o1 = type == LP12 || type == LP24 ? std::clamp ((cut - 15000) / 4900, 0.f, 1.f) : 0.f, o0 = v.fresh ? o1 : v.open; v.open = o1;      // a low-pass opened fully lets everything through
            for (int c = 0; c < 2; ++c) { auto* x = c ? R.data() : L.data(); auto& f1 = v.flt[c][0]; auto& f2 = v.flt[c][1];
                for (int i = 0; i < m; ++i) {
                    const float w = (float) (i + 1) * inv, g = from.g + w * (to.g - from.g), k = from.k + w * (to.k - from.k), a = 1 / (1 + g * (g + k)), in = x[i]; const auto o = f1.run (in, g, k, a);
                    switch (type) { case LP12: x[i] = trim * o.lp; break; case LP24: x[i] = trim * f2.run (o.lp, g, 1.6f, 1 / (1 + g * (g + 1.6f))).lp; break; case BP: x[i] = o.bp * std::max (k, .5f); break; case HP: x[i] = trim * o.hp; break; default: x[i] = o.lp + o.hp; }
                    if (o0 > 0 || o1 > 0) x[i] += (o0 + (o1 - o0) * w) * (in - x[i]);
                } }
        }
        if (p (P_VOWMIX) > 0 || before[P_VOWMIX] > 0) speak (v, L.data(), R.data(), m, srate, fe); else v.mouthK = 0;
        if (sampled && choice (P_SROUTE) == 1) addSample();
        // level, and the fade of a stolen voice
        const float f0 = v.fade; if (v.fadeStep < 0) v.fade = std::max (0.f, v.fade + v.fadeStep * (float) n);
        for (int i = 0; i < m; ++i) { const float g = velAmp * (f0 + (v.fade - f0) * (float) (i + 1) * inv); bufL[(size_t) i] += g * L[(size_t) i]; bufR[(size_t) i] += g * R[(size_t) i]; }
        v.fresh = false; const bool waits = ((choice (P_MRETRIG) && choice (P_MON)) || choice (P_SHRED)) && (v.held || v.sustained) && v.fadeStep >= 0;       // a held note stays for the next step
        if (v.fade <= 0 || ! (alive || waits)) v = Voice {};
    }

    void chunk (float* L, float* R, int n) {
        const float dt = (float) (n / rate); before = now;
        // smoothing: about 5 ms; choices wait for a short dip of the output when something is sounding
        const float k = 1 - std::exp (-dt / .005f); const auto& table = paramTable(); bool waiting = false; const bool heard = sounding(), rings = ringing();
        for (int i = 0; i < P_COUNT; ++i) {
            const size_t s = (size_t) i; if (now[s] == target[s]) continue; const bool busy = afterVoices (i) ? rings : heard;
            if (table[s].smoothed() && busy) { now[s] += k * (target[s] - now[s]); if (std::abs (target[s] - now[s]) < 1e-5f * (table[s].max - table[s].min)) now[s] = target[s]; }
            else if (busy && needsDip (i) && dip > 0) waiting = true;
            else { if (busy && needsDip (i)) hold = .002f; now[s] = target[s]; }
        }
        if (pending) { if (! heard || dip <= 0) { swapSample(); hold = .002f; } else waiting = true; }
        bend += k * (bendTo - bend); wheel += k * (wheelTo - wheel); touch += k * (touchTo - touch); if (std::abs (wheel - wheelTo) < 1e-5f) wheel = wheelTo;
        const auto curve = [] (float x) { return x * x * (3 - 2 * x); }; const float d0 = curve (dip);
        if (! waiting && hold > 0) hold -= dt; else dip = std::clamp (dip + (waiting ? -1 : 1) * dt / .003f, 0.f, 1.f);        // stays shut while the filters flush
        for (int l = 0; l < kLfos; ++l) { const double turn = lfoBeats (choice (lfoParam (l, lfo::Speed))); auto& f = freeTurns[(size_t) l]; if (turn <= 0) f = std::fmod (f + p (lfoParam (l, lfo::Rate)) * dt, 1048576.); songTurns[(size_t) l] = turn > 0 ? mutation.position() / turn : f; }
        const float quick = 1 - std::exp (-dt / .0012f); if (commonLinks > 0) lay (voiceLinks, voiceLinks + commonLinks, read (last), push, was, false, quick);
        const int stages = choice (P_QUALITY), os = 1 << stages, m = n * os; std::fill_n (bufL.begin(), m, 0.f); std::fill_n (bufR.begin(), m, 0.f);
        int mask = 0; for (int o = 0; o < kOps; ++o) if (choice (opParam (o, op::On))) mask |= 1 << o;
        const bool shreds = choice (P_SHRED) > 0; Mutation::Settings cutting { shreds || choice (P_MON) > 0, p (P_MMIX), p (P_MAMT), p (P_MCHANCE), p (P_MCHAOS), choice (P_MLEN), choice (P_MRATE), p (P_MSWING), p (P_MHUMAN), p (P_MSMOOTH), p (P_MLOW), p (P_MDECAY), p (P_MRISE), p (P_MWIDTH), p (P_MSHIFT), p (P_MRES), p (P_MSWEEP), shreds || choice (P_MNOTES) > 0, shreds || choice (P_MRETRIG) > 0, p (P_BLO), p (P_BHI) };
        if (shreds) { const auto lane = [&] (int i, bool shaped) { return Shred::Lane { p (i), kShredLengths[choice (i + 1)], shaped ? choice (i + 2) : 0, choice (i + (shaped ? 3 : 2)) }; }; cutting.shred = { true, choice (P_SHKEEP) > 0, p (P_SHCUT), p (P_SHMOVE), choice (P_SHNUMBER), 1 << choice (P_SHBARS), choice (P_SHTAKE), p (P_SHNOTES), p (P_MSWING), p (P_MHUMAN), lane (P_SHTONE, true), lane (P_SHFM, true), lane (P_SHBAND, false) }; }
        const auto live = mutation.begin (n, cutting); stepFm += (1 - std::exp (-dt / .0015f)) * (live.fm - stepFm); if (std::abs (stepFm - live.fm) < 1e-4f) stepFm = live.fm; stepPitch = live.pitch; if (live.fired) again();
        int alive = 0; float env[kOps] {}; uint64_t newest = 0;
        for (auto& v : voices) if (v.active()) { if (v.age > newest) newest = v.age; }
        for (auto& v : voices) if (v.active()) {
            const bool latest = v.age == newest; advance (v.mover, dt); if (latest) { last = v.mover; }
            if (voiceLinks > 0) { lay (0, voiceLinks, read (v.mover), v.push, v.was, v.fresh, quick); if (latest) for (int a = 0; a < voiceLinks; ++a) { const auto j = (size_t) places[(size_t) a]; push[j] = v.push[j]; } } voice (v, n, os, mask); 
            if (v.active()) { ++alive; if (latest) playhead = where (v); if (latest) for (int o = 0; o < kOps; ++o) env[o] = (mask >> o & 1) ? v.env[(size_t) o].v : 0; } if (voiceLinks > 0) putBack (0, voiceLinks);
        }
        if (newest == 0) { last.env.release(); advance (last, dt); for (int a = 0; a < voiceLinks; ++a) push[(size_t) places[(size_t) a]] = 0; }
        { const auto x = read (last); for (int l = 0; l < kLfos; ++l) { const auto s = (size_t) l; const bool own = choice (lfoParam (l, lfo::Start)) == WithNote; const double t = (own ? last.turns[s] : songTurns[s]) + p (lfoParam (l, lfo::Phase)) / 360; shown[s] = (float) (t - std::floor (t)); shown[s + kLfos] = x[s + Lfo1]; } shown[2 * kLfos] = x[ModEnv]; for (int k2 = 0; k2 < kLinks; ++k2) shown[(size_t) (2 * kLfos + 1 + k2)] = links[(size_t) k2].on() ? push[(size_t) k2] : 0.f; }
        if (alive == 0) playhead = -1; count = alive; for (int o = 0; o < kOps; ++o) light[(size_t) o] = env[o];
        for (int c = 0; c < 2; ++c) { auto* x = c ? bufR.data() : bufL.data(); for (int s = stages - 1; s >= 0; --s) down[c][(size_t) s].run (x, n << s); }
        // master: volume, DC removal, alignment, and a limiter curve that leaves everything under -2 dB untouched
        static constexpr int early[4] { 21, 3, 1, 0 }; const float g0 = gain (before[P_VOLUME]) * d0, g1 = gain (now[P_VOLUME]) * curve (dip); float pl = 0, pr = 0, over = 0; int sp = scopePos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) {
            for (int c = 0; c < 2; ++c) {
                auto& at = (c ? bufR : bufL)[(size_t) i]; const float x = at; float y = x - dcX[c] + dcR * dcY[c]; dcX[c] = x; if (std::abs (y) < 1e-15f) y = 0; dcY[c] = y;
                pad[(size_t) c][(size_t) padPos] = y; at = pad[(size_t) c][(size_t) ((padPos - early[stages]) & 31)];
            }
            padPos = (padPos + 1) & 31;
        }
        if (choice (P_KICK) == OnBeats && rolling) {                                   // the beat that falls inside this chunk
            const double at = mutation.position(), step = mutation.tempo() / 60 / rate, beat = std::ceil (at - 1e-4); if (at < lastBeat - .01 || at > lastBeat + .1) lastKick = -1e9; lastBeat = at;
            if (beat != lastKick && beat - at < n * step - 1e-9) { lastKick = beat; strikeKick (std::max (0, (int) std::lround ((beat - at) / step))); }
        }
        bool down = false; for (const auto& v : voices) down |= v.active() && (v.held || v.sustained); const double beat = mutation.position(); mutation.run (bufL.data(), bufR.data(), n, cutting);
        spectral.run (bufL.data(), bufR.data(), n, { choice (P_SPC) > 0, choice (P_SPCSIZE), p (P_SPCMIX), choice (P_SPCFREEZE) > 0, p (P_SPCHOLD), p (P_SPCBLUR), p (P_SPCISO), p (P_SPCFORM), p (P_SPCSTRETCH), p (P_SPCSCRAM), choice (P_SPCRATE), p (P_SPCMOVE), p (P_SPCDENS) }, beat, mutation.tempo() / 60 / rate, down);
        Fx::Settings f; f.order = choice (P_FXORDER); f.crushClean = choice (P_CRUSHCLEAN) > 0; f.combClean = choice (P_COMBCLEAN) > 0; for (int k = 0; k < Fx::kUnits; ++k) f.place[(size_t) k] = choice (P_PLACE + k); f.crush = choice (P_CRUSH) > 0; f.crushMix = p (P_CRUSHMIX); f.bits = p (P_CRUSHBITS); f.hold = p (P_CRUSHRATE);
        f.comb = choice (P_COMB) > 0; f.combMix = p (P_COMBMIX); f.tune = p (P_COMBTUNE); f.ring = p (P_COMBRING); f.combTone = p (P_COMBTONE);
        f.phaser = choice (P_PHAS) > 0; f.phaserMix = p (P_PHASMIX); f.sweep = p (P_PHASRATE); f.depth = p (P_PHASDEPTH); f.resonance = p (P_PHASRES);
        f.punch = choice (P_PUNCH) > 0; f.amount = p (P_PUNCHAMT); f.attack = p (P_PUNCHATT); f.release = p (P_PUNCHREL); f.eq = choice (P_EQ) > 0; f.low = p (P_EQLOW); f.mid = p (P_EQMID); f.midAt = p (P_EQFREQ); f.high = p (P_EQHIGH);
        f.stereo = choice (P_WIDE) > 0; f.width = p (P_WIDTH); f.monoUnder = p (P_WIDEMONO); f.delay = choice (P_DLY) > 0; f.delayMix = p (P_DLYMIX); f.time = choice (P_DLYTIME); f.repeat = p (P_DLYFB); f.delayTone = p (P_DLYTONE); f.spread = p (P_DLYSPREAD); f.delayDuck = p (P_DLYDUCK);
        f.reverb = choice (P_REV) > 0; f.reverbMix = p (P_REVMIX); f.size = p (P_REVSIZE); f.decay = p (P_REVDECAY); f.damp = p (P_REVDAMP); f.cut = p (P_REVCUT); f.before = p (P_REVPRE); f.reverbDuck = p (P_REVDUCK);
        fx.run (bufL.data(), bufR.data(), n, f, std::max (0.f, lastPitch < 0 ? 60.f : lastPitch) + stepPitch, mutation.tempo()); const bool thump = kick.sounding() || choice (P_KICK) != NoKick; if (thump) kick.run (bufL.data(), bufR.data(), kickOut.data(), n, p (P_KDUCK));
        for (int i = 0; i < n; ++i) {
            const float g = (g0 + (g1 - g0) * (float) (i + 1) / (float) n); float out[2];
            for (int c = 0; c < 2; ++c) {
                float& x = (c ? bufR : bufL)[(size_t) i]; float z = x - endX[c] + (std::abs (x) < 1e-5f ? endFast : endR) * endY[c]; endX[c] = x; if (std::abs (z) < 1e-15f) z = 0; endY[c] = z; float y = g * z + (thump ? kickOut[(size_t) i] : 0.f);          // cuts and effects can leave an offset of their own; .6 Hz while it sounds, and it empties at once in a silence
                const float a = std::abs (y); if (a > .8f) { over = std::max (over, a - .8f); y = std::copysign (.8f + .19f * std::tanh ((a - .8f) / .19f), y); } out[c] = y;
            }
            L[i] = out[0]; R[i] = out[1]; pl = std::max (pl, std::abs (out[0])); pr = std::max (pr, std::abs (out[1])); scope[(size_t) sp].store (.5f * (out[0] + out[1]), std::memory_order_relaxed); sp = (sp + 1) & (kScope - 1);
        }
        scopePos.store (sp, std::memory_order_relaxed); const float fall = std::exp (-dt / .18f); peakL = std::max (pl, peakL * fall); peakR = std::max (pr, peakR * fall); limit = std::max (std::min (over, 1.f), limit * fall);
        if (commonLinks > 0) putBack (voiceLinks, voiceLinks + commonLinks);
    }
    static float gain (float db) { return db <= -60 ? 0.f : std::pow (10.f, db / 20); }
};

Engine::Engine() : d (std::make_unique<Impl>()) {
    Waves::get(); Sinc::get(); Edge::get(); const auto& t = paramTable(); for (int i = 0; i < P_COUNT; ++i) d->raw[(size_t) i] = d->target[(size_t) i] = t[(size_t) i].def; d->settle();
    for (auto& ch : d->down) { ch[0].design (18, 9.); ch[1].design (6, 9.); ch[2].design (4, 9.); }
}
Engine::~Engine() = default;
void Engine::prepare (double sr) { d->rate = std::clamp (sr, 8000., 768000.); d->dcR = std::exp (-2 * kPi * 6 / (float) d->rate); d->endFast = std::exp (-2 * kPi * 80 / (float) d->rate); d->endR = std::exp (-2 * kPi * .6f / (float) d->rate); d->mutation.prepare (d->rate); d->spectral.prepare (d->rate); d->fx.prepare (d->rate); d->kick.prepare (d->rate); d->reset(); d->settle(); }
int Engine::latencyFor (double sr, bool spectral, int size) { return kLatency + (spectral ? Spectral::samples (size, sr) : 0); }
int Engine::latencySamples() const { return latencyFor (d->rate, d->target[P_SPC] > 0, (int) d->target[P_SPCSIZE]); }
void Engine::setParam (int i, float v) { if (i >= 0 && i < P_COUNT) d->put (i, v); }
void Engine::loadState (const float* v) { for (int i = 0; i < P_COUNT; ++i) d->raw[(size_t) i] = sanitise (i, v[i]); d->aimAll(); }
std::pair<bool, int> Engine::spectralFor (const float* a, const float* b) { const bool first = a[P_SPC] > 0, second = b != nullptr && b[P_SPC] > 0; return { first || second, (int) (first || ! second ? a[P_SPCSIZE] : b[P_SPCSIZE]) }; }
MorphSound Engine::blended() const { MorphSound s = d->there ? d->other : d->own; for (int i = 0; i < P_COUNT; ++i) s.values[(size_t) i] = d->morphs ? d->between (i) : d->raw[(size_t) i]; if (s.values[P_SPCMIX] <= 0) s.values[P_SPC] = 0; return s; }
void Engine::setMorph (const MorphSound* s) { d->morphs = s != nullptr; if (s) d->other = *s; if (d->there) { d->there = false; d->mutation.steps = d->own.steps; for (int k = 0; k < kLinks; ++k) d->link (k, d->own.links[(size_t) k]); } d->aimAll(); }
float Engine::param (int i) const { return d->raw[(size_t) i]; }
float Engine::effective (int i) const { return d->target[(size_t) i]; }
void Engine::setStep (int i, const Step& s) { if (i < 0 || i >= kSteps) return; d->own.steps[(size_t) i] = s; if (! d->there) d->mutation.steps[(size_t) i] = s; }
void Engine::setRoute (int i, const Route& r) { if (i < 0 || i >= kRoutes) return; const int old = std::exchange (d->routes[(size_t) i], r).param; if (old >= 0) d->aim (old); if (r.param >= 0) d->aim (r.param); }
void Engine::setLink (int i, const Link& l) { if (i < 0 || i >= kLinks) return; d->own.links[(size_t) i] = l; if (! d->there && ! (d->links[(size_t) i] == l)) d->link (i, l); if (d->morphs) d->aim (P_DEPTH + i); }
void Engine::transport (double bpm, double ppq, bool playing) { d->rolling = playing; d->mutation.transport (bpm, ppq, playing); }
void Engine::noteOn (int n, float v) { d->on (n, std::min (v, 1.f)); }
void Engine::noteOff (int n) { d->off (n); }
void Engine::sustain (bool down) { d->pedal = down; if (! down) for (auto& v : d->voices) if (v.active() && v.sustained && ! v.held) d->letGo (v); }
void Engine::pitchBend (float b) { d->bendTo = std::clamp (b, -1.f, 1.f); }
void Engine::modWheel (float w) { d->wheelTo = std::clamp (w, 0.f, 1.f); }
void Engine::pressure (float w) { d->touchTo = std::clamp (w, 0.f, 1.f); }
void Engine::setSample (const SampleRef* s) { d->next = s; d->pending = true; if (! d->sounding()) d->swapSample(); }
const SampleRef* Engine::takeRetired() { return std::exchange (d->retired, nullptr); }
bool Engine::readyForSample() const { return ! d->pending && d->retired == nullptr; }
void Engine::setSlices (const int* s, int n) { d->setSlices (s, n); }
void Engine::allNotesOff() { d->allOff(); }
void Engine::panic() { d->reset(); if (d->pending && d->retired == nullptr) d->swapSample(); }
void Engine::render (float* L, float* R, int n) { while (n > 0) { const int k = std::min (n, kChunk); d->chunk (L, R, k); L += k; R += k; n -= k; } }
int Engine::activeVoices() const { return d->count; }
void Engine::meters (float* o) const { o[0] = d->peakL; o[1] = d->peakR; o[2] = (float) d->count.load(); o[3] = d->limit; for (int i = 0; i < kOps; ++i) o[4 + i] = d->light[(size_t) i]; o[4 + kOps] = d->playhead; o[5 + kOps] = d->mutation.shownStep; o[6 + kOps] = d->mutation.shownAction; for (size_t i = 0; i < d->shown.size(); ++i) o[(size_t) kSound + i] = d->shown[i]; const auto& s = d->mutation.shred; const bool on = d->raw[P_SHRED] > 0; o[kShown] = on ? s.shownPlace.load() : -1.f; o[kShown + 1] = s.shownNumber; o[kShown + 2] = on ? s.shownTone.load() : 0.f; o[kShown + 3] = on ? s.shownFm.load() : 0.f; o[kShown + 4] = s.shownCount; for (int i = 0; i < kShredSlices; ++i) o[kShown + 5 + i] = s.shown[(size_t) i]; }
const std::atomic<float>* Engine::scope() const { return d->scope.data(); }
int Engine::scopePos() const { return d->scopePos; }
}

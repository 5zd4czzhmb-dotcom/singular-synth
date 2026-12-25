#include "vortex/Engine.h"
#include "Dsp.h"
#include <bit>

namespace vortex {
namespace {
constexpr int kSlots = Engine::kMaxVoices + 8;               // the extra ones let stolen voices fade out
constexpr int kMaxOs = 8, kBuf = kChunk * kMaxOs;
constexpr int kLatency = 21;                                 // the same at every oversampling setting, so the host never has to re-align

struct Voice {
    int note = -1; bool held = false, sustained = false; uint64_t age = 0;
    float velocity = 0, pitch = 60, fade = 1, fadeStep = 0, sweep = 0;     // fadeStep < 0: stolen, on its way out
    std::array<Envelope, kOps> env; Envelope fenv;
    std::array<uint32_t, kOps> phase {}; std::array<float, kOps> last {}, last2 {}, amp {}, index {}; uint32_t subPhase = 0;
    float subAmp = 0, noiseAmp = 0, crossMem = 0; std::array<float, 2> noiseLp {};
    Svf flt[2][2]; Svf::Coef coef { 0, 2, 1 }; bool fresh = true;
    bool active() const { return note >= 0; }
};
bool needsDip (int i) {                                      // choices that would click if they changed under a sounding note
    if (i < P_ALGO) { const int f = i % op::Count; return f == op::On || f == op::Wave || f == op::Mode; }
    return i == P_ALGO || i == P_SUBWAVE || i == P_SUBOCT || i == P_FTYPE || i == P_QUALITY;
}
}

struct Engine::Impl {
    double rate = 48000; std::array<float, P_COUNT> target {}, now {}, before {};    // what was asked, the smoothed value, the value a chunk ago
    std::array<Voice, kSlots> voices; uint64_t clock = 0;
    std::array<int, 128> stack {}; int stackSize = 0; bool pedal = false; float lastPitch = -1;
    float bendTo = 0, bend = 0, wheelTo = 0, wheel = 0, touchTo = 0, touch = 0;
    float dip = 1, hold = 0; 
    std::array<HalfBand, 3> down[2]; std::array<float, kBuf> bufL {}, bufR {}, monoA {}, noiseBuf {};
    std::array<std::array<float, kBuf + 1>, kOps> opOut {};                // [0] is the sample before the chunk
    std::array<std::array<float, 32>, 2> pad {}; int padPos = 0; float dcX[2] {}, dcY[2] {}, dcR = .999f;
    uint32_t seed = 0x1234567;
    std::atomic<float> peakL { 0 }, peakR { 0 }, limit { 0 }; std::atomic<int> count { 0 }; std::array<std::atomic<float>, kOps> light {};
    std::array<std::atomic<float>, kScope> scope {}; std::atomic<int> scopePos { 0 };

    float p (int i) const { return now[(size_t) i]; }
    int choice (int i) const { return (int) now[(size_t) i]; }

    void reset() {
        for (auto& v : voices) v = Voice {}; for (auto& ch : down) for (auto& h : ch) h.reset(); for (auto& x : pad) x.fill (0);
        for (int c = 0; c < 2; ++c) dcX[c] = dcY[c] = 0; stackSize = 0; pedal = false; lastPitch = -1; dip = 1; hold = 0; peakL = peakR = limit = 0; count = 0;
    }
    bool sounding() const { for (auto& v : voices) if (v.active()) return true; return false; }
    void settle() { now = before = target; bend = bendTo; wheel = wheelTo; touch = touchTo; }

    // ------------------------------------------------------------ notes
    void start (Voice& v, int note, float vel, float from) {
        v = Voice {}; v.note = note; v.velocity = vel; v.held = true; v.age = ++clock; v.pitch = from >= 0 && p (P_GLIDE) > .0005f ? from : (float) note; v.sweep = 1;
        for (int o = 0; o < kOps; ++o) { v.env[(size_t) o].trigger(); v.phase[(size_t) o] = (uint32_t) (int64_t) (p (opParam (o, op::Phase)) / 360.f * 4294967296.0); }
        v.fenv.trigger();
    }
    void on (int note, float vel) {
        if (note < 0 || note > 127) return; if (vel <= 0) { off (note); return; }
        if (! sounding()) settle();
        const float from = lastPitch; lastPitch = (float) note;
        if (choice (P_PLAY) != Poly) {
            for (int i = 0; i < stackSize; ++i) if (stack[(size_t) i] == note) { std::copy (stack.begin() + i + 1, stack.begin() + stackSize, stack.begin() + i); --stackSize; break; }
            const bool overlapping = stackSize > 0; if (stackSize < 128) stack[(size_t) stackSize++] = note;
            Voice* current = nullptr; for (auto& v : voices) if (v.active() && v.fadeStep >= 0) current = &v;
            if (current && (current->held || current->sustained)) {
                current->note = note; current->held = true; if (! overlapping || choice (P_PLAY) == Mono) { current->velocity = vel; current->sweep = 1; for (auto& e : current->env) e.trigger(); current->fenv.trigger(); }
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
    void steal (Voice& v) { v.fadeStep = -1.f / (float) (.003 * rate); }
    Voice& slot() { Voice* best = &voices[0]; for (auto& v : voices) { if (! v.active()) return v; if (v.fadeStep < 0 && (best->fadeStep >= 0 || v.fade < best->fade)) best = &v; } return *best; }
    void letGo (Voice& v) { v.held = false; if (pedal) { v.sustained = true; return; } v.sustained = false; for (auto& e : v.env) e.release(); v.fenv.release(); }
    void off (int note) {
        if (stackSize > 0) {
            const bool top = stack[(size_t) (stackSize - 1)] == note; for (int i = 0; i < stackSize; ++i) if (stack[(size_t) i] == note) { std::copy (stack.begin() + i + 1, stack.begin() + stackSize, stack.begin() + i); --stackSize; break; }
            if (top && stackSize > 0 && choice (P_PLAY) != Poly) {                                                               // back to the key still held
                const int back = stack[(size_t) (stackSize - 1)]; lastPitch = (float) back;
                for (auto& v : voices) if (v.active() && v.held && v.fadeStep >= 0) { v.note = back; if (choice (P_PLAY) == Mono) { for (auto& e : v.env) e.trigger(); v.fenv.trigger(); v.sweep = 1; } }
                return;
            }
        }
        for (auto& v : voices) if (v.active() && v.held && v.note == note) letGo (v);
    }
    void allOff() { pedal = false; stackSize = 0; for (auto& v : voices) if (v.active() && (v.held || v.sustained)) letGo (v); }

    // ------------------------------------------------------------ sound
    static bool heard (const Envelope& e, float sustain) { return e.stage == Envelope::Attack || (e.stage == Envelope::Decay && sustain > 0) || e.v > 2e-5f; }
    float noise() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float) (int32_t) seed * (1.f / 2147483648.f); }

    /** One voice, n output samples (n * os inner samples), added to bufL and bufR. */
    void voice (Voice& v, int n, int os, int algoMask) {
        const auto& waves = Waves::get(); const int m = n * os; const float dt = (float) (n / rate), srate = (float) (rate * os), inv = 1.f / (float) m;
        const auto& routing = algorithm (choice (P_ALGO));
        // pitch
        const float glide = p (P_GLIDE); v.pitch = glide > .0005f ? (float) v.note + (v.pitch - (float) v.note) * std::exp (-dt * 4 / glide) : (float) v.note;
        const float sweep = v.sweep; v.sweep *= std::exp (-dt * 5 / p (P_PDEC));
        const float st = v.pitch + bend * p (P_BEND) + p (P_PENV) * .5f * (sweep + v.sweep), hz = 440.f * semis (st - 69), base = hz / srate;
        // envelopes and levels, ramped over the chunk
        const float velAmp = 1 - p (P_VELAMP) * (1 - v.velocity * v.velocity), fm = p (P_FM) * (1 - p (P_VELFM) * (1 - v.velocity)) + wheel * p (P_WHEELFM) * 2;
        std::array<float, kOps> a0 = v.amp, a1; bool alive = false; float inc[kOps]; std::array<float, kOps> x0 = v.index, x1; int modes[kOps]; int carriers = 0;
        for (int o = 0; o < kOps; ++o) {
            const auto q = [&] (int f) { return p (opParam (o, f)); }; const size_t s = (size_t) o;
            const float e = v.env[s].step (dt, q (op::A), q (op::D), q (op::S), q (op::R)), l = q (op::Level); a1[s] = e * l * l; modes[o] = choice (opParam (o, op::Mode));
            inc[o] = std::min (base * q (op::Ratio) * semis (q (op::Fine) * .01f), .49f); x1[s] = q (op::Mod) * fm;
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
            auto& r = runs[o]; const int shape = choice (opParam (o, op::Wave)); const float fbk = p (opParam (o, op::Feedback)), fb = fbk * fbk * .35f;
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
        // carriers to stereo
        std::array<float, kBuf> L, R; std::fill_n (L.begin(), m, 0.f); std::fill_n (R.begin(), m, 0.f); const float norm = 1 / std::sqrt ((float) std::max (carriers, 1));
        for (int o = 0; o < kOps; ++o) if ((algoMask & routing.carriers) >> o & 1) {
            const float b0 = before[(size_t) opParam (o, op::Pan)], b1 = p (opParam (o, op::Pan)), l0 = norm * std::min (1.f, 1 - b0), r0 = norm * std::min (1.f, 1 + b0), dl = (norm * std::min (1.f, 1 - b1) - l0) * inv, dr = (norm * std::min (1.f, 1 + b1) - r0) * inv; const auto* x = opOut[(size_t) o].data() + 1;
            for (int i = 0; i < m; ++i) { L[(size_t) i] += (l0 + dl * (float) i) * x[i]; R[(size_t) i] += (r0 + dr * (float) i) * x[i]; }
        }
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
        const float fe = v.fenv.step (dt, p (P_FA), p (P_FD), p (P_FS), p (P_FR));
        if (const int type = choice (P_FTYPE); type != FOff) {
            const float cut = p (P_CUT) * semis (std::clamp (fe * p (P_FENV) + p (P_FKEY) * (v.pitch - 60) + touch * p (P_TOUCHCUT), -120.f, 120.f)), res = p (P_RES);
            const auto to = Svf::Coef::make (std::clamp (cut, 16.f, 21000.f), res, srate); const auto from = v.fresh ? to : v.coef; v.coef = to; const float trim = 1 - .45f * res;
            for (int c = 0; c < 2; ++c) { auto* x = c ? R.data() : L.data(); auto& f1 = v.flt[c][0]; auto& f2 = v.flt[c][1];
                for (int i = 0; i < m; ++i) {
                    const float w = (float) (i + 1) * inv, g = from.g + w * (to.g - from.g), k = from.k + w * (to.k - from.k), a = 1 / (1 + g * (g + k)); const auto o = f1.run (x[i], g, k, a);
                    switch (type) { case LP12: x[i] = trim * o.lp; break; case LP24: x[i] = trim * f2.run (o.lp, g, 1.6f, 1 / (1 + g * (g + 1.6f))).lp; break; case BP: x[i] = o.bp * std::max (k, .5f); break; case HP: x[i] = trim * o.hp; break; default: x[i] = o.lp + o.hp; }
                } }
        }
        // level, and the fade of a stolen voice
        const float f0 = v.fade; if (v.fadeStep < 0) v.fade = std::max (0.f, v.fade + v.fadeStep * (float) n);
        for (int i = 0; i < m; ++i) { const float g = velAmp * (f0 + (v.fade - f0) * (float) (i + 1) * inv); bufL[(size_t) i] += g * L[(size_t) i]; bufR[(size_t) i] += g * R[(size_t) i]; }
        v.fresh = false; if (v.fade <= 0 || ! alive) v = Voice {};
    }

    void chunk (float* L, float* R, int n) {
        const float dt = (float) (n / rate); before = now;
        // smoothing: about 5 ms; choices wait for a short dip of the output when something is sounding
        const float k = 1 - std::exp (-dt / .005f); const auto& table = paramTable(); bool waiting = false; const bool busy = sounding();
        for (int i = 0; i < P_COUNT; ++i) {
            const size_t s = (size_t) i; if (now[s] == target[s]) continue;
            if (table[s].smoothed() && busy) { now[s] += k * (target[s] - now[s]); if (std::abs (target[s] - now[s]) < 1e-5f * (table[s].max - table[s].min)) now[s] = target[s]; }
            else if (busy && needsDip (i) && dip > 0) waiting = true;
            else { if (busy && needsDip (i)) hold = .002f; now[s] = target[s]; }
        }
        bend += k * (bendTo - bend); wheel += k * (wheelTo - wheel); touch += k * (touchTo - touch); if (std::abs (wheel - wheelTo) < 1e-5f) wheel = wheelTo;
        const auto curve = [] (float x) { return x * x * (3 - 2 * x); }; const float d0 = curve (dip);
        if (! waiting && hold > 0) hold -= dt; else dip = std::clamp (dip + (waiting ? -1 : 1) * dt / .003f, 0.f, 1.f);        // stays shut while the filters flush
        const int stages = choice (P_QUALITY), os = 1 << stages, m = n * os; std::fill_n (bufL.begin(), m, 0.f); std::fill_n (bufR.begin(), m, 0.f);
        int mask = 0; for (int o = 0; o < kOps; ++o) if (choice (opParam (o, op::On))) mask |= 1 << o;
        int alive = 0; float env[kOps] {}; uint64_t newest = 0;
        for (auto& v : voices) if (v.active()) { if (v.age > newest) newest = v.age; }
        for (auto& v : voices) if (v.active()) { const bool shown = v.age == newest; voice (v, n, os, mask); if (v.active()) { ++alive; if (shown) for (int o = 0; o < kOps; ++o) env[o] = (mask >> o & 1) ? v.env[(size_t) o].v : 0; } }
        count = alive; for (int o = 0; o < kOps; ++o) light[(size_t) o] = env[o];
        for (int c = 0; c < 2; ++c) { auto* x = c ? bufR.data() : bufL.data(); for (int s = stages - 1; s >= 0; --s) down[c][(size_t) s].run (x, n << s); }
        // master: volume, DC removal, alignment, and a limiter curve that leaves everything under -2 dB untouched
        static constexpr int early[4] { 21, 3, 1, 0 }; const float g0 = gain (before[P_VOLUME]) * d0, g1 = gain (now[P_VOLUME]) * curve (dip); float pl = 0, pr = 0, over = 0; int sp = scopePos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) {
            const float g = (g0 + (g1 - g0) * (float) (i + 1) / (float) n); float out[2];
            for (int c = 0; c < 2; ++c) {
                const float x = (c ? bufR : bufL)[(size_t) i]; float y = x - dcX[c] + dcR * dcY[c]; dcX[c] = x; if (std::abs (y) < 1e-15f) y = 0; dcY[c] = y;
                pad[(size_t) c][(size_t) padPos] = y; y = g * pad[(size_t) c][(size_t) ((padPos - early[stages]) & 31)];
                const float a = std::abs (y); if (a > .8f) { over = std::max (over, a - .8f); y = std::copysign (.8f + .19f * std::tanh ((a - .8f) / .19f), y); } out[c] = y;
            }
            padPos = (padPos + 1) & 31; L[i] = out[0]; R[i] = out[1]; pl = std::max (pl, std::abs (out[0])); pr = std::max (pr, std::abs (out[1])); scope[(size_t) sp].store (.5f * (out[0] + out[1]), std::memory_order_relaxed); sp = (sp + 1) & (kScope - 1);
        }
        scopePos.store (sp, std::memory_order_relaxed); const float fall = std::exp (-dt / .18f); peakL = std::max (pl, peakL * fall); peakR = std::max (pr, peakR * fall); limit = std::max (std::min (over, 1.f), limit * fall);
    }
    static float gain (float db) { return db <= -60 ? 0.f : std::pow (10.f, db / 20); }
};

Engine::Engine() : d (std::make_unique<Impl>()) {
    Waves::get(); const auto& t = paramTable(); for (int i = 0; i < P_COUNT; ++i) d->target[(size_t) i] = t[(size_t) i].def; d->settle();
    for (auto& ch : d->down) { ch[0].design (18, 9.); ch[1].design (6, 9.); ch[2].design (4, 9.); }
}
Engine::~Engine() = default;
void Engine::prepare (double sr) { d->rate = std::clamp (sr, 8000., 768000.); d->dcR = std::exp (-2 * kPi * 6 / (float) d->rate); d->reset(); d->settle(); }
int Engine::latencySamples() const { return kLatency; }
void Engine::setParam (int i, float v) { if (i >= 0 && i < P_COUNT) d->target[(size_t) i] = sanitise (i, v); }
void Engine::loadState (const float* v) { for (int i = 0; i < P_COUNT; ++i) d->target[(size_t) i] = sanitise (i, v[i]); }
float Engine::param (int i) const { return d->target[(size_t) i]; }
void Engine::noteOn (int n, float v) { d->on (n, std::min (v, 1.f)); }
void Engine::noteOff (int n) { d->off (n); }
void Engine::sustain (bool down) { d->pedal = down; if (! down) for (auto& v : d->voices) if (v.active() && v.sustained && ! v.held) d->letGo (v); }
void Engine::pitchBend (float b) { d->bendTo = std::clamp (b, -1.f, 1.f); }
void Engine::modWheel (float w) { d->wheelTo = std::clamp (w, 0.f, 1.f); }
void Engine::pressure (float w) { d->touchTo = std::clamp (w, 0.f, 1.f); }
void Engine::allNotesOff() { d->allOff(); }
void Engine::panic() { d->reset(); }
void Engine::render (float* L, float* R, int n) { while (n > 0) { const int k = std::min (n, kChunk); d->chunk (L, R, k); L += k; R += k; n -= k; } }
int Engine::activeVoices() const { return d->count; }
void Engine::meters (float* o) const { o[0] = d->peakL; o[1] = d->peakR; o[2] = (float) d->count.load(); o[3] = d->limit; for (int i = 0; i < kOps; ++i) o[4 + i] = d->light[(size_t) i]; }
const std::atomic<float>* Engine::scope() const { return d->scope.data(); }
int Engine::scopePos() const { return d->scopePos; }
}

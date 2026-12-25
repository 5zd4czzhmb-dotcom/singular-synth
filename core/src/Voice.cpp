#include "Voice.h"

namespace singular {

void Voice::allocate (float* m, int size) { for (int f = 0; f < kNumFilters; ++f) filters[f].allocate (m + f * 2 * size, size); }

void Voice::start (int n, float v, bool accent, float from, const TickContext& c, uint32_t seed) {
    rng = Rng (seed * 2654435761u + 12345u); for (int i = 0; i < 4; ++i) rng.next();
    noteNum = n; vel = v; curPitch = from; noteRandom = rng.bi(); age = 0;
    running = gateOn = true; killing = false; killGain = 1; firstTick = true;
    std::copy (c.real, c.real + P_VOICE_END, real);
    for (int i = 0; i < kNumOsc; ++i) oscs[i].start (real + oscp (i, 0), rng, true);
    subPh = real[P_SUB + sub::Phase]; subSig = subSmooth = 0;
    for (auto& f : filters) f.reset();
    for (auto& e : env) e.restart();
    for (int i = 0; i < kNumLfos; ++i) { lfoState[i].restart (rng); }
    walk.from = rng.bi(); walk.to = rng.bi(); walk.t = 0; shT = 1; shV = shS = 0; stepS = 0;
    std::fill (src, src + SrcCount, 0.f);
    src[SrcAccent] = accent ? 1.f : 0.f;
    amp.snap (0); subGain.snap (0);
}
void Voice::legato (int n, float v, bool accent) { noteNum = n; vel = v; gateOn = true; src[SrcAccent] = accent ? 1.f : 0.f; for (auto& e : env) e.gate (true); }
void Voice::release() { gateOn = false; for (auto& e : env) e.release(); }
void Voice::kill (float fs) { if (running && ! killing) { killing = true; gateOn = false; killStep = 1.f / (.004f * fs); } }
void Voice::hardStop() { running = gateOn = killing = false; for (auto& e : env) e.kill(); }

void Voice::modulate (const TickContext& c) {
    // ---- sources, computed from last tick's parameter values
    for (int i = 0; i < kNumLfos; ++i) {
        const float* p = real + lfop (i, 0);
        if (p[lfo::Retrig] > .5f) { if (! firstTick) src[SrcLfo1 + i] = lfoTick (lfoState[i], p, c.real + P_LFOPTS + i * kLfoPoints, c.bpm, c.dt, -1, rng);
                                    else src[SrcLfo1 + i] = lfoShape ((int) p[lfo::Wave], wrap01 (p[lfo::Phase]), c.real + P_LFOPTS + i * kLfoPoints, lfoState[i]) * p[lfo::Amount]; }
        else src[SrcLfo1 + i] = c.lfoValues[i];
    }
    for (int i = 0; i < kNumEnvs; ++i) src[SrcEnv1 + i] = env[i].tick (real + envp (i, 0), c.dt);
    const float* g = real + P_GEN;
    src[SrcRandom] = walk.tick (g[gen::RndRate], g[gen::RndSmooth], c.dt, rng);
    shT += c.dt * (g[gen::ShSync] > .5f ? c.bpm / 60.f / divisionBeats ((int) g[gen::ShDiv]) : g[gen::ShRate]);
    if (shT >= 1) { shT -= std::floor (shT); shV = rng.bi(); if (firstTick) shS = shV; }
    const float shSm = g[gen::ShSmooth]; shS += (shV - shS) * (shSm < .001f ? 1.f : 1 - std::exp (-c.dt / (.2f * shSm * shSm)));
    src[SrcSampleHold] = shS;
    const double pos = (c.playing ? c.beats : age * c.bpm / 60.0) / divisionBeats ((int) g[gen::StepDiv]);
    const float stepV = c.real[P_STEPS + ((long long) std::floor (pos + 1e-6) & (kNumSteps - 1))], stSm = g[gen::StepSmooth];
    if (firstTick) stepS = stepV;
    stepS += (stepV - stepS) * (stSm < .001f ? 1.f : 1 - std::exp (-c.dt / (.15f * stSm * stSm)));
    src[SrcSteps] = stepS;
    src[SrcVelocity] = vel; src[SrcKey] = ((float) noteNum - 60.f) * (1.f / 36.f); src[SrcNoteRandom] = noteRandom;
    for (int i = SrcWheel; i < SrcCount; ++i) src[i] = c.globals[i];

    // ---- destinations
    std::copy (c.norm, c.norm + P_VOICE_END, nrm);
    std::copy (c.real, c.real + P_VOICE_END, real);
    int touched[64]; int nt = 0;
    for (int r = 0; r < c.numRoutes; ++r) {
        const auto& m = c.routes[r];
        const float a = src[m.src] * m.amt * (m.macro >= 0 ? c.globals[SrcMacro1 + m.macro] : 1.f);
        bool seen = false; for (int t = 0; t < nt; ++t) if (touched[t] == m.dst) { seen = true; break; }
        if (! seen) { if (nt == 64) continue; touched[nt++] = m.dst; acc[m.dst] = 0; }
        acc[m.dst] += a;
    }
    for (int t = 0; t < nt; ++t) { const int d = touched[t]; nrm[d] = clampf (nrm[d] + acc[d], 0, 1); real[d] = toReal (d, nrm[d]); }
}

void Voice::process (const TickContext& c, float* outL, float* outR, int n) {
    if (! running) return;
    modulate (c);
    age += c.dt;
    const float inv = 1.f / (float) n;

    // ---- pitch
    const float glide = real[P_VOICE + vce::Glide];
    if (glide > .0008f) curPitch += ((float) noteNum - curPitch) * (1 - std::exp (-4.f * c.dt / glide)); else curPitch = (float) noteNum;
    const float pitch = curPitch + real[P_VOICE + vce::Pitch] + real[P_VOICE + vce::PitchEnv] * src[SrcEnv3] + c.bend + c.tune;
    const float hz = 440.f * std::exp2 ((pitch - 69.f) * (1.f / 12.f)), drift = real[P_VOICE + vce::Drift];
    for (int i = 0; i < kNumOsc; ++i) {
        const int from = (int) real[oscp (i, osc::Source)];
        oscs[i].prepare (real + oscp (i, 0), c.tables, hz, c.fsOs, n, drift, rng, from < kNumOsc ? oscs[from].increment() : from == 3 ? hz * std::exp2 (real[P_SUB + sub::Octave]) / c.fsOs : 0.f);
    }
    noiseGen.prepare (real + P_NOISE, c.fsOs, n);
    const float* sp = real + P_SUB;
    const float subInc = std::min (.4f, hz * std::exp2 (sp[sub::Octave]) / c.fsOs);
    const int subWave = (int) sp[sub::Wave]; const bool subDirect = sp[sub::Direct] > .5f;
    subGain.to (sp[sub::Level] * sp[sub::Level] * 1.1f, inv);
    const bool subOn = sp[sub::Level] > .001f || subGain.v > 1e-5f;

    // ---- filters
    const float acc_ = src[SrcAccent] * real[P_VOICE + vce::AccentAmt];
    bool fOn[2];
    for (int f = 0; f < kNumFilters; ++f) {
        const float* p = real + filtp (f, 0);
        fOn[f] = p[filt::On] > .5f;
        if (! fOn[f]) continue;
        // envelope: +-10 octaves at full amount; accents open the filter further
        const float oct = p[filt::Env] * 10.f * src[SrcEnv2] * (1 + .6f * acc_) + (f == 0 ? acc_ * .5f : 0.f) + p[filt::Key] * (pitch - 60.f) * (1.f / 12.f);
        filters[f].prepare ((int) p[filt::Type], clampf (p[filt::Cutoff] * std::exp2 (oct), 16.f, 21000.f), std::min (1.f, p[filt::Reso] + .12f * acc_), p[filt::Drive], p[filt::Sat],
                            p[filt::Mix], p[filt::Morph], c.fsOs, n);
    }

    // ---- sources
    float L[kTick * 2], R[kTick * 2], subBuf[kTick * 2];
    for (int i = 0; i < n; ++i) {
        float l = 0, r = 0;
        noiseGen.process (rng, l, r);
        float subWrap = -1; const float subPhase = subPh;
        if (subOn) {
            switch (subWave) {
                case 0: subSig = sin01 (subPh); break;
                case 1: subSig = 1 - 4 * std::fabs (wrap01 (subPh + .25f) - .5f); break;
                case 2: subSmooth += .25f * ((subPh < .5f ? .8f : -.8f) - subSmooth); subSig = subSmooth; break;
                default: subSig = tanhf_ (sin01 (subPh) * 2.2f) * .95f; break;
            }
        } else subSig = 0;
        subPh += subInc; if (subPh >= 1) { subPh -= 1; subWrap = subPh / subInc; }
        for (int o = kNumOsc - 1; o >= 0; --o) {
            if (! oscs[o].on) { oscs[o].sig = 0; oscs[o].wrapped = -1; continue; }
            float m = 0, w = -1;
            switch (oscs[o].sourceIndex()) {
                case 0: m = oscs[0].sig; w = oscs[0].wrapped; break;
                case 1: m = oscs[1].sig; w = oscs[1].wrapped; break;
                case 2: m = oscs[2].sig; w = oscs[2].wrapped; break;
                case 3: m = subOn ? subSig : sin01 (subPhase); w = subWrap; break;
                case 5: m = oscs[o].operatorTick (w); break;
                default: m = noiseGen.sig; break;
            }
            if (oscs[o].sourceIndex() == o) w = -1;
            oscs[o].process (m, w, rng, l, r);
        }
        const float s = subSig * subGain.next();
        if (subDirect) subBuf[i] = s; else { subBuf[i] = 0; l += s; r += s; }
        L[i] = l * .5f; R[i] = r * .5f;
    }
    if (c.real[P_ROUTE] > .5f && fOn[0] && fOn[1]) {                      // parallel
        float L2[kTick * 2], R2[kTick * 2];
        std::copy (L, L + n, L2); std::copy (R, R + n, R2);
        filters[0].process (L, R, n); filters[1].process (L2, R2, n);
        for (int i = 0; i < n; ++i) { L[i] = .7f * (L[i] + L2[i]); R[i] = .7f * (R[i] + R2[i]); }
    } else for (int f = 0; f < kNumFilters; ++f) if (fOn[f]) filters[f].process (L, R, n);

    // ---- amplifier
    const float vs = real[P_VOICE + vce::VelSens], lev = real[P_VOICE + vce::Level];
    amp.to (src[SrcEnv1] * lev * lev * lerp (1.f, vel * vel, vs) * (1 + .7f * acc_), inv);
    if (killing) {
        const float per = killStep / (float) c.os;
        for (int i = 0; i < n; ++i) { killGain = std::max (0.f, killGain - per); const float g = amp.next() * killGain; outL[i] += (L[i] + subBuf[i] * .5f) * g; outR[i] += (R[i] + subBuf[i] * .5f) * g; }
        if (killGain <= 0) hardStop();
    } else for (int i = 0; i < n; ++i) { const float g = amp.next(); outL[i] += (L[i] + subBuf[i] * .5f) * g; outR[i] += (R[i] + subBuf[i] * .5f) * g; }
    firstTick = false;
    if (! env[0].active() && std::fabs (amp.v) < 2e-4f) running = false;
}

} // namespace singular

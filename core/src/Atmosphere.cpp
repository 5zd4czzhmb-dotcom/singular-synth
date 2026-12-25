#include "Atmosphere.h"

namespace singular {

/** What tells the eight characters apart. */
struct AtmosphereMood {
    float tone[6];                       // drone partials, relative to the note
    float pitch[5];                      // grain transpositions, in semitones
    float bell[6], ring;                 // resonators, and how long they ring in seconds
    float fm, toneGain, grainGain, bellGain, creatureGain, windGain;
    float cutoff, windHz, backwards;     // Hz, Hz, chance of a grain playing in reverse
    float creatures; int kinds[4];       // how often, and which: 0 cricket, 1 leaf, 2 drop, 3 scrape, 4 chirp, 5 knock
};
static const AtmosphereMood kMoods[8] {
    // Forest: fifths and octaves, wood, crickets and leaves
    { { .5f, 1, 1.5f, 2, 3, 4 }, { 0, 12, -12, 7, 0 }, { 1, 2.76f, 5.4f, 3, 4.1f, 6.8f }, .35f, .9f, .75f, 1, .5f, 1, .5f, 2600, 900, .25f, 5, { 0, 1, 1, 5 } },
    // Deep: weight below, everything slow
    { { .5f, .5f, 1, 1, 1.5f, 2 }, { -12, -12, 0, -5, -24 }, { .5f, 1, 1.5f, 2, 2.5f, 3 }, 1.6f, .5f, 1.1f, .8f, .5f, .3f, .35f, 900, 260, .4f, 1.2f, { 5, 2, 5, 3 } },
    // Organic: throats and water
    { { .5f, 1, 1.25f, 1.5f, 2, 2.5f }, { 0, 3, -5, 12, -12 }, { 1, 1.6f, 2.3f, 3.4f, 4.3f, 5.9f }, .22f, 1.3f, .8f, 1.1f, .55f, .9f, .4f, 2000, 700, .3f, 5, { 2, 1, 2, 3 } },
    // Alien: ratios that belong to no scale
    { { 1, 1.414f, 2.13f, 2.76f, 3.9f, 5.4f }, { 6, 13, -11, 19, 1 }, { 1.31f, 2.21f, 3.87f, 5.12f, 7.3f, 9.1f }, 1.1f, 2.2f, .7f, .9f, .8f, .8f, .2f, 4200, 1800, .5f, 4, { 4, 4, 2, 0 } },
    // Dark: a semitone rubbing against the root
    { { .5f, .5f, 1, 1.0595f, 1.5f, 2.119f }, { -12, -13, 0, -24, -12 }, { 1, 1.0595f, 2.1f, 2.83f, 3.17f, 4.2f }, 1.3f, 1.6f, 1, .85f, .6f, .5f, .5f, 1100, 380, .55f, 1.6f, { 3, 5, 3, 1 } },
    // Mystical: open harmony, long bells
    { { 1, 1.5f, 2, 3, 4, 6 }, { 12, 7, 19, 24, 0 }, { 2, 3, 4, 6, 8, 9 }, 2.6f, .4f, .85f, 1, .9f, .4f, .25f, 5200, 2400, .2f, 2, { 4, 2, 5, 4 } },
    // Chaotic: nothing agrees
    { { .5f, 1.1f, 1.73f, 2.6f, 3.3f, 4.7f }, { 11, -9, 17, -21, 6 }, { 1.7f, 2.9f, 3.3f, 4.9f, 6.1f, 8.3f }, .5f, 3, .75f, 1.2f, .7f, 1, .4f, 3400, 1300, .5f, 9, { 0, 3, 4, 1 } },
    // Experimental: the golden ratio, frozen grains
    { { 1, 1.25f, 1.618f, 2.618f, 4.236f, 6.854f }, { 5, -7, 14, -19, 3 }, { 1.618f, 2.618f, 4.236f, 6.854f, 3.09f, 5.09f }, 1.8f, 1.9f, .7f, 1.3f, .8f, .6f, .3f, 3000, 1100, .8f, 3.5f, { 5, 4, 3, 0 } },
};

void AtmosphereEngine::allocate (float f) {
    fs = f; hist.alloc ((int) (fs * 3.2f)); for (auto& l : lines) l.alloc ((int) (fs * .3f)); for (auto& d : diffuse) d.alloc ((int) (fs * .03f)); for (auto& a : ahead) a.alloc ((int) (fs * .1f)); reset();
}
void AtmosphereEngine::reset() {
    hist.clear();
    for (auto& l : lines) l.clear(); for (auto& d : diffuse) d.clear(); for (auto& a : ahead) a.clear();
    for (auto& g : grains) g.on = false; for (auto& c : creatures) c.on = false; for (auto& b : bell) for (auto& s : b) s.reset(); for (auto& s : wind) s.reset(); for (auto& b : body) for (auto& s : b) s.reset();

    for (int i = 0; i < kLines; ++i) { damp[i].z = thin[i].z = 0; linePh[i] = (float) i / kLines; } for (auto& a : low) for (auto& o : a) o.z = 0; sideLow[0].z = sideLow[1].z = dc[0].z = dc[1].z = 0;
    rng = Rng (4242); for (int i = 0; i < kWalks; ++i) { auto& w = walks[i]; w = {}; w.from = rng.bi(); w.to = rng.bi(); w.t = rng.uni(); w.speed = .6f + .9f * rng.uni(); }
    for (auto& t : tones) { t = {}; t.ph = rng.uni(); t.mod = rng.uni(); } env.snap (0); follow = 0; grainClock = creatureClock = 0; wetPow = dryPow = 0; gain = 1; activity = 0; grainsAlive = 0; fresh = true;
}

void AtmosphereEngine::spawnGrain (const AtmosphereMood& m, const float* p) {
    using namespace atmos;
    for (auto& g : grains) {
        if (g.on) continue;
        const float texture = p[Texture], secs = lerp (.42f, .035f, std::sqrt (texture)) * (.6f + .8f * rng.uni()), back = .05f + (.25f + 1.9f * p[Space]) * rng.uni();
        const float semi = m.pitch[(int) (rng.uni() * 4.999f)] * (rng.uni() < .35f + .65f * p[Harmonic] ? 1.f : 0.f) + p[Depth] * .35f * rng.bi(); double ratio = semis (semi);
        const bool reverse = rng.uni() < m.backwards * (.4f + .6f * p[Organic]); double age = back * fs; const double span = secs * fs;
        // the whole grain has to stay between the oldest sample and the present
        if (reverse) { ratio = -ratio; age = std::max (age, 8.0); } else age = std::max (age, span * std::max (0.0, ratio - 1) + 8);
        const double reach = reverse ? age + span * (1 - ratio) : age; if (reach > hist.mask - 64) continue;
        g.on = true; g.pos = (double) hist.w - age; g.step = ratio; g.w = 0; g.dw = (float) (1 / span);
        const float pan = rng.bi() * (.35f + .65f * p[Movement]), a = (pan + 1) * .25f * kPi, v = .55f + .45f * rng.uni(); g.l = std::cos (a) * v; g.r = std::sin (a) * v; return;
    }
}
void AtmosphereEngine::spawnCreature (const AtmosphereMood& m, const float* p) {
    using namespace atmos;
    for (auto& c : creatures) {
        if (c.on) continue;
        c = {}; c.on = true; c.kind = m.kinds[(int) (rng.uni() * 3.999f)];
        static const float len[] { .22f, .09f, .12f, .4f, .3f, .05f }, at[] { 4200, 2600, 900, 1300, 1700, 320 }; c.len = len[c.kind] * (.6f + .9f * rng.uni()) * fs; c.hz = at[c.kind] * std::exp2 (rng.bi() * .7f - 1.4f * p[Darkness]);
        const float pan = rng.bi(), a = (pan + 1) * .25f * kPi, far = .25f + .75f * rng.uni() * rng.uni(); c.l = std::cos (a) * far; c.r = std::sin (a) * far; return;
    }
}

void AtmosphereEngine::process (const float* p, float gate, const MutationClock& c, float* L, float* R, int n) {
    using namespace atmos; const auto& m = kMoods[std::clamp ((int) p[Character], 0, 7)]; const float inv = 1.f / (float) n, dt = (float) n / fs, amount = p[Intensity], moving = p[Movement], deep = p[Depth];

    // ---- slow, independent random movements
    const float rate = .03f * std::pow (120.f, p[Speed]);
    for (auto& w : walks) { w.t += rate * w.speed * dt; if (w.t >= 1) { w.t -= std::floor (w.t); w.from = w.to; w.to = rng.bi(); } const float s = w.t * w.t * (3 - 2 * w.t); w.v = lerp (w.from, w.to, s); }

    // ---- the level of what is played opens the scene; it lingers after the last note
    float peak = 0; for (int i = 0; i < n; ++i) peak = std::max ({ peak, std::fabs (L[i]), std::fabs (R[i]) });
    const float attack = 1 - std::exp (-dt / .09f), release = 1 - std::exp (-dt / (.35f + 3.2f * p[Space] * p[Space])); follow += (peak - follow) * (peak > follow ? attack : release); if (follow < 1e-6f) follow = 0;
    env.to (std::pow (follow, .8f), inv); hz += (clampf (c.noteHz, 25, 2000) - hz) * (1 - std::exp (-dt / .12f)); if (fresh) hz = clampf (c.noteHz, 25, 2000);

    // ---- drones. The note is folded into the octaves where a drone belongs
    float root = hz; while (root > 330) root *= .5f; while (root < 55) root *= 2;
    const float fat = 1.f + 5.f * p[Harmonic];
    for (int k = 0; k < kTones; ++k) {
        auto& t = tones[k]; const float part = clampf (fat - (float) k + .4f * p[Density], 0, 1), swell = clampf (.62f + (.25f + .7f * deep) * walks[k].v, 0, 1.2f), f = root * m.tone[k] * (1 + .004f * walks[(k + 5) % kWalks].v + deep * .008f * walks[(k + 9) % kWalks].v);
        const float a = part * swell * m.toneGain * .34f / (1 + .55f * (float) k * (.4f + p[Darkness])), pan = (walks[(k + 3) % kWalks].v * moving + ((k & 1) ? .5f : -.5f) * (k == 0 ? 0.f : .8f)) * .9f, q = (clampf (pan, -1, 1) + 1) * .25f * kPi;
        t.inc.to (f / fs, inv); t.l.to (a * std::cos (q), inv); t.r.to (a * std::sin (q), inv); t.index.to (std::min (m.fm * p[Harmonic] * (.5f + .5f * walks[(k + 7) % kWalks].v * deep) * .3f, .28f * fs / (f * kTwoPi * 2)), inv);
    }
    // ---- grains
    grainClock += dt * lerp (5.f, 70.f, p[Density] * p[Density]); while (grainClock >= 1) { grainClock -= .7f + .6f * rng.uni(); if (p[Granular] > .001f) spawnGrain (m, p); }
    const float overlap = std::max (1.f, lerp (5.f, 70.f, p[Density] * p[Density]) * lerp (.42f, .035f, std::sqrt (p[Texture])) * .8f), grainGain = m.grainGain * p[Granular] * 1.9f / std::sqrt (std::min (overlap, (float) kGrains) * .5f);
    // ---- creatures
    creatureClock += dt * m.creatures * (.25f + 1.8f * p[Density]) * (.4f + 1.2f * p[Speed]); while (creatureClock >= 1) { creatureClock -= .4f + 1.2f * rng.uni(); if (p[Texture] > .02f && follow > .004f) spawnCreature (m, p); }
    const float creatureGain = m.creatureGain * p[Texture] * (.45f + .55f * p[Organic]) * .55f;
    // ---- resonators, tuned to the note
    float bright = hz; while (bright < 220) bright *= 2; while (bright > 660) bright *= .5f;
    for (int b = 0; b < kBells; ++b) { const float f = std::min (bright * m.bell[b] * (1 + .01f * deep * walks[(b + 10) % kWalks].v), 9000.f), q = kPi * f * m.ring * (.35f + 1.1f * p[Space]) * .3f; bellCo[b].set (svfG (f, fs), 1 / clampf (q, 6, 900)); }
    const float bellGain = m.bellGain * (.25f + .75f * p[Harmonic]) * 1.5f, windGain = m.windGain * p[Organic] * .5f;
    Svf::Coef windCo; windCo.set (svfG (m.windHz * std::exp2 (1.3f * walks[1].v - 1.2f * p[Darkness]), fs), .55f);
    // ---- the filter everything passes, left and right on their own way
    const float shut = m.cutoff * std::exp2 (1.6f - 4.2f * p[Darkness]);
    for (int k = 0; k < 2; ++k) { const float f = clampf (shut * std::exp2 (moving * 1.7f * lerp (walks[12].v, walks[13 + k].v, .3f + .7f * p[Width])), 90, 16000); drift[k] = clampf (std::log (f / 60) / std::log (300.f), 0, 1); cut[k].to (svfG (f, fs), inv); if (fresh) cut[k].snap (svfG (f, fs)); }
    // ---- space
    static const float ms[kLines] { 43.1f, 53.9f, 61.7f, 73.3f, 89.9f, 101.3f, 113.7f, 127.1f }, df[4] { 6.1f, 8.3f, 13.7f, 17.9f };
    const float size = lerp (.45f, 1.7f, p[Space]), decay = .8f + 13 * p[Space] * p[Space]; float g[kLines], md[kLines];
    for (int i = 0; i < kLines; ++i) { len[i].to (lerp (len[i].v, ms[i] * .001f * size * fs, fresh ? 1.f : .01f), inv); if (fresh) len[i].snap (ms[i] * .001f * size * fs); g[i] = std::pow (10.f, -3 * ms[i] * .001f * size / decay); damp[i].hz (9000 * std::exp2 (-3.2f * p[Darkness]), fs); thin[i].hz (110, fs); linePh[i] = wrap01 (linePh[i] + (.07f + .05f * (float) i) * (.4f + 1.6f * p[Speed]) * dt); md[i] = (1 + sin01 (linePh[i])) * (.0002f + .0011f * deep) * fs; }
    int dn[4]; for (int k = 0; k < 4; ++k) dn[k] = (int) (df[k] * .001f * fs);
    rev.to (p[Reverb], inv); wide.to (p[Width] * 1.6f, inv); for (auto& a : low) for (auto& o : a) o.hz (p[Keep], fs); sideLow[0].hz (160, fs); sideLow[1].hz (160, fs);
    dc[0].hz (28, fs); dc[1].hz (28, fs);
    const float x = p[Mix] * gate; wet.to (std::sin (x * kPi * .5f), inv); dry.to (std::cos (x * kPi * .5f), inv); level.to (gain * (.35f + .65f * amount), inv);
    if (fresh) { rev.snap (rev.v + rev.d * (float) n); wide.snap (wide.v + wide.d * (float) n); level.snap (gain * (.35f + .65f * amount)); fresh = false; }

    double dp = 0, wp = 0; int alive = 0;
    for (int i = 0; i < n; ++i) {
        const float inL = L[i], inR = R[i], lowL = low[1][0].lp (low[0][0].lp (inL)), lowR = low[1][1].lp (low[0][1].lp (inR)), hL = inL - lowL, hR = inR - lowR, e = env.next();
        float tl = 0, tr = 0;
        for (auto& t : tones) { const float ix = t.index.next(), s = sin01 (t.ph + ix * (1 / kTwoPi) * 6 * sin01 (t.mod)); tl += s * t.l.next(); tr += s * t.r.next(); const float d = t.inc.next(); t.ph += d; if (t.ph >= 1) t.ph -= 1; t.mod += d * 1.5f; if (t.mod >= 1) t.mod -= 1; }
        tl *= e; tr *= e;
        hist.push (hL + .35f * tl, hR + .35f * tr);
        float gl = 0, gr = 0;
        for (auto& gn : grains) if (gn.on) { float a, b; hist.read (gn.pos, a, b); const float s = sin01 (gn.w * .5f), v = s * s; gl += a * v * gn.l * 1.41f; gr += b * v * gn.r * 1.41f; gn.pos += gn.step; gn.w += gn.dw; if (gn.w >= 1) gn.on = false; }
        float cl = 0, cr = 0;
        for (auto& k : creatures) if (k.on) {
            const float u = k.t / k.len; float s = 0; const float noise = rng.bi();
            switch (k.kind) {
                case 0: { const float pulse = std::max (0.f, sin01 (u * 9)); s = sin01 (k.ph) * pulse * pulse * (1 - u) * .5f; k.ph += k.hz * 1.03f / fs; break; }                       // a cricket's trill
                case 1: { k.z += .32f * (noise * std::exp (-7 * u) * (u < .5f ? 1.f : .5f + .5f * sin01 (u * 6)) - k.z); s = (noise * std::exp (-7 * u) - k.z) * .4f; break; }                                      // a dry leaf
                case 2: { s = sin01 (k.ph) * std::exp (-6 * u) * std::min (1.f, u * 30); k.ph += k.hz * std::exp2 (.9f * u) / fs; break; }                                               // a drop
                case 3: { k.z += (.05f + .2f * std::fabs (sin01 (u * 3.3f))) * (noise - k.z); s = k.z * std::sin (kPi * std::min (1.f, u)) * 1.1f; break; }                          // something scraping
                case 4: { s = sin01 (k.ph + .12f * sin01 (k.ph * 2.7f)) * std::sin (kPi * std::min (1.f, u)) * .45f; k.ph += k.hz * std::exp2 (std::sin (u * 9) * .5f) / fs; break; }      // a call
                default: { s = sin01 (k.ph) * std::exp (-9 * u) * std::min (1.f, u * 60) * 1.2f; k.ph += k.hz * (1 + 1.5f * std::exp (-40 * u)) / fs; break; }                          // a knock on wood
            }
            if (k.ph >= 1) k.ph -= std::floor (k.ph); cl += s * k.l; cr += s * k.r; if (++k.t >= k.len) k.on = false;
        }
        cl *= creatureGain * e; cr *= creatureGain * e;
        float bl = 0, br = 0; const float bi[2] { hL * .16f + cl * 1.5f, hR * .16f + cr * 1.5f };
        for (int b = 0; b < kBells; ++b) for (int k = 0; k < 2; ++k) { float lp, bp; bell[b][k].run (bellCo[b], bi[k], lp, bp); bp *= bellCo[b].k * 3.2f; (((b & 1) == k) ? bl : br) += bp * .8f; (((b & 1) == k) ? br : bl) += bp * .25f; }
        float wl, wr, t0; wind[0].run (windCo, rng.bi(), t0, wl); wind[1].run (windCo, rng.bi(), t0, wr);
        float sum[2] { tl + gl * grainGain + bl * bellGain + cl * .4f + wl * windGain * e, tr + gr * grainGain + br * bellGain + cr * .4f + wr * windGain * e };
        for (int k = 0; k < 2; ++k) { sum[k] = lerp ((k ? hR : hL) * .8f, sum[k], amount * .85f + .15f * (amount > 0)); Svf::Coef co; co.set (cut[k].next(), 1.2f); float lp, bp; body[k][0].run (co, sum[k], lp, bp); co.set (co.g, .9f); body[k][1].run (co, lp, sum[k], bp); }
        sum[0] += cl * .6f * amount; sum[1] += cr * .6f * amount;             // small creatures are close and keep their brightness

        // reverberation of the scene, not of the dry sound
        ahead[0].push (sum[0]); ahead[1].push (sum[1]); float q[2] { ahead[0].at ((int) (.017f * fs)), ahead[1].at ((int) (.023f * fs)) };
        for (int k = 0; k < 4; ++k) { auto& y = q[k & 1]; const float d = diffuse[k].at (dn[k]), v = y - .6f * d; diffuse[k].push (v); y = d + .6f * v; }
        float v[kLines], s = 0; for (int k = 0; k < kLines; ++k) { v[k] = thin[k].hp (damp[k].lp (lines[k].cubic (len[k].next() + md[k]))) * g[k]; s += v[k]; } s *= 2.f / kLines;
        for (int k = 0; k < kLines; ++k) lines[k].push (v[k] - s + q[k & 1] * ((k & 2) ? -.42f : .42f));
        const float ra = .5f * (v[0] - v[2] + v[4] - v[6]), rb = .5f * (v[1] - v[3] + v[5] - v[7]), rv = rev.next(); float a = sum[0] * (1 - .55f * rv) + ra * rv * 1.7f, b = sum[1] * (1 - .55f * rv) + rb * rv * 1.7f;

        // width, with the bottom kept in the middle
        const float mid = .5f * (a + b), sd = sideLow[0].hp (sideLow[1].hp (.5f * (a - b))) * wide.next(), lv = level.next(); a = dc[0].hp (mid + sd); b = dc[1].hp (mid - sd);
        dp += hL * hL + hR * hR; wp += a * a + b * b;
        const float we = wet.next(), d = dry.next(); a = lv * a; b = lv * b; const float pk = std::max (std::fabs (a), std::fabs (b)); if (pk > .9f) { const float k = (.9f + .5f * tanhf_ ((pk - .9f) * 2)) / pk; a *= k; b *= k; }
        L[i] = lowL + hL * d + a * we; R[i] = lowR + hR * d + b * we;
    }
    for (auto& gn : grains) alive += gn.on; grainsAlive = alive;
    // ---- while something plays, the scene is held at the level of the sound it grows from
    const float slow = 1 - std::exp (-dt / .5f); if (follow > .01f && peak > follow * .35f) { dryPow += ((float) dp * inv - dryPow) * slow; wetPow += ((float) wp * inv - wetPow) * slow; if (wetPow > 1e-9f && dryPow > 1e-9f) gain += (clampf (std::sqrt (dryPow / wetPow) * 1.05f, .3f, 6.f) - gain) * slow * .7f; }
    activity = lerp (activity, clampf (2.4f * std::sqrt ((float) wp * inv) * gain * p[Mix] * gate, 0, 1), .2f);
    if (! std::isfinite (L[n - 1] + R[n - 1])) { reset(); std::fill (L, L + n, 0.f); std::fill (R, R + n, 0.f); }
}

} // namespace singular

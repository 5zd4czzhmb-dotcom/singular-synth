#pragma once
// The spectral engine: takes the sound apart into frequencies, moves them, and puts it back together; then a bank of tuned resonators.
// Runs after the glitch sequencer, at the output rate. Nothing is allocated after prepare().
#include "Mutation.h"

namespace vortex {
struct Fft {
    int n = 0; std::vector<int> swap; std::vector<float> c, s;
    void make (int size) { n = size; swap.assign ((size_t) n, 0); for (int i = 1, j = 0; i < n; ++i) { int k = n >> 1; for (; j & k; k >>= 1) j ^= k; j ^= k; swap[(size_t) i] = j; } c.resize ((size_t) n / 2); s.resize ((size_t) n / 2); for (int i = 0; i < n / 2; ++i) { c[(size_t) i] = (float) std::cos (2 * 3.14159265358979 * i / n); s[(size_t) i] = (float) -std::sin (2 * 3.14159265358979 * i / n); } }
    void run (float* re, float* im) const {                               // swap re and im to go back
        for (int i = 1; i < n; ++i) if (const int j = swap[(size_t) i]; i < j) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
        for (int half = 1; half < n; half *= 2) { const int jump = n / (2 * half); for (int i = 0; i < n; i += 2 * half) for (int k = 0; k < half; ++k) { const float wr = c[(size_t) (k * jump)], wi = s[(size_t) (k * jump)]; const int a = i + k, b = a + half; const float xr = re[b] * wr - im[b] * wi, xi = re[b] * wi + im[b] * wr; re[b] = re[a] - xr; im[b] = im[a] - xi; re[a] += xr; im[a] += xi; } }
    }
};

struct Spectral {
    static constexpr int kSizes = 4;
    struct Settings { bool on = false; int size = 1; float mix = 1; bool freeze = false; float hold = 1, blur = 0, isolate = 0, formant = 0, stretch = 0, scramble = 0; int beatRate = 4; float move = 0, density = .3f;
        bool neutral() const { return ! freeze && blur < .001f && std::abs (isolate) < .001f && std::abs (formant) < .01f && std::abs (stretch) < .001f && scramble < .001f && move < .001f; } };

    static int samples (int size, double rate) { int n = 512 << std::clamp (size, 0, kSizes - 1); for (double r = 70000; r < rate && n < 32768; r *= 2) n *= 2; return n; }
    void prepare (double sr) {
        rate = sr; for (int k = 0; k < kSizes; ++k) { fft[k].make (samples (k, sr)); auto& w = window[k]; w.resize ((size_t) fft[k].n); for (int i = 0; i < fft[k].n; ++i) w[(size_t) i] = (float) (.5 - .5 * std::cos (2 * 3.14159265358979 * i / fft[k].n)); }
        const auto most = (size_t) fft[kSizes - 1].n, bins = most / 2 + 2; for (auto* v : { &re, &im }) v->assign (most, 0.f); for (int c = 0; c < 2; ++c) { in[c].assign (most, 0.f); out[c].assign (most, 0.f); auto& h = ch[c]; for (auto* v : { &h.mag, &h.ph, &h.last, &h.step, &h.soft, &h.at, &h.held, &h.heldAt, &h.heldStep, &h.pace, &h.r, &h.i }) v->assign (bins, 0.f); } tmp.assign (bins, 0.f); body.assign (bins, 0.f);
        reset();
    }
    void reset() { for (int c = 0; c < 2; ++c) { std::fill (in[c].begin(), in[c].end(), 0.f); std::fill (out[c].begin(), out[c].end(), 0.f); auto& h = ch[c]; for (auto* v : { &h.mag, &h.ph, &h.last, &h.step, &h.soft, &h.at, &h.held, &h.heldAt, &h.heldStep, &h.pace }) std::fill (v->begin(), v->end(), 0.f); } pos = count = seen = 0; frame = 0; active = -1; frozen = had = false; capture = -1; gate = 0; ramp = 0; quiet = 1 << 30; }
    /** a note after silence: the freeze takes this new sound */
    void firstNote() { if (frozen && active >= 0) capture = fft[active].n * 3 / 2; }
    bool sounding() const { return active >= 0 && quiet < fft[active].n * 2; }

    void run (float* L, float* R, int n, const Settings& s, double beat, double perSample, bool playing) {
        if (! s.on) { if (active >= 0) reset(); return; }
        if (active != s.size) { reset(); active = s.size; } const int N = fft[active].n, hop = N / 4; const auto up = (float) (1 / (.004 * rate));
        if (s.freeze && ! frozen) { frozen = true; had = false; capture = 0; } else if (! s.freeze) { frozen = had = false; capture = -1; }
        for (int i = 0; i < n; ++i) {
            ramp = std::min (1.f, ramp + up); const float g = ramp * s.mix; const auto p = (size_t) pos; const float l = L[i] * ramp, r = R[i] * ramp; if (std::abs (l) + std::abs (r) > 1e-6f) quiet = 0; else if (quiet < 1 << 30) ++quiet;
            const float dl = in[0][p], dr = in[1][p], wl = out[0][p], wr = out[1][p]; out[0][p] = out[1][p] = 0; in[0][p] = l; in[1][p] = r; pos = (pos + 1) & (N - 1);
            L[i] = dl + g * (wl - dl); R[i] = dr + g * (wr - dr); if (capture > 0) --capture;
            if (++count >= hop) { count = 0; turn (s, beat + i * perSample, playing); }
        }
    }

private:
    struct Channel { std::vector<float> mag, ph, last, step, soft, at, held, heldAt, heldStep, pace, r, i; } ch[2];
    double rate = 48000; Fft fft[kSizes]; std::vector<float> window[kSizes], in[2], out[2], re, im, tmp, body; int pos = 0, count = 0, seen = 0, active = -1, capture = -1, quiet = 1 << 30; int64_t frame = 0; bool frozen = false, had = false; float gate = 0, ramp = 0;

    static float wrap (float x) { return x - 2 * kPi * std::round (x * (.5f / kPi)); }
    /** a running mean of x over 2 w + 1 bins */
    static void smooth (const std::vector<float>& x, std::vector<float>& y, int bins, int w) { double sum = 0; int a = 0, b = 0; for (int k = 0; k < bins; ++k) { const int lo = std::max (0, k - w), hi = std::min (bins, k + w + 1); while (b < hi) sum += x[(size_t) b++]; while (a < lo) sum -= x[(size_t) a++]; y[(size_t) k] = (float) (sum / (hi - lo)); } }
    static float hash (int64_t k, int64_t salt) { auto x = (uint64_t) k * 0x9E3779B97F4A7C15ull + (uint64_t) salt * 0xD1B54A32D192ED03ull; x ^= x >> 31; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 29; return (float) (x >> 40) * (1.f / 16777216.f); }

    void turn (const Settings& s, double beat, bool playing) {
        const auto& f = fft[active]; const auto& w = window[active]; const int N = f.n, bins = N / 2 + 1; const float seconds = (float) (N / 4 / rate); ++frame;
        gate += (1 - std::exp (-seconds / (playing ? .004f : .09f))) * ((playing ? 1.f : 0.f) - gate);
        for (int i = 0; i < N; ++i) { const auto p = (size_t) ((pos + i) & (N - 1)); re[(size_t) i] = in[0][p] * w[(size_t) i]; im[(size_t) i] = in[1][p] * w[(size_t) i]; }
        if (s.neutral()) { seen = 0; for (int i = 0; i < N; ++i) { const auto p = (size_t) ((pos + i) & (N - 1)); const float g = w[(size_t) i] * (2.f / 3); out[0][p] += re[(size_t) i] * g; out[1][p] += im[(size_t) i] * g; } return; }
        f.run (re.data(), im.data());                                     // both channels at once: left in the real part, right in the imaginary part
        for (int k = 0; k < bins; ++k) {
            const auto a = (size_t) k, b = (size_t) ((N - k) & (N - 1)); const float lr = .5f * (re[a] + re[b]), li = .5f * (im[a] - im[b]), rr = .5f * (im[a] + im[b]), ri = .5f * (re[b] - re[a]);
            ch[0].mag[a] = std::sqrt (lr * lr + li * li); ch[0].ph[a] = std::atan2 (li, lr); ch[1].mag[a] = std::sqrt (rr * rr + ri * ri); ch[1].ph[a] = std::atan2 (ri, rr);
        }
        const bool take = frozen && capture == 0 && ++seen > 2;       // two frames first: the speed of a partial is known by comparing them
        if (! frozen || capture != 0) ++seen; if (take) { capture = -1; had = true; } for (int c = 0; c < 2; ++c) shape (ch[c], s, bins, N, seconds, beat, take);
        for (int k = 0; k < bins; ++k) { const auto a = (size_t) k, b = (size_t) ((N - k) & (N - 1)); const float lr = ch[0].r[a], li = k == 0 || k == N / 2 ? 0.f : ch[0].i[a], rr = ch[1].r[a], ri = k == 0 || k == N / 2 ? 0.f : ch[1].i[a]; re[a] = lr - ri; im[a] = li + rr; if (b != a) { re[b] = lr + ri; im[b] = rr - li; } }
        f.run (im.data(), re.data()); const float scale = 2.f / 3 / (float) N; for (int i = 0; i < N; ++i) { const auto p = (size_t) ((pos + i) & (N - 1)); const float g = w[(size_t) i] * scale; out[0][p] += re[(size_t) i] * g; out[1][p] += im[(size_t) i] * g; }
    }

    void shape (Channel& h, const Settings& s, int bins, int N, float seconds, double beat, bool take) {
        const float turnOf = 2 * kPi / 4; auto& m = h.mag; const float hz = (float) (rate / N);      // a bin turns by a quarter of its number from one frame to the next
        for (int k = 0; k < bins; ++k) { const auto a = (size_t) k; h.step[a] = turnOf * (float) (k & 3) + wrap (h.ph[a] - h.last[a] - turnOf * (float) (k & 3)); h.last[a] = h.ph[a]; }
        if (std::abs (s.isolate) > .001f) { // keep what sticks out of its surroundings (the harmonics), or what does not (the breath)
            smooth (m, body, bins, 9 * N / 1024 + 3); const float c = s.isolate > 0 ? 2.6f * s.isolate : 2 / -s.isolate;
            for (int k = 0; k < bins; ++k) { const float x = body[(size_t) k] * c; if (m[(size_t) k] < 1e-9f) continue; const float q = s.isolate > 0 ? x / m[(size_t) k] : m[(size_t) k] / x, q2 = q * q; m[(size_t) k] /= 1 + q2 * q2; }
        }
        if (std::abs (s.formant) > .01f) { // the outline of the spectrum slides, the partials stay in place
            const int wide = std::max (3, (int) (220 / hz)); smooth (m, tmp, bins, wide); smooth (tmp, body, bins, wide); const float ratio = std::exp2 (-s.formant / 12);
            for (int k = 0; k < bins; ++k) { const float from = (float) k * ratio; const int i = (int) from; const float to = i + 1 < bins ? body[(size_t) i] + (from - (float) i) * (body[(size_t) i + 1] - body[(size_t) i]) : 0.f; m[(size_t) k] *= std::min (40.f, to / (body[(size_t) k] + 1e-9f)); }
        }
        if (s.blur > .001f) { // every partial fades slowly, whatever the sound does
            const float keep = std::exp (-seconds * 6.9f / (.04f + 7 * s.blur * s.blur * s.blur)), rise = 1 - .93f * s.blur, wet = std::min (1.f, s.blur * 4);
            for (int k = 0; k < bins; ++k) { const auto a = (size_t) k; const float x = m[a]; auto& y = h.soft[a]; y = x > y ? y + rise * (x - y) : std::max (x, y * keep); if (x > .8f * y) { h.at[a] = h.ph[a]; h.pace[a] = h.step[a]; } else { h.at[a] = wrap (h.at[a] + h.pace[a]); h.ph[a] = h.at[a]; } m[a] = x + wet * (y - x); }
        } else for (int k = 0; k < bins; ++k) { h.soft[(size_t) k] = m[(size_t) k]; h.at[(size_t) k] = h.ph[(size_t) k]; h.pace[(size_t) k] = h.step[(size_t) k]; }
        if (take) for (int k = 0; k < bins; ++k) { const auto a = (size_t) k; h.held[a] = m[a]; h.heldAt[a] = h.ph[a]; h.heldStep[a] = h.step[a]; }
        else if (frozen) for (int k = 0; k < bins; ++k) { const auto a = (size_t) k; h.heldAt[a] = wrap (h.heldAt[a] + h.heldStep[a]); }
        if (frozen && (capture < 0 || (capture == 0 && had))) { // between the live sound and the held one, partial by partial
            const float q = s.hold; for (int k = 0; k < bins; ++k) { const auto a = (size_t) k; const float x = m[a], y = h.held[a] * gate; m[a] = q > .999f ? y : std::max (0.f, std::exp ((1 - q) * std::log (x + 1e-7f) + q * std::log (y + 1e-7f)) - 1.01e-7f); if (q >= .5f) h.ph[a] = h.heldAt[a]; }
        }
        if (s.move > .001f) { // a comb of notches that travels through the spectrum in time with the song
            static constexpr double beats[] { 4, 2, 1, .5, .25, .125 }; const auto place = (float) (beat / (4 * beats[(size_t) std::clamp (s.beatRate, 0, 5)]) - std::floor (beat / (4 * beats[(size_t) std::clamp (s.beatRate, 0, 5)]))); const float many = .5f + 5.5f * s.density;
            for (int k = 1; k < bins; ++k) { const float x = .5f + .5f * std::cos (2 * kPi * (std::log2 ((float) k * hz / 100) * many - place)); m[(size_t) k] *= 1 - s.move * (1 - x * x); }
        }
        // partials move as a block, from the valley on one side of a peak to the valley on the other
        const bool map = std::abs (s.stretch) > .001f || s.scramble > .001f; if (! map) { for (int k = 0; k < bins; ++k) { const auto a = (size_t) k; h.r[a] = m[a] * std::cos (h.ph[a]); h.i[a] = m[a] * std::sin (h.ph[a]); } return; }
        std::fill (h.r.begin(), h.r.end(), 0.f); std::fill (h.i.begin(), h.i.end(), 0.f); static constexpr double beats[] { 4, 2, 1, .5, .25, .125 }; const auto tick = (int64_t) std::floor (beat / beats[(size_t) std::clamp (s.beatRate, 0, 5)] + 1e-6); const float pivot = 110 / hz; const int block = std::max (3, N / 256);
        for (int from = 0; from < bins;) {
            int peak = from; while (peak + 1 < bins && m[(size_t) peak + 1] >= m[(size_t) peak]) ++peak; int to = peak; while (to + 1 < bins && m[(size_t) to + 1] <= m[(size_t) to]) ++to; to = std::max (to, from + 1);
            float want = (float) peak; if (std::abs (s.stretch) > .001f && peak > 0) want = pivot * std::pow ((float) peak / pivot, 1 + .22f * s.stretch * ((float) peak > pivot ? 1.f : 0.f));
            if (s.scramble > .001f && hash (peak / block, tick * 2) < .25f + .75f * s.scramble) want *= std::exp2 ((hash (peak / block, tick * 2 + 1) * 2 - 1) * 1.6f * s.scramble);
            const int d = (int) std::lround (want) - peak, turns = (int) ((((int64_t) d * frame) % 4 + 4) % 4);
            for (int k = from; k < to; ++k) { const int at = k + d; if (at < 1 || at >= bins - 1) continue; const auto a = (size_t) k, b = (size_t) at; const float x = m[a] * std::cos (h.ph[a]), y = m[a] * std::sin (h.ph[a]); switch (turns) { case 0: h.r[b] += x; h.i[b] += y; break; case 1: h.r[b] -= y; h.i[b] += x; break; case 2: h.r[b] -= x; h.i[b] -= y; break; default: h.r[b] += y; h.i[b] -= x; } }
            from = to;
        }
    }
};
}

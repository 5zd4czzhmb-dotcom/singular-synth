#include "vortex/Sample.h"
#include "Dsp.h"

namespace vortex {
std::shared_ptr<const SampleData> SampleData::make (const float* l, const float* r, int n, double rate) {
    auto s = std::make_shared<SampleData>(); s->rate = std::clamp (rate, 2000., 768000.); s->frames = std::max (n, 0); s->channels = r ? 2 : 1; if (n <= 0) return s;
    HalfBand h; h.design (16, 9.);
    for (int level = 0; level < kMaxLevels; ++level) {
        const int size = level == 0 ? n : s->levels.back().frames / 2; if (level > 0 && size < 32) break; Level x; x.frames = size;
        for (int c = 0; c < s->channels; ++c) {
            auto& out = x.ch[c]; out.assign ((size_t) (size + 2 * kPad), 0.f); auto* o = out.data() + kPad;
            if (level == 0) { const float* in = c ? r : l; for (int i = 0; i < size; ++i) o[i] = std::isfinite (in[i]) ? in[i] : 0.f; continue; }
            const auto& up = s->levels.back(); const float* in = up.ch[c].data() + kPad; const auto at = [&] (int i) { return i >= 0 && i < up.frames ? in[i] : 0.f; }; const int reach = (int) h.taps.size() * 2;
            for (int i = 0; i < size; ++i) { const int m = 2 * i; float y = .5f * at (m); if (m >= reach && m + reach < up.frames) for (int k = 0; k < (int) h.taps.size(); ++k) y += h.taps[(size_t) k] * (in[m + 2 * k + 1] + in[m - 2 * k - 1]); else for (int k = 0; k < (int) h.taps.size(); ++k) y += h.taps[(size_t) k] * (at (m + 2 * k + 1) + at (m - 2 * k - 1)); o[i] = y; }
        }
        s->levels.push_back (std::move (x));
    }
    return s;
}

std::vector<int> cleanSlices (std::vector<int> v, int frames) {
    v.push_back (0); std::sort (v.begin(), v.end()); std::vector<int> out; for (int x : v) if (x >= 0 && x < frames && (out.empty() || x - out.back() >= 32) && (int) out.size() < kMaxSlices) out.push_back (x); if (out.empty()) out.push_back (0); return out;
}
std::vector<int> gridSlices (int frames, int parts) { std::vector<int> v; parts = std::clamp (parts, 1, kMaxSlices); for (int i = 0; i < parts; ++i) v.push_back ((int) ((long long) frames * i / parts)); return cleanSlices (v, frames); }

std::vector<int> transientSlices (const SampleData& s, float sensitivity) {
    std::vector<int> found; if (s.frames < 64) return cleanSlices (found, s.frames);
    // level of the brightened signal every millisecond; an attack is a sharp rise over the recent past
    const int hop = std::max (8, (int) (s.rate / 1000)), n = s.frames / hop; std::vector<float> e ((size_t) n + 1, 0.f); const auto *l = s.read (0), *r = s.read (1); float before = 0, top = 1e-9f;
    for (int i = 0; i < n; ++i) { double sum = 0; for (int k = 0; k < hop; ++k) { const float x = .5f * (l[i * hop + k] + r[i * hop + k]), d = x - .7f * before; before = x; sum += (double) d * d; } e[(size_t) i] = (float) std::sqrt (sum / hop); top = std::max (top, e[(size_t) i]); }
    const float rise = 5.f - 3.7f * std::clamp (sensitivity, 0.f, 1.f), floorLevel = top * (.09f - .08f * std::clamp (sensitivity, 0.f, 1.f)); const int gap = 35; int last = -gap; float past = 0;
    for (int i = 0; i < n; ++i) {
        const float now = std::max (e[(size_t) i], i + 1 < n ? e[(size_t) i + 1] : 0.f);
        if (now > floorLevel && now > past * rise && i - last >= gap) {
            int at = i * hop; float peak = 0; const int end = std::min (s.frames, at + 3 * hop); for (int k = at; k < end; ++k) peak = std::max (peak, std::abs (l[k])); const int from = std::max (0, at - 2 * hop); for (int k = from; k < end; ++k) if (std::abs (l[k]) > peak * .12f) { at = k; break; }
            for (int k = at; k > std::max (from, 1); --k) if (l[k] * l[k - 1] <= 0) { at = k; break; } found.push_back (at); last = i;              // cut where the wave crosses zero
        }
        past += (e[(size_t) i] - past) * (e[(size_t) i] > past ? .12f : .06f);
    }
    return cleanSlices (found, s.frames);
}

void samplePeaks (const SampleData& s, double from, double to, int columns, float* out) {
    for (int c = 0; c < columns; ++c) {
        const double a = from + (to - from) * c / columns, b = from + (to - from) * (c + 1) / columns; float lo = 0, hi = 0; const int i0 = std::max (0, (int) std::floor (a)), i1 = std::min (s.frames, std::max ((int) std::ceil (b), i0 + 1));
        if (i0 < i1) { lo = 1e9f; hi = -1e9f; for (int ch = 0; ch < s.channels; ++ch) { const float* x = s.read (ch); for (int i = i0; i < i1; ++i) { lo = std::min (lo, x[i]); hi = std::max (hi, x[i]); } } }
        out[2 * c] = lo; out[2 * c + 1] = hi;
    }
}

std::shared_ptr<const SampleData> demoSample() {
    constexpr int rate = 44100, step = rate * 60 / 190 / 2, steps = 8; std::vector<float> x ((size_t) (step * steps)); uint32_t seed = 77; const auto noise = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float) (int32_t) seed / 2147483648.f; };
    // vowels: first three resonances of a throat, driven by a buzz
    static constexpr float vowels[4][3] { { 730, 1090, 2440 }, { 270, 2290, 3010 }, { 300, 870, 2240 }, { 530, 1840, 2480 } }; const int kinds[steps] { 0, 4, 1, 5, 2, 4, 3, 6 };
    for (int s = 0; s < steps; ++s) {
        Svf f[3]; float phase = 0; const int kind = kinds[s];
        for (int i = 0; i < step - 60; ++i) {
            const float t = (float) i / rate, u = (float) i / (float) step; float y = 0;
            if (kind < 4) { const float hz = 110 * semis ((float) (s % 3) * 5 - 4 * u); phase += hz / rate; phase -= std::floor (phase); const float buzz = (phase < .12f ? 1.f : -.136f) + .05f * noise(); for (int k = 0; k < 3; ++k) { const float g = std::tan (kPi * vowels[kind][k] * (1 + .1f * u) / rate), q = .09f; y += f[k].run (buzz, g, q, 1 / (1 + g * (g + q))).bp * q * (k == 0 ? 5.f : 4.f); } y = softTanh (y * 1.6f) * std::min (1.f, t / .006f) * std::min (1.f, (1 - u) * 5); }
            else if (kind == 4) y = noise() * std::exp (-t * 55) * .8f;
            else if (kind == 5) { phase += (90 + 2600 * std::exp (-t * 60)) / rate; y = std::sin (2 * kPi * phase) * std::exp (-t * 14) * .9f; }
            else { phase += 311.f / rate; y = std::sin (2 * kPi * phase + 6 * std::exp (-t * 18) * std::sin (2 * kPi * phase * 3.53f)) * std::exp (-t * 11) * .8f; }
            x[(size_t) (s * step + i)] = std::clamp (y, -1.f, 1.f) * .85f;
        }
    }
    return SampleData::make (x.data(), nullptr, (int) x.size(), rate);
}
}

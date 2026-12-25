#include "Recipes.h"
#include "Wavetable.h"
#include <mutex>
#include <functional>

namespace singular {

void Wavetable::allocate (int n) {
    frames = std::clamp (n, 1, kMaxFrames);
    int o = 0;
    for (int l = 0; l < kMipLevels; ++l) {
        size[l] = std::clamp (harmonics (l) * 4, 512, kFrameSize);
        offset[l] = o;
        o += frames * (size[l] + 3);
    }
    data.assign ((size_t) o, 0.f);
}

float Wavetable::levelling (const float* c) {
    double mean = 0, sum = 0; float peak = 0; for (int i = 0; i < kFrameSize; ++i) mean += c[i];
    mean /= kFrameSize; for (int i = 0; i < kFrameSize; ++i) { const float x = c[i] - (float) mean; sum += x * x; peak = std::max (peak, std::fabs (x)); }
    const double rms = std::sqrt (sum / kFrameSize); return rms > 1e-7 ? (float) std::min (.55 / rms, 1.25 / std::max (peak, 1e-6f)) : 0.f;
}
void Wavetable::setFrame (int frame, const float* cycle, float fixedGain) {
    std::vector<float> re (cycle, cycle + kFrameSize), im ((size_t) kFrameSize, 0.f), r2, i2;
    fft (re.data(), im.data(), kFrameSize, false);
    re[0] = im[0] = 0;
    // Loudness-normalise on RMS, bounded by the peak, so that morphing never jumps in level.
    double energy = 0;
    for (int h = 1; h < kFrameSize / 2; ++h) energy += 2.0 * (re[(size_t) h] * re[(size_t) h] + im[(size_t) h] * im[(size_t) h]);
    const double rms = std::sqrt (energy) / kFrameSize;
    float peak = 0; { double mean = 0; for (int i = 0; i < kFrameSize; ++i) mean += cycle[i]; mean /= kFrameSize; for (int i = 0; i < kFrameSize; ++i) peak = std::max (peak, std::fabs (cycle[i] - (float) mean)); }
    const float gain = fixedGain > 0 ? fixedGain : rms > 1e-7 ? (float) std::min (.55 / rms, 1.25 / std::max (peak, 1e-6f)) : 0.f;

    for (int l = 0; l < kMipLevels; ++l) {
        const int n = size[l], hmax = std::min (harmonics (l), n / 2 - 1);
        r2.assign ((size_t) n, 0.f); i2.assign ((size_t) n, 0.f);
        const float scale = gain * (float) n / kFrameSize;
        for (int h = 1; h <= hmax; ++h) {
            // gentle taper on the last fifth of the harmonics avoids Gibbs ringing
            const float t = hmax > 8 ? clampf ((float) (hmax - h) / (.2f * (float) hmax), 0, 1) : 1.f, w = scale * (.5f - .5f * std::cos (kPi * std::min (1.f, t + .15f)));
            r2[(size_t) h] = re[(size_t) h] * w;       i2[(size_t) h] = im[(size_t) h] * w;
            r2[(size_t) (n - h)] = r2[(size_t) h];     i2[(size_t) (n - h)] = -i2[(size_t) h];
        }
        fft (r2.data(), i2.data(), n, true);
        float* out = data.data() + offset[l] + frame * (n + 3);
        out[0] = r2[(size_t) (n - 1)];
        std::copy (r2.begin(), r2.end(), out + 1);
        out[n + 1] = r2[0]; out[n + 2] = r2[1];
    }
}

const std::vector<std::string>& tableNames() {
    static std::vector<std::string> n { "Primal", "Mycelium", "Spore", "Black Bark", "Root Throat", "Glass Moth", "Swamp Reed", "Cicada",
                                              "Black Sap", "Fracture", "Hollow Trunk", "Lichen", "Wormhole", "Rusted Thorn", "Pulse Colony", "Moon Bloom",
                                              "User A", "User B", "User C", "User D", "User E", "User F" };
    static const bool done = [] { for (auto& r : factoryRecipes()) n.push_back (r.name); return true; }(); (void) done;
    return n;
}

namespace {
using Gen = std::function<float (float t, float p)>;              // t: table position 0..1, p: phase 0..1
float sn (float x) { return std::sin (kTwoPi * x); }

float additive (float p, int n, const std::function<float (int)>& amp, const std::function<float (int)>& ph) {
    float s = 0;
    for (int h = 1; h <= n; ++h) { const float a = amp (h); if (std::fabs (a) > 1e-4f) s += a * std::sin (kTwoPi * ((float) h * p + ph (h))); }
    return s;
}
float hash (int a, int b) { Rng r ((uint32_t) (a * 7919 + b * 104729 + 17)); r.next(); r.next(); r.next(); return r.uni(); }
// sum of resonances over a harmonic spectrum
float formants (float h, float f0, std::initializer_list<std::pair<float, float>> peaks, float bw) {
    float s = 0; for (auto& k : peaks) { const float d = (h * f0 - k.first) / (bw * k.first + 40.f); s += k.second * std::exp (-d * d); } return s;
}

const Gen kGens[kOriginalTables] = {
    // Primal: sine -> triangle -> saw -> narrow pulse
    [] (float t, float p) { const float s = 2 * p - 1, sq = p < .5f - .4f * std::max (0.f, t - .66f) * 3 ? 1.f : -1.f, tri = 1 - 4 * std::fabs (p - .5f), x = t * 3;
        return x < 1 ? lerp (-std::cos (kTwoPi * p), tri, x) : x < 2 ? lerp (tri, s, x - 1) : lerp (s, sq, x - 2); },
    // Mycelium: feedback-like branching phase modulation
    [] (float t, float p) { const float m = sn (2 * p + .3f * t * sn (5 * p)); return sn (p + t * .42f * m + t * t * .16f * sn (7 * p + .5f * m)); },
    // Spore: sparse odd clusters that open with position
    [] (float t, float p) { return additive (p, 48, [t] (int h) { const float c = 1 + 20 * t; const float d = ((float) h - c) / (1.5f + 5 * t); return (h == 1 ? .8f : 0.f) + (h % 3 != 0 ? 1.f : .15f) * std::exp (-d * d) / std::sqrt ((float) h * .4f + 1); }, [] (int h) { return hash (h, 1); }); },
    // Black Bark: saw broken by rough phase steps
    [] (float t, float p) { const float n = 3 + 13 * t, q = lerp (p, std::floor (p * n) / n, .25f + .7f * t); return std::tanh (2.4f * (sn (q) + .55f * sn (3 * q + .1f) + .4f * t * sn (9 * q))); },
    // Root Throat: throat singing, two moving vowels over a dense pulse
    [] (float t, float p) { return additive (p, 90, [t] (int h) { const float f1 = 280 + 520 * std::sin (kPi * t), f2 = 700 + 1900 * t; return (.12f / (float) h + formants ((float) h, 62, { { f1, 1.f }, { f2, .7f }, { 2900, .25f } }, .12f)); }, [] (int h) { return (float) (h * h) * .004f; }); },
    // Glass Moth: glassy high partials, inharmonic illusion through stretched picks
    [] (float t, float p) { return .6f * sn (p) + .5f * sn (std::round (3 + 9 * t) * p + .2f) * (1 - .3f * t) + .35f * sn (std::round (7 + 22 * t) * p) + .25f * sn (std::round (13 + 30 * t) * p + .4f); },
    // Swamp Reed: hollow reed, odd harmonics, breathy asymmetry
    [] (float t, float p) { const float s = sn (p) + .18f * sn (2 * p) * t; return std::tanh ((1.2f + 7 * t) * (s + .35f * t)) - .5f * std::tanh ((.8f + 3 * t) * sn (3 * p + .12f)); },
    // Cicada: carrier bursts inside a slow window
    [] (float t, float p) { const float w = std::pow (.5f - .5f * std::cos (kTwoPi * p), 1 + 5 * t); const float c = std::round (9 + 34 * t); return w * (sn (c * p) + .6f * sn ((c + 5) * p + .3f)) + .25f * sn (p); },
    // Black Sap: thick folded sine
    [] (float t, float p) { return std::sin ((1 + 7 * t) * (sn (p) + .25f * sn (2 * p + .13f))) + .3f * sn (p); },
    // Fracture: sine shattered by a self-sync ratio
    [] (float t, float p) { const float r = 1 + 5.5f * t, q = p * r; return sn (q - std::floor (q)) * (1 - .35f * p) + (std::fmod (q, 2.f) < 1 ? .25f : -.25f) * t; },
    // Hollow Trunk: resonant body, few strong low partials
    [] (float t, float p) { return additive (p, 24, [t] (int h) { const float d = ((float) h - 2 - 6 * t) / 1.1f; return (h == 1 ? 1.f : 0.f) + .9f * std::exp (-d * d) + (h & 1 ? .25f : .02f) / (float) h; }, [] (int h) { return .25f * (float) (h & 1); }); },
    // Lichen: comb-like spectrum with travelling notches
    [] (float t, float p) { return additive (p, 110, [t] (int h) { return std::pow (std::fabs (std::cos (kPi * (float) h * (.06f + .17f * t))), 3.f) / std::pow ((float) h, .8f); }, [t] (int h) { return .11f * (float) h * t; }); },
    // Wormhole: spectral dispersion, a saw turning into a chirp
    [] (float t, float p) { return additive (p, 128, [] (int h) { return 1.f / (float) h; }, [t] (int h) { return t * .013f * (float) (h * h) ; }); },
    // Rusted Thorn: rectified, clipped and biased
    [] (float t, float p) { const float s = sn (p) + .5f * t * sn (3 * p + .2f) + .35f * t * sn (11 * p); return clampf ((1 + 5 * t) * (std::fabs (s) * (.3f + .7f * t) + s * (1 - .5f * t)) - .4f, -1, 1); },
    // Pulse Colony: clusters of drifting pulses
    [] (float t, float p) { float s = 0; for (int k = 0; k < 5; ++k) { const float c = wrap01 (.1f + (.03f + .19f * t) * (float) k * (1 + .13f * (float) k)), d = std::fabs (wrap01 (p - c + .5f) - .5f); s += ((k & 1) ? -1.f : 1.f) * std::exp (-d * d * (900 - 500 * t)); } return s; },
    // Moon Bloom: soft choir-like stack of octaves and fifths
    [] (float t, float p) { return sn (p) + .5f * sn (2 * p + .1f) * (.4f + t) + .45f * t * sn (3 * p) + .35f * sn (4 * p + .3f) * t + .3f * t * t * sn (6 * p + .7f) + .28f * t * t * sn (8 * p) + .2f * t * t * t * sn (12 * p + .2f) + .15f * t * t * t * sn (16 * p); },
};
} // namespace

const std::string& tableCategory (int i) {
    static const std::string original[kOriginalTables] { "Harmonic", "Organic", "Forest", "Forest", "Organic", "Metallic", "Organic", "Insects", "Dark", "Experimental", "Forest", "Textural", "Alien", "Distorted", "Psychedelic", "Atmospheric" }, none;
    static const std::vector<std::string> rest = [] { std::vector<std::string> v; for (auto& r : factoryRecipes()) v.push_back (r.category); return v; }();
    return i >= 0 && i < kOriginalTables ? original[i] : i >= kFirstLibrary && i - kFirstLibrary < (int) rest.size() ? rest[(size_t) (i - kFirstLibrary)] : none;
}
bool tableCycle (int table, float t, float* out, int n) {
    if (table >= 0 && table < kOriginalTables) { for (int i = 0; i < n; ++i) out[i] = kGens[table] (t, ((float) i + .5f) / (float) n); return true; }
    const auto& r = factoryRecipes(); table -= kFirstLibrary; return table >= 0 && table < (int) r.size() && cook (r[(size_t) table].recipe, t, out, n);
}
/** Written on eight times as many points and cut in the spectrum, so that sharp edges leave no false partials in the table itself. */
static void build (Wavetable& w, int frames, const std::function<void (float, float*, int)>& cycle) {
    constexpr int over = 4, N = kFrameSize * over; std::vector<float> re ((size_t) N), im ((size_t) N), a ((size_t) kFrameSize), b ((size_t) kFrameSize);
    w.allocate (frames);
    for (int f = 0; f < frames; ++f) {
        cycle (frames > 1 ? (float) f / (float) (frames - 1) : 0.f, re.data(), N); std::fill (im.begin(), im.end(), 0.f); fft (re.data(), im.data(), N, false);
        std::fill (a.begin(), a.end(), 0.f); std::fill (b.begin(), b.end(), 0.f);
        for (int h = 1; h < kFrameSize / 2; ++h) { a[(size_t) h] = a[(size_t) (kFrameSize - h)] = re[(size_t) h] / over; b[(size_t) h] = im[(size_t) h] / over; b[(size_t) (kFrameSize - h)] = -b[(size_t) h]; }
        fft (a.data(), b.data(), kFrameSize, true); w.setFrame (f, a.data());
    }
}
TableBank::TableBank() {
    auto basic = [] (Wavetable& w, float (*g) (float)) { build (w, 1, [g] (float, float* o, int n) { for (int i = 0; i < n; ++i) o[i] = g (((float) i + .5f) / (float) n); }); };
    basic (saw, [] (float p) { return 1 - 2 * p; }); basic (square, [] (float p) { return p < .5f ? 1.f : -1.f; });
    basic (triangle, [] (float p) { return 1 - 4 * std::fabs (wrap01 (p + .25f) - .5f); }); basic (silentUser, [] (float p) { return sn (p); });
}
TableBank::~TableBank() { for (auto& s : slots) delete s.load(); }
void TableBank::put (int i, std::unique_ptr<Wavetable> w) const {
    if (i < 0 || i >= kTableSlots) return;
    const Wavetable* none = nullptr;
    if (slots[i].compare_exchange_strong (none, w.get(), std::memory_order_acq_rel)) w.release();      // two threads may build the same one: the first wins
}
void TableBank::need (int i) const {
    if (get (i) || tableCategory (i).empty()) return;
    auto w = std::make_unique<Wavetable>(); build (*w, i < kOriginalTables ? 16 : factoryRecipes()[(size_t) (i - kFirstLibrary)].frames, [i] (float t, float* o, int n) { if (! tableCycle (i, t, o, n)) std::fill (o, o + n, 0.f); });
    put (i, std::move (w));
}
void TableBank::drop (int i) const { if (i >= 0 && i < kTableSlots) delete slots[i].exchange (nullptr); }

std::shared_ptr<const TableBank> TableBank::shared() {
    static std::mutex m; const std::lock_guard<std::mutex> lock (m);   // plugin instances may be prepared from different threads
    static std::weak_ptr<const TableBank> weak;
    auto s = weak.lock();
    if (! s) { s = std::make_shared<const TableBank>(); weak = s; }
    return s;
}

std::unique_ptr<Wavetable> tableFromFrames (const float* cycles, int frames, int n, bool keepLevels) {
    if (frames < 1 || n < 4) return {};
    frames = std::min (frames, kMaxFrames);
    auto w = std::make_unique<Wavetable>();
    w->allocate (frames);
    std::vector<float> c ((size_t) kFrameSize); float common = 0;
    for (int pass = keepLevels ? 0 : 1; pass < 2; ++pass) for (int f = 0; f < frames; ++f) {
        const float* s = cycles + f * n;
        for (int i = 0; i < kFrameSize; ++i) {
            const float x = (float) i * (float) n / kFrameSize; const int k = (int) x;
            c[(size_t) i] = lerp (s[k % n], s[(k + 1) % n], x - (float) k);
        }
        if (pass == 0) { const float g = Wavetable::levelling (c.data()); if (g > 0) common = common > 0 ? std::min (common, g) : g; }
        else w->setFrame (f, c.data(), common);
    }
    return w;
}

std::unique_ptr<Wavetable> tableFromAudio (const float* x, int n, double fs, std::vector<float>* framesOut) {
    if (n < 256) return {};
    // Pitch: normalised autocorrelation around the loudest region, 40 Hz .. 1 kHz.
    int loud = 0; double best = -1;
    const int win = std::min (n / 2, 4096);
    for (int s = 0; s + 2 * win <= n; s += win) { double e = 0; for (int i = 0; i < win; ++i) e += x[s + i] * x[s + i]; if (e > best) { best = e; loud = s; } }
    const int lo = std::max (8, (int) (fs / 1000)), hi = std::min (win - 1, (int) (fs / 40));
    std::vector<double> corr ((size_t) std::max (hi + 1, 1), 0.0);
    double top = 0;
    for (int lag = lo; lag <= hi; ++lag) {
        double a = 0, e1 = 1e-9, e2 = 1e-9;
        for (int i = 0; i < win; i += 2) { const double u = x[loud + i], v = x[loud + i + lag]; a += u * v; e1 += u * u; e2 += v * v; }
        corr[(size_t) lag] = a / std::sqrt (e1 * e2); top = std::max (top, corr[(size_t) lag]);
    }
    float period = 0;
    if (top > .7)
        for (int lag = lo + 1; lag < hi; ++lag)
            if (corr[(size_t) lag] > .92 * top && corr[(size_t) lag] >= corr[(size_t) lag - 1] && corr[(size_t) lag] >= corr[(size_t) lag + 1]) {
                const double a = corr[(size_t) lag - 1], b = corr[(size_t) lag], c = corr[(size_t) lag + 1], d = a - 2 * b + c;
                period = (float) lag + (float) (std::fabs (d) > 1e-9 ? .5 * (a - c) / d : 0.0); break;
            }
    if (period <= 0) period = (float) std::min (kFrameSize, n / 2);
    const int cycles = std::max (1, (int) ((float) (n - 2) / period) - 1), frames = std::clamp (cycles, 1, kMaxFrames);
    std::vector<float> out ((size_t) (frames * kFrameSize));
    const float fade = .08f;                                              // cross-fade the seam of each cycle
    for (int f = 0; f < frames; ++f) {
        const float start = period * (frames > 1 ? (float) (f * (cycles - 1) / (frames - 1)) : 0.f);
        auto rd = [&] (float pos) { const int i = std::clamp ((int) pos, 0, n - 2); return lerp (x[i], x[i + 1], pos - (float) (int) pos); };
        for (int i = 0; i < kFrameSize; ++i) {
            const float p = (float) i / kFrameSize; float v = rd (start + p * period);
            if (p > 1 - fade && start + (p - 1) * period >= 0) v = lerp (v, rd (start + (p - 1) * period), (p - (1 - fade)) / fade);
            out[(size_t) (f * kFrameSize + i)] = v;
        }
    }
    auto w = tableFromFrames (out.data(), frames, kFrameSize);
    if (framesOut) *framesOut = std::move (out);
    return w;
}

} // namespace singular

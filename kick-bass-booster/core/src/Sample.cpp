#include "kbb/Sample.h"
#include "Dsp.h"

namespace kbb {

SamplePtr Sample::make (const float* const* ch, int count, long frames, double rate) {
    if (count < 1 || frames < 16 || ! (rate > 1000)) return {};
    auto s = std::make_shared<Sample>(); s->rate = rate; s->data.resize ((size_t) std::min<double> ((double) frames, kMaxSeconds * rate)); float top = 0;
    for (size_t i = 0; i < s->data.size(); ++i) { float v = 0; for (int c = 0; c < count; ++c) v += ch[c][i]; v /= (float) count; if (! std::isfinite (v)) v = 0; s->data[i] = v; top = std::max (top, std::abs (v)); }
    if (top < 1e-5f) return {};
    for (auto& v : s->data) v *= .9f / top;
    return s;
}

int detectNote (const Sample& s, int otherwise) {
    // the lag at which the sound looks most like itself, measured after the attack; the shortest of the good ones, or it would be an octave too low
    const int skip = std::max (1, (int) (s.rate / 8000)); std::vector<float> x; const size_t begin = std::min (s.data.size() / 4, (size_t) (s.rate * .03)); float low = 0; const float k = std::min (1.f, (float) (kTwoPi * 900 / s.rate));
    for (size_t i = 0; i < s.data.size() && x.size() < 6000; ++i) { low += k * (s.data[i] - low); if (i >= begin && (i - begin) % (size_t) skip == 0) x.push_back (low); }
    const double rate = s.rate / skip; const int least = (int) (rate / 700), most = std::min ((int) (rate / 24), (int) x.size() / 2); if (most <= least + 2) return otherwise;
    std::vector<double> like ((size_t) most + 1); double best = 0;
    for (int lag = least; lag <= most; ++lag) { double ab = 0, aa = 1e-12, bb = 1e-12; const size_t n = x.size() - (size_t) most; for (size_t i = 0; i < n; ++i) { const double a = x[i], b = x[i + (size_t) lag]; ab += a * b; aa += a * a; bb += b * b; } like[(size_t) lag] = ab / std::sqrt (aa * bb); }
    bool fell = false; int peak = 0; for (int lag = least; lag <= most; ++lag) { fell = fell || like[(size_t) lag] < .5; if (fell) best = std::max (best, like[(size_t) lag]); }
    if (best < .8) return otherwise;
    fell = false; for (int lag = least + 1; lag < most; ++lag) { fell = fell || like[(size_t) lag] < .5; if (fell && like[(size_t) lag] > best * .95 && like[(size_t) lag] >= like[(size_t) lag - 1] && like[(size_t) lag] >= like[(size_t) lag + 1]) { peak = lag; break; } }
    if (peak == 0) return otherwise;
    const double a = like[(size_t) peak - 1], b = like[(size_t) peak], c = like[(size_t) peak + 1], exact = peak + (std::abs (a - 2 * b + c) > 1e-12 ? .5 * (a - c) / (a - 2 * b + c) : 0);
    return (int) std::lround (69 + 12 * std::log2 (rate / exact / 440));
}

static void part (const Sample& s, float from, float to, double& first, double& length) { const double n = (double) s.data.size(); if (to < from) std::swap (from, to); first = std::clamp (from, 0.f, 1.f) * n; length = std::min (n - first, std::max (n * (to - from), s.rate * .004)); if (length < s.rate * .004) { length = std::min (n, s.rate * .004); first = n - length; } }
double SamplePlayer::seconds (const Sample& s, float from, float to, float speed, float stretch) { double a, n; part (s, from, to, a, n); return n / s.rate / speed * stretch; }

void SamplePlayer::start (const Sample* s, float from, float to, bool reverse, bool loop, float speed, float stretch, float rate) {
    *this = {}; sample = s; if (s == nullptr) return;
    part (*s, from, to, first, length); base = s->rate / rate; setSpeed (speed); backwards = reverse; looping = loop; longer = std::abs (stretch - 1) < .01f || loop ? 1.f : stretch; edge = std::min (length / 4, s->rate * .003); hop = (int) (rate * .025f);
}
float SamplePlayer::read (double where) const {
    const double x = backwards ? first + length - 1 - where : first + where; const long i = (long) std::floor (x); const float t = (float) (x - (double) i); const auto& d = sample->data; const long n = (long) d.size();
    const auto v = [&] (long k) { return k < 0 || k >= n ? 0.f : d[(size_t) k]; }; const float a = v (i - 1), b = v (i), c = v (i + 1), e = v (i + 2);
    return b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - e + t * (3 * (b - c) + e - a)));
}
float SamplePlayer::piece (double where) const {
    if (where < 0 || where >= length) return 0;
    float g = 1; if (const double left = length - where; left < edge) g = (float) (left / edge);
    if (first > 1 || backwards) if (where < edge * .2) g *= (float) (where / (edge * .2));     // a part that begins inside the sound: a very short fade in
    return g * read (where);
}
double SamplePlayer::align (double wanted, double like) const {        // moves the new grain a little, to where the wave follows on from the grain before
    const double reach = sample->rate * .011, span = sample->rate * .012; double best = wanted; float most = -1e9f;
    for (double d = -reach; d <= reach; d += 4) { const double w = wanted + d; if (w < 0) continue; float ab = 0, bb = 1e-6f; for (double k = 0; k < span; k += 9) { const float a = read (std::min (length, like + k)), b = read (std::min (length, w + k)); ab += a * b; bb += b * b; } const float score = ab / std::sqrt (bb); if (score > most) { most = score; best = w; } }
    return best;
}
float SamplePlayer::next() {
    if (sample == nullptr) return 0;
    if (looping) {
        const double blend = std::min (length / 3, sample->rate * .015), turn = length - blend; float x = read (at);
        if (at >= turn) { const float u = (float) ((at - turn) / blend); x += u * (read (at - turn) - x); }
        else if (played < edge * .2 && (first > 1 || backwards)) x *= (float) (played / (edge * .2));
        played += step; at += step; if (at >= length) at -= turn; if (at >= length) at = 0;
        return x;
    }
    if (longer == 1) { const float x = piece (at); at += step; if (at >= length) sample = nullptr; return x; }
    if (inHop == 0) { if (at == 0 && firstHop) grain[1] = 0; else { grain[0] = grain[1]; grain[1] = align (at, grain[0]); firstHop = false; } }
    float x = piece (grain[1]); if (! firstHop) { const float u = .5f - .5f * std::cos (std::numbers::pi_v<float> * (float) inHop / (float) hop); x = piece (grain[0]) * (1 - u) + x * u; }
    grain[0] += step; grain[1] += step; at += step / (double) longer; inHop = inHop + 1 == hop ? 0 : inHop + 1; if (at >= length) sample = nullptr;
    return x;
}

} // namespace kbb

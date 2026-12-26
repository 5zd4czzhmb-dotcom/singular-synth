#include "kbb/Spectrum.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

namespace kbb {

std::array<float, Spectrum::kBands> Spectrum::of (const float* x, double rate) {
    constexpr int n = kSamples; static_assert ((n & (n - 1)) == 0); using C = std::complex<float>;
    static const std::vector<C> turn = [] { std::vector<C> t (n / 2); for (int i = 0; i < n / 2; ++i) t[(size_t) i] = std::polar (1.f, -2 * std::numbers::pi_v<float> * (float) i / n); return t; }();
    std::vector<C> a (n); for (int i = 0, j = 0; i < n; ++i) { a[(size_t) j] = x[i] * (.5f - .5f * std::cos (2 * std::numbers::pi_v<float> * ((float) i + .5f) / n)); int bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; }
    for (int size = 2; size <= n; size *= 2) for (int from = 0; from < n; from += size) for (int k = 0; k < size / 2; ++k) { auto& p = a[(size_t) (from + k)]; auto& q = a[(size_t) (from + k + size / 2)]; const C w = turn[(size_t) (k * (n / size))], t { q.real() * w.real() - q.imag() * w.imag(), q.real() * w.imag() + q.imag() * w.real() }; q = p - t; p += t; }
    const auto level = [&] (int bin) { return std::abs (a[(size_t) std::clamp (bin, 1, n / 2 - 1)]) * 4 / n; }; std::array<float, kBands> out {};
    for (int b = 0; b < kBands; ++b) {
        const auto at = [&] (double band) { return 20 * std::pow (1000.0, band / (kBands - 1.0)) * n / rate; }; const double middle = at (b); float v = 0;
        if (middle < n / 2 - 1) { const int from = (int) std::ceil (at (b - .5)), to = (int) std::floor (at (b + .5)), low = (int) middle; const float part = (float) (middle - low); v = level (low) + part * (level (low + 1) - level (low)); for (int i = from; i <= std::min (to, n / 2 - 1); ++i) v = std::max (v, level (i)); }
        out[(size_t) b] = std::max (-90.f, 20 * std::log10 (v + 1e-9f));
    }
    return out;
}

} // namespace kbb

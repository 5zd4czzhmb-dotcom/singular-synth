#include "vortex/Bass.h"
#include "vortex/Phrase.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace vortex {
// ---------------------------------------------------------------- the map
bool BassMap::known() const { return std::any_of (steps.begin(), steps.end(), [] (int k) { return k >= 0; }); }
bool BassMap::rest (int b) const { if (b < 0 || b >= bars()) return false; for (int k = 0; k < 16; ++k) if (steps[(size_t) (16 * b + k)] != None) return false; return true; }
int BassMap::breaks() const { int n = 0; for (int b = 0; b < bars(); ++b) n += rest (b) && ! (b && rest (b - 1)); return known() ? n : 0; }
int BassMap::barsAway() const { int n = 0; for (int b = 0; b < bars(); ++b) n += rest (b); return n; }
std::vector<std::uint8_t> BassMap::plan() const { std::vector<std::uint8_t> p ((size_t) bars(), 0); if (known()) for (int b = 0; b < bars(); ++b) if (rest (b)) p[(size_t) b] = b + 1 < bars() && ! rest (b + 1) ? 2 : 1; return p; }
std::vector<std::int8_t> BassMap::under (int length) const {
    length = std::clamp (length, 1, 64); std::vector<std::int8_t> out ((size_t) length * 16, None);
    for (int i = 0; i < length * 16; ++i) { std::array<int, 128> count {}; int none = 0, best = 0; for (int at = i; at < (int) steps.size(); at += length * 16) { if (rest (at / 16)) continue; const int k = steps[(size_t) at]; if (k >= 0) ++count[(size_t) k]; else none += k == None; } for (int k = 1; k < 128; ++k) if (count[(size_t) k] > count[(size_t) best]) best = k; if (count[(size_t) best] > 0 && count[(size_t) best] * 2 >= none) out[(size_t) i] = (std::int8_t) best; }
    for (int b = 0; b < length; ++b) { bool any = false; for (int k = 0; k < 16; ++k) any = any || out[(size_t) (b * 16 + k)] >= 0; if (! any && length > 1) { const auto one = under (1); std::copy (one.begin(), one.end(), out.begin() + b * 16); } } return out;      // a phrase longer than what was heard
}
std::array<float, 16> BassMap::busy() const { std::array<float, 16> o {}; std::array<int, 16> n {}; for (int i = 0; i < (int) steps.size(); ++i) if (! rest (i / 16) && steps[(size_t) i] != Unknown) { o[(size_t) (i % 16)] += steps[(size_t) i] >= 0; ++n[(size_t) (i % 16)]; } for (size_t k = 0; k < 16; ++k) if (n[k]) o[k] /= (float) n[k]; return o; }
void BassMap::tune() {
    std::array<int, 12> count {}; int all = 0; for (int k : steps) if (k >= 0) { ++count[(size_t) (k % 12)]; ++all; } scale = -1; if (! all) return; root = (int) (std::max_element (count.begin(), count.end()) - count.begin());
    for (auto& c : count) if (c < std::max (2, all / 50)) c = 0;      // a stray reading is not a note of the scale
    if (std::count_if (count.begin(), count.end(), [] (int c) { return c > 0; }) < 3) return; int least = all + 1;
    for (int s : { 0, 3, 1, 2, 5, 4 }) { int out = 0; for (int k = 0; k < 12; ++k) { const auto& in = scaleSteps (s); if (count[(size_t) ((root + k) % 12)] && std::find (in.begin(), in.end(), k) == in.end()) out += count[(size_t) ((root + k) % 12)]; } if (out < least) { least = out; scale = s; } } if (least > all / 8) scale = kScales - 1;
}
std::string BassMap::write() const { std::string s = "1|" + std::to_string (std::lround (bpm * 100)) + "|" + std::to_string (root) + "|" + std::to_string (scale) + "|"; for (int k : steps) s += k == None ? '.' : k < 0 ? '?' : (k = std::clamp (k, kLow, kLow + kKeys - 1) - kLow) < 26 ? (char) ('A' + k) : (char) ('a' + k - 26); return s; }
BassMap BassMap::read (const std::string& s) {
    BassMap m; int f[4]; const char* p = s.c_str(); for (int& x : f) { char* end = nullptr; const long v = std::strtol (p, &end, 10); if (end == p || *end != '|') return {}; x = (int) std::clamp (v, -1000000L, 1000000L); p = end + 1; } if (f[0] != 1 || f[1] < 2000 || f[1] > 99900) return {};
    for (; *p; ++p) { const char c = *p; if (c == '.') m.steps.push_back (None); else if (c == '?') m.steps.push_back (Unknown); else if (c >= 'A' && c <= 'Z') m.steps.push_back ((std::int8_t) (kLow + c - 'A')); else if (c >= 'a' && c <= 'z') m.steps.push_back ((std::int8_t) (kLow + 26 + c - 'a')); else return {}; }
    if (m.steps.size() % 16 || m.bars() > kMostBars) return {}; m.bpm = f[1] / 100.; m.root = std::clamp (f[2], 0, 11); m.scale = std::clamp (f[3], -1, kScales - 1); return m;
}

// ---------------------------------------------------------------- listening
namespace {
constexpr double tau = 6.283185307179586;
/** Second order, run twice for 24 dB an octave. */
std::vector<float> pass (const float* in, int n, double rate, double hz, bool high) {
    std::vector<float> o (in, in + n); const double w = tau * hz / rate, c = std::cos (w), a = std::sin (w) * .7071, g = 1 / (1 + a), b0 = (high ? 1 + c : 1 - c) / 2 * g, b1 = (high ? -(1 + c) : 1 - c) * g, a1 = -2 * c * g, a2 = (1 - a) * g;
    for (int turn = 0; turn < 2; ++turn) { double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (float& s : o) { const double x = s, y = b0 * x + b1 * x1 + b0 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; s = (float) y; } } return o;
}
/** Where the low end strikes: how much louder each short hop is than the one before. */
struct Strikes { std::vector<float> v; double hop; };
/** How well strikes fall on a grid, 0 to 1: sixteenths and beats. Gives the place of the sixteenths too, in seconds. */
double fit (const Strikes& o, int from, int to, double bpm, double* place = nullptr) {
    double sum = 0, out[2] {}, angle = 0; for (int i = from; i < to; ++i) sum += o.v[(size_t) i]; if (sum <= 0) return 0;
    for (int h = 0; h < 2; ++h) { const double f = bpm / 60 * (h ? 1 : 4), w = tau * f * o.hop, c = std::cos (w), s = std::sin (w); double re = std::cos (w * from), im = std::sin (w * from), a = 0, b = 0; for (int i = from; i < to; ++i) { a += o.v[(size_t) i] * re; b += o.v[(size_t) i] * im; const double t = re * c - im * s; im = re * s + im * c; re = t; } out[h] = std::hypot (a, b) / sum; if (! h) { angle = std::atan2 (b, a); if (place) *place = angle / (tau * f); } }
    return out[0] + .6 * out[1];
}
double findTempo (const Strikes& o, double hint, double seconds) {
    const int n = (int) o.v.size(), piece = std::min (n, (int) (12 / o.hop)); int from = 0; { double now = 0, most = 0; for (int i = 0; i < n; ++i) { now += o.v[(size_t) i]; if (i >= piece) now -= o.v[(size_t) (i - piece)]; if (i >= piece - 1 && now > most) { most = now; from = i - piece + 1; } } }
    double best = 0, at = 190; for (double b = 138; b < 250; b += .1) if (const double s = fit (o, from, from + piece, b); s > best) { best = s; at = b; }
    if (hint > 20) { const double bars = seconds * hint / 240, off = std::abs (bars - std::round (bars)) * 240 / hint; if (fit (o, from, from + piece, hint) > best * .6 || (bars > .9 && off < .004)) return hint; }
    double width = .12; for (int size = piece * 2;; size *= 2) { const int a = std::max (0, std::min (from, n - size)), b = std::min (n, a + size); double top = 0, here = at; for (int k = -12; k <= 12; ++k) if (const double x = at + width * k / 12, s = fit (o, a, b, x); s > top) { top = s; here = x; } at = here; width *= .5; if (b - a == n) break; }
    for (double round : { 1., .5, .1 }) { const double x = std::round (at / round) * round; if (std::abs (x - at) < .13 && fit (o, 0, n, x) > fit (o, 0, n, at) * .97) return x; } return at;      // songs are written at round tempos
}
/** The pitch of a short piece in Hz, from its first harmonics. */
double toneOf (const float* x, int n, double rate) {
    std::vector<double> y ((size_t) n); for (int i = 0; i < n; ++i) y[(size_t) i] = x[i] * (.5 - .5 * std::cos (tau * (i + .5) / n)); const auto level = [&] (double hz) { const double c = 2 * std::cos (tau * hz / rate); double a = 0, b = 0; for (double v : y) { const double t = v + c * a - b; b = a; a = t; } return std::sqrt (std::max (0., a * a + b * b - c * a * b)); };
    const auto score = [&] (double key) { static constexpr double weight[] { 0, 1, .7, .55, .45, .35, .3 }; const double hz = 440 * std::exp2 ((key - 69) / 12.); double all = 0; for (int h = 1; h <= 6; ++h) if (hz * h < 600) all += weight[h] * std::sqrt (level (hz * h)); return all; };
    double key = 27, top = 0; for (double k = 26; k < 55; k += .25) if (const double l = score (k); l > top) { top = l; key = k; } for (double width = .12; width > .03; width *= .5) for (double to : { key - width, key + width }) if (const double l = score (to); l > top) { top = l; key = to; } return 440 * std::exp2 ((key - 69) / 12);
}
}

BassMap hearBass (const float* in, int frames, double rate, double hint) {
    BassMap m; if (! in || frames < rate * .5 || rate < 4000) return m; std::vector<float> made; { bool good = true; for (int i = 0; i < frames && good; ++i) good = std::isfinite (in[i]); if (! good) return m; }
    if (const int by = (int) (rate / 8000); by > 1) { const auto soft = pass (in, frames, rate, 1500, false); made.resize ((size_t) (frames / by)); for (size_t i = 0; i < made.size(); ++i) made[i] = soft[i * (size_t) by]; in = made.data(); frames = (int) made.size(); rate /= by; }
    const auto low = pass (pass (in, frames, rate, 30, true).data(), frames, rate, 115, false), wide = pass (in, frames, rate, 420, false), wider = pass (in, frames, rate, 900, false); auto buzz = pass (in, frames, rate, 900, true); for (float& x : buzz) x = std::abs (x); buzz = pass (buzz.data(), frames, rate, 900, false); std::vector<float> piece ((size_t) (rate * 2) + 8); const int hop = std::max (1, (int) (rate * .005)); Strikes o; o.hop = hop / rate; { double was = 0, slow = 0; for (int i = 0; i + hop <= frames; i += hop) { double q = 0; for (int k = i; k < i + hop; ++k) q += (double) wide[(size_t) k] * wide[(size_t) k]; q = std::sqrt (q / hop); slow = std::max (q, slow * .8); o.v.push_back ((float) std::max (0., q - was)); was = slow; } }
    { double most = 0; for (float x : low) most = std::max (most, (double) std::abs (x)); if (most < 1e-4) return m; }
    m.bpm = findTempo (o, hint, frames / rate); const double step = rate * 15 / m.bpm; double place = 0; fit (o, 0, (int) o.v.size(), m.bpm, &place); double shift = (place - .002) * rate; if (std::abs (shift) < step * .16) shift = 0;       // what a file may have before its first beat is small
    const int all = (int) std::lround (frames / step), count = std::min (BassMap::kMostBars, std::max (1, (all + 8) / 16)) * 16; constexpr int kShift = 28; struct Seen { double loud = 0, key = 0, fall = 0; std::array<float, kShift> alike {}; }; std::vector<Seen> seen ((size_t) count);
    for (int i = 0; i < count; ++i) {
        auto& s = seen[(size_t) i]; const int a = (int) std::lround (shift + i * step), from = std::max (0, a + (int) (step * .1)), to = std::min (frames, a + (int) step); if (to - from < step * .5) continue; double q = 0; for (int k = from; k < to; ++k) q += (double) low[(size_t) k] * low[(size_t) k]; s.loud = q / (to - from); if (s.loud < 1e-9) continue;
        const int span = std::min (frames - from, (int) (step * 1.05)); s.key = 69 + 12 * std::log2 (toneOf (wider.data() + from, span, rate) / 440);
        { const int at = std::max (0, a), n = std::min (frames - at, (int) (step * .95)); double mean = 0; for (int k = 0; k < n; ++k) mean += buzz[(size_t) (at + k)]; mean /= std::max (1, n); for (int k = 0; k < n; ++k) piece[(size_t) k] = (float) (buzz[(size_t) (at + k)] - mean);      // how alike its upper waves are one period later, for periods around the one just read
          const double hz = 440 * std::exp2 ((s.key - 69) / 12); std::vector<double> alike; const int first = std::max (1, (int) (rate / (hz * std::exp2 (1.9 / 12)))), last = std::min (n * 7 / 10, (int) (rate / (hz * std::exp2 (-1.1 / 12))) + 2); for (int t = first; t <= last; ++t) { double ab = 0, q = 1e-12; for (int i = 0; i + t < n; ++i) { ab += (double) piece[(size_t) i] * piece[(size_t) (i + t)]; q += (double) piece[(size_t) i] * piece[(size_t) i] + (double) piece[(size_t) (i + t)] * piece[(size_t) (i + t)]; } alike.push_back (2 * ab / q); }
          for (int k = 0; k < kShift; ++k) { const double t = rate / (hz * std::exp2 ((k * .1 - 1) / 12)) - first; const int whole = (int) t; if (whole >= 0 && whole + 1 < (int) alike.size()) s.alike[(size_t) k] = (float) (alike[(size_t) whole] + (t - whole) * (alike[(size_t) whole + 1] - alike[(size_t) whole])); } }
        const auto bright = [&] (int f, int n) { f = std::max (1, f); n = std::min (n, frames - f); double d = 0, q = 1e-12; for (int k = f; k < f + n; ++k) { const double e = wide[(size_t) k] - wide[(size_t) k - 1]; d += e * e; q += (double) wide[(size_t) k] * wide[(size_t) k]; } return .5 * std::log2 (d / q + 1e-9); }; s.fall = bright (a + (int) (rate * .002), (int) (rate * .012)) - bright (a + (int) (step * .4), (int) (step * .5));
    }
    constexpr double floor = .1;
    // is the beat a kick? It is when it sounds unlike the sixteenths around it: louder, or falling faster
    const auto level = [&] (bool beat) { std::vector<double> v; for (int i = 0; i < count; ++i) if ((i % 4 == 0) == beat && seen[(size_t) i].loud > 1e-9) v.push_back (seen[(size_t) i].loud); if (v.empty()) return 0.; std::sort (v.begin(), v.end()); return v[v.size() * 80 / 100]; }; const double onBeat = level (true), off = level (false), top = std::max (off, onBeat * .02);
    double falls[2] {}; int many[2] {}; for (int i = 0; i < count; ++i) if (seen[(size_t) i].loud > (i % 4 ? top : onBeat) * .2) { falls[i % 4 == 0] += seen[(size_t) i].fall; ++many[i % 4 == 0]; } const double unlike = falls[1] / std::max (1, many[1]) - falls[0] / std::max (1, many[0]), louder = 10 * std::log10 ((onBeat + 1e-12) / (off + 1e-12)); const bool kick = many[1] > 0 && (std::abs (louder) > 2.5 || unlike > .35); std::array<int, 128> keys {}; m.steps.assign ((size_t) count, BassMap::None);
    // a filter that closes on each note makes its low end read flat, always by the same amount; its upper waves do not: they say by how much
    std::array<double, kShift> alike {}; for (int i = 0; i < count; ++i) if (const auto& s = seen[(size_t) i]; s.loud > top * .04 && ! (kick && i % 4 == 0)) for (size_t k = 0; k < kShift; ++k) alike[k] += s.alike[k]; const int peak = (int) (std::max_element (alike.begin(), alike.end()) - alike.begin()); double mean = 0; for (double x : alike) mean += x / kShift; const double bend = peak > 0 && peak < kShift - 1 && alike[(size_t) peak] - mean > .003 * count ? std::clamp (peak * .1 - 1 + .1, 0., 1.4) : .2;
    for (int i = 0; i < count; ++i) { const auto& s = seen[(size_t) i]; if (s.loud < top * floor || (kick && i % 4 == 0)) continue; const int key = std::clamp ((int) std::lround (s.key + bend), BassMap::kLow, BassMap::kLow + BassMap::kKeys - 1); m.steps[(size_t) i] = (std::int8_t) key; ++keys[(size_t) key]; }
    if (kick) for (int i = 1; i < count; i += 4) { double other = 0; for (int k = 1; k < 3 && i + k < count; ++k) other = std::max (other, seen[(size_t) (i + k)].loud); if (other < top * .04 && seen[(size_t) i].loud < seen[(size_t) i - 1].loud * .35) m.steps[(size_t) i] = BassMap::None; }      // the tail of a kick that plays alone
    const int usual = (int) (std::max_element (keys.begin(), keys.end()) - keys.begin()); for (auto& k : m.steps) if (k == BassMap::Unknown) k = keys[(size_t) usual] ? (std::int8_t) usual : BassMap::None;       // something low, too rough to name: the key it plays most
    for (int b = 0; b < count / 16; ++b) { int n = 0; for (int k = 0; k < 16; ++k) n += m.steps[(size_t) (b * 16 + k)] >= 0; if (n == 1) for (int k = 0; k < 16; ++k) m.steps[(size_t) (b * 16 + k)] = BassMap::None; }      // one stray reading is not a bass
    m.tune(); return m;
}
}

#include "kbb/Match.h"
#include "Dsp.h"
#include <cstdio>

namespace kbb {
namespace {
constexpr double kRate = 48000;
using Sound = std::vector<float>;
struct Beat { Sound kick, bass; int first = 0; };                      // one beat of each, as it goes around; first: where the first bass note starts

float db (double power) { return (float) (10 * std::log10 (power + 1e-12)); }
/** One beat with only one of the two sounds. The other one still runs unheard, so that the Booster does what it does in the mix. */
constexpr float kApart = 24;                                           // rendered that much lower, far from the safety of the output, then brought back
enum Who { kickOnly, bassOnly, bothThroughMaster };
Sound play (std::vector<float> v, double bpm, Who who, const SamplePtr& ks, const SamplePtr& bs) {
    if (v[G_GROOVE] < 1) v[G_GROOVE] = 2;
    v[G_SLOT] = v[G_SWING] = v[G_HUMAN] = v[G_FILL] = v[M_LIMIT] = 0; v[M_LEVEL] = -kApart; if (who != bothThroughMaster) v[M_LOW] = v[M_MID] = v[M_HIGH] = v[M_TRANS] = v[M_SAT] = v[M_CLIP] = 0;
    Engine e; e.loadState (v.data()); e.setSample (Engine::kickSample, ks); e.setSample (Engine::bassSample, bs); e.mute (who == bassOnly, who == kickOnly, true); e.prepare (kRate); e.transport (bpm, 0, true);
    const int beat = (int) std::lround (60 / bpm * kRate), skip = Engine::latency (kRate) + beat; Sound l ((size_t) (skip + beat)), r (l.size()); e.render (l.data(), r.data(), skip + beat);
    Sound x ((size_t) beat); const float up = dbToGain (kApart); for (int i = 0; i < beat; ++i) x[(size_t) i] = .5f * up * (l[(size_t) (skip + i)] + r[(size_t) (skip + i)]);
    return x;
}
/** Everything under `hz`, going round the beat twice so that the filter has no start. Both sounds go through the same filter: their phases stay comparable. */
Sound low (const Sound& x, float hz) {
    Sound y = x; const float k = 1 - std::exp (-kTwoPi * hz / (float) kRate); float z[4] {};
    for (int turn = 0; turn < 2; ++turn) for (size_t i = 0; i < x.size(); ++i) { float s = x[i]; for (float& m : z) s = m += k * (s - m); y[i] = s; }
    return y;
}
double power (const Sound& x, int from, int n) { double sum = 0; const int size = (int) x.size(); for (int i = 0; i < n; ++i) { const float s = x[(size_t) (((from + i) % size + size) % size)]; sum += (double) s * s; } return sum / std::max (1, n); }
double loudest (const Sound& x, int n) { double top = 0; for (int i = 0; i < (int) x.size(); i += n / 4) top = std::max (top, power (x, i, n)); return top; }
double partial (const Sound& x, int from, int n, double hz) {          // power at one frequency, in a window that fades at both ends
    const double w = 2 * std::numbers::pi * hz / kRate, cw = std::cos (w), sw = std::sin (w); double c = 1, s = 0, re = 0, im = 0, weight = 0;
    for (int i = 0; i < n; ++i) { const double u = .5 - .5 * std::cos (2 * std::numbers::pi * (i + .5) / n), a = u * x[(size_t) ((from + i) % (int) x.size())]; re += a * c; im += a * s; weight += u; const double t = c * cw - s * sw; s = s * cw + c * sw; c = t; }
    return 2 * (re * re + im * im) / (weight * weight);
}
/** The pitch a kick settles on: the strongest frequency of the part that follows its sweep, while there is still something to hear. */
float settled (const Sound& kick) {
    const Sound x = low (kick, 200); const int piece = (int) (.01 * kRate); const double top = loudest (x, piece); if (top < 1e-7) return 0;
    int end = 0; for (int i = 0; i + piece <= (int) x.size(); i += piece) if (power (x, i, piece) > top * .02) end = i + piece;
    const int from = std::max ((int) (end * .4), end - (int) (.06 * kRate)), n = std::max ((int) (.05 * kRate), end - from); double best = 0, hz = 0;
    const auto look = [&] (double a, double b, double step) { for (double f = a; f <= b; f *= step) if (const double p = partial (x, from, n, f); p > best) { best = p; hz = f; } };
    look (25, 160, 1.02); const double near = hz; look (near / 1.02, near * 1.02, 1.002); return (float) hz;
}
float nearest (float from, float to) { const float d = 12 * std::log2 (to / from); return d - 12 * std::round (d / 12); }       // semitones, whatever the octave
Match::Measure compare (const Beat& b, const std::vector<float>& v) {
    Match::Measure m; const int size = (int) b.kick.size(), piece = (int) (.02 * kRate);
    m.kickHz = settled (b.kick); m.bassHz = noteToHz (v[B_ROOT] + v[B_PITCH] + v[B_FINE] / 100); m.apart = m.kickHz > 0 ? nearest (m.kickHz, m.bassHz) : 0;
    const auto peak = [] (const Sound& x) { double p = 0; for (float s : x) p = std::max (p, (double) std::abs (s)); return db (p * p); };
    const Sound kl = low (b.kick, 150), bl = low (b.bass, 150); const double kickTop = loudest (kl, piece), bassTop = loudest (bl, piece);
    m.kickPeak = peak (b.kick); m.bassPeak = peak (b.bass); m.kickRms = db (power (b.kick, 0, size)); m.bassRms = db (power (b.bass, 0, size)); m.kickLow = db (power (kl, 0, size)); m.bassLow = db (power (bl, 0, size));
    m.kickLeft = std::max (-60.f, db (power (kl, b.first, 2 * piece)) - db (kickTop)); m.bassLeft = std::max (-60.f, db (power (bl, piece / 4, piece)) - db (bassTop));
    double over = 0, all = 0, sum = 0, apart = 0;
    for (int i = 0; i < size; i += piece) {                              // both at once: each within 20 dB of its loudest moment
        const double k = power (kl, i, piece), s = power (bl, i, piece); all += s; if (k < kickTop * .01 || s < bassTop * .01) continue;
        over += std::min (k, s); double t = 0; for (int j = i; j < i + piece; ++j) { const double x = kl[(size_t) (j % size)] + bl[(size_t) (j % size)]; t += x * x; } sum += t / piece; apart += k + s;
    }
    m.shared = all > 0 ? (float) (over / all) : 0; m.together = apart > 0 ? db (sum / apart + 1e-6) : 0;
    const auto top = [&] (Sound x) { const float k = 1 - std::exp (-kTwoPi * 2000 / (float) kRate); float z[4] {}; for (float& v : x) for (float& l : z) v -= l += k * (v - l); return db (loudest (x, (int) (.005 * kRate))); }; m.kickTop = top (b.kick); m.bassTop = top (b.bass);
    Sound both = b.kick; for (size_t i = 0; i < both.size(); ++i) both[i] += b.bass[i]; m.peak = peak (both) + v[M_LEVEL];
    return m;
}
int firstBass (const std::vector<float>& v, double bpm) { for (const auto& n : Pattern::basic (v[G_GROOVE] < 1 ? 2 : (int) v[G_GROOVE]).notes) if (n.lane == Note::bass) return (int) (n.at / (double) Pattern::kBeat * 60 / bpm * kRate); return 0; }
} // namespace

Match::Measure Match::measure (const float* params, double bpm, SamplePtr ks, SamplePtr bs) {
    const std::vector<float> v (params, params + P_COUNT); return compare ({ play (v, bpm, kickOnly, ks, bs), play (v, bpm, bassOnly, ks, bs), firstBass (v, bpm) }, v);
}
Match Match::of (const float* params, double bpm, SamplePtr ks, SamplePtr bs) {
    Match m; std::vector<float> v (params, params + P_COUNT); for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = sanitise (i, v[(size_t) i]);
    const int first = firstBass (v, bpm); const Beat beat { play (v, bpm, kickOnly, ks, bs), play (v, bpm, bassOnly, ks, bs), first }; m.now = compare (beat, v); const auto& now = m.now;
    if (v[M_LOW] != 0 || v[M_MID] != 0 || v[M_HIGH] != 0 || v[M_TRANS] != 0 || v[M_SAT] > 0 || v[M_CLIP] > 0) { double p = 0; for (float x : play (v, bpm, bothThroughMaster, ks, bs)) p = std::max (p, (double) std::abs (x)); m.now.peak = db (p * p) + v[M_LEVEL]; }
    if (now.kickRms < -60 || now.bassRms < -60) { m.kick.fill (-72); m.bass.fill (-72); return m; }        // one of them is silent: nothing to compare
    const auto with = [&v] (std::initializer_list<std::pair<int, float>> l) { auto w = v; for (auto [i, x] : l) w[(size_t) i] = sanitise (i, x); return w; };
    const auto advise = [&] (const char* id, std::vector<float> w, float before, float after) { Advice a { id, {}, before, after }; for (int i = 0; i < P_COUNT; ++i) if (w[(size_t) i] != v[(size_t) i]) a.values.push_back ({ i, w[(size_t) i] }); if (! a.values.empty()) m.advice.push_back (std::move (a)); };
    const auto newKick = [&] (const std::vector<float>& w) { return compare ({ play (w, bpm, kickOnly, ks, bs), beat.bass, first }, w); }; const auto newBass = [&] (const std::vector<float>& w) { return compare ({ beat.kick, play (w, bpm, bassOnly, ks, bs), first }, w); };
    const auto newBoth = [&] (const std::vector<float>& w) { return measure (w.data(), bpm, ks, bs); };

    if (now.kickHz > 0 && std::abs (now.apart) > .6f) {                 // the kick moves, by the shortest way: the bass follows the key of the track
        const bool synth = v[KS_SYNTH] > 0 || ks == nullptr; const float ratio = std::exp2 (now.apart / 12); float to = v[K_END] * ratio; if (to > 120) to /= 2; if (to < 25) to *= 2;
        const auto w = synth ? with ({ { K_END, to } }) : with ({ { KS_TUNE, v[KS_TUNE] + now.apart } }); const auto then = newKick (w); if (std::abs (then.apart) < .5f * std::abs (now.apart)) advise ("tune", w, now.apart, then.apart);
    }
    if (now.shared > .04f && now.together < .5f && std::abs (now.apart) <= .6f) {                      // two sounds out of tune have no lasting phase. Turning the bass, and flipping it, go through every phase there is
        float best = now.together; std::vector<float> w; for (int turn = 0; turn < 180; turn += 30) {
            auto t = with ({ { X_PHASE, (float) turn } }); Beat b { beat.kick, play (t, bpm, bassOnly, ks, bs), first };
            for (int flip = 0; flip < 2; ++flip) { if (flip) { for (float& x : b.bass) x = -x; t[B_POLARITY] = 1 - v[B_POLARITY]; } if (const float g = compare (b, t).together; g > best + (flip ? .3f : 0.f)) { best = g; w = t; } }
        }
        if (best > now.together + 1.5f) advise ("phase", w, now.together, best);
    }
    if (now.shared > .45f) {                                            // two ways out: a shorter kick, or a bass that steps back
        for (float f = .85f; f > .4f; f *= .85f) { const auto w = with ({ { K_TAIL, std::max (60.f, v[K_TAIL] * f) }, { K_DECAY, v[K_DECAY] * f }, { K_RELEASE, v[K_RELEASE] * f } }); const auto then = newKick (w); if (then.shared < .4f || f < .5f) { if (then.shared < now.shared - .05f && v[KS_SYNTH] > 0) advise ("tail", w, now.shared, then.shared); break; } }
        for (float x = std::max (.3f, v[X_BOOST] + .15f); x < .75f; x += .15f) { const auto w = with ({ { X_BOOST, x } }); const auto then = newBoth (w); if (then.shared < .4f || x > .6f) { if (then.shared < now.shared - .05f) advise ("share", w, now.shared, then.shared); break; } }
    }
    if (now.bassLeft > -18) for (float f = .85f; f > .3f; f *= .85f) { const auto w = with ({ { G_GATE, v[G_GATE] * f }, { B_RELEASE, std::min (v[B_RELEASE], std::max (8.f, v[B_RELEASE] * f * f)) } }); const auto then = newBass (w); if (then.bassLeft < -24 || f < .4f) { if (then.bassLeft < now.bassLeft - 3) advise ("gate", w, now.bassLeft, then.bassLeft); break; } }
    if (const float lead = now.kickRms - now.bassRms; lead < -3 || lead > 9) { const float wanted = lead < 0 ? 1.f : 6.f; const auto w = with ({ { B_LEVEL, v[B_LEVEL] + lead - wanted } }); const auto then = newBass (w); if (std::abs (then.kickRms - then.bassRms - wanted) < std::abs (lead - wanted) - 1) advise ("level", w, lead, then.kickRms - then.bassRms); }
    if (const float lead = now.kickTop - now.bassTop; lead < 3) {
        if (v[B_BRIGHT] > -11) { const auto w = with ({ { B_BRIGHT, v[B_BRIGHT] - std::clamp (6 - lead, 3.f, 8.f) } }); const auto then = newBass (w); if (then.kickTop - then.bassTop > lead + 1) advise ("bright", w, lead, then.kickTop - then.bassTop); }
        if (v[KS_SYNTH] > 0 && v[K_CLICK] < .9f) { const auto w = with ({ { K_CLICK, v[K_CLICK] + .35f } }); const auto then = newKick (w); if (then.kickTop - then.bassTop > lead + 1) advise ("click", w, lead, then.kickTop - then.bassTop); }
    }
    if (now.peak > -.1f && v[M_LIMIT] <= 0) { const auto w = with ({ { M_LEVEL, v[M_LEVEL] - now.peak - 1 } }); advise ("peak", w, now.peak, now.peak + w[M_LEVEL] - v[M_LEVEL]); }

    double top = 1e-12; std::array<double, kBands> k {}, b {}; const int size = (int) beat.kick.size();
    for (int i = 0; i < kBands; ++i) { const double hz = 20 * std::pow (1000.0, i / (kBands - 1.0)); const int n = (int) std::min<double> (size, std::max (1024.0, kRate * 12 / hz)); k[(size_t) i] = partial (beat.kick, 0, n, hz); b[(size_t) i] = partial (beat.bass, first, n, hz); top = std::max ({ top, k[(size_t) i], b[(size_t) i] }); }
    for (size_t i = 0; i < kBands; ++i) { m.kick[i] = std::max (-72.f, db (k[i] / top)); m.bass[i] = std::max (-72.f, db (b[i] / top)); }
    return m;
}
std::string Match::json() const {
    std::string s = "{"; char t[96]; const auto put = [&] (const char* name, float x) { std::snprintf (t, sizeof t, "\"%s\":%.3f,", name, (double) x); s += t; }; const auto list = [&] (const char* name, const auto& l) { s += std::string ("\"") + name + "\":["; for (size_t i = 0; i < l.size(); ++i) { std::snprintf (t, sizeof t, "%s%.1f", i ? "," : "", (double) l[i]); s += t; } s += "],"; };
    put ("kickHz", now.kickHz); put ("bassHz", now.bassHz); put ("apart", now.apart); put ("kickPeak", now.kickPeak); put ("bassPeak", now.bassPeak); put ("kickRms", now.kickRms); put ("bassRms", now.bassRms); put ("kickLow", now.kickLow); put ("bassLow", now.bassLow);
    put ("kickLeft", now.kickLeft); put ("bassLeft", now.bassLeft); put ("shared", now.shared); put ("together", now.together); put ("kickTop", now.kickTop); put ("bassTop", now.bassTop); put ("peak", now.peak); list ("kick", kick); list ("bass", bass); s += "\"advice\":[";
    for (size_t i = 0; i < advice.size(); ++i) { const auto& a = advice[i]; std::snprintf (t, sizeof t, "%s{\"id\":\"%s\",\"before\":%.3f,\"after\":%.3f,\"values\":[", i ? "," : "", a.id, (double) a.before, (double) a.after); s += t; for (size_t k = 0; k < a.values.size(); ++k) { std::snprintf (t, sizeof t, "%s[%d,%.6g]", k ? "," : "", a.values[k].first, (double) a.values[k].second); s += t; } s += "]}"; }
    return s + "]}";
}

} // namespace kbb

// Writes the index of the factory sounds, or the sheet and the audit of one batch, as JSON.
// Every figure comes from the sound itself or from a measure of the engine at 190 BPM: nothing is typed by hand.
//   vortex_bank index > docs/bank/index.json        vortex_bank batch 50 5 > docs/bank/lot-01.json
#include "vortex/Create.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
using namespace vortex;

static constexpr double kRate = 48000, kBpm = 190, kSixteenthSeconds = 60 / kBpm / 4;
static std::string num (double v) { char b[40]; std::snprintf (b, sizeof b, "%.6g", std::isfinite (v) ? v : 0.); return b; }
static std::string str (const std::string& s) { std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o + "\""; }
static std::string idOf (int i) { char b[24]; std::snprintf (b, sizeof b, "VX-%04d", i + 1); return b; }
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-9)); }

/** Names and values, in order. */
struct Object {
    std::string s; Object& raw (const char* key, const std::string& value) { s += (s.empty() ? "" : ", ") + str (key) + ": " + value; return *this; }
    Object& put (const char* key, double v) { return raw (key, num (v)); } Object& put (const char* key, const std::string& v) { return raw (key, str (v)); }
    std::string done() const { return "{ " + s + " }"; }
};
static std::string list (const std::vector<std::string>& v, const char* gap = "\n        ") { std::string s = "["; for (size_t i = 0; i < v.size(); ++i) s += (i ? "," : "") + std::string (gap) + v[i]; return s + "]"; }

// ---- measures
struct Take { std::vector<float> l, r; };
struct Play { int note; double gate, every, seconds; };           // gate and every in sixteenths
static Take play (const Patch& p, const Play& how, float velocity = 1) {
    Engine e; e.loadState (p.values.data()); e.prepare (kRate); for (int k = 0; k < kSteps; ++k) e.setStep (k, p.steps[(size_t) k]); for (int k = 0; k < kLinks; ++k) e.setLink (k, p.links[(size_t) k]);
    const int late = e.latencySamples(), size = (int) (how.seconds * kRate) + late; Take t; t.l.resize ((size_t) size); t.r.resize ((size_t) size); bool down = false; int hits = 0;
    for (int i = 0; i < size; i += 16) {
        const double step = i / kRate / kSixteenthSeconds; if (down && step >= (hits - 1) * how.every + how.gate) { e.noteOff (how.note); down = false; } if (step >= hits * how.every) { e.noteOn (how.note, velocity); ++hits; down = true; }
        e.transport (kBpm, step / 4, true); e.render (t.l.data() + i, t.r.data() + i, std::min (16, size - i));
    }
    t.l.erase (t.l.begin(), t.l.begin() + late); t.r.erase (t.r.begin(), t.r.begin() + late); return t;
}
static double peak (const Take& t) { double x = 0; for (size_t i = 0; i < t.l.size(); ++i) x = std::max ({ x, std::abs ((double) t.l[i]), std::abs ((double) t.r[i]) }); return x; }
/** Energy of the mono sum between two frequencies, over a part of the take, by Fourier transform. */
static double band (const Take& t, double lo, double hi, double from = 0, double to = 1e9) {
    const auto a = (size_t) (from * kRate), b = std::min ((size_t) std::min (to * kRate, 1e9), t.l.size()); size_t n = 1; while (n < b - a) n *= 2; std::vector<std::complex<double>> x (n); for (size_t i = a; i < b; ++i) x[i - a] = .5 * (t.l[i] + t.r[i]);
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (x[i], x[j]); }
    for (size_t len = 2; len <= n; len *= 2) { const auto turn = std::polar (1., -2 * 3.14159265358979 / (double) len); for (size_t i = 0; i < n; i += len) { std::complex<double> w = 1; for (size_t k = 0; k < len / 2; ++k, w *= turn) { const auto u = x[i + k], v = x[i + k + len / 2] * w; x[i + k] = u + v; x[i + k + len / 2] = u - v; } } }
    double sum = 0; for (size_t k = 0; k <= n / 2; ++k) if (const double hz = (double) k * kRate / (double) n; hz >= lo && hz < hi) sum += std::norm (x[k]); return sum / (double) n;
}

// ---- one sheet
static std::string envelope (float a, float d, float s, float r) { return Object().put ("attack_ms", a * 1000).put ("decay_ms", d * 1000).put ("sustain_pct", s * 100).put ("release_ms", r * 1000).put ("curve", "exp").done(); }
static const char* const waves[] { "sine", "triangle", "saw (band-limited)", "square (band-limited)" }, * const modes[] { "PM", "FM", "AM", "ring" };

static std::string sheet (int index) {
    const auto& d = demoPresets()[(size_t) index]; const Patch p = Patch::preset (index); const auto v = [&] (int i) { return (double) p.values[(size_t) i]; }; const auto name = [&] (int i) { return formatValue (i, p.values[(size_t) i]); };
    const std::string family = d.category; const bool kick = family == "Hi-Tech Kick", bass = family == "Psy Bass", slow = family == "Texture" || family == "Experimental FX", hit = family == "Digital Percussion", held = slow || v (P_MRETRIG) > 0;      // held: one long note, cut by the pattern
    const Play how { kick || bass ? 29 : slow ? 41 : 53, held ? 15. : kick ? .9 : bass ? .7 : .6, held ? 16. : kick ? 4. : hit ? 2. : 1., 4 * 4 * kSixteenthSeconds * 2 };
    const auto& route = algorithm ((int) v (P_ALGO)); std::vector<std::string> ops, moves;
    for (int o = 0; o < kOps; ++o) { const auto q = [&] (int f) { return v (opParam (o, f)); }; if (q (op::On) < .5) continue;
        std::vector<std::string> to; for (int k = 0; k < kOps; ++k) if ((route.mod[k] >> o & 1) && v (opParam (k, op::On)) > .5) to.push_back ("\"op" + std::to_string (k + 1) + "\""); if (o == 0 && q (op::Mod) > 0 && v (opParam (1, op::On)) > .5) to.push_back ("\"op2 (cross modulation)\"");
        Object x; x.put ("operator", o + 1).put ("role", (route.carriers >> o & 1) ? "carrier" : "modulator").put ("wave", waves[(int) q (op::Wave)]).put ("ratio", q (op::Ratio)).put ("fine_ct", q (op::Fine)).put ("phase", "reset").put ("start_phase_deg", q (op::Phase)).put ("level_gain", q (op::Level) * q (op::Level)).put ("pan", q (op::Pan));
        x.raw ("modulates", list (to, " ")); if (! to.empty()) x.put ("modulation_type", modes[(int) q (op::Mode)]).put ("modulation_index", q (op::Mod) * v (P_FM)); const double fb = q (op::Feedback);
        x.raw ("feedback", Object().put ("knob_pct", fb * 100).put ("max_phase_shift_rad", fb * fb * .35 * 2 * 2 * 3.14159265358979).put ("clamp_pct", 100).done()).raw ("envelope", envelope ((float) q (op::A), (float) q (op::D), (float) q (op::S), (float) q (op::R))); ops.push_back (x.done()); }
    for (int k = 0; k < kLinks; ++k) { const auto& l = p.links[(size_t) k]; const double depth = v (P_DEPTH + k); if (! l.on() || depth == 0) continue; const float at = toNorm (l.param, p.values[(size_t) l.param]); const bool lfo = l.source >= Lfo1 && l.source <= Lfo4; const int n = l.source - Lfo1;
        Object x; x.put ("source", lfo ? "LFO " + std::to_string (n + 1) + " " + name (lfoParam (n, lfo::Shape)) : std::string (sourceInfo (l.source).name)).put ("target", paramTable()[(size_t) l.param].id).put ("depth_pct_of_knob_travel", depth * 100);
        x.put ("range_low", formatValue (l.param, toReal (l.param, at - (lfo ? (float) std::abs (depth) : 0.f)))).put ("range_high", formatValue (l.param, toReal (l.param, at + (float) std::abs (depth)))).put ("rate", lfo ? name (lfoParam (n, lfo::Speed)) + " (tempo sync)" : std::string ("envelope")).put ("polarity", std::string (lfo ? "bipolar" : "unipolar") + (depth < 0 ? ", inverted" : "")); moves.push_back (x.done()); }
    if (v (P_PENV) != 0) moves.push_back (Object().put ("source", "pitch envelope").put ("target", "pitch, all operators").put ("depth_st", v (P_PENV)).put ("time_ms", v (P_PDEC) * 1000).put ("curve", "exp").put ("polarity", "unipolar").done());
    static const char* const slopes[] { "", "12 dB/oct", "24 dB/oct", "6 dB/oct on each side", "12 dB/oct", "notch" }; const int type = (int) v (P_FTYPE);
    Object filter; filter.put ("type", name (P_FTYPE)); if (type) filter.put ("topology", "SVF, zero-delay (trapezoidal)").put ("slope", slopes[type]).put ("cutoff_hz", v (P_CUT)).put ("resonance_pct", v (P_RES) * 100).put ("q", 1 / (2 - 1.9 * v (P_RES))).put ("q_ceiling", 10).put ("envelope_st", v (P_FENV)).raw ("envelope", envelope ((float) v (P_FA), (float) v (P_FD), (float) v (P_FS), (float) v (P_FR)));
    std::vector<std::string> dirt; const std::string over = name (P_QUALITY);
    if (const double f = v (P_FOLD); f > 0) dirt.push_back (Object().put ("algorithm", "sine foldback").put ("drive_pct", f * 100).put ("input_gain", 1 + 9 * f * f).put ("mix_pct", std::min (f * 8, 1.) * 100).put ("oversampling", over).done());
    if (const double x = v (P_DRIVE); x > 0) dirt.push_back (Object().put ("algorithm", "tanh").put ("drive_pct", x * 100).put ("input_gain_db", db (1 + 30 * x * x * x)).put ("mix_pct", std::min (x * 8, 1.) * 100).put ("oversampling", over).done());
    if (v (P_CRUSHMIX) > 0) dirt.push_back (Object().put ("algorithm", "bit and sample-rate crush").put ("bits", v (P_CRUSHBITS)).put ("rate_hz", v (P_CRUSHRATE)).put ("mix_pct", v (P_CRUSHMIX) * 100).put ("oversampling", "none").done());
    if (v (P_COMBMIX) > 0) dirt.push_back (Object().put ("algorithm", "tuned comb resonator").put ("tune_st", v (P_COMBTUNE)).put ("ring_pct", v (P_COMBRING) * 100).put ("mix_pct", v (P_COMBMIX) * 100).put ("oversampling", "none").done());

    // measures, at full velocity
    const Take t = play (p, how), one = play (p, { how.note, how.gate, 1000, 1 }); Patch dry = p; for (int i : { P_CRUSHMIX, P_COMBMIX, P_PHASMIX, P_PUNCHAMT, P_EQLOW, P_EQMID, P_EQHIGH, P_DLYMIX, P_REVMIX }) dry.values[(size_t) i] = 0; dry.values[P_VOLUME] = -24; dry.values[P_WIDTH] = 1;
    const double top = db (peak (t)), pre = db (peak (play (dry, how))) + 24; double worst = top; for (int n : { how.note - 5, how.note, how.note + 7, how.note + 12 }) worst = std::max (worst, db (peak (play (p, { n, how.gate, how.every, 1 }))));
    double dc = 0, mono = 0, side = 0, sum = 0; for (size_t i = 0; i < t.l.size(); ++i) { const double m = .5 * (t.l[i] + t.r[i]), s = .5 * (t.l[i] - t.r[i]); dc += m; mono += m * m; side += s * s; sum += t.l[i] * t.l[i] + t.r[i] * t.r[i]; }
    const double all = band (t, 0, 24000); Object bands; const double edges[] { 0, 120, 500, 2000, 6000, 24000 }; const char* const names[] { "below_120", "120_500", "500_2000", "2000_6000", "above_6000" }; for (int k = 0; k < 5; ++k) bands.put (names[k], std::round (10 * 10 * std::log10 (std::max (band (t, edges[k], edges[k + 1]) / all, 1e-9))) / 10);
    size_t last = 0; const double floor = peak (one) * .01; for (size_t i = 0; i < one.l.size(); ++i) if (std::max (std::abs (one.l[i]), std::abs (one.r[i])) > floor) last = i;
    const double first = band (one, 0, 120, 0, .03), next = band (one, 0, 120, kSixteenthSeconds, kSixteenthSeconds + .03);
    Object audit; audit.put ("bpm", kBpm).put ("note", how.note).put ("velocity", 1).put ("peak_dbfs", top).put ("worst_peak_4_notes_dbfs", worst).put ("headroom_db", -worst).put ("limiter_threshold_dbfs", db (.8)).put ("limiter_reached", worst > db (.8) ? "yes" : "no").put ("rms_dbfs", 10 * std::log10 (sum / 2 / (double) t.l.size() + 1e-12)).put ("dc_offset", dc / (double) t.l.size()).put ("side_energy_pct", 100 * side / (side + mono)).raw ("bands_db_of_total", bands.done()).put ("length_to_minus_40_db_ms", (double) last / kRate * 1000).put ("sixteenth_ms", kSixteenthSeconds * 1000).put ("low_band_one_sixteenth_later_db", 10 * std::log10 (std::max (next, 1e-12) / std::max (first, 1e-12)));

    Object out; out.put ("id", idOf (index)).put ("name", d.name).put ("version", "v1").put ("category", family).put ("status", "ACTIVE").raw ("bpm", "{ \"designed\": 190, \"range\": [175, 230] }").raw ("note", Object().put ("spacing", held ? "1/1, held" : kick ? "1/4" : hit ? "1/8" : "1/16").put ("gate_ms_at_190", how.gate * kSixteenthSeconds * 1000).put ("root_midi", how.note).done()).put ("voice_mode", name (P_PLAY)).put ("glide_ms", v (P_GLIDE) * 1000).put ("algorithm", route.name);
    out.raw ("oscillators", list (ops)).raw ("extra_sources", Object().put ("sub_gain", v (P_SUB) * v (P_SUB)).put ("noise_gain", v (P_NOISE) * v (P_NOISE)).put ("noise_colour_pct", v (P_NOISECOL) * 100).done()).raw ("filter", filter.done()).raw ("modulations", list (moves)).raw ("saturation", list (dirt)).put ("glitch_pattern", patterns()[(size_t) d.pattern].name);
    out.raw ("gain", Object().put ("pre_fx_peak_dbfs", pre).put ("volume_db", v (P_VOLUME)).put ("dc_blocker", "6 Hz after the voices, 0.6 Hz at the output, emptied in a silence").put ("limiter", "soft, above -1.9 dBFS").done()).raw ("audit", audit.done()); std::string s = out.s;
    for (const char* key : { "\"oscillators\"", "\"extra_sources\"", "\"filter\"", "\"modulations\"", "\"saturation\"", "\"gain\"", "\"audit\"", "\"voice_mode\"" }) if (const auto at = s.find (std::string (", ") + key); at != std::string::npos) s.replace (at, 2, ",\n      ");
    return "{ " + s + " }";
}

int main (int argc, char** argv) {
    const auto& all = demoPresets(); const std::string what = argc > 1 ? argv[1] : "index"; std::vector<std::string> rows;
    if (what == "batch") {
        const int from = argc > 2 ? std::atoi (argv[2]) : 0, count = argc > 3 ? std::atoi (argv[3]) : 1; for (int i = from; i < from + count && i < (int) all.size(); ++i) rows.push_back (sheet (i));
        const std::vector<std::string> common { str ("Envelopes: every stage is exponential in these sounds. Decay reaches -43 dB at its written time, release -52 dB."), str ("Retrigger: every note restarts the envelopes from their current level. Phases restart with a new voice; in Mono, a voice that still sounds keeps its phase."), str ("Oversampling covers operators, fold, tanh and filter. Crusher and comb run at the host rate; their Clean mode (0.10) is off here."), str ("Formants come from FM carriers at whole ratios, or from the spectral shift. The vowel filter (0.10) is off here."), str ("Sounds made for one long note are measured with a held note, the others with separate notes.") };
        std::printf ("{\n  \"schema\": \"vortex-batch-1\",\n  \"engine_limits\": %s,\n  \"presets\": %s\n}\n", list (common, "\n    ").c_str(), list (rows, "\n    ").c_str()); return 0;
    }
    for (int i = 0; i < (int) all.size(); ++i) { const auto& p = all[(size_t) i]; rows.push_back (Object().put ("id", idOf (i)).put ("name", p.name).put ("category", p.category).put ("status", "ACTIVE").done()); }
    std::printf ("{\n  \"schema\": \"vortex-index-1\",\n  \"rule\": \"New sounds go at the end. A sound is never renamed, reordered or changed; a correction is a separate sound.\",\n  \"count\": %d,\n  \"presets\": %s\n}\n", (int) all.size(), list (rows, "\n    ").c_str());
}

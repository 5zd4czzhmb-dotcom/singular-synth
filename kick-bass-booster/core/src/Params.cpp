#include "kbb/Params.h"
#include "kbb/Scene.h"
#include "kbb/Style.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace kbb {

const std::vector<ParamInfo>& paramTable() {
    using enum Curve;
    static const std::vector<ParamInfo> table {
        { "k_start",   "KICK", "Start Pitch", "Hz", 100, 12000, 2200, exponential },
        { "k_end",     "KICK", "End Pitch",   "Hz", 25, 120, 49, exponential },
        { "k_sweep",   "KICK", "Sweep Time",  "ms", 5, 400, 70, exponential },
        { "k_curve",   "KICK", "Pitch Curve", "%", 0, 1, .5f },
        { "k_round",   "KICK", "Roundness",   "%", 0, 1, 0 },
        { "k_attack",  "KICK", "Attack",      "ms", .1f, 20, .3f, exponential },
        { "k_decay",   "KICK", "Decay",       "ms", 5, 800, 180, exponential },
        { "k_sustain", "KICK", "Sustain",     "%", 0, 1, .35f },
        { "k_tail",    "KICK", "Tail Length", "ms", 30, 1000, 190, exponential },
        { "k_release", "KICK", "Release",     "ms", 2, 400, 35, exponential },
        { "ks_synth",  "KICK", "Synth Level", "%", 0, 1, 1 },
        { "ks_level",  "KICK", "Sample Level", "%", 0, 1, .8f },
        { "ks_tune",   "KICK", "Sample Pitch", "st", -24, 24, 0 },
        { "ks_start",  "KICK", "Sample Start", "%", 0, 1, 0 },
        { "ks_end",    "KICK", "Sample End",  "%", 0, 1, 1 },
        { "ks_reverse", "KICK", "Sample Reverse", "", 0, 1, 0, choice, { "Forward", "Reverse" } },
        { "ks_stretch", "KICK", "Sample Stretch", "x", .5f, 2, 1, exponential },
        { "ks_lowcut", "KICK", "Sample Low Cut", "Hz", 20, 2000, 20, exponential },
        { "k_punch",   "KICK", "Punch",       "%", 0, 1, .4f },
        { "k_click",   "KICK", "Click",       "%", 0, 1, .2f },
        { "k_sub",     "KICK", "Sub",         "%", 0, 1, .2f },
        { "k_body",    "KICK", "Body",        "%", 0, 1, 0 },
        { "k_harm",    "KICK", "Harmonics",   "%", 0, 1, 0 },
        { "k_bright",  "KICK", "Brightness",  "dB", -12, 12, 0 },
        { "k_drive",   "KICK", "Drive",       "%", 0, 1, .15f },
        { "k_sat",     "KICK", "Saturation",  "%", 0, 1, 0 },
        { "k_clip",    "KICK", "Clipping",    "%", 0, 1, 0 },
        { "k_hard",    "KICK", "Clip Hardness", "%", 0, 1, .3f },
        { "k_fold",    "KICK", "Wavefolding", "%", 0, 1, 0 },
        { "k_lowpass", "KICK", "Low Pass",    "Hz", 200, 20000, 20000, exponential },
        { "k_highpass", "KICK", "High Pass",  "Hz", 20, 500, 20, exponential },
        { "k_res",     "KICK", "Resonance",   "%", 0, 1, 0 },
        { "k_fenv",    "KICK", "Filter Envelope", "oct", 0, 6, 0 },
        { "k_ftime",   "KICK", "Filter Time", "ms", 5, 500, 60, exponential },
        { "k_warm",    "KICK", "Warmth",      "%", 0, 1, 0 },
        { "k_aggr",    "KICK", "Aggression",  "%", 0, 1, 0 },
        { "k_weight",  "KICK", "Weight",      "%", 0, 1, 0 },
        { "k_trans",   "KICK", "Transient",   "%", -1, 1, 0 },
        { "k_texture", "KICK", "Texture",     "%", 0, 1, 0 },
        { "kl_sub",    "KICK", "Sub Layer",   "", 0, 1, 0, choice, { "On", "Off" } },
        { "kl_body",   "KICK", "Body Layer",  "", 0, 1, 0, choice, { "On", "Off" } },
        { "kl_click",  "KICK", "Transient Layer", "", 0, 1, 0, choice, { "On", "Off" } },
        { "kl_noise",  "KICK", "Noise Layer", "", 0, 1, 0, choice, { "On", "Off" } },
        { "k_sublen",  "KICK", "Sub Length",  "%", .1f, 1, 1 },
        { "k_subphase", "KICK", "Sub Phase",  "deg", 0, 360, 0 },
        { "k_ctype",   "KICK", "Click Type",  "", 0, 3, 0, choice, { "Noise", "Tick", "Wood", "Metal" } },
        { "k_ctime",   "KICK", "Click Length", "ms", .5f, 40, 1.6f, exponential },
        { "k_ctone",   "KICK", "Click Tone",  "Hz", 200, 12000, 1800, exponential },
        { "k_cdrive",  "KICK", "Click Drive", "%", 0, 1, 0 },
        { "k_ntime",   "KICK", "Noise Length", "ms", 5, 2000, 2000, exponential },
        { "k_metal",   "KICK", "Metal",       "%", 0, 1, 0 },
        { "k_reverse", "KICK", "Reverse",     "", 0, 1, 0, choice, { "Forward", "Reverse" } },
        { "k_phase",   "KICK", "Phase",       "deg", 0, 360, 0 },
        { "k_polarity", "KICK", "Polarity",   "", 0, 1, 0, choice, { "Normal", "Inverted" } },
        { "k_width",   "KICK", "Stereo Width", "%", 0, 1, 0 },
        { "k_level",   "KICK", "Volume",      "dB", -60, 6, -4 },

        { "b_type",    "BASS", "Type",        "", 0, 7, 0, choice, { "Psy", "Analog", "FM", "Wavetable", "Distorted", "Organic", "Sub", "Sample" } },
        { "b_wave",    "BASS", "Waveform",    "", 0, 3, 2, choice, { "Sine", "Triangle", "Saw", "Square" } },
        { "b_osc",     "BASS", "Oscillator Level", "%", 0, 1, 1 },
        { "b_sub",     "BASS", "Sub",         "%", 0, 1, .3f },
        { "b_detune",  "BASS", "Detune",      "ct", 0, 50, 0 },
        { "b_fm",      "BASS", "FM Amount",   "%", 0, 1, 0 },
        { "b_ratio",   "BASS", "FM Ratio",    "x", .5f, 8, 2, exponential },
        { "b_table",   "BASS", "Wavetable Position", "%", 0, 1, .55f },
        { "b_phase",   "BASS", "Phase",       "deg", 0, 360, 0 },
        { "bs_key",    "BASS", "Sample Key",  "note", 12, 83, 36, choice },
        { "bs_start",  "BASS", "Sample Start", "%", 0, 1, 0 },
        { "bs_end",    "BASS", "Sample End",  "%", 0, 1, 1 },
        { "bs_reverse", "BASS", "Sample Reverse", "", 0, 1, 0, choice, { "Forward", "Reverse" } },
        { "bs_loop",   "BASS", "Sample Loop", "", 0, 1, 0, choice, { "Once", "Loop" } },
        { "b_root",    "BASS", "Groove Note", "note", 24, 47, 29, choice },
        { "b_pitch",   "BASS", "Pitch",       "st", -24, 24, 0 },
        { "b_fine",    "BASS", "Fine Tune",   "ct", -100, 100, 0 },
        { "b_penv",    "BASS", "Pitch Envelope", "st", 0, 48, 0 },
        { "b_ptime",   "BASS", "Pitch Time",  "ms", 2, 300, 15, exponential },
        { "b_glide",   "BASS", "Glide",       "ms", 0, 300, 0 },
        { "b_fmode",   "BASS", "Filter Mode", "", 0, 2, 0, choice, { "Low Pass", "Band Pass", "High Pass" } },
        { "b_cutoff",  "BASS", "Cutoff",      "Hz", 30, 18000, 320, exponential },
        { "b_res",     "BASS", "Resonance",   "%", 0, 1, .25f },
        { "b_fdrive",  "BASS", "Filter Drive", "%", 0, 1, 0 },
        { "b_fenv",    "BASS", "Filter Envelope", "oct", 0, 8, 3 },
        { "b_ftime",   "BASS", "Filter Time", "ms", 5, 1000, 70, exponential },
        { "b_slope",   "BASS", "Filter Slope", "", 0, 1, 0, choice, { "24 dB", "12 dB" } },
        { "b_flfo",    "BASS", "Filter LFO",  "oct", 0, 4, 0 },
        { "b_fsync",   "BASS", "Filter LFO Rate", "", 0, 9, 4, choice, { "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" } },
        { "b_fshape",  "BASS", "Filter LFO Shape", "", 0, 3, 0, choice, { "Sine", "Triangle", "Saw", "Square" } },
        { "b_notch",   "BASS", "Notch",       "%", 0, 1, 0 },
        { "b_nfreq",   "BASS", "Notch Frequency", "Hz", 80, 8000, 700, exponential },
        { "b_circuit", "BASS", "Filter Circuit", "", 0, 1, 0, choice, { "Ladder", "Diode" } },
        { "b_comb",    "BASS", "Comb",        "%", 0, 1, 0 },
        { "b_ctune",   "BASS", "Comb Pitch",  "x", .5f, 16, 3, exponential },
        { "b_vowel",   "BASS", "Vowel",       "%", 0, 1, 0 },
        { "b_vpos",    "BASS", "Vowel Position", "%", 0, 1, 0 },
        { "b_grain",   "BASS", "Grains",      "%", 0, 1, 0 },
        { "b_gsize",   "BASS", "Grain Size",  "ms", 4, 120, 30, exponential },
        { "b_gpitch",  "BASS", "Grain Pitch", "st", -12, 12, 0 },
        { "b_attack",  "BASS", "Attack",      "ms", .3f, 50, 1, exponential },
        { "b_decay",   "BASS", "Decay",       "ms", 5, 1500, 150, exponential },
        { "b_sustain", "BASS", "Sustain",     "%", 0, 1, .7f },
        { "b_release", "BASS", "Release",     "ms", 2, 400, 8, exponential },
        { "b_reverse", "BASS", "Reverse",     "", 0, 1, 0, choice, { "Forward", "Reverse" } },
        { "b_body",    "BASS", "Body",        "%", 0, 1, 0 },
        { "b_punch",   "BASS", "Punch",       "%", 0, 1, 0 },
        { "b_bright",  "BASS", "Brightness",  "dB", -12, 12, 0 },
        { "b_warm",    "BASS", "Warmth",      "%", 0, 1, 0 },
        { "b_aggr",    "BASS", "Aggression",  "%", 0, 1, 0 },
        { "b_organic", "BASS", "Organic",     "%", 0, 1, 0 },
        { "b_move",    "BASS", "Movement",    "%", 0, 1, 0 },
        { "b_mrate",   "BASS", "Movement Rate", "Hz", .05f, 16, .5f, exponential },
        { "b_drive",   "BASS", "Distortion",  "%", 0, 1, .15f },
        { "b_sat",     "BASS", "Saturation",  "%", 0, 1, 0 },
        { "b_clip",    "BASS", "Clipping",    "%", 0, 1, 0 },
        { "b_hard",    "BASS", "Clip Hardness", "%", 0, 1, .3f },
        { "b_fold",    "BASS", "Wavefolding", "%", 0, 1, 0 },
        { "b_crush",   "BASS", "Bitcrush",    "%", 0, 1, 0 },
        { "b_multi",   "BASS", "Multiband Distortion", "%", 0, 1, 0 },
        { "b_width",   "BASS", "Stereo Width", "%", 0, 1, 0 },
        { "b_pan",     "BASS", "Pan",         "%", -1, 1, 0 },
        { "b_mono",    "BASS", "Mono Below",  "Hz", 60, 500, 150, exponential },
        { "b_dc",      "BASS", "DC Blocker",  "", 0, 1, 0, choice, { "Off", "On" } },
        { "b_polarity", "BASS", "Polarity",   "", 0, 1, 0, choice, { "Normal", "Inverted" } },
        { "b_level",   "BASS", "Volume",      "dB", -60, 6, -7 },

        { "g_groove",  "GROOVE", "Groove",    "", 0, 4, 2, choice, { "Off", "Offbeat", "Rolling", "Double", "Triplet" } },
        { "g_slot",    "GROOVE", "Loop",      "", 0, 3, 0, choice, { "A", "B", "C", "D" } },
        { "g_gate",    "GROOVE", "Gate",      "%", .1f, 1, .75f },
        { "g_swing",   "GROOVE", "Swing",     "%", 0, 1, 0 },
        { "g_human",   "GROOVE", "Humanize",  "%", 0, 1, 0 },

        { "g_fill",    "FILLS", "Fill Amount", "%", 0, 1, 1 },
        { "d_level",   "DRUMS", "Drum Volume", "dB", -60, 6, -6 },
        { "d_tune",    "DRUMS", "Drum Pitch", "st", -12, 12, 0 },
        { "d_decay",   "DRUMS", "Drum Length", "x", .3f, 3, 1, exponential },
        { "d_drive",   "DRUMS", "Drum Drive", "%", 0, 1, .15f },

        { "x_freq",    "BLEND", "Crossover Frequency", "Hz", 40, 400, 110, exponential },
        { "x_boost",   "BLEND", "Booster",    "%", 0, 1, 0 },
        { "x_phase",   "BLEND", "Bass Phase", "deg", 0, 180, 0 },

        { "m_klow",    "MIX", "Kick EQ Low",  "dB", -12, 12, 0 },
        { "m_kmid",    "MIX", "Kick EQ Mid",  "dB", -12, 12, 0 },
        { "m_kfreq",   "MIX", "Kick EQ Mid Frequency", "Hz", 100, 8000, 400, exponential },
        { "m_khigh",   "MIX", "Kick EQ High", "dB", -12, 12, 0 },
        { "m_kmute",   "MIX", "Kick Mute",    "", 0, 1, 0, choice, { "On", "Mute" } },
        { "m_blow",    "MIX", "Bass EQ Low",  "dB", -12, 12, 0 },
        { "m_bmid",    "MIX", "Bass EQ Mid",  "dB", -12, 12, 0 },
        { "m_bfreq",   "MIX", "Bass EQ Mid Frequency", "Hz", 100, 8000, 600, exponential },
        { "m_bhigh",   "MIX", "Bass EQ High", "dB", -12, 12, 0 },
        { "m_bmute",   "MIX", "Bass Mute",    "", 0, 1, 0, choice, { "On", "Mute" } },
        { "m_dmute",   "MIX", "Drums Mute",   "", 0, 1, 0, choice, { "On", "Mute" } },
        { "m_low",     "MASTER", "Master EQ Low", "dB", -12, 12, 0 },
        { "m_mid",     "MASTER", "Master EQ Mid", "dB", -12, 12, 0 },
        { "m_freq",    "MASTER", "Master EQ Mid Frequency", "Hz", 100, 8000, 1000, exponential },
        { "m_high",    "MASTER", "Master EQ High", "dB", -12, 12, 0 },
        { "m_trans",   "MASTER", "Master Transient", "%", -1, 1, 0 },
        { "m_sat",     "MASTER", "Master Saturation", "%", 0, 1, 0 },
        { "m_clip",    "MASTER", "Soft Clip", "%", 0, 1, 0 },
        { "m_level",   "MASTER", "Master",    "dB", -60, 6, 0 },
        { "m_limit",   "MASTER", "Limiter",   "%", 0, 1, 0 },

        { "w_kick",    "MACROS", "Kick Character", "%", -1, 1, 0 },
        { "w_bass",    "MACROS", "Bass Character", "%", -1, 1, 0 },
        { "w_groove",  "MACROS", "Groove Macro", "%", -1, 1, 0 },
        { "w_energy",  "MACROS", "Energy",    "%", -1, 1, 0 },
        { "w_kmorph",  "MACROS", "Kick Morph", "%", 0, 1, 0 },
        { "w_bmorph",  "MACROS", "Bass Morph", "%", 0, 1, 0 },
    };
    return table;
}

static const ParamInfo& info (int i) { return paramTable()[(size_t) i]; }

float sanitise (int i, float v) {
    const auto& p = info (i);
    if (! std::isfinite (v)) return p.def;
    v = std::clamp (v, p.min, p.max);
    return p.curve == Curve::choice ? std::round (v) : v;
}
float toReal (int i, float n) {
    const auto& p = info (i);
    if (! std::isfinite (n)) return p.def;
    n = std::clamp (n, 0.f, 1.f);
    return sanitise (i, p.curve == Curve::exponential ? p.min * std::pow (p.max / p.min, n) : p.min + n * (p.max - p.min));
}
float toNormalised (int i, float v) {
    const auto& p = info (i); v = sanitise (i, v);
    return p.curve == Curve::exponential ? std::log (v / p.min) / std::log (p.max / p.min) : (v - p.min) / (p.max - p.min);
}
int findParam (std::string_view id) {
    const auto& t = paramTable();
    const auto at = std::find_if (t.begin(), t.end(), [&] (const ParamInfo& p) { return p.id == id; });
    return at == t.end() ? -1 : (int) (at - t.begin());
}

std::string formatValue (int i, float v) {
    const auto& p = info (i); v = sanitise (i, v); char s[40];
    if (! p.choices.empty()) return std::string (p.choices[(size_t) v]);
    if (p.unit == "note") {
        static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        std::snprintf (s, sizeof s, "%s%d", names[(int) v % 12], (int) v / 12 - 1);
    }
    else if (p.unit == "%")  std::snprintf (s, sizeof s, "%.0f %%", (double) v * 100);
    else if (p.unit == "Hz") { if (v >= 1000) std::snprintf (s, sizeof s, "%.2f kHz", (double) v / 1000); else std::snprintf (s, sizeof s, v < 100 ? "%.1f Hz" : "%.0f Hz", (double) v); }
    else if (p.unit == "ms") std::snprintf (s, sizeof s, v < 10 ? "%.1f ms" : "%.0f ms", (double) v);
    else if (p.unit == "dB") { if (v <= -60) return "Off"; std::snprintf (s, sizeof s, "%.1f dB", (double) v); }
    else if (p.unit == "x")  std::snprintf (s, sizeof s, "%.2f x", (double) v);
    else if (p.unit == "deg") std::snprintf (s, sizeof s, "%.0f deg", (double) v);
    else std::snprintf (s, sizeof s, "%.1f %s", (double) v, std::string (p.unit).c_str());
    return s;
}

const std::vector<Starter>& starters() {
    static const std::vector<Starter> all = [] {
    std::vector<Starter> list {
        // in every pair, the kick ends on the root note of the bass, and the phase makes their low ends add up at the tempo of the pair (see Match)
        // round kick with a long body; saw bass, soft filter, no dirt
        { "Progressive", "Clean Foundation", "Round Runner", 138, {
            { K_START, 1500 }, { K_END, 46.25f }, { K_SWEEP, 95 }, { K_CURVE, .55f }, { K_DECAY, 230 }, { K_SUSTAIN, .5f }, { K_TAIL, 215 }, { K_RELEASE, 45 }, { K_PUNCH, .35f }, { K_CLICK, .12f }, { K_DRIVE, .08f }, { K_LEVEL, -7 }, { X_BOOST, .2f },
            { B_WAVE, 2 }, { B_ROOT, 30 }, { B_SUB, .5f }, { B_CUTOFF, 190 }, { B_RES, .15f }, { B_FENV, 3.2f }, { B_FTIME, 90 }, { B_ATTACK, 1.5f }, { B_DECAY, 200 }, { B_SUSTAIN, .8f }, { B_RELEASE, 12 }, { B_DRIVE, .08f }, { B_LEVEL, -9 }, { X_PHASE, 90 }, { G_GROOVE, 2 }, { G_GATE, .8f } } },
        // darker kick, no click; square bass driven into the filter
        { "Twilight", "Night Shift", "Burning Square", 146, {
            { K_START, 2400 }, { K_END, 49 }, { K_SWEEP, 80 }, { K_CURVE, .65f }, { K_DECAY, 180 }, { K_SUSTAIN, .45f }, { K_TAIL, 180 }, { K_PUNCH, .55f }, { K_CLICK, .1f }, { K_DRIVE, .3f }, { K_LOWPASS, 6500 }, { K_LEVEL, -9 },
            { B_WAVE, 3 }, { B_ROOT, 31 }, { B_SUB, .35f }, { B_CUTOFF, 260 }, { B_RES, .4f }, { B_FENV, 3.6f }, { B_FTIME, 60 }, { B_DECAY, 130 }, { B_SUSTAIN, .65f }, { B_DRIVE, .3f }, { B_FDRIVE, .45f }, { B_LEVEL, -13.5f }, { X_PHASE, 120 }, { G_GROOVE, 2 }, { G_GATE, .75f } } },
        // woody: a sine with a little FM whose filter closes slowly
        { "Forest", "Root Hammer", "Wet Bark", 150, {
            { K_START, 1100 }, { K_END, 46.25f }, { K_SWEEP, 60 }, { K_CURVE, .4f }, { K_DECAY, 150 }, { K_SUSTAIN, .3f }, { K_TAIL, 165 }, { K_RELEASE, 40 }, { K_PUNCH, .5f }, { K_CLICK, .3f }, { K_DRIVE, .2f }, { K_LOWPASS, 4200 }, { K_SUB, .4f }, { K_LEVEL, -8 }, { X_BOOST, .15f },
            { B_WAVE, 1 }, { B_ROOT, 30 }, { B_SUB, .4f }, { B_FM, .38f }, { B_RATIO, 1.5f }, { B_PENV, 5 }, { B_PTIME, 25 }, { B_CUTOFF, 520 }, { B_RES, .45f }, { B_FENV, 2.4f }, { B_FTIME, 110 }, { B_ATTACK, 2 }, { B_DECAY, 170 }, { B_SUSTAIN, .5f }, { B_RELEASE, 14 }, { B_DRIVE, .22f }, { B_LEVEL, -9.5f }, { X_PHASE, 150 }, { G_GROOVE, 2 }, { G_GATE, .7f } } },
        // deep and hollow: low root, resonant filter, FM at the octave
        { "Darkpsy", "Cellar Door", "Black Throat", 158, {
            { K_START, 3800 }, { K_END, 43.65f }, { K_SWEEP, 50 }, { K_CURVE, .75f }, { K_DECAY, 140 }, { K_SUSTAIN, .4f }, { K_TAIL, 150 }, { K_RELEASE, 30 }, { K_PUNCH, .6f }, { K_CLICK, .25f }, { K_DRIVE, .4f }, { K_LOWPASS, 9000 }, { K_LEVEL, -6.5f },
            { B_WAVE, 2 }, { B_ROOT, 29 }, { B_SUB, .25f }, { B_FM, .22f }, { B_RATIO, 2 }, { B_CUTOFF, 210 }, { B_RES, .62f }, { B_FENV, 4.2f }, { B_FTIME, 48 }, { B_DECAY, 120 }, { B_SUSTAIN, .55f }, { B_FDRIVE, .35f }, { B_DRIVE, .4f }, { X_BOOST, .3f }, { B_LEVEL, -11.5f }, { B_POLARITY, 1 }, { X_PHASE, 30 }, { G_GROOVE, 2 }, { G_GATE, .68f } } },
        // short and sharp, everything over before the next step
        { "Hi-Tech", "Laser Tap", "Scalpel", 185, {
            { K_START, 7000 }, { K_END, 55 }, { K_SWEEP, 42 }, { K_CURVE, .8f }, { K_DECAY, 90 }, { K_SUSTAIN, .3f }, { K_TAIL, 95 }, { K_RELEASE, 22 }, { K_PUNCH, .7f }, { K_CLICK, .5f }, { K_DRIVE, .25f }, { K_LEVEL, -4 },
            { B_WAVE, 2 }, { B_ROOT, 33 }, { B_SUB, .2f }, { B_PENV, 12 }, { B_PTIME, 6 }, { B_CUTOFF, 240 }, { B_RES, .3f }, { B_FENV, 5 }, { B_FTIME, 26 }, { B_ATTACK, .5f }, { B_DECAY, 60 }, { B_SUSTAIN, .5f }, { B_RELEASE, 5 }, { B_DRIVE, .25f }, { B_LEVEL, -7 }, { X_PHASE, 150 }, { G_GROOVE, 2 }, { G_GATE, .6f } } },
        // clipped kick and metallic FM on a ternary grid
        { "Psycore", "Bone Breaker", "Rust Engine", 200, {
            { K_START, 5200 }, { K_END, 51.9f }, { K_SWEEP, 65 }, { K_CURVE, .6f }, { K_DECAY, 110 }, { K_SUSTAIN, .6f }, { K_TAIL, 115 }, { K_RELEASE, 20 }, { K_PUNCH, .8f }, { K_CLICK, .35f }, { K_SUB, .5f }, { K_DRIVE, .75f }, { K_LEVEL, -8.5f }, { X_BOOST, .2f },
            { B_WAVE, 0 }, { B_ROOT, 32 }, { B_SUB, .15f }, { B_FM, .7f }, { B_RATIO, 3 }, { B_CUTOFF, 700 }, { B_RES, .35f }, { B_FENV, 3.5f }, { B_FTIME, 35 }, { B_ATTACK, .5f }, { B_DECAY, 80 }, { B_SUSTAIN, .6f }, { B_RELEASE, 6 }, { B_DRIVE, .7f }, { B_LEVEL, -11 }, { X_PHASE, 150 }, { G_GROOVE, 4 }, { G_GATE, .62f } } },

        // ---- a second pair for each style, on the other generators
        // a soft kick with a warm body; two detuned analog saws, wide above 200 Hz
        { "Progressive", "Velvet Floor", "Copper Wheel", 136, {
            { K_START, 900 }, { K_END, 49 }, { K_SWEEP, 110 }, { K_CURVE, .45f }, { K_DECAY, 260 }, { K_SUSTAIN, .45f }, { K_TAIL, 230 }, { K_RELEASE, 50 }, { K_PUNCH, .3f }, { K_CLICK, .08f }, { K_BODY, .35f }, { K_WARM, .4f }, { K_TRANS, .15f }, { K_LEVEL, -10 },
            { B_TYPE, 1 }, { B_WAVE, 2 }, { B_ROOT, 31 }, { B_SUB, .4f }, { B_DETUNE, 6 }, { B_CUTOFF, 230 }, { B_RES, .2f }, { B_FENV, 2.8f }, { B_FTIME, 80 }, { B_DECAY, 180 }, { B_SUSTAIN, .75f }, { B_WARM, .25f }, { B_WIDTH, .35f }, { B_MONO, 200 }, { B_DRIVE, .1f }, { B_LEVEL, -11 }, { X_BOOST, .15f }, { B_POLARITY, 1 }, { X_PHASE, 90 }, { G_GROOVE, 2 }, { G_GATE, .8f } } },
        // a dark kick with folded edges; a dense wavetable that opens at each note
        { "Twilight", "Iron Lung", "Vesper Mill", 148, {
            { K_START, 1900 }, { K_END, 46.25f }, { K_SWEEP, 75 }, { K_CURVE, .7f }, { K_DECAY, 170 }, { K_SUSTAIN, .5f }, { K_TAIL, 175 }, { K_PUNCH, .5f }, { K_CLICK, .15f }, { K_FOLD, .12f }, { K_SAT, .3f }, { K_LOWPASS, 5200 }, { K_WEIGHT, .25f }, { K_LEVEL, -7.5f },
            { B_TYPE, 3 }, { B_TABLE, .52f }, { B_ROOT, 30 }, { B_SUB, .45f }, { B_CUTOFF, 380 }, { B_RES, .3f }, { B_FENV, 3 }, { B_FTIME, 55 }, { B_DECAY, 120 }, { B_SUSTAIN, .6f }, { B_FDRIVE, .3f }, { B_SAT, .35f }, { B_AGGR, .2f }, { B_LEVEL, -12 }, { B_POLARITY, 1 }, { G_GROOVE, 2 }, { G_GATE, .72f } } },
        // a wooden knock; a mouth that opens and closes, never twice the same
        { "Forest", "Hollow Log", "Bog Mouth", 151, {
            { K_START, 700 }, { K_END, 43.65f }, { K_SWEEP, 55 }, { K_CURVE, .35f }, { K_DECAY, 140 }, { K_SUSTAIN, .35f }, { K_TAIL, 160 }, { K_RELEASE, 45 }, { K_PUNCH, .45f }, { K_CLICK, .2f }, { K_HARM, .3f }, { K_BODY, .45f }, { K_TEXTURE, .25f }, { K_LOWPASS, 3800 }, { K_LEVEL, -8.5f },
            { B_TYPE, 5 }, { B_WAVE, 2 }, { B_ROOT, 29 }, { B_SUB, .55f }, { B_CUTOFF, 700 }, { B_RES, .25f }, { B_FENV, 2 }, { B_FTIME, 95 }, { B_ATTACK, 2 }, { B_DECAY, 160 }, { B_SUSTAIN, .55f }, { B_ORGANIC, .45f }, { B_MOVE, .4f }, { B_MRATE, .31f }, { B_LEVEL, -6 }, { G_GROOVE, 3 }, { G_GATE, .8f } } },
        // a kick that lands hard; a folded wave behind a resonant filter that slowly wanders
        { "Darkpsy", "Black Mass", "Nerve Pit", 160, {
            { K_START, 4500 }, { K_END, 41.2f }, { K_SWEEP, 48 }, { K_CURVE, .8f }, { K_DECAY, 130 }, { K_SUSTAIN, .5f }, { K_TAIL, 150 }, { K_RELEASE, 28 }, { K_PUNCH, .65f }, { K_CLICK, .3f }, { K_CLIP, .35f }, { K_HARD, .6f }, { K_WEIGHT, .4f }, { K_AGGR, .2f }, { K_LOWPASS, 8000 }, { K_LEVEL, -9 },
            { B_TYPE, 4 }, { B_WAVE, 2 }, { B_ROOT, 28 }, { B_SUB, .25f }, { B_CUTOFF, 430 }, { B_RES, .55f }, { B_FDRIVE, .35f }, { B_FENV, 3.6f }, { B_FTIME, 60 }, { B_DECAY, 110 }, { B_SUSTAIN, .5f }, { B_MOVE, .35f }, { B_MRATE, .22f }, { B_MULTI, .5f }, { B_DRIVE, .3f }, { B_LEVEL, -11 }, { X_BOOST, .25f }, { B_POLARITY, 1 }, { X_PHASE, 30 }, { G_GROOVE, 2 }, { G_GATE, .66f } } },
        // all attack; FM whose brightness is gone in a few milliseconds
        { "Hi-Tech", "Needle Gun", "Glass Worm", 190, {
            { K_START, 9000 }, { K_END, 51.9f }, { K_SWEEP, 38 }, { K_CURVE, .85f }, { K_DECAY, 80 }, { K_SUSTAIN, .35f }, { K_TAIL, 90 }, { K_RELEASE, 20 }, { K_PUNCH, .75f }, { K_CLICK, .4f }, { K_TRANS, .4f }, { K_BRIGHT, 3 }, { K_HIGHPASS, 28 }, { K_LEVEL, -10.5f },
            { B_TYPE, 2 }, { B_WAVE, 0 }, { B_ROOT, 32 }, { B_SUB, .3f }, { B_FM, .55f }, { B_RATIO, 2 }, { B_CUTOFF, 900 }, { B_RES, .2f }, { B_FENV, 3.5f }, { B_FTIME, 22 }, { B_ATTACK, .4f }, { B_DECAY, 55 }, { B_SUSTAIN, .5f }, { B_RELEASE, 5 }, { B_PUNCH, .4f }, { B_WIDTH, .3f }, { B_MONO, 250 }, { B_LEVEL, -10 }, { G_GROOVE, 2 }, { G_GATE, .5f } } },
        // clipped flat; a crushed square on thirds of a beat
        { "Psycore", "Skull Press", "Acid Saw Mill", 210, {
            { K_START, 6000 }, { K_END, 49 }, { K_SWEEP, 58 }, { K_CURVE, .65f }, { K_DECAY, 100 }, { K_SUSTAIN, .7f }, { K_TAIL, 108 }, { K_RELEASE, 18 }, { K_PUNCH, .8f }, { K_CLICK, .4f }, { K_CLIP, .7f }, { K_HARD, .8f }, { K_FOLD, .1f }, { K_AGGR, .45f }, { K_LEVEL, -7.5f },
            { B_TYPE, 4 }, { B_WAVE, 3 }, { B_ROOT, 31 }, { B_SUB, .35f }, { B_CUTOFF, 520 }, { B_RES, .6f }, { B_FENV, 4 }, { B_FTIME, 30 }, { B_ATTACK, .5f }, { B_DECAY, 70 }, { B_SUSTAIN, .55f }, { B_RELEASE, 5 }, { B_CRUSH, .3f }, { B_CLIP, .4f }, { B_HARD, .7f }, { B_LEVEL, -12 }, { B_POLARITY, 1 }, { X_PHASE, 30 }, { G_GROOVE, 4 }, { G_GATE, .6f } } },
    };
    for (auto& s : pairedStarters (list)) list.push_back (std::move (s));
    return list;
    }();
    return all;
}
std::vector<float> starterValues (int index) {
    std::vector<float> v; for (const auto& p : paramTable()) v.push_back (p.def);
    for (const auto& [i, x] : starters()[(size_t) index].values) v[(size_t) i] = sanitise (i, x);
    return v;
}

std::string describeJson() {
    std::string s = "{\"params\":["; char num[96];
    const auto quoted = [] (std::string_view t) { return "\"" + std::string (t) + "\""; };
    for (int i = 0; i < P_COUNT; ++i) {
        const auto& p = info (i);
        s += (i ? "," : "") + std::string ("{\"id\":") + quoted (p.id) + ",\"group\":" + quoted (p.group) + ",\"name\":" + quoted (p.name) + ",\"unit\":" + quoted (p.unit);
        std::snprintf (num, sizeof num, ",\"min\":%g,\"max\":%g,\"def\":%g,\"curve\":%d", (double) p.min, (double) p.max, (double) p.def, (int) p.curve); s += num;
        if (! p.choices.empty()) { s += ",\"choices\":["; for (size_t k = 0; k < p.choices.size(); ++k) s += (k ? "," : "") + quoted (p.choices[k]); s += "]"; }
        s += "}";
    }
    s += "],\"starters\":[";
    for (size_t k = 0; k < starters().size(); ++k) {
        const auto& t = starters()[k]; std::snprintf (num, sizeof num, ",\"bpm\":%g,\"values\":[", t.bpm);
        s += (k ? "," : "") + std::string ("{\"style\":") + quoted (t.style) + ",\"kick\":" + quoted (t.kick) + ",\"bass\":" + quoted (t.bass) + num;
        const auto v = starterValues ((int) k); for (size_t i = 0; i < v.size(); ++i) { std::snprintf (num, sizeof num, "%s%g", i ? "," : "", (double) v[i]); s += num; }
        s += "]}";
    }
    s += "]";
    for (const bool kick : { true, false }) {                           // short: only what differs from the defaults
        const auto& bank = kick ? kickSounds() : bassSounds(); s += kick ? ",\"kicks\":[" : ",\"basses\":[";
        for (size_t k = 0; k < bank.size(); ++k) {
            const auto v = soundValues (bank[k], kick); s += (k ? "," : "") + std::string ("{\"style\":") + quoted (bank[k].style) + ",\"name\":" + quoted (bank[k].name) + ",\"values\":{"; bool first = true;
            for (size_t i = 0; i < v.size(); ++i) if (v[i] != info ((int) i).def) { std::snprintf (num, sizeof num, ":%g", (double) v[i]); s += (first ? "" : ",") + quoted (info ((int) i).id) + num; first = false; }
            s += "}}";
        }
        s += "]";
    }
    s += ",\"styles\":["; for (size_t k = 0; k < styleTable().size(); ++k) { const auto& t = styleTable()[k]; std::snprintf (num, sizeof num, ",\"slow\":%g,\"fast\":%g}", (double) t.slow, (double) t.fast); s += (k ? ",{\"id\":" : "{\"id\":") + quoted (t.id) + ",\"label\":" + quoted (t.label) + ",\"about\":" + quoted (t.about) + num; }
    s += "],\"scene\":["; { const auto list = Scene::standard().write(); for (size_t k = 0; k < list.size(); ++k) { std::snprintf (num, sizeof num, "%s%g", k ? "," : "", list[k]); s += num; } } s += "]";
    s += ",\"deprecated\":["; for (size_t k = 0; k < keptButReplaced().size(); ++k) s += (k ? "," : "") + quoted (keptButReplaced()[k]);
    // the sounds added by the latest version: the banks only grow at their end, so the place of the first one says it all
    s += "],\"fresh\":["; { constexpr size_t since[] { 261, 291 }; bool first = true; for (const bool kick : { true, false }) { const auto& bank = kick ? kickSounds() : bassSounds(); for (size_t k = since[kick ? 0 : 1]; k < bank.size(); ++k) { s += (first ? "" : ",") + quoted (bank[k].name); first = false; } } }
    return s + "]}";
}

} // namespace kbb

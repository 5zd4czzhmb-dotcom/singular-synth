#include "vortex/Params.h"
#include "vortex/Pattern.h"
#include "vortex/Create.h"
#include "vortex/Phrase.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace vortex {
static std::vector<ParamInfo> build() {
    std::vector<ParamInfo> t ((size_t) P_COUNT);
    const auto set = [&] (int i, std::string id, std::string group, std::string name, float lo, float hi, float def, Curve c, std::string unit = "") { t[(size_t) i] = { std::move (id), std::move (group), std::move (name), lo, hi, def, c, std::move (unit), {} }; };
    const auto list = [&] (int i, std::string id, std::string group, std::string name, std::vector<std::string> choices, int def) { const auto n = (float) choices.size() - 1; t[(size_t) i] = { std::move (id), std::move (group), std::move (name), 0, n, (float) def, Curve::List, "", std::move (choices) }; };
    using enum Curve;
    for (int o = 0; o < kOps; ++o) {
        const auto n = std::to_string (o + 1); const auto id = "op" + n + "_", g = "OP " + n; const auto p = [o] (int f) { return opParam (o, f); };
        list (p (op::On), id + "on", g, "On", { "Off", "On" }, o == 0);
        list (p (op::Wave), id + "wave", g, "Waveform", { "Sine", "Triangle", "Saw", "Square" }, 0);
        set (p (op::Ratio), id + "ratio", g, "Ratio", .25f, 32, 1, Log, "x");
        set (p (op::Fine), id + "fine", g, "Fine", -100, 100, 0, Linear, "ct");
        set (p (op::Phase), id + "phase", g, "Phase", 0, 360, 0, Linear, "deg");
        set (p (op::Level), id + "level", g, "Level", 0, 1, 1, Linear, "%");
        set (p (op::Pan), id + "pan", g, "Pan", -1, 1, 0, Linear, "pan");
        set (p (op::Feedback), id + "fb", g, "Feedback", 0, 1, 0, Linear, "%");
        list (p (op::Mode), id + "mode", g, "Mod Type", { "PM", "FM", "AM", "Ring" }, 0);
        set (p (op::Mod), id + "mod", g, "Mod Amount", 0, 16, o == 0 ? 0.f : 2.f, Square, "");      // operator 1 modulates operator 2, one sample late: cross modulation
        set (p (op::A), id + "a", g, "Attack", .0002f, 8, .001f, Log, "s");
        set (p (op::D), id + "d", g, "Decay", .002f, 12, .4f, Log, "s");
        set (p (op::S), id + "s", g, "Sustain", 0, 1, 1, Linear, "%");
        set (p (op::R), id + "r", g, "Release", .003f, 12, .06f, Log, "s");
    }
    std::vector<std::string> algos; for (int a = 0; a < kAlgorithms; ++a) algos.push_back (algorithm (a).name);
    list (P_ALGO, "algo", "FM", "Algorithm", algos, 2);
    set (P_FM, "fm", "FM", "FM Amount", 0, 2, 1, Linear, "%");
    set (P_SUB, "sub", "SUB & NOISE", "Sub", 0, 1, 0, Linear, "%");
    list (P_SUBWAVE, "sub_wave", "SUB & NOISE", "Sub Wave", { "Sine", "Triangle", "Saw", "Square" }, 0);
    list (P_SUBOCT, "sub_oct", "SUB & NOISE", "Sub Octave", { "-1", "-2" }, 0);
    set (P_NOISE, "noise", "SUB & NOISE", "Noise", 0, 1, 0, Linear, "%");
    set (P_NOISECOL, "noise_col", "SUB & NOISE", "Noise Colour", 0, 1, 1, Linear, "%");
    set (P_FOLD, "fold", "SHAPE", "Fold", 0, 1, 0, Linear, "%");
    set (P_DRIVE, "drive", "SHAPE", "Drive", 0, 1, 0, Linear, "%");
    list (P_FTYPE, "flt_type", "FILTER", "Type", { "Off", "Low 12", "Low 24", "Band", "High", "Notch" }, LP12);
    set (P_CUT, "flt_cut", "FILTER", "Cutoff", 20, 20000, 20000, Log, "Hz");
    set (P_RES, "flt_res", "FILTER", "Resonance", 0, 1, 0, Linear, "%");
    set (P_FENV, "flt_env", "FILTER", "Envelope", -96, 96, 0, Linear, "st");
    set (P_FKEY, "flt_key", "FILTER", "Key Track", 0, 1, 0, Linear, "%");
    set (P_FA, "flt_a", "FILTER", "Attack", .0002f, 8, .001f, Log, "s");
    set (P_FD, "flt_d", "FILTER", "Decay", .002f, 12, .25f, Log, "s");
    set (P_FS, "flt_s", "FILTER", "Sustain", 0, 1, 0, Linear, "%");
    set (P_FR, "flt_r", "FILTER", "Release", .003f, 12, .1f, Log, "s");
    set (P_PENV, "pitch_env", "PITCH", "Sweep", -60, 60, 0, Linear, "st");
    set (P_PDEC, "pitch_dec", "PITCH", "Sweep Time", .003f, 2, .05f, Log, "s");
    list (P_PLAY, "play", "VOICE", "Mode", { "Poly", "Mono", "Legato" }, Poly);
    { std::vector<std::string> n; for (int i = 1; i <= 16; ++i) n.push_back (std::to_string (i)); list (P_VOICES, "voices", "VOICE", "Voices", n, 7); }
    set (P_GLIDE, "glide", "VOICE", "Glide", 0, 1, 0, Square, "s");
    { std::vector<std::string> n; for (int i = 0; i <= 24; ++i) n.push_back (std::to_string (i)); list (P_BEND, "bend", "VOICE", "Bend Range", n, 2); }
    set (P_VELAMP, "vel_amp", "VOICE", "Velocity > Volume", 0, 1, .5f, Linear, "%");
    set (P_VELFM, "vel_fm", "VOICE", "Velocity > FM", 0, 1, 0, Linear, "%");
    set (P_WHEELFM, "wheel_fm", "VOICE", "Wheel > FM", 0, 1, .5f, Linear, "%");
    set (P_TOUCHCUT, "touch_cut", "VOICE", "Aftertouch > Cutoff", -48, 48, 0, Linear, "st");
    list (P_QUALITY, "quality", "MASTER", "Oversampling", { "1x", "2x", "4x", "8x" }, 2);
    set (P_VOLUME, "volume", "MASTER", "Volume", -60, 6, -9, Linear, "dB");
    set (P_FMOUT, "fm_out", "FM", "FM Level", 0, 1, 1, Linear, "%");
    list (P_SON, "smp_on", "SAMPLE", "On", { "Off", "On" }, 0);
    set (P_SLEVEL, "smp_level", "SAMPLE", "Level", 0, 1, .8f, Linear, "%");
    set (P_SPAN, "smp_pan", "SAMPLE", "Pan", -1, 1, 0, Linear, "pan");
    list (P_SMODE, "smp_mode", "SAMPLE", "Mode", { "Keys", "Slices", "One shot" }, Keys);
    { std::vector<std::string> n; const char* const names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; for (int i = 0; i < 128; ++i) n.push_back (names[i % 12] + std::to_string (i / 12)); list (P_SROOT, "smp_root", "SAMPLE", "Root", n, 60); }     // named as in FL Studio: 60 is C5
    set (P_STUNE, "smp_tune", "SAMPLE", "Pitch", -36, 36, 0, Linear, "st");
    set (P_SFINE, "smp_fine", "SAMPLE", "Fine", -100, 100, 0, Linear, "ct");
    list (P_STRACK, "smp_track", "SAMPLE", "Key Track", { "Off", "On" }, 1);
    set (P_SSTART, "smp_start", "SAMPLE", "Start", 0, 1, 0, Linear, "%");
    set (P_SEND, "smp_end", "SAMPLE", "End", 0, 1, 1, Linear, "%");
    list (P_SREV, "smp_rev", "SAMPLE", "Reverse", { "Off", "On" }, 0);
    list (P_SLOOP, "smp_loop", "SAMPLE", "Loop", { "Off", "Forward", "Ping-pong" }, 0);
    set (P_SLSTART, "smp_lstart", "SAMPLE", "Loop Start", 0, 1, 0, Linear, "%");
    set (P_SLEND, "smp_lend", "SAMPLE", "Loop End", 0, 1, 1, Linear, "%");
    set (P_SLFADE, "smp_lfade", "SAMPLE", "Loop Fade", 0, 1, .1f, Linear, "%");
    set (P_SA, "smp_a", "SAMPLE", "Attack", .0002f, 8, .001f, Log, "s");
    set (P_SD, "smp_d", "SAMPLE", "Decay", .002f, 12, .4f, Log, "s");
    set (P_SS, "smp_s", "SAMPLE", "Sustain", 0, 1, 1, Linear, "%");
    set (P_SR, "smp_r", "SAMPLE", "Release", .003f, 12, .03f, Log, "s");
    list (P_SROUTE, "smp_route", "SAMPLE", "Output", { "Shape + filter", "Direct" }, 0);
    list (P_MON, "mut_on", "MUTATION", "On", { "Off", "On" }, 1);                       // with the clean pattern it leaves the sound alone
    set (P_MMIX, "mut_mix", "MUTATION", "Mix", 0, 1, 1, Linear, "%");
    set (P_MAMT, "mut_amount", "MUTATION", "Amount", 0, 2, 1, Linear, "%");
    set (P_MCHANCE, "mut_chance", "MUTATION", "Chance", 0, 1, 1, Linear, "%");
    set (P_MCHAOS, "mut_chaos", "MUTATION", "Chaos", 0, 1, 0, Linear, "%");
    list (P_MLEN, "mut_len", "MUTATION", "Steps", { "16", "32", "64", "128" }, 0);
    list (P_MRATE, "mut_rate", "MUTATION", "Step Size", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 3);
    set (P_MSWING, "mut_swing", "MUTATION", "Swing", 0, 1, 0, Linear, "%");
    set (P_MHUMAN, "mut_human", "MUTATION", "Humanize", 0, 1, 0, Linear, "%");
    set (P_MSMOOTH, "mut_smooth", "MUTATION", "Smooth", .0005f, .03f, .002f, Log, "s");
    set (P_MLOW, "mut_low", "MUTATION", "Keep Bass", 20, 1000, 20, Log, "Hz");          // under this frequency the sound goes round the sequencer; 20 Hz: everything goes through it
    list (P_MSTART, "mut_start", "MUTATION", "Follows", { "Song", "Note" }, WithSong);
    set (P_MDECAY, "mut_decay", "MUTATION", "Repeat Fade", 0, 1, 0, Linear, "%");
    set (P_MRISE, "mut_rise", "MUTATION", "Repeat Pitch", -12, 12, 0, Linear, "st");
    set (P_MWIDTH, "mut_width", "MUTATION", "Width", 0, 1, 0, Linear, "%");
    set (P_MSHIFT, "mut_shift", "MUTATION", "Shift", -1000, 1000, 0, Linear, "Hz");
    { const char* const m[kMacros][2] { { "fm", "FM" }, { "mutation", "Mutation" }, { "glitch", "Glitch" }, { "filter", "Filter" }, { "drive", "Drive" }, { "length", "Length" }, { "chaos", "Chaos" }, { "space", "Space" } };
      for (int k = 0; k < kMacros; ++k) set (P_MACRO + k, std::string ("mac_") + m[k][0], "MACRO", m[k][1], 0, 1, 0, Linear, "%"); }
    list (P_MRETRIG, "mut_retrig", "MUTATION", "Retrigger", { "Off", "On" }, 0);
    list (P_MNOTES, "mut_notes", "MUTATION", "Pitch Moves", { "Sound", "Notes" }, 0);
    set (P_MRES, "mut_res", "MUTATION", "Filter Reso", 0, 1, .4f, Linear, "%");
    set (P_MSWEEP, "mut_sweep", "MUTATION", "Filter Sweep", -1, 1, 0, Linear, "%");
    set (P_BLO, "band_low", "MUTATION", "Low Split", 40, 1000, 180, Log, "Hz");
    set (P_BHI, "band_high", "MUTATION", "High Split", 1000, 12000, 2500, Log, "Hz");
    list (P_SPC, "spc_on", "SPECTRAL", "On", { "Off", "On" }, 0);
    list (P_SPCSIZE, "spc_size", "SPECTRAL", "Window", { "512", "1024", "2048", "4096" }, 1);
    set (P_SPCMIX, "spc_mix", "SPECTRAL", "Mix", 0, 1, 1, Linear, "%");
    list (P_SPCFREEZE, "spc_freeze", "SPECTRAL", "Freeze", { "Off", "On" }, 0);
    set (P_SPCHOLD, "spc_hold", "SPECTRAL", "Frozen", 0, 1, 1, Linear, "%");
    set (P_SPCBLUR, "spc_blur", "SPECTRAL", "Blur", 0, 1, 0, Linear, "%");
    set (P_SPCISO, "spc_isolate", "SPECTRAL", "Noise / Tone", -1, 1, 0, Linear, "%");
    set (P_SPCFORM, "spc_formant", "SPECTRAL", "Formant", -24, 24, 0, Linear, "st");
    set (P_SPCSTRETCH, "spc_stretch", "SPECTRAL", "Stretch", -1, 1, 0, Linear, "%");
    set (P_SPCSCRAM, "spc_scramble", "SPECTRAL", "Scramble", 0, 1, 0, Linear, "%");
    list (P_SPCRATE, "spc_rate", "SPECTRAL", "Speed", { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" }, 4);
    set (P_SPCMOVE, "spc_move", "SPECTRAL", "Movement", 0, 1, 0, Linear, "%");
    set (P_SPCDENS, "spc_density", "SPECTRAL", "Density", 0, 1, .3f, Linear, "%");
    list (P_FXORDER, "fx_order", "FX", "Order", { "Space last", "Space first" }, 0);
    const auto unit = [&] (int i, const char* id, const char* group) { list (i, id, group, "On", { "Off", "On" }, 1); };       // on, with a mix of zero: ready for the first knob
    unit (P_CRUSH, "crush_on", "CRUSHER"); set (P_CRUSHMIX, "crush_mix", "CRUSHER", "Mix", 0, 1, 0, Linear, "%"); set (P_CRUSHBITS, "crush_bits", "CRUSHER", "Bits", 1, 16, 6, Linear, "bit"); set (P_CRUSHRATE, "crush_rate", "CRUSHER", "Rate", 200, 48000, 9000, Log, "Hz");
    unit (P_COMB, "comb_on", "RESONATOR"); set (P_COMBMIX, "comb_mix", "RESONATOR", "Mix", 0, 1, 0, Linear, "%"); set (P_COMBTUNE, "comb_tune", "RESONATOR", "Tune", -36, 36, 0, Linear, "st"); set (P_COMBRING, "comb_ring", "RESONATOR", "Ring", 0, 1, .7f, Linear, "%"); set (P_COMBTONE, "comb_tone", "RESONATOR", "Tone", 500, 18000, 9000, Log, "Hz");
    unit (P_PHAS, "phaser_on", "PHASER"); set (P_PHASMIX, "phaser_mix", "PHASER", "Mix", 0, 1, 0, Linear, "%"); set (P_PHASRATE, "phaser_rate", "PHASER", "Rate", .02f, 12, .4f, Log, "/s"); set (P_PHASDEPTH, "phaser_depth", "PHASER", "Depth", 0, 1, .7f, Linear, "%"); set (P_PHASRES, "phaser_res", "PHASER", "Reso", 0, 1, .5f, Linear, "%");
    unit (P_PUNCH, "punch_on", "PUNCH"); set (P_PUNCHAMT, "punch_amount", "PUNCH", "Amount", 0, 1, 0, Linear, "%"); set (P_PUNCHATT, "punch_attack", "PUNCH", "Attack", .0002f, .1f, .005f, Log, "s"); set (P_PUNCHREL, "punch_release", "PUNCH", "Release", .01f, 1, .08f, Log, "s");
    unit (P_EQ, "eq_on", "TONE"); set (P_EQLOW, "eq_low", "TONE", "Low", -18, 18, 0, Linear, "db"); set (P_EQMID, "eq_mid", "TONE", "Mid", -18, 18, 0, Linear, "db"); set (P_EQFREQ, "eq_freq", "TONE", "Mid Freq", 200, 8000, 900, Log, "Hz"); set (P_EQHIGH, "eq_high", "TONE", "High", -18, 18, 0, Linear, "db");
    unit (P_WIDE, "wide_on", "STEREO"); set (P_WIDTH, "wide_width", "STEREO", "Width", 0, 2, 1, Linear, "%"); set (P_WIDEMONO, "wide_mono", "STEREO", "Mono Below", 20, 500, 20, Log, "Hz");
    unit (P_DLY, "delay_on", "DELAY"); set (P_DLYMIX, "delay_mix", "DELAY", "Mix", 0, 1, 0, Linear, "%"); list (P_DLYTIME, "delay_time", "DELAY", "Time", { "1/2", "1/4", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32.", "1/32", "1/64" }, 5); set (P_DLYFB, "delay_fb", "DELAY", "Repeat", 0, 1, .45f, Linear, "%"); set (P_DLYTONE, "delay_tone", "DELAY", "Tone", -1, 1, 0, Linear, "%"); set (P_DLYSPREAD, "delay_spread", "DELAY", "Ping-pong", 0, 1, 1, Linear, "%"); set (P_DLYDUCK, "delay_duck", "DELAY", "Duck", 0, 1, .3f, Linear, "%");
    unit (P_REV, "reverb_on", "REVERB"); set (P_REVMIX, "reverb_mix", "REVERB", "Mix", 0, 1, 0, Linear, "%"); set (P_REVSIZE, "reverb_size", "REVERB", "Size", 0, 1, .5f, Linear, "%"); set (P_REVDECAY, "reverb_decay", "REVERB", "Decay", .1f, 20, 1.6f, Log, "s"); set (P_REVDAMP, "reverb_damp", "REVERB", "Damp", 500, 18000, 6500, Log, "Hz"); set (P_REVCUT, "reverb_cut", "REVERB", "Low Cut", 20, 2000, 250, Log, "Hz"); set (P_REVPRE, "reverb_pre", "REVERB", "Pre-delay", .0005f, .25f, .01f, Log, "s"); set (P_REVDUCK, "reverb_duck", "REVERB", "Duck", 0, 1, .3f, Linear, "%");
    for (int l = 0; l < kLfos; ++l) {
        const auto n = std::to_string (l + 1); const auto id = "lfo" + n + "_", g = "LFO " + n; const auto p = [l] (int f) { return lfoParam (l, f); };
        list (p (lfo::Shape), id + "shape", g, "Shape", { "Sine", "Triangle", "Ramp up", "Ramp down", "Square", "Steps", "Drift" }, 0);
        list (p (lfo::Speed), id + "speed", g, "Speed", { "Hz", "8/1", "4/1", "2/1", "1/1", "1/2", "1/4.", "1/4", "1/8.", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 7);
        set (p (lfo::Rate), id + "rate", g, "Rate", .02f, 60, 2, Log, "/s");
        list (p (lfo::Start), id + "start", g, "Follows", { "Song", "Note" }, WithSong);
        set (p (lfo::Phase), id + "phase", g, "Phase", 0, 360, 0, Linear, "deg");
        set (p (lfo::Rise), id + "rise", g, "Rise", .001f, 8, .001f, Log, "s");
    }
    set (P_MENVA, "menv_a", "MOD ENV", "Attack", .0002f, 8, .001f, Log, "s"); set (P_MENVD, "menv_d", "MOD ENV", "Decay", .002f, 12, .2f, Log, "s"); set (P_MENVS, "menv_s", "MOD ENV", "Sustain", 0, 1, 0, Linear, "%"); set (P_MENVR, "menv_r", "MOD ENV", "Release", .003f, 12, .1f, Log, "s");
    for (int k = 0; k < kLinks; ++k) set (P_DEPTH + k, "mat" + std::to_string (k + 1) + "_depth", "MATRIX", "Depth " + std::to_string (k + 1), -1, 1, 0, Linear, "%");
    set (P_PITCH, "pitch", "PITCH", "Transpose", -48, 48, 0, Linear, "st");
    set (P_VOWMIX, "vow_mix", "VOWEL", "Mix", 0, 1, 0, Linear, "%"); set (P_VOWEL, "vow_pos", "VOWEL", "Vowel", 0, 1, .5f, Linear, "vowel"); set (P_VOWSIZE, "vow_size", "VOWEL", "Throat", -12, 12, 0, Linear, "st"); set (P_VOWSHARP, "vow_sharp", "VOWEL", "Sharp", 0, 1, .5f, Linear, "%"); set (P_VOWENV, "vow_env", "VOWEL", "Envelope", -1, 1, 0, Linear, "%");
    const std::vector<std::string> bends { "Exp", "Lin", "Log", "S" }; for (int o = 0; o < kOps; ++o) list (P_CURVE + o, "op" + std::to_string (o + 1) + "_curve", t[(size_t) opParam (o, op::A)].group, "Curve", bends, 0);
    list (P_FCURVE, "flt_curve", "FILTER", "Curve", bends, 0); list (P_PCURVE, "pitch_curve", "PITCH", "Sweep Curve", bends, 0); list (P_SCURVE, "smp_curve", "SAMPLE", "Curve", bends, 0); list (P_MCURVE, "menv_curve", "MOD ENV", "Curve", bends, 0);
    list (P_CRUSHCLEAN, "crush_clean", "CRUSHER", "Clean", { "Off", "On" }, 0); list (P_COMBCLEAN, "comb_clean", "RESONATOR", "Clean", { "Off", "On" }, 0);
    { const char* const ids[] { "crush", "comb", "phaser", "punch", "eq", "wide", "delay", "reverb" }; const int first[] { P_CRUSH, P_COMB, P_PHAS, P_PUNCH, P_EQ, P_WIDE, P_DLY, P_REV }; for (int k = 0; k < 8; ++k) list (P_PLACE + k, std::string (ids[k]) + "_place", t[(size_t) first[k]].group, "Place", { "1", "2", "3", "4", "5", "6", "7", "8" }, k); }
    list (P_KICK, "kick_on", "KICK", "Play", { "Off", "On beats", "Low keys" }, NoKick); list (P_KNOTE, "kick_note", "KICK", "Note", { "Follow bass", "E", "F", "F#", "G", "G#", "A", "A#", "B", "C", "C#", "D", "D#" }, 0); list (P_KLENGTH, "kick_length", "KICK", "Length", { "1/32", "1/16", "1/16.", "1/8", "1/8." }, 1);
    set (P_KDROP, "kick_drop", "KICK", "Drop", 12, 72, 42, Linear, "st"); set (P_KTIME, "kick_time", "KICK", "Fall", .003f, .06f, .014f, Log, "s"); set (P_KCLICK, "kick_click", "KICK", "Click", 0, 1, .35f, Linear, "%"); set (P_KDRIVE, "kick_drive", "KICK", "Drive", 0, 1, .25f, Linear, "%"); set (P_KLEVEL, "kick_level", "KICK", "Level", 0, 1, .85f, Linear, "%"); set (P_KDUCK, "kick_duck", "KICK", "Make room", 0, 1, 1, Linear, "%");
    set (P_MORPH, "morph", "MORPH", "Morph", 0, 1, 0, Linear, "%");
    {
        const auto count = [] (int n) { std::vector<std::string> v; for (int i = 1; i <= n; ++i) v.push_back (std::to_string (i)); return v; }; std::vector<std::string> lengths; for (int n : kShredLengths) lengths.push_back (std::to_string (n)); const std::vector<std::string> shapes { "Mixed", "Hold", "Glide", "Fall", "Rise", "Bounce" };
        const auto lane = [&] (int i, const char* id, const char* name, float def, int length, bool shaped) { const std::string d = std::string ("shred_") + id, n = name; set (i, d, "SHRED", n, 0, 1, def, Linear, "%"); list (i + 1, d + "_len", "SHRED", n + " Length", lengths, length); if (shaped) list (i + 2, d + "_shape", "SHRED", n + " Curve", shapes, 0); list (i + (shaped ? 3 : 2), d + "_take", "SHRED", n + " Take", count (100), 0); };
        list (P_SHRED, "shred_on", "SHRED", "On", { "Off", "On" }, 0); set (P_SHCUT, "shred_cut", "SHRED", "Cut", 0, 1, .5f, Linear, "%"); set (P_SHMOVE, "shred_move", "SHRED", "Frequencies", 0, 1, .6f, Linear, "%"); list (P_SHKEEP, "shred_keep", "SHRED", "Keep", { "Off", "On" }, 0); list (P_SHNUMBER, "shred_number", "SHRED", "Passage", count (1000), 0);
        list (P_SHBARS, "shred_bars", "SHRED", "Passage Length", { "1 bar", "2 bars", "4 bars" }, 1); list (P_SHTAKE, "shred_cut_take", "SHRED", "Cut Take", count (100), 0); set (P_SHNOTES, "shred_notes", "SHRED", "Notes", 0, 1, .3f, Linear, "%");
        lane (P_SHTONE, "filter", "Filter", 1, 2, true); lane (P_SHFM, "fm", "FM", .8f, 4, true); lane (P_SHBAND, "bands", "Bands", .5f, 7, false);      // 5, 7 and 11 sixteenths: they take long to meet again
    }
    return t;
}
const std::vector<ParamInfo>& paramTable() { static const auto t = build(); return t; }
static const ParamInfo& at (int i) { return paramTable()[(size_t) i]; }

float toReal (int i, float n) {
    const auto& p = at (i); n = std::isfinite (n) ? std::clamp (n, 0.f, 1.f) : 0.f;
    switch (p.curve) {
        case Curve::Linear: return p.min + n * (p.max - p.min);
        case Curve::Square: return p.min + n * n * (p.max - p.min);
        case Curve::Log:    return std::clamp (p.min * std::pow (p.max / p.min, n), p.min, p.max);
        default:            return std::round (p.min + n * (p.max - p.min));
    }
}
float toNorm (int i, float v) {
    const auto& p = at (i); v = std::isfinite (v) ? std::clamp (v, p.min, p.max) : p.def;
    switch (p.curve) {
        case Curve::Square: return std::sqrt ((v - p.min) / (p.max - p.min));
        case Curve::Log:    return std::log (v / p.min) / std::log (p.max / p.min);
        default:            return (v - p.min) / (p.max - p.min);
    }
}
float sanitise (int i, float v) { const auto& p = at (i); if (! std::isfinite (v)) return p.def; v = std::clamp (v, p.min, p.max); return p.smoothed() ? v : std::round (v); }
int findParam (const std::string& id) { const auto& t = paramTable(); for (size_t i = 0; i < t.size(); ++i) if (t[i].id == id) return (int) i; return -1; }

std::string formatValue (int i, float v) {
    const auto& p = at (i); char b[48]; const auto& u = p.unit;
    if (! p.choices.empty()) return p.choices[(size_t) std::clamp ((int) std::lround (v), 0, (int) p.choices.size() - 1)];
    if (u == "%") std::snprintf (b, sizeof b, "%.0f %%", v * 100.);
    else if (u == "s") { if (v < .01f) std::snprintf (b, sizeof b, "%.2f ms", v * 1000.); else if (v < 1) std::snprintf (b, sizeof b, "%.0f ms", v * 1000.); else std::snprintf (b, sizeof b, "%.2f s", (double) v); }
    else if (u == "Hz") { if (std::abs (v) < 1000) std::snprintf (b, sizeof b, "%.0f Hz", (double) v); else std::snprintf (b, sizeof b, "%.2f kHz", v / 1000.); }
    else if (u == "pan") { const int k = (int) std::lround (v * 100); if (k == 0) return "C"; std::snprintf (b, sizeof b, "%c%d", k < 0 ? 'L' : 'R', std::abs (k)); }
    else if (u == "x") std::snprintf (b, sizeof b, "%.3f", (double) v);
    else if (u == "vowel") { static constexpr const char* n[] { "OU", "O", "A", "E", "I" }; std::snprintf (b, sizeof b, "%s %.0f %%", n[std::clamp ((int) std::lround (v * 4), 0, 4)], v * 100.); }
    else if (u == "deg") std::snprintf (b, sizeof b, "%.0f\xc2\xb0", (double) v);
    else if (u == "dB" && v <= p.min) return "-inf dB";
    else if (u == "db") std::snprintf (b, sizeof b, "%+.1f dB", (double) v);
    else if (u == "/s") std::snprintf (b, sizeof b, "%.2f Hz", (double) v);
    else if (u.empty()) std::snprintf (b, sizeof b, "%.2f", (double) v);
    else std::snprintf (b, sizeof b, "%.1f %s", (double) v, u.c_str());
    return b;
}

// ---- operator routings. m (a, b...) lists the operators, from 1, that modulate the one at this place.
template <typename... T> static constexpr unsigned char m (T... n) { return (unsigned char) (0 | ... | (1 << (n - 1))); }
static const Algorithm algos[kAlgorithms] {
    { "Tower",    { m (2), m (3), m (4), m (5), m (6), 0 },              m (1) },
    { "Twin",     { m (2), m (3), 0, m (5), m (6), 0 },                  m (1, 4) },
    { "Pairs",    { m (2), 0, m (4), 0, m (6), 0 },                      m (1, 3, 5) },
    { "Swarm",    { m (2, 3, 4, 5, 6), 0, 0, 0, 0, 0 },                  m (1) },
    { "Roots",    { m (2), m (3, 4), m (5), m (6), 0, 0 },               m (1) },
    { "Monarch",  { m (6), m (6), m (6), m (6), m (6), 0 },              m (1, 2, 3, 4, 5) },
    { "Additive", { 0, 0, 0, 0, 0, 0 },                                  m (1, 2, 3, 4, 5, 6) },
    { "Spine",    { m (2), m (3), m (4), 0, m (6), 0 },                  m (1, 5) },
    { "Diamond",  { m (2, 3), m (4), m (4), m (5), m (6), 0 },           m (1) },
    { "Claws",    { m (2, 3), 0, 0, m (5, 6), 0, 0 },                    m (1, 4) },
    { "Trident",  { m (4), m (4), m (4), m (5), m (6), 0 },              m (1, 2, 3) },
    { "Fork",     { m (3), m (3), m (4), m (5), m (6), 0 },              m (1, 2) },
};
const Algorithm& algorithm (int i) { return algos[std::clamp (i, 0, kAlgorithms - 1)]; }

static std::string quote (const std::string& s) { std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o + "\""; }
static std::string num (float v) { char b[32]; std::snprintf (b, sizeof b, "%.7g", (double) v); return b; }
std::string describeJson() {
    std::string s = "{\"params\":["; const auto& t = paramTable(); const char* const curves[] { "lin", "sq", "log", "list" };
    for (size_t i = 0; i < t.size(); ++i) {
        const auto& p = t[i]; s += (i ? ",{" : "{"); s += "\"id\":" + quote (p.id) + ",\"group\":" + quote (p.group) + ",\"name\":" + quote (p.name) + ",\"min\":" + num (p.min) + ",\"max\":" + num (p.max) + ",\"def\":" + num (p.def) + ",\"curve\":\"" + curves[(int) p.curve] + "\",\"unit\":" + quote (p.unit) + ",\"area\":" + std::to_string (areaOf ((int) i)) + (linkable ((int) i) ? ",\"link\":true" : "") + (ofPlayer ((int) i) ? ",\"player\":true" : "");
        if (! p.choices.empty()) { s += ",\"choices\":["; for (size_t k = 0; k < p.choices.size(); ++k) s += (k ? "," : "") + quote (p.choices[k]); s += "]"; } s += "}";
    }
    s += "],\"algos\":[";
    for (int a = 0; a < kAlgorithms; ++a) { const auto& g = algorithm (a); s += (a ? ",{" : "{") + std::string ("\"name\":") + quote (g.name) + ",\"carriers\":" + std::to_string (g.carriers) + ",\"mod\":["; for (int o = 0; o < kOps; ++o) s += (o ? "," : "") + std::to_string (g.mod[o]); s += "]}"; }
    s += "],\"presets\":["; const auto& all = demoPresets();
    for (size_t i = 0; i < all.size(); ++i) { s += (i ? ",{" : "{") + std::string ("\"name\":") + quote (all[i].name) + ",\"category\":" + quote (all[i].category) + ",\"sample\":" + (all[i].sample ? "true" : "false") + ",\"pattern\":" + std::to_string (all[i].pattern) + ",\"values\":["; for (size_t k = 0; k < all[i].values.size(); ++k) s += (k ? ",[" : "[") + std::to_string (all[i].values[k].first) + "," + num (all[i].values[k].second) + "]"; s += "],\"links\":["; for (size_t k = 0; k < all[i].links.size(); ++k) { const auto& x = all[i].links[k]; s += (k ? ",[" : "[") + std::to_string (x.source) + "," + std::to_string (x.param) + "," + std::to_string (x.via) + "]"; } s += "]}"; }
    s += "],\"sources\":["; for (int k = 0; k < kSources; ++k) s += (k ? ",{" : "{") + std::string ("\"id\":") + quote (sourceInfo (k).id) + ",\"name\":" + quote (sourceInfo (k).name) + "}";
    s += "],\"areas\":["; for (int k = 0; k < kAreas; ++k) s += (k ? "," : "") + quote (areaName (k));
    s += "],\"recipes\":["; for (int k = 0; k < kRecipes; ++k) s += (k ? ",{" : "{") + std::string ("\"name\":") + quote (recipe (k).name) + ",\"family\":" + quote (recipe (k).family) + "}";
    const auto names = [&] (const char* key, int n, const char* (*name) (int)) { s += std::string ("],\"") + key + "\":["; for (int k = 0; k < n; ++k) s += (k ? "," : "") + quote (name (k)); }; names ("roles", kRoles, roleName); names ("moods", kMoods, moodName); s += "],\"scales\":["; for (int k = 0; k < kScales; ++k) { s += (k ? ",{\"name\":" : "{\"name\":") + quote (scaleName (k)) + ",\"steps\":["; const auto& steps = scaleSteps (k); for (size_t j = 0; j < steps.size(); ++j) s += (j ? "," : "") + std::to_string (steps[j]); s += "]}"; }
    s += "],\"characters\":["; for (int k = 0; k < kCharacters; ++k) s += (k ? "," : "") + quote (character (k).name);
    s += "],\"macro\":" + std::to_string ((int) P_MACRO) + ",\"actions\":["; for (int a = 0; a < kActions; ++a) { const auto& i = actionInfo (a); s += (a ? ",{" : "{") + std::string ("\"id\":") + quote (i.id) + ",\"name\":" + quote (i.name) + ",\"amount\":" + quote (i.amount) + "}"; }
    s += "],\"routes\":["; for (int r = 0; r < kRoutes; ++r) { const auto& x = defaultRoutes()[(size_t) r]; s += (r ? ",[" : "[") + std::to_string (x.param) + "," + num (x.depth) + "]"; }
    s += "],\"patterns\":["; for (size_t i = 0; i < patterns().size(); ++i) { const auto& p = patterns()[i]; s += (i ? ",{" : "{") + std::string ("\"name\":") + quote (p.name) + ",\"length\":" + std::to_string (p.length) + ",\"rate\":" + std::to_string (p.rate) + ",\"held\":" + (p.held ? "true" : "false") + ",\"steps\":["; for (int k = 0; k < 16 << p.length; ++k) { int f[kStepFields]; stepFields (p.steps[(size_t) k], f); s += k ? ",[" : "["; for (int j = 0; j < kStepFields; ++j) s += (j ? "," : "") + std::to_string (f[j]); s += "]"; } s += "]}"; }
    return s + "]}";
}
void presetState (int index, float* v) {
    const auto& t = paramTable(); for (size_t i = 0; i < t.size(); ++i) v[i] = t[i].def;
    const auto& all = demoPresets(); if (index >= 0 && index < (int) all.size()) for (auto [i, x] : all[(size_t) index].values) v[i] = sanitise (i, x); if (index >= 0 && index < (int) all.size() && all[(size_t) index].pattern > 0) { const auto& p = patterns()[(size_t) all[(size_t) index].pattern]; v[P_MLEN] = (float) p.length; v[P_MRATE] = (float) p.rate; if (p.held) { v[P_MRETRIG] = 1; v[P_MNOTES] = 1; v[P_MSTART] = WithNote; } }
}
}

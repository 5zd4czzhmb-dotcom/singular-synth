#include "singular/Params.h"
#include "Recipes.h"
#include "Wavetable.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>

namespace singular {
namespace {

using S = std::string;
using Choices = std::vector<S>;

// Functions rather than globals: an Engine can itself be a global, constructed before this file's globals would be.
const Choices& kDiv() { static const Choices c { "8/1", "4/1", "2/1", "1/1", "1/2", "1/2T", "1/4D", "1/4", "1/4T", "1/8D", "1/8", "1/8T", "1/16D", "1/16", "1/16T", "1/32", "1/32T", "1/64" }; return c; }
const float kDivBeats[] { 32, 16, 8, 4, 2, 4.f / 3, 1.5f, 1, 2.f / 3, .75f, .5f, 1.f / 3, .375f, .25f, 1.f / 6, .125f, 1.f / 12, .0625f };
const Choices& kFxIds() { static const Choices c { "dist", "sat", "crush", "reverb", "delay", "chorus", "phaser", "flanger", "width", "eq", "comp", "multi" }; return c; }
const Choices& kFxNames() { static const Choices c { "Distortion", "Saturation", "Bitcrusher", "Reverb", "Delay", "Chorus", "Phaser", "Flanger", "Stereo Width", "EQ", "Compressor", "Multiband" }; return c; }
const Choices& kMacroIds() { static const Choices c { "darkness", "organic", "movement", "acid", "aggression", "psychedelic", "space", "chaos" }; return c; }
const Choices& kMacroNames() { static const Choices c { "DARKNESS", "ORGANIC", "MOVEMENT", "ACID", "AGGRESSION", "PSYCHEDELIC", "SPACE", "CHAOS" }; return c; }

struct Builder {
    std::vector<ParamInfo> v { (size_t) P_COUNT };
    std::vector<bool> filled = std::vector<bool> ((size_t) P_COUNT, false);
    S prefix, group;

    ParamInfo& put (int i, S id, S name) {
        auto& p = v[(size_t) i];
        p.id = prefix + id; p.name = std::move (name); p.group = group;
        filled[(size_t) i] = true;
        return p;
    }
    ParamInfo& lin (int i, S id, S name, float mn, float mx, float d, S unit = "") {
        auto& p = put (i, id, name); p.min = mn; p.max = mx; p.def = d; p.unit = unit; return p;
    }
    ParamInfo& pct (int i, S id, S name, float d) { return lin (i, id, name, 0, 1, d, "%"); }
    ParamInfo& log (int i, S id, S name, float mn, float mx, float d, S unit) {
        auto& p = lin (i, id, name, mn, mx, d, unit); p.curve = Curve::Log; return p;
    }
    ParamInfo& pow (int i, S id, S name, float mn, float mx, float d, float e, S unit) {
        auto& p = lin (i, id, name, mn, mx, d, unit); p.curve = Curve::Power; p.power = e; return p;
    }
    ParamInfo& choice (int i, S id, S name, const Choices& c, int d) {
        auto& p = lin (i, id, name, 0, (float) c.size() - 1, (float) d);
        p.curve = Curve::Choice; p.choices = c; p.modulatable = false; return p;
    }
    ParamInfo& toggle (int i, S id, S name, bool d) {
        auto& p = lin (i, id, name, 0, 1, d ? 1.f : 0.f); p.curve = Curve::Toggle; p.modulatable = false; return p;
    }
    ParamInfo& integer (int i, S id, S name, float mn, float mx, float d, S unit = "") {
        auto& p = lin (i, id, name, mn, mx, d, unit); p.curve = Curve::Integer; p.modulatable = false; return p;
    }
    void hide (int i) { v[(size_t) i].automatable = false; v[(size_t) i].modulatable = false; }     // structure, kept from the host
    void hold (int i) { v[(size_t) i].modulatable = false; v[(size_t) i].since3 = true; }                                          // automatable, but no destination for the matrix
};

std::vector<ParamInfo> build() {
    Builder b;
    const Choices waves { "Sine", "Saw", "Square", "Triangle", "Pulse", "Noise", "Wavetable" };
    const Choices shapes { "Off", "Bend", "Squeeze", "Mirror", "Stairs", "Drive", "Asym", "Crush" };
    const Choices sources { "Osc 1", "Osc 2", "Osc 3", "Sub", "Noise", "Operator" };   // Operator: a sine of its own, tuned by the FM ratio
    const auto& tables = tableNames();

    for (int o = 0; o < kNumOsc; ++o) {
        const S n = std::to_string (o + 1);
        b.prefix = "osc" + n + "."; b.group = "OSC " + n;
        auto P = [o] (int f) { return oscp (o, f); };
        b.toggle (P (osc::On), "on", "On", o == 0);
        b.choice (P (osc::Wave), "wave", "Wave", waves, o == 0 ? WSaw : WSine);
        b.integer (P (osc::Octave), "octave", "Octave", -4, 4, 0);
        b.integer (P (osc::Semi), "coarse", "Coarse", -24, 24, 0, "st").modulatable = true;
        b.lin (P (osc::Fine), "fine", "Fine", -100, 100, 0, "ct");
        b.pct (P (osc::Phase), "phase", "Phase", 0);
        b.pct (P (osc::PhaseRand), "phaserand", "Phase Rand", 0);
        b.pct (P (osc::Level), "level", "Level", .8f);
        b.lin (P (osc::Pan), "pan", "Pan", -1, 1, 0, "pan");
        b.lin (P (osc::PulseWidth), "pw", "Pulse Width", .02f, .98f, .5f, "%");
        b.integer (P (osc::Unison), "unison", "Unison", 1, 16, 1);
        b.pow (P (osc::Detune), "detune", "Detune", 0, 100, 12, 2, "ct");
        b.pct (P (osc::Spread), "spread", "Spread", .5f);
        b.choice (P (osc::Shape), "shape", "Shape", shapes, 0);
        b.pct (P (osc::ShapeAmt), "shapeamt", "Shape Amt", 0);
        b.pct (P (osc::Fold), "fold", "Wavefold", 0);
        b.choice (P (osc::TableA), "tableA", "Table A", tables, o);   // 0-15, users, library: see Wavetable.h
        b.choice (P (osc::TableB), "tableB", "Table B", tables, o + 1);
        b.pct (P (osc::TableMix), "tablemix", "A / B Mix", 0);
        b.pct (P (osc::Position), "position", "Position", 0);
        b.choice (P (osc::Source), "source", "Mod Source", sources, o == 0 ? 1 : o == 1 ? 2 : 1);
        b.pct (P (osc::FM), "fm", "FM", 0);
        b.pct (P (osc::PM), "pm", "PM", 0);
        b.pct (P (osc::AM), "am", "AM", 0);
        b.pct (P (osc::RM), "ring", "Ring", 0);
        b.toggle (P (osc::Sync), "sync", "Hard Sync", false);
        b.log (P (osc::Ratio), "ratio", "FM Ratio", .25f, 16, 1, "x");
    }
    b.prefix = "sub."; b.group = "SUB";
    b.choice (P_SUB + sub::Wave, "wave", "Sub Wave", { "Sine", "Triangle", "Square", "Rounded" }, 0);
    b.integer (P_SUB + sub::Octave, "octave", "Sub Octave", -2, 0, -1);
    b.pct (P_SUB + sub::Level, "level", "Sub Level", 0);
    b.pct (P_SUB + sub::Phase, "phase", "Sub Phase", 0);
    b.toggle (P_SUB + sub::Direct, "direct", "Bypass Filter", true);
    b.prefix = "noise."; b.group = "NOISE";
    b.choice (P_NOISE + noise::Type, "type", "Noise Type", { "White", "Pink", "Brown", "Crackle", "Rain", "Digital" }, 1);
    b.pct (P_NOISE + noise::Level, "level", "Noise Level", 0);
    b.lin (P_NOISE + noise::Tone, "tone", "Noise Tone", -1, 1, 0, "bi");
    b.pct (P_NOISE + noise::Width, "width", "Noise Width", .5f);

    const Choices ftypes { "LP 12", "LP 24", "LP 36", "HP 12", "HP 24", "BP 12", "BP 24", "Notch", "Comb +", "Comb -", "Formant", "Acid", "Ladder" };
    for (int f = 0; f < kNumFilters; ++f) {
        const S n = std::to_string (f + 1);
        b.prefix = "filter" + n + "."; b.group = "FILTER " + n;
        auto P = [f] (int k) { return filtp (f, k); };
        b.toggle (P (filt::On), "on", "On", f == 0);
        b.choice (P (filt::Type), "type", "Type", ftypes, f == 0 ? FLP24 : FHP12);
        b.log (P (filt::Cutoff), "cutoff", "Cutoff", 20, 20000, f == 0 ? 20000.f : 20.f, "Hz");
        b.pct (P (filt::Reso), "resonance", "Resonance", .1f);
        b.pct (P (filt::Drive), "drive", "Drive", 0);
        b.pct (P (filt::Sat), "saturation", "Saturation", 0);
        b.pct (P (filt::Key), "keytrack", "Key Track", 0);
        b.lin (P (filt::Env), "env", "Env Amount", -1, 1, 0, "bi");
        b.pct (P (filt::Mix), "mix", "Filter Mix", 1);
        b.pct (P (filt::Morph), "morph", "Morph / Damp", .3f);
    }
    b.prefix = "filter."; b.group = "FILTER";
    b.choice (P_ROUTE, "routing", "Routing", { "Serial", "Parallel" }, 0);

    for (int e = 0; e < kNumEnvs; ++e) {
        const S n = std::to_string (e + 1);
        b.prefix = "env" + n + "."; b.group = "ENV " + n;
        b.pow (envp (e, env::Attack), "attack", "Attack", .0005f, 12, .001f, 4, "s");
        b.pow (envp (e, env::Decay), "decay", "Decay", .003f, 15, e == 0 ? .4f : .25f, 4, "s");
        b.pct (envp (e, env::Sustain), "sustain", "Sustain", e == 0 ? .8f : 0.f);
        b.pow (envp (e, env::Release), "release", "Release", .003f, 15, .12f, 4, "s");
        b.pct (envp (e, env::Shape), "curve", "Curve", .6f);
    }
    for (int l = 0; l < kNumLfos; ++l) {
        const S n = std::to_string (l + 1);
        b.prefix = "lfo" + n + "."; b.group = "LFO " + n;
        const float rates[] { .5f, 2, .1f, 6 };
        b.choice (lfop (l, lfo::Wave), "wave", "Wave", { "Sine", "Triangle", "Saw", "Rev Saw", "Square", "Random", "Custom" }, 0);
        b.log (lfop (l, lfo::Rate), "rate", "Rate", .01f, 80, rates[l], "Hz");
        b.toggle (lfop (l, lfo::Sync), "sync", "BPM Sync", false);
        b.choice (lfop (l, lfo::Div), "division", "Division", kDiv(), 7);
        b.pct (lfop (l, lfo::Phase), "phase", "Phase", 0);
        b.pct (lfop (l, lfo::Amount), "amount", "Amount", 1);
        b.toggle (lfop (l, lfo::Retrig), "retrig", "Retrigger", false);
        b.pct (lfop (l, lfo::Smooth), "smooth", "Smoothing", 0);
    }
    b.prefix = "voice."; b.group = "VOICE";
    b.lin (P_VOICE + vce::Pitch, "pitch", "Pitch", -24, 24, 0, "st");
    b.lin (P_VOICE + vce::PitchEnv, "pitchenv", "Pitch Env", -48, 48, 0, "st");
    b.pow (P_VOICE + vce::Glide, "glide", "Glide", 0, 2, 0, 3, "s");
    b.pct (P_VOICE + vce::Drift, "drift", "Drift", .05f);
    b.pct (P_VOICE + vce::VelSens, "velsens", "Velocity", .5f);
    b.pct (P_VOICE + vce::Level, "level", "Amp Level", .7f);
    b.pct (P_VOICE + vce::AccentAmt, "accent", "Accent Amt", .5f);
    b.prefix = "gen."; b.group = "GENERATORS";
    b.log (P_GEN + gen::RndRate, "rndrate", "Random Rate", .05f, 40, 1.5f, "Hz");
    b.pct (P_GEN + gen::RndSmooth, "rndsmooth", "Random Smooth", .8f);
    b.log (P_GEN + gen::ShRate, "shrate", "S&H Rate", .05f, 80, 8, "Hz");
    b.toggle (P_GEN + gen::ShSync, "shsync", "S&H Sync", true);
    b.choice (P_GEN + gen::ShDiv, "shdiv", "S&H Division", kDiv(), 13);
    b.pct (P_GEN + gen::ShSmooth, "shsmooth", "S&H Smooth", 0);
    b.choice (P_GEN + gen::StepDiv, "stepdiv", "Step Division", kDiv(), 13);
    b.pct (P_GEN + gen::StepSmooth, "stepsmooth", "Step Smooth", .1f);

    for (int f = 0; f < kNumFx; ++f) {
        b.prefix = "fx." + kFxIds()[(size_t) f] + "."; b.group = kFxNames()[(size_t) f];
        b.toggle (fxp (f, fx::On), "on", "On", false);
        const float mixes[] { 1, 1, 1, .25f, .25f, .5f, .5f, .5f, 1, 1, 1, 1 };
        b.pct (fxp (f, fx::Mix), "mix", "Mix", mixes[f]);
    }
    auto at = [&b] (int id) { b.prefix = "fx." + kFxIds()[(size_t) id] + "."; b.group = kFxNames()[(size_t) id]; };
    at (fx::Dist);
    b.choice (fxp (fx::Dist, fx::dist::Algo), "algo", "Algorithm", { "Soft Clip", "Hard Clip", "Wavefold", "Tube", "Asymmetric", "Multiband Sat", "Rectify", "Bark" }, 0);
    b.pct (fxp (fx::Dist, fx::dist::Drive), "drive", "Drive", .35f);
    b.log (fxp (fx::Dist, fx::dist::Tone), "tone", "Tone", 300, 20000, 14000, "Hz");
    b.lin (fxp (fx::Dist, fx::dist::Bias), "bias", "Bias", -1, 1, 0, "bi");
    b.lin (fxp (fx::Dist, fx::dist::Out), "output", "Output", -24, 12, -3, "dB");
    at (fx::Sat);
    b.pct (fxp (fx::Sat, fx::satu::Drive), "drive", "Drive", .3f);
    b.pct (fxp (fx::Sat, fx::satu::Warmth), "warmth", "Warmth", .4f);
    at (fx::Crush);
    b.lin (fxp (fx::Crush, fx::crush::Bits), "bits", "Bits", 2, 16, 8, "bit");
    b.log (fxp (fx::Crush, fx::crush::Rate), "rate", "Sample Rate", 400, 48000, 12000, "Hz");
    b.pct (fxp (fx::Crush, fx::crush::Jitter), "jitter", "Jitter", 0);
    at (fx::Reverb);
    b.pct (fxp (fx::Reverb, fx::rev::Size), "size", "Size", .6f);
    b.pow (fxp (fx::Reverb, fx::rev::Decay), "decay", "Decay", .2f, 30, 3.5f, 3, "s");
    b.pct (fxp (fx::Reverb, fx::rev::Damp), "damp", "Damping", .5f);
    b.lin (fxp (fx::Reverb, fx::rev::PreDelay), "predelay", "Pre-Delay", 0, .25f, .02f, "s");
    b.pct (fxp (fx::Reverb, fx::rev::Mod), "mod", "Modulation", .3f);
    b.log (fxp (fx::Reverb, fx::rev::LowCut), "lowcut", "Low Cut", 20, 2000, 180, "Hz");
    b.pct (fxp (fx::Reverb, fx::rev::Width), "width", "Width", 1);
    at (fx::Delay);
    b.pow (fxp (fx::Delay, fx::dly::Time), "time", "Time", .001f, 2, .3f, 2, "s");
    b.toggle (fxp (fx::Delay, fx::dly::Sync), "sync", "BPM Sync", true);
    b.choice (fxp (fx::Delay, fx::dly::Div), "division", "Division", kDiv(), 9);
    b.lin (fxp (fx::Delay, fx::dly::Offset), "offset", "L / R Offset", -.5f, .5f, 0, "bi");
    b.lin (fxp (fx::Delay, fx::dly::Feedback), "feedback", "Feedback", 0, 1.05f, .45f, "%");
    b.log (fxp (fx::Delay, fx::dly::Tone), "tone", "Tone", 300, 20000, 5000, "Hz");
    b.log (fxp (fx::Delay, fx::dly::LowCut), "lowcut", "Low Cut", 20, 2000, 200, "Hz");
    b.pct (fxp (fx::Delay, fx::dly::Mod), "mod", "Wow", .1f);
    b.toggle (fxp (fx::Delay, fx::dly::PingPong), "pingpong", "Ping-Pong", true);
    at (fx::Chorus);
    b.log (fxp (fx::Chorus, fx::cho::Rate), "rate", "Rate", .02f, 8, .4f, "Hz");
    b.pct (fxp (fx::Chorus, fx::cho::Depth), "depth", "Depth", .4f);
    b.integer (fxp (fx::Chorus, fx::cho::Voices), "voices", "Voices", 1, 4, 3);
    at (fx::Phaser);
    b.log (fxp (fx::Phaser, fx::pha::Rate), "rate", "Rate", .01f, 10, .15f, "Hz");
    b.pct (fxp (fx::Phaser, fx::pha::Depth), "depth", "Depth", .7f);
    b.log (fxp (fx::Phaser, fx::pha::Center), "center", "Center", 80, 8000, 700, "Hz");
    b.lin (fxp (fx::Phaser, fx::pha::Feedback), "feedback", "Feedback", -.95f, .95f, .4f, "bi");
    b.integer (fxp (fx::Phaser, fx::pha::Stages), "stages", "Stages", 2, 12, 6);
    at (fx::Flanger);
    b.log (fxp (fx::Flanger, fx::fla::Rate), "rate", "Rate", .01f, 10, .12f, "Hz");
    b.pct (fxp (fx::Flanger, fx::fla::Depth), "depth", "Depth", .6f);
    b.pow (fxp (fx::Flanger, fx::fla::Manual), "manual", "Delay", .0001f, .015f, .003f, 2, "s");
    b.lin (fxp (fx::Flanger, fx::fla::Feedback), "feedback", "Feedback", -.97f, .97f, .6f, "bi");
    at (fx::Width);
    b.lin (fxp (fx::Width, fx::wid::Width), "width", "Width", 0, 2, 1.2f, "%");
    b.log (fxp (fx::Width, fx::wid::MonoBass), "monobass", "Mono Below", 20, 500, 120, "Hz");
    at (fx::Eq);
    b.log (fxp (fx::Eq, fx::eq::LowCut), "lowcut", "Low Cut", 10, 1000, 20, "Hz");
    b.log (fxp (fx::Eq, fx::eq::LowFreq), "lowfreq", "Low Freq", 30, 600, 110, "Hz");
    b.lin (fxp (fx::Eq, fx::eq::LowGain), "lowgain", "Low Gain", -18, 18, 0, "dB");
    b.log (fxp (fx::Eq, fx::eq::MidFreq), "midfreq", "Mid Freq", 100, 10000, 900, "Hz");
    b.lin (fxp (fx::Eq, fx::eq::MidGain), "midgain", "Mid Gain", -18, 18, 0, "dB");
    b.log (fxp (fx::Eq, fx::eq::MidQ), "midq", "Mid Q", .2f, 12, 1, "");
    b.log (fxp (fx::Eq, fx::eq::HighFreq), "highfreq", "High Freq", 1000, 16000, 6000, "Hz");
    b.lin (fxp (fx::Eq, fx::eq::HighGain), "highgain", "High Gain", -18, 18, 0, "dB");
    b.log (fxp (fx::Eq, fx::eq::HighCut), "highcut", "High Cut", 1000, 20000, 20000, "Hz");
    at (fx::Comp);
    b.lin (fxp (fx::Comp, fx::cmp::Threshold), "threshold", "Threshold", -48, 0, -18, "dB");
    b.pow (fxp (fx::Comp, fx::cmp::Ratio), "ratio", "Ratio", 1, 20, 4, 2, ":1");
    b.pow (fxp (fx::Comp, fx::cmp::Attack), "attack", "Attack", .0001f, .2f, .01f, 3, "s");
    b.pow (fxp (fx::Comp, fx::cmp::Release), "release", "Release", .01f, 1.5f, .12f, 3, "s");
    b.lin (fxp (fx::Comp, fx::cmp::Makeup), "makeup", "Make-up", 0, 24, 3, "dB");
    at (fx::Multi);
    b.pct (fxp (fx::Multi, fx::mul::LowDrive), "lowdrive", "Low Drive", .15f);
    b.pct (fxp (fx::Multi, fx::mul::MidDrive), "middrive", "Mid Drive", .45f);
    b.pct (fxp (fx::Multi, fx::mul::HighDrive), "highdrive", "High Drive", .3f);
    b.log (fxp (fx::Multi, fx::mul::Split1), "split1", "Low / Mid", 60, 800, 180, "Hz");
    b.log (fxp (fx::Multi, fx::mul::Split2), "split2", "Mid / High", 900, 10000, 2600, "Hz");
    b.lin (fxp (fx::Multi, fx::mul::LowGain), "lowgain", "Low Level", -18, 6, 0, "dB");
    b.lin (fxp (fx::Multi, fx::mul::HighGain), "highgain", "High Level", -18, 6, 0, "dB");

    b.prefix = "macro."; b.group = "MACROS";
    for (int m = 0; m < kNumMacros; ++m) b.pct (P_MACRO + m, kMacroIds()[(size_t) m], kMacroNames()[(size_t) m], 0);

    auto G = [] (int f) { return P_GLOB + f; };
    b.prefix = "voice."; b.group = "VOICE";
    b.choice (G (glob::VoiceMode), "mode", "Voice Mode", { "Poly", "Mono", "Legato" }, 0);
    b.integer (G (glob::Voices), "voices", "Voices", 1, 16, 8);
    b.integer (G (glob::BendRange), "bend", "Bend Range", 0, 24, 2, "st");
    b.prefix = "master."; b.group = "MASTER";
    b.lin (G (glob::Volume), "volume", "Volume", -48, 12, -6, "dB");
    b.lin (G (glob::Tune), "tune", "Tune", -100, 100, 0, "ct");
    b.lin (G (glob::Tone), "tone", "Tone Tilt", -1, 1, 0, "bi");
    b.toggle (G (glob::Limiter), "limiter", "Limiter", true);
    b.choice (G (glob::Quality), "quality", "Quality", { "Eco", "HQ 2x", "Ultra 4x" }, 1);
    b.prefix = "seq."; b.group = "SEQUENCER";
    b.toggle (G (glob::SeqOn), "on", "Sequencer", false);
    b.choice (G (glob::SeqMode), "mode", "Trigger", { "Transport", "Key Held" }, 0);
    b.choice (G (glob::SeqDiv), "division", "Division", { "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 2);
    b.integer (G (glob::SeqLength), "length", "Length", 1, 16, 16);
    b.lin (G (glob::SeqSwing), "swing", "Swing", 0, .6f, 0, "%");
    b.integer (G (glob::SeqRoot), "root", "Root Note", 12, 60, 29, "note");
    b.pct (G (glob::KickLevel), "kick", "Kick Guide", 0);

    b.prefix = "order."; b.group = "FX ORDER";
    // Musical default: tone shaping and drive first, space last.
    const int order[] { fx::Sat, fx::Multi, fx::Dist, fx::Crush, fx::Eq, fx::Phaser, fx::Flanger, fx::Chorus, fx::Comp, fx::Delay, fx::Reverb, fx::Width };
    for (int i = 0; i < kNumFx; ++i) { b.choice (P_ORDER + i, std::to_string (i + 1), "Slot " + std::to_string (i + 1), kFxNames(), order[i]); b.hide (P_ORDER + i); }
    for (int m = 0; m < kNumModSlots; ++m) {
        b.prefix = "mod" + std::to_string (m + 1) + "."; b.group = "MATRIX";
        b.integer (P_MOD + m * 3, "src", "Source", 0, SrcCount - 1, 0);
        b.integer (P_MOD + m * 3 + 1, "dst", "Destination", -1, P_COUNT - 1, -1);
        b.lin (P_MOD + m * 3 + 2, "amt", "Amount " + std::to_string (m + 1), -1, 1, 0, "bi");
        b.hide (P_MOD + m * 3); b.hide (P_MOD + m * 3 + 1);
        b.v[(size_t) (P_MOD + m * 3 + 2)].modulatable = false;
    }
    for (int l = 0; l < kNumLfos; ++l)
        for (int i = 0; i < kLfoPoints; ++i) {
            b.prefix = "lfo" + std::to_string (l + 1) + ".p"; b.group = "LFO SHAPE";
            const int k = P_LFOPTS + l * kLfoPoints + i;
            b.lin (k, std::to_string (i + 1), "LFO " + std::to_string (l + 1) + " Point " + std::to_string (i + 1), -1, 1, (float) std::sin (6.283185307 * i / kLfoPoints), "bi"); b.hold (k);
        }
    b.prefix = "step."; b.group = "STEP MOD";
    const float st[] { 1, -.4f, .2f, -.8f, .6f, 0, -.2f, .9f, -1, .3f, .7f, -.5f, .1f, -.1f, .8f, -.6f };
    for (int i = 0; i < kNumSteps; ++i) { b.lin (P_STEPS + i, std::to_string (i + 1), "Step " + std::to_string (i + 1), -1, 1, st[i], "bi"); b.hold (P_STEPS + i); }
    for (int i = 0; i < kNumSteps; ++i) {
        const S n = std::to_string (i + 1) + " "; b.prefix = "seq" + std::to_string (i + 1) + "."; b.group = "STEP";
        const int k = seqp (i, 0);
        b.toggle (k + seq::On, "on", n + "On", i % 4 != 0);   // classic rolling bass: kick on the beat, three bass notes after it
        b.integer (k + seq::Pitch, "pitch", n + "Pitch", -24, 24, 0, "st");
        b.pct (k + seq::Vel, "vel", n + "Velocity", .8f);
        b.lin (k + seq::Gate, "gate", n + "Gate", .05f, 1, .55f, "%");
        b.toggle (k + seq::Accent, "accent", n + "Accent", false);
        b.toggle (k + seq::Slide, "slide", n + "Slide", false);
        b.lin (k + seq::Time, "time", n + "Timing", -.5f, .5f, 0, "bi");
        for (int f = 0; f < seq::Count; ++f) b.hold (k + f);
    }
    b.prefix = "psy."; b.group = "PSYCHEDELIC ENGINE";
    b.toggle (P_PSY + psy::On, "on", "Psychedelic Engine", false);
    b.choice (P_PSY + psy::Character, "character", "Character", { "Forest", "Dark", "Organic", "Acid", "Alien", "Chaotic" }, 0);
    b.pct (P_PSY + psy::Intensity, "intensity", "Intensity", .5f);
    b.pct (P_PSY + psy::Mix, "mix", "Mix", .7f);
    b.pct (P_PSY + psy::Motion, "motion", "Motion", .6f);
    b.choice (P_PSY + psy::Rate, "rate", "Rate", kDiv(), 7);
    b.log (P_PSY + psy::Keep, "keep", "Keep Lows", 20, 400, 110, "Hz");

    b.prefix = "warp."; b.group = "TIME & VOLUME";
    b.toggle (P_WARP + warp::On, "on", "Time & Volume", false);
    b.toggle (P_WARP + warp::TimeOn, "timeon", "Time Pattern", true);
    b.toggle (P_WARP + warp::VolumeOn, "volumeon", "Volume Pattern", true);
    b.pct (P_WARP + warp::TimeAmount, "timeamount", "Time Amount", 1);
    b.pct (P_WARP + warp::VolumeAmount, "volumeamount", "Volume Amount", 1);
    b.choice (P_WARP + warp::Length, "length", "Length", { "1 Beat", "2 Beats", "1 Bar", "2 Bars", "4 Bars" }, 2);
    b.choice (P_WARP + warp::Mode, "mode", "Pitch", { "Tape", "Stretch" }, 0);
    b.pow (P_WARP + warp::Smooth, "smooth", "Smooth", .001f, .12f, .006f, 2, "s");
    b.toggle (P_WARP + warp::Loop, "loop", "Loop", true);
    b.integer (P_WARP + warp::LoopStart, "loopstart", "Loop Start", 0, kWarpCells - 1, 0);
    b.integer (P_WARP + warp::LoopEnd, "loopend", "Loop End", 1, kWarpCells, kWarpCells);
    b.choice (P_WARP + warp::Grid, "grid", "Grid", { "1/4", "1/8", "1/16", "1/32" }, 2);
    // Each of the 32 cells holds the value at its left and right edge. Time: how far behind the present, in cells. Volume: 0 to 1.
    for (int i = 0; i < kWarpCells; ++i) {
        const S n = std::to_string (i + 1);
        b.lin (P_WARP + warp::Time + i, "t" + n, "Time " + n, 0, kWarpCells, 0); b.lin (P_WARP + warp::TimeEnd + i, "u" + n, "Time End " + n, 0, kWarpCells, 0);
        b.pct (P_WARP + warp::Volume + i, "v" + n, "Volume " + n, 1); b.pct (P_WARP + warp::VolumeEnd + i, "w" + n, "Volume End " + n, 1);
        for (int f : { warp::Time, warp::TimeEnd, warp::Volume, warp::VolumeEnd }) b.hold (P_WARP + f + i);
    }

    b.prefix = "trig."; b.group = "RANDOM TRIGGER";
    b.toggle (P_TRIG + trig::Active, "on", "Random Trigger", false);
    b.integer (P_TRIG + trig::Seed, "seed", "Variation", 1, 999, 1);
    const int kinds[] { 0, 2, 6, 1, 7, 8 }, every[] { 3, 4, 2, 3, 5, 4 }; const float lengths[] { 1, 2, 4, 1, .5f, 1 };
    for (int s = 0; s < kNumTriggers; ++s) {
        b.prefix = "trig" + std::to_string (s + 1) + "."; b.group = "TRIGGER " + std::to_string (s + 1); const int k = P_TRIG + trig::Slots + s * trig::Count;
        b.toggle (k + trig::On, "on", "On", s < 3);
        b.choice (k + trig::Effect, "effect", "Effect", { "Glitch", "Stutter", "Reverse", "Tape Stop", "Half Speed", "Scratch", "Filter Sweep", "Distortion", "Pitch Shift", "Gate", "Crush", "Ring Mod" }, kinds[s]);
        b.choice (k + trig::Every, "every", "Frequency", { "Beat", "Bar", "2 Bars", "4 Bars", "8 Bars", "Random", "Custom" }, every[s]);
        b.integer (k + trig::Custom, "custom", "Custom Interval", 1, 64, 12, "beats");
        b.pct (k + trig::Probability, "probability", "Probability", .75f); b.pct (k + trig::Intensity, "intensity", "Intensity", .7f);
        b.pow (k + trig::Duration, "duration", "Duration", .125f, 8, lengths[s], 2.5f, "beats"); b.pct (k + trig::Randomness, "randomness", "Randomness", .25f);
        b.toggle (k + trig::Sync, "sync", "BPM Sync", true);
        for (int f = 0; f < trig::Count; ++f) b.v[(size_t) (k + f)].modulatable = false;      // the timeline shows what is coming, so these stay where they are set
    }
    b.prefix = "atmos."; b.group = "ATMOSPHERIC ENGINE"; auto A = [] (int f) { return P_ATMOS + f; };
    b.toggle (A (atmos::On), "on", "Atmospheric Engine", false);
    b.choice (A (atmos::Character), "character", "Character", { "Forest", "Deep", "Organic", "Alien", "Dark", "Mystical", "Chaotic", "Experimental" }, 0);
    b.pct (A (atmos::Intensity), "intensity", "Intensity", .6f); b.pct (A (atmos::Mix), "mix", "Mix", .6f);
    b.pct (A (atmos::Movement), "movement", "Movement", .5f); b.pct (A (atmos::Density), "density", "Density", .45f);
    b.pct (A (atmos::Texture), "texture", "Texture", .4f); b.pct (A (atmos::Space), "space", "Space", .6f);
    b.pct (A (atmos::Darkness), "darkness", "Darkness", .4f); b.pct (A (atmos::Organic), "organic", "Organic", .4f);
    b.pct (A (atmos::Width), "width", "Stereo Width", .7f); b.pct (A (atmos::Speed), "speed", "Evolution Speed", .35f);
    b.pct (A (atmos::Harmonic), "harmonic", "Harmonic Complexity", .45f); b.pct (A (atmos::Granular), "granular", "Granular", .5f);
    b.pct (A (atmos::Reverb), "reverb", "Reverb", .5f); b.pct (A (atmos::Depth), "depth", "Modulation Depth", .5f);
    b.log (A (atmos::Keep), "keep", "Keep Lows", 20, 400, 60, "Hz");
    // Off is what older projects had, so they sound as they did; the Init patch and the factory sounds switch it on.
    b.prefix = "macro."; b.group = "MACROS"; b.toggle (P_STEADY, "steady", "Steady Macro Level", false); b.v[(size_t) P_STEADY].modulatable = false;
    b.prefix = "trim."; for (int m = 0; m < kNumMacros; ++m) { b.lin (P_TRIM + m, kMacroIds()[(size_t) m], std::string (kMacroNames()[(size_t) m]) + " Trim", -24, 24, 0, "dB"); b.hide (P_TRIM + m); }
    // Neutral by default: a pattern written before version 4 plays exactly as it did.
    b.prefix = "seq."; b.group = "SEQUENCER"; auto F = [] (int f) { return P_LIFE + f; };
    b.pct (F (life::Chance), "chance", "Step Chance", 1); b.pct (F (life::Wander), "wander", "Pitch Variation", 0); b.pct (F (life::Jump), "jump", "Octave Jumps", 0); b.pct (F (life::Ratchet), "ratchet", "Ratchet", 0);
    b.choice (F (life::Arp), "arp", "Arpeggiator", { "Off", "Up", "Down", "Up-Down", "Random", "As Played" }, 0); b.integer (F (life::Span), "span", "Arp Octaves", 1, 4, 1);
    b.choice (F (life::Cycle), "cycle", "Variation Repeats", { "1 Pass", "2 Passes", "4 Passes", "8 Passes", "Never" }, 2); b.integer (F (life::Seed), "seed", "Variation", 1, 999, 1);
    for (int f = 0; f < life::Count; ++f) b.hold (F (f));
    for (int i = 0; i < P_COUNT; ++i) if (! b.filled[(size_t) i]) std::fprintf (stderr, "SINGULAR: parameter %d undefined\n", i);
    return b.v;
}
} // namespace

const std::vector<ParamInfo>& paramTable() { static const auto t = build(); return t; }

int paramIndex (const std::string& id) {
    static const auto map = [] {
        std::unordered_map<std::string, int> m;
        for (int i = 0; i < P_COUNT; ++i) m[paramTable()[(size_t) i].id] = i;
        return m;
    }();
    const auto it = map.find (id);
    return it == map.end() ? -1 : it->second;
}

const std::vector<std::string>& modSourceNames() {
    static const std::vector<std::string> n = [] {
        std::vector<std::string> v { "None", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Env 1 Amp", "Env 2 Filter", "Env 3 Pitch", "Env 4 Free", "Random",
                                     "Sample & Hold", "Steps", "Velocity", "Key", "Note Random", "Accent", "Mod Wheel", "Pressure", "Pitch Bend" };
        for (auto& m : kMacroNames()) v.push_back (m);
        return v;
    }();
    return n;
}
const std::vector<std::string>& modSourceIds() {
    static const std::vector<std::string> n = [] {
        std::vector<std::string> v { "none", "lfo1", "lfo2", "lfo3", "lfo4", "env1", "env2", "env3", "env4", "random", "sh", "steps",
                                     "velocity", "key", "noterandom", "accent", "wheel", "pressure", "bend" };
        for (auto& m : kMacroIds()) v.push_back (m);
        return v;
    }();
    return n;
}

float toNorm (int i, float r) {
    const auto& p = paramTable()[(size_t) i];
    r = std::clamp (r, p.min, p.max);
    switch (p.curve) {
        case Curve::Log: return std::log (r / p.min) / std::log (p.max / p.min);
        case Curve::Power: return std::pow ((r - p.min) / (p.max - p.min), 1.f / p.power);
        default: return p.max > p.min ? (r - p.min) / (p.max - p.min) : 0.f;
    }
}
float toReal (int i, float n) {
    const auto& p = paramTable()[(size_t) i];
    n = std::clamp (n, 0.f, 1.f);
    switch (p.curve) {
        case Curve::Log: return p.min * std::exp (n * std::log (p.max / p.min));
        case Curve::Power: return p.min + (p.max - p.min) * std::pow (n, p.power);
        case Curve::Choice: case Curve::Toggle: case Curve::Integer: return std::round (p.min + (p.max - p.min) * n);
        default: return p.min + (p.max - p.min) * n;
    }
}
float divisionBeats (int c) { return kDivBeats[std::clamp (c, 0, (int) std::size (kDivBeats) - 1)]; }

void sanitise (float* v) {
    const auto& t = paramTable();
    for (int i = 0; i < P_COUNT; ++i) {
        const auto& p = t[(size_t) i];
        if (! std::isfinite (v[i])) v[i] = p.def;
        v[i] = std::clamp (v[i], p.min, p.max);
        if (! p.smoothed()) v[i] = std::round (v[i]);
    }
    bool used[kNumFx] {}; bool ok = true;
    for (int i = 0; i < kNumFx; ++i) { const int e = (int) v[P_ORDER + i]; if (used[e]) ok = false; used[e] = true; }
    if (! ok) for (int i = 0; i < kNumFx; ++i) v[P_ORDER + i] = t[(size_t) (P_ORDER + i)].def;
    if (v[P_WARP + warp::LoopEnd] <= v[P_WARP + warp::LoopStart]) { v[P_WARP + warp::LoopStart] = 0; v[P_WARP + warp::LoopEnd] = kWarpCells; }
}

const std::vector<MacroLink>& macroLinks() {
    static const std::vector<MacroLink> links = [] {
        std::vector<MacroLink> l;
        enum { Darkness, Organic, Movement, Acid, Aggression, Psychedelic, Space, Chaos };
        auto add = [&l] (int m, int s, int d, float a) { l.push_back ({ m, s, d, a }); };
        const int c1 = filtp (0, filt::Cutoff), c2 = filtp (1, filt::Cutoff);
        add (Darkness, 0, c1, -.2f);                              add (Darkness, 0, P_GLOB + glob::Tone, -.38f);
        add (Darkness, 0, P_SUB + sub::Level, .28f);              add (Darkness, 0, fxp (fx::Reverb, fx::rev::Damp), .4f);
        add (Darkness, 0, fxp (fx::Delay, fx::dly::Tone), -.35f); add (Darkness, 0, P_NOISE + noise::Tone, -.35f);

        add (Organic, 0, P_VOICE + vce::Drift, .7f);              add (Organic, SrcRandom, c1, .11f);
        add (Organic, SrcNoteRandom, envp (1, env::Decay), .1f);  add (Organic, 0, P_NOISE + noise::Level, .1f);
        add (Movement, SrcLfo1, c1, .16f);                        add (Movement, 0, fxp (fx::Phaser, fx::Mix), .5f);
        add (Movement, SrcLfo2, c2, .1f);
        add (Acid, 0, filtp (0, filt::Reso), .5f);                add (Acid, 0, filtp (0, filt::Env), .2f);
        add (Acid, 0, filtp (0, filt::Drive), .4f);               add (Acid, 0, envp (1, env::Decay), -.08f);
        add (Acid, 0, c1, -.07f);
        add (Aggression, 0, fxp (fx::Dist, fx::Mix), .75f);       add (Aggression, 0, fxp (fx::Dist, fx::dist::Drive), .35f);
        add (Aggression, 0, filtp (0, filt::Drive), .3f);         add (Aggression, 0, filtp (0, filt::Sat), .35f);
        add (Psychedelic, 0, fxp (fx::Flanger, fx::Mix), .4f);    add (Psychedelic, 0, fxp (fx::Delay, fx::Mix), .22f);
        add (Psychedelic, SrcSteps, c1, .12f);                    add (Psychedelic, 0, oscp (1, osc::PM), .25f);
        add (Psychedelic, 0, oscp (0, osc::PM), .28f);
        add (Space, 0, fxp (fx::Reverb, fx::Mix), .45f);          add (Space, 0, fxp (fx::Reverb, fx::rev::Decay), .25f);
        add (Space, 0, fxp (fx::Reverb, fx::rev::Size), .3f);     add (Space, 0, fxp (fx::Delay, fx::Mix), .2f);
        add (Space, 0, fxp (fx::Width, fx::wid::Width), .2f);     add (Space, 0, fxp (fx::Chorus, fx::Mix), .3f);
        add (Chaos, SrcSampleHold, c1, .28f);                     add (Chaos, 0, fxp (fx::Crush, fx::Mix), .5f);
        add (Chaos, SrcRandom, P_VOICE + vce::Pitch, .035f);      add (Chaos, SrcNoteRandom, filtp (0, filt::Reso), .3f);
        for (int o = 0; o < kNumOsc; ++o) {
            add (Organic, SrcRandom, oscp (o, osc::Position), .22f);
            add (Movement, SrcLfo2, oscp (o, osc::Position), .3f);
            add (Movement, SrcLfo3, oscp (o, osc::Pan), o == 1 ? -.35f : .3f);
            add (Aggression, 0, oscp (o, osc::Fold), .28f);
            add (Chaos, SrcSampleHold, oscp (o, osc::Position), .45f);
            add (Chaos, SrcNoteRandom, oscp (o, osc::FM), .25f);
        }
        return l;
    }();
    return links;
}

std::string paramTableJson() {
    std::string s = "{\"params\":[";
    char buf[256];
    auto q = [] (const std::string& t) { return "\"" + t + "\""; };
    const auto& t = paramTable();
    for (int i = 0; i < P_COUNT; ++i) {
        const auto& p = t[(size_t) i];
        std::snprintf (buf, sizeof buf, "\"min\":%.7g,\"max\":%.7g,\"def\":%.7g,\"curve\":%d,\"power\":%.3g,\"auto\":%s,\"mod\":%s", (double) p.min, (double) p.max,
                       (double) p.def, (int) p.curve, (double) p.power, p.automatable ? "true" : "false", p.modulatable ? "true" : "false");
        s += (i ? ",{" : "{") + S ("\"id\":") + q (p.id) + ",\"name\":" + q (p.name) + ",\"group\":" + q (p.group) + ",\"unit\":" + q (p.unit) + "," + buf;
        if (! p.choices.empty()) {
            s += ",\"choices\":[";
            for (size_t c = 0; c < p.choices.size(); ++c) s += (c ? "," : "") + q (p.choices[c]);
            s += "]";
        }
        s += "}";
    }
    auto list = [&] (const char* key, const std::vector<S>& v) {
        s += S (",\"") + key + "\":[";
        for (size_t c = 0; c < v.size(); ++c) s += (c ? "," : "") + q (v[c]);
        s += "]";
    };
    s += "]";
    list ("sources", modSourceNames());
    list ("sourceIds", modSourceIds());
    { std::vector<S> c; for (int i = 0; i < (int) tableNames().size(); ++i) c.push_back (tableCategory (i)); list ("tableCategories", c); list ("categories", tableCategories()); }
    list ("fxIds", kFxIds());
    s += ",\"macroLinks\":[";                                // [macro, source (0: the macro itself), destination, amount]
    for (const auto& l : macroLinks()) { std::snprintf (buf, sizeof buf, "%s[%d,%d,%d,%g]", &l == &macroLinks().front() ? "" : ",", l.macro, l.src, l.dst, (double) l.amt); s += buf; }
    return s + "]}";
}

} // namespace singular

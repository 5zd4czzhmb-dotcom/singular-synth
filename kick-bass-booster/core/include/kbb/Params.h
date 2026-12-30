#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace kbb {

/** Index of each parameter. The order may change; the text ids in Params.cpp never do, since projects and automation refer to them. */
enum Param : int {
    K_START, K_END, K_SWEEP, K_CURVE,                               // kick: pitch
    K_ATTACK, K_DECAY, K_SUSTAIN, K_TAIL, K_RELEASE,                // kick: amplitude
    KS_SYNTH, KS_LEVEL, KS_TUNE, KS_START, KS_END, KS_REVERSE, KS_STRETCH, KS_LOWCUT,       // kick: the imported sample, and how much of the synth goes with it
    K_PUNCH, K_CLICK, K_SUB, K_BODY, K_HARM, K_BRIGHT,              // kick: tone
    K_DRIVE, K_SAT, K_CLIP, K_HARD, K_FOLD,                         // kick: distortion
    K_LOWPASS, K_HIGHPASS, K_RES, K_FENV, K_FTIME,                  // kick: filter
    K_WARM, K_AGGR, K_WEIGHT, K_TRANS, K_TEXTURE,                   // kick: character
    KL_SUB, KL_BODY, KL_CLICK, KL_NOISE,                             // kick: its four layers, each can be taken out
    K_SUBLEN, K_SUBPHASE, K_CTYPE, K_CTIME, K_CTONE, K_CDRIVE, K_NTIME, K_METAL,      // kick: the shape of the layers
    K_REVERSE, K_PHASE, K_POLARITY, K_WIDTH, K_LEVEL,                          // kick: output
    B_TYPE, B_WAVE, B_OSC, B_SUB, B_DETUNE, B_FM, B_RATIO, B_TABLE, B_PHASE,        // bass: oscillators
    BS_KEY, BS_START, BS_END, BS_REVERSE, BS_LOOP,                  // bass: the imported sample
    B_ROOT, B_PITCH, B_FINE, B_PENV, B_PTIME, B_GLIDE,                  // bass: pitch
    B_FMODE, B_CUTOFF, B_RES, B_FDRIVE, B_FENV, B_FTIME, B_SLOPE, B_FLFO, B_FSYNC, B_FSHAPE, B_NOTCH, B_NFREQ, B_CIRCUIT, B_COMB, B_CTUNE, B_VOWEL, B_VPOS, B_GRAIN, B_GSIZE, B_GPITCH,            // bass: filter
    B_ATTACK, B_DECAY, B_SUSTAIN, B_RELEASE, B_REVERSE,                      // bass: amplitude
    B_BODY, B_PUNCH, B_BRIGHT, B_WARM, B_AGGR, B_ORGANIC, B_MOVE, B_MRATE,          // bass: character
    B_DRIVE, B_SAT, B_CLIP, B_HARD, B_FOLD, B_CRUSH, B_MULTI,       // bass: distortion
    B_WIDTH, B_PAN, B_MONO, B_DC, B_POLARITY, B_LEVEL,                    // bass: stereo and output
    G_GROOVE, G_SLOT, G_GATE, G_SWING, G_HUMAN,                                               // built-in groove
    G_FILL, D_LEVEL, D_TUNE, D_DECAY, D_DRIVE,                      // fills: how much of them plays, and their drums
    X_FREQ, X_BOOST, X_PHASE,                                       // how kick and bass share the low end
    M_KLOW, M_KMID, M_KFREQ, M_KHIGH, M_KMUTE, M_BLOW, M_BMID, M_BFREQ, M_BHIGH, M_BMUTE, M_DMUTE,       // mix: the channels
    M_LOW, M_MID, M_FREQ, M_HIGH, M_TRANS, M_SAT, M_CLIP, M_LEVEL, M_LIMIT,                              // mix: the master, in the order of the sound
    W_KICK, W_BASS, W_GROOVE, W_ENERGY, W_KMORPH, W_BMORPH,         // the four macros, and how far the kick and the bass are on their way to another sound; see Scene
    P_COUNT
};

enum class Curve { linear, exponential, choice };

struct ParamInfo {
    std::string_view id, group, name, unit;
    float min, max, def;
    Curve curve = Curve::linear;
    std::vector<std::string_view> choices {};
    bool automatable = true;                                        // lists that will grow are not: a new choice would shift old automation clips
};

const std::vector<ParamInfo>& paramTable();
float toReal (int index, float normalised);
float toNormalised (int index, float real);
float sanitise (int index, float real);                             // in range, whole for a choice, default when not a number
std::string formatValue (int index, float real);
int findParam (std::string_view id);                                // -1 when unknown

/** Starting sounds: one kick, one bass and one groove for each Psytrance style. */
struct Starter { std::string_view style, kick, bass; double bpm; std::vector<std::pair<int, float>> values; };
const std::vector<Starter>& starters();
std::vector<float> starterValues (int index);                       // the whole state; parameters the starter does not name take their default

/** The rest of the bank: kicks and basses that stand alone, each on its own note. Settings that are not named take their default. */
struct Sound { std::string_view style, name; int root; std::vector<std::pair<int, float>> values; };
const std::vector<Sound>& kickSounds();
const std::vector<Sound>& bassSounds();
std::vector<float> soundValues (const Sound& sound, bool kick);     // the whole state
std::vector<Starter> pairedStarters (const std::vector<Starter>& first);     // pairs made of these sounds, or of the bass of one of the first twelve; they follow them in starters()
/** Kicks that failed the audit of their pair. Nothing is ever taken out of the bank or changed in it: they stay, marked, and a corrected one is added as name_FIX. */
const std::vector<std::string_view>& keptButReplaced();

std::string describeJson();                                         // parameters, starters and sounds, for the interface

} // namespace kbb

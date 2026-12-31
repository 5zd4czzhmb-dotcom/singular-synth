#pragma once
// Every parameter of VORTEX, once. The plugin, the web version, presets and projects all use this table.
// The text id is what projects and automation refer to: never rename or reuse one. New parameters go at the end of their enum.
#include "Modulation.h"
#include <string>
#include <vector>

namespace vortex {
constexpr int kOps = 6;

namespace op { enum { On, Wave, Ratio, Fine, Phase, Level, Pan, Feedback, Mode, Mod, A, D, S, R, Count }; }

enum Param {
    P_ALGO = kOps * op::Count, P_FM,
    P_SUB, P_SUBWAVE, P_SUBOCT, P_NOISE, P_NOISECOL,
    P_FOLD, P_DRIVE,
    P_FTYPE, P_CUT, P_RES, P_FENV, P_FKEY, P_FA, P_FD, P_FS, P_FR,
    P_PENV, P_PDEC,
    P_PLAY, P_VOICES, P_GLIDE, P_BEND, P_VELAMP, P_VELFM, P_WHEELFM, P_TOUCHCUT,
    P_QUALITY, P_VOLUME,
    // phase 2: sample engine
    P_FMOUT, P_SON, P_SLEVEL, P_SPAN, P_SMODE, P_SROOT, P_STUNE, P_SFINE, P_STRACK, P_SSTART, P_SEND, P_SREV, P_SLOOP, P_SLSTART, P_SLEND, P_SLFADE, P_SA, P_SD, P_SS, P_SR, P_SROUTE,
    // phase 3: mutation engine, macros
    P_MON, P_MMIX, P_MAMT, P_MCHANCE, P_MCHAOS, P_MLEN, P_MRATE, P_MSWING, P_MHUMAN, P_MSMOOTH, P_MLOW, P_MSTART, P_MDECAY, P_MRISE, P_MWIDTH, P_MSHIFT,
    P_MACRO, P_MACRO_LAST = P_MACRO + 7,
    // one long note cut in rhythm and in frequency
    P_MRETRIG, P_MNOTES, P_MRES, P_MSWEEP, P_BLO, P_BHI,
    // phase 4: spectral engine
    P_SPC, P_SPCSIZE, P_SPCMIX, P_SPCFREEZE, P_SPCHOLD, P_SPCBLUR, P_SPCISO, P_SPCFORM, P_SPCSTRETCH, P_SPCSCRAM, P_SPCRATE, P_SPCMOVE, P_SPCDENS,
    // phase 5: effects
    P_FXORDER, P_CRUSH, P_CRUSHMIX, P_CRUSHBITS, P_CRUSHRATE, P_COMB, P_COMBMIX, P_COMBTUNE, P_COMBRING, P_COMBTONE, P_PHAS, P_PHASMIX, P_PHASRATE, P_PHASDEPTH, P_PHASRES,
    P_PUNCH, P_PUNCHAMT, P_PUNCHATT, P_PUNCHREL, P_EQ, P_EQLOW, P_EQMID, P_EQFREQ, P_EQHIGH, P_WIDE, P_WIDTH, P_WIDEMONO,
    P_DLY, P_DLYMIX, P_DLYTIME, P_DLYFB, P_DLYTONE, P_DLYSPREAD, P_DLYDUCK, P_REV, P_REVMIX, P_REVSIZE, P_REVDECAY, P_REVDAMP, P_REVCUT, P_REVPRE, P_REVDUCK,
    // phase 6: LFOs, modulation envelope, depth of each line of the matrix
    P_LFO, P_LFO_LAST = P_LFO + 23, P_MENVA, P_MENVD, P_MENVS, P_MENVR, P_DEPTH, P_DEPTH_LAST = P_DEPTH + 15, P_PITCH,
    // version 0.10: vowels, shape of the envelopes, cleaner crusher and resonator, place of each effect
    P_VOWMIX, P_VOWEL, P_VOWSIZE, P_VOWSHARP, P_VOWENV, P_CURVE, P_CURVE_LAST = P_CURVE + kOps - 1, P_FCURVE, P_PCURVE, P_SCURVE, P_MCURVE, P_CRUSHCLEAN, P_COMBCLEAN, P_PLACE, P_PLACE_LAST = P_PLACE + 7,
    // version 0.11: the kick that follows the bass, the way to a second sound. They belong to the player: a preset does not touch them
    P_KICK, P_KNOTE, P_KLENGTH, P_KDROP, P_KTIME, P_KCLICK, P_KDRIVE, P_KLEVEL, P_KDUCK, P_MORPH,
    // version 0.12: Shred, one long note cut at random while its frequencies move
    P_SHRED, P_SHCUT, P_SHMOVE, P_SHKEEP, P_SHNUMBER, P_SHBARS, P_SHTAKE, P_SHNOTES, P_SHTONE, P_SHTONELEN, P_SHTONESHAPE, P_SHTONETAKE, P_SHFM, P_SHFMLEN, P_SHFMSHAPE, P_SHFMTAKE, P_SHBAND, P_SHBANDLEN, P_SHBANDTAKE, P_SHRED_LAST = P_SHBANDTAKE,
    P_COUNT
};
constexpr int opParam (int o, int field) { return o * op::Count + field; }
constexpr int lfoParam (int l, int field) { return P_LFO + l * 6 + field; }

enum class Curve { Linear, Square, Log, List };     // List: choices, switches and whole numbers
struct ParamInfo {
    std::string id, group, name; float min, max, def; Curve curve; std::string unit; std::vector<std::string> choices;
    bool smoothed() const { return curve != Curve::List; }
};
const std::vector<ParamInfo>& paramTable();
float toReal (int index, float norm);
float toNorm (int index, float real);
float sanitise (int index, float real);              // in range, whole when it must be, never NaN
std::string formatValue (int index, float real);
int findParam (const std::string& id);               // -1: unknown

enum PlayMode { Poly, Mono, Legato };
enum FilterType { FOff, LP12, LP24, BP, HP, Notch };
enum EnvCurve { Exp, Lin, LogCurve, SCurve };           // how a stage of an envelope travels
constexpr bool ofPlayer (int i) { return i >= P_KICK && i <= P_SHRED_LAST; }
constexpr bool ofShred (int i) { return i >= P_SHRED && i <= P_SHRED_LAST; }     // stays from one sound to the next, but a sound saved with it brings its own
constexpr int kShredLengths[] { 3, 4, 5, 6, 7, 8, 9, 11, 12, 13, 16 };          // in sixteenths
enum KickMode { NoKick, OnBeats, OnKeys };
enum SampleMode { Keys, Slices, OneShot };
enum LoopMode { NoLoop, Forward, PingPong };
enum MutationStart { WithSong, WithNote };
enum ModMode { PM, FM, AM, Ring };
enum WaveShape { Sine, Triangle, Saw, Square };

struct Algorithm { const char* name; unsigned char mod[kOps]; unsigned char carriers; };   // mod[i]: bit k set when operator k+1 modulates operator i+1
constexpr int kAlgorithms = 12;
const Algorithm& algorithm (int index);

struct Preset { const char* name; const char* category; std::vector<std::pair<int, float>> values; bool sample = false; int pattern = 0; std::vector<Link> links {}; };   // differences from Init
const std::vector<Preset>& demoPresets();
void presetState (int index, float* values);         // -1 or out of range: Init

std::string describeJson();                          // table, algorithms and presets for the interface
}

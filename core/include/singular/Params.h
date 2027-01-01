// SINGULAR - parameter model shared by the VST3 plugin and the web app.
// Every sound-affecting value lives in one flat array indexed by the offsets below.
// Presets refer to parameters by their string id, never by index.
#pragma once
#include <string>
#include <vector>

namespace singular {

enum class Curve : int { Linear = 0, Log = 1, Power = 2, Choice = 3, Toggle = 4, Integer = 5 };

struct ParamInfo {
    std::string id;       // stable identifier, e.g. "filter1.cutoff"
    std::string name;     // display name
    std::string group;    // UI group, e.g. "FILTER 1"
    std::string unit;     // "Hz", "s", "dB", "%", "st", "ct", ""
    float min = 0, max = 1, def = 0;
    Curve curve = Curve::Linear;
    float power = 1;      // exponent for Curve::Power
    std::vector<std::string> choices;
    bool automatable = true;  // exposed to the host
    bool since3 = false;      // not exposed before version 3: listed after the others, whose place in the host never changes
    bool modulatable = true;  // valid modulation destination
    bool smoothed() const { return curve == Curve::Linear || curve == Curve::Log || curve == Curve::Power; }
};

constexpr int kNumOsc = 3, kNumFilters = 2, kNumEnvs = 4, kNumLfos = 4, kNumFx = 12;
constexpr int kNumMacros = 8, kNumModSlots = 24, kNumSteps = 16, kLfoPoints = 16;

namespace osc { enum { On, Wave, Octave, Semi, Fine, Phase, PhaseRand, Level, Pan, PulseWidth, Unison, Detune, Spread,
                       Shape, ShapeAmt, Fold, TableA, TableB, TableMix, Position, Source, FM, PM, AM, RM, Sync, Ratio, Count }; }
namespace sub { enum { Wave, Octave, Level, Phase, Direct, Count }; }
namespace noise { enum { Type, Level, Tone, Width, Count }; }
namespace filt { enum { On, Type, Cutoff, Reso, Drive, Sat, Key, Env, Mix, Morph, Count }; }
namespace env { enum { Attack, Decay, Sustain, Release, Shape, Count }; }
namespace lfo { enum { Wave, Rate, Sync, Div, Phase, Amount, Retrig, Smooth, Count }; }
namespace vce { enum { Pitch, PitchEnv, Glide, Drift, VelSens, Level, AccentAmt, Count }; }
namespace gen { enum { RndRate, RndSmooth, ShRate, ShSync, ShDiv, ShSmooth, StepDiv, StepSmooth, Count }; }

// ---- offsets of voice-rate parameters
constexpr int P_OSC = 0;
constexpr int P_SUB = P_OSC + kNumOsc * osc::Count;
constexpr int P_NOISE = P_SUB + sub::Count;
constexpr int P_FILTER = P_NOISE + noise::Count;
constexpr int P_ROUTE = P_FILTER + kNumFilters * filt::Count;
constexpr int P_ENV = P_ROUTE + 1;
constexpr int P_LFO = P_ENV + kNumEnvs * env::Count;
constexpr int P_VOICE = P_LFO + kNumLfos * lfo::Count;
constexpr int P_GEN = P_VOICE + vce::Count;
constexpr int P_VOICE_END = P_GEN + gen::Count;

// ---- effects: every effect starts with { On, Mix }
namespace fx {
enum Id { Dist, Sat, Crush, Reverb, Delay, Chorus, Phaser, Flanger, Width, Eq, Comp, Multi };
constexpr int sizes[kNumFx] = { 7, 4, 5, 9, 11, 5, 7, 6, 4, 11, 7, 9 };
constexpr int offset (int id) { int o = 0; for (int i = 0; i < id; ++i) o += sizes[i]; return o; }
constexpr int total = offset (kNumFx);
enum { On, Mix };
namespace dist { enum { Algo = 2, Drive, Tone, Bias, Out }; }
namespace satu { enum { Drive = 2, Warmth }; }
namespace crush { enum { Bits = 2, Rate, Jitter }; }
namespace rev { enum { Size = 2, Decay, Damp, PreDelay, Mod, LowCut, Width }; }
namespace dly { enum { Time = 2, Sync, Div, Offset, Feedback, Tone, LowCut, Mod, PingPong }; }
namespace cho { enum { Rate = 2, Depth, Voices }; }
namespace pha { enum { Rate = 2, Depth, Center, Feedback, Stages }; }
namespace fla { enum { Rate = 2, Depth, Manual, Feedback }; }
namespace wid { enum { Width = 2, MonoBass }; }
namespace eq { enum { LowCut = 2, LowFreq, LowGain, MidFreq, MidGain, MidQ, HighFreq, HighGain, HighCut }; }
namespace cmp { enum { Threshold = 2, Ratio, Attack, Release, Makeup }; }
namespace mul { enum { LowDrive = 2, MidDrive, HighDrive, Split1, Split2, LowGain, HighGain }; }
}

constexpr int P_FX = P_VOICE_END;
constexpr int P_MACRO = P_FX + fx::total;
constexpr int fxp (int id, int field) { return P_FX + fx::offset (id) + field; }

namespace glob { enum { VoiceMode, Voices, BendRange, Volume, Tune, Tone, Limiter, Quality, SeqOn, SeqMode, SeqDiv, SeqLength,
                        SeqSwing, SeqRoot, KickLevel, Count }; }
constexpr int P_GLOB = P_MACRO + kNumMacros;

// ---- structural data (stored in presets, not exposed to host automation)
constexpr int P_ORDER = P_GLOB + glob::Count;
constexpr int P_MOD = P_ORDER + kNumFx;                       // 24 x { src, dst, amt }
constexpr int P_LFOPTS = P_MOD + kNumModSlots * 3;            // 4 x 16 custom shape points
constexpr int P_STEPS = P_LFOPTS + kNumLfos * kLfoPoints;     // step modulator values
namespace seq { enum { On, Pitch, Vel, Gate, Accent, Slide, Time, Count }; }
constexpr int P_SEQ = P_STEPS + kNumSteps;                    // 16 x step

// ---- the three stages after the effect chain (Mutation.h)
constexpr int kWarpCells = 32, kNumTriggers = 6;
namespace psy { enum { On, Character, Intensity, Mix, Motion, Rate, Keep, Count }; }
namespace warp { enum { On, TimeOn, VolumeOn, TimeAmount, VolumeAmount, Length, Mode, Smooth, Loop, LoopStart, LoopEnd, Grid,
                        Time, TimeEnd = Time + kWarpCells, Volume = TimeEnd + kWarpCells, VolumeEnd = Volume + kWarpCells, Count = VolumeEnd + kWarpCells }; }
namespace trig { enum { On, Effect, Every, Custom, Probability, Intensity, Duration, Randomness, Sync, Count };
                 enum { Active = 0, Seed, Slots }; }          // two shared values, then the slots
constexpr int P_PSY = P_SEQ + kNumSteps * seq::Count;
constexpr int P_WARP = P_PSY + psy::Count;
constexpr int P_TRIG = P_WARP + warp::Count;
namespace atmos { enum { On, Character, Intensity, Mix, Movement, Density, Texture, Space, Darkness, Organic, Width, Speed, Harmonic, Granular, Reverb, Depth, Keep, Count }; }   // Atmosphere.h
constexpr int P_ATMOS = P_TRIG + trig::Slots + kNumTriggers * trig::Count;
constexpr int P_STEADY = P_ATMOS + atmos::Count;           // version 3.2: the macros keep the loudness of the sound
constexpr int P_TRIM = P_STEADY + 1;                          // what is left to correct when a macro is at its maximum, measured for each factory sound: dB, one per macro
namespace life { enum { Chance, Wander, Jump, Ratchet, Arp, Span, Cycle, Seed, Count }; }   // version 4: what the sequencer changes by itself from one pass to the next, and the arpeggiator
constexpr int P_LIFE = P_TRIM + kNumMacros;
constexpr int P_COUNT = P_LIFE + life::Count;

constexpr int oscp (int i, int f) { return P_OSC + i * osc::Count + f; }
constexpr int filtp (int i, int f) { return P_FILTER + i * filt::Count + f; }
constexpr int envp (int i, int f) { return P_ENV + i * env::Count + f; }
constexpr int lfop (int i, int f) { return P_LFO + i * lfo::Count + f; }
constexpr int seqp (int s, int f) { return P_SEQ + s * seq::Count + f; }

enum ModSrc { SrcNone, SrcLfo1, SrcLfo2, SrcLfo3, SrcLfo4, SrcEnv1, SrcEnv2, SrcEnv3, SrcEnv4, SrcRandom, SrcSampleHold,
              SrcSteps, SrcVelocity, SrcKey, SrcNoteRandom, SrcAccent, SrcWheel, SrcPressure, SrcBend,
              SrcMacro1, SrcMacro8 = SrcMacro1 + 7, SrcCount };

enum OscWave { WSine, WSaw, WSquare, WTriangle, WPulse, WNoise, WTable };
enum FilterType { FLP12, FLP24, FLP36, FHP12, FHP24, FBP12, FBP24, FNotch, FCombP, FCombN, FFormant, FAcid, FLadder, FTypeCount };

const std::vector<ParamInfo>& paramTable();          // size P_COUNT
int paramIndex (const std::string& id);              // -1 when unknown
const std::vector<std::string>& modSourceNames();
const std::vector<std::string>& modSourceIds();
float toNorm (int index, float real);
float toReal (int index, float norm);
float divisionBeats (int choice);                    // tempo division -> length in quarter notes
void sanitise (float* values);                       // clamps all, repairs an invalid effect order

struct MacroLink { int macro; int src; int dst; float amt; };  // built-in macro wiring
const std::vector<MacroLink>& macroLinks();

std::string paramTableJson();                        // consumed by the web interface and by the preset builder

} // namespace singular

#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace kbb {

/** Index of each parameter. The order may change; the text ids in Params.cpp never do, since projects and automation refer to them. */
enum Param : int {
    K_START, K_END, K_SWEEP, K_CURVE,                               // kick: pitch
    K_ATTACK, K_DECAY, K_SUSTAIN, K_TAIL, K_RELEASE,                // kick: amplitude
    K_PUNCH, K_CLICK, K_SUB, K_DRIVE, K_LOWPASS, K_PHASE, K_LEVEL,         // kick: tone and output
    B_WAVE, B_SUB, B_FM, B_RATIO, B_PHASE,                          // bass: oscillators
    B_ROOT, B_PITCH, B_FINE, B_PENV, B_PTIME,                       // bass: pitch
    B_CUTOFF, B_RES, B_FDRIVE, B_FENV, B_FTIME,                               // bass: filter
    B_ATTACK, B_DECAY, B_SUSTAIN, B_RELEASE, B_DRIVE, B_LEVEL,      // bass: amplitude and output
    G_GROOVE, G_GATE,                                               // built-in groove
    X_FREQ, X_BOOST, X_PHASE,                                       // how kick and bass share the low end
    M_LEVEL, M_LIMIT,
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

std::string describeJson();                                         // parameters and starters, for the interface

} // namespace kbb

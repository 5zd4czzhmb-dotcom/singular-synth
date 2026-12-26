#pragma once
// The free modulation matrix: four LFOs, an envelope and what the player does, each able to move any knob.
#include <array>
#include <cstdint>

namespace vortex {
constexpr int kLfos = 4, kLinks = 16;
namespace lfo { enum { Shape, Speed, Rate, Start, Phase, Rise, Count }; }
enum LfoShape { LSine, LTriangle, LRampUp, LRampDown, LSquare, LSteps, LDrift };

/** What can move a knob. Saved by text id: add at the end. LFOs, bend, key and random go from -1 to 1, the others from 0 to 1. */
enum Source : std::int8_t { NoSource, Lfo1, Lfo2, Lfo3, Lfo4, ModEnv, FromVelocity, FromWheel, FromTouch, FromBend, FromKey, FromRandom, kSources };
struct SourceInfo { const char *id, *name; };
const SourceInfo& sourceInfo (int);
int findSource (const char* id);                             // 0: unknown

/** One line of the matrix; its depth is a parameter (P_DEPTH + line), so it can be automated. `via` scales the depth by a second source. */
struct Link { std::int8_t source = NoSource, via = NoSource; std::int16_t param = -1; bool on() const { return source != NoSource && param >= 0; } bool operator== (const Link&) const = default; };
bool linkable (int param);
Link cleanLink (int source, int param, int via);
double lfoBeats (int speed);                                 // length of a turn in quarter notes; 0: in hertz
float lfoShape (int shape, double turns, std::uint32_t seed);
}

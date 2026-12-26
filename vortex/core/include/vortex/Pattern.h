#pragma once
// What a patch holds besides its parameters: the steps of the glitch sequencer and what each macro moves.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace vortex {
constexpr int kSteps = 128, kStepFields = 7, kMacros = 8, kRoutes = 64;     // eight places for each macro

/** What a step does to the sound. The numbers are saved in projects: never change one, add at the end. */
enum Action { Thru, Stutter, Roll, Reverse, TapeStop, Scratch, MicroLoop, Grains, Shuffle, Shift, kActions };
struct ActionInfo { const char *id, *name, *amount; };                      // amount: what the amount of the step means
const ActionInfo& actionInfo (int);

struct Step {
    std::int8_t action = Thru, volume = 100, pitch = 0, pan = 0, chance = 100, amount = 50, gate = 100, spare = 0;    // percent, except pitch in semitones; pan from -100 to 100
    bool plain() const { return action == Thru && volume == 100 && pitch == 0 && pan == 0 && gate == 100; }
    bool operator== (const Step&) const = default;
};
Step cleanStep (const int* fields);                                         // kStepFields values in the order above, put in range
void stepFields (const Step&, int* out);

struct Route { std::int32_t param = -1; float depth = 0; bool operator== (const Route&) const = default; };     // depth: how far the macro, fully open, moves the knob (1: its whole travel)
bool routable (int param);
Route cleanRoute (int param, float depth);
const std::array<Route, kRoutes>& defaultRoutes();                         // [macro * 8 + place]

struct Pattern { const char* name; int length, rate; std::array<Step, kSteps> steps; };     // length: 16 << n; rate: a choice of P_MRATE
const std::vector<Pattern>& patterns();                                     // the first one leaves the sound alone
}

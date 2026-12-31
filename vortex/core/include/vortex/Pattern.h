#pragma once
// What a patch holds besides its parameters: the steps of the glitch sequencer and what each macro moves.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace vortex {
constexpr int kSteps = 128, kStepFields = 10, kMacros = 8, kRoutes = 64, kShredSlices = 128;     // eight places for each macro

/** What a step does to the sound. The numbers are saved in projects: never change one, add at the end. */
enum Action { Thru, Stutter, Roll, Reverse, TapeStop, Scratch, MicroLoop, Grains, Shuffle, Shift, kActions };
struct ActionInfo { const char *id, *name, *amount; };                      // amount: what the amount of the step means
const ActionInfo& actionInfo (int);

/** Which frequencies a step touches; the others go through untouched. Saved as numbers. */
enum Band { AllBands, LowBand, MidBand, HighBand, LowMid, MidHigh, LowHigh, kBands };
struct Step {
    std::int8_t action = Thru, volume = 100, pitch = 0, pan = 0, chance = 100, amount = 50, gate = 100, tone = 0, fm = 0, band = AllBands;    // percent, except pitch in semitones; pan, tone (low-pass, high-pass) and fm from -100 to 100
    bool plain() const { return action == Thru && volume == 100 && pitch == 0 && pan == 0 && gate == 100 && tone == 0; }     // fm is played by the voices, and a band alone changes nothing
    bool operator== (const Step&) const = default;
};
Step cleanStep (const int* fields, int count = kStepFields);                // values in the order above, put in range; the missing ones take their default
void stepFields (const Step&, int* out);

struct Route { std::int32_t param = -1; float depth = 0; bool operator== (const Route&) const = default; };     // depth: how far the macro, fully open, moves the knob (1: its whole travel)
bool routable (int param);
Route cleanRoute (int param, float depth);
const std::array<Route, kRoutes>& defaultRoutes();                         // [macro * 8 + place]

struct Pattern { const char* name; int length, rate; std::array<Step, kSteps> steps; bool held = false; };     // length: 16 << n; rate: a choice of P_MRATE; held: made for one long note, each step plays it again
const std::vector<Pattern>& patterns();                                     // the first one leaves the sound alone
}

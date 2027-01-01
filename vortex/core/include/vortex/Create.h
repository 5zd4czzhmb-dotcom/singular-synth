#pragma once
// Generate and Mutate: whole sounds made by rule, then listened to by a private engine before they are handed over.
// Never called from the audio thread. The same seed and the same request always give the same sound.
#include "Engine.h"
#include "Phrase.h"
#include <bitset>

namespace vortex {
/** Everything a sound is made of, except the imported audio. */
struct Patch {
    std::array<float, P_COUNT> values {}; std::array<Step, kSteps> steps {}; std::array<Route, kRoutes> routes {}; std::array<Link, kLinks> links {};
    static Patch init();
    static Patch preset (int index);
    static constexpr int kFloats = P_COUNT + kSteps * kStepFields + kRoutes * 2 + kLinks * 3;      // as one list of numbers, for the interface
    void write (float* out) const;
    static Patch read (const float* in);
};

/** The parts of a sound that can be locked. */
enum Area { AreaFm, AreaTone, AreaSample, AreaGlitch, AreaSpectral, AreaFx, AreaMove, AreaMacros, kAreas, NoArea = kAreas };      // NoArea: belongs to the player, never touched
const char* areaName (int);
int areaOf (int param);
struct Locks {
    unsigned areas = 0; std::bitset<P_COUNT> params;
    bool holds (int param) const { const int a = areaOf (param); return a == NoArea ? param != P_VOLUME || params[(size_t) param] : (areas >> a & 1) || params[(size_t) param]; }
};

struct Recipe { const char *name, *family; };                  // family: where the sound goes in the library
constexpr int kRecipes = 12; const Recipe& recipe (int);
struct Character { const char* name; };                        // which way a mutation pulls
constexpr int kCharacters = 7; const Character& character (int);
struct Change { float amount = .35f; int character = 0; float speed = 0, complexity = .4f, density = .5f; };      // speed: -1 slower, 1 faster; the others from 0 to 1

/** What a sound does when it plays a short riff at 190 BPM (or one long note, when its pattern is made for that). Levels in dB, as they would be at volume 0. */
struct BassMap;
struct Heard { float rms = -120, peak = -120, attack = 0, tail = -120, centre = 0, air = 0, empty = 1, move = 0, low = 0, tuned = 1; bool finite = true; };      // low, tuned: only when a bass is given; its share under 140 Hz, and the share of its middle that falls on notes of the scale

// ---- resampling: the sound plays its phrase, is recorded, and comes back as slices ready to be cut again
struct Recording { std::vector<float> left, right; double rate = 48000; float gain = 1; };      // gain: what was applied so that it fits
constexpr int kRecordBars = 4;                                 // longer phrases are recorded up to there
/** One turn of the phrase, taken on its second pass so that the tails join. The kick stays out of it. Not for the audio thread. */
Recording record (const Patch&, const MorphSound*, const SampleRef*, const Phrase&, double bpm, double rate);
/** The sound that plays a recording as it is: one slice a key from `root`, everything else at rest. The macros and the kick stay. */
Patch replay (const Patch& before, float gain, int root);
/** The sound found between two others by the Morph knob, on its own. */
Patch blend (const Patch&, const MorphSound&, float amount);
/** The keys that play the slices of a recording in their order, one a sixteenth. */
Phrase inOrder (int bars, int root);

class Creator {
public:
    /** The sample is the one the sound will play with; null: none was imported, the demo sample stands in. */
    Patch generate (const Patch& now, int recipe, std::uint32_t seed, const Locks& = {}, const SampleRef* = nullptr, const BassMap* = nullptr);
    Patch mutate (const Patch& now, const Change&, std::uint32_t seed, const Locks& = {}, bool bass = false, const SampleRef* = nullptr);
    Heard listen (const Patch&, bool bass, const SampleRef* = nullptr, const BassMap* = nullptr);
private:
    std::unique_ptr<Engine> engine; std::unique_ptr<SampleRef> demo; std::vector<float> l, r;
};
}

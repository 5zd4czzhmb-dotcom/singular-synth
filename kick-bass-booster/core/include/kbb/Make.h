#pragma once
#include "Smart.h"

namespace kbb {

/** Makes new kicks and basses. Two sounds of the bank that fit the style are crossed, group by group, moved inside what the style does, then tuned, balanced and put in phase with the other half; each is heard, and only the best are shown. Not for the audio thread. */
struct Make {
    struct Wish {
        std::string style; bool kick = true, bass = true;                // what may change
        bool near = false, wild = false;                                 // near: variations of the sound that is there; wild: across all styles, and further
        float intensity = 0, complexity = 0, aggression = 0, organic = 0, clean = 0, variation = .4f;       // -1 to 1, variation from 0 to 1
        int type = -1;                                                   // of bass; -1: any
        unsigned seed = 1; int count = 4;
        bool alone = false;                                              // the other half is not there: a typical one of the style, on the same note, stands in for it while the new sounds are heard
    };
    struct Result { std::string name[2], from; std::vector<std::pair<int, float>> values; Hearing::Score score; };      // name: of the kick, of the bass; empty when it did not change
    static std::vector<Result> of (const float* params, double bpm, const Wish&, SamplePtr kickSample = {}, SamplePtr bassSample = {}, std::function<bool()> going = {});
    static std::string json (const std::vector<Result>&);
};

} // namespace kbb

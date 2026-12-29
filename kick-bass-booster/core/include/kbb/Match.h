#pragma once
#include "Engine.h"
#include <string>

namespace kbb {

/** Listens to a kick and a bass together and says what could make them fit better. It only measures and proposes: nothing here changes a sound. Not for the audio thread. */
struct Match {
    static constexpr int kBands = 96;                                   // of the spectra: 20 Hz to 20 kHz in equal musical steps
    /** One beat of the groove (Rolling when it is Off), without swing, fills and master settings. Levels in dB. */
    struct Measure {
        float kickHz = 0, bassHz = 0;                                   // what the kick ends on, measured; the note the bass plays. 0: the kick has no pitch
        float apart = 0;                                                // semitones from the kick up to the nearest octave of the bass note, -6 to 6
        float kickPeak = 0, bassPeak = 0, kickRms = 0, bassRms = 0, kickLow = 0, bassLow = 0;       // Low: RMS under 150 Hz
        float kickLeft = 0, bassLeft = 0;                               // low end still sounding when the other one starts, against its own loudest moment
        float shared = 0;                                               // how much of the low end of the bass is played over the kick, 0 to 1
        float together = 0;                                             // while both sound: low end of the sum against the two apart. Above 0 they add up, below they cancel
        float kickTop = 0, bassTop = 0;                                 // loudest moment above 2 kHz
        float peak = 0;                                                 // of both, after the master volume and before the limiter
    };
    static Measure measure (const float* params, double bpm, SamplePtr kickSample = {}, SamplePtr bassSample = {});

    /** One proposal, already tried: `before` and `after` are what was measured without and with it. */
    struct Advice { const char* id; std::vector<std::pair<int, float>> values; float before = 0, after = 0; };
    Measure now; std::vector<Advice> advice; std::array<float, kBands> kick {}, bass {};            // the spectra, dB, on the same scale
    static Match of (const float* params, double bpm, SamplePtr kickSample = {}, SamplePtr bassSample = {});
    std::string json() const;
};

} // namespace kbb

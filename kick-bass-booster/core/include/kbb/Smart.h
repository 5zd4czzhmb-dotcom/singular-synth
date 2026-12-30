#pragma once
#include "Engine.h"
#include "Style.h"
#include <functional>
#include <string>

namespace kbb {

/** Listens to the loop as it is played: the kick alone, the bass alone, and both. Only measures. Not for the audio thread. */
struct Hearing {
    static constexpr int kBands = 96;                                    // of the spectra: 20 Hz to 20 kHz in equal musical steps
    /** One of the two sounds over the whole loop. Levels in dB. */
    struct Voice {
        float peak = -120, rms = -120, crest = 0, hz = 0, low = -120, top = -120, length = 0;      // hz: the note it settles on, 0 when it has none; low: RMS under 150 Hz; top: loudest moment over 2 kHz; length: ms until it is 30 dB down
        float rumble = -120, air = -120, side = -120, lowSide = -120;     // against the whole sound: what is under its note where nobody hears a pitch, what is over 1 kHz, what the sides hold, what they hold under 120 Hz
        float ringHz = 0, ring = 0;                                      // the frequency that stands out most from its surroundings, and by how many dB
        std::array<float, kBands> bands {};
    };
    Voice kick, bass; float peak = -120, rms = -120; std::array<float, kBands> bands {};      // both, through the master, before the limiter
    float apart = 0;                                                     // semitones from the kick up to the nearest octave of the note the bass plays, -6 to 6
    float lead = 0, attack = 0;                                          // the kick over the bass: average level; loudest moment over 2 kHz
    float shared = 0, together = 0;                                      // how much of the low end of the bass is played over the kick; what the two make of it there, against the two apart: above 0 they add up, below they cancel
    float bassLeft = -60;                                                // what is left of the low end of the bass when a kick lands, against its loudest moment: the worst one
    float mud = -120;                                                    // energy from 180 to 450 Hz against the whole
    float uneven = 0;                                                    // how far the low end of the bass notes lies apart, from the quietest to the loudest, dB
    /** Something that happens at one place of the loop only. */
    struct Moment { enum Kind { overlap, cancel, tail, loud, weak, clash } kind; int at; float amount; int pitch = 0; };      // at: ticks. overlap: 0 to 1; cancel, tail, loud, weak: dB; clash: semitones between this bass note and the kick it is played over
    std::vector<Moment> moments;
    std::vector<std::array<float, 3>> timeline; int cell = 60;           // low end of the kick, the bass and both, dB, for each `cell` ticks of the loop
    std::vector<std::array<float, 2>> pitch;                             // of the kick, measured on its first hit: ms, Hz
    int bars = 1;

    static Hearing of (const float* params, double bpm, PatternPtr = {}, SamplePtr kickSample = {}, SamplePtr bassSample = {});
    /** How well the two go together for a style, 0 to 100, and why: each part from 0 to 1. */
    struct Score { float total = 0; enum Part { tune, room, phase, balance, punch, tone, kParts }; std::array<float, kParts> parts {}; };
    Score score (const Style&) const;
};

/** Smart Mix: finds what could be better in a loop, tries corrections with the real engine and keeps those that measure better without spoiling anything else. It proposes; the interface applies. */
struct Smart {
    /** One correction, already heard: `before` and `after` are the figure it is about, `gain` what it adds to the score. They build on one another in this order. */
    struct Change { int param; float from, to; };
    struct Fix { const char* id; std::vector<Change> values; float before = 0, after = 0, gain = 0; int at = -1; };
    Hearing was, now; std::vector<Fix> fixes; Hearing::Score before, after;
    /** `going`: asked between two steps; false gives up. */
    static Smart of (const float* params, double bpm, const Style&, PatternPtr = {}, SamplePtr kickSample = {}, SamplePtr bassSample = {}, std::function<bool()> going = {});
    std::string json() const;
};
std::string toJson (const Hearing&, const Style&);

/** Scores a list of kicks or basses next to the other half of the sound that is there. */
std::vector<Hearing::Score> scoreAgainst (const float* params, bool kicks, const std::vector<std::vector<std::pair<int, float>>>& sounds, double bpm, const Style&);

} // namespace kbb

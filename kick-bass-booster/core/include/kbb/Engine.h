#pragma once
#include "Bass.h"
#include "Drum.h"
#include "Pattern.h"
#include "Kick.h"
#include "Params.h"
#include "Sample.h"
#include "Scene.h"
#include <array>
#include <atomic>
#include <memory>

namespace kbb {

/** The whole instrument. After prepare(), nothing here allocates, locks or touches a file: every call may come from the audio thread. */
class Engine {
public:
    static constexpr int kKickFrom = 60;                                // keys from this one play the kick (60: at its own pitch), keys below play the bass
    static int latency (double sampleRate);                             // samples

    Engine(); ~Engine();
    void prepare (double sampleRate);
    void setParam (int index, float real);
    void loadState (const float* values);                               // P_COUNT values
    float param (int index) const;

    /** One half of the instrument alone, for the plugins that are only a kick or only a bass: 0 the kick and its drums, 1 the bass, -1 both. Every key then plays that half; what the loop has for the other one is left out. Before prepare(). */
    void only (int lane);

    void noteOn (int note, float velocity);
    void noteOff (int note);
    void bend (float semitones);
    void releaseAll();
    void panic();                                                       // silence at once

    /** Before each render: the host's clock at the first sample. */
    void transport (double bpm, double quarters, bool playing);
    /** Plays the groove while the host is stopped. */
    void preview (bool on);
    /** The imported sounds. From any thread but the audio one; what is no longer heard is freed here, at a later call. */
    enum Slot { kickSample, bassSample };
    void setSample (Slot, SamplePtr);
    /** The loop to play instead of the basic one that `g_groove` names; null goes back to it. Same threads. There are four, `g_slot` says which one plays. With `g_groove` at Off nothing plays. */
    static constexpr int kSlots = 4;
    void setPattern (PatternPtr, int slot = 0);
    /** The macros and morphs; null: the standard ones. Same threads. */
    void setScene (ScenePtr);
    void mute (bool kick, bool bass, bool drums);                                    // for exports: takes a sound out of the mix, whatever its volume; before prepare()
    bool previewing() const;

    void render (float* left, float* right, int samples);

    enum Meter { kickPeak, bassPeak, outPeak, limiting, position, rolling, leftPeak, rightPeak, hottest, kickRms, bassRms, outRms, kMeters };     // peaks since the last read; limiting: how much is taken away, 0 to 1; position in quarter notes, -1 when stopped; hottest: the output before its last safety, above 1 it clips; Rms: over about a third of a second
    void meters (float* out);                                           // any one thread
    void recent (float* out, int samples) const;                        // the last samples of the output, left and right averaged, for the analyser; any thread
    static constexpr int kRecent = 16384;

private:
    struct Impl; std::unique_ptr<Impl> impl;
};

/** What the interface draws: the sound itself, computed by the same voices. Not for the audio thread. */
struct Preview {
    static constexpr int kPoints = 1024, kBands = 160;
    std::array<float, kPoints> wave {}, pitch {}, amp {};               // pitch in Hz for the kick, filter cutoff in Hz for the bass
    std::array<float, kBands> spectrum {};                              // dB, 20 Hz to 20 kHz in equal musical steps, loudest at 0
    float seconds = 0, strongest = 0;                                   // strongest partial, Hz
};
/** The loop as audio, exactly as long as its bars at this tempo, and seamless: what rings over the end is heard at the start. `both` leaves the drums out. Not for the audio thread. */
struct Export { enum What { kick, bass, both, full }; std::vector<float> left, right; };
Export renderLoop (const float* params, double bpm, double sampleRate, Export::What, PatternPtr, SamplePtr kickSample, SamplePtr bassSample, int lane = -1);      // lane: see Engine::only. params: as heard, macros and morphs already applied

Preview previewKick (const float* params, SamplePtr = {});
Preview previewBass (const float* params, double bpm, SamplePtr = {});

} // namespace kbb

#pragma once
#include <juce_events/juce_events.h>
#include <vortex/Bass.h>
#include <vortex/Create.h>
#include "SampleStore.h"
#include <functional>
#include <optional>

/** Runs Generate and Mutate beside the interface: neither the audio thread nor the window waits. One request at a time. */
class SoundMaker {
public:
    ~SoundMaker() { pool.removeAllJobs (true, 20000); }
    /** `request` is the message of web/create.js. `done` is called on the message thread with the new sound as one list of numbers. */
    void start (const juce::var& request, const vortex::Patch& now, vortex::SampleRef sample, std::function<void (juce::var)> done, vortex::BassMap bass = {});      // an unknown bass: as without
    /** Listens to a bass or a song: the map as text, or nothing. A file, or 16-bit samples from the interface. bpm: of the project. */
    void hear (const juce::File&, double bpm, std::function<void (juce::String)> done); void hear (juce::MemoryBlock samples, double rate, double bpm, std::function<void (juce::String)> done);
    /** Records the sound playing its phrase, puts the audio in the store, and gives { patch, bars, notes, key }. */
    struct Take { vortex::Patch patch; std::optional<vortex::MorphSound> second; vortex::SampleRef sample; vortex::Phrase phrase; double bpm = 190, rate = 48000; juce::String name; };
    void record (Take, SampleStore&, std::function<void (juce::var)> done);
    static juce::var notes (const vortex::Phrase&);
    static vortex::Patch make (vortex::Creator&, const juce::var& request, const vortex::Patch& now, const vortex::SampleRef&, const vortex::BassMap* = nullptr);
    static juce::var pack (const vortex::Patch&);
private:
    vortex::Creator creator; std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withThreadName ("VORTEX maker").withNumberOfThreads (1) };
};

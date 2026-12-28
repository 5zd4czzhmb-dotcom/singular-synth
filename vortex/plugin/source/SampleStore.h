#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <vortex/Engine.h>
#include <atomic>

/** Holds the imported sample outside the audio thread: decodes files in the background, keeps the audio for the project, hands it to the engine. */
class SampleStore {
public:
    static constexpr double kMaxSeconds = 60;
    SampleStore(); ~SampleStore();
    // ---- message thread
    void loadFile (const juce::File&);
    void loadMemory (juce::MemoryBlock, const juce::String& name);          // a file dropped on the interface
    void loadDemo(); void clear();
    int loadTake (std::shared_ptr<const vortex::SampleData>, std::vector<int> slices, const juce::String& name);      // a recording of Resample, from its own thread; returns its key
    bool goBack (int key);                                                  // to one of the last samples: Revert
    void setSlices (std::vector<int>);
    void detect (float sensitivity);
    juce::var describe() const;                                             // name, length, slices, overview of the waveform
    juce::var peaks (double from, double to, int columns) const;
    juce::var toVar() const; void fromVar (const juce::var&);               // any thread but the audio one
    vortex::SampleRef current() const { const juce::ScopedLock l (lock); return { entry.data, entry.slices }; }
    bool takeChanged() { return changed.exchange (false); }
    juce::String takeError();
    bool busy() const { return pool.getNumJobs() > 0; }
    // ---- audio thread
    void service (vortex::Engine&);
    void release (vortex::Engine&);                                         // when no audio runs any more
private:
    struct Entry { std::shared_ptr<const vortex::SampleData> data; std::vector<int> slices; juce::String name; juce::String packed; bool cut = false; int key = 0; };
    void decode (std::unique_ptr<juce::InputStream>, const juce::String& name); void install (Entry); void fail (const juce::String&);
    static juce::String pack (const vortex::SampleData&); juce::var overview (const vortex::SampleData&, double, double, int) const;
    juce::AudioFormatManager formats; mutable juce::CriticalSection lock; Entry entry; std::vector<Entry> kept; int keys = 0; juce::String error; std::atomic<bool> changed { false };
    std::atomic<const vortex::SampleRef*> incoming { nullptr }, retired { nullptr }; std::atomic<bool> hasIncoming { false };
    juce::SpinLock sliceLock; std::vector<int> stagedSlices; bool slicesReady = false;
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withThreadName ("VORTEX import").withNumberOfThreads (1) };
};

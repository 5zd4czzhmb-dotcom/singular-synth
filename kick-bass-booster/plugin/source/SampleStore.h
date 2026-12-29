#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <kbb/Engine.h>
#include <atomic>

/** The imported sounds outside the audio thread: decodes files in the background, keeps them for the project, hands them to the engine. */
class SampleStore {
public:
    explicit SampleStore (kbb::Engine&); ~SampleStore();
    // ---- any thread but the audio one
    void loadFile (int slot, const juce::File&);
    void loadMemory (int slot, juce::MemoryBlock, const juce::String& name);        // a file dropped on the interface
    void clear (int slot);
    kbb::SamplePtr current (int slot) const { const juce::ScopedLock l (lock); return entries[slot].data; }
    juce::var describe (int slot) const;                                            // name, seconds, key; void when empty
    int takeImported() { return imported.exchange (0); }                            // bit n: slot n has a sound that the user just brought in
    juce::String takeError();
    juce::var toVar() const; void fromVar (const juce::var&);                       // project: FLAC, 24 bits, as text
    /** One sound as text, from a project or a preset: installs it, or removes what was there. No parameter follows. */
    void put (int slot, const juce::var&);
    void audition (int slot, const juce::var&);                                      // heard, but not kept; until endAudition()
    void endAudition();
    bool busy() const { return pool.getNumJobs() > 0; }
private:
    struct Entry { kbb::SamplePtr data; juce::String name, packed; int key = 36; };
    void decode (int slot, std::unique_ptr<juce::InputStream>, const juce::String& name); void install (int slot, Entry); void fail (const juce::String&);
    kbb::SamplePtr read (std::unique_ptr<juce::InputStream>); static juce::String pack (const kbb::Sample&);
    kbb::Engine& engine; juce::AudioFormatManager formats; mutable juce::CriticalSection lock; Entry entries[2]; juce::String error; std::atomic<int> imported { 0 };
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withThreadName ("KBB import").withNumberOfThreads (1) };
};

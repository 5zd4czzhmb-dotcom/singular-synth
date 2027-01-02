#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Part.h"
#include "SampleStore.h"
#include <atomic>
#include <bitset>

class HostParam;

/** Connects the engine to the host: MIDI, transport, automation, project recall. The values live in `real`, in real units; any thread may write them. */
class KbbProcessor final : public juce::AudioProcessor {
public:
    KbbProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override { jassertfalse; }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return KBB_NAME; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return getName(); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    kbb::Engine engine;                                        // first: the samples hand their sounds to it
public:
    // ---- message thread, used by the editor
    using Values = std::array<float, kbb::P_COUNT>;
    float value (int i) const { return real[(size_t) i].load (std::memory_order_relaxed); }
    /** The knobs, then the macros and morphs: what is heard when nothing in the loop moves. */
    Values heard() const { auto v = values(); const juce::ScopedLock l (nameLock); (scene ? *scene : kbb::Scene::standard()).apply (v.data()); return v; }
    Values values() const { Values v; for (int i = 0; i < kbb::P_COUNT; ++i) v[(size_t) i] = value (i); return v; }
    void editParam (int index, float real);                    // a knob moved in the interface
    void endGestures();
    void load (const Values&);                                 // a whole sound: the host is told about every value that changes
    void playNote (int note, float velocity);                  // velocity 0: note off
    void play (bool on) { engine.preview (on); }
    bool playing() const { return engine.previewing(); }
    const juce::AudioProcessorParameter* hostParameter (int i) const;   // nothing for what belongs to the other half
    static bool owns (int i) { return part::owns (kbb::paramTable()[(size_t) i].id); }
    std::vector<int> takeChangesForUi();
    bool takeFullRefresh() { return fullRefresh.exchange (false); }
    juce::var names() const { const juce::ScopedLock l (nameLock); return soundNames; }
    void setNames (const juce::var& v) { const juce::ScopedLock l (nameLock); soundNames = v; }
    void meters (float* out) { engine.meters (out); }
    void recent (float* out, int n) const { engine.recent (out, n); }
    double tempo() const { return bpm.load (std::memory_order_relaxed); }
    juce::var pattern (int slot) const { const juce::ScopedLock l (nameLock); return loops[(size_t) slot]; }          // a flat list of numbers, see Pattern::read; void: the basic loop
    juce::var sceneNumbers() const { const juce::ScopedLock l (nameLock); return sceneList; }                          // see Scene::read; void: the standard one
    void setScene (const juce::var&);
    void setPattern (int slot, const juce::var&);
    void tryPattern (int slot, const juce::var&);              // heard but not kept, until endAudition()
    /** Plays another sound in place of the project's, which does not change: nothing is told to the host, nothing is saved. */
    void audition (const Values&);
    void endAudition();
    bool auditioning() const { return trying.load (std::memory_order_relaxed); }
    bool exportLoop (const juce::File&, int what, double tempo, double sampleRate) const;     // WAV, 24 bits
    kbb::PatternPtr patternForExport() const { const juce::ScopedLock l (nameLock); return played[(size_t) value (kbb::G_SLOT)]; }
    SampleStore samples { engine };
    int editorWidth = 0;                                       // 0: never opened

private:
    friend class HostParam;
    void hostSetParam (int index, float real);                 // any thread
    void store (int i, float v) { real[(size_t) i].store (v, std::memory_order_relaxed); }

    std::array<std::atomic<float>, kbb::P_COUNT> real; std::atomic<double> bpm { 145 };
    static constexpr int kWords = (kbb::P_COUNT + 31) / 32; using Flags = std::array<std::atomic<juce::uint32>, kWords>;
    static void mark (Flags& f, int i) { f[(size_t) (i >> 5)].fetch_or (1u << (i & 31), std::memory_order_release); }
    template <typename F> static void take (Flags& f, F&& use) { for (int w = 0; w < kWords; ++w) if (const auto bits = f[(size_t) w].exchange (0, std::memory_order_acquire)) for (int b = 0; b < 32; ++b) if (bits >> b & 1) use (w * 32 + b); }
    std::array<std::atomic<float>, kbb::P_COUNT> tried {}; std::atomic<bool> trying { false }, triedChanged { false };
    Flags audioDirty {}, uiDirty {}; Values quiet {};              // what the parameters of the other half stay at: nothing plays them
    std::array<HostParam*, kbb::P_COUNT> hostParams {}; std::bitset<kbb::P_COUNT> inGesture;
    struct Key { int note; float velocity; }; juce::AbstractFifo keyFifo { 128 }; std::array<Key, 128> keys {};
    juce::CriticalSection nameLock; juce::var soundNames; std::array<juce::var, kbb::Engine::kSlots> loops; std::array<kbb::PatternPtr, kbb::Engine::kSlots> played; juce::var sceneList; kbb::ScenePtr scene; std::atomic<bool> fullRefresh { false };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KbbProcessor)
};

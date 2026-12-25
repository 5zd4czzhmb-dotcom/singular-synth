#pragma once
#include "PresetFormat.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <singular/Engine.h>
#include <atomic>
#include <bitset>

class HostParam;

class SingularProcessor final : public juce::AudioProcessor {
public:
    SingularProcessor();
    ~SingularProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override { jassertfalse; }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SINGULAR"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "SINGULAR"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- message thread, used by the editor
    void editParam (int index, float real);                    // a control moved in the interface
    void endGestures();
    void loadPreset (const PresetState&, bool tellHost);
    void setUserTable (int slot, UserTableData);
    void setInfo (const PresetInfo&);
    PresetState snapshot() const;
    void event (const juce::var&);                             // notes, wheels, preview, panic from the on-screen keyboard
    void setLocalPlay (bool p, double bpm) { localPlay = p; localBpm = bpm; }
    float value (int i) const { return real[(size_t) i].load (std::memory_order_relaxed); }
    std::vector<int> takeChangesForUi();
    const juce::AudioProcessorParameter* hostParameter (int index) const;     // null when the host does not see it
    bool takeFullRefresh() { return fullRefresh.exchange (false); }
    void collectTables();

    const singular::Engine& audioEngine() const { return engine; }
    std::atomic<double> hostBpm { 0 }; std::atomic<bool> hostPlaying { false }, localPlay { false };
    int editorWidth = 0, editorHeight = 0;               // 0: never opened

private:
    /** Automating a table number can ask for a wavetable that was never built: this thread builds it, so that the audio thread never waits. */
    struct Loader final : juce::Thread { explicit Loader (SingularProcessor& o) : Thread ("SINGULAR tables"), owner (o) {} void run() override; SingularProcessor& owner; } loader { *this };
    void buildTables(); std::atomic<bool> tableWanted { false };
    friend class HostParam;
    void hostSetParam (int index, float real);                 // any thread
    void queueTable (int slot, const UserTableData&);

    singular::Engine engine;
    std::array<std::atomic<float>, singular::P_COUNT> real;
    static constexpr int kWords = (singular::P_COUNT + 31) / 32;
    std::array<std::atomic<juce::uint32>, kWords> audioDirty {}, uiDirty {};
    std::array<HostParam*, singular::P_COUNT> hostParams {};
    std::bitset<singular::P_COUNT> inGesture;

    juce::SpinLock stagingLock; std::array<float, singular::P_COUNT> staging {}; bool stagingReady = false;   // preset waiting for the audio thread

    struct TableMove { int slot; const singular::Wavetable* table; };
    static constexpr int kMoves = 32;
    juce::AbstractFifo inFifo { kMoves }, outFifo { kMoves }; std::array<TableMove, kMoves> inMoves {}, outMoves {};

    struct UiEvent { char type; int note; float value; bool flag; };
    juce::AbstractFifo eventFifo { 256 }; std::array<UiEvent, 256> events {};

    juce::CriticalSection infoLock; PresetInfo info; std::array<UserTableData, kUserTables> tables;
    std::atomic<bool> fullRefresh { false };
    std::atomic<double> localBpm { 148 }; double localBeats = 0, sampleRate = 44100;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SingularProcessor)
};

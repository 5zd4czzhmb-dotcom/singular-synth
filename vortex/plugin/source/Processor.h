#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "SampleStore.h"
#include <vortex/Bass.h>
#include <vortex/Create.h>
#include <atomic>
#include <bit>
#include <bitset>
#include <cstring>
#include <optional>

class HostParam;

/** Connects the engine to the host: MIDI, automation, project recall. Values live in `real`, in real units; any thread may write them. */
class VortexProcessor final : public juce::AudioProcessor, private juce::Timer {
public:
    VortexProcessor(); ~VortexProcessor() override;
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override { jassertfalse; }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "VORTEX"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "VORTEX"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- message thread, used by the editor
    float value (int i) const { return real[(size_t) i].load (std::memory_order_relaxed); }
    void editParam (int index, float real);                    // a control moved in the interface
    void endGestures();
    void editStep (int index, const vortex::Step&);            // the sequencer and the macro table: saved with the project, not automated
    void editRoute (int index, const vortex::Route&);
    void editLink (int index, const vortex::Link&);            // a line of the modulation matrix; its depth is a parameter
    vortex::Link link (int i) const { return std::bit_cast<vortex::Link> (links[(size_t) i].load (std::memory_order_relaxed)); }
    vortex::Step step (int i) const { const auto a = steps[(size_t) i].load (std::memory_order_relaxed), b = stepsMore[(size_t) i].load (std::memory_order_relaxed); std::array<juce::uint64, 2> all { a, b }; vortex::Step s; std::memcpy (&s, all.data(), sizeof s); return s; }
    vortex::Route route (int i) const { return std::bit_cast<vortex::Route> (routes[(size_t) i].load (std::memory_order_relaxed)); }
    void loadPreset (const std::array<float, vortex::P_COUNT>&, const juce::String& name);
    juce::var patch() const;                                  // everything the sound is made of, as saved in a project
    bool openPatch (const juce::var&);                        // a sound of the library: the host is told about every value
    vortex::Patch sound() const;                              // the same, as the engine sees it
    juce::var tools() const { const juce::ScopedLock l (infoLock); return createTools; }            // settings and locks of Generate and Mutate: saved with the project
    void setTools (const juce::var& v) { const juce::ScopedLock l (infoLock); createTools = v; }
    juce::Array<juce::var> history; int historyAt = -1;        // the sounds that Revert goes back to: kept when the window closes, not saved in the project
    void setPhrase (const juce::var&);                         // { bars, notes, ask }: saved with the project; ask is the interface's own
    juce::var phraseVar() const { const juce::ScopedLock l (infoLock); return phraseNow; }
    vortex::Phrase phrase (const char* part = "notes") const;     // "notes", "away" (in a break), "back" (the bar that brings the bass back)
    vortex::Parts phraseParts() const { return { phrase(), phrase ("away"), phrase ("back") }; }
    /** What the bass of the song does: from a file the user gave, or from a bass plugin that shares its notes (shared/BassLink.h). Saved with the project. */
    juce::var bassVar() const { const juce::ScopedLock l (infoLock); return bassNow; }      // { text, name, linked }
    void setBass (const juce::String& text, const juce::String& from, bool linked); void clearBass(); void watchBass();
    vortex::BassMap bass() const { return vortex::BassMap::read (bassVar()["text"].toString().toStdString()); }
    bool takeBassChanged() { return bassChanged.exchange (false); }
    void playPhrase (bool on) { phraseOn = on; }
    bool phrasePlaying() const { return phraseOn; }
    float phrasePlace() const { return songPlace.load (std::memory_order_relaxed); }      // in ticks, or -1
    void setMorph (const juce::var&);                          // the second sound of the Morph knob: { name, params, steps, matrix }, or nothing
    juce::var morphVar() const { const juce::ScopedLock l (infoLock); return morphNow; }
    std::optional<vortex::MorphSound> morphSound() const { const juce::ScopedLock l (infoLock); return second; }
    double tempo() const { return songTempo.load (std::memory_order_relaxed); }
    void event (const juce::var&);                             // the keyboard and wheels of the interface
    const juce::AudioProcessorParameter* hostParameter (int i) const;
    std::vector<int> takeChangesForUi();
    bool takeFullRefresh() { return fullRefresh.exchange (false); }
    SampleStore samples;                                       // the imported audio: decoding, waveform, slices, project data
    juce::String presetName() const { const juce::ScopedLock l (infoLock); return name; }
    void setPresetName (const juce::String& n, bool clean) { { const juce::ScopedLock l (infoLock); name = n; } if (clean) dirty = false; }
    bool isDirty() const { return dirty; }
    const vortex::Engine& audioEngine() const { return engine; }
    int editorWidth = 0, editorHeight = 0;                     // 0: never opened

private:
    friend class HostParam;
    void timerCallback() override;                            // tells the host when the spectral engine changes the latency
    int latencyNow() const;
    void applyPatch (const juce::var&);
    void hostSetParam (int index, float real);                 // any thread
    void store (int i, float v) { real[(size_t) i].store (v, std::memory_order_relaxed); }

    juce::var bassNow; std::atomic<bool> bassChanged { false }; int bassTicks = 0; void planPhrase();
    vortex::Engine engine; vortex::PhrasePlayer player; std::atomic<bool> phraseOn { false }; std::atomic<float> songPlace { -1 }; std::atomic<double> songTempo { 190 };
    juce::SpinLock handLock; std::array<vortex::Note, vortex::kMaxNotes> handNotes {}, handAway {}, handBack {}; std::array<std::uint8_t, vortex::BassMap::kMostBars> handPlan {}; int handCount = 0, handBars = 2, handAwayCount = 0, handAwayBars = 2, handBackCount = 0, handPlanned = 0, handShow = 0; vortex::MorphSound handMorph; bool phraseReady = false, morphReady = false, morphHere = false;      // from the interface to the audio thread, which never waits for them
    juce::var phraseNow, morphNow; std::optional<vortex::MorphSound> second;
    std::array<std::atomic<float>, vortex::P_COUNT> real;
    static constexpr int kWords = (vortex::P_COUNT + 31) / 32; using Flags = std::array<std::atomic<juce::uint32>, kWords>;
    static void mark (Flags& f, int i) { f[(size_t) (i >> 5)].fetch_or (1u << (i & 31), std::memory_order_release); }
    template <typename F> static void take (Flags& f, F&& use) { for (int w = 0; w < kWords; ++w) if (auto bits = f[(size_t) w].exchange (0, std::memory_order_acquire)) for (int b = 0; b < 32; ++b) if (bits & (1u << b)) use (w * 32 + b); }
    Flags audioDirty {}, uiDirty {};
    std::array<std::atomic<juce::uint64>, vortex::kSteps> steps {}, stepsMore {}; std::array<std::atomic<juce::uint64>, vortex::kRoutes> routes {}; std::array<std::atomic<juce::uint32>, 4> stepDirty {}; std::array<std::atomic<juce::uint32>, 2> routeDirty {};
    void storeStep (int i, const vortex::Step& s) { static_assert (sizeof (vortex::Step) <= 16); std::array<juce::uint64, 2> all {}; std::memcpy (all.data(), &s, sizeof s); steps[(size_t) i].store (all[0], std::memory_order_relaxed); stepsMore[(size_t) i].store (all[1], std::memory_order_relaxed); stepDirty[(size_t) (i >> 5)].fetch_or (1u << (i & 31), std::memory_order_release); }
    void storeRoute (int i, const vortex::Route& r) { routes[(size_t) i].store (std::bit_cast<juce::uint64> (r), std::memory_order_relaxed); routeDirty[(size_t) (i >> 5)].fetch_or (1u << (i & 31), std::memory_order_release); }
    std::array<std::atomic<juce::uint32>, vortex::kLinks> links {}; std::atomic<juce::uint32> linkDirty { 0 };
    void storeLink (int i, const vortex::Link& l) { links[(size_t) i].store (std::bit_cast<juce::uint32> (l), std::memory_order_relaxed); linkDirty.fetch_or (1u << i, std::memory_order_release); }
    void passPatch();                                          // audio thread
    std::array<HostParam*, vortex::P_COUNT> hostParams {}; std::bitset<vortex::P_COUNT> inGesture;
    struct UiEvent { char type; int note; float value; }; juce::AbstractFifo eventFifo { 256 }; std::array<UiEvent, 256> events {};
    juce::CriticalSection infoLock; juce::String name { "Init" }; juce::var createTools; std::atomic<bool> dirty { false }, fullRefresh { false };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VortexProcessor)
};

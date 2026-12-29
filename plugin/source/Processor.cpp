#include <algorithm>
#include "Processor.h"
#include "Editor.h"
#include "../../core/src/Wavetable.h"
using namespace singular;

// One automatable parameter. The value lives in SingularProcessor::real, in real units; the host sees 0..1.
class HostParam final : public juce::AudioProcessorParameterWithID {
public:
    HostParam (SingularProcessor& o, int i) : AudioProcessorParameterWithID (juce::ParameterID (juce::String (table (i).id), 1), juce::String (table (i).group + " " + table (i).name)), owner (o), index (i) {}
    float getValue() const override { return toNorm (index, owner.value (index)); }
    void setValue (float n) override { if (std::abs (n - getValue()) > 2e-6f) owner.hostSetParam (index, toReal (index, n)); }
    float getDefaultValue() const override { return index == P_STEADY ? 1.f : toNorm (index, table (index).def); }
    int getNumSteps() const override { return isDiscrete() ? (int) (table (index).max - table (index).min) + 1 : juce::AudioProcessor::getDefaultNumParameterSteps(); }
    bool isDiscrete() const override { return ! table (index).smoothed(); }
    bool isBoolean() const override { return table (index).curve == Curve::Toggle; }
    juce::String getText (float n, int max) const override { return PresetFormat::formatValue (index, toReal (index, n)).substring (0, max > 0 ? max : 64); }
    float getValueForText (const juce::String& t) const override { return toNorm (index, PresetFormat::parseValue (index, t)); }
private:
    static const ParamInfo& table (int i) { return paramTable()[(size_t) i]; }
    SingularProcessor& owner; const int index;
};

static void mark (std::array<std::atomic<juce::uint32>, (P_COUNT + 31) / 32>& set, int i) { set[(size_t) (i >> 5)].fetch_or (1u << (i & 31), std::memory_order_release); }

SingularProcessor::SingularProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {
    const auto& t = paramTable();
    for (int i = 0; i < P_COUNT; ++i) real[(size_t) i] = t[(size_t) i].def;
    real[(size_t) P_STEADY] = 1;                                 // a new instance keeps its level when a macro turns; an older project, where this is not written, stays as it was
    std::unique_ptr<juce::AudioProcessorParameterGroup> group; juce::String name;
    // hosts may remember a parameter by its place in the list: what version 2 had stays first, in the same order
    std::vector<int> list; for (bool late : { false, true }) for (int i = 0; i < P_COUNT; ++i) if (t[(size_t) i].automatable && (t[(size_t) i].since3 || i >= P_ATMOS) == late) list.push_back (i);
    for (int i : list) {
        if (const juce::String g (t[(size_t) i].group); group == nullptr || g != name) { if (group) addParameterGroup (std::move (group)); name = g; group = std::make_unique<juce::AudioProcessorParameterGroup> (g.replaceCharacter (' ', '_') + juce::String (i), g, " "); }
        auto p = std::make_unique<HostParam> (*this, i); hostParams[(size_t) i] = p.get(); group->addChild (std::move (p));
    }
    if (group) addParameterGroup (std::move (group));
    engine.buildTablesHere (false);                              // a new instance starts from the neutral Init patch: the defaults
}
void SingularProcessor::buildTables() { std::array<float, P_COUNT> v; for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = value (i); needTables (v.data()); }
void SingularProcessor::Loader::run() { while (! threadShouldExit()) { if (owner.tableWanted.exchange (false)) owner.buildTables(); wait (15); } }
static bool choosesTable (int i) { if (i >= P_SUB) return false; const int f = i % osc::Count; return f == osc::TableA || f == osc::TableB || f == osc::Wave || f == osc::On; }
SingularProcessor::~SingularProcessor() {
    loader.stopThread (4000);
    for (int s = 0; s < ::kUserTables; ++s) delete engine.swapUserTable (s, nullptr);
    for (auto* f : { &inFifo, &outFifo }) { auto& m = f == &inFifo ? inMoves : outMoves; f->read (f->getNumReady()).forEach ([&] (int i) { delete m[(size_t) i].table; }); }
}

void SingularProcessor::prepareToPlay (double sr, int) {
    buildTables(); if (! loader.isThreadRunning()) loader.startThread (juce::Thread::Priority::normal);
    sampleRate = sr; engine.prepare (sr); setLatencySamples (engine.latencySamples());
    std::array<float, P_COUNT> v; for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = value (i);
    engine.loadState (v.data());
}

void SingularProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(); if (buffer.getNumChannels() < 2) { buffer.clear(); return; }

    inFifo.read (inFifo.getNumReady()).forEach ([&] (int i) {
        const auto* old = engine.swapUserTable (inMoves[(size_t) i].slot, inMoves[(size_t) i].table);
        if (old != nullptr) outFifo.write (1).forEach ([&] (int k) { outMoves[(size_t) k] = { 0, old }; });
    });
    if (isNonRealtime() && tableWanted.exchange (false)) buildTables();              // rendering to a file: waiting is fine, a missing wave is not
    if (const juce::SpinLock::ScopedTryLockType l (stagingLock); l.isLocked() && stagingReady) { engine.loadState (staging.data()); stagingReady = false; }
    for (int w = 0; w < kWords; ++w) if (auto bits = audioDirty[(size_t) w].exchange (0, std::memory_order_acquire)) for (int b = 0; b < 32; ++b) if (bits & (1u << b)) engine.setParam (w * 32 + b, value (w * 32 + b));
    eventFifo.read (eventFifo.getNumReady()).forEach ([&] (int i) {
        const auto& e = events[(size_t) i];
        switch (e.type) { case 'n': engine.noteOn (e.note, e.value); break; case 'f': engine.noteOff (e.note); break; case 'b': engine.pitchBend (e.value); break; case 'w': engine.modWheel (e.value); break;
                          case 'v': engine.preview (e.note, e.value, e.flag); break; case 'p': engine.panic(); break; default: engine.allNotesOff(); }
    });

    // transport: the host's when it plays, otherwise the one of the interface
    double bpm = localBpm, beats = 0; bool playing = false;
    if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition()) { if (const auto b = pos->getBpm(); b && *b > 0) { bpm = *b; hostBpm = *b; } playing = pos->getIsPlaying(); beats = pos->getPpqPosition().orFallback (0); }
    hostPlaying = playing; const double perSample = bpm / 60.0 / sampleRate;
    if (playing) localPlay = false;
    else if (localPlay) { playing = true; beats = localBeats; localBeats += n * perSample; }
    else localBeats = 0;

    auto* L = buffer.getWritePointer (0); auto* R = buffer.getWritePointer (1); int pos = 0;
    const auto renderTo = [&] (int end) { if (end <= pos) return; engine.setTransport (bpm, playing, beats + pos * perSample); engine.render (L + pos, R + pos, end - pos); pos = end; };
    for (const auto meta : midi) {
        const auto m = meta.getMessage(); renderTo (juce::jlimit (pos, n, meta.samplePosition));
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f);
        else if (m.isControllerOfType (1)) engine.modWheel ((float) m.getControllerValue() / 127.f);
        else if (m.isChannelPressure()) engine.pressure ((float) m.getChannelPressureValue() / 127.f);
        else if (m.isAftertouch()) engine.pressure ((float) m.getAfterTouchValue() / 127.f);
        else if (m.isAllSoundOff()) engine.panic();
        else if (m.isAllNotesOff() || m.isResetAllControllers()) engine.allNotesOff();
    }
    renderTo (n); midi.clear();
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}

// ---------------------------------------------------------------- parameters
void SingularProcessor::hostSetParam (int i, float v) {
    if (! paramTable()[(size_t) i].smoothed()) v = std::round (v);        // lists, switches and steps: a clip passing between two choices picks the nearest
    real[(size_t) i].store (v, std::memory_order_relaxed); if (choosesTable (i)) tableWanted = true; mark (audioDirty, i); mark (uiDirty, i);
}
void SingularProcessor::editParam (int i, float v) {
    if (i < 0 || i >= P_COUNT || ! std::isfinite (v)) return;
    const auto& p = paramTable()[(size_t) i]; v = juce::jlimit (p.min, p.max, v);
    real[(size_t) i].store (v, std::memory_order_relaxed); if (choosesTable (i)) buildTables(); mark (audioDirty, i);
    if (auto* h = hostParams[(size_t) i]) { if (! inGesture[(size_t) i]) { inGesture.set ((size_t) i); h->beginChangeGesture(); } h->sendValueChangedMessageToListeners (toNorm (i, v)); }
}
const juce::AudioProcessorParameter* SingularProcessor::hostParameter (int i) const { return i >= 0 && i < P_COUNT ? hostParams[(size_t) i] : nullptr; }
void SingularProcessor::endGestures() { for (int i = 0; i < P_COUNT; ++i) if (inGesture[(size_t) i]) hostParams[(size_t) i]->endChangeGesture(); inGesture.reset(); }
std::vector<int> SingularProcessor::takeChangesForUi() {
    std::vector<int> out; for (int w = 0; w < kWords; ++w) if (auto bits = uiDirty[(size_t) w].exchange (0, std::memory_order_acquire)) for (int b = 0; b < 32; ++b) if (bits & (1u << b)) out.push_back (w * 32 + b);
    return out;
}

// ---------------------------------------------------------------- presets
void SingularProcessor::loadPreset (const PresetState& s, bool tellHost) {
    { const juce::ScopedLock l (infoLock); info = s.info; tables = s.tables; }
    for (int k = 0; k < ::kUserTables; ++k) queueTable (k, s.tables[(size_t) k]);
    needTables (s.values.data()); std::bitset<P_COUNT> changed; for (int i = 0; i < P_COUNT; ++i) changed[(size_t) i] = value (i) != s.values[(size_t) i];
    for (int i = 0; i < P_COUNT; ++i) real[(size_t) i].store (s.values[(size_t) i], std::memory_order_relaxed);
    for (auto& w : audioDirty) w = 0;
    { const juce::SpinLock::ScopedLockType l (stagingLock); staging = s.values; stagingReady = true; }
    if (tellHost) { for (int i = 0; i < P_COUNT; ++i) if (auto* h = hostParams[(size_t) i]; h != nullptr && changed[(size_t) i]) h->sendValueChangedMessageToListeners (toNorm (i, s.values[(size_t) i])); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
    else fullRefresh = true;
}
void SingularProcessor::queueTable (int slot, const UserTableData& t) {
    collectTables();
    const Wavetable* w = t.isEmpty() ? nullptr : tableFromFrames (t.cycles.data(), t.frames, t.size, t.keepLevels).release();
    bool sent = false; inFifo.write (1).forEach ([&] (int i) { inMoves[(size_t) i] = { slot, w }; sent = true; });
    if (! sent) delete w;                                       // audio is not running and the queue is full
}
void SingularProcessor::collectTables() { outFifo.read (outFifo.getNumReady()).forEach ([this] (int i) { delete outMoves[(size_t) i].table; }); }
void SingularProcessor::setUserTable (int slot, UserTableData t) { queueTable (slot, t); const juce::ScopedLock l (infoLock); tables[(size_t) slot] = std::move (t); }
void SingularProcessor::setInfo (const PresetInfo& i) { { const juce::ScopedLock l (infoLock); info = i; } updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
PresetState SingularProcessor::snapshot() const { PresetState s; for (int i = 0; i < P_COUNT; ++i) s.values[(size_t) i] = value (i); const juce::ScopedLock l (infoLock); s.info = info; s.tables = tables; return s; }

void SingularProcessor::getStateInformation (juce::MemoryBlock& out) {
    const auto s = snapshot(); auto v = PresetFormat::toVar (s);
    auto* o = v.getDynamicObject(); o->setProperty ("dirty", s.info.dirty); o->setProperty ("editor", juce::Array<juce::var> { editorWidth, editorHeight });
    const auto text = juce::JSON::toString (v, true); out.replaceAll (text.toRawUTF8(), text.getNumBytesAsUTF8());
}
void SingularProcessor::setStateInformation (const void* data, int size) {
    const auto v = juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (data), size)); PresetState s;
    if (! PresetFormat::fromVar (v, s)) return;
    s.info.dirty = v["dirty"]; if (const auto* e = v["editor"].getArray(); e != nullptr && e->size() == 2 && (int) e->getReference (0) > 0) { editorWidth = juce::jlimit (900, 2880, (int) e->getReference (0)); editorHeight = juce::jlimit (560, 1800, (int) e->getReference (1)); }
    loadPreset (s, false);
}

void SingularProcessor::event (const juce::var& m) {
    const auto t = m["t"].toString(); UiEvent e {};
    if (t == "on") e = { 'n', m["n"], (float) (double) m["v"], false }; else if (t == "off") e = { 'f', m["n"], 0, false }; else if (t == "bend") e = { 'b', 0, (float) (double) m["v"], false };
    else if (t == "wheel") e = { 'w', 0, (float) (double) m["v"], false }; else if (t == "preview") e = { 'v', m["n"], (float) (double) m["s"], (bool) m["q"] }; else if (t == "panic") e = { 'p', 0, 0, false }; else if (t == "alloff") e = { 'a', 0, 0, false }; else return;
    if (e.note < 0 || e.note > 127) return;
    eventFifo.write (1).forEach ([&] (int i) { events[(size_t) i] = e; });
}

juce::AudioProcessorEditor* SingularProcessor::createEditor() { return new SingularEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SingularProcessor(); }

#include "Processor.h"
#include "Editor.h"
using namespace kbb;

static juce::String text (std::string_view s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }

/** In an instrument with one half the low end is not shared: what was the crossover and the booster lifts it. */
static juce::String groupOf (const ParamInfo& p) { return part::alone && p.group == "BLEND" ? juce::String ("LOW END") : text (p.group); }
static juce::String nameOf (const ParamInfo& p) { return part::alone && p.id == "x_freq" ? juce::String ("Low Boost Up To") : part::alone && p.id == "x_boost" ? juce::String ("Low Boost") : text (p.name); }

/** One parameter as the host sees it: 0 to 1, with a text id that never changes. */
class HostParam final : public juce::AudioProcessorParameterWithID {
public:
    HostParam (KbbProcessor& o, int i) : AudioProcessorParameterWithID (juce::ParameterID (text (info (i).id), 1), groupOf (info (i)) + " " + nameOf (info (i))), owner (o), index (i) {}
    float getValue() const override { return toNormalised (index, owner.value (index)); }
    void setValue (float n) override { if (std::abs (n - getValue()) > 2e-6f) owner.hostSetParam (index, toReal (index, n)); }
    float getDefaultValue() const override { return toNormalised (index, info (index).def); }
    bool isDiscrete() const override { return info (index).curve == Curve::choice; }
    int getNumSteps() const override { return isDiscrete() ? (int) (info (index).max - info (index).min) + 1 : juce::AudioProcessor::getDefaultNumParameterSteps(); }
    juce::String getText (float n, int max) const override { return text (formatValue (index, toReal (index, n))).substring (0, max > 0 ? max : 64); }
    float getValueForText (const juce::String& t) const override {
        const auto& p = info (index); if (isDiscrete()) for (float v = p.min; v <= p.max; ++v) if (t.trim().equalsIgnoreCase (text (formatValue (index, v)))) return toNormalised (index, v);
        if (p.unit == "dB" && t.trim().equalsIgnoreCase ("off")) return 0;
        float v = t.retainCharacters ("0123456789.-").getFloatValue(); if (p.unit == "%") v /= 100; else if (p.unit == "Hz" && t.containsIgnoreCase ("k")) v *= 1000; return toNormalised (index, v);
    }
private:
    static const ParamInfo& info (int i) { return paramTable()[(size_t) i]; }
    KbbProcessor& owner; const int index;
};

KbbProcessor::KbbProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {
    engine.only (part::lane); const auto first = starterValues (0); std::copy_n (first.begin(), quiet.size(), quiet.begin()); const auto& sound = starters()[0];      // a new instance plays the first pair
    { auto* o = new juce::DynamicObject(); soundNames = juce::var (o); if (part::lane != 1) o->setProperty ("kick", text (sound.kick)); if (part::lane != 0) o->setProperty ("bass", text (sound.bass)); o->setProperty ("style", text (sound.style)); }
    std::unique_ptr<juce::AudioProcessorParameterGroup> group; juce::String current;
    for (int i = 0; i < P_COUNT; ++i) {
        const auto& p = paramTable()[(size_t) i]; store (i, first[(size_t) i]); if (! owns (i)) continue;
        if (const auto g = groupOf (p); group == nullptr || g != current) { if (group) addParameterGroup (std::move (group)); current = g; group = std::make_unique<juce::AudioProcessorParameterGroup> (g, g, " "); }
        auto h = std::make_unique<HostParam> (*this, i); hostParams[(size_t) i] = h.get(); group->addChild (std::move (h));
    }
    addParameterGroup (std::move (group)); setLatencySamples (Engine::latency (48000));
}

void KbbProcessor::prepareToPlay (double sr, int) { endAudition(); engine.loadState (values().data()); engine.prepare (sr); setLatencySamples (Engine::latency (sr)); }

void KbbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals; const int n = buffer.getNumSamples(); if (buffer.getNumChannels() < 2) { buffer.clear(); return; }
    if (triedChanged.exchange (false, std::memory_order_acquire)) { Values v; const bool other = trying.load (std::memory_order_relaxed); for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = other ? tried[(size_t) i].load (std::memory_order_relaxed) : value (i); engine.loadState (v.data()); }
    if (! trying.load (std::memory_order_relaxed)) take (audioDirty, [this] (int i) { engine.setParam (i, value (i)); });
    if (auto* head = getPlayHead()) if (const auto at = head->getPosition()) {
        const auto quarters = at->getPpqPosition(); const double t = at->getBpm().orFallback (tempo()); if (t > 1) bpm.store (t, std::memory_order_relaxed);
        engine.transport (t, quarters.orFallback (0), at->getIsPlaying() && quarters.hasValue());
    }
    keyFifo.read (keyFifo.getNumReady()).forEach ([this] (int i) { const auto k = keys[(size_t) i]; if (k.note < 0) engine.releaseAll(); else engine.noteOn (k.note, k.velocity); });
    auto* L = buffer.getWritePointer (0); auto* R = buffer.getWritePointer (1); int pos = 0;
    const auto renderTo = [&] (int end) { if (end > pos) { engine.render (L + pos, R + pos, end - pos); pos = end; } };
    for (const auto meta : midi) {                                                      // each event on its own sample
        const auto m = meta.getMessage(); renderTo (juce::jlimit (pos, n, meta.samplePosition));
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.bend ((float) (m.getPitchWheelValue() - 8192) / 4096.f);      // two semitones each way
        else if (m.isAllSoundOff()) engine.panic(); else if (m.isAllNotesOff()) engine.releaseAll();
    }
    renderTo (n); midi.clear(); for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}

// ---------------------------------------------------------------- parameters
void KbbProcessor::hostSetParam (int i, float v) { store (i, sanitise (i, v)); mark (audioDirty, i); mark (uiDirty, i); }
void KbbProcessor::editParam (int i, float v) {
    if (i < 0 || i >= P_COUNT || ! std::isfinite (v) || ! owns (i)) return;
    v = sanitise (i, v); store (i, v); mark (audioDirty, i); auto* h = hostParams[(size_t) i];
    if (! inGesture[(size_t) i]) { inGesture.set ((size_t) i); h->beginChangeGesture(); }
    h->sendValueChangedMessageToListeners (toNormalised (i, v));
}
void KbbProcessor::endGestures() { for (int i = 0; i < P_COUNT; ++i) if (inGesture[(size_t) i]) hostParams[(size_t) i]->endChangeGesture(); inGesture.reset(); }
void KbbProcessor::load (const Values& v) {
    for (int i = 0; i < P_COUNT; ++i) if (! owns (i)) continue; else if (const float x = sanitise (i, v[(size_t) i]); x != value (i)) { store (i, x); mark (audioDirty, i); hostParams[(size_t) i]->sendValueChangedMessageToListeners (toNormalised (i, x)); }
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}
void KbbProcessor::audition (const Values& v) { for (int i = 0; i < P_COUNT; ++i) tried[(size_t) i].store (sanitise (i, v[(size_t) i]), std::memory_order_relaxed); trying.store (true, std::memory_order_relaxed); triedChanged.store (true, std::memory_order_release); }
void KbbProcessor::endAudition() {
    if (trying.exchange (false, std::memory_order_relaxed)) { triedChanged.store (true, std::memory_order_release); samples.endAudition(); }
    const juce::ScopedLock l (nameLock); for (int k = 0; k < Engine::kSlots; ++k) engine.setPattern (played[(size_t) k], k);
}
void KbbProcessor::playNote (int note, float velocity) { keyFifo.write (1).forEach ([&] (int i) { keys[(size_t) i] = { note, velocity }; }); }
const juce::AudioProcessorParameter* KbbProcessor::hostParameter (int i) const { return i >= 0 && i < P_COUNT ? hostParams[(size_t) i] : nullptr; }
std::vector<int> KbbProcessor::takeChangesForUi() { std::vector<int> out; take (uiDirty, [&] (int i) { out.push_back (i); }); return out; }

/** Loops name parameters by number, and numbers may change from a version to the next: projects keep the ids next to them. Puts the numbers of this version in place of those of `ids`. */
static juce::var renumber (const juce::var& v, const juce::var& ids) {
    const auto* a = v.getArray(); const auto* names = ids.getArray(); if (a == nullptr || names == nullptr || a->isEmpty() || (double) a->getReference (0) > -2) return v;
    auto d = *a; const int n = d.size(); const auto number = [&] (int at) { if (at < n) d.set (at, findParam ((*names)[(int) d[at]].toString().toStdString())); }; const auto size = [&] (int at) { return at < n ? juce::jlimit (0, 100000, (int) d[at]) : 0; };
    int i = 3 + ((double) d[0] == -3 ? 9 : 8) * size (2); for (int looks = size (i++); looks > 0 && i < n; --looks) for (int k = size (i++); k > 0; --k, i += 2) number (i);
    for (int motions = size (i++); motions > 0 && i < n; --motions) { number (i); i += 2 + 2 * size (i + 1); }
    return d;
}
/** The same for a scene, see Scene::read. */
static juce::var renumberScene (const juce::var& v, const juce::var& ids) {
    const auto* a = v.getArray(); const auto* names = ids.getArray(); if (a == nullptr || names == nullptr) return v; auto d = *a; const int n = d.size(); int i = 0;
    for (int part = 0; part < Scene::kMacros + 2; ++part) for (int k = i < n ? juce::jlimit (0, 4096, (int) d[i++]) : 0; k > 0 && i + 1 < n; --k, i += 2) d.set (i, findParam ((*names)[(int) d[i]].toString().toStdString()));
    return d;
}
void KbbProcessor::setScene (const juce::var& v) {
    std::vector<double> d; if (const auto* a = v.getArray()) for (auto& x : *a) d.push_back ((double) x); auto s = d.empty() ? nullptr : Scene::read (d.data(), (int) d.size());
    juce::var kept; if (s) { juce::Array<juce::var> list; for (double x : s->write()) list.add (x); kept = list; } { const juce::ScopedLock l (nameLock); sceneList = kept; scene = s; } engine.setScene (std::move (s));
}
void KbbProcessor::setPattern (int slot, const juce::var& v) {
    if (slot < 0 || slot >= Engine::kSlots) return;
    std::vector<double> d; if (const auto* a = v.getArray()) for (auto& x : *a) d.push_back ((double) x);
    auto p = Pattern::read (d.data(), (int) d.size()); juce::var kept; if (p) { juce::Array<juce::var> list; for (double x : p->write()) list.add (x); kept = list; }
    { const juce::ScopedLock l (nameLock); loops[(size_t) slot] = kept; played[(size_t) slot] = p; } engine.setPattern (std::move (p), slot);
}

void KbbProcessor::tryPattern (int slot, const juce::var& v) {
    if (slot < 0 || slot >= Engine::kSlots) return;
    std::vector<double> d; if (const auto* a = v.getArray()) for (auto& x : *a) d.push_back ((double) x); engine.setPattern (Pattern::read (d.data(), (int) d.size()), slot);
}
bool KbbProcessor::exportLoop (const juce::File& file, int what, double tempo, double rate) const {
    const auto x = renderLoop (heard().data(), tempo, rate, (Export::What) what, patternForExport(), samples.current (0), samples.current (1), part::lane); file.deleteFile();
    std::unique_ptr<juce::OutputStream> out = file.createOutputStream(); if (out == nullptr) return false; const float* ch[2] { x.left.data(), x.right.data() };
    juce::WavAudioFormat wav; auto w = wav.createWriterFor (out, juce::AudioFormatWriterOptions{}.withSampleRate (rate).withNumChannels (2).withBitsPerSample (24)); return w != nullptr && w->writeFromFloatArrays (ch, 2, (int) x.left.size());
}

// ---------------------------------------------------------------- project: JSON, parameters by text id in real units. Unknown ids are skipped, missing ones take their default.
void KbbProcessor::getStateInformation (juce::MemoryBlock& out) {
    auto* p = new juce::DynamicObject(); for (int i = 0; i < P_COUNT; ++i) if (owns (i)) p->setProperty (text (paramTable()[(size_t) i].id), (double) value (i));
    auto* o = new juce::DynamicObject(); const juce::var all (o); o->setProperty ("format", KBB_FORMAT); o->setProperty ("version", 1); o->setProperty ("params", juce::var (p)); o->setProperty ("names", names()); { juce::Array<juce::var> list, ids; for (int k = 0; k < Engine::kSlots; ++k) list.add (pattern (k)); for (const auto& info : paramTable()) ids.add (text (info.id)); o->setProperty ("patterns", list); o->setProperty ("ids", ids); } o->setProperty ("samples", samples.toVar()); if (const auto s = sceneNumbers(); s.isArray()) o->setProperty ("scene", s); o->setProperty ("window", editorWidth);
    const auto s = juce::JSON::toString (all, true); out.replaceAll (s.toRawUTF8(), s.getNumBytesAsUTF8());
}
void KbbProcessor::setStateInformation (const void* data, int size) {
    if (data == nullptr || size <= 0) return;
    const auto v = juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (data), size)); const auto* p = v["params"].getDynamicObject(); if (v["format"] != KBB_FORMAT || p == nullptr) return;
    for (int i = 0; i < P_COUNT; ++i) { const auto x = p->getProperty (text (paramTable()[(size_t) i].id)); store (i, ! owns (i) ? quiet[(size_t) i] : sanitise (i, x.isVoid() ? paramTable()[(size_t) i].def : (float) (double) x)); mark (audioDirty, i); }
    if (v.hasProperty ("pattern")) { for (int k = 0; k < Engine::kSlots; ++k) setPattern (k, k == 0 ? v["pattern"] : juce::var()); }      // version 0.3
    else for (int k = 0; k < Engine::kSlots; ++k) setPattern (k, renumber (v["patterns"][k], v["ids"]));
    setScene (renumberScene (v["scene"], v["ids"])); samples.fromVar (v["samples"]); setNames (v["names"]); editorWidth = v["window"]; fullRefresh = true;
}
juce::AudioProcessorEditor* KbbProcessor::createEditor() { return new KbbEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KbbProcessor(); }

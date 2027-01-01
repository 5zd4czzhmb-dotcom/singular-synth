#include "../../shared/BassLink.h"
#include "Processor.h"
#include "Editor.h"
using namespace vortex;

/** One automatable parameter, as the host sees it: 0 to 1, with a text id that never changes. */
class HostParam final : public juce::AudioProcessorParameterWithID {
public:
    HostParam (VortexProcessor& o, int i) : AudioProcessorParameterWithID (juce::ParameterID (info (i).id, 1), juce::String (info (i).group + " " + info (i).name)), owner (o), index (i) {}
    float getValue() const override { return toNorm (index, owner.value (index)); }
    void setValue (float n) override { if (std::abs (n - getValue()) > 2e-6f) owner.hostSetParam (index, toReal (index, n)); }
    float getDefaultValue() const override { return toNorm (index, info (index).def); }
    int getNumSteps() const override { return isDiscrete() ? (int) info (index).choices.size() : juce::AudioProcessor::getDefaultNumParameterSteps(); }
    bool isDiscrete() const override { return ! info (index).smoothed(); }
    bool isBoolean() const override { return info (index).choices.size() == 2 && info (index).choices[1] == "On"; }
    juce::String getText (float n, int max) const override { return juce::String::fromUTF8 (formatValue (index, toReal (index, n)).c_str()).substring (0, max > 0 ? max : 64); }
    float getValueForText (const juce::String& t) const override {
        const auto& p = info (index); for (size_t i = 0; i < p.choices.size(); ++i) if (t.trim().equalsIgnoreCase (juce::String (p.choices[i]))) return toNorm (index, (float) i);
        auto v = t.retainCharacters ("0123456789.-").getFloatValue(); if (p.unit == "%") v /= 100; else if (p.unit == "s" && t.containsIgnoreCase ("ms")) v /= 1000; else if (p.unit == "Hz" && t.containsIgnoreCase ("k")) v *= 1000; else if (p.unit == "pan") v *= t.trim().startsWithIgnoreCase ("L") ? -.01f : .01f; return toNorm (index, v);
    }
private:
    static const ParamInfo& info (int i) { return paramTable()[(size_t) i]; }
    VortexProcessor& owner; const int index;
};

VortexProcessor::VortexProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {
    const auto& t = paramTable(); std::unique_ptr<juce::AudioProcessorParameterGroup> group; juce::String current;
    for (int i = 0; i < P_COUNT; ++i) {
        store (i, t[(size_t) i].def);
        if (const juce::String g (t[(size_t) i].group); group == nullptr || g != current) { if (group) addParameterGroup (std::move (group)); current = g; group = std::make_unique<juce::AudioProcessorParameterGroup> (g.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"), g, " "); }
        auto p = std::make_unique<HostParam> (*this, i); hostParams[(size_t) i] = p.get(); group->addChild (std::move (p));
    }
    addParameterGroup (std::move (group));
    for (int i = 0; i < kSteps; ++i) storeStep (i, {}); for (int i = 0; i < kRoutes; ++i) storeRoute (i, defaultRoutes()[(size_t) i]); for (int i = 0; i < kLinks; ++i) storeLink (i, {});
    startTimerHz (10);
}
VortexProcessor::~VortexProcessor() { stopTimer(); samples.release (engine); }

void VortexProcessor::prepareToPlay (double sr, int) {
    std::array<float, P_COUNT> v; for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = value (i);
    engine.loadState (v.data()); passPatch(); engine.prepare (sr); setLatencySamples (latencyNow());
}
int VortexProcessor::latencyNow() const { std::array<float, P_COUNT> v; for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = value (i); const auto other = morphSound(); const auto [on, size] = Engine::spectralFor (v.data(), other ? other->values.data() : nullptr); return Engine::latencyFor (getSampleRate() > 0 ? getSampleRate() : 48000, on, size); }
void VortexProcessor::timerCallback() { if (const int n = latencyNow(); getSampleRate() > 0 && n != getLatencySamples()) setLatencySamples (n); if (++bassTicks >= 10) { bassTicks = 0; watchBass(); } }

void VortexProcessor::passPatch() {
    for (int w = 0; w < 4; ++w) if (const auto bits = stepDirty[(size_t) w].exchange (0, std::memory_order_acquire)) for (int b = 0; b < 32; ++b) if (bits >> b & 1) engine.setStep (w * 32 + b, step (w * 32 + b));
    for (int w = 0; w < 2; ++w) if (const auto bits = routeDirty[(size_t) w].exchange (0, std::memory_order_acquire)) for (int b = 0; b < 32; ++b) if (bits >> b & 1) engine.setRoute (w * 32 + b, route (w * 32 + b));
    if (const auto bits = linkDirty.exchange (0, std::memory_order_acquire)) for (int k = 0; k < kLinks; ++k) if (bits >> k & 1) engine.setLink (k, link (k));
}
void VortexProcessor::editLink (int i, const Link& l) { if (i >= 0 && i < kLinks && ! (l == link (i))) { storeLink (i, l); dirty = true; } }
void VortexProcessor::editStep (int i, const Step& s) { if (i >= 0 && i < kSteps && ! (s == step (i))) { storeStep (i, s); dirty = true; } }
void VortexProcessor::editRoute (int i, const Route& r) { if (i >= 0 && i < kRoutes && ! (r == route (i))) { storeRoute (i, r); dirty = true; } }

void VortexProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals; const int n = buffer.getNumSamples(); if (buffer.getNumChannels() < 2) { buffer.clear(); return; }
    samples.service (engine);
    take (audioDirty, [this] (int i) { engine.setParam (i, value (i)); }); passPatch();
    if (const juce::SpinLock::ScopedTryLockType l (handLock); l.isLocked()) { if (phraseReady) { player.set (handNotes.data(), handCount, handBars); player.setAway (handAway.data(), handAwayCount, handAwayBars, handBack.data(), handBackCount); player.setPlan (handPlan.data(), handPlanned); player.show (handShow); phraseReady = false; } if (morphReady) { engine.setMorph (morphHere ? &handMorph : nullptr); morphReady = false; } }
    player.play (phraseOn.load (std::memory_order_relaxed)); double bpm = tempo(), ppq = 0; bool rolling = false; if (auto* head = getPlayHead()) if (const auto at = head->getPosition()) { const auto place = at->getPpqPosition(); if (const double t = at->getBpm().orFallback (0); t > 1) bpm = t; ppq = place.orFallback (0); rolling = at->getIsPlaying() && place.hasValue(); }
    songTempo.store (bpm, std::memory_order_relaxed); const double rate = getSampleRate(), quarters = bpm / 60 / rate;
    eventFifo.read (eventFifo.getNumReady()).forEach ([this] (int i) { const auto& e = events[(size_t) i]; switch (e.type) { case 'n': engine.noteOn (e.note, e.value); break; case 'f': engine.noteOff (e.note); break; case 'b': engine.pitchBend (e.value); break; case 'w': engine.modWheel (e.value); break; case 'p': phraseOn = false; player.play (false); engine.panic(); break; default: engine.allNotesOff(); } });
    auto* L = buffer.getWritePointer (0); auto* R = buffer.getWritePointer (1); int pos = 0; const auto renderTo = [&] (int end) { if (end > pos) { player.render (engine, L + pos, R + pos, end - pos, rate, bpm, ppq + pos * quarters, rolling); pos = end; } };
    for (const auto meta : midi) {                                                      // each event on its own sample
        const auto m = meta.getMessage(); renderTo (juce::jlimit (pos, n, meta.samplePosition));
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f);
        else if (m.isControllerOfType (1)) engine.modWheel ((float) m.getControllerValue() / 127.f);
        else if (m.isSustainPedalOn()) engine.sustain (true); else if (m.isSustainPedalOff()) engine.sustain (false);
        else if (m.isChannelPressure()) engine.pressure ((float) m.getChannelPressureValue() / 127.f);
        else if (m.isAftertouch()) engine.pressure ((float) m.getAfterTouchValue() / 127.f);
        else if (m.isAllSoundOff()) engine.panic(); else if (m.isAllNotesOff() || m.isResetAllControllers()) engine.allNotesOff();
    }
    renderTo (n); songPlace.store (player.place() < 0 ? -1.f : (float) (player.place() + 100000 * player.part()), std::memory_order_relaxed); midi.clear(); for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}

// ---------------------------------------------------------------- parameters
void VortexProcessor::hostSetParam (int i, float v) { store (i, sanitise (i, v)); dirty = true; mark (audioDirty, i); mark (uiDirty, i); }
void VortexProcessor::editParam (int i, float v) {
    if (i < 0 || i >= P_COUNT || ! std::isfinite (v)) return; v = sanitise (i, v); store (i, v); dirty = true; mark (audioDirty, i); auto* h = hostParams[(size_t) i];
    if (! inGesture[(size_t) i]) { inGesture.set ((size_t) i); h->beginChangeGesture(); } h->sendValueChangedMessageToListeners (toNorm (i, v));
}
void VortexProcessor::endGestures() { for (int i = 0; i < P_COUNT; ++i) if (inGesture[(size_t) i]) hostParams[(size_t) i]->endChangeGesture(); inGesture.reset(); }
const juce::AudioProcessorParameter* VortexProcessor::hostParameter (int i) const { return i >= 0 && i < P_COUNT ? hostParams[(size_t) i] : nullptr; }
std::vector<int> VortexProcessor::takeChangesForUi() { std::vector<int> out; take (uiDirty, [&] (int i) { out.push_back (i); }); return out; }

void VortexProcessor::loadPreset (const std::array<float, P_COUNT>& v, const juce::String& n) {     // the parameters stay the same objects, so the host's links and clips stay too
    for (int i = 0; i < P_COUNT; ++i) if (const float x = sanitise (i, v[(size_t) i]); x != value (i)) { store (i, x); mark (audioDirty, i); hostParams[(size_t) i]->sendValueChangedMessageToListeners (toNorm (i, x)); }
    { const juce::ScopedLock l (infoLock); name = n.substring (0, 60); } dirty = false; updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

static std::array<Step, kSteps> readSteps (const juce::var& v) { std::array<Step, kSteps> out {}; const auto* all = v.getArray(); for (int i = 0; all != nullptr && i < juce::jmin (kSteps, all->size()); ++i) if (const auto* a = all->getReference (i).getArray(); a != nullptr && a->size() >= 7) { int f[kStepFields]; const int n = juce::jmin (kStepFields, a->size()); for (int k = 0; k < n; ++k) f[k] = (int) a->getReference (k); out[(size_t) i] = cleanStep (f, n); } return out; }
static std::array<Link, kLinks> readLinks (const juce::var& v) { std::array<Link, kLinks> table {}; if (const auto* all = v.getArray()) for (auto& x : *all) if (const auto* a = x.getArray(); a != nullptr && a->size() == 4) if (const int i = (int) a->getReference (0); i >= 0 && i < kLinks) { const auto id = [&] (int n) { return a->getReference (n).toString().toStdString(); }; table[(size_t) i] = cleanLink (findSource (id (1).c_str()), findParam (id (2)), findSource (id (3).c_str())); } return table; }
Phrase VortexProcessor::phrase (const char* part) const {
    const auto v = phraseVar(); const juce::Identifier key (part); Phrase p; p.bars = key.toString() == "back" ? 1 : juce::jlimit (1, 8, (int) v[key.toString() == "away" ? "awayBars" : "bars"]); if (const auto* all = v[key].getArray()) for (auto& x : *all) if (const auto* a = x.getArray(); a != nullptr && a->size() == 4 && (int) p.notes.size() < kMaxNotes) p.notes.push_back ({ juce::jlimit (0, 8 * 4 * kTicks, (int) a->getReference (0)), juce::jlimit (1, 8 * 4 * kTicks, (int) a->getReference (1)), (std::uint8_t) juce::jlimit (0, 127, (int) a->getReference (2)), (std::uint8_t) juce::jlimit (1, 127, (int) a->getReference (3)) });
    return cleanPhrase (std::move (p));
}
void VortexProcessor::setPhrase (const juce::var& v) {
    { const juce::ScopedLock l (infoLock); phraseNow = v; } const auto p = phrase(); { const juce::SpinLock::ScopedLockType l (handLock); handCount = (int) p.notes.size(); handBars = p.bars; std::copy (p.notes.begin(), p.notes.end(), handNotes.begin()); }
    planPhrase();
}
void VortexProcessor::planPhrase() {                            // the breaks are followed once there is something to play in them
    const auto away = phrase ("away"), back = phrase ("back"); const auto plan = away.notes.empty() ? std::vector<std::uint8_t>() : bass().plan(); const int show = phraseVar()["show"]; const juce::SpinLock::ScopedLockType l (handLock);
    handAwayCount = (int) away.notes.size(); handAwayBars = away.bars; std::copy (away.notes.begin(), away.notes.end(), handAway.begin()); handBackCount = (int) back.notes.size(); std::copy (back.notes.begin(), back.notes.end(), handBack.begin()); handPlanned = (int) std::min (plan.size(), handPlan.size()); std::copy_n (plan.begin(), handPlanned, handPlan.begin()); handShow = show; phraseReady = true;
}
void VortexProcessor::setBass (const juce::String& text, const juce::String& from, bool linked) {
    if (! BassMap::read (text.toStdString()).known()) return; auto* o = new juce::DynamicObject(); const juce::var v (o); o->setProperty ("text", text); o->setProperty ("name", from); o->setProperty ("linked", linked);
    { const juce::ScopedLock l (infoLock); if (bassNow["text"].toString() == text && bassNow["name"].toString() == from) return; bassNow = v; } bassChanged = true; planPhrase();
}
void VortexProcessor::clearBass() { { const juce::ScopedLock l (infoLock); bassNow = juce::var(); } bassChanged = true; planPhrase(); }
void VortexProcessor::watchBass() {                             // a file the user gave stays until it is taken away
    const auto now = bassVar(); if (now.isObject() && ! (bool) now["linked"]) return; BassMap best; juce::String from; int most = 0;
    for (const auto& e : basslink::read()) { auto song = BassMap::read (e.song.toStdString()); const auto loop = BassMap::read (e.loop.toStdString()); const auto have = [] (const BassMap& m) { return (int) std::count_if (m.steps.begin(), m.steps.end(), [] (int k) { return k >= 0; }); };
        if (loop.known()) { if (song.steps.empty()) { song = loop; for (auto& k : song.steps) if (k < 0) k = BassMap::None; } else if (! song.known()) { const auto line = loop.under (std::max (1, loop.bars())); for (size_t i = 0; i < song.steps.size(); ++i) if (song.steps[i] == BassMap::Unknown) song.steps[i] = line[i % line.size()]; } }
        if (const int n = have (song) + (e.sameHost ? 1000000 : 0); have (song) > 0 && n > most) { most = n; best = song; from = e.name; } }
    if (most == 0) return; if (const auto before = now.isObject() && now["name"].toString() == from ? bass() : BassMap(); before.bars() > 0) { best.steps.resize (std::max (best.steps.size(), before.steps.size()), BassMap::Unknown); for (size_t i = 0; i < before.steps.size(); ++i) if (best.steps[i] == BassMap::Unknown) best.steps[i] = before.steps[i]; }      // what an earlier session heard, until it is played again
    best.tune(); setBass (best.write(), from, true);
}
void VortexProcessor::setMorph (const juce::var& v) {
    std::optional<MorphSound> s; if (const auto* p = v["params"].getDynamicObject()) { s.emplace(); const auto& t = paramTable(); for (int i = 0; i < P_COUNT; ++i) { const juce::Identifier key (t[(size_t) i].id.c_str()); s->values[(size_t) i] = p->hasProperty (key) ? sanitise (i, (float) (double) p->getProperty (key)) : t[(size_t) i].def; } s->steps = readSteps (v["steps"]); s->links = readLinks (v["matrix"]); }
    { const juce::ScopedLock l (infoLock); morphNow = s ? v : juce::var(); second = s; } const juce::SpinLock::ScopedLockType l (handLock); if (s) handMorph = *s; morphHere = s.has_value(); morphReady = true;
}

// ---------------------------------------------------------------- project: JSON, parameters by text id. Unknown ids are skipped, missing ones take their default.
Patch VortexProcessor::sound() const { Patch p; for (int i = 0; i < P_COUNT; ++i) p.values[(size_t) i] = value (i); for (int i = 0; i < kSteps; ++i) p.steps[(size_t) i] = step (i); for (int i = 0; i < kRoutes; ++i) p.routes[(size_t) i] = route (i); for (int i = 0; i < kLinks; ++i) p.links[(size_t) i] = link (i); return p; }
juce::var VortexProcessor::patch() const {
    auto* values = new juce::DynamicObject(); const auto& t = paramTable(); for (int i = 0; i < P_COUNT; ++i) values->setProperty (juce::Identifier (t[(size_t) i].id.c_str()), (double) value (i));
    auto* o = new juce::DynamicObject(); const juce::var root (o); o->setProperty ("format", "vortex"); o->setProperty ("version", 1); o->setProperty ("name", presetName()); o->setProperty ("dirty", dirty.load()); o->setProperty ("editor", juce::Array<juce::var> { editorWidth, editorHeight }); o->setProperty ("params", juce::var (values));
    { juce::Array<juce::var> all; int last = kSteps; while (last > 0 && step (last - 1) == Step {}) --last; for (int i = 0; i < last; ++i) { int f[kStepFields]; stepFields (step (i), f); juce::Array<juce::var> a; for (int x : f) a.add (x); all.add (a); } o->setProperty ("steps", all); }
    { juce::Array<juce::var> all; for (int i = 0; i < kRoutes; ++i) if (const auto r = route (i); r.param >= 0) all.add (juce::Array<juce::var> { i, juce::String (t[(size_t) r.param].id), (double) r.depth }); o->setProperty ("macros", all); }
    { juce::Array<juce::var> all; for (int i = 0; i < kLinks; ++i) if (const auto l = link (i); l.on()) all.add (juce::Array<juce::var> { i, juce::String (sourceInfo (l.source).id), juce::String (t[(size_t) l.param].id), juce::String (l.via == NoSource ? "" : sourceInfo (l.via).id) }); o->setProperty ("matrix", all); }
    if (const auto s = samples.toVar(); ! s.isVoid()) o->setProperty ("sample", s);
    return root;
}
void VortexProcessor::getStateInformation (juce::MemoryBlock& out) {
    const auto all = patch(); if (const auto t = tools(); t.getDynamicObject() != nullptr) all.getDynamicObject()->setProperty ("create", t);
    if (const auto p = phraseVar(); p.getDynamicObject() != nullptr) all.getDynamicObject()->setProperty ("phrase", p); if (const auto b = bassVar(); b.isObject()) all.getDynamicObject()->setProperty ("bass", b); if (const auto m = morphVar(); m.getDynamicObject() != nullptr) all.getDynamicObject()->setProperty ("morph", m);
    const auto text = juce::JSON::toString (all, true); out.replaceAll (text.toRawUTF8(), text.getNumBytesAsUTF8());
}
void VortexProcessor::setStateInformation (const void* data, int size) {
    const auto v = juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (data), size)); if (v["format"].toString() != "vortex" || v["params"].getDynamicObject() == nullptr) return;
    applyPatch (v); dirty = v["dirty"]; setTools (v["create"]); clearBass(); setBass (v["bass"]["text"].toString(), v["bass"]["name"].toString().substring (0, 120), v["bass"]["linked"]); setPhrase (v["phrase"]); setMorph (v["morph"]); samples.fromVar (v["sample"]);     // the audio is in the project itself
    if (const auto* e = v["editor"].getArray(); e != nullptr && e->size() == 2 && (int) e->getReference (0) > 0) { editorWidth = juce::jlimit (960, 2880, (int) e->getReference (0)); editorHeight = juce::jlimit (540, 1620, (int) e->getReference (1)); }
    fullRefresh = true;
}
bool VortexProcessor::openPatch (const juce::var& v) {
    if (v["format"].toString() != "vortex" || v["params"].getDynamicObject() == nullptr) return false; std::array<float, P_COUNT> mine; for (int i = 0; i < P_COUNT; ++i) mine[(size_t) i] = value (i); applyPatch (v); dirty = false; const bool brings = value (P_SHRED) > 0; for (int i = 0; i < P_COUNT; ++i) if (ofPlayer (i) && ! (brings && ofShred (i))) store (i, i == P_MORPH ? 0 : mine[(size_t) i]);      // the kick belongs to the track, not to the sound
     for (int i = 0; i < P_COUNT; ++i) hostParams[(size_t) i]->sendValueChangedMessageToListeners (toNorm (i, value (i)));
    if (v.hasProperty ("sample")) samples.fromVar (v["sample"]); else if (value (P_SON) > 0 && samples.toVar().isVoid()) samples.loadDemo();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); fullRefresh = true; return true;
}
void VortexProcessor::applyPatch (const juce::var& v) {
    const auto* p = v["params"].getDynamicObject();
    const auto& t = paramTable(); for (int i = 0; i < P_COUNT; ++i) { const juce::Identifier key (t[(size_t) i].id.c_str()); store (i, p->hasProperty (key) ? sanitise (i, (float) (double) p->getProperty (key)) : t[(size_t) i].def); mark (audioDirty, i); }
    { const juce::ScopedLock l (infoLock); name = v["name"].toString().substring (0, 60); }
    { const auto all = readSteps (v["steps"]); for (int i = 0; i < kSteps; ++i) storeStep (i, all[(size_t) i]); }
    { auto table = defaultRoutes(); if (const auto* all = v["macros"].getArray()) { table = {}; for (auto& x : *all) if (const auto* a = x.getArray(); a != nullptr && a->size() == 3) if (const int i = (int) a->getReference (0); i >= 0 && i < kRoutes) table[(size_t) i] = cleanRoute (findParam (a->getReference (1).toString().toStdString()), (float) (double) a->getReference (2)); } for (int i = 0; i < kRoutes; ++i) storeRoute (i, table[(size_t) i]); }
    { const auto all = readLinks (v["matrix"]); for (int i = 0; i < kLinks; ++i) storeLink (i, all[(size_t) i]); }
}

void VortexProcessor::event (const juce::var& m) {
    const auto t = m["t"].toString(); const auto v = (float) (double) m["v"]; UiEvent e { 0, m["n"], v };
    if (t == "on") e.type = 'n'; else if (t == "off") e.type = 'f'; else if (t == "bend") e.type = 'b'; else if (t == "wheel") e.type = 'w'; else if (t == "panic") e.type = 'p'; else if (t == "alloff") e.type = 'a'; else return;
    if (e.note < 0 || e.note > 127 || ! std::isfinite (v)) return; eventFifo.write (1).forEach ([&] (int i) { events[(size_t) i] = e; });
}
juce::AudioProcessorEditor* VortexProcessor::createEditor() { return new VortexEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VortexProcessor(); }

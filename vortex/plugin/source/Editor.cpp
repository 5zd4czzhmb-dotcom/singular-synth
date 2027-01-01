#include "Editor.h"
#include "BinaryData.h"
using namespace vortex;
using juce::String; using juce::var;
static var object (std::initializer_list<std::pair<const char*, var>> l) { auto* o = new juce::DynamicObject(); for (auto& [k, v] : l) o->setProperty (k, v); return var (o); }

VortexEditor::VortexEditor (VortexProcessor& p) : AudioProcessorEditor (p), processor (p) {
    using Web = juce::WebBrowserComponent; const juce::Colour black (0xff070708); auto data = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    data = data.getChildFile ("Application Support");
   #endif
    const auto options = Web::Options()
       #if JUCE_WINDOWS
        .withBackend (Web::Options::Backend::webview2)
       #endif
        .withWinWebView2Options (Web::Options::WinWebView2().withUserDataFolder (data.getChildFile ("VORTEX").getChildFile ("WebView")).withStatusBarDisabled().withBackgroundColour (black))
        .withNativeIntegrationEnabled().withKeepPageLoadedWhenBrowserIsHidden().withEventListener ("msg", [this] (var v) { receive (v); })
        .withResourceProvider ([] (const String& path) -> std::optional<Web::Resource> { if (path != "/" && path != "/index.html") return std::nullopt; const auto* d = reinterpret_cast<const std::byte*> (BinaryData::plugin_html); return Web::Resource { { d, d + BinaryData::plugin_htmlSize }, "text/html; charset=utf-8" }; });
    if (Web::areOptionsSupported (options)) { web = std::make_unique<Web> (options); addAndMakeVisible (*web); web->goToURL (Web::getResourceProviderRoot()); }
    else { help.setButtonText ("Install Microsoft Edge WebView2"); help.setURL (juce::URL ("https://developer.microsoft.com/microsoft-edge/webview2/#download")); help.setColour (juce::HyperlinkButton::textColourId, juce::Colour (0xffeceae4)); addAndMakeVisible (help); }
    int w = processor.editorWidth, h = processor.editorHeight;       // read first: setting the limits already calls resized()
    if (w == 0) { const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay(); const auto area = d != nullptr ? d->userArea : juce::Rectangle<int> (1440, 900); const float k = juce::jmin (1.f, .94f * (float) area.getWidth() / 1344.f, .86f * (float) area.getHeight() / 756.f); w = juce::roundToInt (1344 * k); h = juce::roundToInt (756 * k); }
    setResizable (true, true); getConstrainer()->setFixedAspectRatio (16.0 / 9.0); setResizeLimits (960, 540, 2880, 1620); setSize (w, juce::roundToInt (w * 9.f / 16.f)); startTimerHz (30); updater->addChangeListener (this);
}
VortexEditor::~VortexEditor() { stopTimer(); updater->removeChangeListener (this); processor.endGestures(); const var off (object ({ { "t", "alloff" } })); processor.event (off); }
void VortexEditor::resized() { processor.editorWidth = getWidth(); processor.editorHeight = getHeight(); if (web) web->setBounds (getLocalBounds()); else help.setBounds (getLocalBounds().withSizeKeepingCentre (520, 34).translated (0, 60)); }
void VortexEditor::paint (juce::Graphics& g) {
    g.fillAll (juce::Colour (0xff070708)); if (web) return; g.setColour (juce::Colour (0xffeceae4)); g.setFont (juce::FontOptions (18.f));
    g.drawFittedText ("VORTEX is playing, but its interface needs the free Microsoft Edge WebView2 component.\nInstall it, then reopen this window.", getLocalBounds().withSizeKeepingCentre (getWidth() - 60, 80), juce::Justification::centred, 3);
}
void VortexEditor::sendInit() {
    juce::Array<var> values; for (int i = 0; i < P_COUNT; ++i) values.add ((double) processor.value (i));
    juce::Array<var> steps, routes, links; for (int i = 0; i < kLinks; ++i) { const auto l = processor.link (i); links.add (juce::Array<var> { (int) l.source, (int) l.param, (int) l.via }); } for (int i = 0; i < kSteps; ++i) { int f[kStepFields]; stepFields (processor.step (i), f); juce::Array<var> a; for (int x : f) a.add (x); steps.add (a); } for (int i = 0; i < kRoutes; ++i) routes.add (juce::Array<var> { processor.route (i).param, (double) processor.route (i).depth });
    web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "init" }, { "steps", steps }, { "routes", routes }, { "links", links }, { "table", String::fromUTF8 (describeJson().c_str()) }, { "state", values }, { "rate", processor.getSampleRate() }, { "name", processor.presetName() }, { "dirty", processor.isDirty() }, { "tools", processor.tools() }, { "phrase", processor.phraseVar() }, { "morph", processor.morphVar() }, { "bass", processor.bassVar() }, { "songOn", processor.phrasePlaying() }, { "history", object ({ { "now", processor.historyAt }, { "list", processor.history } }) } }));
}
void VortexEditor::sendSample() { auto v = processor.samples.describe(); v.getDynamicObject()->setProperty ("t", "sample"); web->emitEventIfBrowserIsVisible ("host", v); }
void VortexEditor::sendUpdate() {
    if (! web || ! ready) return; const auto s = updater->status(); static const char* const names[] { "idle", "available", "downloading", "ready", "failed" };
    web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "update" }, { "state", names[(int) s.state] }, { "version", s.version }, { "progress", s.progress }, { "text", s.message } }));
}
void VortexEditor::sendLibrary() { web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "library" }, { "list", library.list() }, { "favs", library.favourites() } })); }
void VortexEditor::receive (const var& m) {
    const auto t = m["t"].toString();
    if (t == "p") processor.editParam (m["i"], (float) (double) m["v"]);
    else if (t == "end") processor.endGestures();
    else if (t == "steps") { if (const auto* all = m["list"].getArray()) for (int i = 0; i < all->size(); ++i) if (const auto* a = all->getReference (i).getArray(); a != nullptr && a->size() == kStepFields) { int f[kStepFields]; for (int k = 0; k < kStepFields; ++k) f[k] = (int) a->getReference (k); processor.editStep ((int) m["at"] + i, cleanStep (f)); } }
    else if (t == "route") processor.editRoute (m["i"], cleanRoute (m["param"], (float) (double) m["depth"]));
    else if (t == "link") processor.editLink (m["i"], cleanLink (m["source"], m["param"], m["via"]));
    else if (t == "create") maker.start (m, processor.sound(), processor.samples.current(), [this] (var made) { web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "made" }, { "patch", made } })); }, (bool) m["follow"] ? processor.bass() : BassMap());
    else if (t == "phrase") processor.setPhrase (m["v"]);
    else if (t == "song") processor.playPhrase (m["on"]);
    else if (t == "morph") processor.setMorph (m["v"]);
    else if (t == "compose") {
        const auto& a = m["ask"]; const PhraseAsk ask { a["role"], a["mood"], a["root"], a["scale"], m["bars"], (float) (double) a["density"], (float) (double) a["wild"] }; const auto seed = (std::uint32_t) (juce::int64) m["seed"];
        const int cut = m["slices"], low = m["root"];
        if ((bool) m["follow"]) if (const auto bass = processor.bass(); bass.known()) { auto all = compose (ask, seed, bass); for (auto* q : { &all.with, &all.away, &all.back }) if (cut > 0) *q = foldKeys (std::move (*q), low, cut); web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "parts" }, { "bars", all.with.bars }, { "notes", SoundMaker::notes (all.with) }, { "away", SoundMaker::notes (all.away) }, { "awayBars", all.away.bars }, { "back", SoundMaker::notes (all.back) } })); return; }
        auto p = m["notes"].isArray() ? vary (processor.phrase (m["show"] == var (1) ? "away" : m["show"] == var (2) ? "back" : "notes"), ask, seed) : compose (ask, seed); if (const int n = m["slices"]; n > 0) p = foldKeys (std::move (p), m["root"], n); web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "phrase" }, { "bars", p.bars }, { "notes", SoundMaker::notes (p) } }));
    }
    else if (t == "midi") midi (m["name"].toString(), m["drag"], m["song"]);
    else if (t == "bassfile") { juce::MemoryOutputStream d; if (juce::Base64::convertFromBase64 (d, m["data"].toString())) maker.hear (d.getMemoryBlock(), (double) m["rate"], processor.tempo(), [this, from = m["name"].toString().substring (0, 120)] (String text) { heard (text, from); }); }
    else if (t == "bassbrowse") {
        chooser = std::make_unique<juce::FileChooser> ("A bass, or the whole song", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) { const auto f = c.getResult(); if (f == juce::File()) { sendBass(); return; } maker.hear (f, processor.tempo(), [this, f] (String text) { heard (text, f.getFileName()); }); });
    }
    else if (t == "bassset") processor.setBass (m["text"].toString(), m["name"].toString().substring (0, 120), false);
    else if (t == "bassclear") processor.clearBass();
    else if (t == "blend") { if (const auto s = processor.morphSound()) web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "blended" }, { "patch", SoundMaker::pack (blend (processor.sound(), *s, processor.value (P_MORPH))) } })); }
    else if (t == "resample") maker.record ({ processor.sound(), processor.morphSound(), processor.samples.current(), processor.phrase(), processor.tempo(), juce::jlimit (44100., 96000., processor.getSampleRate()), m["name"].toString().substring (0, 40) }, processor.samples, [this] (var v) { web->emitEventIfBrowserIsVisible ("host", v.isObject() ? v : object ({ { "t", "resampled" }, { "text", String::fromUTF8 ("Un autre son est en cours de fabrication.") } })); });
    else if (t == "sampleback") { if (! processor.samples.goBack (m["key"])) web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "error" }, { "text", String::fromUTF8 ("L'audio de ce son n'est plus en m\xc3\xa9moire.") } })); }
    else if (t == "tools") processor.setTools (m["v"]);
    else if (t == "history") {                                      // only what changed: `drop` old sounds leave, then some places are written
        auto& h = processor.history; h.removeRange (0, (int) m["drop"]); const int size = juce::jlimit (0, 64, (int) m["size"]); h.resize (size); processor.historyAt = juce::jlimit (-1, size - 1, (int) m["now"]);
        if (const auto* all = m["put"].getArray()) for (auto& x : *all) if (const auto* a = x.getArray(); a != nullptr && a->size() == 2) if (const int i = a->getReference (0); i >= 0 && i < size) h.set (i, a->getReference (1));
    }
    else if (t == "ready") { ready = true; processor.takeFullRefresh(); processor.takeChangesForUi(); sendInit(); processor.samples.takeChanged(); sendSample(); sendLibrary(); sendUpdate(); updater->check(); }
    else if (t == "update") updater->install();
    else if (t == "focus") { keyboard.setTyping (false); keyboard.giveBack(); }
    else if (t == "typing") keyboard.setTyping (m["on"]);
    else if (t == "seen") seen = true;
    else if (t == "load") { const auto* a = m["state"].getArray(); if (a == nullptr || a->size() != P_COUNT) return; std::array<float, P_COUNT> v; for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = (float) (double) a->getReference (i); processor.loadPreset (v, m["name"].toString()); }
    else if (t == "menu") {                                         // the host's own menu: in FL Studio, "Link to controller", "Create automation clip"...
        if (auto* c = getHostContext()) if (auto* h = processor.hostParameter (m["i"])) if (auto menu = c->getContextMenuForParameter (h)) menu->showNativeMenu ({ (int) m["x"], (int) m["y"] });
    }
    else if (t == "browse") {
        chooser = std::make_unique<juce::FileChooser> ("Import a sample", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) processor.samples.loadFile (c.getResult()); });
    }
    else if (t == "file") { juce::MemoryOutputStream d; if (juce::Base64::convertFromBase64 (d, m["data"].toString())) processor.samples.loadMemory (d.getMemoryBlock(), m["name"].toString().substring (0, 120)); }
    else if (t == "save" || t == "open" || t == "remove" || t == "rename" || t == "favs" || t == "folder" || t == "import") sound (t, m);
    else if (t == "demo") processor.samples.loadDemo();
    else if (t == "clear") processor.samples.clear();
    else if (t == "slices") { std::vector<int> v; if (const auto* a = m["slices"].getArray()) for (auto& x : *a) v.push_back ((int) x); processor.samples.setSlices (std::move (v)); }
    else if (t == "detect") processor.samples.detect ((float) (double) m["s"]);
    else if (t == "peaks") web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "peaks" }, { "a", m["a"] }, { "b", m["b"] }, { "d", processor.samples.peaks (m["a"], m["b"], m["n"]) } }));
    else processor.event (m);
}
void VortexEditor::heard (const String& text, const String& from) { if (text.isEmpty()) web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "bass" }, { "failed", true }, { "v", processor.bassVar() } })); else { processor.setBass (text, from, false); sendBass(); } }
void VortexEditor::sendBass() { processor.takeBassChanged(); web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "bass" }, { "v", processor.bassVar() } })); }
void VortexEditor::midi (const String& name, bool drag, bool whole) {                  // the phrase as a file: handed to the host by the mouse, or put away in the user's documents
    const auto p = processor.phrase(); if (p.notes.empty()) return; const auto plan = processor.bass().plan(); const auto data = whole && ! plan.empty() ? midiFile (alongSong (processor.phraseParts(), plan), (int) plan.size() * 4 * kTicks, processor.tempo(), "VORTEX") : midiFile (p, processor.tempo(), "VORTEX"); const auto folder = drag ? juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("VORTEX") : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VORTEX").getChildFile ("MIDI"); folder.createDirectory();
    const auto clean = juce::File::createLegalFileName (name.substring (0, 60)), stem = clean.isEmpty() ? String ("VORTEX") : clean; const auto file = drag ? folder.getChildFile (stem + ".mid") : folder.getNonexistentChildFile (stem, ".mid");
    if (! file.replaceWithData (data.data(), data.size())) { web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "error" }, { "text", String::fromUTF8 ("Le fichier MIDI n'a pas pu \xc3\xaatre \xc3\xa9" "crit.") } })); return; }
    if (drag) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this); else file.revealToUser();
}
void VortexEditor::sound (const String& t, const var& m) {
    const auto file = m["file"].toString(), name = m["name"].toString().trim().substring (0, 60); const auto fail = [this] (const char* text) { web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "error" }, { "text", String::fromUTF8 (text) } })); };
    if (t == "favs") { library.setFavourites (m["list"]); return; }
    if (t == "open") { if (! processor.openPatch (library.read (file))) fail ("Ce son est illisible."); return; }
    if (t == "folder") { library.folder().createDirectory(); library.folder().revealToUser(); return; }
    if (t == "import") {
        chooser = std::make_unique<juce::FileChooser> ("Import VORTEX sounds", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems, [this, fail] (const juce::FileChooser& c) { bool all = true; for (const auto& f : c.getResults()) all = library.import (f).isNotEmpty() && all; if (! all) fail ("Un fichier n'est pas un son de VORTEX."); sendLibrary(); }); return;
    }
    if (t == "save") { if (library.save (processor.patch(), name, m["category"].toString())) processor.setPresetName (name, true); else fail ("Le son n'a pas pu \xc3\xaatre enregistr\xc3\xa9."); }
    else if (t == "rename") { if (library.rename (file, name)) processor.setPresetName (name, false); else fail ("Le son n'a pas pu \xc3\xaatre renomm\xc3\xa9."); }
    else if (! library.remove (file)) fail ("Le son n'a pas pu \xc3\xaatre supprim\xc3\xa9.");
    sendInit(); sendLibrary();
}
void VortexEditor::timerCallback() {
    if (auto* peer = getPeer()) keyboard.watch (peer->getNativeHandle());
    if (! web || ! ready) return; if (processor.takeFullRefresh()) { processor.takeChangesForUi(); sendInit(); return; }
    if (processor.samples.takeChanged()) { if (const auto e = processor.samples.takeError(); e.isNotEmpty()) web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "error" }, { "text", e } })); else sendSample(); }
    if (processor.takeBassChanged()) sendBass();
    if (const auto changed = processor.takeChangesForUi(); ! changed.empty()) { juce::Array<var> l; for (int i : changed) { l.add (i); l.add ((double) processor.value (i)); } web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "changes" }, { "list", l } })); }
    sendSnap();
}
/** The live picture: meters, then the last samples in 16 bits. One at a time: a window that is slow to draw, or a busy host, must never have old pictures waiting in line. Nothing is sent while nothing changes. */
void VortexEditor::sendSnap() {
    if (! seen && ++waited < 30) return; if (! isShowing()) return;
    const auto& e = processor.audioEngine(); std::array<float, Engine::kMeters + 1> f {}; e.meters (f.data()); f.back() = processor.phrasePlace(); std::array<std::int16_t, Engine::kScope> x; const int at = e.scopePos(); bool quiet = true;
    for (int i = 0; i < Engine::kScope; ++i) { const auto v = (std::int16_t) juce::roundToInt (32767 * juce::jlimit (-1.f, 1.f, e.scope()[(at + i) % Engine::kScope].load (std::memory_order_relaxed))); x[(size_t) i] = v; quiet = quiet && v == 0; }
    if (f[0] < 1e-5f) f[0] = 0; if (f[1] < 1e-5f) f[1] = 0; std::vector<char> now (sizeof f + sizeof x); std::memcpy (now.data(), f.data(), sizeof f); std::memcpy (now.data() + sizeof f, x.data(), sizeof x);
    if (quiet && now == lastSnap) return; lastSnap.swap (now); seen = false; waited = 0;
    web->emitEventIfBrowserIsVisible ("snap", object ({ { "m", juce::Base64::toBase64 (f.data(), sizeof f) }, { "s", juce::Base64::toBase64 (x.data(), sizeof x) } }));
}

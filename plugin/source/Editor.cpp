#include "Editor.h"
#include "BinaryData.h"
#include "Focus.h"
using namespace singular;
using juce::String; using juce::var;

static juce::File dataFolder() {
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    f = f.getChildFile ("Application Support");
   #endif
    return f.getChildFile ("SINGULAR");
}
static var object (std::initializer_list<std::pair<const char*, var>> l) { auto* o = new juce::DynamicObject(); for (auto& [k, v] : l) o->setProperty (k, v); return var (o); }

SingularEditor::SingularEditor (SingularProcessor& p) : AudioProcessorEditor (p), processor (p), skull (juce::ImageCache::getFromMemory (BinaryData::skull_png, BinaryData::skull_pngSize)) {
    using Web = juce::WebBrowserComponent;
    const juce::Colour background (0xff0d1114);
    const auto options = Web::Options()
       #if JUCE_WINDOWS
        .withBackend (Web::Options::Backend::webview2)
       #endif
        .withWinWebView2Options (Web::Options::WinWebView2().withUserDataFolder (dataFolder().getChildFile ("WebView")).withStatusBarDisabled().withBackgroundColour (background))
        .withNativeIntegrationEnabled()
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withEventListener ("msg", [this] (var v) { receive (v); })
        .withResourceProvider ([] (const String& path) -> std::optional<Web::Resource> {
            if (path != "/" && path != "/index.html") return std::nullopt;
            const auto* d = reinterpret_cast<const std::byte*> (BinaryData::index_html);
            return Web::Resource { { d, d + BinaryData::index_htmlSize }, "text/html; charset=utf-8" };
        });
    if (Web::areOptionsSupported (options)) { web = std::make_unique<Web> (options); addAndMakeVisible (*web); web->goToURL (Web::getResourceProviderRoot()); }
    else { help.setButtonText (juce::CharPointer_UTF8 ("Install Microsoft Edge WebView2")); help.setURL (juce::URL ("https://developer.microsoft.com/microsoft-edge/webview2/#download")); help.setColour (juce::HyperlinkButton::textColourId, juce::Colour (0xff5ff0b6)); addAndMakeVisible (help); }
    int w = processor.editorWidth, h = processor.editorHeight; // read first: setting the limits already calls resized()
    if (w == 0) {                                              // first opening: as large as is comfortable on this screen
        const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay(); const auto area = d != nullptr ? d->userArea : juce::Rectangle<int> (1440, 900);
        const float k = juce::jmin (1.f, .94f * (float) area.getWidth() / 1360.f, .86f * (float) area.getHeight() / 850.f);
        w = juce::roundToInt (1360 * k); h = juce::roundToInt (850 * k);
    }
    setResizable (true, true); setResizeLimits (900, 560, 2880, 1800); setSize (w, h);
    startTimerHz (40); updater->addChangeListener (this);
}
SingularEditor::~SingularEditor() { stopTimer(); updater->removeChangeListener (this); processor.endGestures(); processor.localPlay = false; }

void SingularEditor::resized() {
    processor.editorWidth = getWidth(); processor.editorHeight = getHeight();
    if (web) web->setBounds (getLocalBounds()); else help.setBounds (getLocalBounds().withSizeKeepingCentre (520, 34).translated (0, getHeight() / 5));
}
void SingularEditor::paint (juce::Graphics& g) {
    g.fillAll (juce::Colour (0xff0d1114));
    if (web) return;
    auto b = getLocalBounds().toFloat(); g.drawImage (skull, b.removeFromTop (b.getHeight() * .55f).reduced (40), juce::RectanglePlacement::centred);
    g.setColour (juce::Colour (0xffe6eeec)); g.setFont (juce::FontOptions (18.f));
    g.drawFittedText ("SINGULAR is playing, but its interface needs the free Microsoft Edge WebView2 component.\nInstall it, then reopen this window.", b.removeFromTop (70).toNearestInt(), juce::Justification::centred, 3);
}

void SingularEditor::sendInit() {
    const auto s = processor.snapshot(); juce::Array<var> values; for (auto v : s.values) values.add ((double) v);
    auto preset = PresetFormat::toVar (s); auto* store = new juce::DynamicObject();
    for (const auto& f : dataFolder().getChildFile ("Store").findChildFiles (juce::File::findFiles, false, "*.json")) store->setProperty (juce::Identifier (f.getFileNameWithoutExtension()), f.loadFileAsString());
    web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "init" }, { "state", values }, { "preset", preset }, { "dirty", s.info.dirty }, { "store", var (store) }, { "standalone", juce::JUCEApplicationBase::isStandaloneApp() } }));
}

void SingularEditor::receive (const var& m) {
    const auto t = m["t"].toString();
    if (t == "p") processor.editParam (m["i"], (float) (double) m["v"]);
    else if (t == "end") processor.endGestures();
    else if (t == "ready") { ready = true; processor.takeFullRefresh(); processor.takeChangesForUi(); sendInit(); sendUpdate(); }
    else if (t == "focus") { if (auto* peer = getPeer(); peer != nullptr && ! juce::JUCEApplicationBase::isStandaloneApp()) giveKeyboardToHost (peer->getNativeHandle()); }
    else if (t == "update") { if (m["what"].toString() == "install") updater->install(); else updater->check(); }
    else if (t == "load") {
        PresetState s = processor.snapshot(); const auto* a = m["state"].getArray(); if (a == nullptr || a->size() != P_COUNT) return;
        for (int i = 0; i < P_COUNT; ++i) s.values[(size_t) i] = (float) (double) a->getReference (i);
        sanitise (s.values.data()); processor.loadPreset (s, true);
    }
    else if (t == "table") { const int slot = m["slot"]; if (slot >= 0 && slot < kUserTables) processor.setUserTable (slot, PresetFormat::tableFromVar (m["table"])); }
    else if (t == "info") {
        PresetInfo i; i.name = m["name"].toString().substring (0, 60); i.category = m["category"].toString(); i.description = m["description"].toString(); i.preview = m["preview"]; i.dirty = m["dirty"];
        if (const auto* a = m["tags"].getArray()) for (auto& x : *a) i.tags.add (x.toString());
        processor.setInfo (i);
    }
    else if (t == "menu") {                                      // the host's own menu for a parameter: in FL Studio, "Link to controller", "Create automation clip"...
        const int i = m["i"]; std::unique_ptr<juce::HostProvidedContextMenu> menu;
        if (auto* c = getHostContext()) if (auto* h = processor.hostParameter (i)) menu = c->getContextMenuForParameter (h);
        if (menu != nullptr) menu->showNativeMenu ({ (int) m["x"], (int) m["y"] });
        else web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "nomenu" }, { "i", i } }));
    }
    else if (t == "transport") processor.setLocalPlay (m["play"], juce::jlimit (20.0, 400.0, (double) m["bpm"]));
    else if (t == "store") {
        const auto k = m["k"].toString(); if (k.isEmpty() || ! k.containsOnly ("abcdefghijklmnopqrstuvwxyz")) return;
        const auto folder = dataFolder().getChildFile ("Store"); folder.createDirectory(); folder.getChildFile (k + ".json").replaceWithText (m["v"].toString());
    }
    else if (t == "export") saveFile (m["name"].toString(), m["text"].toString(), m["binary"]);
    else processor.event (m);
}
void SingularEditor::sendUpdate() {
    if (! web || ! ready) return; const auto s = updater->status(); static const char* const names[] { "idle", "available", "downloading", "ready", "failed" };
    web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "update" }, { "state", names[(int) s.state] }, { "version", s.version }, { "progress", s.progress }, { "message", s.message } }));
}
void SingularEditor::saveFile (const String& name, const String& text, bool binary) {
    const auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> ("Export", folder.getChildFile (juce::File::createLegalFileName (name)), "*" + juce::File (folder.getChildFile (juce::File::createLegalFileName (name))).getFileExtension());
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [text, binary] (const juce::FileChooser& c) {
        const auto f = c.getResult(); if (f == juce::File()) return;
        if (! binary) { f.replaceWithText (text); return; }
        juce::MemoryOutputStream data; if (juce::Base64::convertFromBase64 (data, text)) f.replaceWithData (data.getData(), data.getDataSize());
    });
}

void SingularEditor::timerCallback() {
    processor.collectTables();
    if (! web || ! ready) return;
    if (processor.takeFullRefresh()) { processor.takeChangesForUi(); sendInit(); return; }
    if (const auto changed = processor.takeChangesForUi(); ! changed.empty()) { juce::Array<var> l; for (int i : changed) { l.add (i); l.add ((double) processor.value (i)); } web->emitEventIfBrowserIsVisible ("host", object ({ { "t", "changes" }, { "list", l } })); }

    // display data, packed: modulated values, sources, meters, the light of each key, then the recent output for the scopes
    const auto& e = processor.audioEngine(); constexpr int head = P_COUNT + SrcCount + Engine::kMeters + 128 + 17;
    std::array<float, head> f {}; std::copy_n (e.liveNorms(), P_COUNT, f.begin()); std::copy_n (e.liveSources(), (int) SrcCount, f.begin() + P_COUNT);
    e.meters (f.data() + P_COUNT + SrcCount); std::copy_n (e.noteLights(), 128, f.end() - 145); std::copy_n (e.noteStarts(), 17, f.end() - 17);
    std::array<juce::int16, Engine::kScopeSize> s; const int start = e.scopePos(); for (int i = 0; i < Engine::kScopeSize; ++i) s[(size_t) i] = (juce::int16) juce::roundToInt (juce::jlimit (-1.f, 1.f, e.scope()[(start + i) % Engine::kScopeSize]) * 32767.f);
    web->emitEventIfBrowserIsVisible ("snap", object ({ { "f", juce::Base64::toBase64 (f.data(), sizeof f) }, { "s", juce::Base64::toBase64 (s.data(), sizeof s) }, { "sr", processor.getSampleRate() }, { "bpm", processor.hostBpm.load() }, { "play", processor.hostPlaying.load() }, { "local", processor.localPlay.load() } }));
}

#include "Editor.h"
#include "BinaryData.h"
#include "Focus.h"
using namespace kbb; using juce::String; using juce::var;
static constexpr int kWidth = 1344, kHeight = 756;
static var object (std::initializer_list<std::pair<const char*, var>> l) { auto* o = new juce::DynamicObject(); for (auto& [k, v] : l) o->setProperty (k, v); return var (o); }

KbbEditor::KbbEditor (KbbProcessor& p) : AudioProcessorEditor (p), processor (p) {
   #if JUCE_WEB_BROWSER
    using Web = juce::WebBrowserComponent; auto data = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    data = data.getChildFile ("Application Support");
   #endif
    const auto options = Web::Options()
       #if JUCE_WINDOWS
        .withBackend (Web::Options::Backend::webview2)
       #endif
        .withWinWebView2Options (Web::Options::WinWebView2().withUserDataFolder (data.getChildFile ("KICK BASS BOOSTER").getChildFile ("WebView")).withStatusBarDisabled().withBackgroundColour (juce::Colour (0xff080607)))
        .withNativeIntegrationEnabled().withKeepPageLoadedWhenBrowserIsHidden().withEventListener ("msg", [this] (var v) { receive (v); })
        .withResourceProvider ([] (const String& path) -> std::optional<Web::Resource> { if (path != "/" && path != "/index.html") return std::nullopt; const auto* d = reinterpret_cast<const std::byte*> (BinaryData::plugin_html); return Web::Resource { { d, d + BinaryData::plugin_htmlSize }, "text/html; charset=utf-8" }; });
    if (Web::areOptionsSupported (options)) { web = std::make_unique<Web> (options); addAndMakeVisible (*web); web->goToURL (Web::getResourceProviderRoot()); }
    else
   #endif
    { help.setButtonText ("Install Microsoft Edge WebView2"); help.setURL (juce::URL ("https://developer.microsoft.com/microsoft-edge/webview2/#download")); help.setColour (juce::HyperlinkButton::textColourId, juce::Colour (0xffe9dfcd)); addAndMakeVisible (help); }
    int w = processor.editorWidth;                              // read first: setting the limits already calls resized()
    if (w <= 0) { const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay(); const auto area = d != nullptr ? d->userBounds.toFloat() : juce::Rectangle<float> (1440, 900); w = juce::roundToInt (kWidth * juce::jmin (1.f, .94f * area.getWidth() / kWidth, .86f * area.getHeight() / kHeight)); }
    setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) kWidth / kHeight); setResizeLimits (960, 540, 2688, 1512); setSize (w, w * kHeight / kWidth); startTimerHz (40);
}
KbbEditor::~KbbEditor() { stopTimer(); processor.endGestures(); processor.play (false); processor.playNote (-1, 0); }
void KbbEditor::resized() {
    processor.editorWidth = getWidth(); help.setBounds (getLocalBounds().withSizeKeepingCentre (520, 34).translated (0, 60));
   #if JUCE_WEB_BROWSER
    if (web) web->setBounds (getLocalBounds());
   #endif
}
void KbbEditor::paint (juce::Graphics& g) {
    g.fillAll (juce::Colour (0xff080607)); if (! help.isVisible()) return; g.setColour (juce::Colour (0xffe9dfcd)); g.setFont (juce::FontOptions (18.f));
    g.drawFittedText ("KICK BASS BOOSTER is playing, but its interface needs the free Microsoft Edge WebView2 component.\nInstall it, then reopen this window.", getLocalBounds().withSizeKeepingCentre (getWidth() - 60, 80), juce::Justification::centred, 3);
}
void KbbEditor::send (const var& v) {
   #if JUCE_WEB_BROWSER
    if (web) web->emitEventIfBrowserIsVisible ("host", v);
   #else
    juce::ignoreUnused (v);
   #endif
}
void KbbEditor::sendAll() {
    juce::Array<var> values; for (int i = 0; i < P_COUNT; ++i) values.add ((double) processor.value (i));
    send (object ({ { "t", "init" }, { "table", String::fromUTF8 (describeJson().c_str()) }, { "state", values }, { "names", processor.names() }, { "playing", processor.playing() }, { "patterns", juce::Array<var> { processor.pattern (0), processor.pattern (1), processor.pattern (2), processor.pattern (3) } }, { "samples", juce::Array<var> { processor.samples.describe (0), processor.samples.describe (1) } } }));
}
void KbbEditor::receive (const var& m) {
    const auto t = m["t"].toString();
    if (t == "p") processor.editParam (m["i"], (float) (double) m["v"]);
    else if (t == "end") processor.endGestures();
    else if (t == "on") processor.playNote (juce::jlimit (0, 127, (int) m["n"]), (float) (double) m["v"]);
    else if (t == "off") processor.playNote (-1, 0);
    else if (t == "play") processor.play (m["on"]);
    else if (t == "names") processor.setNames (m["names"]);
    else if (t == "load") { const auto* a = m["state"].getArray(); if (a == nullptr || a->size() != P_COUNT) return; KbbProcessor::Values v; for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = (float) (double) a->getReference (i); processor.load (v); }
    else if (t == "picture") {
        const auto what = m["what"].toString(); const auto v = processor.values(); const auto p = what == "kick" ? previewKick (v.data(), processor.samples.current (0)) : previewBass (v.data(), processor.tempo(), processor.samples.current (1));
        juce::Array<var> d; d.ensureStorageAllocated (3300); const auto add = [&d] (const auto& list) { for (float x : list) d.add ((double) x); }; add (p.wave); add (p.pitch); add (p.amp); add (p.spectrum); d.add ((double) p.seconds); d.add ((double) p.strongest);
        send (object ({ { "t", "picture" }, { "what", what }, { "data", d } }));
    }
    else if (t == "pattern") processor.setPattern ((int) m["slot"], m["data"]);
    else if (t == "export") exportLoop (juce::jlimit (0, 3, (int) m["what"]));
    else if (t == "import") {
        const int slot = m["slot"]; if (slot < 0 || slot > 1) return;
        chooser = std::make_unique<juce::FileChooser> (slot == 0 ? "Import a kick" : "Import a bass", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, slot] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) processor.samples.loadFile (slot, c.getResult()); });
    }
    else if (t == "file") { const int slot = m["slot"]; juce::MemoryOutputStream d; if ((slot == 0 || slot == 1) && juce::Base64::convertFromBase64 (d, m["data"].toString())) processor.samples.loadMemory (slot, d.getMemoryBlock(), m["name"].toString().substring (0, 120)); }
    else if (t == "remove") { const int slot = m["slot"]; if (slot == 0 || slot == 1) processor.samples.clear (slot); }
    else if (t == "menu") {                                     // the host's own menu: in FL Studio, "Link to controller", "Create automation clip"...
        if (auto* c = getHostContext()) if (auto* h = processor.hostParameter (m["i"])) if (auto menu = c->getContextMenuForParameter (h)) menu->showNativeMenu ({ (int) m["x"], (int) m["y"] });
    }
    else if (t == "focus") { if (auto* peer = getPeer()) giveKeyboardToHost (peer->getNativeHandle()); }
    else if (t == "ready") { ready = true; processor.takeFullRefresh(); processor.takeChangesForUi(); sendAll(); }
}
void KbbEditor::exportLoop (int what) {
    if (processor.value (G_GROOVE) == 0) { send (object ({ { "t", "error" }, { "text", "Choose a pattern first" } })); return; }
    const double bpm = processor.tempo(), rate = processor.getSampleRate() > 0 ? processor.getSampleRate() : 48000; const String name = String (std::array { "Kick", "Bass", "Kick and bass", "Full pattern" }[(size_t) what]) + " " + String (bpm, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " BPM.wav";
    chooser = std::make_unique<juce::FileChooser> ("Export the loop", juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (name), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this, what, bpm, rate] (const juce::FileChooser& c) {
        const auto file = c.getResult(); if (file == juce::File()) return; const bool ok = processor.exportLoop (file.withFileExtension ("wav"), what, bpm, rate); send (object ({ { "t", "error" }, { "text", ok ? "Saved: " + file.getFileName() : "This file could not be written" } }));
    });
}
void KbbEditor::timerCallback() {
    if (! ready) return;
    if (processor.takeFullRefresh()) { processor.takeChangesForUi(); sendAll(); }
    if (const auto changed = processor.takeChangesForUi(); ! changed.empty()) { juce::Array<var> list; for (int i : changed) list.add (juce::Array<var> { i, (double) processor.value (i) }); send (object ({ { "t", "p" }, { "list", list } })); }
    if (const int in = processor.samples.takeImported()) for (int k = 0; k < 2; ++k) if (in >> k & 1) send (object ({ { "t", "imported" }, { "slot", k }, { "sample", processor.samples.describe (k) } }));
    if (const auto e = processor.samples.takeError(); e.isNotEmpty()) send (object ({ { "t", "error" }, { "text", e } }));
    float v[Engine::kMeters]; processor.meters (v); juce::Array<var> d; for (float x : v) d.add ((double) x); send (object ({ { "t", "m" }, { "d", d }, { "bpm", processor.tempo() } }));
}

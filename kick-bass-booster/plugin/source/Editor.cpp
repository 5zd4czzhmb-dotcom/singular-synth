#include "Editor.h"
#include "BinaryData.h"
#include "Focus.h"
#include "Script.h"
#include <kbb/Make.h>
#include <kbb/Spectrum.h>
using namespace kbb; using juce::String; using juce::var;
#if KBB_TRACE && JUCE_WEB_BROWSER
// Only in a build made to look for a fault: what the page and the browser say goes to the terminal.
struct TracedWeb : juce::WebBrowserComponent {
    using WebBrowserComponent::WebBrowserComponent;
    static void say (const String& s) { std::fprintf (stderr, "TRACE %8.2f %s\n", juce::Time::getMillisecondCounterHiRes() / 1000, s.toRawUTF8()); }
    bool pageAboutToLoad (const String& url) override { say ("about to load " + url); return true; }
    void pageFinishedLoading (const String& url) override { say ("finished " + url); evaluateJavascript ("JSON.stringify([document.readyState, document.title, document.body && document.body.children.length, typeof kickBass, innerWidth, innerHeight, navigator.userAgent, String(window.__faults || ''), String(window.__slow || '')])", [] (EvaluationResult r) { say (r.getResult() != nullptr ? r.getResult()->toString() : r.getError() != nullptr ? r.getError()->message : String ("nothing")); }); }
    bool pageLoadHadNetworkError (const String& why) override { say ("error " + why); return true; }
};
#endif
/** Whether a sample of this slot is of use here: 0 the kick, 1 the bass. */
static bool ours (int slot) { return slot >= 0 && slot < 2 && (! part::alone || slot == part::lane); }
static constexpr int kWidth = 1344, kHeight = 896;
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
        .withWinWebView2Options (Web::Options::WinWebView2().withUserDataFolder (data.getChildFile (KBB_NAME).getChildFile ("WebView")).withStatusBarDisabled().withBackgroundColour (juce::Colour (0xff080607)))
        .withNativeIntegrationEnabled().withKeepPageLoadedWhenBrowserIsHidden().withEventListener ("msg", [this] (var v) { receive (v); })
        .withResourceProvider ([] (const String& path) -> std::optional<Web::Resource> { if (path != "/" && path != "/index.html") return std::nullopt; const auto* d = reinterpret_cast<const std::byte*> (BinaryData::plugin_html); return Web::Resource { { d, d + BinaryData::plugin_htmlSize }, "text/html; charset=utf-8" }; });
    if (Web::areOptionsSupported (options)) { 
       #if KBB_TRACE
        web = std::make_unique<TracedWeb> (options.withUserScript (String ("window.__faults = []; window.__slow = []; addEventListener('error', (e) => __faults.push(e.message + ' ' + e.lineno)); addEventListener('unhandledrejection', (e) => __faults.push(String(e.reason)));"
            "for (const n of ['DOMContentLoaded', 'load']) addEventListener(n, () => __slow.push(n + ' ' + Math.round(performance.now()))); { let was = performance.now(); const beat = (why) => { const now = performance.now(); if (now - was > 300) __slow.push(why + ' ' + Math.round(was) + ' to ' + Math.round(now)); was = now; }; setInterval(() => beat('stuck'), 50); let first = 0; const see = () => { if (first++ < 3) __slow.push('frame ' + Math.round(performance.now())); beat('stuck'); requestAnimationFrame(see); }; requestAnimationFrame(see); }")
            + (juce::SystemStats::getEnvironmentVariable ("KBB_TRIAL", {}).contains ("nogl") ? "{ const was = HTMLCanvasElement.prototype.getContext; HTMLCanvasElement.prototype.getContext = function (k, ...r) { return k.startsWith('webgl') ? null : was.call(this, k, ...r); }; }" : "")
            + (juce::SystemStats::getEnvironmentVariable ("KBB_TRIAL", {}).contains ("smart") ? "addEventListener('DOMContentLoaded', () => setTimeout(() => { remember(); set(index.k_end, get('k_end') * 1.12); set(index.b_level, get('b_level') + 8); endEdit(); go('mix'); $('#srun').click(); }, 4000));" : "")
            + (juce::SystemStats::getEnvironmentVariable ("KBB_TRIAL", {}).contains ("flat") ? "addEventListener('DOMContentLoaded', () => { const e = document.createElement('style'); e.textContent = '.panel::before{filter:none!important}'; document.head.append(e); });" : "")
            + (juce::SystemStats::getEnvironmentVariable ("KBB_TRIAL", {}).contains ("plain") ? "addEventListener('DOMContentLoaded', () => { const e = document.createElement('style'); e.textContent = '*,*::before,*::after{filter:none!important;backdrop-filter:none!important;box-shadow:none!important;text-shadow:none!important;mask:none!important;-webkit-mask:none!important;animation:none!important}'; document.head.append(e); });" : "")));
       #else
        web = std::make_unique<Web> (options);
       #endif
         addAndMakeVisible (*web); web->goToURL (Web::getResourceProviderRoot()); }
    else
   #endif
    { help.setButtonText ("Install Microsoft Edge WebView2"); help.setURL (juce::URL ("https://developer.microsoft.com/microsoft-edge/webview2/#download")); help.setColour (juce::HyperlinkButton::textColourId, juce::Colour (0xffe9dfcd)); addAndMakeVisible (help); }
    int w = processor.editorWidth;                              // read first: setting the limits already calls resized()
    if (w <= 0) { const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay(); const auto area = d != nullptr ? d->userBounds.toFloat() : juce::Rectangle<float> (1440, 900); w = juce::jmax (960, juce::roundToInt (kWidth * juce::jmin (1.f, .94f * area.getWidth() / kWidth, .86f * area.getHeight() / kHeight))); }   // never under the smallest size allowed below
    else if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) w = juce::jmax (960, juce::jmin (w, juce::roundToInt (d->logicalBounds.getHeight() * kWidth / kHeight)));      // the window of a project made before 0.11 was less tall
    setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) kWidth / kHeight); setResizeLimits (960, 640, 2688, 1792); setSize (w, w * kHeight / kWidth); startTimerHz (40); updater->addChangeListener (this);
}
KbbEditor::~KbbEditor() { stopTimer(); for (auto& a : asked) ++a; updater->removeChangeListener (this); analysis.removeAllJobs (true, 20000); processor.endAudition(); processor.endGestures(); processor.play (false); processor.playNote (-1, 0); }
void KbbEditor::resized() {
    processor.editorWidth = getWidth(); help.setBounds (getLocalBounds().withSizeKeepingCentre (520, 34).translated (0, 60));
   #if JUCE_WEB_BROWSER
    if (web) web->setBounds (getLocalBounds());
   #endif
}
void KbbEditor::paint (juce::Graphics& g) {
    g.fillAll (juce::Colour (0xff080607)); if (! help.isVisible()) return; g.setColour (juce::Colour (0xffe9dfcd)); g.setFont (juce::FontOptions (18.f));
    g.drawFittedText (KBB_NAME " is playing, but its interface needs the free Microsoft Edge WebView2 component.\nInstall it, then reopen this window.", getLocalBounds().withSizeKeepingCentre (getWidth() - 60, 80), juce::Justification::centred, 3);
}
void KbbEditor::send (const var& v) {
   #if JUCE_WEB_BROWSER
    if (web && web->isVisible()) web->evaluateJavascript (hostScript (v));
   #else
    juce::ignoreUnused (v);
   #endif
}
void KbbEditor::sendAll() {
    juce::Array<var> values; for (int i = 0; i < P_COUNT; ++i) values.add ((double) processor.value (i));
    send (object ({ { "t", "init" }, { "table", String::fromUTF8 (describeJson().c_str()) }, { "state", values }, { "names", processor.names() }, { "playing", processor.playing() }, { "scene", processor.sceneNumbers() }, { "patterns", juce::Array<var> { processor.pattern (0), processor.pattern (1), processor.pattern (2), processor.pattern (3) } }, { "samples", juce::Array<var> { processor.samples.describe (0), processor.samples.describe (1) } } }));
}
void KbbEditor::receive (const var& m) {
    const auto t = m["t"].toString();
   #if KBB_TRACE && JUCE_WEB_BROWSER
    TracedWeb::say ("page says " + t);
   #endif
    if (t == "p") processor.editParam (m["i"], (float) (double) m["v"]);
    else if (t == "end") processor.endGestures();
    else if (t == "on") processor.playNote (juce::jlimit (0, 127, (int) m["n"]), (float) (double) m["v"]);
    else if (t == "off") processor.playNote (-1, 0);
    else if (t == "play") processor.play (m["on"]);
    else if (t == "names") processor.setNames (m["names"]);
    else if (t == "load") { const auto* a = m["state"].getArray(); if (a == nullptr || a->size() != P_COUNT) return; KbbProcessor::Values v; for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = (float) (double) a->getReference (i); processor.load (v); }
    else if (t == "picture") {
        const auto what = m["what"].toString(); const auto v = processor.heard(); const auto p = what == "kick" ? previewKick (v.data(), processor.samples.current (0)) : previewBass (v.data(), processor.tempo(), processor.samples.current (1));
        juce::Array<var> d; d.ensureStorageAllocated (3300); const auto add = [&d] (const auto& list) { for (float x : list) d.add ((double) x); }; add (p.wave); add (p.pitch); add (p.amp); add (p.spectrum); d.add ((double) p.seconds); d.add ((double) p.strongest);
        send (object ({ { "t", "picture" }, { "what", what }, { "data", d } }));
    }
    else if (t == "pattern") { if (m["trial"]) processor.tryPattern ((int) m["slot"], m["data"]); else processor.setPattern ((int) m["slot"], m["data"]); }
    else if (t == "hear" || t == "smart" || t == "scores" || t == "make") {      // seconds of work, away from the interface and from the sound. A newer question makes the older one of its kind stop
        const int kind = t == "make" ? 2 : t == "scores" ? 1 : 0, serial = ++asked[kind]; const auto still = [this, kind, serial] { return asked[kind].load() == serial; };
        analysis.addJob ([self = juce::Component::SafePointer<KbbEditor> (this), still, t, m, raw = processor.values(), heard = processor.heard(), bpm = processor.tempo(), loop = processor.patternForExport(), kick = processor.samples.current (0), bass = processor.samples.current (1)] {
            if (! still()) return; const auto& style = styleNamed (m["style"].toString().toStdString()); std::string text;
            if (t == "hear") text = toJson (Hearing::of (heard.data(), bpm, loop, kick, bass), style);
            else if (t == "smart") text = Smart::of (heard.data(), bpm, style, loop, kick, bass, still).json();
            else if (t == "make") { const auto w = m["wish"]; Make::Wish x; x.style = style.id; x.kick = w["kick"]; x.bass = w["bass"]; x.alone = part::alone; x.near = w["near"]; x.wild = w["wild"]; const auto number = [&w] (const char* n) { return (float) (double) w[n]; }; x.intensity = number ("intensity"); x.complexity = number ("complexity"); x.aggression = number ("aggression"); x.organic = number ("organic"); x.clean = number ("clean"); x.variation = number ("variation"); x.type = w["type"]; x.seed = (unsigned) (int) w["seed"]; x.count = juce::jlimit (1, 6, (int) w["count"]); text = Make::json (Make::of (raw.data(), bpm, x, kick, bass, still)); }
            else {
                std::vector<std::vector<std::pair<int, float>>> list; if (const auto* a = m["sounds"].getArray()) for (auto& s : *a) { std::vector<std::pair<int, float>> one; for (int i = 0; i + 1 < s.size(); i += 2) one.push_back ({ (int) s[i], (float) (double) s[i + 1] }); list.push_back (std::move (one)); }
                text = "["; for (const auto& s : scoreAgainst (heard.data(), m["kicks"], list, bpm, style)) { text += text.size() > 1 ? ",[" : "["; text += std::to_string (s.total); for (float p : s.parts) text += "," + std::to_string (p); text += "]"; } text += "]";
            }
            if (still()) juce::MessageManager::callAsync ([self, out = String::fromUTF8 (text.c_str()), t, serial = (int) m["serial"]] { if (self != nullptr) self->send (object ({ { "t", t }, { "data", out }, { "serial", serial } })); }); });
    }
    else if (t == "scene") processor.setScene (m["data"]);
    else if (t == "filter") {                                   // the curve of the real filter with its cutoff at each of these places
        juce::Array<var> curves; if (const auto* a = m["hz"].getArray()) for (int k = 0; k < juce::jmin (6, a->size()); ++k) { juce::Array<var> c; for (float x : filterResponse (processor.heard().data(), juce::jlimit (20.f, 20000.f, (float) (double) a->getReference (k)), juce::jlimit (16, 200, (int) m["count"]))) c.add ((double) x); curves.add (c); }
        send (object ({ { "t", "filter" }, { "curves", curves } }));
    }
    else if (t == "watch") watching = m["on"];
    else if (t == "audition") auditionPreset (m);
    else if (t == "preset-save") {
        auto p = m["preset"]; auto* o = p.getDynamicObject(); if (o == nullptr) return; 
        if (p["own"].isArray()) { auto s = processor.samples.toVar(); juce::Array<var> kept; for (int k = 0; k < 2; ++k) kept.add (p["own"][k] ? s[k] : var (new juce::DynamicObject())); o->setProperty ("samples", kept); } o->removeProperty ("own");
        const auto id = library.save (p); if (id.isEmpty()) send (object ({ { "t", "error" }, { "text", "This preset could not be written" } })); else library.used (id); sendLibrary(); if (id.isNotEmpty()) send (object ({ { "t", "saved" }, { "id", id } }));
    }
    else if (t == "preset-delete") { library.remove (m["id"].toString()); sendLibrary(); }
    else if (t == "favourite") { library.favourite (m["id"].toString(), m["on"]); sendLibrary(); }
    else if (t == "used") { library.used (m["id"].toString()); sendLibrary(); }
    else if (t == "preset-sounds") {                            // the samples that come with a preset of the player's
        const auto p = library.read (m["id"].toString()); for (int k = 0; k < 2; ++k) if (ours (k) && p["samples"][k]["audio"].toString().isNotEmpty()) processor.samples.put (k, p["samples"][k]);
        send (object ({ { "t", "samples" }, { "samples", juce::Array<var> { processor.samples.describe (0), processor.samples.describe (1) } } }));
    }
    else if (t == "preset-export") {
        auto p = library.read (m["id"].toString()); if (p.isVoid()) p = Library::parse (juce::JSON::toString (m["preset"], true)); if (p.isVoid()) return; if (auto* o = p.getDynamicObject()) o->removeProperty ("id");
        chooser = std::make_unique<juce::FileChooser> ("Export the preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (Library::nameOf (p) + ".json"), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this, p] (const juce::FileChooser& c) { const auto f = c.getResult(); if (f == juce::File()) return; const bool ok = f.withFileExtension ("json").replaceWithText (juce::JSON::toString (p, false)); send (object ({ { "t", "error" }, { "text", ok ? "Saved: " + f.getFileName() : "This file could not be written" } })); });
    }
    else if (t == "preset-import") {
        chooser = std::make_unique<juce::FileChooser> ("Import presets", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems, [this] (const juce::FileChooser& c) {
            int good = 0, bad = 0; String last; for (const auto& f : c.getResults()) { const auto p = f.getSize() < 60000000 ? Library::parse (f.loadFileAsString()) : var(); const auto id = p.isVoid() ? String() : library.save (p); if (id.isEmpty()) ++bad; else { ++good; last = id; } } if (good + bad == 0) return;
            sendLibrary(); send (object ({ { "t", "imported-presets" }, { "good", good }, { "bad", bad }, { "id", last } }));
        });
    }
    else if (t == "export") exportLoop (juce::jlimit (0, 3, (int) m["what"]));
    else if (t == "import") {
        const int slot = m["slot"]; if (! ours (slot)) return;
        chooser = std::make_unique<juce::FileChooser> (slot == 0 ? "Import a kick" : "Import a bass", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, slot] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) processor.samples.loadFile (slot, c.getResult()); });
    }
    else if (t == "file") { const int slot = m["slot"]; juce::MemoryOutputStream d; if (ours (slot) && juce::Base64::convertFromBase64 (d, m["data"].toString())) processor.samples.loadMemory (slot, d.getMemoryBlock(), m["name"].toString().substring (0, 120)); }
    else if (t == "remove") { const int slot = m["slot"]; if (slot == 0 || slot == 1) processor.samples.clear (slot); }
    else if (t == "menu") {                                     // the host's own menu: in FL Studio, "Link to controller", "Create automation clip"...
        const int i = m["i"]; const auto* h = processor.hostParameter (i); if (h == nullptr) return; std::unique_ptr<juce::HostProvidedContextMenu> menu;
        if (auto* c = getHostContext()) menu = c->getContextMenuForParameter (h);
        if (menu != nullptr) menu->showNativeMenu ({ (int) m["x"], (int) m["y"] }); else send (object ({ { "t", "nomenu" }, { "i", i } }));
    }
    else if (t == "focus") { if (auto* peer = getPeer()) giveKeyboardToHost (peer->getNativeHandle()); }
    else if (t == "ready") { ready = true; processor.takeFullRefresh(); processor.takeChangesForUi(); sendAll(); sendLibrary(); sendUpdate(); updater->check(); }
    else if (t == "update") updater->install();
}
void KbbEditor::sendUpdate() {
    if (! ready) return; const auto s = updater->status(); static const char* const names[] { "idle", "available", "downloading", "ready", "failed" };
    send (object ({ { "t", "update" }, { "state", names[(int) s.state] }, { "version", s.version }, { "progress", s.progress }, { "text", s.message } }));
}
void KbbEditor::sendLibrary() { librarySeen = library.changed(); send (object ({ { "t", "library" }, { "data", library.all() } })); }
void KbbEditor::auditionPreset (const var& m) {
    processor.endAudition(); const auto* a = m["state"].getArray(); if (a == nullptr || a->size() != P_COUNT) return;
    KbbProcessor::Values v; for (int i = 0; i < P_COUNT; ++i) v[(size_t) i] = (float) (double) a->getReference (i); processor.audition (v); processor.tryPattern ((int) v[G_SLOT], m["pattern"]);
    if (const auto id = m["id"].toString(); id.isNotEmpty()) { const auto p = library.read (id); for (int k = 0; k < 2; ++k) if (ours (k)) processor.samples.audition (k, p["samples"][k]); }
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
    if (++ticks % 80 == 0 && library.changed() != librarySeen) sendLibrary();          // another instance saved something
    if (processor.takeFullRefresh()) { processor.takeChangesForUi(); sendAll(); }
    if (const auto changed = processor.takeChangesForUi(); ! changed.empty()) { juce::Array<var> list; for (int i : changed) list.add (juce::Array<var> { i, (double) processor.value (i) }); send (object ({ { "t", "p" }, { "list", list } })); }
    if (const int in = processor.samples.takeImported()) for (int k = 0; k < 2; ++k) if (in >> k & 1) send (object ({ { "t", "imported" }, { "slot", k }, { "sample", processor.samples.describe (k) } }));
    if (const auto e = processor.samples.takeError(); e.isNotEmpty()) send (object ({ { "t", "error" }, { "text", e } }));
    float v[Engine::kMeters]; processor.meters (v); juce::Array<var> d; for (float x : v) d.add ((double) x); var bands; if (watching && ticks % 2 == 0) { std::array<float, Spectrum::kSamples> last; processor.recent (last.data(), Spectrum::kSamples); juce::Array<var> list; for (float x : Spectrum::of (last.data(), processor.getSampleRate() > 0 ? processor.getSampleRate() : 48000)) list.add ((double) x); bands = list; }
    send (object ({ { "t", "m" }, { "d", d }, { "s", bands }, { "bpm", processor.tempo() } }));
}

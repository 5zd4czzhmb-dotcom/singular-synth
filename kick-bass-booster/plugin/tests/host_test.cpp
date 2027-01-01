// Loads the finished .vst3 the way a DAW does. A second argument also opens the window for that many seconds, with the groove playing.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
#include <thread>
static int failures = 0;
static void check (bool ok, const juce::String& what) { if (! ok) ++failures; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); }
using Plugin = juce::AudioPluginInstance; using Midi = juce::MidiMessage; using Events = std::vector<std::pair<int, Midi>>;
struct Clock final : juce::AudioPlayHead { double bpm = 150, ppq = 0; bool playing = false; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i; } };
struct Take {
    std::vector<float> x;
    float peak (size_t from = 0, size_t to = ~size_t {}) const { float p = 0; for (size_t i = from; i < std::min (to, x.size()); ++i) p = std::max (p, std::abs (x[i])); return p; }
    size_t first (float level) const { size_t i = 0; while (i < x.size() && std::abs (x[i]) < level) ++i; return i; }
    double hz (double sr, size_t from, size_t to) const { double a = -1, b = 0; int n = 0; for (size_t i = from + 1; i < std::min (to, x.size()); ++i) if (x[i - 1] < 0 && x[i] >= 0) { b = (double) i - 1 + x[i - 1] / (double) (x[i - 1] - x[i]); if (a < 0) a = b; else ++n; } return n > 0 ? n * sr / (b - a) : 0; }
};
static Take run (Plugin& p, Clock& c, double sr, int block, double seconds, const Events& events = {}) {
    juce::AudioBuffer<float> b (std::max (2, p.getTotalNumOutputChannels()), block); Take t; const int total = (int) (seconds * sr);
    for (int at = 0; at < total; at += block) { b.clear(); juce::MidiBuffer m; for (auto& [when, e] : events) if (when >= at && when < at + block) m.addEvent (e, when - at); p.processBlock (b, m); t.x.insert (t.x.end(), b.getReadPointer (0), b.getReadPointer (0) + block); if (c.playing) c.ppq += block / sr * c.bpm / 60; }
    return t;
}
static juce::AudioProcessorParameter& find (Plugin& p, const juce::String& name) { for (auto* x : p.getParameters()) if (x->getName (100) == name) return *x; check (false, "parameter " + name); return *p.getParameters()[0]; }
static void put (Plugin& p, const juce::String& name, const juce::String& value) { auto& x = find (p, name); x.setValue (x.getValueForText (value)); }
static Midi on (int n, float v = 1) { return Midi::noteOn (1, n, v); } static Midi off (int n) { return Midi::noteOff (1, n); }

int main (int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui; if (argc < 2) return 2;
    juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> found; format.findAllTypesForFile (found, argv[1]);
    check (found.size() == 1 && found[0]->isInstrument, "found as one instrument: " + (found.isEmpty() ? juce::String ("nothing") : found[0]->name + ", " + found[0]->category)); if (found.isEmpty()) return 1;
    Clock clock; juce::String error;
    const auto make = [&] (double sr, int bs) { auto p = std::unique_ptr<Plugin> (format.createInstanceFromDescription (*found[0], sr, bs, error)); if (p == nullptr) { check (false, "instance: " + error); std::exit (1); } p->setPlayHead (&clock); p->prepareToPlay (sr, bs); return p; };

    for (double sr : { 44100., 48000., 96000. }) {
        auto p = make (sr, 512); put (*p, "BASS Sustain", "100"); put (*p, "BASS Filter Envelope", "0");
        const auto a = run (*p, clock, sr, 512, 1, { { 5, on (45) }, { (int) (.8 * sr), off (45) } }); check (std::abs (a.hz (sr, (size_t) (.2 * sr), (size_t) (.78 * sr)) - 110) < .3 && a.peak() > .1f && a.peak() < 1, "bass key A2 at " + juce::String (sr) + " Hz: " + juce::String (a.hz (sr, (size_t) (.2 * sr), (size_t) (.78 * sr)), 2) + " Hz, peak " + juce::String (a.peak(), 2)); check (a.peak ((size_t) (.95 * sr)) < 1e-4f, "silent after note off");
    }
    auto p = make (48000, 256); const int late = p->getLatencySamples(); check (late == 100, "latency reported: " + juce::String (late) + " samples");
    { const auto a = run (*p, clock, 48000, 256, .5, { { 2000, on (60) } }); const int at = (int) a.first (.02f) - 2000 - late; check (at >= -4 && at < 24, "kick key starts on its sample, inside a block (" + juce::String (at) + ")"); check (a.peak() > .3f && a.peak (16000) < 1e-4f, "kick plays once, peak " + juce::String (a.peak(), 2)); }

    // the groove follows the host
    { put (*p, "BASS Volume", "Off"); clock.bpm = 150; clock.ppq = 15.5; clock.playing = true; const auto a = run (*p, clock, 48000, 256, 2); clock.playing = false; const auto b = run (*p, clock, 48000, 256, 1);
      bool ok = true; juce::String where; for (int k = 0; k < 4; ++k) { const size_t due = (size_t) (9600 + k * 19200 + late); size_t i = due - 300; while (i < a.x.size() && std::abs (a.x[i]) < .02f) ++i; const int d = (int) i - (int) due; ok = ok && d >= -4 && d < 24; where << d << " "; } check (ok, "kicks fall on the beats of the host, samples away: " + where); check (b.peak (24000) < 1e-4f, "silent once the host stops"); }
    { put (*p, "KICK Volume", "Off"); put (*p, "BASS Volume", "-7"); put (*p, "GROOVE Groove", "Triplet"); put (*p, "GROOVE Gate", "40"); clock.ppq = 0; clock.playing = true; const auto a = run (*p, clock, 48000, 128, 1.6); clock.playing = false; run (*p, clock, 48000, 128, .5); bool ok = true; for (int b = 0; b < 3; ++b) for (int k = 1; k < 3; ++k) { const size_t due = (size_t) ((b + k / 3.) * 19200) + (size_t) late; ok = ok && a.peak (due - 1500, due - 20) < .002f && a.peak (due, due + 1500) > .05f; } check (ok, "triplet basses fall on thirds of a beat"); put (*p, "GROOVE Groove", "Rolling"); }

    // automation and project
    { auto q = make (48000, 256); clock.ppq = 0; clock.playing = true; const auto loud = run (*q, clock, 48000, 256, .8); put (*q, "MASTER Master", "Off"); const auto mute = run (*q, clock, 48000, 256, .8); put (*q, "MASTER Master", "0"); const auto back = run (*q, clock, 48000, 256, .8); clock.playing = false; check (mute.peak (9600) < 1e-4f && back.peak (9600) > .3f && loud.peak() > .3f, "volume automation is heard"); }
    { auto e = make (48000, 64); const auto& all = e->getParameters(); juce::AudioBuffer<float> b (2, 64); juce::MidiBuffer m; juce::Random dice (5); juce::StringArray names; for (auto* x : all) names.add (x->getName (200)); const int total = names.size(); names.removeDuplicates (false); check (names.size() == total, juce::String (total) + " host parameters, every name different");
      const auto ours = [] (const juce::AudioProcessorParameter& x) { return ! x.getName (100).startsWith ("MIDI CC") && x.getName (100) != "Bypass"; }; const auto snap = [] (const juce::AudioProcessorParameter& x, float v) { const int s = x.getNumSteps(); return s < 1000 ? std::round (v * (float) (s - 1)) / (float) (s - 1) : v; }; int wrong = 0, lost = 0, count = 0;
      for (auto* x : all) if (ours (*x)) { ++count; const float to = dice.nextFloat(); x->setValue (to); e->processBlock (b, m); if (std::abs (snap (*x, x->getValue()) - snap (*x, to)) > 2e-3f && ++wrong < 6) std::printf ("     %s\n", x->getName (100).toRawUTF8()); } check (wrong == 0 && count == 161, "all " + juce::String (count) + " parameters follow automation"); { int open = 0; for (auto* x : all) if (ours (*x) && x->isAutomatable()) ++open; check (open == count, "the host may automate all of them, " + juce::String (open)); }
      juce::MemoryBlock s; e->getStateInformation (s); auto f = make (48000, 64); f->setStateInformation (s.getData(), (int) s.getSize()); for (int i = 0; i < all.size(); ++i) if (ours (*all[i]) && std::abs (snap (*all[i], f->getParameters()[i]->getValue()) - snap (*all[i], all[i]->getValue())) > 2e-3f && ++lost < 6) std::printf ("     lost %s\n", all[i]->getName (100).toRawUTF8()); check (lost == 0, "every parameter survives saving and reloading the project");
      const float kept = find (*f, "BASS Cutoff").getValue(); f->setStateInformation ("garbage", 7); check (find (*f, "BASS Cutoff").getValue() == kept, "a damaged project is ignored"); }
    { bool ok = true; for (int bs : { 1, 17, 1024, 4096 }) { auto r = make (44100, bs); clock.ppq = 0; clock.playing = true; const auto a = run (*r, clock, 44100, bs, .5); clock.playing = false; ok = ok && a.peak() > .2f && a.peak() <= 1; } check (ok, "blocks of 1 to 4096 samples"); }
    { std::vector<std::unique_ptr<Plugin>> many; for (int i = 0; i < 8; ++i) many.push_back (make (48000, 512)); check (run (*many.back(), clock, 48000, 512, .2, { { 0, on (60) } }).peak() > .3f, "8 instances"); }

    if (argc > 2) {
        put (*p, "KICK Volume", "-4"); std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorAndMakeActive()); check (ed != nullptr && ed->getWidth() >= 900, "window opens"); if (ed == nullptr) return 1;
        juce::DocumentWindow window ("KICK BASS BOOSTER", juce::Colours::black, juce::DocumentWindow::closeButton); window.setUsingNativeTitleBar (true); window.setContentNonOwned (ed.get(), true); window.setTopLeftPosition (10, 60); window.setVisible (true); window.toFront (true); std::atomic<bool> live { true }; std::atomic<float> loudest { 0 }; clock.ppq = 0; clock.playing = true;
        std::thread audio ([&] { juce::AudioBuffer<float> b (2, 256); while (live) { juce::MidiBuffer m; b.clear(); p->processBlock (b, m); loudest = std::max (loudest.load(), b.getMagnitude (0, 256)); clock.ppq += 256. / 48000 * clock.bpm / 60; juce::Thread::sleep (5); } });
        juce::MessageManager::getInstance()->runDispatchLoopUntil (juce::String (argv[2]).getIntValue() * 1000); live = false; audio.join(); clock.playing = false; check (loudest > .2f, "plays while the window is open, peak " + juce::String (loudest.load(), 2)); ed->setSize (1120, 747); juce::MessageManager::getInstance()->runDispatchLoopUntil (300); const int w = ed->getWidth(); window.clearContentComponent(); ed.reset(); ed.reset (p->createEditorAndMakeActive()); check (ed != nullptr && ed->getWidth() == w, "window size kept when reopened: " + juce::String (w));
    }
    p.reset(); std::printf (failures ? "%d failure(s)\n" : "all good\n", failures); return failures ? 1 : 0;
}

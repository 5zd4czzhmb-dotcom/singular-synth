// Loads the finished .vst3 the way a DAW does and checks sound, automation, sync, project recall, presets and sample rates.
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cstdio>
#include <thread>
static int failures = 0;
static void check (bool ok, const juce::String& what) { if (! ok) ++failures; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); }

struct Transport : juce::AudioPlayHead { double bpm = 148, ppq = 0; bool playing = false; juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing); p.setTimeInSamples ((juce::int64) (ppq * 60 / bpm * 48000)); return p; } };
struct Result { float peak = 0, last = 0, step = 0; bool finite = true; };
static Result run (juce::AudioPluginInstance& p, Transport& t, double sr, int block, double seconds, juce::MidiBuffer first = {}) {
    juce::AudioBuffer<float> b (juce::jmax (2, p.getTotalNumOutputChannels()), block); Result r; float prev = 0;
    for (int done = 0; done < (int) (seconds * sr); done += block) {
        b.clear(); juce::MidiBuffer m; if (done == 0) m = first; p.processBlock (b, m); r.last = b.getMagnitude (0, block); r.peak = juce::jmax (r.peak, r.last);
        for (int i = 0; i < block; ++i) { const float v = b.getSample (0, i); r.finite = r.finite && std::isfinite (v); r.step = juce::jmax (r.step, std::abs (v - prev)); prev = v; }
        if (t.playing) t.ppq += block / sr * t.bpm / 60;
    }
    return r;
}
static juce::MidiBuffer note (int n, bool on) { juce::MidiBuffer m; m.addEvent (on ? juce::MidiMessage::noteOn (1, n, 0.9f) : juce::MidiMessage::noteOff (1, n), 5); return m; }
static juce::AudioProcessorParameter* find (juce::AudioPluginInstance& p, const char* name) { for (auto* x : p.getParameters()) if (x->getName (100) == name) return x; check (false, juce::String ("parameter ") + name); return p.getParameters()[0]; }

int main (int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui; if (argc < 2) return 2;
    juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> found; format.findAllTypesForFile (found, argv[1]);
    check (found.size() == 1 && found[0]->isInstrument, "found as one instrument: " + (found.isEmpty() ? juce::String ("nothing") : found[0]->name + ", " + found[0]->category)); if (found.isEmpty()) return 1;
    juce::String error; auto make = [&] (double sr, int bs) { return std::unique_ptr<juce::AudioPluginInstance> (format.createInstanceFromDescription (*found[0], sr, bs, error)); };
    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        auto p = make (sr, 512); if (! p) { check (false, "instance: " + error); return 1; }
        Transport t; p->setPlayHead (&t); p->prepareToPlay (sr, 512);
        auto on = run (*p, t, sr, 512, 1, note (41, true)), off = run (*p, t, sr, 512, 3, note (41, false));
        check (on.peak > .03f && on.peak <= 1.f && on.finite, "note sounds at " + juce::String (sr) + " Hz, peak " + juce::String (on.peak, 3)); check (off.last < 1e-3f, "silent after note off, " + juce::String (off.last, 6));
    }
    auto p = make (48000, 256); Transport t; p->setPlayHead (&t); p->prepareToPlay (48000, 256);
    int automatable = 0; for (auto* x : p->getParameters()) if (x->getName (100).startsWith ("OSC") || x->getName (100).startsWith ("FILTER")) ++automatable;
    check (p->getParameters().size() > 200 && automatable > 60, juce::String (p->getParameters().size()) + " host parameters"); check (p->getLatencySamples() > 0, "latency reported: " + juce::String (p->getLatencySamples()));
    // automation is audible
    auto* cut = find (*p, "FILTER 1 Cutoff"); auto* vol = find (*p, "MASTER Volume");
    vol->setValue (0.f); auto mute = run (*p, t, 48000, 256, 1, note (41, true)); vol->setValue (.8f); auto loud = run (*p, t, 48000, 256, 1); check (mute.last < loud.peak * .05f, "volume automation, " + juce::String (mute.last, 4) + " -> " + juce::String (loud.peak, 3));
    run (*p, t, 48000, 256, 1, note (41, false)); check (cut->getText (1.f, 30).contains ("Hz"), "text of cutoff: " + cut->getText (.5f, 30));
    // host transport drives the sequencer
    find (*p, "SEQUENCER Sequencer")->setValue (1.f); t.playing = true; auto seq = run (*p, t, 48000, 256, 2); check (seq.peak > .03f, "sequencer follows the host, " + juce::String (seq.peak, 3)); t.playing = false; run (*p, t, 48000, 256, 3); check (run (*p, t, 48000, 256, .2).peak < 2e-3f, "stops with the host");
    // every parameter by itself: it takes the value of an automation clip, keeps it, reports it, and moves nothing else
    {
        auto e = make (48000, 64); e->prepareToPlay (48000, 64); const auto& all = e->getParameters(); juce::AudioBuffer<float> b (2, 64); juce::MidiBuffer m; juce::StringArray names; int wrong = 0, moved = 0; juce::Random dice (5);
        for (auto* x : all) names.add (x->getName (200)); const int total = names.size(); names.removeDuplicates (false); check (names.size() == total, juce::String (total) + " parameters, every name different");
        std::vector<float> before; for (auto* x : all) before.push_back (x->getValue());
        const auto snap = [] (const juce::AudioProcessorParameter& x, float v) { const int steps = x.getNumSteps(); return steps < 1000 ? std::round (v * (float) (steps - 1)) / (float) (steps - 1) : v; };   // the host keeps what it sent, the plugin the nearest choice
        for (int i = 0; i < all.size(); ++i) {
            const float to = dice.nextFloat(); all[i]->setValue (to); e->processBlock (b, m); const float got = all[i]->getValue();
            if (std::abs (snap (*all[i], got) - snap (*all[i], to)) > 2e-3f) { if (++wrong < 6) std::printf ("     %s: %g became %g\n", all[i]->getName (100).toRawUTF8(), (double) to, (double) got); } before[(size_t) i] = got;
            if (i % 16 == 0 || i == all.size() - 1) for (int k = 0; k < all.size(); ++k) if (std::abs (all[k]->getValue() - before[(size_t) k]) > 1e-4f) ++moved;
        }
        check (wrong == 0 && moved == 0, "every parameter follows automation on its own"); juce::MemoryBlock s; e->getStateInformation (s); auto f = make (48000, 64); f->prepareToPlay (48000, 64); f->setStateInformation (s.getData(), (int) s.getSize());
        // the amount of a matrix line without source or destination does nothing and is not written; a loop that ends before it starts is put in order; MIDI controllers belong to the host
        const auto skipped = [] (const juce::String& n) { return n.startsWith ("MATRIX Amount") || n.startsWith ("TIME & VOLUME Loop") || n.startsWith ("MIDI CC"); };
        int lost = 0; for (int i = 0; i < all.size(); ++i) if (! skipped (all[i]->getName (100)) && std::abs (f->getParameters()[i]->getValue() - snap (*all[i], all[i]->getValue())) > 2e-3f && ++lost < 6) std::printf ("     lost: %s\n", all[i]->getName (100).toRawUTF8()); check (lost == 0, "every parameter is saved with the project");
    }
    // project recall
    cut->setValue (.31f); find (*p, "OSC 2 On")->setValue (1.f); run (*p, t, 48000, 256, .1); juce::MemoryBlock state; p->getStateInformation (state);
    auto q = make (48000, 256); q->prepareToPlay (48000, 256); q->setStateInformation (state.getData(), (int) state.getSize()); juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m; for (int i = 0; i < 20; ++i) q->processBlock (b, m);
    check (std::abs (find (*q, "FILTER 1 Cutoff")->getValue() - .31f) < 1e-3f && find (*q, "OSC 2 On")->getValue() > .5f, "project recall"); q->setStateInformation ("garbage", 7); check (std::abs (find (*q, "FILTER 1 Cutoff")->getValue() - .31f) < 1e-3f, "damaged state ignored");
    // odd blocks and several instances
    { bool ok = true; for (int bs : { 1, 17, 64, 1024, 4096 }) { auto r = make (44100, bs); Transport u; r->setPlayHead (&u); r->prepareToPlay (44100, bs); const auto x = run (*r, u, 44100, bs, .3, note (45, true)); ok = ok && x.finite && x.peak > .01f; } check (ok, "block sizes 1 to 4096"); }
    { std::vector<std::unique_ptr<juce::AudioPluginInstance>> many; for (int i = 0; i < 8; ++i) { many.push_back (make (48000, 512)); many.back()->prepareToPlay (48000, 512); } check (many.back() != nullptr, "8 instances"); }
    const auto t0 = juce::Time::getMillisecondCounterHiRes(); run (*p, t, 48000, 256, 4, note (41, true)); check (true, "cpu, one note: " + juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 40, 1) + " % of one core");
    if (argc > 2) { std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorAndMakeActive()); check (ed != nullptr && ed->getWidth() > 600, "editor opens"); if (ed != nullptr) { ed->addToDesktop (juce::ComponentPeer::windowHasTitleBar); ed->setTopLeftPosition (10, 40); ed->setVisible (true); ed->toFront (true); juce::MessageManager::getInstance()->runDispatchLoopUntil (1000); check (ed->getWidth() >= 900 && ed->getWidth() <= 1360 && std::abs (ed->getWidth() / (double) ed->getHeight() - 1.6) < .15, "window opens at its normal size, " + juce::String (ed->getWidth()) + " x " + juce::String (ed->getHeight())); ed->setSize (1440, 900); juce::MessageManager::getInstance()->runDispatchLoopUntil (1000); check (ed->getWidth() == 1440 && ed->getHeight() == 900, "window can be resized, " + juce::String (ed->getWidth()) + " x " + juce::String (ed->getHeight())); 
        // the window stays open while the host plays, as in a DAW: an audio thread and a chord from the piano roll, one note after the other, then a rest
        run (*p, t, 48000, 256, .01, note (41, false)); std::atomic<bool> playing { true };
        std::thread audio ([&] { juce::AudioBuffer<float> b (2, 480); const int keys[] { 40, 47, 52, 64 }; for (int n = 0; playing; ++n) { juce::MidiBuffer m; const int at = n % 400; for (int k = 0; k < 4; ++k) { if (at == k * 25) m.addEvent (juce::MidiMessage::noteOn (1, keys[k], .6f + .1f * (float) k), 0); if (at == 200) m.addEvent (juce::MidiMessage::noteOff (1, keys[k]), 0); } b.clear(); p->processBlock (b, m); juce::Thread::sleep (9); } });
        juce::MessageManager::getInstance()->runDispatchLoopUntil (juce::String (argv[2]).getIntValue() * 1000); playing = false; audio.join(); ed.reset(); ed.reset (p->createEditorAndMakeActive()); check (ed != nullptr && ed->getWidth() == 1440 && ed->getHeight() == 900, "window size kept when reopened"); } }
    p.reset(); q.reset(); std::printf (failures ? "%d failure(s)\n" : "all good\n", failures); return failures ? 1 : 0;
}

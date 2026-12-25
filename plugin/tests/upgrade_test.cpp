// Projects saved with an earlier version must reopen with every setting in place.
//   upgrade_test <plugin.vst3> save <folder>     run with the OLD plugin: writes a few projects and what every parameter showed
//   upgrade_test <plugin.vst3> check <folder>    run with the NEW plugin: opens them and compares
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>

// automation clips find a parameter by this number, not by its name
static juce::String idOf (juce::AudioProcessorParameter* x) { auto* h = dynamic_cast<juce::HostedAudioProcessorParameter*> (x); return h ? h->getParameterID() : juce::String ("?"); }
static juce::String line (juce::AudioProcessorParameter* x) { return x->getName (200) + "\t" + idOf (x) + "\t" + x->getCurrentValueAsText(); }

static float play (juce::AudioPluginInstance& p, int blocks) {
    juce::AudioBuffer<float> b (juce::jmax (2, p.getTotalNumOutputChannels()), 256); float peak = 0;
    for (int i = 0; i < blocks; ++i) { juce::MidiBuffer m; if (i == 0) m.addEvent (juce::MidiMessage::noteOn (1, 45, .9f), 0); b.clear(); p.processBlock (b, m); peak = juce::jmax (peak, b.getMagnitude (0, 256)); }
    return peak;
}

int main (int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui; if (argc < 4) return 2;
    juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> found; format.findAllTypesForFile (found, argv[1]);
    if (found.size() != 1) { std::puts ("FAIL plugin not found"); return 1; }
    const juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[3])); const bool save = juce::String (argv[2]) == "save"; juce::String error; int failures = 0;
    const auto make = [&] { auto p = format.createInstanceFromDescription (*found[0], 48000, 256, error); if (p) p->prepareToPlay (48000, 256); return p; };

    if (save) {
        dir.createDirectory();
        for (int k = 0; k < 4; ++k) {                          // as opened, a few knobs, a third of them, all of them
            auto p = make(); if (! p) return 1; juce::Random dice (100 + k); const float share[] { 0, .03f, .33f, 1 };
            for (auto* x : p->getParameters()) if (! x->getName (99).startsWith ("MIDI CC") && x->getName (99) != "Bypass" && dice.nextFloat() < share[k]) x->setValue (dice.nextFloat());
            play (*p, 40); juce::MemoryBlock s; p->getStateInformation (s); juce::StringArray lines;
            for (auto* x : p->getParameters()) if (! x->getName (99).startsWith ("MIDI CC")) lines.add (line (x));
            auto q = make(); q->setStateInformation (s.getData(), (int) s.getSize()); play (*q, 40); juce::StringArray kept;   // only what the old version recalled itself
            for (auto* x : q->getParameters()) if (! x->getName (99).startsWith ("MIDI CC")) if (const auto l = line (x); lines.contains (l)) kept.add (l);
            dir.getChildFile ("project" + juce::String (k) + ".state").replaceWithData (s.getData(), s.getSize()); dir.getChildFile ("project" + juce::String (k) + ".txt").replaceWithText (kept.joinIntoString ("\n"), false, false, "\n");
            std::printf ("project %d: %d of %d parameters recalled by this version, %d bytes\n", k, kept.size(), lines.size(), (int) s.getSize());
        }
        return 0;
    }
    auto files = dir.findChildFiles (juce::File::findFiles, false, "*.state"); files.sort(); if (files.isEmpty()) { std::puts ("FAIL no project to open"); return 1; }
    for (const auto& f : files) {
        juce::MemoryBlock s; f.loadFileAsData (s); auto p = make(); if (! p) return 1; p->setStateInformation (s.getData(), (int) s.getSize()); const float peak = play (*p, 200);
        juce::HashMap<juce::String, juce::AudioProcessorParameter*> now; for (auto* x : p->getParameters()) now.set (idOf (x), x);
        juce::StringArray lines; lines.addLines (f.withFileExtension ("txt").loadFileAsString()); int missing = 0, wrong = 0;
        for (const auto& l : lines) {
            juce::StringArray c; c.addTokens (l, "\t", ""); auto* x = now[c[1]];
            const auto name = c[0].replace ("BASSLINE", "SEQUENCER");              // the section was renamed in version 3
            if (x == nullptr || x->getName (200) != name) { if (++missing < 9) std::printf ("     gone: %s\n", c[0].toRawUTF8()); }
            else if (x->getCurrentValueAsText() != c[2]) { if (++wrong < 9) std::printf ("     %s: %s became %s\n", c[0].toRawUTF8(), c[2].toRawUTF8(), x->getCurrentValueAsText().toRawUTF8()); }
        }
        const bool ok = missing == 0 && wrong == 0 && std::isfinite (peak) && peak <= 1.f; if (! ok) ++failures;
        std::printf ("%s %s: %d parameters, %d gone, %d different, peak %.3f\n", ok ? "ok  " : "FAIL", f.getFileName().toRawUTF8(), lines.size(), missing, wrong, peak);
    }
    std::puts (failures ? "FAILED" : "all good"); return failures;
}

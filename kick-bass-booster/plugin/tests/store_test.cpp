// Import and project recall, on the processor itself. Usage: kbb_store_test
#include "../source/Processor.h"
static int failures = 0;
static void check (bool ok, const juce::String& what) { if (! ok) ++failures; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); }
static juce::MemoryBlock wav (double hz, double seconds, double rate) {
    juce::AudioBuffer<float> b (2, (int) (seconds * rate)); for (int i = 0; i < b.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, .6f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / rate));
    juce::MemoryBlock m; { std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::MemoryOutputStream> (m, false); juce::WavAudioFormat f; auto w = f.createWriterFor (out, juce::AudioFormatWriterOptions{}.withSampleRate (rate).withNumChannels (2).withBitsPerSample (24)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); } return m;
}
static void wait (KbbProcessor& p) { for (int i = 0; i < 500 && p.samples.busy(); ++i) juce::Thread::sleep (10); }
static juce::AudioBuffer<float> hit (KbbProcessor& p, int note) {
    p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512); juce::AudioBuffer<float> all (2, 512 * 60), b (2, 512); for (int k = 0; k < 60; ++k) { juce::MidiBuffer m; if (k == 0) m.addEvent (juce::MidiMessage::noteOn (1, note, 1.f), 0); b.clear(); p.processBlock (b, m); for (int c = 0; c < 2; ++c) all.copyFrom (c, k * 512, b, c, 0, 512); } return all;
}
int main() {
    juce::ScopedJuceInitialiser_GUI gui; const auto at = [] (const char* id) { return kbb::findParam (id); };
    KbbProcessor a; a.samples.loadMemory (0, wav (100, .4, 44100), "My Kick.wav"); a.samples.loadMemory (1, wav (110, .8, 48000), "My Bass.wav"); wait (a);
    check (a.samples.takeImported() == 3 && (int) a.samples.describe (1)["key"] == 45 && a.samples.describe (0)["name"] == "My Kick.wav", "two files imported, the bass is heard as A2");
    a.editParam (at ("ks_synth"), 0); a.editParam (at ("b_type"), 7); a.editParam (at ("bs_key"), 45); a.editParam (at ("g_groove"), 0); a.endGestures(); const auto x = hit (a, 60), y = hit (a, 33); check (x.getMagnitude (0, x.getNumSamples()) > .2f && y.getMagnitude (0, y.getNumSamples()) > .1f, "both are heard");
    juce::MemoryBlock s; a.getStateInformation (s); KbbProcessor b; b.setStateInformation (s.getData(), (int) s.getSize()); const auto u = hit (b, 60), v = hit (b, 33); float worst = 0; for (int i = 0; i < x.getNumSamples(); ++i) worst = juce::jmax (worst, std::abs (x.getSample (0, i) - u.getSample (0, i)), std::abs (y.getSample (0, i) - v.getSample (0, i)));
    check (worst < 1e-4f && b.samples.describe (0)["name"] == "My Kick.wav", "saved in the project (" + juce::String ((int) s.getSize() / 1024) + " KB) and back: the same sound, " + juce::String (worst) + " apart");
    {
        KbbProcessor c; juce::Array<juce::var> list { 2 }; for (double x : { 0., 0., 240., 1., 0., 1., 1., 3840., 960., .8, 7., 1. }) list.add (x); c.setPattern (0, list); juce::Array<juce::var> own { -2 }; for (double x : { 1., 1., 1., 0., 480., 1., 0., 1., 4., 1., 1., 1., (double) kbb::B_CUTOFF, 900., 1., (double) kbb::B_RES, 1., 5., .25 }) own.add (x); c.setPattern (3, own); juce::MemoryBlock m; c.getStateInformation (m); KbbProcessor d; d.setStateInformation (m.getData(), (int) m.getSize());
        check (d.patternForExport() != nullptr && d.patternForExport()->bars == 2 && d.patternForExport()->notes.size() == 2 && d.patternForExport()->notes[1].pitch == 7, "the loop is saved in the project and comes back");
        const auto numbers = [] (const juce::var& v) { return juce::JSON::toString (v, true); }; check (numbers (d.pattern (3)) == numbers (c.pattern (3)) && d.pattern (3).size() == 20 && d.pattern (1).isVoid(), "loop D keeps its repeats, the sound of its note and its curve");
        auto old = juce::JSON::parse (m.toString()); auto* ids = old["ids"].getArray(); ids->swap (kbb::B_CUTOFF, kbb::K_BODY); ids->swap (kbb::B_RES, kbb::B_PAN); auto& four = old["patterns"].getArray()->getReference (3); four.getArray()->set (13, (int) kbb::K_BODY); four.getArray()->set (16, (int) kbb::B_PAN); const auto s = juce::JSON::toString (old); KbbProcessor e; e.setStateInformation (s.toRawUTF8(), (int) s.getNumBytesAsUTF8()); check (numbers (e.pattern (3)) == numbers (c.pattern (3)), "a project whose parameters had other numbers");
        const auto file = juce::File::createTempFile (".wav"); const bool ok = d.exportLoop (file, 2, 140, 44100); juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (file.createInputStream().release(), true)); check (ok && r != nullptr && r->lengthInSamples == std::lround (2 * 240 / 140. * 44100) && r->sampleRate == 44100 && r->bitsPerSample == 24, "two bars at 140 BPM exported as WAV, exactly as long as they should be"); r.reset(); file.deleteFile();
    }
    b.samples.loadMemory (0, juce::MemoryBlock ("not audio at all", 16), "notes.txt"); wait (b); check (b.samples.takeError().contains ("notes.txt") && b.samples.current (0) != nullptr, "a file that is not audio is refused, the sound before stays");
    b.samples.clear (0); wait (b); check (hit (b, 60).getMagnitude (0, 512 * 60) < 1e-4f && b.samples.current (0) == nullptr, "removed: silent");
    std::printf (failures ? "%d failure(s)\n" : "all good\n", failures); return failures ? 1 : 0;
}

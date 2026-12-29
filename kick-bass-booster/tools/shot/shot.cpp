// Opens the window of a finished .vst3 to take its picture. Usage: shot plugin.vst3 width seconds. The song runs at 150 BPM, an A2 is held after 4 s.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
#include <thread>
struct Clock final : juce::AudioPlayHead { std::atomic<double> ppq { 0 }; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (150); i.setPpqPosition (ppq.load()); i.setIsPlaying (true); return i; } };
int main (int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui; if (argc < 4) return 2;
    juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> found; format.findAllTypesForFile (found, argv[1]); if (found.isEmpty()) { std::puts ("no plugin"); return 1; }
    juce::String error; auto p = std::unique_ptr<juce::AudioPluginInstance> (format.createInstanceFromDescription (*found[0], 48000, 256, error)); if (p == nullptr) { std::puts (error.toRawUTF8()); return 1; }
    Clock clock; p->setPlayHead (&clock); p->prepareToPlay (48000, 256); std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorAndMakeActive()); if (ed == nullptr) return 1;
    juce::DocumentWindow window (found[0]->name, juce::Colours::black, juce::DocumentWindow::closeButton); window.setUsingNativeTitleBar (true); window.setContentNonOwned (ed.get(), true); const int w = juce::String (argv[2]).getIntValue(); ed->setSize (w, w * ed->getHeight() / juce::jmax (1, ed->getWidth())); window.setTopLeftPosition (20, 50); window.setAlwaysOnTop (true); window.setVisible (true); window.toFront (true);
    std::atomic<bool> live { true }; std::thread audio ([&] { juce::AudioBuffer<float> b (juce::jmax (2, p->getTotalNumOutputChannels()), 256); int n = 0; while (live) { juce::MidiBuffer m; if (++n == 750) m.addEvent (juce::MidiMessage::noteOn (1, 45, .9f), 0); b.clear(); p->processBlock (b, m); clock.ppq = clock.ppq + 256. / 48000 * 2.5; juce::Thread::sleep (5); } });
    juce::MessageManager::getInstance()->runDispatchLoopUntil (500); const auto at = ed->getScreenBounds(); std::printf ("%s %s AT %d %d %d %d\n", found[0]->name.toRawUTF8(), found[0]->version.toRawUTF8(), at.getX(), at.getY(), at.getWidth(), at.getHeight()); std::fflush (stdout);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (juce::String (argv[3]).getIntValue() * 1000); live = false; audio.join(); window.clearContentComponent(); return 0;
}

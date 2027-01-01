#pragma once
#include "Processor.h"
#include "SoundLibrary.h"
#include "SoundMaker.h"
#include "Updater.h"
#include "Focus.h"
#include <juce_gui_extra/juce_gui_extra.h>

/** Shows web/index.html in the system's web view and exchanges messages with it (see the end of web/app.js). Never touches the audio thread. */
class VortexEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener {
public:
    explicit VortexEditor (VortexProcessor&);
    ~VortexEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    void sendLibrary(); void sound (const juce::String& what, const juce::var&); SoundLibrary library; SoundMaker maker;
    void timerCallback() override;
    void receive (const juce::var&);
    void sendInit(); void midi (const juce::String& name, bool drag, bool whole); void heard (const juce::String& text, const juce::String& from); void sendBass();
    void sendSample();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { sendUpdate(); }
    void sendUpdate(); juce::SharedResourcePointer<Updater> updater;      // one for all the windows of the host
    VortexProcessor& processor; std::unique_ptr<juce::WebBrowserComponent> web; juce::HyperlinkButton help; std::unique_ptr<juce::FileChooser> chooser; bool ready = false;
    HostKeyboard keyboard; bool seen = true; int waited = 0; std::vector<char> lastSnap; void sendSnap();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VortexEditor)
};

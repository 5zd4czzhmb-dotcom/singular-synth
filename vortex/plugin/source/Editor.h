#pragma once
#include "Processor.h"
#include "SoundLibrary.h"
#include "SoundMaker.h"
#include <juce_gui_extra/juce_gui_extra.h>

/** Shows web/index.html in the system's web view and exchanges messages with it (see the end of web/app.js). Never touches the audio thread. */
class VortexEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit VortexEditor (VortexProcessor&);
    ~VortexEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    void sendLibrary(); void sound (const juce::String& what, const juce::var&); SoundLibrary library; SoundMaker maker;
    void timerCallback() override;
    void receive (const juce::var&);
    void sendInit(); void midi (const juce::String& name, bool drag);
    void sendSample();
    VortexProcessor& processor; std::unique_ptr<juce::WebBrowserComponent> web; juce::HyperlinkButton help; std::unique_ptr<juce::FileChooser> chooser; bool ready = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VortexEditor)
};

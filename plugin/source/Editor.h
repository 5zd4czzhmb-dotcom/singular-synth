#pragma once
#include "Processor.h"
#include "Updater.h"
#include <juce_gui_extra/juce_gui_extra.h>

// Hosts the interface shared with the web app. Messages are described in web/src/engine/plugin.ts.
class SingularEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener {
public:
    explicit SingularEditor (SingularProcessor&);
    ~SingularEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    void receive (const juce::var&);
    void changeListenerCallback (juce::ChangeBroadcaster*) override { sendUpdate(); }
    void sendUpdate();
    void sendInit();
    void saveFile (const juce::String& name, const juce::String& text, bool binary);

    SingularProcessor& processor;
    std::unique_ptr<juce::WebBrowserComponent> web;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::SharedResourcePointer<Updater> updater;              // one for all the instances in the project
    juce::HyperlinkButton help;
    juce::Image skull;
    bool ready = false; int ticks = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SingularEditor)
};

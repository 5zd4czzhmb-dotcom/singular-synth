#pragma once
#include "Library.h"
#include "Processor.h"
#include "Updater.h"
#include <juce_gui_extra/juce_gui_extra.h>

/** The plugin window: a local page (web/) that exchanges messages with the processor. The sound does not depend on it. */
class KbbEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener {
public:
    explicit KbbEditor (KbbProcessor&);
    ~KbbEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    void receive (const juce::var&);
    void send (const juce::var&);
    void sendAll();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { sendUpdate(); }
    void sendUpdate();
    juce::SharedResourcePointer<Updater> updater;                // one for all the windows of the host
    KbbProcessor& processor; juce::HyperlinkButton help; std::unique_ptr<juce::FileChooser> chooser; void exportLoop (int what); void sendLibrary(); void auditionPreset (const juce::var&); Library library { Library::usual() }; juce::Time librarySeen; int ticks = 0; bool ready = false, watching = false; std::atomic<int> asked[3] {}; juce::ThreadPool analysis { juce::ThreadPoolOptions{}.withThreadName ("KBB match").withNumberOfThreads (1) };
   #if JUCE_WEB_BROWSER
    std::unique_ptr<juce::WebBrowserComponent> web;
   #endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KbbEditor)
};

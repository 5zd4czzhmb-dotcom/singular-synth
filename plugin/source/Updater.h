#pragma once
#include "MacUpdate.h"

/** Looks for a newer release of SINGULAR, once an hour at most, in the background, and only while an editor is open.
    Nothing is downloaded without a click; the installer must come from the project's own releases and match the checksum published there. */
class Updater final : private juce::Thread, public juce::ChangeBroadcaster {
public:
    enum class State { idle, available, downloading, ready, failed };
    struct Status { State state = State::idle; juce::String version, message; double progress = 0; };

    Updater(); ~Updater() override;
    void check();                               // silent: says nothing when offline or up to date
    void install();                             // after a click: downloads, verifies, then replaces the plugin; on Windows the release's installer does it, without a page to follow
    juce::File place = mac_update::ownBundle();  // the plugin to replace; on a Mac, without one, install() opens the download page
    Status status() const { const juce::ScopedLock l (lock); return now; }

    // ---- separate from the network, so that they can be tested
    static bool isNewer (const juce::String& candidate, const juce::String& current);
    struct Release { juce::String version, url, sha256, page; juce::int64 size = 0; };
    static Release parse (const juce::String& json, const juce::String& assetName);      // empty version: nothing usable
    static bool isOurs (const juce::String& url);
private:
    void run() override;
    void set (Status); void announce (const Release&);
    void lookUp(); void download();
    juce::CriticalSection lock; Status now; Release found; std::atomic<bool> wantInstall { false };
};

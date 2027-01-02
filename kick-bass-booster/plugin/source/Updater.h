#pragma once
#include "MacUpdate.h"
#include "Part.h"

/** Looks for a newer version of this instrument in the background, once an hour at most, and only while a window is open.
    Nothing is downloaded without a click; the installer must come from this project's own release and match the checksum published there.
    The repository also holds other plugins: only the release named by KBB_TAG is ever read. */
class Updater final : private juce::Thread, public juce::ChangeBroadcaster {
public:
    enum class State { idle, available, downloading, ready, failed };
    struct Status { State state = State::idle; juce::String version, message; double progress = 0; };

    Updater(); ~Updater() override;
    void check();                               // silent: says nothing when offline or up to date
    void install();                             // after a click: downloads, verifies, then starts the installer (Windows) or replaces the plugin (Mac)
    juce::File place = mac_update::ownBundle();  // Mac: the plugin to replace; without one, install() opens the download page
    Status status() const { const juce::ScopedLock l (lock); return now; }

    // ---- separate from the network, so that they can be tested
    static bool isNewer (const juce::String& candidate, const juce::String& current);
    struct Release { juce::String version, url, sha256; juce::int64 size = 0; };
    static Release parse (const juce::String& json, const juce::String& assetName);      // empty version: nothing usable
    static bool isOurs (const juce::String& url);
private:
    void run() override;
    void set (Status); void announce (const Release&);
    void lookUp(); void download();
    juce::CriticalSection lock; Status now; Release found; std::atomic<bool> wantInstall { false };
};

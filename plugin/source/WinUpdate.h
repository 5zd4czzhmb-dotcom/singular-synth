#pragma once
#include <juce_events/juce_events.h>

/** Puts a downloaded version in the place of the plugin that is running, on Windows: the release's own installer, without a page to follow.
    The installer moves the file in use aside before it copies, so the music software may stay open; it keeps the old copy until it closes. */
namespace win_update {
enum class Result { done, cancelled, refused, stopped };
/** The version on the disk, which is not the one that is running once an update is in place. */
juce::String versionOf (const juce::File& bundle);
/** Starts the installer (Windows asks for permission) and waits for it. It is never cut in the middle: if the window closes, it finishes alone. */
Result install (const juce::File& setup, juce::Thread&);
}

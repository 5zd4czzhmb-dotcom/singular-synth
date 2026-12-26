#pragma once
#include <juce_core/juce_core.h>

/** The player's own presets, one readable file each, shared by every instance and every project. Message thread. */
class Library {
public:
    explicit Library (juce::File folder);
    static juce::File usual();                                                      // in the application data of the user
    static juce::String nameOf (const juce::var& preset);                           // for a file: only what every system accepts

    /** Everything known: `presets` (sounds that come with a sample say so, without its audio), `favourites` and `recent` (ids, the last one first; they may belong to factory sounds). */
    juce::var all() const;
    juce::var read (const juce::String& id) const;                                   // whole, with its audio; void when there is none
    juce::String save (juce::var preset);                                            // a new id when it has none; the id, or nothing when it could not be written
    bool remove (const juce::String& id);
    void favourite (const juce::String& id, bool on); void used (const juce::String& id);
    /** What a file holds, checked: void when it is not a preset. The id is left out: an import never replaces anything. */
    static juce::var parse (const juce::String& text);
    juce::Time changed() const;                                                      // moves when another instance writes something
private:
    juce::File fileOf (const juce::String& id) const; juce::var marks() const; void mark (const char* list, const juce::String& id, bool on);
    juce::File folder; mutable juce::InterProcessLock lock { "KICK BASS BOOSTER library" };
};

#pragma once
#include <juce_core/juce_core.h>

/** The user's own sounds: one JSON file each, in Documents/VORTEX/Sounds, written like a project of the plugin. Message thread only. */
class SoundLibrary {
public:
    explicit SoundLibrary (juce::File root = {});
    juce::var list() const;                                                  // [{ name, category, file }], by name
    juce::var favourites() const; void setFavourites (const juce::var&);
    bool save (juce::var patch, const juce::String& name, const juce::String& category);      // replaces the sound of that name
    juce::var read (const juce::String& file) const;                         // void: not a sound
    bool rename (const juce::String& file, const juce::String& name);
    bool remove (const juce::String& file);                                  // to the system's bin
    juce::String import (const juce::File&);                                 // the name it was given; empty: refused
    const juce::File& folder() const { return sounds; }
private:
    juce::File at (const juce::String& file) const; static juce::var parse (const juce::File&); juce::File place (const juce::String& name) const;
    juce::File sounds;
};

#include "SoundLibrary.h"
using juce::File; using juce::String; using juce::var;
static constexpr auto kEnding = ".vortex.json";

SoundLibrary::SoundLibrary (File root) : sounds ((root == File() ? File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("VORTEX") : root).getChildFile ("Sounds")) {}
var SoundLibrary::parse (const File& f) { if (! f.existsAsFile() || f.getSize() > 200 * 1024 * 1024) return {}; const auto v = juce::JSON::parse (f.loadFileAsString()); return v["format"].toString() == "vortex" && v["params"].getDynamicObject() != nullptr ? v : var(); }
/** a file of the library, never one outside of it */
File SoundLibrary::at (const String& file) const { return file.isEmpty() || file != File::createLegalFileName (file) || ! file.endsWith (kEnding) ? File() : sounds.getChildFile (file); }
File SoundLibrary::place (const String& name) const { auto n = File::createLegalFileName (name).trim(); if (n.isEmpty()) n = "Sound"; auto f = sounds.getChildFile (n + kEnding); for (int k = 2; f.existsAsFile() && parse (f)["name"].toString() != name; ++k) f = sounds.getChildFile (n + " " + String (k) + kEnding); return f; }

var SoundLibrary::list() const {
    juce::Array<var> all; for (const auto& f : sounds.findChildFiles (File::findFiles, false, String ("*") + kEnding)) if (const auto v = parse (f); ! v.isVoid()) { auto* o = new juce::DynamicObject(); o->setProperty ("name", v["name"].toString().substring (0, 60)); o->setProperty ("category", v["category"].toString()); o->setProperty ("file", f.getFileName()); all.add (var (o)); }
    std::sort (all.begin(), all.end(), [] (const var& a, const var& b) { return a["name"].toString().compareNatural (b["name"].toString()) < 0; }); return all;
}
var SoundLibrary::favourites() const { const auto v = juce::JSON::parse (sounds.getSiblingFile ("favourites.json").loadFileAsString()); return v.isArray() ? v : var (juce::Array<var>()); }
void SoundLibrary::setFavourites (const var& v) { if (v.isArray() && sounds.createDirectory().wasOk()) sounds.getSiblingFile ("favourites.json").replaceWithText (juce::JSON::toString (v)); }
bool SoundLibrary::save (var patch, const String& name, const String& category) {
    auto* o = patch.getDynamicObject(); if (o == nullptr || name.trim().isEmpty() || sounds.createDirectory().failed()) return false; o->setProperty ("name", name); o->setProperty ("category", category); o->removeProperty ("dirty"); o->removeProperty ("editor"); return place (name).replaceWithText (juce::JSON::toString (patch));
}
var SoundLibrary::read (const String& file) const { return parse (at (file)); }
bool SoundLibrary::rename (const String& file, const String& name) { const auto f = at (file); auto v = parse (f); if (v.isVoid() || ! save (v, name, v["category"].toString())) return false; return place (name) == f || f.deleteFile(); }
bool SoundLibrary::remove (const String& file) { const auto f = at (file); return f.existsAsFile() && f.moveToTrash(); }
String SoundLibrary::import (const File& f) { auto v = parse (f); if (v.isVoid()) return {}; const auto first = v["name"].toString().trim().substring (0, 56); auto n = first.isEmpty() ? String ("Sound") : first; const auto taken = [this] (const String& x) { const auto all = list(); for (int i = 0; i < all.size(); ++i) if (all[i]["name"].toString() == x) return true; return false; }; for (int k = 2; taken (n); ++k) n = first + " " + String (k); return save (v, n, v["category"].toString()) ? n : String(); }

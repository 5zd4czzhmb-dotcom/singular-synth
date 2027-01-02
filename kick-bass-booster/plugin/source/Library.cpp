#include "Library.h"
using juce::String; using juce::var; using juce::File;
/** An instrument with one half takes its own presets, and pairs: the page keeps its half of them. */
static constexpr int kMostRecent = 40;

Library::Library (File f) : folder (std::move (f)) {}
File Library::usual() {
    auto data = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    data = data.getChildFile ("Application Support");
   #endif
    const auto own = data.getChildFile (KBB_NAME).getChildFile ("Presets"); if (part::alone) welcome (own, data.getChildFile ("KICK BASS BOOSTER").getChildFile ("Presets")); return own;
}
void Library::welcome (const File& own, const File& old) {
    if (own.exists()) return; Library from (old), to (own); const juce::InterProcessLock::ScopedLockType l (to.lock); if (own.exists() || ! own.createDirectory()) return;
    for (const auto& f : old.findChildFiles (File::findFiles, false, "*.json")) if (from.fileOf (f.getFileNameWithoutExtension()) == f && ! parse (f.loadFileAsString()).isVoid()) f.copyFileTo (own.getChildFile (f.getFileName()));
    if (const auto marks = old.getChildFile ("marks"); marks.existsAsFile()) marks.copyFileTo (own.getChildFile ("marks"));
}
String Library::nameOf (const var& p) { const auto n = File::createLegalFileName (p["name"].toString()).trim(); return n.isEmpty() ? "Preset" : n; }
File Library::fileOf (const String& id) const { return id.isNotEmpty() && id.length() <= 64 && id.containsOnly ("0123456789abcdefghijklmnopqrstuvwxyz-") ? folder.getChildFile (id + ".json") : File(); }

var Library::parse (const String& text) {
    const auto v = juce::JSON::parse (text); const auto* o = v.getDynamicObject(); const auto kind = v["kind"].toString(); const auto* values = v["values"].getDynamicObject();
    if (o == nullptr || v["format"] != "kick-bass-booster-preset" || values == nullptr || values->getProperties().isEmpty() || values->getProperties().size() > 1000 || (part::alone ? kind != part::half && kind != "pair" : ! juce::StringArray { "kick", "bass", "pair" }.contains (kind)) || v["name"].toString().trim().isEmpty()) return {};
    for (const auto& x : values->getProperties()) if (! (x.value.isDouble() || x.value.isInt() || x.value.isInt64() || x.value.isBool()) || ! std::isfinite ((double) x.value)) return {};
    var clean (o->clone().release()); auto* c = clean.getDynamicObject(); c->removeProperty ("id"); c->setProperty ("name", v["name"].toString().trim().substring (0, 40)); return clean;
}
var Library::read (const String& id) const {
    const auto f = fileOf (id); if (f == File() || ! f.existsAsFile()) return {}; auto p = parse (f.loadFileAsString()); if (auto* o = p.getDynamicObject()) o->setProperty ("id", id); return p;
}
String Library::save (var preset) {
    auto p = parse (juce::JSON::toString (preset, true)); auto* o = p.getDynamicObject(); if (o == nullptr) return {};
    auto id = preset["id"].toString(); if (fileOf (id) == File()) id = "u-" + String::toHexString (juce::Random::getSystemRandom().nextInt64()).paddedLeft ('0', 16) + String::toHexString (juce::Time::currentTimeMillis());
    if (! p.hasProperty ("made")) o->setProperty ("made", juce::Time::getCurrentTime().toISO8601 (true));
    const juce::InterProcessLock::ScopedLockType l (lock); if (! folder.createDirectory()) return {}; return fileOf (id).replaceWithText (juce::JSON::toString (p, false)) ? id : String();
}
bool Library::remove (const String& id) { const juce::InterProcessLock::ScopedLockType l (lock); const auto f = fileOf (id); return f != File() && f.existsAsFile() && f.deleteFile(); }

var Library::marks() const { return juce::JSON::parse (folder.getChildFile ("marks").loadFileAsString()); }
void Library::mark (const char* list, const String& id, bool on) {
    if (id.isEmpty() || id.length() > 64) return;
    const juce::InterProcessLock::ScopedLockType l (lock); if (! folder.createDirectory()) return;     // read again each time: another instance may have written since
    const auto old = marks(); auto* o = new juce::DynamicObject(); const var v (o); const bool recent = String (list) == "recent";
    for (const char* name : { "favourites", "recent" }) { juce::Array<var> a; if (const auto* had = old[name].getArray()) a = *had; if (String (name) == list) { a.removeAllInstancesOf (id); if (on) a.insert (0, id); if (recent) while (a.size() > kMostRecent) a.removeLast(); } o->setProperty (name, a); }
    folder.getChildFile ("marks").replaceWithText (juce::JSON::toString (v, true));
}
void Library::favourite (const String& id, bool on) { mark ("favourites", id, on); }
void Library::used (const String& id) { mark ("recent", id, true); }

juce::Time Library::changed() const { return juce::jmax (folder.getLastModificationTime(), folder.getChildFile ("marks").getLastModificationTime()); }
var Library::all() const {
    const juce::InterProcessLock::ScopedLockType l (lock); juce::Array<var> list;
    for (const auto& f : folder.findChildFiles (File::findFiles, false, "*.json")) {
        auto p = read (f.getFileNameWithoutExtension()); auto* o = p.getDynamicObject(); if (o == nullptr) continue;                    // a file that is not a preset is left alone
        if (p["samples"].size() > 0) { juce::Array<var> has; for (int k = 0; k < 2; ++k) has.add (p["samples"][k]["audio"].toString().isNotEmpty()); o->removeProperty ("samples"); o->setProperty ("samples", has); } list.add (p);      // removed first: JUCE finds a list of objects equal to a list of booleans
    }
    const auto m = marks(); auto* o = new juce::DynamicObject(); const var v (o); o->setProperty ("presets", list); for (const char* name : { "favourites", "recent" }) o->setProperty (name, m[name].isArray() ? m[name] : var (juce::Array<var>())); return v;
}

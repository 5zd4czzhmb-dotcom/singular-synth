#pragma once
#include <juce_events/juce_events.h>

/** Puts a downloaded version in the place of the plugin that is running, on a Mac. Knows nothing of the network.
    The old bundle is moved aside, never written into: the music software keeps the copy it has open until it closes.
    Everything is prepared and checked in a private folder beside the plugin, so what takes its place is what was checked.
    When the folder needs an administrator, macOS itself asks for the password; the plugin never sees it. */
namespace mac_update {
struct Job { juce::File zip, bundle; juce::String sha256, version, id, name, prompt; };       // id: bundle identifier; name: "X.vst3" inside the zip
enum class Result { done, cancelled, damaged, refused, stopped };

/** The .vst3 this code runs from; no file when it runs from anything else, or through a link. */
inline juce::File ownBundle() {
    const auto f = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory().getParentDirectory().getParentDirectory();
    return f.hasFileExtension ("vst3") && f.isDirectory() && ! f.isSymbolicLink() ? f : juce::File();
}
/** The version on the disk, which is not the one that is running once an update is in place. */
inline juce::String versionOf (const juce::File& bundle) {
    if (const auto x = juce::parseXML (bundle.getChildFile ("Contents/Info.plist"))) if (const auto* d = x->getChildByName ("dict"))
        for (auto* k : d->getChildWithTagNameIterator ("key")) if (k->getAllSubText() == "CFBundleShortVersionString") if (auto* v = k->getNextElement()) return v->getAllSubText().trim();
    return {};
}
/** $1 zip, $2 SHA-256, $3 plugin to replace, $4 identifier, $5 version, $6 name in the zip. Says "result ok", "result damaged" or "result refused". */
inline const char* script() { return R"SH(
trap '' PIPE HUP; PATH=/usr/bin:/bin:/usr/sbin:/sbin; export PATH; umask 022; work=
end() { [ -n "$work" ] && rm -rf "$work"; echo "result $1"; exit 0; }
[ -d "$3/Contents" ] && [ ! -L "$3" ] || end refused
work=$(mktemp -d "${3%/*}/.update-XXXXXXXX") || end refused
cp "$1" "$work/new.zip" || end refused
sum=$( { shasum -a 256 "$work/new.zip" || openssl dgst -sha256 -r "$work/new.zip"; } 2>/dev/null | head -n 1 | cut -c 1-64)
[ "$sum" = "$2" ] || end damaged
mkdir "$work/new" && ditto -x -k "$work/new.zip" "$work/new" || end damaged
new="$work/new/$6"; [ -d "$new/Contents" ] && [ ! -L "$new" ] || end damaged
says() { /usr/libexec/PlistBuddy -c "Print :$1" "$new/Contents/Info.plist"; }
[ "$(says CFBundleIdentifier)" = "$4" ] && [ "$(says CFBundleShortVersionString)" = "$5" ] || end damaged
codesign --verify --deep --strict "$new" || end damaged
xattr -dr com.apple.quarantine "$new" 2>/dev/null
[ "$(id -u)" != 0 ] || chown -hR "$(stat -f %u:%g "$3")" "$new" || end refused
chmod -R u+rwX,go+rX "$new" || end refused
mv "$3" "$work/old" || end refused
mv "$new" "$3" || { mv "$work/old" "$3"; end refused; }
end ok
)SH"; }

/** Waits for the command, but lets it finish alone if the window closes: it is never cut in the middle. */
inline Result run (const juce::StringArray& command, juce::Thread& t) {
    juce::ChildProcess p; if (! p.start (command)) return Result::refused;
    while (p.isRunning()) { if (t.threadShouldExit()) return Result::stopped; juce::Thread::sleep (50); }
    const auto said = p.readAllProcessOutput();
    return said.contains ("result ok") ? Result::done : said.contains ("result damaged") ? Result::damaged : said.contains ("(-128)") ? Result::cancelled : Result::refused;
}
/** `account` is only for the automatic tests, where nobody can type the password. */
inline Result install (const Job& j, juce::Thread& t, const juce::String& account = {}) {
    if (! j.bundle.isDirectory() || ! j.zip.existsAsFile() || j.sha256.length() != 64) return Result::refused;
    const juce::StringArray what { script(), "update", j.zip.getFullPathName(), j.sha256, j.bundle.getFullPathName(), j.id, j.version, j.name };
    if (j.bundle.getParentDirectory().hasWriteAccess() && j.bundle.hasWriteAccess() && j.bundle.getChildFile ("Contents").hasWriteAccess()) {
        juce::StringArray c { "/bin/sh", "-c" }; c.addArray (what); if (const auto r = run (c, t); r != Result::refused) return r;
    }
    juce::StringArray c { "/usr/bin/osascript", "-e", "on run argv", "-e", "set c to \"/bin/sh -c\"", "-e", "repeat with a in items 2 thru -1 of argv", "-e", "set c to c & \" \" & quoted form of (contents of a)", "-e", "end repeat",
                          "-e", "do shell script c with prompt (item 1 of argv)" + account + " with administrator privileges", "-e", "end run", j.prompt };
    c.addArray (what); return run (c, t);
}
}

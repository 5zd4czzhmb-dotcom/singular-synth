#include "Updater.h"
#include "WinUpdate.h"
#include <juce_cryptography/juce_cryptography.h>
using juce::String;

static const char* const kRepo = "5zd4czzhmb-dotcom/singular-synth";
#if JUCE_WINDOWS
static const char* const kAsset = "SINGULAR-Setup.exe";
#else
static const char* const kAsset = "SINGULAR-macOS.zip";
#endif
#if JUCE_MAC || JUCE_WINDOWS
static const char* const kAgain = "Save your project, close your music software and open it again: the new version will be there.";
#endif
static juce::File memo() {
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    f = f.getChildFile ("Application Support");
   #endif
    return f.getChildFile ("SINGULAR").getChildFile ("last-update-check");
}

Updater::Updater() : Thread ("SINGULAR update") {}
Updater::~Updater() { stopThread (8000); }

bool Updater::isNewer (const String& a, const String& b) {
    const auto x = juce::StringArray::fromTokens (a.trimCharactersAtStart ("v"), ".", {}), y = juce::StringArray::fromTokens (b.trimCharactersAtStart ("v"), ".", {});
    for (int i = 0; i < 3; ++i) if (const int p = x[i].getIntValue(), q = y[i].getIntValue(); p != q) return p > q;
    return false;
}
bool Updater::isOurs (const String& url) { return url.startsWith ("https://github.com/" + String (kRepo) + "/releases/download/") && ! url.contains (".."); }
Updater::Release Updater::parse (const String& text, const String& asset) {
    const auto j = juce::JSON::parse (text); Release r; const auto tag = j["tag_name"].toString();
    if (! tag.startsWithChar ('v') || ! tag.substring (1).containsOnly ("0123456789.") || (bool) j["draft"] || (bool) j["prerelease"]) return {};
    if (const auto* assets = j["assets"].getArray()) for (const auto& a : *assets) if (a["name"].toString() == asset) {
        const auto digest = a["digest"].toString(); r.url = a["browser_download_url"].toString(); r.size = (juce::int64) a["size"];
        r.sha256 = digest.startsWith ("sha256:") ? digest.substring (7).toLowerCase() : String();
    }
    if (! isOurs (r.url) || r.sha256.length() != 64) return {};              // the installer of this release is not there yet
    r.version = tag.substring (1); r.page = "https://github.com/" + String (kRepo) + "/releases/tag/" + tag; return r;
}

void Updater::set (Status s) { { const juce::ScopedLock l (lock); now = std::move (s); } sendChangeMessage(); }
/** A version already in place only waits for the music software to be opened again. */
void Updater::announce (const Release& r) {
    if (r.version.isEmpty() || ! isNewer (r.version, JucePlugin_VersionString)) return; found = r;
   #if JUCE_MAC || JUCE_WINDOWS
   #if JUCE_MAC
    const auto there = mac_update::versionOf (place);
   #else
    const auto there = win_update::versionOf (place);
   #endif
    if (there.isNotEmpty() && ! isNewer (r.version, there)) return set ({ State::ready, r.version, kAgain, 1 });
   #endif
    set ({ State::available, r.version, {}, 0 });
}
void Updater::check() {
   #if JUCE_WINDOWS || JUCE_MAC
    if (isThreadRunning() || status().state != State::idle) return;
    const auto f = memo(); if (f.existsAsFile() && juce::Time::getCurrentTime() - f.getLastModificationTime() < juce::RelativeTime::hours (1)) {
        // a version already found is still announced, without asking again
        announce (parse (f.loadFileAsString(), kAsset));
        return;
    }
    startThread (Priority::low);
   #endif
}
void Updater::install() {
    const auto s = status().state; if (isThreadRunning() || found.url.isEmpty() || (s != State::available && s != State::failed)) return;
   #if JUCE_MAC
    if (place == juce::File()) { juce::URL (found.page).launchInDefaultBrowser(); return; }
   #endif
    wantInstall = true; set ({ State::downloading, found.version, {}, 0 }); startThread();
}
void Updater::run() { if (wantInstall.exchange (false)) download(); else lookUp(); }

void Updater::lookUp() {
    int code = 0; auto in = juce::URL ("https://api.github.com/repos/" + String (kRepo) + "/releases/latest").createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (6000).withStatusCode (&code).withExtraHeaders ("Accept: application/vnd.github+json"));
    if (in == nullptr || code != 200 || threadShouldExit()) return;
    const auto text = in->readEntireStreamAsString(); const auto r = parse (text, kAsset); memo().getParentDirectory().createDirectory(); memo().replaceWithText (text);
    announce (r);
}
void Updater::download() {
    const auto fail = [this] (const String& why) { set ({ State::failed, found.version, why, 0 }); };
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SINGULAR-update"); folder.deleteRecursively(); folder.createDirectory();
    const auto file = folder.getChildFile (kAsset); int code = 0;
    auto in = juce::URL (found.url).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (15000).withNumRedirectsToFollow (5).withStatusCode (&code));
    if (in == nullptr || code != 200) return fail ("The download could not start. Check the connection, then try again.");
    {
        juce::FileOutputStream out (file); if (! out.openedOk()) return fail ("The download could not be written to the disk.");
        juce::HeapBlock<char> block (65536); juce::int64 done = 0; double shown = 0;
        while (! threadShouldExit()) {
            const int n = in->read (block, 65536); if (n <= 0) break; if (! out.write (block, (size_t) n) || (done += n) > 200'000'000) return fail ("The download could not be written to the disk.");
            if (const double p = found.size > 0 ? (double) done / (double) found.size : 0; p - shown > .02) { shown = p; set ({ State::downloading, found.version, {}, juce::jmin (1.0, p) }); }
        }
    }
    if (threadShouldExit()) return;
    if (juce::SHA256 (file).toHexString().toLowerCase() != found.sha256) { file.deleteFile(); return fail ("The downloaded file was incomplete and has been deleted. Try again."); }
   #if JUCE_MAC
    set ({ State::downloading, found.version, "Installing. If macOS asks for your password, it is to replace the plugin.", 1 });
    const auto r = mac_update::install ({ file, place, found.sha256, found.version, "audio.singular.synth", "SINGULAR.vst3", "SINGULAR wants to install version " + found.version + "." }, *this);
    if (r == mac_update::Result::stopped) return; folder.deleteRecursively();
    if (r == mac_update::Result::cancelled) return fail ("Installation cancelled. Nothing has changed.");
    if (r == mac_update::Result::damaged) return fail ("The downloaded version is not usable. Nothing has changed.");
    if (r != mac_update::Result::done) return fail ("macOS did not let the plugin be replaced. Nothing has changed.");
    return set ({ State::ready, found.version, kAgain, 1 });
   #else
    set ({ State::downloading, found.version, "Installing. Windows asks for your permission: choose Yes.", 1 });
    const auto r = win_update::install (file, *this);
    if (r == win_update::Result::stopped) return; folder.deleteRecursively();
    if (r == win_update::Result::cancelled) return fail ("Installation cancelled. Nothing has changed.");
    if (r != win_update::Result::done) return fail ("Windows could not install the new version. Close your music software, then run SINGULAR-Setup.exe from the download page.");
    if (const auto there = win_update::versionOf (place); there.isNotEmpty() && isNewer (found.version, there)) return fail ("The new version is in Common Files\\VST3, but your music software uses another copy: " + place.getFullPathName() + ". Remove that copy, then scan your plugins again.");
    return set ({ State::ready, found.version, kAgain, 1 });
   #endif
}

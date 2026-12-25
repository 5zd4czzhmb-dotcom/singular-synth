#include "Updater.h"
#include <juce_cryptography/juce_cryptography.h>
using juce::String;

static const char* const kRepo = "5zd4czzhmb-dotcom/singular-synth";
#if JUCE_WINDOWS
static const char* const kAsset = "SINGULAR-Setup.exe";
#else
static const char* const kAsset = "SINGULAR-macOS.zip";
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
void Updater::check() {
   #if JUCE_WINDOWS || JUCE_MAC
    if (isThreadRunning() || status().state != State::idle) return;
    const auto f = memo(); if (f.existsAsFile() && juce::Time::getCurrentTime() - f.getLastModificationTime() < juce::RelativeTime::hours (20)) {
        // a version already found is still announced, without asking again
        if (const auto r = parse (f.loadFileAsString(), kAsset); r.version.isNotEmpty() && isNewer (r.version, JucePlugin_VersionString)) { found = r; set ({ State::available, r.version, {}, 0 }); }
        return;
    }
    startThread (Priority::low);
   #endif
}
void Updater::install() {
    const auto s = status().state; if (isThreadRunning() || found.url.isEmpty() || (s != State::available && s != State::failed)) return;
   #if JUCE_WINDOWS
    wantInstall = true; set ({ State::downloading, found.version, {}, 0 }); startThread();
   #else
    juce::URL (found.page).launchInDefaultBrowser();
   #endif
}
void Updater::run() { if (wantInstall.exchange (false)) download(); else lookUp(); }

void Updater::lookUp() {
    int code = 0; auto in = juce::URL ("https://api.github.com/repos/" + String (kRepo) + "/releases/latest").createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (6000).withStatusCode (&code).withExtraHeaders ("Accept: application/vnd.github+json"));
    if (in == nullptr || code != 200 || threadShouldExit()) return;
    const auto text = in->readEntireStreamAsString(); const auto r = parse (text, kAsset); memo().getParentDirectory().createDirectory(); memo().replaceWithText (text);
    if (r.version.isNotEmpty() && isNewer (r.version, JucePlugin_VersionString)) { found = r; set ({ State::available, r.version, {}, 0 }); }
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
    if (! file.startAsProcess()) return fail ("Windows did not start the installer.");
    set ({ State::ready, found.version, {}, 1 });
}

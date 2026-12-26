#include "Updater.h"
#include <juce_cryptography/juce_cryptography.h>
using juce::String;

#define KBB_REPO "5zd4czzhmb-dotcom/singular-synth"
#define KBB_TAG "latest-kick-bass-booster"
static const char* const kDownloads = "https://github.com/" KBB_REPO "/releases/download/" KBB_TAG "/";
static const char* const kPage = "https://github.com/" KBB_REPO "/releases/tag/" KBB_TAG;
static const char* const kApi = "https://api.github.com/repos/" KBB_REPO "/releases/tags/" KBB_TAG;
static const char* const kName = "KICK BASS BOOSTER ";
#if JUCE_MAC
static const char* const kAsset = "KICK-BASS-BOOSTER-macOS.zip";
#else
static const char* const kAsset = "KICK-BASS-BOOSTER-Setup.exe";
#endif
static juce::File memo() {
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    f = f.getChildFile ("Application Support");
   #endif
    return f.getChildFile ("KICK BASS BOOSTER").getChildFile ("last-update-check");
}

Updater::Updater() : Thread ("KICK BASS BOOSTER update") {}
Updater::~Updater() { stopThread (8000); }

bool Updater::isNewer (const String& a, const String& b) {
    const auto x = juce::StringArray::fromTokens (a, ".", {}), y = juce::StringArray::fromTokens (b, ".", {});
    for (int i = 0; i < 3; ++i) if (const int p = x[i].getIntValue(), q = y[i].getIntValue(); p != q) return p > q;
    return false;
}
bool Updater::isOurs (const String& url) { return url.startsWith (kDownloads) && ! url.contains (".."); }
/** The tag never changes, the version is in the name of the release: "KICK BASS BOOSTER 0.9.1 (test)". */
Updater::Release Updater::parse (const String& text, const String& asset) {
    const auto j = juce::JSON::parse (text); const auto name = j["name"].toString(); Release r;
    if (j["tag_name"].toString() != KBB_TAG || (bool) j["draft"] || ! name.startsWith (kName)) return {};
    const auto version = name.substring (String (kName).length()).upToFirstOccurrenceOf (" ", false, false); if (juce::StringArray::fromTokens (version, ".", {}).size() != 3 || ! version.containsOnly ("0123456789.")) return {};
    if (const auto* assets = j["assets"].getArray()) for (const auto& a : *assets) if (a["name"].toString() == asset) {
        const auto digest = a["digest"].toString(); r.url = a["browser_download_url"].toString(); r.size = (juce::int64) a["size"];
        r.sha256 = digest.startsWith ("sha256:") ? digest.substring (7).toLowerCase() : String();
    }
    if (! isOurs (r.url) || r.sha256.length() != 64) return {};              // the installer of this version is not there yet
    r.version = version; return r;
}

void Updater::set (Status s) { { const juce::ScopedLock l (lock); now = std::move (s); } sendChangeMessage(); }
void Updater::check() {
   #if JUCE_WINDOWS || JUCE_MAC
    if (isThreadRunning() || status().state != State::idle) return;
    const auto f = memo(); if (f.existsAsFile() && juce::Time::getCurrentTime() - f.getLastModificationTime() < juce::RelativeTime::hours (1)) {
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
    juce::URL (kPage).launchInDefaultBrowser();
   #endif
}
void Updater::run() { if (wantInstall.exchange (false)) download(); else lookUp(); }

void Updater::lookUp() {
    int code = 0; auto in = juce::URL (kApi).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (6000).withStatusCode (&code).withExtraHeaders ("Accept: application/vnd.github+json"));
    if (in == nullptr || code != 200 || threadShouldExit()) return;
    const auto text = in->readEntireStreamAsString(); const auto r = parse (text, kAsset); memo().getParentDirectory().createDirectory(); memo().replaceWithText (text);
    if (r.version.isNotEmpty() && isNewer (r.version, JucePlugin_VersionString)) { found = r; set ({ State::available, r.version, {}, 0 }); }
}
void Updater::download() {
    // the release is read again first: its files may have been replaced since it was announced
    int code = 0; if (auto in = juce::URL (kApi).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (6000).withStatusCode (&code).withExtraHeaders ("Accept: application/vnd.github+json")); in != nullptr && code == 200) if (const auto r = parse (in->readEntireStreamAsString(), kAsset); r.version.isNotEmpty()) found = r;
    const auto fail = [this] (const String& why) { set ({ State::failed, found.version, why, 0 }); };
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("KICK-BASS-BOOSTER-update"); folder.deleteRecursively(); folder.createDirectory();
    const auto file = folder.getChildFile (kAsset); code = 0;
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

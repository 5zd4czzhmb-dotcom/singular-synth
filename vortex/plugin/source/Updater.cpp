#include "Updater.h"
#include <juce_cryptography/juce_cryptography.h>
using juce::String;
static String fr (const char* text) { return String::fromUTF8 (text); }

#define VORTEX_REPO "5zd4czzhmb-dotcom/singular-synth"
#define VORTEX_TAG "latest-vortex"
static const char* const kDownloads = "https://github.com/" VORTEX_REPO "/releases/download/" VORTEX_TAG "/";
static const char* const kPage = "https://github.com/" VORTEX_REPO "/releases/tag/" VORTEX_TAG;
static const char* const kApi = "https://api.github.com/repos/" VORTEX_REPO "/releases/tags/" VORTEX_TAG;
static const char* const kName = "VORTEX ";
#if JUCE_MAC
static const char* const kAsset = "VORTEX-macOS.zip";
#else
static const char* const kAsset = "VORTEX-Windows.zip";
#endif
#if JUCE_MAC
static const char* const kAgain = "Version installée. Enregistre ton projet, ferme FL Studio et rouvre-le : la nouvelle version sera là.";
#endif
static juce::File memo() {
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    f = f.getChildFile ("Application Support");
   #endif
    return f.getChildFile ("VORTEX").getChildFile ("last-update-check");
}

Updater::Updater() : Thread ("VORTEX update") {}
Updater::~Updater() { stopThread (8000); }

bool Updater::isNewer (const String& a, const String& b) {
    const auto x = juce::StringArray::fromTokens (a, ".", {}), y = juce::StringArray::fromTokens (b, ".", {});
    for (int i = 0; i < 3; ++i) if (const int p = x[i].getIntValue(), q = y[i].getIntValue(); p != q) return p > q;
    return false;
}
bool Updater::isOurs (const String& url) { return url.startsWith (kDownloads) && ! url.contains (".."); }
/** The tag never changes, the version is in the name of the release: "VORTEX 0.11.1 (test)". */
Updater::Release Updater::parse (const String& text, const String& asset) {
    const auto j = juce::JSON::parse (text); const auto name = j["name"].toString(); Release r;
    if (j["tag_name"].toString() != VORTEX_TAG || (bool) j["draft"] || ! name.startsWith (kName)) return {};
    const auto version = name.substring (String (kName).length()).upToFirstOccurrenceOf (" ", false, false); if (juce::StringArray::fromTokens (version, ".", {}).size() != 3 || ! version.containsOnly ("0123456789.")) return {};
    if (const auto* assets = j["assets"].getArray()) for (const auto& a : *assets) if (a["name"].toString() == asset) {
        const auto digest = a["digest"].toString(); r.url = a["browser_download_url"].toString(); r.size = (juce::int64) a["size"];
        r.sha256 = digest.startsWith ("sha256:") ? digest.substring (7).toLowerCase() : String();
    }
    if (! isOurs (r.url) || r.sha256.length() != 64) return {};              // the file of this version is not there yet
    r.version = version; return r;
}

void Updater::set (Status s) { { const juce::ScopedLock l (lock); now = std::move (s); } sendChangeMessage(); }
/** On a Mac, a version already in place only waits for the music software to be opened again. */
void Updater::announce (const Release& r) {
    if (r.version.isEmpty() || ! isNewer (r.version, JucePlugin_VersionString)) return; found = r;
   #if JUCE_MAC
    if (const auto there = mac_update::versionOf (place); there.isNotEmpty() && ! isNewer (r.version, there)) return set ({ State::ready, r.version, fr (kAgain), 1 });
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
    if (place != juce::File()) { wantInstall = true; set ({ State::downloading, found.version, {}, 0 }); startThread(); return; }
   #endif
    juce::URL (kPage).launchInDefaultBrowser();
}
void Updater::run() { if (wantInstall.exchange (false)) download(); else lookUp(); }

void Updater::lookUp() {
    int code = 0; auto in = juce::URL (kApi).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (6000).withStatusCode (&code).withExtraHeaders ("Accept: application/vnd.github+json"));
    if (in == nullptr || code != 200 || threadShouldExit()) return;
    const auto text = in->readEntireStreamAsString(); const auto r = parse (text, kAsset); memo().getParentDirectory().createDirectory(); memo().replaceWithText (text);
    announce (r);
}
void Updater::download() {
    // the release is read again first: its files may have been replaced since it was announced
    int code = 0; if (auto in = juce::URL (kApi).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (6000).withStatusCode (&code).withExtraHeaders ("Accept: application/vnd.github+json")); in != nullptr && code == 200) if (const auto r = parse (in->readEntireStreamAsString(), kAsset); r.version.isNotEmpty()) found = r;
    const auto fail = [this] (const String& why) { set ({ State::failed, found.version, why, 0 }); };
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("VORTEX-update"); folder.deleteRecursively(); folder.createDirectory();
    const auto file = folder.getChildFile (kAsset); code = 0;
    auto in = juce::URL (found.url).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (15000).withNumRedirectsToFollow (5).withStatusCode (&code));
    if (in == nullptr || code != 200) return fail (fr ("Le téléchargement n'a pas pu démarrer. Vérifie la connexion, puis réessaie."));
    {
        juce::FileOutputStream out (file); if (! out.openedOk()) return fail (fr ("Le téléchargement n'a pas pu être écrit sur le disque."));
        juce::HeapBlock<char> block (65536); juce::int64 done = 0; double shown = 0;
        while (! threadShouldExit()) {
            const int n = in->read (block, 65536); if (n <= 0) break; if (! out.write (block, (size_t) n) || (done += n) > 200'000'000) return fail (fr ("Le téléchargement n'a pas pu être écrit sur le disque."));
            if (const double p = found.size > 0 ? (double) done / (double) found.size : 0; p - shown > .02) { shown = p; set ({ State::downloading, found.version, {}, juce::jmin (1.0, p) }); }
        }
    }
    if (threadShouldExit()) return;
    if (juce::SHA256 (file).toHexString().toLowerCase() != found.sha256) { file.deleteFile(); return fail (fr ("Le fichier reçu était incomplet et a été supprimé. Réessaie.")); }
   #if JUCE_MAC
    set ({ State::downloading, found.version, fr ("Installation. Si macOS demande ton mot de passe, c'est pour remplacer le plugin."), 1 });
    const auto r = mac_update::install ({ file, place, found.sha256, found.version, "audio.vortex.synth", "VORTEX.vst3", "VORTEX veut installer la version " + found.version + "." }, *this);
    if (r == mac_update::Result::stopped) return; folder.deleteRecursively();
    if (r == mac_update::Result::cancelled) return fail (fr ("Installation annulée. Rien n'a changé."));
    if (r == mac_update::Result::damaged) return fail (fr ("La version reçue est inutilisable. Rien n'a changé."));
    if (r != mac_update::Result::done) return fail (fr ("macOS n'a pas laissé remplacer le plugin. Rien n'a changé."));
    return set ({ State::ready, found.version, fr (kAgain), 1 });
   #endif
}

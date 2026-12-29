// The rules of the update notice, without the network: which release is announced, and what may be downloaded.
#include "../source/Updater.h"
static int failures = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); failures += ! ok; }
#define HOME "https://github.com/5zd4czzhmb-dotcom/singular-synth/releases/download/"
static juce::String release (const char* tag, const char* name, const char* url, const char* digest, const char* extra = "") {
    return juce::String (R"({"tag_name":")") + tag + R"(","name":")" + name + R"(","prerelease":true,)" + extra + R"("assets":[{"name":"other.png","browser_download_url":"x"},{"name":"VORTEX-macOS.zip","size":5000000,"digest":")" + digest + R"(","browser_download_url":")" + url + R"("}]})";
}
int main() {
    const char* tag = "latest-vortex", *name = "VORTEX 0.10.0 (test)", *good = HOME "latest-vortex/VORTEX-macOS.zip", *sha = "sha256:93c3c48785a2b075f6d8ea72e152fbad836764c5c216ff6f8fd3b4f68760fe5a"; const juce::String file = "VORTEX-macOS.zip";
    check (Updater::isNewer ("0.9.1", "0.9.0") && Updater::isNewer ("0.10.0", "0.9.9") && Updater::isNewer ("1.0.0", "0.99.0"), "newer versions are recognised");
    check (! Updater::isNewer ("0.9.0", "0.9.0") && ! Updater::isNewer ("0.8.0", "0.9.0") && ! Updater::isNewer ("", "0.9.0"), "the same version and older ones are not announced");
    const auto r = Updater::parse (release (tag, name, good, sha), file); check (r.version == "0.10.0" && r.url == good && r.sha256.length() == 64 && r.size == 5000000, "the release is read, its version from its name");
    const auto refused = [&] (const juce::String& json) { return Updater::parse (json, file).version.isEmpty(); };
    check (refused (release ("v3.1.0", name, HOME "v3.1.0/VORTEX-macOS.zip", sha)) && refused (release ("latest-kick-bass-booster", "KICK BASS BOOSTER 1.2.0", good, sha)), "the releases of the other plugins are never read");
    check (refused (release (tag, name, HOME "latest-kick-bass-booster/VORTEX-macOS.zip", sha)), "nor their files");
    check (refused (release (tag, name, good, "")), "no checksum: refused");
    check (refused (release (tag, name, "https://example.com/VORTEX-macOS.zip", sha)) && refused (release (tag, name, "https://github.com/someone/singular-synth/releases/download/latest-vortex/VORTEX-macOS.zip", sha)), "another site or another account: refused");
    check (! Updater::isOurs (HOME "latest-vortex/../../../../x/y.exe"), "a path that climbs out: refused");
    check (refused (release (tag, name, good, sha, R"("draft":true,)")) && refused (release (tag, "VORTEX", good, sha)) && refused (release (tag, "VORTEX soon (test)", good, sha)) && refused ("not json") && refused (""), "drafts, a name without version and anything else are ignored");
    check (Updater::parse (release (tag, name, good, sha), "VORTEX-Windows.zip").version.isEmpty(), "file not published yet: silent");
    std::printf (failures ? "%d failure(s)\n" : "all good\n", failures); return failures ? 1 : 0;
}

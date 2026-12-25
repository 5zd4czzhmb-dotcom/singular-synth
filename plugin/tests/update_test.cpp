// The rules of the update notice, without the network: which release is announced, and what may be downloaded.
#include "../source/Updater.h"
static int failures = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); failures += ! ok; }
static juce::String release (const char* tag, const char* url, const char* digest, const char* extra = "") {
    return juce::String (R"({"tag_name":")") + tag + R"(",)" + extra + R"("assets":[{"name":"other.png","browser_download_url":"x"},{"name":"SINGULAR-Setup.exe","size":5000000,"digest":")" + digest + R"(","browser_download_url":")" + url + R"("}]})";
}
int main() {
    const char* good = "https://github.com/5zd4czzhmb-dotcom/singular-synth/releases/download/v3.1.0/SINGULAR-Setup.exe";
    const char* sha = "sha256:93c3c48785a2b075f6d8ea72e152fbad836764c5c216ff6f8fd3b4f68760fe5a"; const juce::String file = "SINGULAR-Setup.exe";
    check (Updater::isNewer ("3.0.1", "3.0.0") && Updater::isNewer ("3.10.0", "3.9.9") && Updater::isNewer ("v4.0.0", "3.9.9"), "newer versions are recognised");
    check (! Updater::isNewer ("3.0.0", "3.0.0") && ! Updater::isNewer ("2.1.0", "3.0.0") && ! Updater::isNewer ("", "3.0.0"), "the same version and older ones are not announced");
    const auto r = Updater::parse (release ("v3.1.0", good, sha), file); check (r.version == "3.1.0" && r.url == good && r.sha256.length() == 64 && r.size == 5000000, "a complete release is read");
    check (r.page == "https://github.com/5zd4czzhmb-dotcom/singular-synth/releases/tag/v3.1.0", "its page");
    check (Updater::parse (release ("v3.1.0", good, ""), file).version.isEmpty(), "no checksum: refused");
    check (Updater::parse (release ("v3.1.0", "https://example.com/SINGULAR-Setup.exe", sha), file).version.isEmpty(), "another site: refused");
    check (Updater::parse (release ("v3.1.0", "https://github.com/someone/singular-synth/releases/download/v3.1.0/SINGULAR-Setup.exe", sha), file).version.isEmpty(), "another account: refused");
    check (! Updater::isOurs ("https://github.com/5zd4czzhmb-dotcom/singular-synth/releases/download/../../../x/y.exe"), "a path that climbs out: refused");
    check (Updater::parse (release ("v3.1.0", good, sha, R"("prerelease":true,)"), file).version.isEmpty() && Updater::parse (release ("v3.1.0", good, sha, R"("draft":true,)"), file).version.isEmpty(), "drafts and trial versions are not announced");
    check (Updater::parse (release ("nightly", good, sha), file).version.isEmpty() && Updater::parse ("not json", file).version.isEmpty() && Updater::parse ("", file).version.isEmpty(), "anything else is ignored");
    check (Updater::parse (release ("v3.1.0", good, sha), "SINGULAR-macOS.zip").version.isEmpty(), "installer not published yet: silent");
    std::printf (failures ? "%d failure(s)\n" : "all good\n", failures); return failures ? 1 : 0;
}

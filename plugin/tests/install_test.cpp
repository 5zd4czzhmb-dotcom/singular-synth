// Mac only: a downloaded version takes the place of the plugin, for real, on copies.
// Usage: install_test <new version.zip> <plugin to replace.vst3> [administrator password]
//    or: install_test live <plugin to replace.vst3>      the published version, found, downloaded and put in place by the plugin's own code
// With a password, the plugin must be out of reach of the person running this: account "updater" stands in for the one who types it.
#include "../source/Updater.h"
#include <juce_cryptography/juce_cryptography.h>
using juce::File; using juce::String; using mac_update::Result;
static int failures = 0;
static void check (bool ok, const String& what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); failures += ! ok; }
static String print (const File& bundle) { String all; auto files = bundle.findChildFiles (File::findFiles, true); files.sort(); for (auto& f : files) all << f.getRelativePathFrom (bundle) << juce::SHA256 (f).toHexString(); return juce::SHA256 (all.toUTF8()).toHexString(); }
static int litter (const File& bundle) { return bundle.getParentDirectory().findChildFiles (File::findFilesAndDirectories, false, ".update-*").size(); }
struct Worker final : juce::Thread { std::function<void (juce::Thread&)> f; Worker() : Thread ("test") {} void run() override { f (*this); } };
static Result go (const mac_update::Job& j, const String& account = {}) { Result r {}; Worker w; w.f = [&] (juce::Thread& t) { r = mac_update::install (j, t, account); }; w.startThread(); w.waitForThreadToExit (-1); return r; }

static int live (const File& bundle) {
    const auto before = mac_update::versionOf (bundle);
    const auto wait = [] (Updater& u, auto until) { for (int i = 0; i < 1800 && ! until (u.status().state); ++i) juce::Thread::sleep (100); return u.status(); }; using S = Updater::State;
    { Updater u; u.place = bundle; u.check(); auto s = wait (u, [] (S x) { return x != S::idle; }); check (s.state == S::available, "announced: " + s.version); if (s.state != S::available) return 1;
      const auto old = File::createTempFile ("old"); bundle.copyDirectoryTo (old); u.install(); s = wait (u, [] (S x) { return x == S::ready || x == S::failed; }); check (s.state == S::ready, "downloaded, checked and put in place " + s.message);
      check (mac_update::versionOf (bundle) == s.version && s.version != before && print (bundle) != print (old) && litter (bundle) == 0, "on the disk: " + before + " became " + mac_update::versionOf (bundle)); old.deleteRecursively(); }
    { Updater u; u.place = bundle; u.check(); const auto s = wait (u, [] (S x) { return x != S::idle; }); check (s.state == S::ready, "window opened again before the restart: nothing is offered twice"); }
    return failures ? 1 : 0;
}
int main (int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui; if (argc < 3) return 2; const File bundle { String::fromUTF8 (argv[2]) }; if (String (argv[1]) == "live") return live (bundle);
    const File zip { String::fromUTF8 (argv[1]) }; const String account = argc > 3 ? " user name \"updater\" password \"" + String (argv[3]) + "\"" : String();
    const auto was = print (bundle), old = mac_update::versionOf (bundle); const mac_update::Job good { zip, bundle, juce::SHA256 (zip).toHexString(), NEW_VERSION, BUNDLE_ID, BUNDLE_NAME, "A test wants to install version " NEW_VERSION "." };
    const auto kept = [&] { return print (bundle) == was && litter (bundle) == 0; };
    if (account.isNotEmpty()) check (! bundle.getParentDirectory().hasWriteAccess(), "the folder needs an administrator");
    auto j = good; j.sha256 = String::repeatedString ("0", 64); check (go (j, account) == Result::damaged && kept(), "a file that changed after its check: refused, nothing moved");
    j = good; j.version = "99.0.0"; check (go (j, account) == Result::damaged && kept(), "another version than the announced one: refused, nothing moved");
    j = good; j.id = "com.example.other"; check (go (j, account) == Result::damaged && kept(), "another plugin: refused, nothing moved");
    j = good; j.zip = File::createTempFile (".zip"); j.zip.replaceWithText ("not a zip"); j.sha256 = juce::SHA256 (j.zip).toHexString(); check (go (j, account) == Result::damaged && kept(), "not a plugin: refused, nothing moved"); j.zip.deleteFile();
    if (account.isNotEmpty()) check (go (good, account.replace (argv[3], "wrong")) != Result::done && kept(), "wrong password: nothing moved");
    const auto done = go (good, account); check (done == Result::done && mac_update::versionOf (bundle) == NEW_VERSION && old != NEW_VERSION && litter (bundle) == 0, "version " + old + " replaced by " + mac_update::versionOf (bundle));
    check (print (bundle) != was, "the files are the new ones"); std::printf (failures ? "%d failure(s)\n" : "all good\n", failures); return failures ? 1 : 0;
}

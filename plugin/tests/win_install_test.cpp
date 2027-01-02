// Windows only: the release's installer takes the place of a plugin that is in use, started by the plugin's own code.
// Usage: win_install_test <SINGULAR-Setup.exe> <installed SINGULAR.vst3> <version expected>
#include "../source/WinUpdate.h"
#include <windows.h>
using juce::File; using juce::String;
static int failures = 0;
static void check (bool ok, const String& what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); failures += ! ok; }
struct Worker final : juce::Thread { std::function<void (juce::Thread&)> f; Worker() : Thread ("test") {} void run() override { f (*this); } };
int main (int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui; if (argc < 4) return 2; const File setup { String::fromUTF8 (argv[1]) }, bundle { String::fromUTF8 (argv[2]) }; const String wanted = String (argv[3]);
    const auto dll = bundle.getChildFile ("Contents/x86_64-win/" + bundle.getFileName()); const auto before = win_update::versionOf (bundle);
    const auto module = LoadLibraryW (dll.getFullPathName().toWideCharPointer()); check (module != nullptr, "version " + before + " is in use");
    check (! dll.deleteFile(), "Windows refuses to delete it meanwhile");
    auto r = win_update::Result::refused; Worker w; w.f = [&] (juce::Thread& t) { r = win_update::install (setup, t); }; const auto t0 = juce::Time::getMillisecondCounter(); w.startThread(); w.waitForThreadToExit (180000);
    check (r == win_update::Result::done, "installed in " + String ((juce::Time::getMillisecondCounter() - t0) / 1000.0, 1) + " s");
    const auto after = win_update::versionOf (bundle); check (after == wanted && before != wanted, "on the disk: " + before + " became " + after);
    check (module != nullptr && GetProcAddress (module, "GetPluginFactory") != nullptr, "the copy in use still answers");
    std::printf (failures ? "%d failure(s)\n" : "all good\n", failures); return failures ? 1 : 0;
}

#include "WinUpdate.h"
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shellapi.h>

// read from the description beside the plugin: asked about the file itself, Windows answers with the copy that is loaded
juce::String win_update::versionOf (const juce::File& bundle) {
    return bundle == juce::File() ? juce::String() : bundle.getChildFile ("Contents/Resources/moduleinfo.json").loadFileAsString().fromFirstOccurrenceOf ("\"Version\"", false, false).fromFirstOccurrenceOf ("\"", false, false).upToFirstOccurrenceOf ("\"", false, false);
}

win_update::Result win_update::install (const juce::File& setup, juce::Thread& t) {
    const auto path = setup.getFullPathName(); SHELLEXECUTEINFOW x {}; x.cbSize = sizeof (x); x.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    x.lpVerb = L"runas"; x.lpFile = path.toWideCharPointer(); x.lpParameters = L"/VERYSILENT /SUPPRESSMSGBOXES /NORESTART"; x.nShow = SW_SHOWNORMAL;
    const auto com = CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); const bool started = ShellExecuteExW (&x) != 0; const auto why = started ? 0 : GetLastError(); if (SUCCEEDED (com)) CoUninitialize();
    if (! started || x.hProcess == nullptr) return why == ERROR_CANCELLED ? Result::cancelled : Result::refused;
    DWORD code = STILL_ACTIVE; bool stopped = false;
    while (WaitForSingleObject (x.hProcess, 100) == WAIT_TIMEOUT) if (t.threadShouldExit()) { stopped = true; break; }
    if (! stopped) GetExitCodeProcess (x.hProcess, &code);
    CloseHandle (x.hProcess); return stopped ? Result::stopped : code == 0 ? Result::done : Result::refused;
}
#endif

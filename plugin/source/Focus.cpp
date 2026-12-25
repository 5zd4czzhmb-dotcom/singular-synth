#include "Focus.h"
#if defined (_WIN32)
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
void giveKeyboardToHost (void* nativeView) {
    const auto view = static_cast<HWND> (nativeView); if (view == nullptr) return;
    // the host's window around ours; the web view holds the focus in a window of its own, further inside
    const auto host = GetAncestor (view, GA_PARENT);
    SetFocus (host != nullptr && host != GetDesktopWindow() ? host : GetAncestor (view, GA_ROOT));
}
#elif ! defined (__APPLE__)
void giveKeyboardToHost (void*) {}
#endif

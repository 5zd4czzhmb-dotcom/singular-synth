#include "Focus.h"
#if defined (_WIN32)
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
struct HostKeyboard::Impl { HWND view = nullptr, before = nullptr; bool typing = false; };
HostKeyboard::HostKeyboard() : d (new Impl) {}
HostKeyboard::~HostKeyboard() { delete d; }
void HostKeyboard::watch (void* view) { d->view = static_cast<HWND> (view); const auto now = GetFocus(); if (d->view != nullptr && now != nullptr && now != d->view && ! IsChild (d->view, now)) d->before = now; }
void HostKeyboard::setTyping (bool on) { d->typing = on; }
void HostKeyboard::giveBack() {
    if (d->typing || d->view == nullptr) return;
    // the web view holds the focus in a window of its own, further inside ours
    if (d->before != nullptr && IsWindow (d->before) && IsWindowVisible (d->before) && GetAncestor (d->before, GA_ROOT) == GetAncestor (d->view, GA_ROOT)) { SetFocus (d->before); return; }
    const auto host = GetAncestor (d->view, GA_PARENT); SetFocus (host != nullptr && host != GetDesktopWindow() ? host : GetAncestor (d->view, GA_ROOT));
}
#elif ! defined (__APPLE__)
struct HostKeyboard::Impl {};
HostKeyboard::HostKeyboard() : d (nullptr) {}
HostKeyboard::~HostKeyboard() {}
void HostKeyboard::watch (void*) {}
void HostKeyboard::setTyping (bool) {}
void HostKeyboard::giveBack() {}
#endif

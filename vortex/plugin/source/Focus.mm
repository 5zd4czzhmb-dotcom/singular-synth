#include "Focus.h"
#import <AppKit/AppKit.h>
struct HostKeyboard::Impl {
    __weak NSView* view = nil; __weak NSResponder* before = nil; bool typing = false; id monitor = nil;
    static bool inside (NSResponder* r, NSView* v) { return [r isKindOfClass: [NSView class]] && [(NSView*) r isDescendantOf: v]; }       // our view, the web view in it
    void remember() { NSView* v = view; if (v == nil || v.window == nil) return; NSResponder* now = v.window.firstResponder; if (now != nil && ! inside (now, v)) before = now; }
    /** Some hosts draw the frame of a plugin in a window of their own and put ours on top of it: a click makes ours the active one. */
    NSWindow* frame() { NSWindow* w = view.window; NSWindow* p = w.parentWindow; return p != nil && [p canBecomeKeyWindow] && NSContainsRect (NSInsetRect (p.frame, -2, -2), w.frame) ? p : nil; }
    void giveBack() {
        NSView* v = view; NSWindow* w = v.window; if (typing || w == nil || ! inside (w.firstResponder, v)) return;
        NSResponder* old = before; if (old == w) { [w makeFirstResponder: nil]; return; }                                          // the window itself had it
        if ([old isKindOfClass: [NSView class]] && ((NSView*) old).window == w && [old acceptsFirstResponder] && [w makeFirstResponder: old]) return;
        for (NSView* host = v.superview; host != nil; host = host.superview) if ([host acceptsFirstResponder] && [w makeFirstResponder: host]) return;
        [w makeFirstResponder: nil];
    }
    void giveWindow() { NSWindow* p = typing ? nil : frame(); if (p != nil && view.window.isKeyWindow) [p makeKeyWindow]; }
};
HostKeyboard::HostKeyboard() : d (new Impl) {
    // a click remembers who had the keyboard; a key that would go to the interface while nothing is typed there goes to the host instead
    Impl* i = d; d->monitor = [NSEvent addLocalMonitorForEventsMatchingMask: NSEventMaskLeftMouseDown | NSEventMaskRightMouseDown | NSEventMaskKeyDown | NSEventMaskKeyUp handler: ^NSEvent* (NSEvent* e) {
        NSView* v = i->view; if (v != nil && v.window != nil && e.window == v.window) {
            if (e.type != NSEventTypeKeyDown && e.type != NSEventTypeKeyUp) i->remember();
            else { i->giveBack(); if (NSWindow* p = i->typing ? nil : i->frame()) { i->giveWindow(); [p sendEvent: [NSEvent keyEventWithType: e.type location: e.locationInWindow modifierFlags: e.modifierFlags timestamp: e.timestamp windowNumber: p.windowNumber context: nil characters: e.characters charactersIgnoringModifiers: e.charactersIgnoringModifiers isARepeat: e.isARepeat keyCode: e.keyCode]]; return nil; } }
        }
        return e; }];
}
HostKeyboard::~HostKeyboard() { [NSEvent removeMonitor: d->monitor]; d->monitor = nil; delete d; }
void HostKeyboard::watch (void* view) { d->view = (__bridge NSView*) view; d->remember(); }
void HostKeyboard::setTyping (bool on) { d->typing = on; }
void HostKeyboard::giveBack() { d->giveBack(); d->giveWindow(); }

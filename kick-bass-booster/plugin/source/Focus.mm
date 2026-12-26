#include "Focus.h"
#import <AppKit/AppKit.h>
void giveKeyboardToHost (void* nativeView) {
    NSView* view = (__bridge NSView*) nativeView; if (view == nil || view.window == nil) return;
    NSView* host = view.superview;
    if (host == nil || ! [host acceptsFirstResponder] || ! [view.window makeFirstResponder: host]) [view.window makeFirstResponder: nil];
}

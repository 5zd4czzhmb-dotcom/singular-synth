#pragma once
/** Hands the computer keyboard back to the host after a click in the interface, so that its typing keyboard and shortcuts keep working.
    nativeView: the window (HWND or NSView) of the plugin's editor. */
void giveKeyboardToHost (void* nativeView);

#pragma once
/** Leaves the computer keyboard to the host (its typing keyboard, its shortcuts), except while something is typed in one of our text fields.
    `view`: the window (HWND or NSView) of the plugin's editor. All on the message thread. */
class HostKeyboard {
public:
    HostKeyboard(); ~HostKeyboard();
    void watch (void* view);              // called often: remembers what had the keyboard in the host before a click in the plugin took it
    void setTyping (bool);                // a text field of the interface is being edited
    void giveBack();                      // to what had it, or else to the host's window around ours
    HostKeyboard (const HostKeyboard&) = delete; HostKeyboard& operator= (const HostKeyboard&) = delete;
private:
    struct Impl; Impl* d;
};

// The interface in the Mac's own web view, inside a window that belongs to a host.
// window_test plugin.html            : a click in the plugin leaves the computer keyboard to the host, a text field keeps it
// window_test plugin.html seconds [old]: what the interface costs while a sound plays (old: the way of 0.11.1, for comparison)
#include "vortex/Engine.h"
#include "../source/Focus.h"
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/resource.h>
#include <vector>
using namespace vortex;
static int hostKeys = 0, failures = 0; static bool ready = false, seen = true; static HostKeyboard* keyboard = nullptr;
@interface HostView : NSView @end
@implementation HostView
- (BOOL) acceptsFirstResponder { return YES; }
- (void) keyDown: (NSEvent*) e { (void) e; ++hostKeys; }
@end
@interface Plain : NSView @end
@implementation Plain
@end
/** The plugin's own view: a key that the interface leaves aside stops here, it does not reach the host. */
@interface Deaf : NSView @end
@implementation Deaf
- (void) keyDown: (NSEvent*) e { (void) e; }
- (void) keyUp: (NSEvent*) e { (void) e; }
@end
@interface Ears : NSObject <WKScriptMessageHandler> @end
@implementation Ears
- (void) userContentController: (WKUserContentController*) c didReceiveScriptMessage: (WKScriptMessage*) m {
    (void) c; NSDictionary* d = m.body; NSString* t = d[@"t"]; if ([t isEqual: @"ready"]) ready = true; else if ([t isEqual: @"seen"]) seen = true; else if (keyboard && [t isEqual: @"focus"]) { keyboard->setTyping (false); keyboard->giveBack(); } else if (keyboard && [t isEqual: @"typing"]) keyboard->setTyping ([d[@"on"] boolValue]);
}
@end
static void pump (double seconds) { NSDate* end = [NSDate dateWithTimeIntervalSinceNow: seconds]; while ([end timeIntervalSinceNow] > 0) @autoreleasepool { if (NSEvent* e = [NSApp nextEventMatchingMask: NSEventMaskAny untilDate: [NSDate dateWithTimeIntervalSinceNow: .005] inMode: NSDefaultRunLoopMode dequeue: YES]) [NSApp sendEvent: e]; } }
static void check (bool ok, const char* what) { if (! ok) ++failures; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); std::fflush (stdout); }
static NSWindow* window; static WKWebView* web;
static NSString* ask (NSString* js) { __block NSString* out = nil; [web evaluateJavaScript: js completionHandler: ^(id r, NSError* e) { out = e ? [@"error: " stringByAppendingString: e.description] : [NSString stringWithFormat: @"%@", r]; }]; for (int i = 0; i < 400 && ! out; ++i) pump (.01); return out ?: @"none"; }
static void click (NSString* selector) {
    NSArray* at = [ask ([NSString stringWithFormat: @"(()=>{const r=document.querySelector('%@').getBoundingClientRect();return (r.left+r.width/2)+' '+(r.top+r.height/2)})()", selector]) componentsSeparatedByString: @" "]; if (at.count < 2) { std::printf ("no %s\n", selector.UTF8String); return; }
    const NSPoint p = [web convertPoint: NSMakePoint ([at[0] doubleValue], web.isFlipped ? [at[1] doubleValue] : web.bounds.size.height - [at[1] doubleValue]) toView: nil];
    for (NSEventType t : { NSEventTypeLeftMouseDown, NSEventTypeLeftMouseUp }) { [NSApp postEvent: [NSEvent mouseEventWithType: t location: p modifierFlags: 0 timestamp: NSProcessInfo.processInfo.systemUptime windowNumber: window.windowNumber context: nil eventNumber: 0 clickCount: 1 pressure: 1] atStart: NO]; pump (.15); }
}
static void key (NSString* c, unsigned short code) { for (NSEventType t : { NSEventTypeKeyDown, NSEventTypeKeyUp }) [NSApp postEvent: [NSEvent keyEventWithType: t location: NSZeroPoint modifierFlags: 0 timestamp: NSProcessInfo.processInfo.systemUptime windowNumber: window.windowNumber context: nil characters: c charactersIgnoringModifiers: c isARepeat: NO keyCode: code] atStart: NO]; pump (.25); }
static double cpu (const char* name) { double total = 0; if (FILE* p = popen ((std::string ("ps -A -o time=,comm= | grep '") + name + "' | grep -v grep").c_str(), "r")) { char line[600]; while (fgets (line, sizeof line, p)) { int m = 0; float s = 0; if (std::sscanf (line, "%d:%f", &m, &s) == 2) total += 60 * m + s; } pclose (p); } return total; }
static std::string pack (const void* d, size_t n) { return [[NSData dataWithBytes: d length: n] base64EncodedStringWithOptions: 0].UTF8String; }

int main (int argc, char** argv) { @autoreleasepool {
    [NSApplication sharedApplication]; [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular]; [NSApp finishLaunching]; const bool old = argc > 3; const double seconds = argc > 2 ? atof (argv[2]) : 0;
    window = [[NSWindow alloc] initWithContentRect: NSMakeRect (40, 40, 1344, 780) styleMask: NSWindowStyleMaskTitled backing: NSBackingStoreBuffered defer: NO]; auto* host = [[HostView alloc] initWithFrame: NSMakeRect (0, 0, 1344, 780)]; auto* holder = [[Plain alloc] initWithFrame: NSMakeRect (0, 0, 1344, 756)]; auto* editor = [[Deaf alloc] initWithFrame: holder.bounds]; window.contentView = host; [host addSubview: holder]; [holder addSubview: editor];
    auto* config = [WKWebViewConfiguration new]; auto* ears = [Ears new]; [config.userContentController addScriptMessageHandler: ears name: @"j"];
    [config.userContentController addUserScript: [[WKUserScript alloc] initWithSource: @"(()=>{const L={};window.__JUCE__={backend:{addEventListener:(n,f)=>{(L[n]??=[]).push(f)},emitEvent:(n,m)=>webkit.messageHandlers.j.postMessage(m)}};window.fire=(n,m)=>L[n]?.forEach(f=>f(m))})()" injectionTime: WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly: YES]];
    web = [[WKWebView alloc] initWithFrame: editor.bounds configuration: config]; [editor addSubview: web]; [web loadHTMLString: [NSString stringWithContentsOfFile: @(argv[1]) encoding: NSUTF8StringEncoding error: nil] baseURL: nil]; [window makeKeyAndOrderFront: nil]; [NSApp activateIgnoringOtherApps: YES]; for (int i = 0; i < 1500 && ! ready; ++i) pump (.01); check (ready, "the interface loads");
    std::vector<float> v ((size_t) P_COUNT); presetState (5, v.data()); std::string state = "["; for (float x : v) { char b[32]; std::snprintf (b, sizeof b, "%s%.7g", state.size() > 1 ? "," : "", (double) x); state += b; } state += "]";
    ask ([NSString stringWithFormat: @"window.T=%s;fire('host',{t:'init',table:JSON.stringify(T),state:%s,steps:Array.from({length:128},(_,i)=>T.patterns[2].steps[i%%16]),routes:T.routes,links:Array.from({length:16},()=>[0,-1,0]),rate:48000,name:'x',dirty:false,tools:null,phrase:null,morph:null,history:null});1", describeJson().c_str(), state.c_str()]); pump (1);
    if (seconds <= 0) {
        for (const bool with : { false, true }) {
            HostKeyboard* k = with ? new HostKeyboard : nullptr; keyboard = k; [window makeFirstResponder: host]; if (k) k->watch ((__bridge void*) editor); hostKeys = 0; key (@"z", 6); check (hostKeys == 1, "before any click, a key goes to the host"); click (@"#q-random, .p-macros svg"); hostKeys = 0; if (! with) [window makeFirstResponder: web]; key (@"z", 6); key (@"x", 7); if (! with) { check (hostKeys == 0, "without our help, the host gets no key once the web view has the keyboard"); continue; } check (hostKeys == 2, "after a click on a knob, keys go to the host");
            click (@"#preset"); hostKeys = 0; key (@"z", 6); check (hostKeys == 1, "after a click on a button too");
            [window makeFirstResponder: web]; hostKeys = 0; key (@"z", 6); check (hostKeys == 1, "and when the web view took the keyboard by itself");
            click (@"#tabs [data-tab=presets]"); ask (@"document.querySelector('#lib-name').value='';1"); click (@"#lib-name"); hostKeys = 0; key (@"a", 0); key (@"b", 11); NSString* text = ask (@"document.querySelector('#lib-name').value"); std::printf ("     typed: \"%s\"\n", text.UTF8String); check (hostKeys == 0 && [text isEqual: @"ab"], "a text field keeps what is typed in it");
            click (@"#tabs [data-tab=main]"); hostKeys = 0; key (@"z", 6); check (hostKeys == 1, "and leaves the keyboard once it is done"); keyboard = nullptr; delete k;
        }
        { // a host that draws the frame in one window and lays the plugin's own window on top
            NSWindow* frame = [[NSWindow alloc] initWithContentRect: NSMakeRect (20, 20, 1384, 840) styleMask: NSWindowStyleMaskTitled backing: NSBackingStoreBuffered defer: NO]; auto* around = [[HostView alloc] initWithFrame: NSMakeRect (0, 0, 1384, 840)]; frame.contentView = around; [frame makeFirstResponder: around]; [frame makeKeyAndOrderFront: nil]; [frame addChildWindow: window ordered: NSWindowAbove]; [window setFrameOrigin: NSMakePoint (frame.frame.origin.x + 20, frame.frame.origin.y + 10)]; pump (.3);
            window.contentView = [[Plain alloc] initWithFrame: NSMakeRect (0, 0, 1344, 780)]; [window.contentView addSubview: holder]; HostKeyboard k; keyboard = &k; k.watch ((__bridge void*) editor); click (@".p-macros svg"); hostKeys = 0; key (@"z", 6); key (@"x", 7); std::printf ("     %d keys, active %d, frame %s, plugin %s\n", hostKeys, (int) frame.isKeyWindow, NSStringFromRect (frame.frame).UTF8String, NSStringFromRect (window.frame).UTF8String); check (hostKeys == 2, "a host whose frame is another window gets the keys too"); [window makeKeyWindow]; click (@"#tabs [data-tab=presets]"); [window makeKeyWindow]; click (@"#lib-name"); [window makeKeyWindow]; pump (.2); hostKeys = 0; key (@"c", 8); check (hostKeys == 0 && [ask (@"document.querySelector('#lib-name').value") containsString: @"c"], "and not what is typed in a text field"); keyboard = nullptr;
        }
    } else for (NSString* tab : { @"main", @"synth", @"mutation", @"fx", @"spectral", @"lab" }) {
        ask ([NSString stringWithFormat: @"document.querySelector('#tabs [data-tab=%@]').click();1", tab]); pump (1); const int t0 = ask (@"tick").intValue; const char* const all[] { "WebKit.WebContent", "WebKit.GPU", "WindowServer" }; double before[3]; for (int i = 0; i < 3; ++i) before[i] = cpu (all[i]); rusage a, b; getrusage (RUSAGE_SELF, &a); __block int waiting = 0; int most = 0, sent = 0; double longest = 0, next = 0; seen = true;
        const double start = CACurrentMediaTime(); double was = start; while (CACurrentMediaTime() - start < seconds) { pump (.002); const double now = CACurrentMediaTime(); longest = std::max (longest, now - was); was = now; if (now < next) continue; next = now + (old ? 1 / 40. : 1 / 30.); if (! old && ! seen) continue; seen = false; ++sent;
            constexpr int kM = Engine::kMeters; std::vector<float> f ((size_t) (kM + 2049)); f[0] = f[1] = .5f; f[2] = 1; for (int i = 4; i < 10; ++i) f[(size_t) i] = (float) std::abs (std::sin (sent * .3 + i)); f[10] = -1; f[11] = (float) std::fmod ((now - start) * 12, 16); f[12] = patterns()[2].steps[(size_t) f[11]].action; f.back() = -1; std::vector<short> s (2048); for (int i = 0; i < 2048; ++i) { const float x = .5f * std::sin (i * .05f + sent) + .3f * std::sin (i * .31f * (1 + .1f * std::sin (sent * .1f))); f[(size_t) (kM + i)] = x; s[(size_t) i] = (short) (32767 * x); }
            std::string js; if (old) js = "fire('snap',{d:'" + pack (f.data(), f.size() * 4) + "'});1"; else { f[(size_t) kM] = -1; js = "fire('snap',{m:'" + pack (f.data(), (size_t) (kM + 1) * 4) + "',s:'" + pack (s.data(), 4096) + "'});1"; } most = std::max (most, ++waiting); [web evaluateJavaScript: @(js.c_str()) completionHandler: ^(id, NSError*) { --waiting; }]; }
        getrusage (RUSAGE_SELF, &b); const double self = (double) (b.ru_utime.tv_sec - a.ru_utime.tv_sec + b.ru_stime.tv_sec - a.ru_stime.tv_sec) + 1e-6 * (b.ru_utime.tv_usec - a.ru_utime.tv_usec + b.ru_stime.tv_usec - a.ru_stime.tv_usec); double used[3]; for (int i = 0; i < 3; ++i) used[i] = (cpu (all[i]) - before[i]) / seconds * 100;
        std::printf ("%-9s page %5.1f %%, graphics %5.1f %%, window server %5.1f %%, host %5.1f %% | %4.1f pictures/s sent, tick %4.1f/s, at most %d waiting, longest pause %.0f ms\n", tab.UTF8String, used[0], used[1], used[2], self / seconds * 100, sent / seconds, (ask (@"tick").intValue - t0) / seconds, most, longest * 1000); std::fflush (stdout);
    }
    return failures ? 1 : 0;
} }

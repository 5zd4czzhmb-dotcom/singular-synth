// Opens the page in the system web view on a virtual Retina display and takes its picture. Usage: probe page.html out.png mode(direct|late) [css file]
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
@interface CGVirtualDisplayDescriptor : NSObject
@property(retain, nonatomic) dispatch_queue_t queue; @property(retain, nonatomic) NSString *name;
@property(nonatomic) unsigned int maxPixelsHigh, maxPixelsWide, serialNum, productID, vendorID; @property(nonatomic) CGSize sizeInMillimeters;
@end
@interface CGVirtualDisplayMode : NSObject
- (id)initWithWidth:(unsigned)w height:(unsigned)h refreshRate:(double)r;
@end
@interface CGVirtualDisplaySettings : NSObject
@property(nonatomic) unsigned int hiDPI; @property(retain, nonatomic) NSArray *modes;
@end
@interface CGVirtualDisplay : NSObject
@property(readonly, nonatomic) unsigned int displayID;
- (id)initWithDescriptor:(id)d; - (BOOL)applySettings:(id)s;
@end
static void spin(double s) { [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:s]]; }
int main(int argc, char **argv) { @autoreleasepool {
  [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular]; [NSApp finishLaunching];
  CGVirtualDisplayDescriptor *d = [NSClassFromString(@"CGVirtualDisplayDescriptor") new];
  d.queue = dispatch_get_main_queue(); d.name = @"Retina"; d.maxPixelsWide = 3200; d.maxPixelsHigh = 2000; d.sizeInMillimeters = CGSizeMake(345, 215); d.productID = 0x1234; d.vendorID = 0x3456; d.serialNum = 1;
  CGVirtualDisplay *v = [[NSClassFromString(@"CGVirtualDisplay") alloc] initWithDescriptor:d];
  CGVirtualDisplaySettings *s = [NSClassFromString(@"CGVirtualDisplaySettings") new]; s.hiDPI = 1;
  s.modes = @[[[NSClassFromString(@"CGVirtualDisplayMode") alloc] initWithWidth:1600 height:1000 refreshRate:60]];
  printf("applied %d id %u\n", [v applySettings:s], v.displayID); for (int k = 0; k < 30; k++) { spin(1); BOOL ok = NO; for (NSScreen *x in NSScreen.screens) if (x.backingScaleFactor > 1.5) ok = YES; if (ok) break; if (k % 6 == 5) [v applySettings:s]; }
  NSScreen *screen = nil; for (NSScreen *x in NSScreen.screens) { printf("screen %s %.0fx%.0f x%.0f\n", x.localizedName.UTF8String, x.frame.size.width, x.frame.size.height, x.backingScaleFactor); if (x.backingScaleFactor > 1.5) screen = x; }
  BOOL late = !strcmp(argv[3], "late"); NSRect r = NSMakeRect(0, 0, 1082, 676);
  WKWebViewConfiguration *c = [WKWebViewConfiguration new];
  if (argc > 4 && strncmp(argv[4], "js:", 3)) { NSString *css = [NSString stringWithContentsOfFile:@(argv[4]) encoding:NSUTF8StringEncoding error:nil]; NSData *j = [NSJSONSerialization dataWithJSONObject:@[css] options:0 error:nil];
    [c.userContentController addUserScript:[[WKUserScript alloc] initWithSource:[NSString stringWithFormat:@"const s=document.createElement('style');s.textContent=%@[0];document.documentElement.appendChild(s)", [[NSString alloc] initWithData:j encoding:NSUTF8StringEncoding]] injectionTime:WKUserScriptInjectionTimeAtDocumentEnd forMainFrameOnly:YES]]; }
  WKWebView *w = [[WKWebView alloc] initWithFrame:r configuration:c]; NSURL *u = [NSURL fileURLWithPath:@(argv[1])]; [w loadFileURL:u allowingReadAccessToURL:u];
  if (late) spin(2);
  NSWindow *win = [[NSWindow alloc] initWithContentRect:NSMakeRect(screen.frame.origin.x + 40, screen.frame.origin.y + 100, 1082, 676) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO screen:nil];
  [win setFrameOrigin:NSMakePoint(screen.frame.origin.x + 40, screen.frame.origin.y + 100)]; [win.contentView addSubview:w]; [win makeKeyAndOrderFront:nil]; [NSApp activateIgnoringOtherApps:YES]; spin(6);
  printf("window scale %.0f\n", win.backingScaleFactor);
  if (argc > 4 && !strncmp(argv[4], "js:", 3)) { [w evaluateJavaScript:@(argv[4] + 3) completionHandler:nil]; spin(3); }
  __block BOOL done = NO; [w evaluateJavaScript:@"JSON.stringify([devicePixelRatio,innerWidth,innerHeight,document.querySelector('.flow')?.dataset.cost,document.querySelector('.flow')?.width])" completionHandler:^(id x, NSError *e) { printf("page %s\n", [[x description] UTF8String]); done = YES; }]; while (!done) spin(.1);
  fflush(stdout); NSTask *t = [NSTask launchedTaskWithLaunchPath:@"/usr/sbin/screencapture" arguments:@[@"-x", @"-o", @"-l", [NSString stringWithFormat:@"%ld", (long) win.windowNumber], @(argv[2])]]; while (t.isRunning) spin(.1); spin(.5);
} return 0; }

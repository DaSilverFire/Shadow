// Disposable localhost fixture only. No Shadow preferences or production keys.
// Run the real Sparkle download, validation and relaunch machinery without
// posting UI events or operating any other application.
#import <Cocoa/Cocoa.h>
#import <Sparkle/Sparkle.h>

static void report(NSString *message) {
    NSURL *dir = NSBundle.mainBundle.bundleURL.URLByDeletingLastPathComponent;
    NSURL *path = [dir URLByAppendingPathComponent:@"result.log"];
    NSFileHandle *log = [NSFileHandle fileHandleForWritingAtPath:path.path];
    [log seekToEndOfFile];
    [log writeData:[[message stringByAppendingString:@"\n"] dataUsingEncoding:NSUTF8StringEncoding]];
    [log closeFile];
}

@interface Probe : NSObject<NSApplicationDelegate, SPUUserDriver>
@property(nonatomic, strong) SPUUpdater *updater;
@end

@implementation Probe
- (void)applicationDidFinishLaunching:(NSNotification *)note {
    NSBundle *bundle = NSBundle.mainBundle;
    NSString *version = bundle.infoDictionary[@"CFBundleVersion"];
    if (![bundle.bundleIdentifier hasPrefix:@"local.shadowcat.updatefixture."] ||
        ![bundle.infoDictionary[@"SUFeedURL"] hasPrefix:@"http://127.0.0.1:"]) {
        [NSApp terminate:nil];
        return;
    }
    report([@"LAUNCHED " stringByAppendingString:version]);
    if ([version isEqualToString:@"2"]) {
        [NSApp terminate:nil];
        return;
    }
    self.updater = [[SPUUpdater alloc] initWithHostBundle:bundle applicationBundle:bundle userDriver:self delegate:nil];
    NSError *error = nil;
    if (![self.updater startUpdater:&error]) {
        report([NSString stringWithFormat:@"CONFIGURATION %@ %ld", error.domain,(long)error.code]);
        [NSApp terminate:nil];
        return;
    }
    dispatch_async(dispatch_get_main_queue(), ^{ [self.updater checkForUpdates]; });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 90*NSEC_PER_SEC),dispatch_get_main_queue(),^{
        report(@"TIMEOUT");
        [NSApp terminate:nil];
    });
}
- (void)showUpdatePermissionRequest:(SPUUpdatePermissionRequest *)request reply:(void (^)(SUUpdatePermissionResponse *))reply {
    report(@"UNEXPECTED PERMISSION");
    [NSApp terminate:nil];
}
- (void)showUserInitiatedUpdateCheckWithCancellation:(void (^)(void))cancellation { report(@"CHECK"); }
- (void)showUpdateFoundWithAppcastItem:(SUAppcastItem *)item state:(SPUUserUpdateState *)state reply:(void (^)(SPUUserUpdateChoice))reply {
    report(@"OFFER");
    if (![item.fileURL.host isEqualToString:@"127.0.0.1"] || ![item.versionString isEqualToString:@"2"]) {
        reply(SPUUserUpdateChoiceDismiss);
        [NSApp terminate:nil];
    } else { reply(SPUUserUpdateChoiceInstall); }
}
- (void)showUpdateReleaseNotesWithDownloadData:(SPUDownloadData *)downloadData { }
- (void)showUpdateReleaseNotesFailedToDownloadWithError:(NSError *)error { report(@"NOTES ERROR"); }
- (void)showUpdateNotFoundWithError:(NSError *)error acknowledgement:(void (^)(void))ack {
    report(@"CURRENT");
    ack();
    [NSApp terminate:nil];
}
- (void)showUpdaterError:(NSError *)error acknowledgement:(void (^)(void))ack {
    report([NSString stringWithFormat:@"REJECTED %@ %ld %@",error.domain,(long)error.code,error.localizedDescription]);
    ack();
    [NSApp terminate:nil];
}
- (void)showDownloadInitiatedWithCancellation:(void (^)(void))cancellation { report(@"DOWNLOAD"); }
- (void)showDownloadDidReceiveExpectedContentLength:(uint64_t)len { report(@"LENGTH"); }
- (void)showDownloadDidReceiveDataOfLength:(uint64_t)length { }
- (void)showDownloadDidStartExtractingUpdate { report(@"EXTRACT"); }
- (void)showExtractionReceivedProgress:(double)progress { }
- (void)showReadyToInstallAndRelaunch:(void (^)(SPUUserUpdateChoice))reply {
    report(@"READY");
    reply(SPUUserUpdateChoiceInstall);
}
- (void)showInstallingUpdateWithApplicationTerminated:(BOOL)terminated retryTerminatingApplication:(void (^)(void))retry { report(@"INSTALL"); }
- (void)showUpdateInstalledAndRelaunched:(BOOL)relaunched acknowledgement:(void (^)(void))ack { ack(); }
- (void)dismissUpdateInstallation { }
@end

int main(void) {
    @autoreleasepool {
        NSApplication *app = NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
        __attribute__((objc_precise_lifetime)) Probe *probe = [[Probe alloc] init];
        app.delegate = probe;
        [app run];
    }
    return 0;
}

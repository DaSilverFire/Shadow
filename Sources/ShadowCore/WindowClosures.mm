#if defined(__APPLE__) && defined(SWIFT_PACKAGE)
#include "WindowClosures.hpp"
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#include <atomic>
#include <unistd.h>

namespace shadow_desktop {
struct WindowClosures::Observation {
    // Only one utility task at a time touches these two lists. The drawing
    // thread sees a single bit. Releasing the watch invalidates pending work.
    struct Window {
        uintptr_t id;
        pid_t owner;
    };
    std::vector<uintptr_t> known;
    std::vector<Window> watched;
    std::atomic<bool> busy{false}, closed{false};
    NSNotificationCenter *center = NSWorkspace.sharedWorkspace.notificationCenter;
    id observer = nil;

    void listen(std::weak_ptr<Observation> weak) {
        observer =
            [center addObserverForName:NSWorkspaceDidTerminateApplicationNotification
                                object:nil
                                 queue:nil
                            usingBlock:^(NSNotification *note) {
                              NSRunningApplication *app = note.userInfo[NSWorkspaceApplicationKey];
                              if (app && app.activationPolicy == NSApplicationActivationPolicyRegular &&
                                  app.processIdentifier != getpid())
                                  if (auto watch = weak.lock())
                                      watch->closed = true;
                            }];
    }
    ~Observation() { [center removeObserver:observer]; }

    void scan() {
        // Include other Spaces and minimised or hidden windows. Window Server
        // returns raw integer IDs in this array, not pointers to NSNumber objects.
        CFArrayRef list = CGWindowListCreate(
            kCGWindowListOptionAll | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
        if (!list || !CFArrayGetCount(list)) {
            if (list)
                CFRelease(list);
            known.clear();
            watched.clear();
            return;
        }
        std::vector<uintptr_t> current;
        current.reserve(CFArrayGetCount(list));
        for (CFIndex i = 0; i < CFArrayGetCount(list); ++i)
            current.push_back(reinterpret_cast<uintptr_t>(CFArrayGetValueAtIndex(list, i)));
        CFRelease(list);
        std::sort(current.begin(), current.end());
        if (current == known)
            return;

        // Check the application only when a window disappears. If the owner
        // quit too, its termination notification already covers it.
        const auto gone = [&](const Window &w) {
            if (std::binary_search(current.begin(), current.end(), w.id))
                return false;
            NSRunningApplication *app =
                [NSRunningApplication runningApplicationWithProcessIdentifier:w.owner];
            if (app && app.activationPolicy == NSApplicationActivationPolicyRegular)
                closed = true;
            return true;
        };
        watched.erase(std::remove_if(watched.begin(), watched.end(), gone), watched.end());

        // Classify new IDs only. Ignore small windows, overlays and the
        // companion's own windows. Never read the window name or its contents.
        CFMutableArrayRef fresh = CFArrayCreateMutable(nullptr, 0, nullptr);
        for (auto id : current)
            if (!std::binary_search(known.begin(), known.end(), id))
                CFArrayAppendValue(fresh, reinterpret_cast<const void *>(id));
        if (CFArrayGetCount(fresh)) {
            NSArray *windows = CFBridgingRelease(CGWindowListCreateDescriptionFromArray(fresh));
            if (!windows) {
                CFRelease(fresh);
                return; // retry on the next sample
            }
            for (NSDictionary *window in windows) {
                const auto owner = [window[(__bridge NSString *)kCGWindowOwnerPID] intValue];
                if (owner <= 0 || owner == getpid() ||
                    [window[(__bridge NSString *)kCGWindowLayer] integerValue])
                    continue;
                CGRect r{};
                NSDictionary *box = window[(__bridge NSString *)kCGWindowBounds];
                if (box && CGRectMakeWithDictionaryRepresentation((__bridge CFDictionaryRef)box, &r) &&
                    r.size.width >= 100 && r.size.height >= 50)
                    watched.push_back(
                        {[window[(__bridge NSString *)kCGWindowNumber] unsignedIntegerValue], owner});
            }
        }
        CFRelease(fresh);
        known.swap(current);
    }
};

bool WindowClosures::poll(double now, bool enabled, bool tired) {
    if (!enabled || !NSApp) {
        forget();
        return false;
    }
    const double gap = now - sampled;
    if (!observation || gap < 0 || gap > 2.5) {
        observation = std::make_shared<Observation>();
        observation->listen(observation);
    } else if (gap < (tired ? 1.2 : .40)) {
        return observation->closed.exchange(false);
    }
    sampled = now;
    if (!observation->busy.exchange(true)) {
        auto watch = observation;
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
          @autoreleasepool {
              watch->scan();
              watch->busy = false;
          }
        });
    }
    return observation->closed.exchange(false);
}
} // namespace shadow_desktop
#endif

import AppKit
import QuartzCore

/// Asks for each refresh. While Shadow is moving it runs in step with the display
/// under the pointer, so he is drawn exactly as often as the screen can show him.
/// When he settles it falls back to a single timer set for the next pose.
final class Pulse: NSObject {
    private let action: () -> Void
    private var link: CADisplayLink?
    private weak var screen: NSScreen?
    private var timer: Timer?
    private var fallback: Timer?
    private var lastBeat = -Double.infinity
    private var bridgeUntil = -Double.infinity
    private(set) var running = false
    private(set) var resting = false
    /// Holds the display to 60 Hz when the Mac is saving power.
    var frugal = false { didSet { if frugal != oldValue { tune() } } }
    private var brisk = true

    init(_ action: @escaping () -> Void) { self.action = action }

    func start(on screen: NSScreen?) {
        running = true
        follow(screen)
        quicken()
    }
    func stop() {
        running = false
        endBridge()
        resting = false
        timer?.invalidate()
        timer = nil
        link?.invalidate()
        link = nil
        screen = nil
    }
    /// Move to the display the pointer is on, as they can refresh at different rates.
    func follow(_ next: NSScreen?) {
        guard running, let next, next !== screen || link == nil else { return }
        screen = next
        link?.invalidate()
        let fresh = next.displayLink(target: self, selector: #selector(beat))
        fresh.isPaused = resting
        fresh.add(to: .main, forMode: .common)
        link = fresh
        tune()
    }
    private func tune() {
        let top = Float(max(60, screen?.maximumFramesPerSecond ?? 60))
        let most = frugal || !brisk ? min(60, top) : min(120, top)
        link?.preferredFrameRateRange = CAFrameRateRange(
            minimum: min(60, most), maximum: most, preferred: most)
    }
    /// Refresh again now, and keep going with the display.
    func quicken() {
        guard running else { return }
        timer?.invalidate()
        timer = nil
        resting = false
        link?.isPaused = false
    }
    /// `delay` is how long this picture can stay up. Poses on their own play well
    /// at 60 Hz. Following the pointer uses everything the display has.
    func next(after delay: Double, moving: Bool) {
        guard running else { return }
        if brisk != moving {
            brisk = moving
            tune()
        }
        if delay <= 0.022 {
            if resting { quicken() }
            return
        }
        resting = true
        link?.isPaused = true
        timer?.invalidate()
        let once = Timer(timeInterval: delay, repeats: false) { [weak self] _ in self?.beat() }
        // A long wait has nothing to do with the picture, so it can join other timers.
        once.tolerance = delay > 0.2 ? delay * 0.2 : min(0.004, delay * 0.05)
        RunLoop.main.add(once, forMode: .common)
        timer = once
    }
    /// During Mission Control, the display link can stop delivering frames
    /// even while the main thread is free. Only cover missed refreshes, and
    /// never leave an extra timer running after the transition.
    func bridge(until end: Double) {
        guard running else { return }
        bridgeUntil = end
        guard fallback == nil else { return }
        let check = Timer(timeInterval: 1.0 / 60, repeats: true) { [weak self] _ in
            guard let self else { return }
            let now = ProcessInfo.processInfo.systemUptime
            guard self.running, now < self.bridgeUntil else {
                self.endBridge()
                return
            }
            if !self.resting && now - self.lastBeat > 0.020 { self.beat() }
        }
        RunLoop.main.add(check, forMode: .common)
        fallback = check
    }
    private func endBridge() {
        fallback?.invalidate()
        fallback = nil
        bridgeUntil = -.infinity
    }
    @objc private func beat() {
        guard running else { return }
        if fallback != nil {
            let now = ProcessInfo.processInfo.systemUptime
            guard now - lastBeat > 0.004 else { return }
            lastBeat = now
        }
        action()
    }
    deinit {
        fallback?.invalidate()
        link?.invalidate()
        timer?.invalidate()
    }
}

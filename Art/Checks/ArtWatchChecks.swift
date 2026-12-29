import AppKit

/// Simulated queries only. No app is opened or inspected, and these
/// injected probes never call the Accessibility API.
@main enum ArtWatchChecks {
    typealias Watch = ArtToolWatch

    static func until(_ ready: () -> Bool) {
        let limit = Date(timeIntervalSinceNow: 1.5)
        while !ready() && Date() < limit {
            RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.005))
        }
        precondition(ready(), "Timed out waiting for the utility queue")
    }

    static func main() {
        for id in ["com.apple.pixelmator", "com.pixelmatorteam.pixelmator.x", "org.kde.krita",
                   "com.adobe.Photoshop", "jp.co.celsys.CLIPSTUDIOPAINT", "com.autodesk.SketchBook",
                   "com.orama-interactive.pixelorama", "com.soggywaffles.Paintbrush"] {
            precondition(Watch.recognizes(id), id)
        }
        for id in ["", "Photoshop", "com.apple.Safari", "com.apple.Preview", "com.apple.freeform",
                   "com.adobe.photoshop.helper", "com.apple.pixelmator.suffix", "org.mozilla.firefox",
                   "com.google.Chrome", "com.test.krita", "com.adobe.Photoshop.backup"] {
            precondition(!Watch.recognizes(id), id)
        }
        precondition(Watch.Target(0, "org.kde.krita") == nil)
        precondition(Watch.Target(100, "com.apple.Finder") == nil)
        for label in ["Brush", "Draw Brush", "PAINT tool (B)", "  Paintbrush  ", "Airbrush", "Freehand Brush Tool",
                      "Paint", "ToolBrush", "KisToolBrush", "mixer-brush"] {
            precondition(Watch.classify(label) == 1, label)
        }
        for label in ["Pencil Tool", "Pixel Paint", "Freeform Pen", "Pen", "Draw with Pen", "Pencil (N)",
                      "PencilTool", "pencil_tool", "ToolPencil", "Ink Pen Tool", "Pixel Pencil"] {
            precondition(Watch.classify(label) == 2, label)
        }
        for label in ["Erase Brush", "Eraser (E)", "Erase Tool", "Smart Erase", "Zoom Tool", "Text", "Move",
                      "Color Picker", "Hand Tool", "Lasso", "Fill", "Paint Bucket"] {
            precondition(Watch.classify(label) == 0, label)
        }
        for label in ["", "Painting", "Document: Pencil", "Brush size", "Paint.png", "Tool Pencil Options",
                      "Brush Color", "pen tablet", "pencil width", String(repeating: " ", count: 100) + "Brush"] {
            precondition(Watch.classify(label) == nil, label)
        }
        print("Exact drawing app IDs and brush, pencil, eraser and unrelated control labels passed")

        let paint = Watch.Target(111, "com.apple.pixelmator")!
        let pixels = Watch.Target(222, "com.orama-interactive.pixelorama")!
        let first = CGPoint(x: -700, y: -120)
        let last = CGPoint(x: -530, y: 201)
        let queue = DispatchSemaphore(value: 0)
        let began = DispatchSemaphore(value: 0)
        let released = DispatchSemaphore(value: 0)
        let watcher = Watch(canPublish: { _ in true }) { app, point in
            precondition(!Thread.isMainThread)
            began.signal()
            if app == paint {
                precondition(point == nil)
                precondition(queue.wait(timeout: .now()+1) == .success)
                released.signal()
                return .tool(0)
            }
            precondition(app == pixels && point == last)
            return .tool(1)
        }
        var changes: [Int32] = []
        watcher.changed = { [weak watcher] in
            precondition(Thread.isMainThread)
            changes.append(watcher!.current)
        }
        watcher.sample(at: first, pressed: true, now: 0)
        precondition(watcher.current == 0)
        watcher.followTarget(paint)
        precondition(watcher.current == 1)
        watcher.sample(at: first, pressed: false, now: 1)
        // A slow lookup cannot block the stroke or update a different app.
        precondition(began.wait(timeout: .now()+1) == .success)
        watcher.followTarget(pixels)
        precondition(watcher.current == 2)
        watcher.sample(at: first, pressed: true, now: 1.02)
        watcher.sample(at: last, pressed: true, now: 1.03)
        precondition(began.wait(timeout: .now()) == .timedOut)
        queue.signal()
        precondition(released.wait(timeout: .now()+1) == .success)
        until {
            watcher.sample(at: first, pressed: false, now: 1.04)
            return watcher.current == 1
        }
        precondition(changes == [1])
        precondition(began.wait(timeout: .now()) == .success)
        for _ in 0..<480 { watcher.sample(at: .zero, pressed: false, now: 1.34) }
        precondition(began.wait(timeout: .now()+0.02) == .timedOut)
        watcher.followTarget(pixels)
        precondition(watcher.current == 1)
        watcher.follow(nil)
        precondition(watcher.current == 0)
        print("Defaults, off-main work, no overlap, stale replies, click coalescing and throttling passed")

        var received = false
        let protected = Watch(canPublish: { _ in received = true; return false }) { _, _ in .tool(2) }
        protected.changed = { preconditionFailure("Inactive or protected app published a hint") }
        protected.followTarget(paint)
        protected.sample(at: first, pressed: true, now: 0)
        until { received }
        precondition(protected.current == 1)
        print("Secure input and inactive delivery guard passed")

        let blocked = DispatchSemaphore(value: 0)
        let fallback = Watch(canPublish: { _ in true }) { _, _ in blocked.signal(); return .unavailable }
        fallback.followTarget(paint)
        fallback.sample(at: .zero, pressed: false, now: 0)
        precondition(blocked.wait(timeout: .now()+1) == .success)
        RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.05))
        for i in 1...100 { fallback.sample(at: .zero, pressed: true, now: Double(i)/10) }
        precondition(blocked.wait(timeout: .now()+0.02) == .timedOut)
        precondition(fallback.current == 1)
        fallback.sample(at: .zero, pressed: false, now: 16)
        precondition(blocked.wait(timeout: .now()+1) == .success)
        print("Untrusted fallback, retry and disabled behavior passed without any permission prompts")
    }
}

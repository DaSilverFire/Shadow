#if SHADOW_AUDIT
    import AppKit

    /// Optional developer layout checks. Render only our own AppKit view hierarchy,
    /// without a desktop overlay, a screen capture API or a global event monitor.
    final class WindowReview {
        let shown: AppWindow
        let hanging: MenuPanel
        let destination: URL
        private var index = 0
        private let states: [(String, NSAppearance.Name, NSSize, WindowPage, Clip, Int, Backdrop, Bool)] = [
            ("Cats", .aqua, NSSize(width: 862, height: 541), .cats, .idle, 0, .page, false),
            ("Play", .aqua, NSSize(width: 862, height: 541), .play, .idle, 0, .page, false),
            ("Play-dark", .darkAqua, NSSize(width: 762, height: 500), .play, .idle, 0, .page, false),
            ("Companion", .aqua, NSSize(width: 862, height: 541), .settings, .idle, 0, .page, false),
            (
                "Companion-dark", .darkAqua, NSSize(width: 762, height: 500), .settings, .idle, 0, .page,
                false
            ),
            ("Sheet", .aqua, NSSize(width: 862, height: 541), .sheet, .walk, 6, .page, false),
            ("Sheet-dark", .darkAqua, NSSize(width: 762, height: 500), .sheet, .sleep, 19, .tiles, false),
            ("Spin", .darkAqua, NSSize(width: 944, height: 603), .sheet, .spin, 75, .ink, false),
            ("All-frames", .aqua, NSSize(width: 934, height: 640), .sheet, .spin, 75, .page, true),
        ]
        init(window: AppWindow, panel: MenuPanel, directory: String) {
            shown = window
            hanging = panel
            destination = URL(fileURLWithPath: directory, isDirectory: true)
        }
        func next() {
            if index >= states.count {
                NSApp.terminate(nil)
                return
            }
            let (_, appearance, size, page, clip, frame, background, all) = states[index]
            let window = shown.window
            let player = shown.transport
            window.appearance = NSAppearance(named: appearance)
            window.setContentSize(size)
            player.choose(clip)
            player.heading = 4
            player.seek(frame)
            player.backdrop = background
            player.overview = all
            shown.open(page)
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.53) { [self] in
                write()
                index += 1
                next()
            }
        }
        private func write() {
            let window = shown.window
            guard let content = window.contentView, let root = content.superview else { return }
            root.layoutSubtreeIfNeeded()
            root.displayIfNeeded()
            guard let bitmap = root.bitmapImageRepForCachingDisplay(in: root.bounds) else { return }
            root.cacheDisplay(in: root.bounds, to: bitmap)
            let file = destination.appendingPathComponent(states[index].0 + ".png")
            do {
                try FileManager.default.createDirectory(at: destination, withIntermediateDirectories: true)
                try bitmap.representation(using: .png, properties: [:])?.write(to: file, options: .atomic)
            } catch { NSLog("Could not write review image %@", error.localizedDescription) }
        }
    }
#endif

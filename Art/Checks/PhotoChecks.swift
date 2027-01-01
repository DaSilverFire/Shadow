import AppKit
import ImageIO
import SwiftUI

@testable import ShadowMac

/// Run in the isolated test bundle used by check-studio.sh. All events go
/// into an invisible test panel. No personal files, clipboard or screen reads.
@main @MainActor enum PhotoChecks {
    static func main() throws {
        setbuf(stdout, nil)
        NSApplication.shared.setActivationPolicy(.prohibited)
        let root = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        let pets = URL(fileURLWithPath: CommandLine.arguments[2], isDirectory: true)
        try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
        let suite = "local.shadowcat.photo.test." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        let supply = PetSupply(
            bundled: Bundle.main.resourceURL!.appendingPathComponent("Cats"),
            root: root.appendingPathComponent("Library"))
        let prefs = Preferences(
            store: store, library: PetLibrary(root.appendingPathComponent("Models")), supply: supply)
        let cat = CatModel(url: supply.file("Shadow")!)!
        let dog = CatModel(url: supply.file("Biscuit")!)!
        let rabbit = CatModel(url: pets.appendingPathComponent("Clover.cat"))!
        var style = PetFinish()
        style.wardrobe.hat = .wizard
        style.wardrobe.clothes = .stars
        let dressed = dog.wearing(style)
        let lens = PhotoLens()
        let poses = PhotoPose.choices
        precondition(Set(poses).count == poses.count && PhotoPose.tricks.count >= 8)
        var shot = PhotoShot(caption: "Shadow")
        precondition(!shot.portrait, "New drafts should start with the whole pet")
        precondition(!shot.filename(for: "/:Pet\\").contains("/"))
        let longName = String(repeating: "👨‍👩‍👧‍👦", count: 18)
        precondition(shot.filename(for: longName).utf8.count <= 255)
        precondition(PhotoShot.caption("👩‍👩‍👧\nHello") == "👩‍👩‍👧 Hello")
        precondition(PhotoShot.caption("a" + String(repeating: "\u{0301}", count: 600)).isEmpty)
        precondition(PhotoShot.caption(String(repeating: "🐾", count: 36)).count == 32)
        let cycle = poses
        shot.choose(cycle.first!)
        shot.step(-1)
        precondition(shot.pose == cycle.last)
        shot.step(1)
        precondition(shot.pose == cycle.first)
        for (index, scene) in PhotoScene.allCases.enumerated() {
            try autoreleasepool {
                let subject = [cat, rabbit, dressed, dog, dressed, cat][index]
                var d = PhotoShot(caption: ["Shadow", "Clover", "Going places", "Biscuit", "", "First night"][index])
                d.scene = scene
                // A portrait draft can be switched to Sticker without resetting its stored camera.
                d.portrait = scene.transparent
                d.choose([.clip(.sit), .clip(.both), .trick(2), .clip(.sleep), .trick(8), .trick(5)][index])
                d.degrees = [-18, 15, 0, 48, -10, -15][index]
                let data = lens.png(subject, shot: d)!
                let reader = CGImageSourceCreateWithData(data as CFData, nil)!
                let printImage = CGImageSourceCreateImageAtIndex(reader, 0, nil)!
                precondition(printImage.width == (scene.transparent ? 1536 : 2048))
                precondition(printImage.height == 1536)
                precondition(transparentCorner(printImage) == scene.transparent)
                try data.write(to: root.appendingPathComponent(scene.rawValue + ".png"), options: .atomic)
                let sample = lens.image(subject, shot: d)!
                precondition(sample.height == 576 && sample.width == (scene.transparent ? 576 : 768))
                try PhotoLens.png(sample)!.write(
                    to: root.appendingPathComponent(scene.rawValue + "-preview.png"))
                if scene == .coast {
                    d.portrait = true
                    let portrait = lens.image(subject, shot: d)!
                    let printData = lens.png(subject, shot: d)!
                    let source = CGImageSourceCreateWithData(printData as CFData, nil)!
                    let exported = CGImageSourceCreateImageAtIndex(source, 0, nil)!
                    precondition(exported.width == printImage.width && exported.height == printImage.height)
                    precondition(d.aspect == 4.0 / 3 && !transparentCorner(exported))
                    precondition(difference(sample, portrait) > 0.02, "Portrait preview did not reframe")
                    precondition(difference(printImage, exported) > 0.02, "Portrait export did not reframe")
                    precondition(difference(portrait, exported) < 0.02, "Preview and PNG disagree")
                    try printData.write(to: root.appendingPathComponent("Portrait.png"), options: .atomic)
                } else if scene.transparent {
                    d.portrait = false
                    let whole = lens.image(subject, shot: d)!
                    precondition(d.aspect == 1 && transparentCorner(whole) && transparentCorner(sample))
                    precondition(difference(sample, whole) == 0, "Sticker preview changed with the camera")
                    precondition(difference(whole, printImage) < 0.02, "Sticker export changed with the camera")
                }
                print("Printed", scene.rawValue, printImage.width, printImage.height)
            }
        }
        try portraitSheet(lens, pets: [cat, dressed, rabbit], root: root)
        let creator = URL(fileURLWithPath: FileManager.default.currentDirectoryPath)
            .appendingPathComponent("Art/Creator/Acorn.shadowpet")
        try autoreleasepool {
            let imported = try PetFile.read(creator, starting: .dog).draft(files: [pets.appendingPathComponent("Jun.cat")])
            precondition(imported.model.imported != nil)
            var sample = PhotoShot(caption: "Acorn")
            sample.scene = .sticker
            let board = NSPasteboard.withUniqueName()
            defer { board.releaseGlobally() }
            let sheet = CGContext(
                data: nil, width: 768, height: 256, bitsPerComponent: 8, bytesPerRow: 0,
                space: CGColorSpaceCreateDeviceRGB(),
                bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
            for (i, angle) in [-45.0, 0, 120].enumerated() {
                sample.degrees = angle
                let photo = lens.image(imported.model, shot: sample)!
                sheet.draw(photo, in: CGRect(x: i * 256, y: 0, width: 256, height: 256))
                precondition(transparentCorner(photo))
            }
            try PhotoLens.png(sheet.makeImage()!)!.write(to: root.appendingPathComponent("Import.png"))
            let data = lens.png(imported.model, shot: sample)!
            precondition(PhotoLens.copy(data, to: board))
            precondition(board.data(forType: .png) == data)
            print("Imported 3D geometry, three angles and private pasteboard transfer passed.")
        }
        let gray = PhotoShot(caption: "Shadow")
        var origin: CGImage?
        for (index, model) in [cat, dressed, rabbit].enumerated() {
            try autoreleasepool {
                let montage = CGContext(
                    data: nil, width: 1024, height: 512, bitsPerComponent: 8, bytesPerRow: 0,
                    space: CGColorSpaceCreateDeviceRGB(),
                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
                montage.setFillColor(CGColor(gray: 0.65, alpha: 1))
                montage.fill(CGRect(x: 0, y: 0, width: 1024, height: 512))
                for (i, angle) in [-135.0, -45.0, 0.0, 135.0, 45.0, 180.0, -90.0, 90.0].enumerated() {
                    var d = gray
                    d.degrees = angle
                    d.scene = .sticker
                    d.choose(.trick(Int32(i + 1)))
                    let result = lens.image(model, shot: d)!
                    precondition(transparentCorner(result))
                    let box = CGRect(x: (i % 4) * 256, y: (1 - i / 4) * 256, width: 256, height: 256)
                    montage.draw(result, in: box)
                }
                try PhotoLens.png(montage.makeImage()!)!.write(
                    to: root.appendingPathComponent("Angles-\(index).png"))
            }
        }
        for model in [cat, dressed] {
            for pose in poses {
                autoreleasepool {
                    var d = gray
                    d.choose(pose)
                    let image = lens.image(model, shot: d)
                    precondition(image != nil, "\(pose) failed")
                    if pose == .clip(.idle) {
                        if let origin { precondition(!CFEqual(origin, image)) }
                        origin = image
                    }
                }
            }
        }
        print("Checked \(poses.count) photo poses on two families and eight orientations on three models")
        for (label, size, dark) in [
            ("Window", CGSize(width: 862, height: 541), false),
            ("Small", CGSize(width: 762, height: 500), true),
            ("Menu", CGSize(width: 380, height: 598), true),
            ("Short", CGSize(width: 380, height: 460), false),
        ] {
            try inspect(root, name: label, size: size, dark: dark, prefs: prefs, pet: cat)
        }
        print("Completed photo export and interface checks.")
    }

    /// Compare decoded colors and alpha, irrespective of row padding, metadata or PNG encoding.
    /// A small thumbnail makes the checks inexpensive and tolerant of antialiasing at print size.
    static func difference(_ lhs: CGImage, _ rhs: CGImage) -> Double {
        precondition(lhs.width * rhs.height == rhs.width * lhs.height, "Framing changed the aspect ratio")
        let width = 96, height = width * lhs.height / lhs.width
        func pixels(_ image: CGImage) -> [UInt8] {
            let c = CGContext(
                data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
                space: CGColorSpace(name: CGColorSpace.sRGB)!,
                bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
            c.interpolationQuality = .high
            c.draw(image, in: CGRect(x: 0, y: 0, width: width, height: height))
            return withExtendedLifetime(c) {
                let start = c.data!.assumingMemoryBound(to: UInt8.self)
                return Array(UnsafeBufferPointer(start: start, count: width * height * 4))
            }
        }
        let a = pixels(lhs), b = pixels(rhs)
        var changed = 0
        for i in stride(from: 0, to: a.count, by: 4) {
            for channel in i..<(i + 4) where abs(Int(a[channel]) - Int(b[channel])) > 32 {
                changed += 1
                break
            }
        }
        return Double(changed) / Double(width * height)
    }

    static func portraitSheet(_ lens: PhotoLens, pets: [CatModel], root: URL) throws {
        let sheet = CGContext(
            data: nil, width: 960, height: 180 * pets.count, bitsPerComponent: 8, bytesPerRow: 0,
            space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        sheet.interpolationQuality = .high
        for (row, model) in pets.enumerated() {
            autoreleasepool {
                var d = PhotoShot(caption: model.name)
                d.degrees = 0
                d.scene = [PhotoScene.moon, .coast, .meadow][row]
                let whole = lens.image(model, shot: d)!
                let y = (pets.count - row - 1) * 180
                sheet.draw(whole, in: CGRect(x: 0, y: y, width: 240, height: 180))
                d.portrait = true
                for (col, degrees) in [-45.0, 0, 60].enumerated() {
                    d.degrees = degrees
                    let close = lens.image(model, shot: d)!
                    precondition(close.width == 768 && close.height == 576 && !transparentCorner(close))
                    if degrees == 0 {
                        precondition(difference(whole, close) > 0.02, "Missing portrait crop on \(model.name)")
                    }
                    sheet.draw(close, in: CGRect(x: (col + 1) * 240, y: y, width: 240, height: 180))
                }
            }
        }
        try PhotoLens.png(sheet.makeImage()!)!.write(to: root.appendingPathComponent("Portraits.png"))
        print("Full body, portrait previews and PNGs, and square transparent sticker framing passed.")
    }

    static func transparentCorner(_ image: CGImage) -> Bool {
        let c = CGContext(
            data: nil, width: 2, height: 2, bitsPerComponent: 8, bytesPerRow: 8,
            space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        c.draw(image, in: CGRect(x: 0, y: 0, width: image.width, height: image.height))
        return c.data!.assumingMemoryBound(to: UInt8.self)[3] == 0
    }

    final class Panel: NSPanel { override var canBecomeKey: Bool { true } }

    static func inspect(
        _ root: URL, name: String, size: CGSize, dark: Bool, prefs: Preferences, pet: CatModel
    ) throws {
        let box = CGRect(origin: .zero, size: size)
        let panel = Panel(
            contentRect: box, styleMask: [.borderless, .nonactivatingPanel], backing: .buffered,
            defer: false)
        panel.alphaValue = 0
        panel.hasShadow = false
        panel.isOpaque = false
        panel.isReleasedWhenClosed = false
        panel.backgroundColor = .clear
        panel.ignoresMouseEvents = true
        panel.becomesKeyOnlyIfNeeded = true
        panel.appearance = NSAppearance(named: dark ? .darkAqua : .aqua)
        let album = CatAlbum(pet)
        let compact = size.width < 400
        var closed = false
        let view = Painted(eye: Look.eye(of: pet.url), dark: dark) {
            PhotoStudio(prefs: prefs, album: album, compact: compact) { closed = true }
        }
        .environment(\.colorScheme, dark ? .dark : .light)
        .frame(width: size.width, height: size.height)
        let host = NSHostingView(rootView: view)
        host.sizingOptions = []
        host.safeAreaRegions = []
        panel.contentView = host
        panel.setContentSize(size)
        panel.orderBack(nil)
        defer {
            panel.contentView = nil
            panel.close()
        }
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.35))
        func save(_ suffix: String) throws -> Data {
            RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.18))
            host.layoutSubtreeIfNeeded()
            let bitmap = host.bitmapImageRepForCachingDisplay(in: box)!
            host.cacheDisplay(in: box, to: bitmap)
            let data = bitmap.representation(using: .png, properties: [:])!
            try data.write(to: root.appendingPathComponent(name + suffix + ".png"))
            return data
        }
        func click(_ x: Double, _ y: Double) {
            let now = ProcessInfo.processInfo.systemUptime
            func event(_ down: Bool) -> NSEvent {
                NSEvent.mouseEvent(
                    with: down ? .leftMouseDown : .leftMouseUp, location: CGPoint(x: x, y: size.height - y),
                    modifierFlags: [], timestamp: now + (down ? 0 : 0.02), windowNumber: panel.windowNumber,
                    context: nil, eventNumber: 1, clickCount: 1, pressure: down ? 1 : 0)!
            }
            NSApp.postEvent(event(false), atStart: true)
            panel.sendEvent(event(true))
            if let up = NSApp.nextEvent(
                matching: .leftMouseUp, until: Date(timeIntervalSinceNow: 0.004),
                inMode: .default, dequeue: true)
            {
                panel.sendEvent(up)
            }
            RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.12))
        }
        let initial = try save("")
        if compact && size.height > 510 {
            click(190, 342)
            let next = try save("-pose")
            precondition(initial != next)
            click(301, 343)
            let text = try save("-caption")
            precondition(text != next)
            click(72, 343)
            click(335, 420)
            let festive = try save("-new-year")
            precondition(festive != initial)
            click(275, 420)
            let cutout = try save("-sticker")
            precondition(initial != cutout && festive != cutout)
            click(324, 26)
        } else if !compact && size.width > 820 {
            click(632, 144)
            let scene = try save("-scene")
            precondition(scene != initial)
            click(735, 196)
            let portrait = try save("-portrait")
            // Compare the preview alone. A highlight on the pressed button
            // cannot make a broken framing control pass this check.
            func preview(_ data: Data) -> CGImage {
                let src = CGImageSourceCreateWithData(data as CFData, nil)!
                let image = CGImageSourceCreateImageAtIndex(src, 0, nil)!
                let crop = CGRect(x: 0, y: image.height / 5, width: image.width / 2, height: image.height * 3 / 5)
                return image.cropping(to: crop)!
            }
            precondition(difference(preview(scene), preview(portrait)) > 0.02, "Portrait button did not reframe the preview")
            click(740, 144)
            let sticker = try save("-sticker")
            precondition(sticker != portrait && sticker != scene && sticker != initial)
            click(806, 31)
            let reset = try save("-reset")
            precondition(reset != sticker)
            let now = ProcessInfo.processInfo.systemUptime
            for (index, type) in [NSEvent.EventType.leftMouseDown, .leftMouseDragged, .leftMouseUp]
                .enumerated()
            {
                let event = NSEvent.mouseEvent(
                    with: type, location: CGPoint(x: index == 0 ? 234 : 325, y: 250),
                    modifierFlags: [], timestamp: now + Double(index) * 0.02,
                    windowNumber: panel.windowNumber,
                    context: nil, eventNumber: 1, clickCount: 1, pressure: type == .leftMouseUp ? 0 : 1)!
                panel.sendEvent(event)
            }
            let rotation = try save("-turn")
            precondition(rotation != reset)
            print("Window scene, portrait, sticker, reset and drag events passed.")
            click(806, 31)
            click(794, 144)
            let midnight = try save("-new-year")
            precondition(difference(preview(midnight),preview(reset)) > 0.04)
            click(694, 30)
            let early = try save("-fireworks")
            RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.45))
            let later = try save("-later")
            precondition(difference(preview(early),preview(later)) > 0.001, "Fireworks did not advance")
            click(694, 30)
            let frozen = try save("-paused")
            let paused = try save("-frozen")
            precondition(difference(preview(frozen),preview(paused)) == 0, "Pause drifted")
            click(694, 30)
            let resumed = try save("-resumed")
            precondition(difference(preview(resumed),preview(paused)) > 0.0005, "Resume failed")
            click(806, 31)
            let clean = try save("-normal")
            precondition(difference(preview(clean),preview(reset)) == 0, "Reset retained the fireworks")
            print("New Year still, play, pause, resume and clean reset passed.")
        }
        click(compact ? 32 : 110, compact ? 26 : 30)
        precondition(closed, "Photo toolbar did not dismiss")
    }
}

import AppKit
import ShadowCore
import XCTest

@testable import ShadowMac

/// Draws the real overlay panel, never shown on screen, for a set of moments.
/// Set SHADOW_LOOK_DIR to keep the pictures.
final class OverlayTests: XCTestCase {
    private struct Scene {
        let name: String
        var start = SCPoint(x: 300, y: 260)
        var screen = SCDisplay(left: -3000, top: -3000, width: 9000, height: 9000)
        var seconds = 1.0
        /// Pointer, buttons pressed on this tick, buttons held, scroll.
        var act: (Double) -> (SCPoint, UInt32, UInt32, Double)
        var request: Int32 = -1
        var hold = SCHoldNothing
        var size = 108.0
    }
    /// One part of the stage as it lies in the panel. A layer can't be asked to repeat a
    /// surface, so he himself is drawn once more instead.
    private func paint(_ view: NSView, into c: CGContext) {
        guard !view.isHidden else { return }
        c.saveGState()
        c.translateBy(x: view.frame.minX, y: view.frame.minY)
        c.setAlpha(view.alphaValue)
        if view is SpeechBubble, let rep = view.bitmapImageRepForCachingDisplay(in: view.bounds) {
            view.cacheDisplay(in: view.bounds, to: rep)
            if let image = rep.cgImage { c.draw(image, in: view.bounds) }
        } else {
            view.layer?.render(in: c)
        }
        c.restoreGState()
    }
    private func ink(_ image: CGImage, _ rect: CGRect) -> Int {
        guard let part = image.cropping(to: rect), let data = part.dataProvider?.data as Data? else { return 0 }
        var dark = 0
        for y in 0..<part.height {
            for x in 0..<part.width {
                let i = y * part.bytesPerRow + x * 4
                if Int(data[i]) + Int(data[i + 1]) + Int(data[i + 2]) < 150 { dark += 1 }
            }
        }
        return dark
    }
    private func gold(_ image: CGImage, _ rect: CGRect) -> Int {
        guard let part = image.cropping(to: rect), let data = part.dataProvider?.data as Data? else { return 0 }
        var found = 0
        for y in 0..<part.height {
            for x in 0..<part.width {
                let i = y * part.bytesPerRow + x * 4
                if data[i] > 200, data[i + 1] > 130, data[i + 1] < 215, data[i + 2] < 130 { found += 1 }
            }
        }
        return found
    }
    func testMoments() throws {
        let model = try TestCat.model()
        let display = Display(frame: CGRect(x: -500, y: -900, width: 1800, height: 1169))
        let studio = try XCTUnwrap(CatRenderer.shared)
        let at = SCPoint(x: 300, y: 260)
        let scenes = [
            Scene(name: "standing", act: { _ in (at, 0, 0, 0) }),
            Scene(name: "running", seconds: 0.42, act: { (SCPoint(x: 100 + 620 * $0, y: 260), 0, 0, 0) }),
            Scene(name: "stopping", seconds: 0.6, act: { (SCPoint(x: 100 + 900 * min($0, 0.45), y: 260), 0, 0, 0) }),
            Scene(name: "paw", seconds: 0.72, act: { (at, abs($0 - 0.5) < 0.004 ? 1 : 0, 0, 0) }),
            Scene(name: "both paws", seconds: 0.80, act: { (at, abs($0 - 0.5) < 0.004 ? 4 : 0, 0, 0) }),
            Scene(
                name: "dragging", seconds: 1.2,
                act: { t in
                    (SCPoint(x: 220 + 90 * max(0, t - 0.3), y: 250), abs(t - 0.2) < 0.004 ? 1 : 0, t >= 0.2 ? 1 : 0, 0)
                }),
            Scene(
                name: "carrying", seconds: 1.2,
                act: { t in (SCPoint(x: 220 + 90 * max(0, t - 0.3), y: 250), 0, 0, 0) }, hold: SCHoldBall),
            Scene(name: "on a menu", act: { _ in (at, 0, 0, 0) }, size: 108 * Desktop.onMenu),
            Scene(name: "rolling", seconds: 1.0, act: { (at, 0, 0, $0 > 0.4 ? 14 : 0) }),
            Scene(name: "meow", seconds: 0.62, act: { _ in (at, 0, 0, 0) }, request: Int32(SCMeow.rawValue)),
            Scene(name: "flat out", seconds: 2.9, act: { _ in (at, 0, 0, 0) }, request: Int32(SCSpin.rawValue)),
            Scene(name: "purring", seconds: 1.2, act: { _ in (at, 0, 0, 0) }, request: Int32(SCPurr.rawValue)),
            Scene(name: "asleep", seconds: 5.0, act: { _ in (at, 0, 0, 0) }),
            Scene(
                name: "menu bar", start: SCPoint(x: 300, y: 8),
                screen: SCDisplay(left: 0, top: 0, width: 600, height: 420), seconds: 0.6,
                act: { _ in (SCPoint(x: 300, y: 8), 0, 0, 0) }),
        ]
        let size = CGSize(width: 330, height: 250)
        var pictures: [(String, CGImage)] = []
        for scene in scenes {
            let c = try XCTUnwrap(sc_create(11))
            defer { sc_destroy(c) }
            sc_use_model(c, model.handle)
            sc_cursor_mode(c, 2)
            var options = sc_defaults()
            options.size = scene.size
            var f = SCOutput()
            let n = Int(scene.seconds * 120)
            for i in 0...n {
                let t = Double(i) / 120
                let (p, pressed, held, scroll) = scene.act(t)
                if i == 12, scene.request >= 0 { sc_request(c, scene.request) }
                f = sc_step(
                    c, options,
                    SCInput(
                        now: 1 + t, pointer: p, screen: scene.screen, scale: 1, held: held, pressed: pressed,
                        scroll: scroll, hold: Int32(scene.hold.rawValue), trail: nil, trailCount: 0))
            }
            var portrait = SCPortrait()
            sc_portrait(c, &portrait)
            let panel = CompanionPanel(on: display)
            let stage = panel.surface
            XCTAssertEqual(panel.frame, display.frame)
            stage.show(model, portrait, f, dotted: true, place: display.local)
            XCTAssertFalse(stage.isEmpty)
            XCTAssertEqual(stage.root.x + display.frame.minX, f.anchor.x, accuracy: 0.001)
            XCTAssertEqual(stage.root.y + display.frame.minY, -f.anchor.y, accuracy: 0.001)
            let k = 2.0
            let context = try XCTUnwrap(
                CGContext(
                    data: nil, width: Int(size.width * k), height: Int(size.height * k), bitsPerComponent: 8,
                    bytesPerRow: 0, space: CGColorSpaceCreateDeviceRGB(),
                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue))
            context.scaleBy(x: k, y: k)
            context.setFillColor(CGColor(gray: 0.92, alpha: 1))
            context.fill(CGRect(origin: .zero, size: size))
            let corner = CGPoint(x: f.hotspot.x - size.width / 2, y: -f.hotspot.y - (scene.name == "menu bar" ? 226 : 92))
            context.translateBy(x: display.frame.minX - corner.x, y: display.frame.minY - corner.y)
            let canvas = try XCTUnwrap(studio.canvas(wide: Int(size.width * k), high: Int(size.height * k)))
            let root = CGPoint(x: (f.anchor.x - corner.x) * k, y: (size.height - (-f.anchor.y - corner.y)) * k)
            for view in stage.subviews {
                if view is CatView {
                    XCTAssertTrue(studio.draw(model, portrait, on: canvas, root: root, pixels: k))
                    let here = CGPoint(x: corner.x - display.frame.minX, y: corner.y - display.frame.minY)
                    context.draw(try XCTUnwrap(CatRenderer.image(canvas)), in: CGRect(origin: here, size: size))
                } else {
                    paint(view, into: context)
                }
            }
            let image = try XCTUnwrap(context.makeImage())
            pictures.append((scene.name, image))
            XCTAssertEqual(f.speech > 0.9, scene.name == "meow")
            let holds = scene.name == "carrying" || scene.name == "dragging"
            XCTAssertEqual(f.grasp > 0.9, holds, scene.name)
            XCTAssertEqual(f.holding != 0, holds, scene.name)
            // He is drawn, upright, and standing where the engine put him.
            let foot = CGPoint(x: (f.anchor.x - corner.x) * k, y: (size.height - (-f.anchor.y - corner.y)) * k)
            let above = ink(image, CGRect(x: foot.x - 90, y: foot.y - 170, width: 180, height: 170))
            let below = ink(image, CGRect(x: foot.x - 90, y: foot.y + 34, width: 180, height: 60))
            XCTAssertGreaterThan(above, Int(2200 * pow(scene.size / 108, 2)), scene.name)
            XCTAssertLessThan(below, 500, scene.name)
            // The dot can be seen where the pointer is, on him as well as beside him.
            let tip = CGPoint(x: (f.hotspot.x - corner.x) * k, y: (size.height - (-f.hotspot.y - corner.y)) * k)
            XCTAssertGreaterThan(gold(image, CGRect(x: tip.x - 3, y: tip.y - 3, width: 6, height: 6)), 24, scene.name)
            stage.clear()
            XCTAssertTrue(stage.isEmpty)
            XCTAssertTrue(panel.ignoresMouseEvents && !panel.canBecomeKey && !panel.isVisible)
        }
        guard let folder = ProcessInfo.processInfo.environment["SHADOW_LOOK_DIR"] else { return }
        let columns = 4
        let rows = (pictures.count + columns - 1) / columns
        let sheet = try XCTUnwrap(
            CGContext(
                data: nil, width: columns * 660, height: rows * 500, bitsPerComponent: 8, bytesPerRow: 0,
                space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue))
        for (i, picture) in pictures.enumerated() {
            sheet.draw(
                picture.1,
                in: CGRect(x: i % columns * 660, y: (rows - 1 - i / columns) * 500, width: 656, height: 496))
        }
        let rep = NSBitmapImageRep(cgImage: try XCTUnwrap(sheet.makeImage()))
        try rep.representation(using: .png, properties: [:])?.write(
            to: URL(fileURLWithPath: folder).appendingPathComponent("overlay.png"))
    }
}

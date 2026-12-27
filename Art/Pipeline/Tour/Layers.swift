import AppKit
import IOSurface
import QuartzCore
import ShadowCore

@testable import ShadowMac

/// Read only the surfaces authored by this process. No screen or window capture.
@MainActor enum Layers {
    static func paint(_ view: CatView, in c: CGContext) {
        for l in view.layer?.sublayers ?? [] where !l.isHidden && l.opacity > 0 {
            guard let contents = l.contents, CFGetTypeID(contents as CFTypeRef) == IOSurfaceGetTypeID()
            else { continue }
            let s = contents as! IOSurface
            s.lock(options: .readOnly, seed: nil)
            let data = Data(bytes: s.baseAddress, count: s.bytesPerRow * s.height)
            s.unlock(options: .readOnly, seed: nil)
            let info = CGBitmapInfo(
                rawValue: CGImageAlphaInfo.premultipliedFirst.rawValue
                    | CGBitmapInfo.byteOrder32Little.rawValue)
            let image = CGImage(
                width: s.width, height: s.height, bitsPerComponent: 8, bitsPerPixel: 32,
                bytesPerRow: s.bytesPerRow,
                space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: info,
                provider: CGDataProvider(data: data as CFData)!,
                decode: nil, shouldInterpolate: true, intent: .defaultIntent)!
            c.saveGState()
            c.setAlpha(CGFloat(l.opacity))
            c.translateBy(x: l.position.x, y: l.position.y)
            c.concatenate(l.affineTransform())
            c.draw(
                image,
                in: CGRect(
                    x: -l.anchorPoint.x * l.bounds.width, y: -l.anchorPoint.y * l.bounds.height,
                    width: l.bounds.width, height: l.bounds.height))
            c.restoreGState()
        }
    }
}

@MainActor final class LoadingTake {
    let model: CatModel
    let actor = sc_create(1211)!
    var input = SCInput(), options = sc_defaults()
    var chase = LoadingChase()
    let view = CatView(frame: NSRect(x: 0, y: 0, width: 400, height: 400))
    init(_ m: CatModel) {
        model = m
        input.screen = SCDisplay(left: 0, top: 0, width: 1720, height: 920)
        input.pointer = SCPoint(x: 792, y: 460)
        input.scale = 1
        sc_cursor_mode(actor, 2)
        sc_use_model(actor, m.motionHandle)
        options.size = 178
        options.idleDelay = 15
        sc_nap_after(actor, 60)
        for _ in 0..<62 {
            input.now += 1.0 / 60
            _ = sc_step(actor, options, input)
        }
    }
    deinit { sc_destroy(actor) }
    func step(_ active: Bool, spin: Bool = false, dt: Double = 1.0 / 60) {
        sc_loading(actor, active ? Int32((spin ? SCWaitSpinner : SCWaitChase).rawValue) : 0)
        input.now += dt
        let out = sc_step(actor, options, input)
        chase.advance(
            dt, running: active && !spin && (LoadingChase.canStart(out.clip) || chase.active),
            speed: 1)
        var p = SCPortrait()
        sc_portrait(actor, &p)
        let origin = CGPoint(x: 200, y: 200 - p.span * 4.76 * 0.225)
        precondition(
            view.show(model, p, at: origin, outline: !model.hasPaleLine, chase: chase.active ? chase : nil))
    }
    func paint(_ c: CGContext, point: CGPoint, diameter: Double) {
        c.saveGState()
        c.translateBy(x: point.x - diameter / 2, y: point.y - diameter / 2)
        c.scaleBy(x: diameter / 400, y: diameter / 400)
        Layers.paint(view, in: c)
        c.restoreGState()
    }
}

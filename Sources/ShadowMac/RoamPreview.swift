import AppKit
import ShadowCore
import SwiftUI

struct RoamDemo: Equatable {
    let id = UUID()
    let move: SCRoamMove
    let toy: PlayItem?
    let meme: Int32?
    init(_ move: SCRoamMove, toy: PlayItem? = nil, meme: Int32? = nil) {
        self.move = move
        self.toy = toy
        self.meme = meme
    }
}

struct RoamPreview: NSViewRepresentable {
    let pet: CatModel
    let settings: RoamSettings
    let running: Bool
    let tricks: Bool
    var request: RoamDemo?
    @Environment(\.accessibilityReduceMotion) private var reduced

    func makeNSView(context: Context) -> MiniDesktop { MiniDesktop(frame: .zero) }
    func updateNSView(_ view: MiniDesktop, context: Context) {
        view.configure(
            pet, settings: settings, active: running, calm: reduced,
            tricks: tricks, request: request)
    }
    static func dismantleNSView(_ view: MiniDesktop, coordinator: ()) { view.stop() }
}

/// A fictional monitor with real landing edges. Coordinates, renderer and
/// movement are identical to Free Roam. This view has no system survey.
final class MiniDesktop: NSView {
    private let route = FreeRoam()
    private let engine = sc_create(341)!
    private let stage = StageView(frame: .zero)
    private var pose = SCPortrait()
    private var actor: CatModel?
    private var settings = RoamSettings()
    private var active = false
    private var calm = false
    private var tricks = true
    private var prior: RoamDemo?
    private var pending: RoamDemo?
    private var last = 0.0
    private lazy var pulse = Pulse { [weak self] in self?.tick() }
    private var area: SCDisplay {
        SCDisplay(left: 0, top: 0, width: bounds.width, height: bounds.height)
    }
    private var unit: Double { min(68, bounds.height / 3.8, bounds.width / 6) }
    // The two mock windows sit higher during the Hide rehearsal. Draw
    // the same rectangles we actually submit for the visibility survey.
    var desks: [SCRoamSurface] {
        let w = bounds.width
        let h = bounds.height
        let hide = prior?.move == SCRoamDive
        return [
            SCRoamSurface(
                key: 11, box: SCDisplay(left: w * 0.56, top: h * (hide ? 0.235 : 0.58), width: w * 0.36, height: h * (hide ? 0.25 : 0.32)),
                perch: 1),
            SCRoamSurface(
                key: 10, box: SCDisplay(left: w * 0.08, top: h * (hide ? 0.115 : 0.40), width: w * 0.36, height: h * (hide ? 0.29 : 0.36)),
                perch: 1),
        ]
    }
    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        layerContentsRedrawPolicy = .onSetNeedsDisplay
        clipsToBounds = true
        addSubview(stage)
        setAccessibilityElement(false)
    }
    required init?(coder: NSCoder) { return nil }
    deinit { sc_destroy(engine) }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
    func configure(
        _ pet: CatModel, settings: RoamSettings, active: Bool, calm: Bool,
        tricks: Bool, request: RoamDemo?
    ) {
        if actor !== pet || self.settings != settings || self.calm != calm || self.tricks != tricks {
            sc_reset(engine)
            sc_use_model(engine, pet.motionHandle)
            actor = pet
            self.settings = settings
            self.calm = calm
            self.tricks = tricks
            route.stop()
            pending = nil
        }
        if prior != request {
            let layoutChanged = (request?.move == SCRoamDive) != (prior?.move == SCRoamDive)
            pending = request
            prior = request
            if layoutChanged {
                needsDisplay = true
                route.observe(desks, now: ProcessInfo.processInfo.systemUptime)
            }
        }
        self.active = active
        resume()
    }
    override func layout() {
        super.layout()
        if stage.frame != bounds {
            stage.frame = bounds
            route.stop()
            needsDisplay = true
            resume()
        }
    }
    override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow()
        resume()
    }
    func stop() {
        pulse.stop()
        route.stop()
        stage.rest()
        last = 0
    }
    private func resume() {
        guard window != nil, actor != nil, unit >= 8 else {
            stop()
            return
        }
        if active && !calm && (settings.enabled || pending != nil) {
            if !pulse.running { pulse.start(on: window?.screen) }
            pulse.quicken()
        } else {
            pulse.stop()
            last = 0
            tick()
        }
    }
    private func tick() {
        guard let actor, unit >= 8 else { return }
        let now = ProcessInfo.processInfo.systemUptime
        let dt = last > 0 ? min(0.10, now - last) : 0
        last = now
        let work = area
        if !route.fits(work, unit) {
            let begin = SCPoint(x: unit * 1.18, y: work.height - unit * 0.46)
            route.start(work, size: unit, at: begin, yaw: 0.55, pet: actor.name,
                        movement: sc_model_species(actor.motionHandle))
        }
        if route.asks(now) { route.observe(desks, now: now) }
        if let pending, !calm {
            if let kind = pending.meme {
                route.tryMeme(kind)
            } else {
                route.tryMove(pending.move, toy: pending.toy)
            }
            self.pending = nil
        }
        let look = SCPoint(x: work.width * 0.64, y: work.height * 1.4)
        let f = route.advance(
            calm || !active ? 0 : dt, tempo: 1, attention: look, settings: settings, tricks: tricks)
        var options = sc_defaults()
        options.size = unit
        let frame = sc_roam_pose(engine, f, options, now, &pose)
        stage.show(actor, pose, frame, dotted: false, speaks: false, now: now, roaming: f, work: work,
                   covers: route.covers) {
            CGPoint(x: $0.x, y: work.height - $0.y)
        }
        pulse.next(after: f.resting ? 1 / 24.0 : 0, moving: false)
    }
    override func draw(_ dirtyRect: CGRect) {
        guard let c = NSGraphicsContext.current?.cgContext else { return }
        let w = bounds.width
        let h = bounds.height
        guard w > 0, h > 0 else { return }
        func color(_ rgb: Int, _ alpha: Double = 1) -> CGColor {
            CGColor(
                srgbRed: Double(rgb >> 16 & 255) / 255, green: Double(rgb >> 8 & 255) / 255,
                blue: Double(rgb & 255) / 255, alpha: alpha)
        }
        func panel(
            _ x: Double, _ y: Double, _ wide: Double, _ high: Double, _ r: Double, _ ink: Int,
            _ a: Double = 1
        ) {
            c.setFillColor(color(ink, a))
            c.addPath(
                CGPath(
                    roundedRect: CGRect(x: x, y: y, width: wide, height: high),
                    cornerWidth: r, cornerHeight: r, transform: nil))
            c.fillPath()
        }
        let g = CGGradient(
            colorsSpace: CGColorSpace(name: CGColorSpace.sRGB),
            colors: [color(0x43365f), color(0x9474a7), color(0xffb897)] as CFArray, locations: [0, 0.58, 1])!
        c.drawLinearGradient(g, start: CGPoint(x: 0, y: h), end: .zero, options: [])
        let sun = min(w * 0.079, h * 0.115)
        for scale in [1.63, 1.24, 1] {
            c.setFillColor(color(0xffe19f, scale == 1 ? 1 : 0.15))
            c.fillEllipse(
                in: CGRect(
                    x: w * 0.79 - sun * scale, y: h * 0.7 - sun * scale, width: 2 * sun * scale,
                    height: 2 * sun * scale))
        }
        for i in 0..<24 {
            let x = Double(i * 407 % 953) / 953 * w
            let y = Double(i * 87 % 251) / 251 * h * 0.50 + h * 0.48
            let d = i % 3 == 0 ? 2.5 : 1.5
            panel(x, y, d, d, d / 2, 0xffefc4, 0.64)
        }
        for side in [false, true] {
            c.setFillColor(color(side ? 0x4f446d : 0x665482))
            c.fillEllipse(
                in: CGRect(
                    x: (side ? 0.17 : -0.38) * w, y: (side ? -0.54 : -0.45) * h, width: w * 1.6, height: h))
        }
        c.setFillColor(color(0x382e52))
        c.fillEllipse(in: CGRect(x: -w * 0.42, y: -h * 0.83, width: w * 2, height: h * 1.07))
        for window in desks.reversed() {
            let box = window.box
            let r = min(9, h * 0.043)
            let x = box.left
            let y = h - box.top - box.height
            let a = box.width
            let b = box.height
            let band = r * 1.9
            panel(x, y - 3, a, b, r, 0x251d3c, 0.28)
            panel(x, y, a, b, r, 0xfff3dd)
            panel(x + 1.5, y + 1.5, a - 3, b - band, r - 1, window.key == 10 ? 0xffd8b4 : 0xdad7ff)
            for i in 0..<3 {
                panel(
                    x + 6 + Double(i) * r * 0.93, y + b - band * 0.60, r * 0.6, r * 0.6, r * 0.30,
                    [0xe5786a, 0xe8b449, 0x71b790][i])
            }
            let d = min(b * 0.35, a * 0.25)
            panel(x + 6, y + (b - band - d) / 2, d, d, r * 0.6, window.key == 10 ? 0xf0a060 : 0x9382cc)
            panel(x + d + 12, y + (b - band) * 0.54, a * 0.44, r * 0.53, r / 4, 0x63476b, 0.55)
            panel(x + d + 12, y + (b - band) * 0.30, a * 0.29, r * 0.53, r / 4, 0x63476b, 0.28)
        }
    }
}

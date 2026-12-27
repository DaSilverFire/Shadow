import AppKit
import ShadowCore

/// Coordinates are fractions of the game's window, measured from the top left.
/// A centered sight stays centered when the window moves or changes resolution.
struct GameSight: Codable, Equatable {
    enum Shape: String, CaseIterable, Codable {
        case pet = "Pet"
        case paw = "Paw"
        case cross = "Cross"
        case ring = "Ring"
        case dot = "Dot"
    }
    enum Side: String, CaseIterable, Codable {
        case left = "Left"
        case right = "Right"
    }
    var enabled = false
    var shape = Shape.pet
    var side = Side.left
    var color: UInt32?
    var size = 28.0
    var opacity = 95.0
    var x = 0.5
    var y = 0.5
    var games: [String: String] = [:]

    static let original: UInt32 = 0x51ffbc
    /// Position and opacity are layer properties, so nudging the target
    /// never generates a new texture.
    var appearance: Self {
        var s = self
        s.games = [:]
        s.x = 0.5
        s.y = 0.5
        s.opacity = 100
        s.enabled = false
        return s
    }
    var safe: GameSight {
        var s = self
        s.size = size.isFinite ? min(54, max(14, size)) : 28
        s.opacity = opacity.isFinite ? min(100, max(25, opacity)) : 95
        s.x = x.isFinite ? min(1, max(0, x)) : 0.5
        s.y = y.isFinite ? min(1, max(0, y)) : 0.5
        return s
    }
    mutating func place(_ point: CGPoint, in preview: CGSize) {
        guard preview.width > 0, preview.height > 0 else { return }
        x = min(1, max(0, point.x / preview.width))
        y = min(1, max(0, point.y / preview.height))
    }
    func point(in frame: CGRect, scale: Double = 1) -> CGPoint {
        let k = max(1, scale)
        let aim = safe
        return CGPoint(
            x: ((frame.minX + aim.x * frame.width) * k).rounded() / k,
            y: ((frame.maxY - aim.y * frame.height) * k).rounded() / k)
    }
    var radius: Double { ceil(max(20, size * (shape == .pet ? 2.1 : 0.62) + 6)) }

    /// The game only gets a still. A single render captures the real pet,
    /// including its coat and clothes. No animation clock runs behind a game.
    func artwork(_ model: CatModel, scale: Double) -> CGImage? {
        let s = safe
        let half = Int(ceil(s.radius * max(1, scale)))
        let side = 2 * half
        let k = Double(half) / s.radius
        guard
            let context = CGContext(
                data: nil, width: side, height: side, bitsPerComponent: 8, bytesPerRow: 0,
                space: CGColorSpace(name: CGColorSpace.sRGB)!,
                bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
        else { return nil }
        let r = s.size / 2
        let rgb = PetFinish.rgb(s.color ?? Self.original)
        let tone = CGColor(srgbRed: CGFloat(rgb.x), green: CGFloat(rgb.y), blue: CGFloat(rgb.z), alpha: 1)
        let dark = CGColor(srgbRed: 0.052, green: 0.039, blue: 0.098, alpha: 0.95)
        if s.shape == .pet, let renderer = CatRenderer.shared,
            let canvas = renderer.canvas(wide: side, high: side)
        {
            let dir: Double = s.side == .left ? 1 : -1
            var p = SCPortrait()
            sc_model_flourish(
                model.motionHandle, Int32(SCFlourishHook.rawValue), 0.624, dir, 0.05,
                dir * 0.12, s.size * 1.12, &p)
            let a = dir > 0 ? p.pools.3 : p.pools.5
            let u = Double(a.0) * cos(p.yaw) - Double(a.1) * sin(p.yaw)
            let v = Double(a.0) * sin(p.yaw) + Double(a.1) * cos(p.yaw)
            let up = v * sin(p.elevation) + Double(a.2) * cos(p.elevation)
            let root = CGPoint(
                x: Double(half) - (u * p.span + dir * (4 + s.size * 0.112)) * k,
                y: Double(half) + (up * p.span + s.size * 0.043) * k)
            p.markCount = 0
            p.poolCount = 0
            if renderer.draw(model, p, on: canvas, root: root, pixels: k, outline: true),
                let pet = CatRenderer.image(canvas)
            {
                context.draw(pet, in: CGRect(x: 0, y: 0, width: side, height: side))
            }
        }
        context.translateBy(x: Double(half), y: Double(half))
        context.scaleBy(x: k, y: k)
        context.setLineCap(.round)
        let line = max(1, s.size / 16)
        func disc(_ x: Double, _ y: Double, _ rad: Double) {
            context.setFillColor(dark)
            context.fillEllipse(
                in: CGRect(x: x - rad - 1, y: y - rad - 1, width: rad * 2 + 2, height: rad * 2 + 2))
            context.setFillColor(tone)
            context.fillEllipse(in: CGRect(x: x - rad, y: y - rad, width: rad * 2, height: rad * 2))
        }
        for outer in [true, false] {
            context.setStrokeColor(outer ? dark : tone)
            context.setLineWidth(line + (outer ? 2 : 0))
            switch s.shape {
            case .cross:
                for sign: Double in [-1, 1] {
                    let a = sign * max(r * 0.32, 3.2)
                    let b = sign * r
                    context.move(to: CGPoint(x: a, y: 0))
                    context.addLine(to: CGPoint(x: b, y: 0))
                    context.move(to: CGPoint(x: 0, y: a))
                    context.addLine(to: CGPoint(x: 0, y: b))
                }
                context.strokePath()
            case .ring:
                context.strokeEllipse(
                    in: CGRect(x: -r * 0.78, y: -r * 0.78, width: r * 1.56, height: r * 1.56))
            case .paw:
                for sign: Double in [-1, 1] {
                    for middle in [true, false] {
                        let x = r * sign * (middle ? 0.27 : 0.72)
                        let y = r * (middle ? 0.70 : 0.33)
                        let radius = 0.168 * r + (outer ? 1 : 0)
                        context.setFillColor(outer ? dark : tone)
                        context.fillEllipse(
                            in: CGRect(x: x - radius, y: y - radius, width: 2 * radius, height: 2 * radius))
                    }
                }
                context.move(to: CGPoint(x: -0.47 * r, y: -0.38 * r))
                context.addCurve(
                    to: CGPoint(x: 0.47 * r, y: -0.38 * r),
                    control1: CGPoint(x: -0.41 * r, y: -0.85 * r),
                    control2: CGPoint(x: 0.41 * r, y: -0.85 * r))
                context.strokePath()
            case .dot, .pet: break
            }
        }
        disc(0, 0, s.shape == .dot ? max(1.25, r * 0.24) : max(0.90, line * 0.77))
        return context.makeImage()
    }
}

/// A small AppKit panel for a static game marker. It never takes focus,
/// captures input, changes the game, or acquires a cursor lease.
final class SightPanel: NSPanel {
    private let art = CALayer()
    init() {
        super.init(
            contentRect: NSRect(x: 0, y: 0, width: 50, height: 50),
            styleMask: [.borderless, .nonactivatingPanel], backing: .buffered, defer: false)
        isOpaque = false
        backgroundColor = .clear
        hasShadow = false
        isReleasedWhenClosed = false
        ignoresMouseEvents = true
        hidesOnDeactivate = false
        isMovable = false
        isExcludedFromWindowsMenu = true
        animationBehavior = .none
        level = CompanionPanel.besideLevel
        collectionBehavior = [
            .canJoinAllSpaces, .canJoinAllApplications, .fullScreenAuxiliary, .stationary,
            .ignoresCycle, .fullScreenDisallowsTiling,
        ]
        setAccessibilityElement(false)
        contentView?.wantsLayer = true
        contentView?.layer?.masksToBounds = true
        contentView?.layer?.addSublayer(art)
    }
    override var canBecomeMain: Bool { false }
    override var canBecomeKey: Bool { false }
    override func constrainFrameRect(_ frameRect: NSRect, to screen: NSScreen?) -> NSRect { frameRect }
    private(set) var target = CGPoint.zero
    func place(_ image: CGImage, style: GameSight, bounds: CGRect, viewport: CGRect, scale: Double) {
        let aim = style.point(in: bounds, scale: scale)
        let r = style.radius
        let rect = NSRect(x: aim.x - r, y: aim.y - r, width: 2 * r, height: 2 * r).intersection(viewport)
        guard rect.width > 0, rect.height > 0, viewport.insetBy(dx: -0.5, dy: -0.5).contains(aim) else {
            orderOut(nil)
            return
        }
        setFrame(rect, display: false)
        target = aim
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        art.contentsScale = scale
        art.contents = image
        art.bounds = CGRect(x: 0, y: 0, width: 2 * r, height: 2 * r)
        art.position = CGPoint(x: aim.x - frame.minX, y: aim.y - frame.minY)
        art.opacity = Float(style.opacity / 100)
        CATransaction.commit()
        if !isVisible { orderFrontRegardless() }
    }
}

final class GameMarker {
    private var panel: SightPanel?
    private var timer: Timer?
    private var pid: pid_t?
    private var model: CatModel?
    private var style = GameSight()
    private var scale = 0.0
    private var lastWindow = CGRect.null
    private var image: CGImage?
    private var ceiling = 0.0
    private var frames = [CGRect]()
    private var protectedDisplays = Set<Int>()
    private var quickChecks = 0

    /// Use the game window's coordinates, including on secondary monitors.
    /// If the window is gone or the chosen point is offscreen, hide the mark.
    static func placement(in game: CGRect, screens: [CGRect], style: GameSight) -> (Int, CGRect)? {
        guard game.width > 40, game.height > 40, game.isFiniteBox else { return nil }
        let aim = style.point(in: game, scale: 1000)
        let index =
            screens.firstIndex { $0.contains(aim) }
            ?? screens.firstIndex { $0.insetBy(dx: -0.01, dy: -0.01).contains(aim) }
        guard let index else { return nil }
        let viewport = screens[index].intersection(game)
        return viewport.isNull || viewport.isEmpty ? nil : (index, viewport)
    }
    func show(
        game: NSRunningApplication, on screens: [Display], ceiling: Double,
        pet: CatModel, style: GameSight, protecting: Set<Int> = []
    ) {
        let next = style.safe
        let changed = self.model !== pet || self.style.appearance != next.appearance
        pid = game.processIdentifier
        self.model = pet
        self.style = next
        self.ceiling = ceiling
        frames = screens.map(\.frame)
        protectedDisplays = protecting
        lastWindow = .null
        if changed { image = nil }
        quickChecks = 3
        update()
        if timer == nil && pid != nil {
            let t = Timer(timeInterval: 0.55, repeats: true) { [weak self] _ in self?.update() }
            t.tolerance = 0.15
            RunLoop.main.add(t, forMode: .common)
            timer = t
        }
    }
    private func update() {
        guard let pid, let model, style.enabled,
            NSWorkspace.shared.frontmostApplication?.processIdentifier == pid
        else {
            hide()
            return
        }
        defer {
            if quickChecks > 0 { quickChecks -= 1 }
            if quickChecks == 0 { timer?.fireDate = Date(timeIntervalSinceNow: 1.25) }
        }
        guard let box = Bustle.window(of: pid), !box.isEmpty else {
            panel?.orderOut(nil)
            lastWindow = .null
            return
        }
        let rect = CGRect(x: box.minX, y: ceiling - box.maxY, width: box.width, height: box.height)
        if lastWindow == rect, panel?.isVisible == true { return }
        guard let (index, viewport) = Self.placement(in: rect, screens: frames, style: style),
              !protectedDisplays.contains(index) else {
            panel?.orderOut(nil)
            lastWindow = .null
            return
        }
        let all = NSScreen.screens
        let k = all.indices.contains(index) ? all[index].backingScaleFactor : 1
        if image == nil || k != scale {
            scale = k
            image = style.artwork(model, scale: k)
        }
        guard let image else {
            panel?.orderOut(nil)
            return
        }
        let window = panel ?? SightPanel()
        panel = window
        window.place(image, style: style, bounds: rect, viewport: viewport, scale: k)
        lastWindow = rect
    }
    func hide() {
        timer?.invalidate()
        timer = nil
        panel?.orderOut(nil)
        panel?.close()
        panel = nil
        image = nil
        pid = nil
        model = nil
        lastWindow = .null
    }
    deinit { timer?.invalidate() }
}

extension CGRect {
    fileprivate var isFiniteBox: Bool { minX.isFinite && maxX.isFinite && minY.isFinite && maxY.isFinite }
}

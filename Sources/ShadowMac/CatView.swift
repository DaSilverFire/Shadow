import AppKit
import ShadowCore
import SwiftUI

/// Where the live cat is shown. It holds one finished picture at a time and can never
/// receive a click. The picture and the place it belongs reach the screen in the same
/// moment, so he can't lag behind a window that is carrying him.
final class CatView: NSView {
    private let page = CALayer()
    private var crossing: CALayer?
    private var canvases: [CatRenderer.Canvas] = []
    private var turn = 0
    private(set) var isEmpty = true
    private var reel: Reel?
    private var dreams = DreamPicker()
    var dreaming: DreamKind? { reel?.dreaming }
    /// What he does plays by itself. Nothing has to be drawn until that changes.
    var isPlaying: Bool { reel?.isPlaying == true }

    /// The room a cat of one tile needs around his root: ears, tail, a hop and the
    /// little signs over his head.
    static func room(tile: Double) -> (left: Double, up: Double, right: Double, down: Double) {
        (tile * 0.64, tile * 0.88, tile * 0.64, tile * 0.42)
    }

    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        layer?.backgroundColor = NSColor.clear.cgColor
        page.anchorPoint = .zero
        page.contentsGravity = .bottomLeft
        page.actions = ["contents": NSNull(), "position": NSNull(), "bounds": NSNull(), "opacity": NSNull()]
        layer?.addSublayer(page)
        setAccessibilityElement(false)
    }
    required init?(coder: NSCoder) { return nil }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }

    private func canvas(_ studio: CatRenderer, wide: Int, high: Int) -> CatRenderer.Canvas? {
        // Sizes come in steps, so a change of size doesn't mean new surfaces each time.
        let w = (wide + 63) / 64 * 64, h = (high + 63) / 64 * 64
        if let now = canvases.first, now.wide < w || now.high < h || now.wide > w * 2 { canvases = [] }
        if canvases.count < 3 {
            guard let fresh = studio.canvas(wide: max(w, canvases.first?.wide ?? 0), high: max(h, canvases.first?.high ?? 0))
            else { return nil }
            canvases.append(fresh)
            return fresh
        }
        turn = (turn + 1) % canvases.count
        return canvases[turn]
    }
    /// Draw him with his root at `root` in this view.
    @discardableResult
    func show(
        _ model: CatModel, _ portrait: SCPortrait, at root: CGPoint, opacity: Double = 1, outline: Bool = true,
        repeatY: Double? = nil
    ) -> Bool {
        guard let studio = CatRenderer.shared, portrait.span > 0 else { return false }
        let k = window?.backingScaleFactor ?? 2
        let room = Self.room(tile: portrait.span * 4.76)
        // The picture sits on whole pixels. The rest of the way is drawn into it.
        let x = ((root.x - room.left) * k).rounded(.down) / k
        let y = ((root.y - room.down) * k).rounded(.down) / k
        let wide = Int(((room.left + room.right) * k).rounded(.up)) + 1
        let high = Int(((room.up + room.down) * k).rounded(.up)) + 1
        guard let canvas = canvas(studio, wide: wide, high: high) else { return false }
        let here = CGPoint(x: (root.x - x) * k, y: Double(canvas.high) - (root.y - y) * k)
        guard studio.draw(model, portrait, on: canvas, root: here, pixels: k, outline: outline) else { return false }
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        page.contentsScale = k
        page.bounds = CGRect(x: 0, y: 0, width: Double(canvas.wide) / k, height: Double(canvas.high) / k)
        page.position = CGPoint(x: x, y: y)
        page.contents = canvas.surface
        page.opacity = Float(opacity)
        if let by = repeatY, page.frame.offsetBy(dx:0,dy:by).intersects(bounds) {
            // Share the very same IOSurface. Both edges display the same
            // subpixel pose, with no additional draw, readback or frame lag.
            let other = crossing ?? CALayer()
            if crossing == nil {
                crossing = other
                other.anchorPoint = .zero
                other.contentsGravity = .bottomLeft
                other.actions = page.actions
                layer?.addSublayer(other)
            }
            other.contentsScale = k
            other.bounds = page.bounds
            other.position = CGPoint(x:x, y:y+by)
            other.opacity = page.opacity
            other.contents = canvas.surface
        } else if let crossing {
            crossing.contents = nil
        }
        CATransaction.commit()
        isEmpty = false
        return true
    }
    /// Asleep, or bobbing to music, he can be left to himself. False for as long as he still
    /// has to be shown as ever, while the pictures for it are being made.
    func leave(
        _ model: CatModel, _ portrait: SCPortrait, _ f: SCOutput, at root: CGPoint, now: Double,
        allowDreams: Bool = true, foresee: Reel.Foresight
    ) -> Bool {
        guard let studio = CatRenderer.shared, let layer, f.breath > 0, f.snore > 0 else {
            takeBack()
            return false
        }
        let scene = Reel.Scene(
            cat: ObjectIdentifier(model), root: root, span: portrait.span, yaw: portrait.yaw, density: Double(window?.backingScaleFactor ?? 2),
            breath: f.breath, snore: f.snore, beat: f.beat)
        if reel?.scene != scene {
            takeBack()
            reel = Reel(scene, now: now)
        }
        guard let reel else { return false }
        if reel.isPlaying {
            reel.dreamIfDue(in: layer, now: now, allowed: allowDreams, picker: &dreams)
            return true
        }
        guard reel.prepare(6, model, now: now, studio, foresee: foresee), reel.isReady, !isEmpty else {
            return false
        }
        reel.play(in: layer)
        page.isHidden = true
        return true
    }
    func takeBack() {
        guard let reel else { return }
        reel.end()
        self.reel = nil
        page.isHidden = false
    }
    func clear() {
        takeBack()
        guard !isEmpty else { return }
        isEmpty = true
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        page.contents = nil
        crossing?.contents = nil
        CATransaction.commit()
    }
    /// Give back the surfaces, when he will not be seen for a while.
    func rest() {
        clear()
        canvases = []
        turn = 0
    }
}

/// Finished pictures of single moments, for lists, buttons and the sprite sheet. Whoever
/// shows one hears of it when it is another cat's turn.
final class CatAlbum: ObservableObject {
    @Published private(set) var model: CatModel
    private let kept = NSCache<NSString, CGImage>()
    init(_ model: CatModel) {
        self.model = model
        kept.totalCostLimit = 24 * 1_024 * 1_024
    }
    func picture(_ clip: Clip, heading: Int, index: Int, side: Int) -> CGImage? {
        let key = "\(clip.rawValue) \(heading) \(index) \(side)" as NSString
        if let ready = kept.object(forKey: key) { return ready }
        guard
            let made = CatRenderer.shared?.still(
                model, clip, phase: clip.phase(index), yaw: -Double(heading) * .pi / 16, side: side)
        else { return nil }
        kept.setObject(made, forKey: key, cost: side * side * 4)
        return made
    }
    func clear() { kept.removeAllObjects() }
    func use(_ other: CatModel) {
        guard other !== model else { return }
        clear()
        model = other
    }
}

struct CatPicture: View {
    @ObservedObject var album: CatAlbum
    let clip: Clip
    let heading: Int
    let index: Int
    @Environment(\.displayScale) private var scale
    var body: some View {
        GeometryReader { geo in
            let side = min(geo.size.width, geo.size.height)
            if side > 0, let image = album.picture(clip, heading: heading, index: index, side: Int((side * scale).rounded())) {
                Image(decorative: image, scale: scale)
                    .frame(width: side, height: side)
                    .position(x: geo.size.width / 2, y: geo.size.height / 2)
            }
        }.allowsHitTesting(false)
    }
}

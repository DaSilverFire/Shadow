import AppKit
import ShadowCore
import SwiftUI

/// Where the live cat is shown. It holds one finished picture at a time and can never
/// receive a click. The picture and the place it belongs reach the screen in the same
/// moment, so he can't lag behind a window that is carrying him.
final class CatView: NSView {
    private let page = CALayer()
    // The mask is limited to the existing Metal tile. A desktop-sized
    // offscreen surface for each occupied bed would be wasteful.
    private var sill:CGFloat?
    // Only the two corner poses carry this cut. It moves with the same
    // submitted pose in the live and deterministic render paths.
    var paperCut: PaperCut?
    func occludeBelow(_ level:CGFloat?) {
        if level==nil && sill==nil {return}
        sill=level
        alignMask()
    }
    private func alignMask() {
        guard let sill else {page.mask=nil;return}
        let cut=min(page.bounds.height,max(0,sill-page.position.y))
        let mask=page.mask ?? CALayer()
        if page.mask==nil {
            mask.backgroundColor=CGColor(gray:0,alpha:1)
            page.mask=mask
        }
        mask.frame=CGRect(x:0,y:cut,width:page.bounds.width,height:page.bounds.height-cut)
    }
    private var crossing: CALayer?
    private var waiting: LoadingArt?
    private var canvases: [CatRenderer.Canvas] = []
    private var turn = 0
    var followsPointer = false
    /// Transient per-view prop. A pending frame from the previous tool
    /// must not replace the new image after an app or tool switch.
    var artTool: Int32 = 0 {
        didSet { if oldValue != artTool { cancelDrawing() } }
    }
    private weak var showing: CatModel?
    private var latestRoot = CGPoint.zero
    private var imageOrigin = CGPoint.zero
    private var drawing = false
    // A tool switch or new coat can invalidate a queued draw. Keep its
    // target out of circulation until Metal has actually finished with it.
    private var writing: Set<ObjectIdentifier> = []
    private var generation: UInt64 = 0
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
            turn = canvases.count - 1
            return fresh
        }
        for _ in canvases.indices {
            turn = (turn + 1) % canvases.count
            let candidate = canvases[turn]
            guard !writing.contains(ObjectIdentifier(candidate)),
                  (page.contents as AnyObject?) !== candidate.surface,
                  (crossing?.contents as AnyObject?) !== candidate.surface else { continue }
            return candidate
        }
        return nil
    }
    private func cancelDrawing() {
        if drawing { generation &+= 1 }
        drawing = false
        showing = nil
    }

    /// A busy compositor can hold a Metal command for several display
    /// refreshes. Keep the finished pose attached to the current pointer and
    /// submit at most one new pose at a time, with no queue of old locations.
    private func follow(
        _ studio: CatRenderer, _ model: CatModel, _ portrait: SCPortrait, _ root: CGPoint,
        origin: CGPoint, scale k: Double, wide: Int, high: Int, outline: Bool, opacity: Double
    ) -> Bool {
        latestRoot = root
        page.position = CGPoint(x: root.x - imageOrigin.x, y: root.y - imageOrigin.y)
        page.opacity = Float(opacity)
        guard !drawing, writing.count < 2 else { return !isEmpty || drawing }
        guard let next = canvas(studio, wide: wide, high: high) else { return false }
        let here = CGPoint(x: origin.x * k, y: Double(next.high) - origin.y * k)
        let revision = generation
        writing.insert(ObjectIdentifier(next))
        drawing = true
        let submitted = studio.draw(model, portrait, on: next, root: here, pixels: k,
                                    outline: outline, artTool: artTool, paperCut: paperCut) {
            [weak self] success in
            guard let self else { return }
            self.writing.remove(ObjectIdentifier(next))
            guard self.generation == revision else { return }
            self.drawing = false
            guard success else { return }
            CATransaction.begin()
            CATransaction.setDisableActions(true)
            self.isEmpty = false
            self.imageOrigin = origin
            self.page.contentsScale = k
            self.page.bounds = CGRect(x: 0, y: 0, width: Double(next.wide) / k, height: Double(next.high) / k)
            self.page.position = CGPoint(x: self.latestRoot.x - origin.x, y: self.latestRoot.y - origin.y)
            if self.sill != nil {self.alignMask()}
            self.page.contents = next.surface
            CATransaction.commit()
        }
        if !submitted {
            writing.remove(ObjectIdentifier(next))
            drawing = false
        }
        return submitted
    }

    /// Draw him with his root at `root` in this view.
    @discardableResult
    func show(
        _ model: CatModel, _ portrait: SCPortrait, at root: CGPoint, opacity: Double = 1, outline: Bool = true,
        repeatY: Double? = nil, chase: LoadingChase? = nil
    ) -> Bool {
        guard let studio = CatRenderer.shared, portrait.span > 0 else { return false }
        let k = window?.backingScaleFactor ?? 2
        let room = Self.room(tile: portrait.span * 4.76)
        let tile = portrait.span * 4.76
        let center = CGPoint(x:root.x,y:root.y+tile*0.225)
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        defer { CATransaction.commit() }
        let live = followsPointer && chase?.active != true && repeatY == nil
        if !live || showing !== model { cancelDrawing() }
        var split = chase
        if let chase, chase.active, let layer {
            let pixels = LoadingArt.resolution(tile,k)
            if waiting?.model !== model || waiting?.pixels != pixels {
                waiting?.clear()
                waiting = LoadingArt(model,pixels:pixels,parent:layer)
            }
            if waiting?.show(chase,center:center,tile:tile,opacity:opacity,portrait:portrait,
                             outline:outline) != true {
                split = nil
            } else if waiting?.joined == true || chase.mainOpacity < 0.001 {
                page.opacity = 0
                crossing?.contents = nil
                isEmpty = false
                return true
            }
        } else { split = nil }
        if split == nil, waiting != nil { endChase() }
        // The picture sits on whole pixels. The rest of the way is drawn into it.
        let x = ((root.x - room.left) * k).rounded(.down) / k
        let y = ((root.y - room.down) * k).rounded(.down) / k
        let wide = Int(((room.left + room.right) * k).rounded(.up)) + 1
        let high = Int(((room.up + room.down) * k).rounded(.up)) + 1
        let origin = CGPoint(x: root.x - x, y: root.y - y)
        if live {
            // The cursor has its own layer. On first use and when a tool
            // changes, keep the prior frame until its successor completes.
            // Never wait on a GPU fence in the live pointer path.
            showing = model
            crossing?.contents = nil
            return follow(studio, model, portrait, root, origin: origin, scale: k,
                          wide: wide, high: high, outline: outline, opacity: opacity)
        }
        // Static views and composited special effects need their result immediately.
        guard let canvas = canvas(studio, wide: wide, high: high) else { return false }
        let here = CGPoint(x: (root.x - x) * k, y: Double(canvas.high) - (root.y - y) * k)
        guard studio.draw(model, portrait, on: canvas, root: here, pixels: k, outline: outline,
                          artTool: split == nil && repeatY == nil ? artTool : 0, paperCut: paperCut) else { return false }
        showing = nil
        imageOrigin = origin
        page.contentsScale = k
        page.bounds = CGRect(x: 0, y: 0, width: Double(canvas.wide) / k, height: Double(canvas.high) / k)
        let scale = split?.mainScale ?? 1
        if split != nil { page.setAffineTransform(CGAffineTransform(scaleX:scale,y:scale)) }
        page.position = split == nil ? CGPoint(x:x,y:y)
            : CGPoint(x:center.x+(x-center.x)*scale,y:center.y+(y-center.y)*scale)
        page.contents = canvas.surface
        page.opacity = Float(opacity * (split?.mainOpacity ?? 1))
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
        isEmpty = false
        return true
    }
    private func endChase() {
        waiting?.clear()
        waiting = nil
        page.setAffineTransform(.identity)
        page.opacity = 1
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
        cancelDrawing()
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
        paperCut = nil
        occludeBelow(nil)
        cancelDrawing()
        takeBack()
        guard !isEmpty else { return }
        isEmpty = true
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        if waiting != nil { endChase() }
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

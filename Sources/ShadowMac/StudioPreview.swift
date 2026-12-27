import AppKit
import ShadowCore
import SwiftUI

/// The turntable borrows the desktop renderer and the original model. Playing the
/// preview only updates the IOSurface, never the surrounding SwiftUI controls.
struct StudioPreview: NSViewRepresentable {
    let model: CatModel
    let clip: Clip
    var yaw: Double
    var speed: Double
    var play: Bool
    var reaction: Int32 = 0
    var take = 0
    var audible = false

    func makeNSView(context: Context) -> SpinView { SpinView(frame: .zero) }
    func updateNSView(_ view: SpinView, context: Context) { view.update(self) }
    static func dismantleNSView(_ view: SpinView, coordinator: ()) { view.stop() }

    /// Frame a complete turn of the animation once. A tail swishing past the
    /// edge must neither be cut off nor move the camera on every wag.
    private struct Framing {
        let scale: Double
        let center: CGPoint

        init(_ model: CatModel, _ clip: Clip, _ yaw: Double) {
            let samples = clip == .both || clip == .duck ? 1 : 24
            let c = cos(yaw), s = sin(yaw)
            var left = 0.0, right = 0.0, up = 0.0, down = 0.0
            for i in 0..<samples {
                let t = samples == 1 ? StudioPreview.first(clip) : Double(i) / Double(samples)
                var p = model.portrait(clip, phase: t, yaw: yaw, size: 1)
                withUnsafeBytes(of: &p.pools) { bytes in
                    let points = bytes.bindMemory(to: Float.self)
                    for j in 0..<Int(p.poolCount) {
                        let x = Double(points[j * 5]), y = Double(points[j * 5 + 1])
                        let height = Double(points[j * 5 + 2])
                        let radius = Double(points[j * 5 + 3]) + (j >= 7 ? 0.20 : 0.12)
                        let middle = x * c - y * s
                        let high = height * cos(p.elevation) + (x * s + y * c) * sin(p.elevation)
                        // A muzzle or glasses can extend past the head's
                        // floor shadow. Keep the same clearance in stills,
                        // recipe exports and the spinning editor preview.
                        let snout = model.name == "Frankie" ? 0.242 : model.isDog ? 0.108 : 0
                        let rim = model.finish.wardrobe.glasses == .none ? 0.0 : 0.138
                        let extra = j == 2 ? max(snout, rim) * (0.67 + 0.33 * abs(s)) : 0
                        left = max(left, (radius + extra - middle) * p.span)
                        right = max(right, (middle + radius + extra) * p.span)
                        let hat = model.meme != nil || model.finish.wardrobe.hat != .none || model.finish.wardrobe.ears == .tall
                        let crown = model.longEars ? (hat ? 0.882 : 0.78) : hat ? 0.495 : 0.36
                        up = max(up, (high + radius + (j == 2 ? crown : 0)) * p.span)
                        down = max(down, (radius - high) * p.span)
                    }
                }
            }
            let cap = model.imported != nil ? 0.68 : model.meme != nil ? 0.70 : samples == 1 ? 1.10 : 0.83
            // Leave a little breathing room at the rear three-quarter
            // angle, where the ear tips extend past the sampled spheres.
            let margin = model.name == "Frankie" ? 0.862 : (model.isDog ? 0.90 : 0.92)
            scale = min(cap, margin / max(0.001, left + right, up + down))
            center = CGPoint(x: 0.5 + (left - right) * scale * 0.5, y: 0.5 + (up - down) * scale * 0.5)
        }
        func pose(_ model: CatModel, _ clip: Clip, _ yaw: Double, _ side: Double, _ phase: Double)
            -> (SCPortrait, CGPoint)
        {
            let p = model.portrait(clip, phase: phase, yaw: yaw, size: scale * side)
            return (p, CGPoint(x: side * center.x, y: side * center.y))
        }
    }
    fileprivate static func first(_ clip: Clip) -> Double {
        switch clip {
        case .duck: return 0.405
        case .both: return 0.191
        default: return 0.085
        }
    }

    static func image(_ pet: CatModel, clip: Clip, yaw: Double, pixels: Int, onDark: Bool = false, phase: Double? = nil) -> CGImage? {
        let frame = Framing(pet, clip, yaw)
        let (p, root) = frame.pose(pet, clip, yaw, Double(pixels), phase ?? first(clip))
        guard let studio = CatRenderer.shared, let canvas = studio.canvas(wide: pixels, high: pixels),
            studio.draw(pet, p, on: canvas, root: root, pixels: 1, outline: onDark || !pet.hasPaleLine)
        else { return nil }
        return CatRenderer.image(canvas)
    }
    @ViewBuilder static func still(_ pet: CatModel, clip: Clip, yaw: Double, side: Double) -> some View {
        if let picture = image(pet, clip: clip, yaw: yaw, pixels: Int(2 * side)) {
            Image(decorative: picture, scale: 2).resizable().frame(width: side, height: side)
        }
    }

    final class SpinView: NSView {
        private let cat = CatView(frame: .zero)
        private var showing: StudioPreview?
        private var framing: Framing?
        private var phase = 0.0
        private var gesturePhase = 1.0
        private let accents = AnimationSounds()
        private var beats = EffectTiming()
        private var stamp = 0.0
        private lazy var pulse = Pulse { [weak self] in self?.tick() }
        override init(frame: NSRect) {
            super.init(frame: frame)
            addSubview(cat)
            wantsLayer = true
            setAccessibilityElement(false)
        }
        required init?(coder: NSCoder) { return nil }
        override func hitTest(_ point: NSPoint) -> NSView? { nil }
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            sync()
        }
        override func layout() {
            super.layout()
            cat.frame = bounds
            paint()
        }
        func stop() {
            pulse.stop()
            accents.quiet()
            cat.clear()
        }
        func update(_ next: StudioPreview) {
            if showing?.reaction != next.reaction || showing?.take != next.take {
                accents.quiet()
                beats = EffectTiming()
                gesturePhase = next.reaction != 0 && next.play ? 0:1
            }
            if !next.play || !next.audible { accents.quiet() }
            if showing?.clip != next.clip { phase = StudioPreview.first(next.clip) }
            if showing?.clip != next.clip || showing?.yaw != next.yaw || showing?.model.motionHandle != next.model.motionHandle
                || showing?.model.imported !== next.model.imported || showing?.model.meme != next.model.meme
                || showing?.model.finish.wardrobe.hat != next.model.finish.wardrobe.hat
                || showing?.model.finish.wardrobe.glasses != next.model.finish.wardrobe.glasses
                || showing?.model.finish.wardrobe.ears != next.model.finish.wardrobe.ears {
                framing = Framing(next.model, next.clip, next.yaw)
            }
            showing = next
            sync()
        }
        private func sync() {
            if let window, showing?.play == true {
                if !pulse.running {
                    stamp = ProcessInfo.processInfo.systemUptime
                    pulse.start(on: window.screen)
                }
                pulse.follow(window.screen)
            } else {
                pulse.stop()
                accents.quiet()
            }
            paint()
        }
        private func tick() {
            guard let showing, showing.play else { return }
            let now = ProcessInfo.processInfo.systemUptime
            let dt = min(0.08, max(0, now - stamp))
            stamp = now
            phase = (phase + dt * showing.speed / showing.clip.seconds).truncatingRemainder(dividingBy: 1)
            if gesturePhase < 1 {
                gesturePhase = min(1,gesturePhase+dt*showing.speed/max(0.01,sc_flourish_seconds(showing.reaction)))
                if let cue = beats.accent(showing.reaction, at: gesturePhase), showing.audible {
                    accents.play(cue, kind: showing.reaction, volume: 0.62)
                }
            }
            paint()
            pulse.next(after: showing.clip == .walk ? 0 : 1.0 / 30, moving: false)
        }
        private func paint() {
            guard let view = showing, let framing, bounds.width > 4, bounds.height > 4 else { return }
            let side = min(bounds.width, bounds.height)
            var (p, root) = framing.pose(view.model, view.clip, view.yaw, side, phase)
            if gesturePhase < 1 && view.reaction != 0 && view.clip == .idle {
                sc_model_flourish(view.model.motionHandle,view.reaction,gesturePhase,-1,phase,
                                  view.yaw,framing.scale*side,&p)
            }
            cat.show(view.model, p, at: CGPoint(x: root.x, y: side - root.y), outline: !view.model.hasPaleLine)
        }
    }
}

struct OutfitSample: View {
    let model: CatModel
    let style: PetFinish.Wear
    @State private var picture: CGImage?
    @Environment(\.look) private var look
    var body: some View {
        VStack(spacing: 5) {
            ZStack {
                Circle().fill(look.pale)
                if let picture { Image(decorative: picture, scale: 2).resizable() }
            }.frame(width: 92, height: 92)
            Text(String(describing: style).capitalized).font(.round(13, .bold)).foregroundStyle(look.ink)
        }
        .onAppear {
            var finish = model.finish
            finish.wearMeme(nil)
            finish.wear = style
            picture = StudioPreview.image(model.wearing(finish), clip: .sit, yaw: -0.21, pixels: 184)
        }
    }
}

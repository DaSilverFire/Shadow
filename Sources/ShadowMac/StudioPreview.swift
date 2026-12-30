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
    var workshop = false
    var reaction: Int32 = 0
    var take = 0
    var audible = false
    var level = 0.84
    var soundPetID = ""
    // nil for normal creator views, zero for the pad with the tool put away.
    var artTool: Int32? = nil
    var showPads = false
    var sample: Double?
    var progress: ((Double) -> Void)?

    func makeNSView(context: Context) -> SpinView { SpinView(frame: .zero) }
    func updateNSView(_ view: SpinView, context: Context) { view.update(self) }
    static func dismantleNSView(_ view: SpinView, coordinator: ()) { view.stop() }

    /// Plan one camera for the ordinary cycle and the entire replay, including
    /// its return to idle. Nothing in the frame timer recalculates the bounds.
    struct Framing {
        let scale: Double
        let center: CGPoint
        private let reaction: Int32

        init(_ model: CatModel, _ clip: Clip, _ yaw: Double, replay: Int32 = 0) {
            let reaction = clip == .idle ? replay : 0
            self.reaction = reaction
            let samples = (clip == .both || clip == .duck) && model.actor?.keyedActions == nil ? 1 : 24
            let takes = reaction == 0 ? 0 : 36
            // Small effects have a minimum screen size. Sample a real preview
            // for replays and keep ordinary thumbnails at their original scale.
            let tile = takes == 0 ? 1.0 : 224.0
            let c = cos(yaw), s = sin(yaw)
            let nose = model.family == .dog && model.imported == nil ? Petting.noseRest(model) : nil
            let noseClearance = reaction == PetMeme.fetch.kind ? 0.36 : model.wearsMic ? 0.245 : 0.04
            let snout = model.dachshund ? 0.242 : model.isDog ? 0.108 : 0
            let rim = model.finish.wardrobe.glasses == .none ? 0.0 : 0.138
            let clearance = max(snout, rim) * (0.67 + 0.33 * abs(s))
            let hat = model.setSilhouette != nil || model.finish.wardrobe.hat != .none || model.finish.wardrobe.ears == .tall
            let crown = model.longEars ? (hat ? 0.882 : 0.78) : hat ? 0.495 : 0.36
            var left = 0.0, right = 0.0, up = 0.0, down = 0.0
            for i in 0..<(samples + takes) {
                var p: SCPortrait
                if i < samples {
                    let t = samples == 1 ? StudioPreview.first(clip) : Double(i) / Double(samples)
                    p = model.portrait(clip, phase: t, yaw: yaw, size: tile)
                } else {
                    let t = Double(i - samples) / Double(takes)
                    p = SCPortrait()
                    sc_model_flourish(model.motionHandle, reaction, t, -1, StudioPreview.first(.idle) + t, yaw, tile, &p)
                    // Include rotated puffs, notes and other marks beyond the
                    // joints, even on the far side of a turn.
                    withUnsafeBytes(of: p.marks) { raw in
                        for mark in raw.bindMemory(to: SCMark.self).prefix(Int(p.markCount)) {
                            let r = 0.71 * mark.size * max(1, abs(mark.squash))
                            left = max(left, r - mark.at.x)
                            right = max(right, r + mark.at.x)
                            up = max(up, r - mark.at.y)
                            down = max(down, r + mark.at.y)
                        }
                    }
                }
                if var nose {
                    // Ask the costume for the same muzzle extension the shader
                    // uses. The rest of the solved skeleton stays untouched.
                    if p.reaction == PetMeme.snoop.kind {
                        var fit = SCMemeFit()
                        fit.kind = p.reaction
                        fit.tipY = nose.y
                        nose.y -= sc_meme_pose(fit, &p)
                    }
                    if let tip = p.projectFacePoint(nose, minimumFacing: -2) {
                        let reach = noseClearance * p.span
                        left = max(left, reach - tip.x)
                        right = max(right, reach + tip.x)
                    }
                }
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
                        let extra = j == 2 ? clearance : 0
                        left = max(left, (radius + extra - middle) * p.span)
                        right = max(right, (middle + radius + extra) * p.span)
                        up = max(up, (high + radius + (j == 2 ? crown : 0)) * p.span)
                        down = max(down, (radius - high) * p.span)
                    }
                }
            }
            let cap = model.imported != nil ? 0.68 : model.setSilhouette != nil ? 0.70 : samples == 1 ? 1.10 : 0.83
            // Leave a little breathing room at the rear three-quarter
            // angle, where the ear tips extend past the sampled spheres.
            let margin = model.dachshund ? 0.862 : (model.isDog ? 0.90 : 0.92)
            // Leave the same extra 3% on each side as the Windows editor.
            // The magnifying glass and loose props can swing between samples.
            let inset = model.meme?.kind == reaction ? 0.94 : 1.0
            let profile = model.finish.bodyShape
            let headroom = max(0,Double(profile.head) * 0.0007) + max(0,Double(profile.ears) * (model.longEars ? 0.0006 : 0.00025))
            scale = min(cap, margin * tile / max(0.001, left + right, up + down)) * inset / (1+headroom)
            center = CGPoint(x: 0.5 + (left - right) * scale * 0.5 / tile, y: 0.5 + (up - down) * scale * 0.5 / tile)
        }
        func pose(_ model: CatModel, _ clip: Clip, _ yaw: Double, _ side: Double, _ phase: Double, progress: Double = 1)
            -> (SCPortrait, CGPoint)
        {
            var p = SCPortrait()
            if reaction != 0 && progress < 1 {
                sc_model_flourish(model.motionHandle, reaction, progress, -1, phase, yaw, scale * side, &p)
            }
            if p.span <= 0 {
                p = model.portrait(clip, phase: phase, yaw: yaw, size: scale * side)
            }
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
    @ViewBuilder static func still(_ pet: CatModel, clip: Clip, yaw: Double, side: Double, phase: Double? = nil) -> some View {
        if side >= 1, let picture = image(pet, clip: clip, yaw: yaw, pixels: Int(2 * side), phase: phase) {
            Image(decorative: picture, scale: 2).resizable().frame(width: side, height: side)
        }
    }

    final class SpinView: NSView {
        private let cat = CatView(frame: .zero)
        private var showing: StudioPreview?
        // Keep one continuous clock across the fit check. A regular editor
        // thumbnail, paused sample or keyframe does not allocate an actor.
        private var rehearsal: OpaquePointer?
        deinit { if let rehearsal { sc_destroy(rehearsal) } }
        private var framing: Framing?
        private var phase = 0.0
        private var gesturePhase = 1.0
        private var offer = 0.0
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
            accents.petID = next.soundPetID
            // Recoloring a pad should never restart a gesture or turn away.
            if !next.play || showing == nil {
                offer = next.showPads && !next.play ? 1 : 0
            } else if next.clip != .idle { offer = 0 }

            if showing?.reaction != next.reaction || showing?.take != next.take {
                accents.quiet()
                beats = EffectTiming()
                gesturePhase = next.reaction != 0 && next.play ? 0:1
            }
            if !next.play || !next.audible { accents.quiet() }
            if showing?.level != next.level { accents.level(next.level) }
            if showing?.clip != next.clip { phase = StudioPreview.first(next.clip) }
            if let at = next.sample, !next.play || showing?.play != true || showing?.clip != next.clip { phase = at }
            if showing?.clip != next.clip || showing?.yaw != next.yaw || showing?.model.motionHandle != next.model.motionHandle
                || showing?.reaction != next.reaction
                || showing?.model.imported !== next.model.imported || showing?.model.meme != next.model.meme
                || showing?.model.finish.setPieces != next.model.finish.setPieces
                || showing?.model.finish.wardrobe.hat != next.model.finish.wardrobe.hat
                || showing?.model.finish.wardrobe.glasses != next.model.finish.wardrobe.glasses
                || showing?.model.finish.wardrobe.ears != next.model.finish.wardrobe.ears {
                framing = Framing(next.model, next.clip, next.yaw, replay: next.reaction)
            }
            if next.workshop {
                if rehearsal == nil { rehearsal=sc_create(52) }
                if showing?.model.motionHandle != next.model.motionHandle {
                    sc_use_model(rehearsal,next.model.motionHandle)
                    sc_reset(rehearsal)
                }
            } else if let old = rehearsal {
                sc_destroy(old)
                rehearsal=nil
            }
            showing = next
            sync()
        }
        private func sync() {
            if let window, showing?.play == true, !(showing?.showPads == true && offer >= 1) {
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
            if showing.showPads || offer > 0 {
                offer = max(0,min(1,offer + dt * (showing.showPads ? 1/0.56 : -1/0.36)))
                phase = 0.062
                paint()
                if showing.showPads && offer >= 1 { pulse.stop() }
                else { pulse.next(after:1.0/60,moving:false) }
                return
            }
            phase = (phase + dt * showing.speed / showing.clip.seconds).truncatingRemainder(dividingBy: 1)
            showing.progress?(phase)
            if gesturePhase < 1 {
                gesturePhase = min(1,gesturePhase+dt*showing.speed/max(0.01,sc_flourish_seconds(showing.reaction)))
                if let cue = beats.accent(showing.reaction, at: gesturePhase), showing.audible {
                    accents.play(cue, volume: showing.level)
                }
            }
            paint()
            pulse.next(after: showing.clip == .walk ? 0 : 1.0 / 30, moving: false)
        }
        private func paint() {
            guard let view = showing, let framing, bounds.width > 4, bounds.height > 4 else { return }
            let paper = view.artTool.map { _ in PracticePaper.camera(in: bounds.size) }
            let side = paper?.width ?? min(bounds.width, bounds.height)
            var (p, root) = framing.pose(view.model, view.clip, view.yaw, side, phase, progress: gesturePhase)
            if let rehearsal,view.workshop {
                let height=view.model.portrait(.idle,phase:0,yaw:0,size:100).span
                var settings=sc_defaults()
                settings.size=side*22.5/max(0.01,height)
                root=CGPoint(x:side*0.5,y:side*0.785)
                if view.play {
                    _ = sc_act(rehearsal,settings,view.clip.rawValue,phase,SCPoint(),view.yaw,stamp)
                    sc_portrait(rehearsal,&p)
                } else {
                    p=view.model.portrait(view.clip,phase:phase,yaw:view.yaw,size:settings.size)
                }
            }
            if view.showPads || offer > 0 {
                sc_model_beans(view.model.motionHandle,offer,view.yaw,framing.scale * side,&p)
            }
            cat.artTool = view.artTool ?? 0
            let at = CGPoint(x: (paper?.minX ?? 0) + root.x, y: (paper?.maxY ?? side) - root.y)
            cat.show(view.model, p, at: at, outline: !view.model.hasPaleLine)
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

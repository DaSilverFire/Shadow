import AppKit
import ShadowCore
import SwiftUI

struct EdgeEditor: View {
    @ObservedObject var prefs: Preferences
    let model: CatModel
    let panel: Bool
    let running: Bool
    let close: () -> Void
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var hand: CGPoint?
    @State private var pat = 0
    @State private var zoomies = false

    var body: some View {
        VStack(spacing: panel ? 9 : 14) {
            HStack {
                Text("Screen edges").font(.round(panel ? 20 : 24, .heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                Toggle("Play at screen edges", isOn: $prefs.edges.enabled)
                    .labelsHidden().toggleStyle(.switch).tint(look.strong)
                SettingsDone(close: close, side: 15)
            }
            PetSegments(
                title: "Edge activity", items: [false, true], selection: $zoomies,
                label: { $0 ? "Zoomies" : "Hide and seek" }, height: 27
            )
            .frame(maxWidth: 410)
            if panel {
                sample.frame(height: 111)
                instructions
                if zoomies { zoomControls } else { options }
            } else {
                HStack(alignment: .top, spacing: 21) {
                    VStack(spacing: 10) {
                        sample.frame(height: 216)
                        instructions
                    }.frame(maxWidth: .infinity)
                    Group {
                        if zoomies { zoomControls } else { options }
                    }.frame(width: 346)
                }
            }
        }
        .foregroundStyle(look.ink).padding(.horizontal, panel ? 18 : 26).frame(maxWidth: 870)
        .padding(.top, AppPages.head + 5).padding(.bottom, panel ? AppPages.foot + 6 : 16)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .frame(height: panel ? AppPages.height(.settings) : nil)
        .onExitCommand(perform: close)
    }
    private var instructions: some View {
        let message =
            reduced
            ? "Reduce Motion is on. Edge trips and jumps are paused."
            : zoomies && prefs.edges.enabled
                ? zoomHelp
                : prefs.edges.enabled
                    ? "Rest the pointer by a side, then slide along the edge to invite a paw. Click or move away to call your pet back."
                    : "Edge play is off. Your pet will stay inside the screen and come back at a run after games."
        return Text(message).font(.round(panel ? 13 : 14, .medium))
            .frame(maxWidth: .infinity, alignment: .leading).fixedSize(horizontal: false, vertical: true)
    }
    private var zoomHelp: String {
        if prefs.edges.zoom.frequency == .off {
            return "Zoomies are off. Your pet can still peek and play at the edges."
        }
        let length =
            prefs.edges.zoom.length == .long ? "30–60" : prefs.edges.zoom.length == .short ? "5–10" : "5–60"
        return
            "A surprise sprint after slipping offscreen, for \(length) seconds. Your pet stays still in crosshair mode."
    }
    private var sample: some View {
        ZStack {
            GeometryReader { bounds in
                // Keep the left and right edges plain enough for the reaching paws.
                let scale = min(bounds.size.width / 465, bounds.size.height / 446)
                PetRoom(space: .panel, look: look, scene: prefs.playScene,
                        center: CGPoint(x: bounds.size.width / 2, y: bounds.size.height * 0.86), scale: scale)
                    .equatable().opacity(0.66)
            }
            if zoomies {
                HStack {
                    ForEach([false, true], id: \.self) { other in
                        if other { Spacer() }
                        Image(systemName: "chevron.up.2").font(.system(size: 20, weight: .bold))
                            .foregroundStyle(look.soft.opacity(0.45)).padding(18)
                    }
                }
                SprintExample(
                    model: model, ending: prefs.edges.zoom.ending,
                    active: running && !reduced && prefs.edges.enabled && prefs.edges.zoom.frequency != .off
                )
            } else {
                HStack(spacing: 0) {
                    ForEach([false, true], id: \.self) { flip in
                        if flip { Spacer() }
                        Image(systemName: flip ? "chevron.compact.right" : "chevron.compact.left")
                            .font(.system(size: 29, weight: .heavy)).foregroundStyle(look.ink.opacity(0.67))
                            .padding(8)
                    }
                }
                EdgeExample(
                    model: model, settings: prefs.edges, options: prefs.options,
                    active: running && !reduced, point: hand, tap: pat)
            }
        }
        .clipShape(RoundedRectangle(cornerRadius: 22, style: .continuous))
        .contentShape(Rectangle())
        .onContinuousHover { phase in
            if case .active(let p) = phase { hand = p } else { hand = nil }
        }
        .onTapGesture { pat += 1 }
        .accessibilityLabel("Edge play preview")
    }
    private var zoomControls: some View {
        VStack(alignment: .leading, spacing: panel ? 5 : 8) {
            Text("Chance after leaving").font(.round(15, .bold))
            PetSegments(
                title: "Zoomies chance", items: ZoomSettings.Frequency.allCases,
                selection: $prefs.edges.zoom.frequency, label: \.rawValue, height: 26)
            Text("Burst length").font(.round(15, .bold))
            PetSegments(
                title: "Burst length", items: ZoomSettings.Duration.allCases,
                selection: $prefs.edges.zoom.length, label: \.rawValue, height: 26)
            Text("Landing").font(.round(15, .bold))
            PetSegments(
                title: "Landing", items: ZoomSettings.Ending.allCases,
                selection: $prefs.edges.zoom.ending, label: \.rawValue, height: 26)
            Toggle("Allow on a spare display", isOn: $prefs.edges.zoom.spare)
                .toggleStyle(Tile(height: panel ? 32 : 39))
        }.disabled(!prefs.edges.enabled || reduced)
            .opacity(prefs.edges.enabled && !reduced ? 1 : 0.58)
    }
    private var options: some View {
        VStack(alignment: .leading, spacing: panel ? 7 : 10) {
            Text("At the edge").font(.round(15, .bold))
            PetSegments(
                title: "At the edge", items: EdgeHabits.Game.allCases,
                selection: $prefs.edges.game, label: \.rawValue, height: 28)
            Bar(
                name: "Wait at edge",
                said: prefs.edges.wait.formatted(.number.precision(.fractionLength(0...1))) + " s",
                value: $prefs.edges.delay, range: 0.4...2.5, step: 0.1, height: panel ? 34 : 40)
            Toggle("Play at the bottom too", isOn: $prefs.edges.bottom)
                .toggleStyle(Tile(height: panel ? 34 : 40))
            Text("On the way back").font(.round(15, .bold))
            Choice(
                name: "Return greeting", items: Greeting.allCases, chosen: $prefs.edges.greeting,
                gap: 4, columns: 5, words: { $0.label(for: model.movement) }
            ) { item, on, lit, focused in
                let shape = Capsule()
                Text(item.label(for: model.movement)).font(.round(13, .bold))
                    .lineLimit(1).minimumScaleFactor(0.76).padding(.horizontal, 3)
                    .frame(maxWidth: .infinity).frame(height: panel ? 29 : 32)
                    .foregroundStyle(on ? look.onStrong : look.ink)
                    .background(shape.fill(on ? look.strong : lit ? look.paleLit : look.pale))
                    .overlay(FocusRing(on: focused, gap: 1))
            }
        }.disabled(!prefs.edges.enabled || reduced)
            .opacity(prefs.edges.enabled && !reduced ? 1 : 0.58)
    }
}

/// Preview the complete take at the short duration. The display overlay
/// never starts a trip as a result of using these controls.
private struct SprintExample: NSViewRepresentable {
    let model: CatModel
    let ending: ZoomSettings.Ending
    let active: Bool
    func makeNSView(context: Context) -> Player { Player(frame: .zero) }
    func updateNSView(_ view: Player, context: Context) { view.update(self) }
    static func dismantleNSView(_ view: Player, coordinator: ()) { view.stop() }
    final class Player: NSView {
        private let cat = CatView(frame: .zero)
        private var owner: SprintExample?
        private var last = -1.0
        private var elapsed = 0.0
        private var count = 0
        private lazy var pulse = Pulse { [weak self] in self?.step() }
        override init(frame: NSRect) {
            super.init(frame: frame)
            addSubview(cat)
        }
        required init?(coder: NSCoder) { nil }
        override func hitTest(_ point: NSPoint) -> NSView? { nil }
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            sync()
        }
        override func layout() {
            super.layout()
            cat.frame = bounds
            step()
        }
        func stop() {
            pulse.stop()
            cat.rest()
        }
        func update(_ value: SprintExample) {
            if let owner, owner.ending != value.ending { elapsed = value.ending == .mixed ? 0 : 3.75 }
            owner = value
            sync()
        }
        func sync() {
            if let window, owner?.active == true {
                if !pulse.running {
                    last = -1
                    pulse.start(on: window.screen)
                }
                pulse.follow(window.screen)
            } else {
                pulse.stop()
                step()
            }
        }
        func step() {
            guard let o = owner, bounds.height > 0, bounds.width > 0 else { return }
            let time = ProcessInfo.processInfo.systemUptime
            if last >= 0 && o.active { elapsed += max(0, min(0.083, time - last)) }
            last = time
            let kind: ZoomSettings.Ending =
                o.ending == .mixed ? [.brake, .slide, .bounce][count % 3] : o.ending
            let settings = ZoomPlan(seconds: 4.2 + kind.seconds, ending: kind)
            let run = VerticalRun(
                plan: settings, screen: bounds, lane: bounds.midX, size: bounds.height * 0.44, tempo: 1)
            let sample = run.sample(o.active ? elapsed + 0.57 : 1.08)
            var pose = SCPortrait()
            sc_model_sprint(
                o.model.motionHandle, sample.phase, sample.intensity, sample.yaw, run.size,
                sample.end, sample.endPhase, &pose)
            cat.show(
                o.model, pose, at: CGPoint(x: sample.anchor.x, y: bounds.height - sample.anchor.y),
                outline: !o.model.hasPaleLine, repeatY: sample.repeatY)
            if elapsed + 0.57 > settings.seconds + 0.61 {
                elapsed = -0.57
                count += 1
            }
            pulse.next(after: 1.0 / 60, moving: false)
        }
    }
}

/// The miniature stage exercises the same input path and edge controller
/// as the desktop. It never reads or sends global input.
private struct EdgeExample: NSViewRepresentable {
    let model: CatModel
    let settings: EdgeHabits
    let options: SCOptions
    let active: Bool
    let point: CGPoint?
    let tap: Int

    func makeNSView(context: Context) -> Sample { Sample(frame: .zero) }
    func updateNSView(_ view: Sample, context: Context) { view.update(self) }
    static func dismantleNSView(_ view: Sample, coordinator: ()) { view.stop() }

    final class Sample: NSView {
        private var owner: EdgeExample?
        private let stage = StageView(frame: .zero)
        private let engine = sc_create(111)!
        private var edges = EdgePlay()
        private lazy var pulse = Pulse { [weak self] in self?.step() }
        private var last = -1.0
        private var clock = 0.0
        private var clicked = false
        override init(frame: NSRect) {
            super.init(frame: frame)
            addSubview(stage)
            sc_cursor_mode(engine, 2)
        }
        required init?(coder: NSCoder) { nil }
        deinit { sc_destroy(engine) }
        override func hitTest(_ point: NSPoint) -> NSView? { nil }
        override func layout() {
            super.layout()
            stage.frame = bounds
            step()
        }
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            sync()
        }
        func stop() {
            pulse.stop()
            stage.rest()
        }
        func update(_ next: EdgeExample) {
            if owner?.model !== next.model || owner?.settings != next.settings {
                edges.stop(engine)
                sc_use_model(engine, next.model.motionHandle)
                sc_reset(engine)
                edges = EdgePlay()
                clock = 0
            }
            if let owner, next.tap != owner.tap { clicked = true }
            if next.point == nil && owner?.point != nil { clock = 0 }
            owner = next
            sync()
        }
        private func sync() {
            if let window, owner?.active == true {
                if !pulse.running {
                    last = -1
                    pulse.start(on: window.screen)
                } else {
                    pulse.follow(window.screen)
                }
                pulse.quicken()
            } else {
                pulse.stop()
                step()
            }
        }
        private func step() {
            guard let o = owner, bounds.width > 1, bounds.height > 1 else { return }
            let now = ProcessInfo.processInfo.systemUptime
            if last >= 0 { clock += min(0.06, max(0, now - last)) }
            last = now
            var options = o.options
            options.size = min(122, bounds.height * 0.57)
            options.idleDelay = 55
            let limit = SCDisplay(left: 0, top: 0, width: bounds.width, height: bounds.height)
            var input = SCInput()
            input.now = now
            input.screen = limit
            input.scale = 1
            let duration = 5.9 / o.options.speed + o.settings.wait + 1.9
            let t = clock.truncatingRemainder(dividingBy: 2 * duration)
            let part = t.truncatingRemainder(dividingBy: duration)
            let sign = t < duration ? 1.0 : -1.0
            let k = min(1, max(0, min((part - 0.6) / 0.58, (duration - 0.38 - part) / 0.6)))
            let x = bounds.midX + sign * (bounds.midX - 3) * k * k * (3 - 2 * k)
            let whereTo =
                o.point
                ?? CGPoint(x: o.active && o.settings.enabled ? x : bounds.midX, y: bounds.height * 0.68)
            input.pointer = SCPoint(x: whereTo.x, y: whereTo.y)
            input.pressed = clicked ? 1 : 0
            clicked = false
            var preview = o.settings
            preview.zoom.frequency = .off
            edges.prepare(
                engine, input, options: options, home: limit, displays: [], habits: preview,
                allowed: o.active)
            var frame = sc_step(engine, options, input)
            edges.finish(engine, &frame, now: now, size: options.size)
            var portrait = SCPortrait()
            sc_portrait(engine, &portrait)
            stage.show(
                o.model, portrait, frame, dotted: o.point == nil, now: now, outline: !o.model.hasPaleLine
            ) { p in
                CGPoint(x: p.x, y: self.bounds.height - p.y)
            }
            pulse.next(after: o.point != nil && !edges.animated ? frame.nextTick : 1 / 46.0, moving: false)
        }
    }
}

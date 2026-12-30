import SwiftUI
import AppKit
import ShadowCore

struct MoveDemo {
    // These are the shared SCDragStyle values. A new ID replays the same button.
    static let names = ["Hang on", "Belly slide", "Low tug", "Two paws"]
    static let roll = names.count
    static let dizzy = roll + 1
    let index: Int
    let id = UUID()
}

struct MovePractice: View {
    @ObservedObject var prefs: Preferences
    @ObservedObject var album: CatAlbum
    let panel: Bool
    let running: Bool
    let close: () -> Void
    @Environment(\.look) private var look
    @State private var cue: MoveDemo?
    @State private var playing = -1

    var body: some View {
        VStack(alignment:.leading, spacing:panel ? 10 : 12) {
            HStack {
                Text("Try moves").font(.round(panel ? 21 : 25,.heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                SettingsDone(close:close)
            }
            Text("Drag in the room for a new grip each time. Keep scrolling to build speed, then let go to see the stumble.")
                .font(.round(panel ? 14 : 15,.medium)).foregroundStyle(look.soft)
                .fixedSize(horizontal:false,vertical:true)
            ZStack {
                PlayScenery(scene:prefs.playScene,night:look.dark != prefs.playInverted).equatable()
                    .allowsHitTesting(false)
                MoveCanvas(model:album.model, style:prefs.dotStyle, running:running, cue:cue) { index in
                    if playing != index { playing = index }
                }
            }
            .frame(maxWidth:.infinity,minHeight:140,maxHeight:.infinity)
            .clipShape(RoundedRectangle(cornerRadius:22,style:.continuous))
            .overlay(RoundedRectangle(cornerRadius:22,style:.continuous).strokeBorder(look.ink.opacity(0.1)))
            HStack {
                Text("Play a preview").font(.round(15,.bold))
                Spacer()
                Text(playing < 0 ? "Ready" : playing == MoveDemo.dizzy ? "Dizzy!" : playing == MoveDemo.roll ? "Rolling" : MoveDemo.names[playing])
                    .font(.round(14,.semibold)).foregroundStyle(look.soft)
            }
            if panel {
                VStack(spacing: 7) {
                    controls(0..<3)
                    controls(3..<(MoveDemo.roll+1))
                }
            } else {
                controls(0..<(MoveDemo.roll+1))
            }
        }
        .foregroundStyle(look.ink)
        .padding(.horizontal,panel ? 18 : 28)
        .padding(.top,AppPages.head + 5).padding(.bottom,panel ? AppPages.foot + 10 : 23)
        .frame(maxWidth:960, maxHeight:.infinity)
        .frame(maxWidth:.infinity)
        .frame(height:panel ? AppPages.height(.settings) : nil)
        .onExitCommand(perform:close)
    }

    private func controls(_ range: Range<Int>) -> some View {
        HStack(spacing: 6) {
            ForEach(range, id: \.self) { index in
                let name = index == MoveDemo.roll ? "Fast roll" : MoveDemo.names[index]
                let lit = playing == index || (playing == MoveDemo.dizzy && index == MoveDemo.roll)
                Button(name) { cue = MoveDemo(index:index) }
                    .press(Press(kind:lit ? .strong : .pale,height:36,side:4,size:14,wide:true))
                    .accessibilityLabel("Play " + name)
            }
        }
    }
}

struct MoveCanvas: NSViewRepresentable {
    let model: CatModel
    let style: DotStyle
    let running: Bool
    let cue: MoveDemo?
    let changed: (Int) -> Void
    func makeNSView(context:Context) -> MovePad { MovePad(frame:.zero) }
    func updateNSView(_ view:MovePad,context:Context) { view.configure(self) }
    static func dismantleNSView(_ view:MovePad,coordinator:()) { view.stop() }
}

// This practice room has no desktop lease, global input or sound output.
// Demonstrations supply the same input as a wheel or button in this view.
final class MovePad: NSView {
    private let engine = sc_create(117)!
    private let stage = StageView(frame:.zero)
    private lazy var pulse = Pulse { [weak self] in self?.drawFrame(ProcessInfo.processInfo.systemUptime) }
    private var page: MoveCanvas?
    private var start: Double?
    private var nextDemo: Int?
    private var replay: Int?
    private var pointer: SCPoint?
    private var mouse = MouseSample()
    private var lastTick: Double?
    private var pose = SCPortrait()
    private(set) var playing = -1
    private(set) var frames = 0
    private(set) var grip = 0.0

    override init(frame:NSRect) {
        super.init(frame:frame)
        wantsLayer = true
        clipsToBounds = true
        stage.frame = bounds
        stage.autoresizingMask = [.width,.height]
        stage.followPointer()
        addSubview(stage)
        setAccessibilityElement(true)
        setAccessibilityRole(.group)
        setAccessibilityLabel("Practice dragging and scrolling with your pet")
    }
    required init?(coder:NSCoder) { return nil }
    deinit { sc_destroy(engine) }
    override var mouseDownCanMoveWindow: Bool { false }
    override var isOpaque: Bool { false }
    override func acceptsFirstMouse(for event:NSEvent?) -> Bool { true }
    override func viewDidMoveToWindow() { super.viewDidMoveToWindow(); schedule() }
    override func layout() { super.layout(); if pulse.running { pulse.quicken() } }

    func configure(_ input: MoveCanvas) {
        if page?.model !== input.model {
            sc_use_model(engine,input.model.motionHandle)
            reset()
        }
        if input.cue?.id != page?.cue?.id { nextDemo = input.cue?.index }
        stage.dotStyle = input.style
        page = input
        schedule()
    }
    private func reset() {
        sc_reset(engine)
        mouse = MouseSample()
        start = nil; lastTick = nil; pointer = nil; replay = nil; nextDemo = nil
        grip = 0
    }
    private func schedule() {
        guard let window, page?.running == true else { stopFrames(); return }
        if !pulse.running { pulse.start(on:window.screen ?? NSScreen.main) }
        pulse.quicken()
    }
    private func stopFrames() { pulse.stop(); reset(); stage.clear() }
    func stop() { stopFrames(); stage.rest(); page = nil }

    private func respond(_ event:NSEvent) {
        guard page?.running == true else { return }
        if replay != nil || nextDemo != nil { reset() }
        let p = convert(event.locationInWindow,from:nil)
        pointer = SCPoint(x:min(bounds.width,max(0,p.x)),y:min(bounds.height,max(0,bounds.height-p.y)))
        mouse.note(event)
        pulse.quicken()
    }
    override func mouseDown(with event:NSEvent) { respond(event) }
    override func mouseDragged(with event:NSEvent) { respond(event) }
    override func mouseUp(with event:NSEvent) { respond(event) }
    override func scrollWheel(with event:NSEvent) { respond(event) }

    func drawFrame(_ now:Double) {
        guard let page, page.running, bounds.width>40, bounds.height>40 else { return }
        if let index = nextDemo {
            reset()
            start = now
            replay = index
            if index != MoveDemo.roll { sc_drag_start_at(engine,Int32(index)) }
        }
        let w = bounds.width, h = bounds.height
        let size = max(50,min(137,w*0.27,h*0.47))
        let floor = h*0.725
        let center = SCPoint(x:w*0.5,y:floor)
        let d = SCDisplay(left:0,top:0,width:w,height:h)
        let dt = min(0.08,max(0,now-(lastTick ?? now)))
        lastTick = now
        var input = mouse.take(now:now,pointer:pointer ?? center,screen:d,scale:1)
        if let index = replay, let start {
            let time = now-start
            if index == MoveDemo.roll {
                input.pointer = center
                if time >= 0.38 && time < 3.58 { input.scroll = 1080*dt }
                if time > 7 { replay = nil; self.start = nil }
            } else {
                let t = min(1,max(0,(time-0.34)/2.35))
                let ease = t*t*(3-2*t)
                // The hanging pet needs room for both feet below the cursor.
                let height = index == Int(SCDragHangOn.rawValue) ? h * 0.55 : floor
                input.pointer = SCPoint(x:w*(0.5-0.26*cos(2*Double.pi*ease)),y:height-h*0.17*sin(Double.pi*t))
                input.held = time>=0.24 && time<2.86 ? 1 : 0
                pointer = input.pointer
                if time > 3.35 { replay = nil; self.start = nil }
            }
        }
        var options = sc_defaults()
        options.size = size
        options.idleDelay = 9
        sc_retarget(engine,2,size)
        let frame = sc_step(engine,options,input)
        sc_portrait(engine,&pose)
        frames += 1
        grip = frame.grasp
        let style = Int(sc_drag_style(engine))
        let action = style >= 0 ? style : frame.clip == Clip.roll.rawValue ? MoveDemo.roll :
            pose.markCount >= 4 && frame.clip == Clip.idle.rawValue ? MoveDemo.dizzy : -1
        if action != playing {
            playing = action
            DispatchQueue.main.async { [weak self] in
                if let self, self.playing == action { self.page?.changed(action) }
            }
        }
        stage.show(page.model,pose,frame,dotted:input.held != 0,speaks:false,now:now,
                   outline:!page.model.hasPaleLine,clicked:input.pressed != 0,
                   place:{CGPoint(x:$0.x,y:h-$0.y)})
        let active = replay != nil || input.held != 0 || input.scroll != 0
        if pulse.running { pulse.next(after:active ? 0 : frame.nextTick,moving:active || frame.velocity>8) }
    }
}

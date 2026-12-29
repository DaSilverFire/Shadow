import AppKit
import ShadowCore
import SwiftUI

enum DrawingMode: String, CaseIterable {
    case auto = "Auto", brush = "Brush", pencil = "Pencil", off = "Off"

    var summary: String {
        switch self {
        case .auto: return "Match the brush or pencil"
        case .brush: return "Carry a paintbrush"
        case .pencil: return "Carry a pencil"
        case .off: return "Off in drawing apps"
        }
    }

    func tool(automatic: Int32, clip: Int32) -> Int32 {
        switch Clip(rawValue: clip) {
        case .idle, .walk, .run, .sit, .left, .right, .both, .rise, .lower, .listen,
             .tiptoe, .trot, .canter, .quick, .tail, .perk, .duck, .groove, .wonder:
            switch self {
            case .auto: return automatic == 1 || automatic == 2 ? automatic : 0
            case .brush: return Int32(SCArtBrush.rawValue)
            case .pencil: return Int32(SCArtPencil.rawValue)
            case .off: return 0
            }
        default: return 0
        }
    }
}

/// Strokes stay in this view and are discarded when the pad closes.
struct PracticePaper {
    // Keep the full paper as the render target. A held brush can extend
    // beyond the body's square as the muzzle turns toward either corner.
    static func camera(in size: CGSize) -> CGRect {
        let side = min(size.height * 0.96, size.width * 0.59)
        return CGRect(x: size.width - 1.16 * side, y: (size.height - side) * 0.5,
                      width: side, height: side)
    }

    static let angles = [-0.24, 0.21, 0.66, -0.78, -0.33, 0.12, 0.57]

    struct Mark {
        var start: CGPoint
        var points: [CGPoint] = []
        let brush: Bool
    }
    private(set) var lines = [Mark]()
    private(set) var drawing = false
    mutating func drag(_ point: CGPoint, in size: CGSize, brush: Bool) {
        guard size.width > 0, size.height > 0, point.x.isFinite, point.y.isFinite else { return }
        let q = CGPoint(x: min(1,max(0,point.x/size.width)), y: min(1,max(0,point.y/size.height)))
        if !drawing {
            if lines.count == 48 { lines.removeFirst() }
            lines.append(Mark(start: q, brush: brush))
            drawing = true
        }
        let i = lines.count-1
        let last = lines[i].points.last ?? lines[i].start
        if lines[i].points.count < 1400 && hypot((q.x-last.x)*size.width,(q.y-last.y)*size.height) > 0.8 {
            lines[i].points.append(q)
        }
    }
    mutating func end() { drawing = false }
    mutating func undo() { end(); _ = lines.popLast() }
}

struct DrawingStudio: View {
    @ObservedObject var prefs: Preferences
    @ObservedObject var album: CatAlbum
    let panel: Bool
    let running: Bool
    let close: () -> Void
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var brush = true
    @State private var page = PracticePaper()
    @State private var turn = 0

    private var tip: String {
        if album.model.imported != nil { return "Choose a built-in body so the tool can fit your pet’s mouth." }
        switch prefs.drawingMode {
        case .auto:
            return "Uses the selected tool when the app shares it. Otherwise your pet carries the app’s default brush or pencil."
        case .brush, .pencil:
            return "Your pet keeps the same tool while you draw. The app’s own pointer stays in control."
        case .off:
            return "Drawing apps follow your usual desktop settings. You can still sketch here."
        }
    }

    var body: some View {
        VStack(spacing: panel ? 10 : 18) {
            HStack {
                Text("Drawing tools").font(.round(panel ? 20 : 25, .heavy)).accessibilityAddTraits(.isHeader)
                Spacer()
                SettingsDone(close: close, side: 15)
            }
            if panel {
                modes
                sample.frame(maxHeight: .infinity)
                controls
            } else {
                HStack(spacing: 20) {
                    sample
                    VStack(alignment: .leading, spacing: 16) {
                        Text("In drawing apps").font(.round(20,.heavy))
                        modes
                        controls
                    }
                    .padding(20)
                    .frame(width: 337)
                    .background(look.card, in: RoundedRectangle(cornerRadius: 24))
                    .environment(\.look, look.onCard)
                }
            }
        }
        .foregroundStyle(look.ink)
        .padding(.horizontal, panel ? 18 : 28).frame(maxWidth: 944)
        .padding(.top, AppPages.head+5).padding(.bottom, panel ? AppPages.foot+9 : 26)
        .frame(maxWidth: .infinity,maxHeight: .infinity)
        .frame(height: panel ? AppPages.height(.settings) : nil)
        .onExitCommand(perform: close)
    }

    private var modes: some View {
        PetSegments(title: "Tool in drawing apps", items: DrawingMode.allCases,
                    selection: $prefs.drawingMode, label: \.rawValue, height: 32)
            .onChange(of: prefs.drawingMode) { _, mode in
                if mode == .pencil || mode == .brush { brush = mode == .brush }
            }
            .onAppear { brush = prefs.drawingMode != .pencil }
    }

    private var controls: some View {
        VStack(alignment: .leading, spacing: panel ? 8 : 14) {
            Text(tip).font(.round(panel ? 13 : 14, .medium)).foregroundStyle(look.soft)
                .fixedSize(horizontal: false, vertical: true)
            if !panel {
                Divider()
                Text("Try it here").font(.round(16, .bold))
                Text("Draw on the pad. In Auto, switch between the brush and pencil to try both. Your sketch clears when you leave.")
                    .font(.round(14, .medium)).foregroundStyle(look.soft).fixedSize(horizontal:false, vertical:true)
            }
            appMenu
        }
    }

    private var appMenu: some View {
        Menu {
            Text("Pixelmator, Krita, Photoshop and more")
            Divider()
            Button("Add drawing app…") {
                for app in FollowPicker.choose(message: "Choose apps where your pet should carry a drawing tool.")
                where !ArtToolWatch.recognizes(app.id) {
                    prefs.extraDrawingApps[app.id] = app.name
                }
            }
            if !prefs.extraDrawingApps.isEmpty {
                Section("Remove an added app") {
                    ForEach(prefs.extraDrawingApps.keys.sorted(), id: \.self) { id in
                        Button(prefs.extraDrawingApps[id] ?? id) { prefs.extraDrawingApps.removeValue(forKey:id) }
                    }
                }
            }
        } label: {
            Label(prefs.extraDrawingApps.isEmpty ? "Drawing apps" : "Drawing apps +\(prefs.extraDrawingApps.count)",
                  systemImage:"paintpalette.fill")
                .font(.round(14,.bold))
        }
        .menuStyle(.borderlessButton).padding(.horizontal,14).frame(height:35)
        .background(look.pale, in: Capsule())
        .help("Extra apps use a paintbrush in Auto. Shadow never inspects their toolbars.")
    }

    private var sample: some View {
        VStack(spacing: 0) {
            GeometryReader { g in
                let size = g.size
                ZStack {
                    paper
                    StudioPreview(model: album.model, clip: .idle, yaw: PracticePaper.angles[turn], speed:prefs.activeSpeed,
                                  play: running && !reduced,
                                  artTool:prefs.drawingMode.tool(automatic:brush ? 1 : 2, clip: Clip.idle.rawValue))
                        .frame(width: size.width, height: size.height)
                        .allowsHitTesting(false)
                }
                .contentShape(Rectangle())
                .gesture(DragGesture(minimumDistance: 0)
                    .onChanged { page.drag($0.location,in:size,brush:brush) }
                    .onEnded { _ in page.end() })
            }
            HStack(spacing: 8) {
                toolButton(true)
                toolButton(false)
                Spacer(minLength: 3)
                Button { turn = (turn + 1) % PracticePaper.angles.count } label: { Image(systemName:"rotate.3d") }
                    .press(.disc(32,size:14)).accessibilityLabel("Turn pet")
                Button { page.undo() } label: { Image(systemName:"arrow.uturn.backward") }
                    .press(.disc(32,size:14)).disabled(page.lines.isEmpty).accessibilityLabel("Undo stroke")
                Button { page = PracticePaper() } label: { Image(systemName:"trash") }
                    .press(.disc(32,size:14)).disabled(page.lines.isEmpty).accessibilityLabel("Clear drawing")
            }
            .padding(.horizontal, panel ? 10 : 14).padding(.vertical, panel ? 8 : 12)
            .background(look.card)
        }
        .clipShape(RoundedRectangle(cornerRadius:22))
    }

    private func toolButton(_ pickBrush: Bool) -> some View {
        Button { brush = pickBrush } label: {
            Label(pickBrush ? "Brush" : "Pencil", systemImage: pickBrush ? "paintbrush.fill" : "pencil")
                .lineLimit(1).minimumScaleFactor(0.8)
        }
        .press(Press(kind: brush == pickBrush ? .strong : .pale, height: 32, side: 10, size: 13))
        .accessibilityAddTraits(brush == pickBrush ? .isSelected : [])
    }

    private var paper: some View {
        Canvas { context, size in
            let ink = Color(red:0.19,green:0.20,blue:0.28)
            let mint = Color(red:0.07,green:0.58,blue:0.58)
            for y in stride(from: 13.0, to: size.height, by: 16.0) {
                for x in stride(from: 13.0, to: size.width, by: 16.0) {
                    context.fill(Path(ellipseIn:CGRect(x:x,y:y,width:1.9,height:1.9)),with:.color(ink.opacity(0.13)))
                }
            }
            if page.lines.isEmpty {
                context.draw(Text("Draw here").font(.round(panel ? 15 : 19,.bold)).foregroundColor(ink.opacity(0.59)),
                             at: CGPoint(x:size.width*0.20,y:size.height*0.48))
            }
            func live(_ p: CGPoint) -> CGPoint { CGPoint(x:p.x*size.width,y:p.y*size.height) }
            for mark in page.lines {
                let start = live(mark.start)
                var path = Path()
                path.move(to:start)
                path.addLine(to:CGPoint(x:start.x+0.01,y:start.y))
                for point in mark.points { path.addLine(to:live(point)) }
                context.stroke(path,with:.color(mark.brush ? mint.opacity(0.86) : ink),
                               style:StrokeStyle(lineWidth:mark.brush ? 8 : 2.2,lineCap:.round,lineJoin:.round))
            }
        }
        .background(Color(red:1,green:0.963,blue:0.875))
        .accessibilityLabel("Practice pad")
    }
}

import AppKit
import ShadowCore

// Short silent films of Shadow, by the app's own engine and renderer. The mouse is only a
// path in here, the fingers are pretend ones, and nothing is shown on screen. Writes raw BGRA
// pictures for ffmpeg:
//   film <cat file> <turns|falls|gestures|sleep>
// `script/film.sh` makes the ones that are in Docs.
let arguments = CommandLine.arguments
let scenes = ["turns", "falls", "gestures", "sleep"]
guard arguments.count == 3, scenes.contains(arguments[2]), let model = CatModel(url: URL(fileURLWithPath: arguments[1])),
    let studio = CatRenderer.shared
else {
    FileHandle.standardError.write(Data("film <cat file> <\(scenes.joined(separator: "|"))>\n".utf8))
    exit(2)
}
let size = CGSize(width: 672, height: 428)
let k = 2.0
let middle = SCPoint(x: 316, y: 268)
let screen = SCDisplay(left: 0, top: 0, width: size.width, height: size.height)
func step(_ engine: OpaquePointer, _ t: Double, _ mouse: SCPoint) -> SCOutput {
    sc_step(
        engine, sc_defaults(),
        SCInput(
            now: 1 + t, pointer: mouse, screen: screen, scale: 1, held: 0, pressed: 0, scroll: 0, hold: 0, trail: nil,
            trailCount: 0))
}
func cat(_ seed: UInt64) -> OpaquePointer {
    let engine = sc_create(seed)!
    sc_use_model(engine, model.handle)
    sc_cursor_mode(engine, 2)
    return engine
}

// ---- Pretend fingers ----------------------------------------------------------------
typealias Hand = [SCPoint] // millimetres on a pad of 125 by 77
let pad = CGSize(width: 125, height: 77)
func opened(_ p: Hand, _ by: Double, _ turn: Double = 0) -> Hand {
    let x = p.map(\.x).reduce(0, +) / Double(p.count), y = p.map(\.y).reduce(0, +) / Double(p.count)
    return p.map {
        let dx = ($0.x - x) * by, dy = ($0.y - y) * by
        return SCPoint(x: x + dx * cos(turn) - dy * sin(turn), y: y + dx * sin(turn) + dy * cos(turn))
    }
}
func moved(_ p: Hand, _ x: Double, _ y: Double) -> Hand { p.map { SCPoint(x: $0.x + x, y: $0.y + y) } }
func ease(_ u: Double) -> Double {
    let v = min(1, max(0, u))
    return v * v * (3 - 2 * v)
}
let two: Hand = [SCPoint(x: 55, y: 44), SCPoint(x: 71, y: 34)]
let three: Hand = [SCPoint(x: 44, y: 42), SCPoint(x: 60, y: 35), SCPoint(x: 77, y: 39)]
let four: Hand = [SCPoint(x: 45, y: 62), SCPoint(x: 47, y: 33), SCPoint(x: 62, y: 26), SCPoint(x: 78, y: 32)]
/// What they do, for how long, and how much time he gets for it.
let gestures: [(seconds: Double, down: Double, hand: (Double) -> Hand)] = [
    (3.0, 1.1, { opened(two, 1 + 1.5 * ease($0 / 0.6)) }),
    (2.8, 1.1, { opened(two, 2.4 - 1.4 * ease($0 / 0.6)) }),
    (3.6, 1.9, { opened(two, 1.9, 1.5 * sin($0 * .pi / 1.9 * 1.5)) }),
    (2.5, 0.25, { moved(three, -36 * ease($0 / 0.27), 0) }),
    (2.5, 0.25, { moved(three, 36 * ease($0 / 0.27), 0) }),
    (2.8, 1.0, { moved(three, 0, -26 * ease($0 / 0.45)) }),
    (3.3, 1.0, { moved(three, 0, 26 * ease($0 / 0.45)) }),
    (2.7, 0.9, { opened(four, 1 - 0.55 * ease($0 / 0.5)) }),
    (2.8, 1.0, { opened(four, 0.5 + 0.6 * ease($0 / 0.5)) }),
    (2.6, 0.30, { $0 < 0.09 || $0 > 0.21 ? two : [] }),
    (3.0, 0.09, { _ in three }),
]
func hand(_ t: Double) -> Hand {
    var t = t - 0.8
    for g in gestures {
        if t < g.seconds { return t >= 0 && t < g.down ? g.hand(t) : [] }
        t -= g.seconds
    }
    return []
}

/// Where the mouse is at some moment, how long the film runs, and what is asked of him.
struct Script {
    var seconds: Double
    var skip = 0.0
    var mouse: (Double) -> SCPoint = { _ in middle }
    var ask: [(at: Double, what: SCClip)] = []
}
let script: Script
var engine = cat(304)
switch arguments[2] {
case "turns":
    // Ease into a figure of eight, then back along the same curve.
    script = Script(
        seconds: 6.5,
        mouse: { t in
            let a = 7.9 * pow(sin(min(1, max(0, (t - 0.25) / 5.33)) * .pi), 2)
            return SCPoint(x: 336 - 167 * sin(a), y: 257 + 58 * sin(2 * a))
        })
case "falls":
    // All but the first can be asked for by name. Find a cat who would begin with that one.
    for seed in 1..<200 {
        let trial = cat(UInt64(seed))
        for i in 0..<20 { _ = step(trial, Double(i) / 60, middle) }
        sc_request(trial, Int32(SCSpin.rawValue))
        let f = (20..<30).map { step(trial, Double($0) / 60, middle) }.last!
        sc_destroy(trial)
        if f.clip == Int32(SCSpin.rawValue) {
            engine = cat(UInt64(seed))
            break
        }
    }
    let falls = [SCSpin, SCTrip, SCTeeter, SCCoin, SCCopter, SCTimber]
    script = Script(seconds: 26.4, ask: falls.enumerated().map { (0.5 + 4.35 * Double($0.offset), $0.element) })
case "gestures": script = Script(seconds: 0.8 + gestures.map(\.seconds).reduce(0, +))
default: script = Script(seconds: 9.6, skip: 1.2)
}

// ---- One picture after the other ------------------------------------------------------
let fingers = sc_fingers_create()!
let marks = PointerMark(frame: NSRect(origin: .zero, size: size))
let dot = PointerDot(frame: NSRect(origin: .zero, size: size))
let wide = Int(size.width * k), high = Int(size.height * k)
guard let canvas = studio.canvas(wide: wide, high: high),
    let page = CGContext(
        data: nil, width: wide, height: high, bitsPerComponent: 8, bytesPerRow: wide * 4,
        space: CGColorSpace(name: CGColorSpace.sRGB)!,
        bitmapInfo: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue)
else { exit(1) }
/// The pad, small, in the corner, with the fingers on it.
func drawPad(_ hand: Hand) {
    let scale = 1.05, area = CGRect(x: size.width - pad.width * scale - 22, y: 22, width: pad.width * scale, height: pad.height * scale)
    page.setFillColor(CGColor(srgbRed: 0.90, green: 0.885, blue: 0.85, alpha: 1))
    page.addPath(CGPath(roundedRect: area, cornerWidth: 10, cornerHeight: 10, transform: nil))
    page.fillPath()
    page.setFillColor(CGColor(srgbRed: 0.89, green: 0.62, blue: 0.16, alpha: 0.92))
    for f in hand {
        page.fillEllipse(in: CGRect(x: area.minX + f.x * scale - 6.5, y: area.maxY - f.y * scale - 6.5, width: 13, height: 13))
    }
}
var asked = 0
for i in 0..<Int(script.seconds * 60) {
    let t = Double(i) / 60
    if asked < script.ask.count, t >= script.ask[asked].at {
        sc_request(engine, Int32(script.ask[asked].what.rawValue))
        asked += 1
    }
    if arguments[2] == "gestures" {
        for half in [0.5, 0] {
            let down = hand(t - half / 60).enumerated().map { SCFinger(id: Int32($0.offset), x: $0.element.x, y: $0.element.y) }
            sc_fingers_frame(fingers, 1 + t - half / 60, down, Int32(down.count))
        }
        sc_gesture(engine, sc_fingers_read(fingers))
    }
    let f = step(engine, t, script.mouse(t))
    if t < script.skip { continue }
    var portrait = SCPortrait()
    sc_portrait(engine, &portrait)
    let place = { (p: SCPoint) in CGPoint(x: p.x, y: size.height - p.y) }
    marks.update(f, place: place)
    dot.show(at: place(f.hotspot), away: f.marker)
    guard
        studio.draw(
            model, portrait, on: canvas, root: CGPoint(x: f.anchor.x * k, y: f.anchor.y * k), pixels: k),
        let cat = CatRenderer.image(canvas)
    else { exit(1) }
    page.setFillColor(CGColor(srgbRed: 0.965, green: 0.955, blue: 0.93, alpha: 1))
    page.fill(CGRect(x: 0, y: 0, width: wide, height: high))
    page.saveGState()
    page.scaleBy(x: k, y: k)
    if arguments[2] == "gestures" { drawPad(hand(t)) }
    marks.layer?.render(in: page)
    page.draw(cat, in: CGRect(origin: .zero, size: size))
    dot.layer?.render(in: page)
    page.restoreGState()
    FileHandle.standardOutput.write(Data(bytes: page.data!, count: wide * high * 4))
}

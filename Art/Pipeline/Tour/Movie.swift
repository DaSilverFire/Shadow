import AppKit
import ShadowCore

@testable import ShadowMac

enum Chapter: String, CaseIterable {
    case hello, desktop, waiting, friends, tricks, outfit, play, importPet, pointer, dash, goodnight
    var seconds: Int {
        switch self {
        case .hello: return 4
        case .desktop: return 12
        case .waiting, .tricks, .outfit, .play, .dash, .goodnight: return 6
        case .friends, .pointer: return 8
        case .importPet: return 10
        }
    }
}

@MainActor final class Scene {
    let b: Board, cast: Players
    lazy var desktop = DeskTake(cast)
    lazy var fetch = FetchTake(cast)
    lazy var wait = LoadingTake(cast.pet("Shadow"))
    lazy var snooze = Bedtime(cast)
    lazy var zoom = VerticalRun(
        plan: ZoomPlan(seconds: 5.73, ending: .bounce),
        screen: b.full, lane: 246, size: 239, tempo: 1)
    var tick = -1
    init(_ path: URL, _ board: Board) {
        cast = Players(path)
        b = board
    }
    func frame(_ shot: Chapter, _ n: Int) {
        let t = Double(n) / 60
        switch shot {
        case .hello: welcome(t)
        case .desktop:
            desktop.seek(n)
            desktop.paint(b, cast, t)
        case .waiting: loading(t, n)
        case .friends: roster(t)
        case .tricks: mischief(t)
        case .outfit: studio(t)
        case .play: room(t, n)
        case .importPet: create(t)
        case .pointer: settings(t)
        case .dash: menu(t)
        case .goodnight: snooze.paint(b, cast, t)
        }
        // Open and close the two large changes of setting on a moving dot.
        @MainActor func iris(_ center: CGPoint, _ amount: Double, _ tint: Hex, _ opening: Bool) {
            guard amount > 0 else { return }
            let d = 1676 * pow(amount, 1.6)
            if !opening {
                b.disc(center.x, center.y, d + 16, milk)
                b.disc(center.x, center.y, d, tint)
            } else {
                let mask = CGMutablePath()
                mask.addRect(b.full)
                mask.addEllipse(in: CGRect(x: center.x - d, y: center.y - d, width: d * 2, height: d * 2))
                b.c.addPath(mask)
                b.c.setFillColor(color(tint))
                b.c.fillPath(using: .evenOdd)
                b.ring(center.x, center.y, d, 16, milk)
            }
        }
        switch shot {
        case .hello: iris(point(986, 432), ease(t, 3.69, 4.0), gold, false)
        case .desktop:
            if t < 0.28 { iris(point(1230, 684), ease(t, -0.012, 0.28), gold, true) }
        case .play: iris(point(583, 515), ease(t, 5.69, 6), 0x242033, false)
        case .importPet:
            if t < 0.27 { iris(point(1094, 546), ease(t, -0.012, 0.27), 0x242033, true) }
        default: break
        }
    }
}

/// The same scenes supply the final film and its proofs. Never ask for screen
/// recording. Feed ffmpeg complete, uncompressed, opaque frames on stdout.
@main @MainActor enum Tour {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let args = CommandLine.arguments
        if args.count == 2 && args[1] == "list" {
            for shot in Chapter.allCases { print(shot.rawValue, shot.seconds) }
            return
        }
        let path = URL(fileURLWithPath: args[2])
        if args[1] == "playroom" || args[1] == "playroom-proof" {
            try Playroom.export(path, proof: args[1] == "playroom-proof")
            return
        }
        if args[1] == "sounds" {
            try Foley.export(path)
            return
        }
        if args[1] == "wheel" || args[1] == "wheel-proof" {
            try WheelDemo.paint(path, proof: args[1] == "wheel-proof")
            return
        }
        if args[1] == "slime" || args[1] == "slime-proof" {
            try SlowMotion.paint(path, proof: args[1] == "slime-proof")
            return
        }
        if args[1] == "pages" {
            try FilmPage.capture(path, URL(fileURLWithPath: "Art/Creator/Acorn.glb"), block: args[3])
            return
        }
        let proof = args[1] == "proof"
        let choices = args[3] == "all" ? Chapter.allCases : [Chapter(rawValue: args[3])!]
        let b = Board(proof ? 1152 : 1920, proof ? 648 : 1080)
        for shot in choices {
            let here = Scene(path, b)
            let total = shot.seconds * 60
            let selected: [Int]
            if proof {
                let dest = URL(fileURLWithPath: args[4])
                try FileManager.default.createDirectory(at: dest, withIntermediateDirectories: true)
                if args.count > 5 {
                    selected = args.dropFirst(5).compactMap(Int.init).sorted()
                } else {
                    selected = Array(stride(from: 2, to: total, by: 24)) + [total - 1]
                }
            } else {
                selected = Array(0..<total)
            }
            for n in selected {
                try autoreleasepool {
                    here.frame(shot, n)
                    if proof {
                        let name = "\(shot.rawValue)-\(String(format:"%03d",n)).png"
                        try b.save(URL(fileURLWithPath: args[4]).appendingPathComponent(name))
                    } else {
                        try FileHandle.standardOutput.write(contentsOf: b.buffer())
                    }
                }
            }
        }
    }
}

struct Cue {
    let hit: Double
    let point: CGPoint
    let duration: Double
    let arc: Double
    init(_ at: Double, _ p: CGPoint, _ span: Double = 0.54, _ lift: Double = 15) {
        hit = at
        point = p
        duration = span
        arc = lift
    }
}

extension Board {
    func follow(_ t: Double, from start: CGPoint, to track: [Cue], size: Double = 6.4, hue: Hex = gold) {
        var p = start
        var tap = 0.0
        for cue in track {
            if t < cue.hit - cue.duration { break }
            p = move(p, cue.point, ease(t, cue.hit - cue.duration, cue.hit), arc: cue.arc)
            tap = max(tap, kick(t, cue.hit - 0.09, cue.hit, cue.hit + 0.20))
        }
        cursor(p, size, tap, hue)
    }
    func sparks(_ x: Double, _ y: Double, _ t: Double, _ r: Double, _ hue: Hex, _ drift: Double = 0) {
        shine(x, y + 6 * sin(2 * t), r * (0.86 + 0.14 * sin(3.7 * t)), hue, drift + 0.06 * cos(2 * t))
        shine(x + r * 0.94, y - r * 0.91 + 5 * cos(1.7 * t), r * (0.39 + 0.12 * cos(3 * t)), hue, drift)
    }
    func bloom(_ x: Double, _ y: Double, _ radius: Double, _ hue: Hex, _ alpha: Double) {
        let spot = point(x, y)
        let g = CGGradient(
            colorsSpace: Self.srgb, colors: [color(hue, alpha), color(hue, 0)] as CFArray, locations: nil)!
        c.drawRadialGradient(
            g, startCenter: spot, startRadius: 0, endCenter: spot, endRadius: radius, options: [])
    }
    func rays(_ p: CGPoint, _ amount: Double, _ hue: Hex, _ scale: Double = 1) {
        guard amount > 0 && amount < 1 else { return }
        let inner = scale * (24 + 58 * amount)
        let outer = inner + scale * 26 * sin(.pi * amount)
        for i in 0..<8 {
            let a = Double(i) * Double.pi * 0.25 + amount * 0.29
            line(
                [
                    point(p.x + inner * cos(a), p.y + inner * sin(a)),
                    point(p.x + outer * cos(a), p.y + outer * sin(a)),
                ],
                max(0.3, scale * 8 * (1 - amount)), hue, 1 - amount * amount)
        }
    }
    func sun(_ p: CGPoint, _ r: Double, _ t: Double, _ hue: Hex, _ from: Double = 0) {
        let a = t * 0.041 + from
        disc(p.x, p.y, r, hue, 0.5)
        disc(p.x, p.y, r * 0.893, hue, 0.6)
        let k = 0.06 * sin(2 * t)
        for i in 0..<14 {
            let angle = a + Double(i) * Double.pi / 7
            let l = r * (1.035 + k * 0.13)
            let d = l + r * (0.037 + 0.022 * sin(Double(i) * 2.7 + 2.6 * t))
            line(
                [
                    point(p.x + l * cos(angle), p.y + l * sin(angle)),
                    point(p.x + d * cos(angle), p.y + d * sin(angle)),
                ], 7, hue, 0.78)
        }
    }
}

#if SHADOW_AUDIT
    import Foundation
    import ShadowCore

    /// Pretend fingers on a pretend trackpad, for test builds: the same reports the library would
    /// make, 120 times a second, from the first touch to the last.
    final class TouchRehearsal {
        typealias Hand = [SIMD2<Double>] // in parts of the pad, from its lower left corner
        private static let glass = UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1)
        private static var running: TouchRehearsal?
        private static let two: Hand = [[0.46, 0.45], [0.59, 0.56]]
        private static let three: Hand = [[0.35, 0.48], [0.48, 0.56], [0.62, 0.52]]
        private static let claw: Hand = [[0.37, 0.19], [0.38, 0.56], [0.50, 0.64], [0.62, 0.57]]
        private let scene: String
        private let began = ProcessInfo.processInfo.systemUptime
        private var timer: DispatchSourceTimer?

        static func play(_ scene: String) { running = TouchRehearsal(scene) }
        private init(_ scene: String) {
            self.scene = scene
            let timer = DispatchSource.makeTimerSource(queue: DispatchQueue(label: "Shadow.rehearsal", qos: .userInteractive))
            timer.schedule(deadline: .now(), repeating: 1.0 / 120, leeway: .microseconds(300))
            timer.setEventHandler { [weak self] in self?.report() }
            timer.resume()
            self.timer = timer
        }
        private func report() {
            let now = ProcessInfo.processInfo.systemUptime, s = now - began
            let hand = Self.hand(scene, s)
            var data = Data(count: max(1, hand.count) * TouchPad.Layout.stride)
            data.withUnsafeMutableBytes { raw in
                for (i, p) in hand.enumerated() {
                    let at = i * TouchPad.Layout.stride
                    raw.storeBytes(of: Int32(i + 1), toByteOffset: at + TouchPad.Layout.number, as: Int32.self)
                    raw.storeBytes(of: 5, toByteOffset: at + TouchPad.Layout.state, as: Int32.self)
                    raw.storeBytes(of: Float(p.x), toByteOffset: at + TouchPad.Layout.x, as: Float.self)
                    raw.storeBytes(of: Float(p.y), toByteOffset: at + TouchPad.Layout.y, as: Float.self)
                }
            }
            data.withUnsafeBytes { TouchPad.take(Self.glass, $0.baseAddress!, hand.count, at: now) }
            if s > 2.2 { timer?.cancel() }
        }
        private static func opened(_ p: Hand, _ by: Double, _ turn: Double = 0) -> Hand {
            let m = p.reduce(.zero, +) / Double(p.count), shape = SIMD2(1, 0.615) // of the pad
            return p.map {
                let d = ($0 - m) * shape * by
                return m + SIMD2(d.x * cos(turn) + d.y * sin(turn), d.y * cos(turn) - d.x * sin(turn)) / shape
            }
        }
        private static func ease(_ u: Double) -> Double {
            let v = min(1, max(0, u))
            return v * v * (3 - 2 * v)
        }
        private static func hand(_ scene: String, _ s: Double) -> Hand {
            func by(_ x: Double, _ y: Double) -> Hand { three.map { $0 + SIMD2(x, y) } }
            switch scene {
            case "open": return s < 0.9 ? opened(two, 1 + 1.6 * ease(s / 0.45)) : []
            case "shut": return s < 0.9 ? opened(two, 2.6 - 1.6 * ease(s / 0.45)) : []
            case "twist": return s < 1.0 ? opened(two, 2, 1.6 * ease(s / 0.7)) : []
            case "left": return s < 0.24 ? by(-0.33 * ease(s / 0.26), 0) : []
            case "right": return s < 0.24 ? by(0.33 * ease(s / 0.26), 0) : []
            case "up": return s < 0.8 ? by(0, 0.40 * ease(s / 0.35)) : []
            case "down": return s < 0.8 ? by(0, -0.40 * ease(s / 0.35)) : []
            case "gather": return s < 0.7 ? opened(claw, 1 - 0.55 * ease(s / 0.4)) : []
            case "scatter": return s < 0.8 ? opened(claw, 0.5 + 0.65 * ease(s / 0.4)) : []
            case "double": return s < 0.07 || (s > 0.2 && s < 0.27) ? two : []
            case "triple": return s < 0.08 ? three : []
            default: return []
            }
        }
    }
#endif

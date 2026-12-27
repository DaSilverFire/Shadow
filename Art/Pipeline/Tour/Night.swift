import AppKit
import ShadowCore

@testable import ShadowMac

/// Follow the sleeping head and upper lip exactly as Reel does on the Mac.
@MainActor final class Bedtime {
    let pet: CatModel
    let motion: DreamMotion
    let lip: DreamLip
    let yaw = -0.21
    init(_ cast: Players) {
        let m = cast.pet("Shadow")
        pet = m
        lip = DreamLip(m)!
        let base = m.portrait(.sleep, phase: 0, yaw: yaw, size: 108)
        let root = point(180, 85)
        let at = point(root.x + base.head.x, root.y - base.head.y)
        let layout = DreamLayout(
            head: at, root: root, tile: base.span * 4.76,
            bounds: CGRect(x: 0, y: 0, width: 380, height: 280))!
        motion = DreamMotion(kind: .fish, layout: layout, duration: 6.8)
    }
    func paint(_ b: Board, _ cast: Players, _ t: Double) {
        b.landscape(t + 6, dark: true)
        let foot = point(1376, 716)
        let size = 582 + 4.8 * t
        let f = clamp((t - 0.68) / motion.duration)
        let phase = t / Clip.sleep.seconds
        var p = pet.portrait(.sleep, phase: phase - floor(phase), yaw: yaw, size: 108)
        let scale = size * 1.54 / (4.76 * p.span)
        b.bloom(1361, 595, 545, 0xc5afff, 0.32)
        b.sparks(258, 278, t, 28, gold)
        b.sparks(873, 600, t + 2, 18, milk)
        b.layer(ease(t, 0.11, 0.69)) {
            b.label("Shadow", 213, 491 + 20 * fade(t, 0, 0.79), 186, gold, weight: .heavy, maxWidth: 660)
        }
        let a = ease(t, 0.64, 1.11)
        b.layer(a) {
            b.label("Sweet dreams.", 223, 575 + 19 * (1 - a), 62, milk, weight: .semibold)
        }
        let alpha = motion.snores(f)
        withUnsafeMutableBytes(of: &p.marks) { bytes in
            let marks = bytes.bindMemory(to: SCMark.self)
            for i in marks.indices { marks[i].alpha *= alpha }
        }
        cast.render(b, pet, p, at: foot, size: size, line: true)
        guard f > 0 else { return }
        let mouth = lip.position(p)
        let head = point(p.head.x, -p.head.y)
        for (j, piece) in motion.parts.enumerated() {
            let state = motion.sample(j, f)
            let drop = piece.part == .droplet
            if drop && mouth == nil { continue }
            let from = drop ? mouth! : head
            let bounds = piece.bounds
            let art = piece.frames[min(motion.frameIndex(f), piece.frames.count - 1)]
            b.layer(state.opacity) {
                b.c.translateBy(x: foot.x, y: foot.y)
                b.c.scaleBy(x: scale, y: -scale)
                b.c.translateBy(x: from.x, y: from.y)
                b.c.concatenate(state.matrix)
                b.c.draw(art, in: bounds.offsetBy(dx: -bounds.midX, dy: -bounds.midY))
            }
        }
    }
}

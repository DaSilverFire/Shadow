import AppKit
import ShadowCore

/// Hit-test the face and the two halves of the back, following the rendered
/// skeleton instead of a fixed rectangle. All state belongs to one Pets view.
struct Petting {
    struct Contact {
        let side: Double
        let up: Double
        let back: Double
    }

    private var last: CGPoint?
    private var touched = -Double.infinity
    private var pulsed = -Double.infinity
    private var travel = 0.0
    private var samples = 0
    private var pressed = false
    private var next: Contact?
    private var point: CGPoint?

    /// Share the same rest point for nose taps and preview framing. Cats have
    /// a spot below the eyes. Dogs have a separate raised nose mesh.
    static func noseRest(_ pet: CatModel) -> SIMD4<Float>? {
        var rest = SIMD4<Float>(0, -1.244, 1.322, 1)
        if pet.isDog {
            let mesh = sc_model_mesh(pet.handle)
            guard mesh.partCount > 3 else { return nil }
            let nose = mesh.parts[3]
            guard nose.count > 0 else { return nil }
            var y = Float.greatestFiniteMagnitude
            for i in 0..<Int(nose.count) {
                let vertex = mesh.vertices[Int(mesh.indices[Int(nose.first) + i])]
                if vertex.position.1 < y {
                    y = vertex.position.1
                    rest = SIMD4(0, y, vertex.position.2, 1)
                }
            }
        }
        return rest
    }

    static func nose(_ pet: CatModel, root: CGPoint, pose: SCPortrait) -> CGPoint? {
        guard pose.span > 0, let rest = noseRest(pet), let position = pose.projectFacePoint(rest) else { return nil }
        return CGPoint(x:root.x + position.x,y:root.y + position.y)
    }

    /// Pool positions come from the current set of solved joints. The last
    /// joint can be different on a bobtail. Never turn empty space into a hit.
    static func playSpot(_ p:CGPoint, root:CGPoint, pose:SCPortrait) -> (tail:Bool,side:Double)? {
        guard pose.span>0,pose.poolCount>=7 else { return nil }
        let x = (p.x-root.x)/pose.span, y = (p.y-root.y)/pose.span
        let c = cos(pose.yaw), s = sin(pose.yaw)
        return withUnsafeBytes(of:pose.pools) { bytes in
            let pools=bytes.bindMemory(to:Float.self)
            func distance(_ i:Int) -> Double {
                let a=Double(pools[i*5]), b=Double(pools[i*5+1]), z=Double(pools[i*5+2])
                let h=(a*s+b*c)*sin(pose.elevation)+z*cos(pose.elevation)
                return hypot(x-a*c+b*s,y-h)
            }
            let left=distance(3), right=distance(5)
            if min(left,right)<0.245 { return (false,left<right ? 1:-1) }
            if distance(2)<0.68 || distance(1)<0.49 || distance(0)<0.48 { return nil }
            for i in 7..<min(16,Int(pose.poolCount)) where distance(i)<0.165 { return (true,x<0 ? -1:1) }
            return nil
        }
    }

    static func contact(_ p: CGPoint, root: CGPoint, pose: SCPortrait) -> Contact? {
        let unit = pose.span
        guard unit > 0, pose.poolCount >= 3 else { return nil }
        let head = CGPoint(x: root.x + pose.head.x, y: root.y - pose.head.y)
        let x = (p.x - head.x) / unit
        let y = (p.y - head.y) / unit
        if hypot(x / 0.74, (y - 0.06) / 0.70) <= 1 || (abs(x) < 0.54 && y > 0.4 && y < 0.95) {
            return Contact(side: x / 0.57, up: y / 0.55, back: 0)
        }
        // The light pools are at the hips, chest and head, in that order.
        let c = cos(pose.yaw), s = sin(pose.yaw)
        func near(_ a: Float, _ b: Float, _ h: Float) -> Bool {
            let dx = Double(a) * c - Double(b) * s
            let dy = (Double(a) * s + Double(b) * c) * sin(pose.elevation) + Double(h) * cos(pose.elevation)
            return hypot((p.x - root.x) / unit - dx, (p.y - root.y) / unit - dy) < 0.585
        }
        let hip = pose.pools.0, chest = pose.pools.1
        if near(hip.0, hip.1, hip.2) || near(chest.0, chest.1, chest.2) {
            return Contact(side: min(0.7, max(-0.7, x * 0.58)), up: 0.56, back: 1)
        }
        return nil
    }

    /// A tap and a held stroke both work. Resting the pointer on the pet
    /// after a pass does not keep triggering it.
    mutating func touch(_ type: NSEvent.EventType, at p: CGPoint, root: CGPoint, pose: SCPortrait,
                        now: Double) -> Bool {
        if type == .leftMouseUp {
            let taken = pressed
            pressed = false
            point = nil
            return taken
        }
        guard type == .leftMouseDown || type == .leftMouseDragged || type == .mouseMoved else { return false }
        if type == .mouseMoved { pressed = false }
        guard let contact = Self.contact(p, root: root, pose: pose) else {
            last = nil
            point = nil
            travel = 0
            samples = 0
            return false
        }
        if type == .leftMouseDown { pressed = true }
        if let last, now - touched < 0.22 {
            travel += min(pose.span * 0.22, hypot(p.x - last.x, p.y - last.y))
            samples += 1
        } else {
            travel = 0
            samples = 0
        }
        last = p
        touched = now
        if pressed { point = p }
        if pressed || (samples >= 3 && travel > pose.span * 0.34) || now - pulsed < 0.22 {
            next = contact
            pulsed = now
            return true
        }
        return false
    }

    mutating func take(root: CGPoint, pose: SCPortrait) -> Contact? {
        defer { next = nil }
        if let next { return next }
        if pressed, let point { return Self.contact(point, root: root, pose: pose) }
        return nil
    }

    mutating func pat() { next = Contact(side: 0, up: 0.7, back: 0) }
}

import ShadowCore
import simd

extension CatModel {
    /// A new display identity invalidates thumbnails and sleep reels. The engine
    /// still points to the same immutable model and keeps its place in the stride.
    func wearing(_ new: PetFinish) -> CatModel {
        guard finish != new else { return self }
        let sameCut = new.memeKey == finish.memeKey && new.setPieces == finish.setPieces
            && new.wear == finish.wear && new.charm == finish.charm
            && new.wardrobe.hat == finish.wardrobe.hat && new.wardrobe.clothes == finish.wardrobe.clothes
            && new.wardrobe.glasses == finish.wardrobe.glasses && new.wardrobe.back == finish.wardrobe.back
        let style = allowsCostumes ? new.appearance(for:family) : new
        return CatModel(self, finish:new, trim:sameCut ? trim : PetTrim.make(style,on:self),
                        actor:actor,imported:imported)
    }
}

extension PetTrim {
    typealias Point = SIMD3<Float>

    static func make(_ outfit: PetFinish, on pet: CatModel) -> PetTrim? {
        let style = outfit.wardrobe
        let tag = outfit.wear == .bow || outfit.wear == .scarf || (outfit.wear == .collar && outfit.charm != .none)
        guard tag || style.hat != .none || style.glasses != .none || style.back != .none
            || style.clothes == .rain || style.clothes == .sailor || style.clothes == .gala else { return nil }

        // The coat is cut to a different depth for each pet. Sample the breastbone
        // directly on this mesh and bind the trim to the same joint as the fur.
        let mesh = sc_model_mesh(pet.handle)
        guard mesh.partCount > 0 else { return nil }
        var meshwork = PetTrim()
        meshwork.celebration(mesh, pet.isDog, style.hat == .fireworks, style.hat == .sparkler,
                             style.glasses == .year, style.back == .confetti, style.back == .firework,
                             outfit.wear == .collar && outfit.charm == .clock,
                             style.clothes == .gala && outfit.wear == .none)
        if style.glasses != .none && style.glasses != .year { meshwork.eyewear(style.glasses, on: mesh, canine: pet.isDog) }
        if style.back != .none { meshwork.carry(style.back, on: mesh) }
        if style.hat != .none && style.hat != .fireworks && style.hat != .sparkler && mesh.partCount >= 3 {
            // Find the fur between the ears. A folded ear, a retriever's
            // rounder forehead and a dachshund all need different heights.
            let skull = mesh.parts[2]
            var crown: Float = 0
            for i in 0..<Int(skull.count) {
                let v = mesh.vertices[Int(mesh.indices[Int(skull.first) + i])]
                let p = v.position
                if v.bones.0 == 5 && abs(p.0) < 0.098 && abs(p.1 + 0.71) < 0.118 {
                    crown = max(crown, p.2)
                }
            }
            if crown > 1.6 {
                // The wardrobe exporter translates these template checks into
                // Windows headwear geometry. A nickname never changes the fit.
                let lowCrown = pet.name == "Frankie" || pet.name == "Pretzel" || pet.name == "Schnitzel"
                meshwork.millinery(style.hat, height: crown, small: lowCrown)
            }
        }
        if style.clothes == .rain {
            // A folded hood, anchored just behind the neck.
            meshwork.loft(3, steps: 32, rings: 14, ink: 6) { x, y, z in
                Point(0.522*x, -0.229 + 0.285*y, 1.218 + 0.237*z - 0.199*y - 0.18*x*x)
            }
            meshwork.loft(3, steps: 30, rings: 12, ink: 7) { x, y, z in
                Point(0.448*x, -0.118 + 0.124*y, 1.331 + 0.104*z - 0.143*y - 0.198*x*x)
            }
        }
        if !tag && style.clothes != .sailor { return meshwork }
        if outfit.wear == .collar && outfit.charm == .clock { return meshwork }
        let body = mesh.parts[0]
        var y: Float = 0
        var joint: UInt8?
        for i in 0..<Int(body.count) {
            let v = mesh.vertices[Int(mesh.indices[Int(body.first) + i])]
            let p = v.position
            if abs(p.0) < 0.045 && abs(p.2 - 0.78) < 0.033 && p.1 < y {
                y = p.1
                joint = v.bones.0
            }
        }
        guard let joint else { return meshwork.indices.isEmpty ? nil : meshwork }
        let z = 0.774 + 0.73 * (y + 0.93)
        if style.clothes == .sailor && outfit.wear == .none {
            for s: Float in [-1,1] {
                meshwork.loft(joint, steps: 20, rings: 10, ink: 5) { u, v, d in
                    let x = s * (0.08 + 0.098*u)
                    return Point(x,y-0.05+0.85*x*x-0.036*d,z-0.072-0.132*u+0.066*v)
                }
            }
            meshwork.loft(joint, steps: 16, rings: 8, ink: 5) { u, v, d in
                Point(0.085*u,y-0.085-0.045*d,z+0.032+0.079*v)
            }
        }
        guard tag else { return meshwork }
        if outfit.wear == .scarf {
            let mount = Mount(bone:joint, at:Point(0,y-0.059,z))
            for s: Float in [-1,1] {
                let length: Float = s < 0 ? 0.193:0.136
                let x = 0.105 + s*0.076
                meshwork.oval(mount,.fabric,Point(x,0,-length+0.035),Point(0.080,0.035,length),
                              tilt:-0.23*s,box:0.54)
                for k: Float in [-1,1] {
                    let h = -2*length+0.105+0.021*k
                    meshwork.oval(mount,.milk,Point(x+s*0.23*(length-0.073),-0.029,h),
                                  Point(0.078,0.011,0.011),tilt:-0.23*s,box:0.7)
                }
            }
            meshwork.oval(mount,.fabric,Point(0.098,-0.03,0.015),Point(0.13,0.078,0.108),tilt:0.49,box:0.66)
        } else if outfit.wear == .bow {
            // A pair of pinched silk loops and a separate rounded knot.
            for sign: Float in [-1, 1] {
                meshwork.loft(joint, steps: 28, rings: 12) { u, v, depth in
                    let x = sign * (0.151 + 0.165 * u)
                    return Point(x, y - 0.067 + 0.84 * x * x - 0.073 * depth,
                                 z + 0.018*u + v * (0.144 + 0.075*u))
                }
            }
            meshwork.loft(joint, steps: 24, rings: 12) { u, v, d in
                Point(u * 0.084, y - 0.108 - d * 0.079, z + v * 0.091)
            }
        } else if outfit.charm == .bell {
            let mount = Mount(bone:joint, at:Point(0,y-0.072,z-0.155))
            meshwork.loop(mount,.gold,radius:0.019,steps:20) { a in Point(0.047*cos(a),0.01,0.135+0.058*sin(a)) }
            meshwork.bead(mount,.gold,.zero,0.124,steps:22)
            meshwork.oval(mount,.wheat,.zero,Point(0.133,0.133,0.022),steps:22)
            meshwork.bead(mount,.cocoa,Point(0,-0.111,-0.045),0.023)
            meshwork.rod(mount,.cocoa,Point(0,-0.105,-0.046),Point(0,-0.078,-0.098),0.009)
        } else {
            // A separate little bail connects the medallion to the collar.
            meshwork.loft(joint, steps: 12, rings: 8, gold: true) { u, v, d in
                Point(u * 0.030, y - 0.032 - d * 0.035, z - 0.041 + v * 0.075)
            }
            meshwork.loft(joint, steps: outfit.charm == .star ? 30 : 40, rings: 10, gold: true) { u, v, d in
                var x = u, h = v
                let r = sqrt(u*u + v*v)
                if r > 0.00001 {
                    let a = atan2(v,u) - Float.pi / 2
                    if outfit.charm == .star {
                        let spoke = 0.91 + 0.28 * cos(5*a) + 0.092 * cos(10*a)
                        x *= spoke
                        h *= spoke
                    } else if outfit.charm == .heart {
                        let v = sin(a)
                        x = -r * v * v * v
                        h = r * (13*cos(a) - 5*cos(2*a) - 2*cos(3*a) - cos(4*a)) / 16
                    }
                }
                return Point(x * 0.114, y - 0.062 - d * 0.045, z - 0.164 + h * 0.114)
            }
        }
        return meshwork
    }

    /// The scalp and hat share the Head joint. All parts are closed volumes,
    /// so a brim is still visible from below during a roll.
    private mutating func millinery(_ type: PetFinish.Hat, height: Float, small: Bool) {
        let scale: Float = small ? 0.91 : 1
        let tilt: Float = type == .crown || type == .top ? 0.15 : -0.07
        let fore: Float = type == .cap || type == .beanie ? -0.845 : -0.766
        let base = Point(0, fore, height - (type == .cap || type == .beanie ? 0.117 : 0.064))
        func at(_ x: Float, _ y: Float, _ z: Float) -> Point {
            let c = cos(tilt), s = sin(tilt)
            return base + scale * Point(x*c + z*s, y - 0.115*z, z*c - x*s + 0.115*y)
        }
        func round(_ t: Float, _ power: Float) -> Float {
            t < 0 ? -pow(-t, power) : pow(t, power)
        }
        switch type {
        case .none: break
        case .beanie:
            loft(5, steps: 40, rings: 16, ink: 2) { x,y,z in
                let ribs = 1 + 0.018 * cos(16 * atan2(y,x))
                return at(0.416*x*ribs,0.374*y*ribs,0.083 + 0.312*z)
            }
            loft(5, steps: 40, rings: 14, ink: 3) { x,y,z in
                let r = 1 + 0.024 * cos(20 * atan2(y,x))
                return at(0.461*x*r,0.42*y*r,0.055+0.102*round(z,0.61))
            }
            loft(5, steps: 24, rings: 12, ink: 4) { x,y,z in
                let r = 0.116 + 0.006 * cos(8*atan2(y,x))*cos(6*z)
                return at(-0.024+r*x,0.015+r*y,0.446+r*z)
            }
        case .cap:
            loft(5, steps: 38, rings: 16, ink: 2) { x,y,z in
                at(0.417*x,0.392*y,0.031 + 0.276*z)
            }
            loft(5, steps: 36, rings: 12, ink: 3) { x,y,z in
                at(0.424*x,-0.332 + 0.288*y,0.039+0.033*z-0.072*x*x-0.02*y)
            }
            loft(5, steps: 16, rings: 8, ink: 3) { x,y,z in
                at(0.063*x,0.061*y,0.299+0.037*z)
            }
            loft(5, steps: 24, rings: 10, ink: 4) { x,y,z in
                at(0.079*x,-0.322-0.018*z+0.052*y,0.169+0.073*y)
            }
        case .top:
            loft(5, steps: 36, rings: 10, ink: 3) { x,y,z in
                at(0.388*x,0.365*y,0.021+0.046*z)
            }
            loft(5, steps: 36, rings: 24, ink: 2) { x,y,z in
                let radius = 0.232 + 0.051*z
                let r = radius * pow(max(0.015, 1-z*z),-0.405)
                return at(r*x,r*y,0.21+0.217*round(z,0.61))
            }
            loft(5, steps: 32, rings: 12, ink: 5) { x,y,z in
                at(0.257*x,0.257*y,0.109+0.065*round(z,0.54))
            }
            loft(5, steps: 16, rings: 8, ink: 1) { x,y,z in
                at(0.046*x,-0.259-0.019*z,0.106+0.046*y)
            }
        case .crown:
            loft(5, steps: 60, rings: 24, ink: 2) { x,y,z in
                let angle = atan2(y,x) + Float.pi/2
                let tooth = pow(max(0,(1+cos(5*angle))*0.5),1.7)
                let r = (0.254+0.058*z)*pow(max(0.016,1-z*z),-0.372)
                let h = 0.141+0.169*z+0.145*tooth*max(0,1-abs(z-0.72)*3.55)
                return at(r*x,r*y,h)
            }
            loft(5, steps: 32, rings: 10, ink: 1) { x,y,z in
                at(0.264*x,0.258*y,0.049+0.063*z)
            }
            for i in 0..<5 {
                let a = Float(i) * 2 * Float.pi / 5
                loft(5, steps: 14, rings: 8, ink: 4) { x,y,z in
                    at(0.273*sin(a)+0.048*x,-0.273*cos(a)+0.048*y,0.382+0.048*z)
                }
            }
            loft(5, steps: 16, rings: 10, ink: 5) { x,y,z in
                at(0.072*x,-0.265-0.035*z,0.182+0.092*y)
            }
        case .sprout:
            loft(5, steps: 14, rings: 12, ink: 3) { x,y,z in
                at(0.04*x+0.035*z*z,0.04*y,0.136+0.217*z)
            }
            for side: Float in [-1,1] {
                loft(5, steps: 30, rings: 14, ink: side > 0 ? 2 : 8) { x,y,z in
                    let u = 0.5+0.5*side*x
                    return at(side*0.447*u,0.135*y,0.276+0.151*u+0.07*sin(.pi*u)+0.044*z-0.054*y*y)
                }
            }
        default:
            headdress(type, height: height, scale: scale)
        }
    }

    /// Closed rings from one pole to the other, with a normal at every point.
    mutating func loft(
        _ bone: UInt8, steps: Int, rings: Int, gold: Bool = false, ink: Float = 0,
        point: (Float, Float, Float) -> Point
    ) {
        var points: [Point] = []
        var faces: [Int] = []
        var last: [Int] = []
        for j in 0...rings {
            let latitude = Float.pi * (Float(j)/Float(rings) - 0.5)
            let pole = j == 0 || j == rings
            let r: Float = pole ? 0 : cos(latitude)
            var ring: [Int] = []
            for i in 0..<(pole ? 1 : steps) {
                let phi = 2 * Float.pi * Float(i) / Float(steps)
                ring.append(points.count)
                points.append(point(cos(phi)*r,sin(phi)*r,sin(latitude)))
            }
            if pole { ring = Array(repeating: ring[0], count: steps) }
            if !last.isEmpty {
                for k in 0..<steps {
                    let next = (k+1)%steps
                    if j > 1 { faces += [last[k],last[next],ring[k]] }
                    if !pole { faces += [last[next],ring[next],ring[k]] }
                }
            }
            last = ring
        }
        var normals = Array(repeating: Point.zero, count: points.count)
        for t in stride(from:0,to:faces.count,by:3) {
            let a = faces[t], b = faces[t+1], c = faces[t+2]
            let cross = simd_cross(points[b]-points[a],points[c]-points[a])
            normals[a] += cross
            normals[b] += cross
            normals[c] += cross
        }
        let offset = UInt32(vertices.count)
        for (p,n) in zip(points, normals) {
            let normal = simd_length_squared(n) > 1e-20 ? simd_normalize(n) : Point(0,0,1)
            vertices.append(SCVertex(position:(p.x,p.y,p.z),normal:(normal.x,normal.y,normal.z),
                                     uv:(gold ? 1:ink,0),bones:(bone,0,0,0),weights:(255,0,0,0)))
        }
        indices += faces.map { UInt32($0)+offset }
    }
}

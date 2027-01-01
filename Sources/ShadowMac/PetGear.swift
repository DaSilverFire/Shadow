import ShadowCore
import simd

extension PetTrim {
    // These indices are read by paintFragment. Recoloring only changes
    // four uniforms, even with every slot in use.
    enum Ink: Float {
        case fabric, gold, hat, brim, milk, red, cloth, hem, highlight
        case dark, leaf, wheat, rose, sky, lilac, orange
        case frame, hinge, shine, lens, bag, seam, light, navy, cocoa, white
    }

    /// Rest-space coordinates in the frame of a single bone. Positive Y
    /// points towards the tail. A head roll carries all the pieces with it.
    struct Mount {
        let bone: UInt8
        let at: Point
        var scale: Float = 1
        var tilt: Float = 0
        var pitch: Float = 0
        func point(_ p: Point) -> Point {
            let c = cos(tilt), s = sin(tilt)
            let u = cos(pitch), v = sin(pitch)
            let h = c*p.z - s*p.x
            return at + scale * Point(c*p.x+s*p.z, u*p.y-v*h, u*h+v*p.y)
        }
    }

    static func raised(_ v: Float, _ power: Float) -> Float {
        if power == 1 { return v }
        return v < 0 ? -pow(-v, power) : pow(v, power)
    }

    /// A closed dome, optionally squared off for fabric panels and
    /// pockets. The two rotations act about its center, before the mount.
    mutating func oval(_ m: Mount, _ ink: Ink, _ p: Point, _ radius: Point,
                       tilt: Float = 0, yaw: Float = 0, box: Float = 1, steps: Int = 18) {
        let c = cos(tilt), s = sin(tilt), a = cos(yaw), b = sin(yaw)
        loft(m.bone, steps: steps, rings: max(8, steps / 2), ink: ink.rawValue) { u,v,w in
            let x = Self.raised(u, box)*radius.x, y = Self.raised(v, box)*radius.y
            let z = Self.raised(w, box)*radius.z, dx = c*x + s*z
            return m.point(p + Point(dx*a-y*b, y*a+dx*b, z*c-x*s))
        }
    }
    mutating func bead(_ m: Mount, _ ink: Ink, _ p: Point, _ r: Float, steps: Int = 14) {
        oval(m, ink, p, Point(repeating: r), steps: steps)
    }

    mutating func rod(_ m: Mount, _ ink: Ink, _ from: Point, _ to: Point, _ radius: Float) {
        let length = simd_length(to-from)
        guard length > 0.0001 else { return }
        let axis = (to-from)/length
        let a = simd_normalize(simd_cross(abs(axis.z) < 0.9 ? Point(0,0,1) : Point(0,1,0), axis))
        let b = simd_cross(axis,a)
        let half = (from+to)*0.5
        loft(m.bone, steps: 12, rings: 12, ink: ink.rawValue) { x,y,z in
            let along = Self.raised(z, 0.38) * (length*0.5 + radius*0.53)
            let r = radius * pow(max(0.001, 1-z*z), -0.30)
            return m.point(half + axis*along + (a*x + b*y)*r)
        }
    }

    /// Sweep a small closed tube along a curve without covering the area
    /// inside it. Eyelids and moving pupils stay visible through the frames.
    mutating func loop(_ m: Mount, _ ink: Ink, radius: Float, steps: Int = 48, flat: Bool = false,
                       line: (Float) -> Point) {
        let start = vertices.count, sides = 8
        let axis = flat ? Point(0,0,1) : Point(0,-1,0)
        var track: [Point] = []
        for i in 0..<steps { track.append(line(2 * .pi * Float(i) / Float(steps))) }
        for i in 0..<steps {
            let t = simd_normalize(track[(i+1)%steps] - track[(i+steps-1)%steps])
            let r = simd_normalize(simd_cross(t,axis))
            let h = simd_cross(r,t)
            for j in 0..<sides {
                let a = 2 * Float.pi * Float(j) / Float(sides)
                let d = r*cos(a) + h*sin(a)
                let p = m.point(track[i] + radius*d)
                let n = (m.point(d) - m.at)/m.scale
                vertices.append(SCVertex(position: (p.x,p.y,p.z), normal: (n.x,n.y,n.z),
                                         uv: (ink.rawValue,0), bones: (m.bone,0,0,0), weights: (255,0,0,0)))
                let k = (j+1)%sides
                let f = start+i*sides, b = start+((i+1)%steps)*sides
                indices += [f+j,b+j,f+k,b+j,b+k,f+k].map(UInt32.init)
            }
        }
    }

    /// A front-facing pin with a domed enamel surface.
    mutating func pin(_ m: Mount, _ ink: Ink, _ center: Point, _ r: Float, heart: Bool = false) {
        loft(m.bone, steps: 40, rings: 10, ink: ink.rawValue) { x,y,z in
            let a = atan2(y,x) - .pi/2
            if heart {
                let f = sqrt(x*x+y*y)
                let v = (13*cos(a)-5*cos(2*a)-2*cos(3*a)-cos(4*a))/16
                let u = -sin(a)
                return m.point(center + r*Point(f*u*(0.1+0.9*u*u), -0.32*z, f*(v+0.12)))
            }
            let f = 0.84 + 0.22*cos(5*a)
            return m.point(center + r*Point(x*f, -0.30*z, y*f))
        }
    }

    /// Fit each pair from the real eye surfaces. The eye bones blink, so
    /// the frames attach to Head instead. The bridge arches over the muzzle.
    mutating func eyewear(_ type: PetFinish.Eyewear, on mesh: SCMesh, canine dog: Bool) {
        var low = Point(repeating: 9), high = Point(repeating: -9)
        for i in 0..<Int(mesh.partCount) {
            let part = mesh.parts[i], paint = mesh.paints[Int(part.paint)]
            guard paint.kind == SCPaintByMap.rawValue, paint.picture == 1 else { continue }
            for j in 0..<Int(part.count) {
                let v = mesh.vertices[Int(mesh.indices[Int(part.first)+j])]
                let p = v.position
                guard v.bones.0 == 8, p.0 > 0 else { continue }
                low = simd_min(low, Point(p.0,p.1,p.2))
                high = simd_max(high, Point(p.0,p.1,p.2))
            }
        }
        guard low.x < high.x else { return }
        let eyes = (low+high)*0.5
        if type == .rudolf {
            var nose = Point(0,-1.255,1.309)
            if dog, mesh.partCount > 3 {
                let snout = mesh.parts[3]
                for j in 0..<Int(snout.count) {
                    let p = mesh.vertices[Int(mesh.indices[Int(snout.first)+j])].position
                    if p.1 < nose.y { nose = Point(0,p.1,p.2) }
                }
            }
            let mount = Mount(bone:5,at:nose)
            let r: Float = dog ? 0.136:0.092
            oval(mount,.frame,.zero,Point(r*1.12,r*0.82,r),steps:24)
            oval(mount,.milk,Point(-0.32*r,-0.707*r,0.35*r),Point(0.24*r,0.09*r,0.124*r),tilt:-0.41)
            return
        }
        let m = Mount(bone: 5, at: Point(0,low.y-0.055,eyes.z+(dog ? 0.035 : 0.012)))
        let x = eyes.x, rx = dog ? Float(0.187) : 0.211
        let ry = rx * (type == .shades || type == .arcade ? 0.75 : dog ? 0.87 : 0.96)
        let width: Float = type == .monocle ? 0.017 : type == .goggles ? 0.042 : 0.024
        let filled = type == .shades || type == .arcade || type == .aviator
        for s: Float in [-1,1] {
            if type == .monocle && s > 0 { continue }
            let center = Point(s*x,0,0)
            func rim(_ a: Float) -> Point {
                let c = cos(a), h = sin(a)
                var u = c, v = h
                switch type {
                case .scholar, .arcade, .shades, .goggles:
                    let corner: Float = type == .arcade ? 0.20 : type == .shades ? 0.52 : 0.66
                    u = Self.raised(c,corner)
                    v = Self.raised(h,corner)
                    if type == .shades { u *= 1 + 0.11*v }
                case .star:
                    let r = 0.97 + 0.19 * sin(5*a)
                    u *= r; v *= r
                case .sugar:
                    let radius: Float = 1.015 + 0.048 * cos(12*a)
                    u *= radius
                    v *= radius
                case .wings:
                    let tip = pow(max(0,0.87*s*c+0.489*h),6)
                    u += 0.235*s*tip
                    v = 0.897*h + 0.155*tip
                case .remix:
                    u = Self.raised(c,0.42)
                    v = Self.raised(h,0.49) * 0.838 + 0.135*s*c
                case .vine:
                    u = 1.052*c
                    v = 0.906*h + 0.115*s*c
                case .astral:
                    let radius: Float = 1.02 + 0.047*cos(6*a)
                    u *= radius
                    v *= radius
                case .peak:
                    u = Self.raised(c,0.61) * (1+0.09*h)
                    v = Self.raised(h,0.72) * 0.893 - 0.081*s*c
                case .flower:
                    let r = 1.02 + 0.094 * cos(8*a)
                    u *= r; v *= r
                case .love:
                    let t = a - Float.pi/2
                    let arc = 13*h - 5*cos(2*t) - 2*cos(3*t) - cos(4*t)
                    u = 1.045*c*(0.14 + 0.86*c*c)
                    v = 0.164 + arc*0.067
                case .aviator: v -= 0.18*s*c - 0.09*cos(2*a)
                case .cat:
                    let wing = 0.31 * pow(max(0, s*c*0.79+h*0.61), 11)
                    u += s*wing; v += wing
                default: break
                }
                return center + Point(rx*u, s*0.051*u, ry*v)
            }
            loop(m, .frame, radius: width, steps: 64, line: rim)
            let wing = rim(s > 0 ? 0.53 : Float.pi-0.53)
            switch type {
            case .sugar:
                for i in 0..<6 {
                    let a = Float(i)*Float.pi/3
                    bead(m,i.isMultiple(of:2) ? .milk : .rose,rim(a)+Point(0,-0.021,0),0.020,steps:10)
                }
            case .wings:
                for i in 0..<3 {
                    let t = Float(i)
                    let p = wing + Point(s*(0.067-0.013*t),-0.005,0.057-0.049*t)
                    oval(m,i == 2 ? .gold : .milk,p,Point(0.103-0.016*t,0.027,0.025),tilt:-0.44*s,steps:14)
                }
                bead(m,.gold,wing+Point(0,-0.04,0),0.041)
            case .remix:
                for i in 0..<3 {
                    let t = Float(i)
                    let p = wing + Point(0.028*t*s,-0.019,-0.03)
                    let span: Float = i == 1 ? 0.083 : 0.044
                    rod(m,i == 1 ? .gold : .sky,p-Point(0,0,span),p+Point(0,0,span),0.014)
                }
            case .vine:
                oval(m,.leaf,wing+Point(0.054*s,0,0.063),Point(0.042,0.024,0.1),tilt:0.78*s)
                oval(m,.frame,wing+Point(0.074*s,0.01,-0.007),Point(0.085,0.028,0.039),tilt:-0.16*s)
                bead(m,.red,wing+Point(0,-0.024,0),0.046)
            case .astral:
                pin(m,.gold,wing+Point(0,-0.029,0),0.082)
                bead(m,.milk,rim(s > 0 ? 0.94 : Float.pi-0.94),0.026)
            case .peak:
                for i in 0..<3 {
                    let t = Float(i)
                    let a: Float = 1.57+s*(t-1)*0.384
                    let v = rim(a)
                    let peak: Float = i == 1 ? 0.071:0.049
                    rod(m,.milk,v-Point(0.043,0,0),v+Point(0,0,peak),0.014)
                    rod(m,.milk,v+Point(0,0,peak),v+Point(0.043,0,0),0.014)
                }
            default: break
            }
            if type == .candy {
                for i in 0..<12 {
                    let a = Float(i)*Float.pi/6
                    rod(m,.milk,rim(a-0.086),rim(a+0.086),width+0.003)
                }
            } else if type == .lights {
                for i in 0..<9 {
                    let a = Float(i)*2*Float.pi/9
                    bead(m,[Ink.gold,.sky,.red][i%3],rim(a),0.036,steps:10)
                }
            } else if type == .holly || type == .ice || type == .snowball {
                let point = rim(s>0 ? 0.64:.pi-0.64)
                if type == .holly {
                    holly(m,point,0.55)
                } else if type == .ice {
                    for k in 0..<3 {
                        let a = Float(k)*Float.pi/3
                        let bar = Point(0.078*cos(a),0,0.078*sin(a))
                        rod(m,.milk,point-bar,point+bar,0.012)
                    }
                } else {
                    for i in 0..<7 {
                        bead(m,.milk,rim(Float(i)*Float.pi/6),i.isMultiple(of:2) ? 0.050 : 0.044)
                    }
                }
            }
            if filled {
                loft(5, steps: 64, rings: 10, ink: Ink.lens.rawValue) { u,v,w in
                    let a = atan2(v,u)
                    let q = center + (rim(a)-center)*sqrt(u*u+v*v)
                    return m.point(q - Point(0,w*0.029,0))
                }
                if type == .arcade {
                    for i in 0...2 {
                        let p = center + Point(-0.101+Float(i)*0.048,-0.053,0.060-Float(i)*0.047)
                        oval(m, .white, p, Point(0.025,0.009,0.024), box: 0.25, steps: 12)
                    }
                } else {
                    rod(m, .sky, center + Point(-0.09,-0.052,0.056), center + Point(-0.039,-0.052,0.102), 0.012)
                }
            }
            if type == .monocle {
                for j in 0...7 {
                    let q = Float(j)/7
                    bead(m, .frame, Point(-x-rx+0.044*q,0.070+0.15*q*q,-0.03-0.28*q),0.021,steps:10)
                }
            } else {
                let outside = rim(s > 0 ? 0 : .pi)
                rod(m, .hinge, outside, Point(s*0.555,0.418,-0.030),width*0.85)
                bead(m, type == .goggles ? .gold : .shine, outside,width*1.24)
                let angle: Float = type == .love ? 0 : 0.19
                let inner = rim(s > 0 ? .pi - angle : angle)
                rod(m, .frame, inner, Point(0,-0.070,0.088), width*0.93)
            }
        }
    }

    mutating func headdress(_ type: PetFinish.Hat, height: Float, scale: Float) {
        let tilt: Float
        switch type {
        case .beret, .wizard, .party, .sailor: tilt = -0.194
        case .ribbon, .night: tilt = 0.19
        default: tilt = -0.035
        }
        let lower = type == .frog || type == .propeller || type == .berry || type == .beret
        let m = Mount(bone:5, at:Point(0, lower ? -0.841 : -0.787, height-(lower ? 0.109:0.056)),
                      scale:scale, tilt:tilt, pitch:0.137)
        let sides: [Float] = [-1,1]
        switch type {
        case .beret:
            oval(m,.brim,Point(0,0,0.046),Point(0.36,0.333,0.104),box:0.55,steps:28)
            oval(m,.hat,Point(0.02,-0.022,0.173),Point(0.467,0.414,0.163),tilt:0.078,steps:32)
            rod(m,.brim,Point(0.026,0,0.323),Point(0.042,0,0.391),0.029)
            pin(m,.gold,Point(-0.179,-0.398,0.182),0.069)
        case .wizard, .party, .night:
            let night = type == .night
            if type == .wizard {
                loft(5,steps:48,rings:14,ink:Ink.brim.rawValue) { x,y,z in
                    m.point(Point(0.474*x,0.442*y,0.045*z + 0.048*x*x - 0.015*y))
                }
            }
            // Rounded cone. Bend the top as the fabric narrows.
            let bend: Float = type == .party ? 0 : night ? 0.36 : -0.174
            loft(5,steps:36,rings:26,ink:Ink.hat.rawValue) { x,y,z in
                let t = (1+z)*0.5
                let width = (0.32-0.28*t)*pow(max(0.0001,1-z*z),-0.40)
                let end = t*t*t
                let h = 0.635*t - (night ? 0.25:0)*end*t - 0.046
                return m.point(Point(x*width + bend*end,y*width,h))
            }
            oval(m,night ? .milk : .gold,Point(0,0,0.058),Point(0.314,0.311,0.065),box:0.47,steps:32)
            if type == .wizard {
                pin(m,.gold,Point(-0.036,-0.197,0.259),0.111)
                pin(m,.milk,Point(0.034,-0.078,0.366),0.033)
            } else {
                bead(m,night ? .milk:.red,Point(bend,0,night ? 0.337:0.602),0.092,steps:20)
                for i in 0..<10 {
                    let a = Float(i)*Float.pi*0.4
                    let t: Float = i<5 ? 0.364:0.629
                    let r: Float = i<5 ? 0.203:0.133
                    let p = Point(r*sin(a)+bend*t*t*t,-r*cos(a),t*0.62-0.035-(night ? 0.25*t*t*t*t:0))
                    bead(m, night ? .milk : i.isMultiple(of:2) ? .rose:.gold, p,0.033,steps:10)
                }
            }
        case .mushroom:
            oval(m,.milk,Point(0,0,0.06),Point(0.296,0.273,0.176),steps:28)
            loft(5,steps:40,rings:20,ink:Ink.hat.rawValue) { x,y,z in
                let h = 0.167 + (z<0 ? 0.086:0.285)*z
                return m.point(Point(0.46*x,0.442*y,h))
            }
            for i in 0..<7 {
                let a = Float(i)*2*Float.pi/7
                let h: Float = i.isMultiple(of:2) ? 0.276:0.319
                let r: Float = i.isMultiple(of:2) ? 0.4:0.357
                oval(m,.milk,Point(r*cos(a),r*sin(a),h),Point(0.09,0.083,0.042),
                     tilt:0.894,yaw:a,steps:16)
            }
            oval(m,.milk,Point(0,0,0.444),Point(0.118,0.118,0.023))
        case .daisy:
            // Face the blossom towards the viewer, with the stem tucked into the fur.
            for s in sides {
                oval(m,.leaf,Point(s*0.206,0.07,0.113),Point(0.272,0.109,0.052),tilt:-s*0.39)
            }
            for i in 0..<9 {
                let a = Float(i)*2*Float.pi/9
                let p = Point(0.241*cos(a),0.064*sin(a)-0.072,0.28+0.209*sin(a))
                oval(m,.hat,p,Point(0.158,0.056,0.093),tilt:-a)
            }
            oval(m,.gold,Point(0,-0.158,0.271),Point(0.16,0.095,0.155),steps:22)
            oval(m,.wheat,Point(-0.042,-0.243,0.322),Point(0.046,0.015,0.026),tilt:-0.31)
        case .frog, .propeller, .berry:
            oval(m,.hat,Point(0,0,0.079),Point(0.418,0.383,0.294),steps:32)
            oval(m,.brim,Point(0,0,0.043),Point(0.431,0.412,0.072),box:0.69,steps:32)
            if type == .frog {
                for s in sides {
                    bead(m,.hat,Point(0.209*s,-0.105,0.324),0.131,steps:22)
                    bead(m,.milk,Point(0.209*s,-0.200,0.344),0.093)
                    bead(m,.dark,Point(0.209*s,-0.265,0.346),0.058)
                    bead(m,.white,Point(0.209*s-0.015,-0.314,0.364),0.016,steps:10)
                    oval(m,.rose,Point(0.212*s,-0.317,0.165),Point(0.057,0.022,0.032))
                    rod(m,.dark,Point(0,-0.37,0.161),Point(0.064*s,-0.368,0.184),0.012)
                }
            } else if type == .propeller {
                rod(m,.brim,Point(0,0,0.303),Point(0,0,0.487),0.036)
                for s in sides {
                    oval(m,s<0 ? .navy:.red,Point(0.192*s,0,0.47),Point(0.208,0.086,0.033),tilt:-0.13)
                }
                bead(m,.red,Point(0,0,0.496),0.060)
                oval(m,.navy,Point(0,-0.305,0.023),Point(0.372,0.250,0.031))
            } else {
                for i in 0..<6 {
                    let a = Float(i)*Float.pi/3
                    oval(m,.leaf,Point(0.126*cos(a),0.126*sin(a),0.351),
                         Point(0.171,0.068,0.034),tilt:0.31,yaw:a)
                }
                rod(m,.leaf,Point(0,0,0.36),Point(-0.044,0,0.46),0.029)
                for i in 0..<16 {
                    let a = Float(i)*Float.pi/8
                    let r: Float = i.isMultiple(of:2) ? 0.962:0.796
                    let h: Float = i.isMultiple(of:2) ? 0.157:0.25
                    oval(m,.milk,Point(0.416*r*cos(a),0.383*r*sin(a),h),Point(0.017,0.016,0.031),steps:10)
                }
            }
        case .santa, .elf, .deer, .frost, .pine, .cookie: christmasHat(type, m)
        case .orange:
            // A little mandarin sitting directly on the crown. Flatten the
            // underside against the fur and form a shallow navel at the stem.
            loft(5,steps:44,rings:28,ink:Ink.hat.rawValue) { x,y,z in
                let radius = 0.331 + 0.012*z
                let dimple = 0.054*pow(max(0,z),16)
                let round = 0.302*z + 0.026*pow(max(0,-z),12)
                return m.point(Point(radius*x,radius*y,0.288+round-dimple))
            }
            // Five sepals fan out of the dimple, the stem leans to the side.
            for i in 0..<5 {
                let a = Float(i)*2*Float.pi/5
                oval(m,.leaf,Point(0.044*cos(a),0.044*sin(a),0.548),
                     Point(0.058,0.027,0.014),yaw:a,steps:12)
            }
            rod(m,.cocoa,Point(0,0,0.515),Point(0.031,0.012,0.645),0.024)
            bead(m,.cocoa,Point(0.031,0.012,0.645),0.024,steps:12)
            // A pointed folded leaf with a curved center rib.
            loft(5,steps:22,rings:16,ink:Ink.leaf.rawValue) { x,y,z in
                let wide = y*(1-0.68*x*x)
                let bend = 0.615+0.033*x+0.066*(1-x*x)
                let ridge = bend+0.068*wide+0.019*z-0.022*y*y
                return m.point(Point(0.193+0.193*x,0.067*wide-0.021*z,ridge))
            }
            for i in 0..<7 {
                let a = Float(i)/7
                let b = Float(i+1)/7
                let x = 2*a-1, y = 2*b-1
                let h = 0.634+0.033*x+0.066*(1-x*x)
                let j = 0.634+0.033*y+0.066*(1-y*y)
                rod(m,.wheat,Point(0.386*a,-0.021,h),Point(0.386*b,-0.021,j),0.005)
            }
            // Soft reflected marks near the stem side of the peel.
            oval(m,.wheat,Point(-0.136,-0.249,0.447),Point(0.042,0.011,0.018),tilt:0.37,yaw:-0.43,steps:14)
            bead(m,.wheat,Point(-0.187,-0.238,0.417),0.012,steps:10)
        case .teacup, .post, .vinyl, .tulip, .planet, .trail:
            let brim = type == .post || type == .planet || type == .trail
            let base = Mount(bone: 5, at: m.at+Point(0,-0.076,-0.015), scale: m.scale*(brim ? 0.893 : 0.962),
                             tilt: m.tilt, pitch: m.pitch)
            collectionHat(type, base)
        default: festivalHat(type, m)
        }
    }

    private mutating func festivalHat(_ type: PetFinish.Hat, _ m: Mount) {
        let sides: [Float] = [-1,1]
        switch type {
        case .chef:
            oval(m,.hat,Point(0,0,0.12),Point(0.294,0.28,0.164),box:0.44,steps:32)
            oval(m,.brim,Point(0,0,0.023),Point(0.303,0.288,0.044),box:0.52,steps:32)
            for i in 0..<6 {
                let a = Float(i)*Float.pi/3
                bead(m,.hat,Point(0.194*sin(a),0.161*cos(a),0.278),0.181,steps:20)
            }
            oval(m,.hat,Point(0,0,0.382),Point(0.256,0.222,0.16),steps:24)
        case .cowboy:
            loft(5,steps:42,rings:16,ink:Ink.hat.rawValue) { x,y,z in
                m.point(Point(0.51*x,0.433*y,0.038*z+0.158*x*x*x*x-0.023*y*y))
            }
            loft(5,steps:38,rings:22,ink:Ink.hat.rawValue) { x,y,z in
                let r = (0.276-0.023*z)*pow(max(0.015,1-z*z),-0.30)
                return m.point(Point(x*r,y*r,0.18+0.181*z-0.071*max(0,z)*exp(-14*x*x)))
            }
            oval(m,.cocoa,Point(0,0,0.108),Point(0.292,0.291,0.058),box:0.65,steps:32)
            pin(m,.gold,Point(0,-0.291,0.127),0.086)
        case .pirate:
            oval(m,.red,Point(0,0,0.047),Point(0.359,0.342,0.111),steps:28)
            oval(m,.hat,Point(0,0,0.135),Point(0.333,0.326,0.236),steps:28)
            for a: Float in [0,2.0944,-2.0944] {
                loft(5,steps:36,rings:16,ink:Ink.hat.rawValue) { x,y,z in
                    let h = 0.194 + 0.182*z + 0.042*cos(6*x)
                    let w = 0.442*x
                    let d = -0.308 + 0.114*x*x + 0.061*y
                    return m.point(Point(w*cos(a)-d*sin(a),w*sin(a)+d*cos(a),h))
                }
            }
            oval(m,.milk,Point(0,-0.371,0.226),Point(0.116,0.026,0.103))
            for s in sides {
                bead(m,.dark,Point(s*0.044,-0.393,0.241),0.026)
                rod(m,.milk,Point(s*0.14,-0.342,0.083),Point(-s*0.14,-0.341,0.14),0.018)
            }
        case .sailor:
            oval(m,.navy,Point(0,0,0.064),Point(0.313,0.311,0.091),box:0.45,steps:30)
            oval(m,.hat,Point(0,0,0.192),Point(0.374,0.372,0.104),box:0.64,steps:32)
            oval(m,.navy,Point(0,0,0.304),Point(0.068,0.065,0.045))
            rod(m,.gold,Point(0,-0.316,0.043),Point(0,-0.316,0.151),0.016)
            for s in sides {
                rod(m,.gold,Point(0,-0.316,0.044),Point(s*0.063,-0.312,0.078),0.015)
                oval(m,.navy,Point(0.076*s,0.314,0.012),Point(0.076,0.156,0.037),yaw:-s*0.31)
            }
            loop(m,.gold,radius:0.012,steps:20) { a in Point(0.027*cos(a),-0.326,0.136+0.027*sin(a)) }
        case .duck:
            oval(m,.hat,Point(0,0.048,0.157),Point(0.269,0.329,0.182),steps:26)
            bead(m,.hat,Point(0,-0.143,0.343),0.188,steps:24)
            oval(m,.orange,Point(0,-0.322,0.301),Point(0.124,0.115,0.047))
            for s in sides {
                bead(m,.dark,Point(s*0.094,-0.289,0.365),0.029)
                oval(m,.highlight,Point(s*0.222,0.057,0.152),Point(0.068,0.179,0.099))
            }
            oval(m,.hat,Point(0,0.316,0.199),Point(0.097,0.112,0.062))
        case .hearts:
            for s in sides {
                rod(m,.brim,Point(s*0.101,0,-0.012),Point(s*0.208,0,0.294),0.024)
                pin(m,.hat,Point(s*0.216,0,0.386),0.151,heart:true)
                oval(m,.highlight,Point(0.216*s-0.067,-0.04,0.446),Point(0.031,0.016,0.018),tilt:-0.37)
            }
        case .halo:
            loop(m,.hat,radius:0.038,steps:48,flat:true) { a in Point(0.394*cos(a),0.382*sin(a),0.43+0.049*cos(a)) }
            loop(m,.highlight,radius:0.013,steps:48,flat:true) { a in Point(0.394*cos(a),0.382*sin(a),0.46+0.049*cos(a)) }
            pin(m,.milk,Point(0.232,-0.31,0.44),0.072)
        case .saucer:
            oval(m,.brim,Point(0,0,0.101),Point(0.391,0.39,0.126),steps:30)
            oval(m,.sky,Point(0,0,0.193),Point(0.224,0.22,0.192),steps:26)
            oval(m,.hat,Point(0,0,0.149),Point(0.431,0.421,0.056),steps:32)
            oval(m,.milk,Point(-0.062,-0.179,0.295),Point(0.054,0.018,0.032),tilt:-0.52)
            for i in 0..<10 {
                let a = Float(i)*Float.pi/5
                bead(m,i.isMultiple(of:2) ? .gold:.rose,Point(0.394*sin(a),-0.392*cos(a),0.151),0.039,steps:12)
            }
        case .ribbon:
            for s in sides {
                loft(5,steps:28,rings:16,ink:Ink.hat.rawValue) { u,v,w in
                    let x = s*(0.17 + 0.177*u)
                    return m.point(Point(x,0.091*v-0.06,0.209+0.022*u+(0.17+0.074*u)*w))
                }
                oval(m,.brim,Point(s*0.098,0.025,0.111),Point(0.071,0.049,0.159),tilt:-0.71*s,box:0.58)
            }
            oval(m,.highlight,Point(0,-0.073,0.211),Point(0.087,0.101,0.103),box:0.71)
        default: break  // Older items are cut in millinery().
        }
    }

    /// Read the height of the coat just behind the shoulder blades. The
    /// short-legged dachshund has a much lower saddle than the other pets.
    mutating func carry(_ type: PetFinish.Back, on mesh: SCMesh) {
        let torso = mesh.parts[0]
        var height: Float = 0
        var joint: UInt8 = 2
        for j in 0..<Int(torso.count) {
            let v = mesh.vertices[Int(mesh.indices[Int(torso.first)+j])]
            let p = v.position
            if abs(p.0)<0.060, abs(p.1-0.157)<0.064, p.2 > height {
                height = p.2
                joint = v.bones.0
            }
        }
        guard height > 0.9 else { return }
        let m = Mount(bone: joint, at: Point(0,0.218,height-0.074))
        let sides: [Float] = [-1,1]
        switch type {
        case .none, .confetti, .firework: break
        case .pack:
            oval(m,.seam,Point(0,0,0.079),Point(0.358,0.274,0.151),box:0.58,steps:28)
            oval(m,.bag,Point(0,0.013,0.179),Point(0.344,0.275,0.166),box:0.50,steps:28)
            oval(m,.light,Point(0,0.194,0.175),Point(0.278,0.114,0.146),box:0.68,steps:24)
            for s in sides {
                oval(m,.wheat,Point(0.211*s,0.029,0.329),Point(0.047,0.225,0.030),box:0.54)
                oval(m,.cocoa,Point(0.211*s,0.145,0.36),Point(0.064,0.048,0.018),box:0.38)
                oval(m,.gold,Point(0.211*s,0.145,0.376),Point(0.046,0.031,0.011),box:0.42)
                oval(m,.seam,Point(0.336*s,0.026,0.144),Point(0.059,0.158,0.101),box:0.62)
            }
            loop(m,.cocoa,radius:0.024,steps:24) { a in Point(0.112*cos(a),-0.175,0.313+0.098*sin(a)) }
        case .angel:
            for s in sides {
                for i in 0...3 {
                    let k = Float(i)
                    let p = Point(s*(0.392-0.024*k), -0.100+0.099*k, 0.293-0.049*k)
                    let r = Point(0.432-0.039*k,0.101,0.084)
                    oval(m, i.isMultiple(of: 2) ? .bag : .light, p, r, tilt: -s*(0.803-0.110*k), yaw: s*(k-1)*0.21,steps:22)
                }
                oval(m,.bag,Point(s*0.192,0.008,0.139),Point(0.219,0.183,0.147),tilt:-s*0.46,steps:20)
                oval(m,.light,Point(s*0.31,0.14,0.217),Point(0.163,0.089,0.072),tilt:-s*0.64)
            }
            bead(m,.gold,Point(0,0.019,0.164),0.093)
        case .butterfly, .bee:
            let bee = type == .bee
            for s in sides {
                for i in 0...1 {
                    let a: Float = i == 0 ? -1 : 1
                    let p = Point(s*(i == 0 ? 0.429:0.353), a*0.137, i == 0 ? 0.350:0.239)
                    let r = Point(i == 0 ? 0.465:0.352, bee ? 0.137:0.205, bee ? 0.048:0.070)
                    let tilt = (i == 0 ? -0.71 : -0.52)*s, yaw = 0.41*s*a
                    oval(m,bee ? .seam:.dark,p,r,tilt:tilt,yaw:yaw,steps:26)
                    oval(m,i == 0 ? .bag:.light,p,r*Point(0.913,0.86,1.28),tilt:tilt,yaw:yaw,steps:26)
                    let spot = p + Point(0.085*s, 0.046*a,0.094)
                    oval(m,bee ? .white:.milk,spot,Point(0.098,0.072,0.052),tilt:tilt,yaw:yaw)
                    if !bee { bead(m,.gold,spot + Point(-0.088*s,-0.096*a,0.032),0.037) }
                }
            }
            oval(m,bee ? .gold:.dark,Point(0,0,0.103),Point(0.108,0.226,0.104))
        case .bat:
            for s in sides {
                // Arched leading edge and two scallops in the trailing edge.
                loft(m.bone,steps:44,rings:20,ink:Ink.bag.rawValue) { x,y,z in
                    let t = (x*s+1)*0.5
                    let arch = 0.435*sin(Float.pi*t*0.87)
                    let fold = 0.117*abs(sin(Float.pi*t*2.7))
                    let h = arch - 0.36*t + 0.280*y + fold*(1-y)*0.5
                    return m.point(Point(s*(0.069+0.837*t),0.133*y+0.050*z,0.116+0.23*t+h))
                }
                rod(m,.seam,Point(0.054*s,0,0.081),Point(0.298*s,0.114,0.497),0.04)
                for k in 1...2 {
                    let t = Float(k)/2.7
                    let pos = Point(s*(0.069+0.837*t),-0.11,0.116-0.13*t+0.435*sin(.pi*t*0.87)-0.254)
                    rod(m,.seam,Point(0.298*s,0.114,0.497),pos,0.023)
                }
            }
        case .windup:
            oval(m,.seam,Point(0,0,0.082),Point(0.186,0.175,0.086),box:0.64)
            rod(m,.bag,Point(0,0,0.072),Point(0,0,0.436),0.066)
            for s in sides {
                loop(m,.bag,radius:0.054,steps:34) { a in Point(s*0.151 + 0.16*cos(a),0,0.462+0.148*sin(a)) }
            }
            oval(m,.light,Point(0,0,0.188),Point(0.092,0.092,0.049))
        case .ladybug:
            oval(m,.dark,Point(0,0,0.035),Point(0.408,0.36,0.157),steps:28)
            for s in sides {
                oval(m,.bag,Point(s*0.181,0,0.112),Point(0.215,0.337,0.21),steps:28)
                for y: Float in [-0.164,0.147] {
                    oval(m,.dark,Point(0.20*s,y,0.294),Point(0.065,0.065,0.032))
                }
                oval(m,.dark,Point(0.341*s,0,0.236),Point(0.070,0.077,0.043),tilt:s*0.84)
            }
            oval(m,.dark,Point(0,-0.216,0.152),Point(0.173,0.139,0.116))
        case .dino:
            oval(m,.seam,Point(0,0.04,0.001),Point(0.192,0.41,0.147))
            for k in 0...2 {
                let t=Float(k)
                loft(m.bone,steps:20,rings:16,ink:(k==1 ? Ink.light:Ink.bag).rawValue) { x,y,z in
                    let r = 1 - 0.63*z
                    return m.point(Point(0.101*x*r,t*0.226-0.15+0.114*y*r+0.05*z,0.241+z*(k==1 ? 0.307:0.209)))
                }
            }
        case .rocket:
            oval(m,.seam,Point(0,0.004,0.081),Point(0.335,0.224,0.128),box:0.55)
            for s in sides {
                let dx = s*0.228
                oval(m,.bag,Point(dx,0,0.214),Point(0.146,0.33,0.14),box:0.67,steps:24)
                oval(m,.milk,Point(dx,0.119,0.212),Point(0.152,0.039,0.148),box:0.76)
                oval(m,.red,Point(dx,-0.223,0.21),Point(0.133,0.145,0.133))
                oval(m,.dark,Point(dx,0.312,0.212),Point(0.116,0.069,0.116),box:0.79)
                oval(m,.orange,Point(dx,0.366,0.212),Point(0.081,0.034,0.081))
                oval(m,.gold,Point(dx,0.396,0.212),Point(0.054,0.018,0.054))
            }
            pin(m,.gold,Point(0,-0.193,0.157),0.086)
        case .bear:
            oval(m,.navy,Point(0,0.012,0.107),Point(0.316,0.213,0.189),box:0.64,steps:24)
            oval(m,.sky,Point(0,0.169,0.165),Point(0.24,0.074,0.103),box:0.59)
            bead(m,.bag,Point(0,0.021,0.339),0.221,steps:26)
            for s in sides {
                bead(m,.bag,Point(0.163*s,0.035,0.490),0.088)
                bead(m,.light,Point(0.163*s,-0.006,0.494),0.055)
                bead(m,.dark,Point(0.088*s,-0.18,0.387),0.026)
                oval(m,.bag,Point(0.212*s,-0.145,0.237),Point(0.073,0.102,0.074))
            }
            oval(m,.milk,Point(0,-0.185,0.318),Point(0.106,0.052,0.073))
            oval(m,.cocoa,Point(0,-0.235,0.346),Point(0.046,0.022,0.030))
        case .gift:
            oval(m,.bag,Point(0,0,0.141),Point(0.283,0.249,0.184),box:0.34,steps:28)
            oval(m,.light,Point(0,0,0.323),Point(0.301,0.261,0.067),box:0.34,steps:28)
            oval(m,.gold,Point(0,0,0.184),Point(0.055,0.268,0.218),box:0.36)
            oval(m,.gold,Point(0,0,0.184),Point(0.31,0.054,0.218),box:0.36)
            for s in sides {
                loop(m,.gold,radius:0.031,steps:26) { a in
                    Point(0.109*s+0.101*cos(a),0,0.478+0.056*sin(a)+0.047*s*cos(a))
                }
            }
            bead(m,.red,Point(0,0,0.435),0.058)
        case .sack, .sleigh, .snow, .canes, .wreath, .stocking:
            christmasPack(type,m)
        case .teapot, .mail, .stereo, .bouquet, .scope, .bedroll:
            collectionPack(type,m)
        }
    }
}

extension PetTrim {
    /// Turn the brim and crown around the same measured attachment used
    /// by hats on folded ears, floppy ears and long-eared pets.
    mutating func collectionHat(_ type: PetFinish.Hat, _ m: Mount) {
        switch type {
        case .teacup:
            // Shallow saucer, foot ring and a curved porcelain bowl.
            oval(m,.brim,Point(0,0,0.031),Point(0.319,0.295,0.064),box:0.68,steps:28)
            oval(m,.milk,Point(0,0,0.08),Point(0.376,0.347,0.049),steps:32)
            oval(m,.gold,Point(0,0,0.118),Point(0.139,0.139,0.056),box:0.5)
            loop(m,.gold,radius:0.030,steps:26) { a in
                Point(0.238+0.115*cos(a),0.0,0.248+0.081*sin(a))
            }
            loft(5,steps:36,rings:18,ink:Ink.hat.rawValue) { x,y,z in
                let h = Self.raised(z,0.65)
                let flare = 0.224 + 0.069*h
                return m.point(Point(flare*Self.raised(x,0.68),flare*Self.raised(y,0.68),0.235+0.136*h))
            }
            oval(m,.milk,Point(0,0,0.344),Point(0.263,0.263,0.025),box:0.47,steps:28)
            oval(m,.cocoa,Point(0,0,0.365),Point(0.215,0.215,0.014),steps:28)
            pin(m,.milk,Point(-0.023,-0.217,0.246),0.070,heart:true)
        case .post:
            oval(m,.dark,Point(0,-0.174,0.031),Point(0.373,0.352,0.048),steps:30)
            oval(m,.brim,Point(0,0,0.082),Point(0.364,0.346,0.129),box:0.46,steps:30)
            oval(m,.hat,Point(0,-0.025,0.187),Point(0.439,0.416,0.16),box:0.76,steps:32)
            loop(m,.gold,radius:0.017,steps:40,flat:true) { a in
                Point(0.365*cos(a),0.353*sin(a)-0.012,0.08)
            }
            oval(m,.gold,Point(0,-0.43,0.19),Point(0.105,0.036,0.091),steps:24)
            oval(m,.milk,Point(0,-0.462,0.19),Point(0.075,0.009,0.046),box:0.24)
            for s: Float in [-1,1] {
                rod(m,.red,Point(0,-0.477,0.181),Point(0.067*s,-0.477,0.223),0.009)
            }
        case .vinyl:
            oval(m,.brim,Point(0,0,0.061),Point(0.363,0.334,0.109),box:0.55,steps:28)
            oval(m,.hat,Point(0,0,0.113),Point(0.414,0.388,0.095),box:0.69,steps:28)
            oval(m,.dark,Point(0,0,0.184),Point(0.389,0.389,0.04),box:0.61,steps:32)
            for i in 0..<2 {
                let radius: Float = 0.228 + Float(i)*0.071
                loop(m,.navy,radius:0.009,steps:32,flat:true) { a in
                    Point(radius*cos(a),radius*sin(a),0.217)
                }
            }
            oval(m,.gold,Point(0,0,0.217),Point(0.143,0.143,0.021),steps:28)
            bead(m,.milk,Point(0,0,0.239),0.031)
            // Two eighth notes are attached to the centre post.
            for s: Float in [-1,1] {
                oval(m,.dark,Point(0.105*s-0.058,-0.053,0.287+0.022*s),Point(0.079,0.044,0.06),tilt:-0.34)
                rod(m,.dark,Point(0.105*s,-0.051,0.295+0.022*s),Point(0.105*s,-0.051,0.492+0.022*s),0.026)
            }
            rod(m,.dark,Point(-0.105,-0.051,0.468),Point(0.105,-0.051,0.516),0.043)
        case .tulip:
            oval(m,.leaf,Point(0,0,0.057),Point(0.319,0.309,0.1),steps:24)
            for s: Float in [-1,1] {
                oval(m,.leaf,Point(0.254*s,-0.032,0.16),Point(0.094,0.13,0.202),tilt:1.09*s)
            }
            for i in 0..<5 {
                let a = 2*Float.pi*Float(i)/5
                let u = cos(a), v = sin(a)
                loft(5,steps:18,rings:12,ink:Ink.hat.rawValue) { x,y,z in
                    let radial = 0.134 + 0.089*x + 0.057*z
                    let tangent = 0.185*y*(1-0.24*z)
                    let high = 0.294 + z*0.213 + 0.028*x
                    return m.point(Point(u*radial-v*tangent,u*tangent+v*radial,high))
                }
            }
            oval(m,.gold,Point(0,-0.014,0.36),Point(0.134,0.134,0.091))
        case .planet:
            oval(m,.brim,Point(0,0,0.022),Point(0.248,0.234,0.092),steps:24)
            oval(m,.hat,Point(0,0,0.246),Point(0.26,0.26,0.241),steps:32)
            for i in 0..<2 {
                let w: Float = 0.372 + Float(i)*0.083
                let k: Float = i == 0 ? 0.039 : 0.016
                loop(m,i == 0 ? .gold : .milk,radius:k,steps:44,flat:true) { a in
                    Point(w*cos(a),0.924*w*sin(a),0.237-0.382*w*cos(a))
                }
            }
            bead(m,.sky,Point(-0.366,-0.212,0.378),0.074)
            pin(m,.milk,Point(0.046,-0.221,0.356),0.056)
        case .trail:
            loft(5,steps:36,rings:14,ink:Ink.hat.rawValue) { x,y,z in
                m.point(Point(0.492*x,0.483*y,0.026+0.043*z+0.056*x*x))
            }
            oval(m,.hat,Point(0,0,0.174),Point(0.319,0.319,0.196),box:0.7,steps:28)
            oval(m,.leaf,Point(0,0,0.105),Point(0.331,0.322,0.072),box:0.47,steps:28)
            oval(m,.gold,Point(-0.058,-0.304,0.136),Point(0.080,0.028,0.080))
            oval(m,.milk,Point(-0.058,-0.329,0.136),Point(0.057,0.017,0.057))
            oval(m,.red,Point(-0.058,-0.349,0.136),Point(0.017,0.009,0.047),tilt:0.55)
            oval(m,.leaf,Point(0.25,-0.068,0.318),Point(0.078,0.042,0.196),tilt:0.44)
            rod(m,.wheat,Point(0.161,-0.105,0.137),Point(0.303,-0.105,0.454),0.012)
        default: break
        }
    }

    /// The same two straps take the weight of each bundle. The mount
    /// moves with the shoulder, so a back accessory never follows the tail.
    mutating func collectionPack(_ type: PetFinish.Back, _ m: Mount) {
        for s: Float in [-1,1] {
            oval(m,.seam,Point(0.161*s,0,-0.016),Point(0.080,0.231,0.103),box:0.61)
        }
        switch type {
        case .teapot:
            oval(m,.seam,Point(0,0,0.061),Point(0.243,0.204,0.077),box:0.58)
            loop(m,.bag,radius:0.044,steps:32) { a in
                Point(-0.27+0.162*cos(a),0,0.221+0.14*sin(a))
            }
            loft(m.bone,steps:20,rings:18,ink:Ink.bag.rawValue) { x,y,z in
                let k = 0.5+0.5*Self.raised(z,0.68)
                let r = (0.137-0.079*k)*(1-0.56*k+0.61*k*k)
                let px = 0.143+0.345*k
                return m.point(Point(px+0.54*x*r,y*r,0.186+0.128*k+0.147*k*k-0.82*x*r))
            }
            oval(m,.gold,Point(0.471,0,0.426),Point(0.074,0.073,0.028),tilt:0.74)
            oval(m,.bag,Point(0,0,0.213),Point(0.30,0.254,0.19),box:0.92,steps:30)
            oval(m,.milk,Point(0,0,0.358),Point(0.225,0.181,0.042),steps:24)
            oval(m,.light,Point(0,0,0.396),Point(0.208,0.169,0.061),steps:24)
            bead(m,.gold,Point(0,0,0.465),0.06)
            pin(m,.milk,Point(0,0.25,0.235),0.105,heart:true)
        case .mail:
            oval(m,.seam,Point(0,0,0.124),Point(0.349,0.202,0.176),box:0.4,steps:26)
            oval(m,.bag,Point(0,0.076,0.126),Point(0.347,0.197,0.174),box:0.4,steps:26)
            // A sealed envelope stands out of the side pocket.
            oval(m,.milk,Point(0.035,0.011,0.344),Point(0.258,0.04,0.157),tilt:0.161,box:0.24,steps:24)
            for s: Float in [-1,1] {
                rod(m,.rose,Point(0.035,0.056,0.319),Point(0.048+0.222*s,0.056,0.465-0.035*s),0.012)
            }
            bead(m,.red,Point(0.035,0.05,0.323),0.047)
            oval(m,.light,Point(0,0.238,0.219),Point(0.353,0.08,0.102),box:0.49,steps:26)
            oval(m,.seam,Point(0,0.310,0.169),Point(0.062,0.018,0.142),box:0.53)
            oval(m,.gold,Point(0,0.323,0.137),Point(0.057,0.018,0.055),box:0.39)
            bead(m,.seam,Point(0,0.342,0.138),0.019)
        case .stereo:
            oval(m,.seam,Point(0,0,0.178),Point(0.377,0.172,0.207),box:0.34,steps:30)
            oval(m,.bag,Point(0,0.051,0.185),Point(0.37,0.157,0.196),box:0.38,steps:28)
            for s: Float in [-1,1] {
                let x = 0.213*s
                oval(m,.dark,Point(x,0.191,0.162),Point(0.122,0.044,0.122),steps:22)
                oval(m,.light,Point(x,0.22,0.162),Point(0.091,0.031,0.091))
                oval(m,.dark,Point(x,0.241,0.162),Point(0.065,0.031,0.065))
                bead(m,.gold,Point(x,0.26,0.162),0.034)
                rod(m,.dark,Point(x,-0.01,0.351),Point(x,-0.01,0.48),0.031)
                bead(m,s > 0 ? .rose : .sky,Point(0.282*s,0.036,0.385),0.037)
            }
            rod(m,.dark,Point(-0.22,-0.01,0.48),Point(0.22,-0.01,0.48),0.032)
            oval(m,.dark,Point(0,0.21,0.281),Point(0.083,0.015,0.044),box:0.46)
            rod(m,.sky,Point(-0.051,0.229,0.289),Point(0.042,0.229,0.289),0.009)
        case .bouquet:
            loft(m.bone,steps:28,rings:14,ink:Ink.bag.rawValue) { x,y,z in
                let k = Self.raised(z,0.41)
                return m.point(Point((0.295+0.06*k)*Self.raised(x,0.55),
                                     (0.217+0.029*k)*Self.raised(y,0.55),0.097+0.166*k))
            }
            for i in 0..<3 {
                let n = Float(i)
                loop(m,i == 2 ? .seam : .light,radius:0.023,steps:38,flat:true) { a in
                    Point((0.279+0.032*n)*cos(a),(0.214+0.015*n)*sin(a),0.066+0.079*n)
                }
            }
            for i in 0..<3 {
                let s = Float(i)-1
                let p = Point(0.218*s,0.044*s,0.498-0.102*abs(s))
                rod(m,.leaf,Point(0.124*s,-0.055,0.137),p,0.026)
                oval(m,.leaf,p+Point(0.06,0,-0.092),Point(0.105,0.041,0.034),tilt:-0.58)
                for j in 0..<5 {
                    let a = 2*Float.pi*Float(j)/5
                    let q = Point(0.067*cos(a),0,0.067*sin(a))
                    oval(m,[.red,.milk,.rose][i],p+q,Point(0.066,0.043,0.059),steps:12)
                }
                bead(m,.gold,p+Point(0,0.035,0),0.049,steps:12)
                bead(m,.gold,p-Point(0,0.035,0),0.049,steps:12)
            }
        case .scope:
            oval(m,.seam,Point(0,0,0.08),Point(0.315,0.19,0.136),box:0.48)
            oval(m,.bag,Point(0,0.058,0.097),Point(0.308,0.182,0.121),box:0.47)
            pin(m,.gold,Point(0,0.239,0.121),0.079)
            rod(m,.gold,Point(0,0,0.125),Point(0,0,0.347),0.051)
            let axis = Point(0.895,0.0,0.446)
            let at = Point(0,0,0.354)
            rod(m,.gold,at-axis*0.31,at+axis*0.20,0.091)
            rod(m,.dark,at-axis*0.366,at-axis*0.311,0.101)
            rod(m,.bag,at-axis*0.061,at+axis*0.277,0.124)
            rod(m,.gold,at+axis*0.24,at+axis*0.294,0.142)
            oval(m,.sky,at+axis*0.366,Point(0.042,0.109,0.109),tilt:-0.462,steps:24)
            bead(m,.milk,at+axis*0.382+Point(0,0.049,0.062),0.026)
        case .bedroll:
            oval(m,.bag,Point(0,-0.028,0.109),Point(0.332,0.219,0.155),box:0.39,steps:26)
            oval(m,.light,Point(0,0.148,0.109),Point(0.303,0.118,0.115),box:0.43,steps:28)
            oval(m,.wheat,Point(0,-0.02,0.321),Point(0.396,0.132,0.134),box:0.56,steps:28)
            for s: Float in [-1,1] {
                oval(m,.cocoa,Point(0.18*s,-0.02,0.32),Point(0.039,0.145,0.146),box:0.60)
                oval(m,.cocoa,Point(0.18*s,0.208,0.147),Point(0.036,0.064,0.148),box:0.46)
                oval(m,.gold,Point(0.18*s,0.268,0.134),Point(0.044,0.016,0.055),box:0.33)
                oval(m,.cocoa,Point(0.388*s,-0.02,0.32),Point(0.009,0.073,0.075))
                oval(m,.wheat,Point(0.399*s,-0.02,0.32),Point(0.011,0.052,0.054))
                bead(m,.cocoa,Point(0.402*s,-0.02,0.32),0.024)
            }
        default: break
        }
    }
}

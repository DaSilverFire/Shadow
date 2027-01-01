import Foundation
import ShadowCore
import simd

/// A set only changes the outfit. All pieces can then be mixed, removed,
/// and dyed individually. The saved profile needs no seasonal flag.
enum ChristmasLook: String, CaseIterable {
    case santa = "Santa", deer = "Reindeer", elf = "Elf", snow = "Snowman"
    case ginger = "Gingerbread", tree = "Christmas tree"

    var clothes: PetFinish {
        var item = PetFinish()
        switch self {
        case .santa:
            item.wardrobe.hat = .santa
            item.wardrobe.clothes = .claus
            item.wardrobe.glasses = .round
            item.wardrobe.back = .sack
        case .deer:
            item.wardrobe.hat = .deer
            item.wardrobe.clothes = .nordic
            item.wardrobe.glasses = .rudolf
            item.wardrobe.back = .sleigh
            item.wear = .collar
            item.fabric = 0x148153
            item.charm = .bell
        case .elf:
            item.wardrobe.hat = .elf
            item.wardrobe.clothes = .elf
            item.wardrobe.back = .gift
        case .snow:
            item.wardrobe.hat = .frost
            item.wardrobe.clothes = .snow
            item.wardrobe.back = .snow
            item.wear = .scarf
            item.fabric = 0xe72335
            item.pattern = .plain
        case .ginger:
            item.wardrobe.hat = .cookie
            item.wardrobe.clothes = .icing
            item.wardrobe.glasses = .candy
            item.wardrobe.back = .canes
        case .tree:
            item.wardrobe.hat = .pine
            item.wardrobe.clothes = .tinsel
            item.wardrobe.back = .wreath
            item.wear = .bow
        }
        return item
    }
}

/// Presets use the ordinary saved pieces. There are no all-or-nothing
/// costumes or extra profile fields, so a single item can be swapped later.
struct OutfitSet: Identifiable {
    enum Collection: String, CaseIterable {
        case fresh = "Everyday", christmas = "Christmas", newYear = "New Year", gala = "Gala"

        var outfits: [OutfitSet] {
            switch self {
            case .fresh: return OutfitSet.fresh
            case .christmas: return OutfitSet.winter
            case .newYear: return OutfitSet.newYear
            case .gala: return OutfitSet.gala
            }
        }

        var symbol: String {
            switch self {
            case .fresh: return "hanger"
            case .christmas: return "snowflake"
            case .newYear: return "sparkles"
            case .gala: return "party.popper.fill"
            }
        }

        /// A match takes precedence over the seasonal suggestion. Only the
        /// initially visible page changes. Every look stays available year round.
        static func suggested(for finish: PetFinish, at date: Date = Date(), zone: TimeZone = .current) -> Self {
            if finish.pieceKeys.isEmpty, let match = allCases.first(where: { page in
                page.outfits.contains { finish.withOutfit($0.clothes) == finish }
            }) { return match }
            var calendar = Calendar(identifier: .gregorian)
            calendar.timeZone = zone
            let parts = calendar.dateComponents([.month, .day], from: date)
            guard let day = parts.day else { return .fresh }
            return (parts.month == 12 && day >= 26) || (parts.month == 1 && day <= 7) ? .gala : .fresh
        }
    }
    let id: String
    let clothes: PetFinish

    private init(_ name: String, _ outfit: PetFinish) {
        id = name
        clothes = outfit
    }
    private init(_ name: String, _ hat: PetFinish.Hat, _ cloth: PetFinish.Clothes,
                 _ frame: PetFinish.Eyewear, _ back: PetFinish.Back) {
        var outfit = PetFinish()
        outfit.wardrobe.hat = hat
        outfit.wardrobe.clothes = cloth
        outfit.wardrobe.glasses = frame
        outfit.wardrobe.back = back
        self.init(name,outfit)
    }
    static let fresh: [Self] = [
        Self("Tea time", .teacup, .cafe, .sugar, .teapot),
        Self("Air mail", .post, .courier, .wings, .mail),
        Self("Record shop", .vinyl, .spectrum, .remix, .stereo),
        Self("In bloom", .tulip, .meadow, .vine, .bouquet),
        Self("Stargazer", .planet, .comet, .astral, .scope),
        Self("Trail guide", .trail, .quilt, .peak, .bedroll),
    ]
    static let winter = ChristmasLook.allCases.map { Self($0.rawValue, $0.clothes) }

    private static func party(
        _ name: String, hat: (PetFinish.Hat, UInt32?) = (.none, nil),
        coat: (PetFinish.Clothes, UInt32?) = (.none, nil),
        glasses: (PetFinish.Eyewear, UInt32?) = (.none, nil), back: (PetFinish.Back, UInt32?) = (.none, nil),
        neck: (PetFinish.Wear, UInt32, PetFinish.Charm)? = nil
    ) -> Self {
        var outfit = PetFinish()
        var pieces = PetFinish.Wardrobe()
        pieces.hat = hat.0
        pieces.hatTint = hat.1
        pieces.clothes = coat.0
        pieces.clothTint = coat.1
        pieces.glasses = glasses.0
        pieces.eyeTint = glasses.1
        pieces.back = back.0
        pieces.backTint = back.1
        outfit.wardrobe = pieces
        if let neck { (outfit.wear, outfit.fabric, outfit.charm) = neck }
        return Self(name, outfit)
    }

    static let newYear: [Self] = [
        party("Confetti", hat: (.party, 0x26cec8), coat: (.stars, 0xca367c),
              glasses: (.star, 0xffd04a), back: (.gift, 0x754bd6)),
        party("Midnight", hat: (.top, 0x453574), coat: (.tux, 0x253056),
              glasses: (.monocle, 0xffd172), back: (.windup, 0xf6ae44), neck: (.bow, 0xffc44b, .disc)),
        party("Skyrocket", hat: (.planet, 0x577cff), coat: (.comet, 0x182f61), back: (.rocket, 0x34c6da)),
        party("Encore", hat: (.propeller, 0xff922b), coat: (.spectrum, 0x3d2474),
              glasses: (.remix, 0xff508a), back: (.stereo, 0x2fbfaf)),
        party("Jubilee", hat: (.crown, 0xffc447), coat: (.tinsel, 0x127664),
              back: (.angel, 0xfff0ca), neck: (.collar, 0xb92650, .bell)),
        party("First light", hat: (.ribbon, 0xff6a60), coat: (.meadow, 0x278a85), back: (.bouquet, 0xffb55a)),
    ]

    static let gala: [Self] = [
        party("Ball drop", hat: (.fireworks, nil), coat: (.gala, nil), glasses: (.year, nil)),
        party("Night sky", hat: (.sparkler, nil), coat: (.comet, 0x202b63), back: (.confetti, nil)),
        party("Liftoff", coat: (.spectrum, 0x372663), glasses: (.year, 0x42e4de), back: (.firework, nil)),
        party("Last chime", hat: (.top, 0x453574), coat: (.gala, nil), neck: (.collar, 0x7d284d, .clock)),
        party("Rose gold", hat: (.fireworks, 0xff9284), coat: (.gala, 0xf78576), back: (.confetti, 0xb43470)),
        party("Finale", hat: (.sparkler, 0x324960), glasses: (.year, nil), back: (.firework, 0x18a897),
              neck: (.collar, 0x124d61, .clock)),
    ]
}

extension PetFinish {
    /// Midnight is a shortcut for two existing fields. A plain collar
    /// deselects the clock without changing a different tag or the fabric.
    enum NeckChoice: Hashable {
        case standard(Wear), midnight
        static let all = Wear.allCases.map(Self.standard) + [.midnight]

        var label: String {
            switch self {
            case .standard(let item): return String(describing: item).capitalized
            case .midnight: return "Midnight"
            }
        }
    }

    var neckChoice: NeckChoice {
        get { wear == .collar && charm == .clock ? .midnight : .standard(wear) }
        set {
            switch newValue {
            case .midnight:
                wear = .collar
                charm = .clock
            case .standard(let item):
                wear = item
                if item == .collar && charm == .clock { charm = .disc }
            }
        }
    }

    func withOutfit(_ outfit: Self) -> Self {
        var next = self
        next.wear = outfit.wear
        next.charm = outfit.charm
        next.fabric = outfit.fabric
        next.pattern = outfit.pattern
        var w = outfit.wardrobe
        let features = wardrobe
        w.face = features.face
        w.ears = features.ears
        w.tail = features.tail
        w.mark = features.mark
        w.markTint = features.markTint
        next.wardrobe = w
        return next
    }
}

extension PetTrim {
    private func winterHatMount(_ m: Mount) -> Mount {
        Mount(bone:m.bone, at:m.at+Point(0,-0.056,-0.027), scale:m.scale, tilt:0.056, pitch:0.174)
    }
    mutating func holly(_ m: Mount, _ p: Point, _ k: Float) {
        for s: Float in [-1,1] {
            let leaf = p + k*Point(s*0.064,0,0.047)
            oval(m,.leaf,leaf,k*Point(0.103,0.028,0.047),tilt:-0.54*s)
            bead(m,.red,p+k*Point(0.037*s,-0.031,0),k*0.045)
        }
        bead(m,.red,p+k*Point(0,-0.045,0.055),k*0.039)
    }

    mutating func christmasHat(_ type: PetFinish.Hat, _ mount: Mount) {
        let m = winterHatMount(mount)
        let sides: [Float] = [-1,1]
        switch type {
        case .santa, .elf:
            let elf = type == .elf
            // A soft stocking cap. The center line bends over the ear,
            // with a short downturned tip under the bell or pom-pom.
            loft(5,steps:40,rings:28,ink:Ink.hat.rawValue) { x,y,z in
                let t = (z+1)*0.5
                let s = (0.413-0.376*t)*pow(max(0.0001,1-z*z),-0.42)
                let h = -0.012 + t*0.826 - 0.474*t*t*t*t
                let flip: Float = elf ? -1:1
                let bend = flip*0.425*t*t*t
                return m.point(Point(x*s+bend,y*s*0.95,h-0.69*x*s*t*t*flip))
            }
            if elf {
                loft(5,steps:64,rings:16,ink:Ink.red.rawValue) { x,y,z in
                    let a = atan2(y,x)
                    let points = 0.119*pow(max(0,cos(8*a)),1.4)
                    let r = (0.406-0.023*z)*pow(max(0.016,1-z*z),-0.295)
                    return m.point(Point(r*x,0.94*r*y,0.074+0.085*z+points*(1-z*z)))
                }
                for i in 0..<8 {
                    let a=Float(i)*Float.pi/4
                    bead(m,.gold,Point(0.406*sin(a),-0.385*cos(a),0.189),0.029,steps:10)
                }
                bead(m,.gold,Point(-0.419,-0.024,0.314),0.107,steps:20)
                oval(m,.cocoa,Point(-0.419,-0.024,0.3),Point(0.11,0.108,0.014))
                bead(m,.dark,Point(-0.419,-0.116,0.271),0.017)
            } else {
                loft(5,steps:64,rings:16,ink:Ink.milk.rawValue) { x,y,z in
                    let r = 0.435 + 0.009*cos(16*atan2(y,x))
                    return m.point(Point(r*x,0.95*r*y,0.066+0.111*Self.raised(z,0.67)))
                }
                bead(m,.milk,Point(0.424,-0.041,0.306),0.130,steps:24)
                for j in 0..<8 {
                    let a = Float(j)*Float.pi/4
                    bead(m,.milk,Point(0.424+0.090*cos(a),-0.056,0.306+0.088*sin(a)),0.052,steps:12)
                }
            }
        case .deer:
            oval(m,.red,Point(0,0,0.037),Point(0.334,0.291,0.058),box:0.68,steps:28)
            for s in sides {
                let origin = Point(s*0.156,-0.088,0.039)
                let fork = Point(s*0.271,-0.112,0.358)
                let a = Point(s*0.371,-0.076,0.546)
                let b = Point(s*0.151,-0.118,0.481)
                let c = Point(s*0.432,-0.111,0.319)
                let mid = Point(s*0.231,-0.103,0.235)
                rod(m,.hat,origin,fork,0.061)
                bead(m,.hat,fork,0.056)
                rod(m,.hat,fork,a,0.050)
                rod(m,.hat,fork,b,0.048)
                rod(m,.hat,mid,c,0.050)
                for tip in [a,b,c] { bead(m,.hat,tip,0.047) }
            }
            holly(m,Point(-0.182,-0.237,0.114),0.92)
        case .frost:
            oval(m,.brim,Point(0,0,0.051),Point(0.413,0.383,0.046),steps:32)
            oval(m,.hat,Point(0,0,0.237),Point(0.263,0.249,0.209),box:0.42,steps:32)
            oval(m,.red,Point(0,0,0.154),Point(0.281,0.267,0.069),box:0.57,steps:30)
            oval(m,.milk,Point(0,0,0.429),Point(0.263,0.249,0.052),steps:26)
            holly(m,Point(0.123,-0.256,0.159),0.93)
        case .cookie:
            // A gingerbread star with icing and sugar drops.
            for i in 0...1 {
                loft(5,steps:50,rings:12,ink:(i==0 ? Ink.hat:Ink.milk).rawValue) { x,y,z in
                    let a = atan2(y,x)-Float.pi/2
                    let r: Float = (i==0 ? 0.297:0.23)*(1+0.19*cos(5*a))
                    return m.point(Point(x*r,-0.044-Float(i)*0.074-z*(i==0 ? 0.092:0.042),0.264+y*r))
                }
            }
            for s in sides { bead(m,.cocoa,Point(s*0.073,-0.151,0.278),0.028) }
            for i in -2...2 {
                let k = Float(i)
                bead(m,.cocoa,Point(0.025*k,-0.158,0.202+0.005*k*k),0.016,steps:10)
            }
            holly(m,Point(0.14,-0.110,0.392),0.7)
        case .pine:
            for i in 0...2 {
                let base = Float(i)*0.132
                let w = 0.402-Float(i)*0.078
                loft(5,steps:38,rings:16,ink:(i==1 ? Ink.brim:Ink.hat).rawValue) { x,y,z in
                    let r = w*(0.816-0.644*z)
                    return m.point(Point(r*x,r*y,base+0.134+0.153*z))
                }
                for j in 0..<(8-2*i) {
                    let a = 2 * Float.pi * Float(j) / Float(8-2*i) + Float(i)*0.4
                    bead(m,[Ink.red,.gold,.sky,.rose][(j+i)%4],Point(w*sin(a),-w*cos(a),base+0.075),0.042)
                }
            }
            pin(m,.gold,Point(0,-0.046,0.574),0.117)
        default: break
        }
    }

    mutating func christmasPack(_ type: PetFinish.Back, _ m: Mount) {
        let sides: [Float] = [-1,1]
        switch type {
        case .sack:
            oval(m,.bag,Point(0,0,0.127),Point(0.343,0.285,0.234),steps:26)
            oval(m,.bag,Point(0,0,0.343),Point(0.258,0.212,0.077),steps:22)
            loop(m,.gold,radius:0.028,steps:26,flat:true) { a in Point(0.241*cos(a),0.212*sin(a),0.301) }
            for s in sides {
                let p = Point(s*0.132,0,0.415)
                oval(m,s>0 ? .sky:.leaf,p,Point(0.107,0.101,0.131),tilt:s*0.4,box:0.38)
                oval(m,.gold,p,Point(0.029,0.108,0.144),tilt:s*0.4,box:0.46)
            }
            bead(m,.gold,Point(0,0.23,0.286),0.045)
            for s in sides { rod(m,.gold,Point(0,0.23,0.286),Point(s*0.078,0.287,0.143),0.018) }
        case .sleigh:
            oval(m,.bag,Point(0,0,0.184),Point(0.262,0.26,0.103),box:0.49)
            oval(m,.seam,Point(0,0.212,0.23),Point(0.27,0.081,0.163),box:0.51)
            for s in sides {
                let x = 0.198*s
                rod(m,.gold,Point(x,0.301,0.081),Point(x,-0.264,0.081),0.036)
                rod(m,.gold,Point(x,-0.264,0.081),Point(x,-0.32,0.175),0.031)
                bead(m,.gold,Point(x,-0.314,0.197),0.044)
                let p = Point(0.114*s,-0.014,0.312)
                oval(m,s<0 ? .leaf:.navy,p,Point(0.120,0.119,0.104),box:0.45)
                oval(m,.milk,p,Point(0.028,0.122,0.11),box:0.36)
            }
        case .snow:
            bead(m,.bag,Point(0,0,0.147),0.207,steps:24)
            bead(m,.bag,Point(0,0,0.406),0.161,steps:24)
            oval(m,.red,Point(0,0,0.292),Point(0.178,0.177,0.045))
            oval(m,.navy,Point(0,0,0.536),Point(0.187,0.185,0.028))
            oval(m,.navy,Point(0,0,0.581),Point(0.104,0.102,0.084),box:0.5)
            for s in sides {
                bead(m,.dark,Point(0.064*s,-0.144,0.44),0.023)
                rod(m,.cocoa,Point(0.106*s,0,0.162),Point(0.273*s,0.048,0.284),0.018)
                bead(m,.red,Point(0.273*s,0.048,0.284),0.045)
            }
            oval(m,.orange,Point(0,-0.172,0.391),Point(0.034,0.099,0.032))
        case .canes:
            for s in sides {
                let offset = Point(0,-0.047*s,0)
                let stem = Point(0.11*s,0,0.407)+offset
                let base = Point(-0.155*s,0,0.047)+offset
                rod(m,.bag,base,stem,0.049)
                for k in 0..<4 {
                    let t = Float(k)/4
                    rod(m,.milk,base+(stem-base)*(t+0.04),base+(stem-base)*(t+0.107),0.051)
                }
                for i in 0...10 {
                    let a = Float.pi*Float(i)/10
                    let p = stem + Point(s*0.126*(1-cos(a)),0,0.129*sin(a))
                    bead(m,(i/2).isMultiple(of:2) ? .bag:.milk,p,0.052,steps:12)
                }
            }
            holly(m,Point(0,-0.122,0.223),1.08)
        case .wreath:
            for j in 0..<16 {
                let a = Float(j)*Float.pi/8
                let p = Point(0.273*cos(a),0.226*sin(a),0.096)
                bead(m,j.isMultiple(of:2) ? .seam:.bag,p,0.113)
                if j.isMultiple(of:3) { bead(m,j.isMultiple(of:2) ? .gold:.red,p+Point(0,0,0.099),0.048) }
            }
            for s in sides {
                oval(m,.red,Point(s*0.089,0.243,0.196),Point(0.107,0.071,0.077),tilt:-s*0.28,box:0.71)
            }
            bead(m,.gold,Point(0,0.248,0.196),0.064)
        case .stocking:
            oval(m,.bag,Point(0,0,0.232),Point(0.152,0.113,0.215),tilt:0.23,box:0.58)
            oval(m,.bag,Point(-0.137,0,0.116),Point(0.207,0.124,0.115),tilt:0.16)
            bead(m,.milk,Point(-0.252,0,0.148),0.107)
            oval(m,.milk,Point(0.034,0,0.423),Point(0.197,0.163,0.08),tilt:0.23,box:0.67)
            holly(m,Point(0.092,-0.124,0.398),0.7)
        default: break
        }
    }
}

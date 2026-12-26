import ShadowCore

enum Clip: Int32, CaseIterable, Identifiable {
    case idle, walk, run, sit, loading, lie, sleep, wake, left, right, both, spin
    case purr, stretch, meow, roll, wobble, yarn, listen, groom, lower, rise, tiptoe, trot, canter
    case quick, grip, carry, curl, uncurl
    case yawn, scratch, tail, knead, dream, belly, resettle
    case stalk, pounce, type, groove, perk, eat, yum, leap, peek
    case trip, teeter, coin, copter, timber
    case puff, tiny, rear, duck, huddle, star, boop, wonder
    var id: Int32 { rawValue }
    /// What he performs, in the order it is listed. The other clips only join drawings
    /// on the sprite sheets, or need a toy in his paws, and mean nothing by themselves.
    static let shelf: [(String, [Clip])] = [
        ("Everyday", [.idle, .walk, .run, .listen, .tail]),
        ("Reactions", [
            .left, .right, .both, .roll, .spin, .trip, .teeter, .coin, .copter, .timber, .purr, .meow, .stalk, .pounce, .type, .groove, .perk,
            .loading,
        ]),
        ("Gestures", [.puff, .tiny, .rear, .duck, .huddle, .star, .boop, .wonder]),
        ("Rest", [
            .sit, .yawn, .scratch, .groom, .stretch, .knead, .lie, .sleep, .dream, .belly, .resettle, .wake,
        ]),
        ("Play", [.eat, .yum, .leap, .peek]),
    ]
    var spec: SCClipInfo { sc_clip(rawValue) }
    var title: String { String(cString: spec.title) }
    var seconds: Double { spec.seconds }
    var count: Int { Int(spec.frames) }
    var stride: Int { 32 / Int(spec.headings) }
    var poster: Int {
        let t: Double
        switch self {
        case .left, .right, .both: t = 0.23
        case .meow: t = 0.38
        case .spin, .trip, .coin, .copter, .timber: t = 0.70
        case .teeter: t = 0.69
        case .puff, .tiny, .rear, .huddle, .star: t = 0.36
        case .duck: t = 0.32
        case .boop: t = 0.30
        case .stretch, .wake: t = 0.55
        case .roll: t = 0.80
        case .run: t = 0.42
        case .groom: t = 0.30
        case .purr: t = 0.22
        default: t = 0.15
        }
        return scIndex(t)
    }
    func scIndex(_ t: Double) -> Int { Int(sc_frame(rawValue, t)) }
    /// How far through it one frame of the sheet is. A loop never shows its end, as
    /// that is its beginning again.
    func phase(_ index: Int) -> Double {
        Double(index) / Double(spec.loops != 0 ? count : max(1, count - 1))
    }
}

enum Compass {
    static let initials =
        "S SbW SSW SWbS SW SWbW WSW WbS W WbN WNW NWbW NW NWbN NNW NbW N NbE NNE NEbN NE NEbE ENE EbN E EbS ESE SEbE SE SEbS SSE SbE"
        .split(separator: " ").map(String.init)
    static let labels = (0..<32).map { index -> String in
        if index % 4 == 0 {
            return ["Down", "Down left", "Left", "Up left", "Up", "Up right", "Right", "Down right"][
                index / 4]
        }
        return initials[index]
    }
    static func wrapped(_ h: Int) -> Int { (h % 32 + 32) % 32 }
}

import AppKit
import ShadowCore

struct RoamSettings: Codable, Equatable {
    var enabled = true
    var windows = true
    var play = true
    var wallpaper = true
    var fullscreen = true
    // Older profiles have no field for this. Keep default settings portable.
    private var allowMemes: Bool?
    var memes: Bool {
        get { allowMemes ?? true }
        set { allowMemes = newValue ? nil : false }
    }
}

struct RoamMeme: Identifiable, Equatable {
    let id: Int32
    let title: String
    let family: PetSpecies
    let seconds: Double
    static let all: [Self] = (1...sc_roam_meme_count()).map { id in
        Self(id: id, title: String(cString: sc_roam_meme_name(id)),
             family: PetSpecies(SCSpecies(rawValue: UInt32(sc_roam_meme_species(id)))),
             seconds: sc_roam_meme_seconds(id))
    }
}

extension PlayItem {
    var roamID: Int32 {
        let id: SCRoamToy
        switch self {
        case .ball: id = SCRoamBall
        case .food: id = SCRoamFood
        case .bubbles: id = SCRoamBubbles
        case .mouse: id = SCRoamMouse
        case .feather: id = SCRoamFeather
        case .laser: id = SCRoamLaser
        case .butterfly: id = SCRoamButterfly
        case .box: id = SCRoamBox
        }
        return Int32(id.rawValue)
    }
}

extension SCRoamFrame {
    var activity: SCRoamMove { SCRoamMove(rawValue: UInt32(move)) }
    var toyKind: PlayItem? { item == 0 ? nil : PlayItem.allCases.first { $0.roamID == item } }
    var resting: Bool { meme == 0 && (activity == SCRoamWatch || activity == SCRoamPerch || activity == SCRoamNap) }
    var asleep: Bool { clip == Clip.sleep.rawValue }
    var status: String {
        if meme > 0 { return "Performing on the spare screen" }
        switch activity {
        case SCRoamJump: return "Leaping across the spare screen"
        case SCRoamPerch: return "Perched on a window"
        case SCRoamChase: return "Playing with a toy"
        case SCRoamToss: return "Playing ball"
        case SCRoamDive, SCRoamUnder, SCRoamEmerge: return "Behind the wallpaper"
        case SCRoamNap: return "Taking a nap"
        default: return "Exploring the spare screen"
        }
    }
}

/// A session lives on one display. The same path is rehearsed on a simulated
/// desktop in Settings. The preview has its own engine and never sees desktop data.
final class FreeRoam {
    private let route: OpaquePointer
    private var bags: [String: ToyBag] = [:]
    private var pet = ""
    private(set) var current: SCRoamFrame?
    private(set) var covers: [SCDisplay]?
    private(set) var next: PlayItem?
    private var invited: PlayItem?
    private var species: Int32 = -1
    var active: Bool { current != nil }
    init(seed: UInt32 = .random(in: 1...UInt32.max)) {
        route = sc_roam_create(seed)!
    }
    deinit { sc_roam_destroy(route) }

    static func ready(since: Double, from feet: SCPoint, to seat: SCPoint, size: Double) -> Bool {
        size > 0 && since > 2.85 && (since > 8 || hypot(feet.x - seat.x, feet.y - seat.y) < size * 1.8)
    }
    func fits(_ work: SCDisplay, _ size: Double) -> Bool {
        sc_roam_fits(route, work, size) != 0
    }
    func start(_ work: SCDisplay, size: Double, at feet: SCPoint, yaw: Double, pet: String = "",
               movement: SCSpecies? = nil) {
        stop()
        guard size > 0 else { return }
        sc_roam_start(route, work, size, feet, yaw)
        if fits(work, size) {
            self.pet = pet
            species = movement.map { Int32($0.rawValue) } ?? -1
            sc_roam_memes(route, species)
            next = bags[pet, default: ToyBag()].peek()
            // Start on a safe point of the receiving work area even if
            // a trip is interrupted before the first animation update.
            current = sc_roam_advance(route, 0, 1, feet, SCRoamOptions())
        }
    }
    func stop() {
        sc_roam_stop(route)
        current = nil
        species = -1
        invited = nil
        next = nil
        covers = nil
    }
    func asks(_ now: Double) -> Bool { sc_roam_asks(route, now) != 0 }
    func observe(_ windows: [SCRoamSurface], now: Double) {
        guard active else { return }
        covers = windows.prefix(64).compactMap {
            let b = $0.box
            guard b.width > 0, b.height > 0, (b.left+b.top+b.width+b.height).isFinite else { return nil }
            return b
        }
        windows.withUnsafeBufferPointer {
            sc_roam_observe(route, $0.baseAddress, Int32(min(64, $0.count)), now)
        }
    }
    func tryMove(_ move: SCRoamMove, toy: PlayItem? = nil) {
        guard active else { return }
        invited = toy
        sc_roam_try(route, Int32(move.rawValue))
    }
    @discardableResult func tryMeme(_ kind: Int32 = 0) -> Bool {
        guard active, sc_roam_try_meme(route, kind) != 0 else { return false }
        invited = nil
        return true
    }
    func advance(
        _ dt: Double, tempo: Double, attention: SCPoint, settings: RoamSettings, tricks: Bool,
        visitor: SCPoint? = nil
    ) -> SCRoamFrame {
        guard let prior = current else { return SCRoamFrame() }
        sc_roam_memes(route, settings.enabled && settings.memes && tricks ? species : -1)
        let input = SCRoamOptions(
            windows: settings.windows ? 1 : 0, play: settings.play ? 1 : 0,
            wallpaper: settings.wallpaper ? 1 : 0, tricks: tricks ? 1 : 0,
            nextToy: (invited ?? next)?.roamID ?? 0, visiting: visitor == nil ? 0 : 1,
            visitor: visitor ?? SCPoint())
        let frame = sc_roam_advance(route, dt, tempo, attention, input)
        if frame.item != 0 && (prior.item != frame.item || prior.elapsed > frame.elapsed) {
            if invited == nil {
                bags[pet, default: ToyBag()].draw()
                next = bags[pet, default: ToyBag()].peek()
            }
            invited = nil
        }
        current = frame
        return frame
    }
    /// Hand the real engine the last paw position before returning to cursor movement.
    func leave(_ engine: OpaquePointer) {
        guard let end = current else { return }
        stop()
        sc_lure(engine, SCLure())
        sc_enter(engine, end.anchor)
    }
}

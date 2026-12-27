import AppKit
import ShadowCore

/// Notices when the app in front has a cursor of its own, and when that is over.
///
/// Two things give it away while the mouse moves: a cursor that isn't one of the system's,
/// or a pointer that stays where it is, as it does when a game has caught the mouse. Either
/// has to go on for a moment. An app can show a cursor of its own for a second here and
/// there, and he shouldn't run off for that. The more often he had to leave the same app,
/// the longer he waits before he trusts it again.
struct Manners {
    /// Seconds of movement it takes to be sure, and to believe that it is over.
    static let sure = 0.9
    static let over = 2.6
    /// Reports of movement without any, before the mouse counts as caught.
    static let caught = 14

    private(set) var makingWay = false
    private var signs = 0.0
    private var ordinary = 0.0
    private var stuck = 0
    private var app = ""
    private var times: [String: Int] = [:]

    /// Another app is in front now. What the last one did no longer matters.
    mutating func enter(_ name: String) {
        guard name != app else { return }
        app = name
        forget()
    }
    mutating func forget() {
        makingWay = false
        signs = 0
        ordinary = 0
        stuck = 0
    }
    private var patience: Double { min(45, Self.over * pow(2, Double(max(0, (times[app] ?? 0) - 1)))) }

    /// `reports` says how often the mouse has told of movement since the last look, and
    /// `moved` whether the pointer went anywhere. True if the answer has changed.
    mutating func look(
        _ picture: CursorPicture.Kind, moved: Bool, reports: Int, atEdge: Bool, pressed: Bool, elapsed: Double
    ) -> Bool {
        // Dragging a knob holds the pointer, and so does pushing against the edge.
        if moved || atEdge || pressed { stuck = 0 } else { stuck += max(0, reports) }
        let held = stuck >= Self.caught
        // A custom shape can appear over a still pointer. An invisible
        // cursor alone may just mean a movie is playing.
        guard !pressed, moved || (held && reports > 0) || picture == .own
                || (makingWay && picture == .ordinary && !held) else { return false }
        if picture != .ordinary || held {
            signs += elapsed
            ordinary = 0
        } else {
            signs = max(0, signs - 1.5 * elapsed)
            ordinary += elapsed
        }
        if !makingWay, signs >= ((times[app] ?? 0) > 1 ? 0.35 : Self.sure) {
            makingWay = true
            ordinary = 0
            times[app, default: 0] += 1
            return true
        }
        if makingWay, ordinary >= patience {
            makingWay = false
            signs = 0
            return true
        }
        return false
    }
}

/// Where he goes while another app has the pointer. With a display to spare he watches from
/// there, close to the game and out of the way. With only one he has to leave.
struct Retreat: Equatable {
    /// The display he watches from.
    var seat: Int?
    /// Where his paws are to be, and what he turns to.
    var at: SCPoint
    var look: SCPoint
    static func == (a: Retreat, b: Retreat) -> Bool {
        a.seat == b.seat && hypot(a.at.x - b.at.x, a.at.y - b.at.y) < 2
            && hypot(a.look.x - b.look.x, a.look.y - b.look.y) < 2
    }

    static func plan(from here: SCPoint, size: Double, game: Int, displays: [Display],
                     occupied: Set<Int> = []) -> Retreat {
        guard displays.indices.contains(game) else {
            return Retreat(seat: nil, at: SCPoint(x: here.x - 3000, y: here.y), look: here)
        }
        let show = displays[game].limits
        let look = SCPoint(x: show.left + show.width / 2, y: show.top + show.height / 2)
        // The one that is closest to the game, and shares the most of an edge with it.
        let free = displays.indices.filter {
            $0 != game && !occupied.contains($0) && !same(displays[$0].limits, show)
        }
        let seat = free.min { a, b in
            let p = apart(displays[a].limits, show), q = apart(displays[b].limits, show)
            if abs(p.gap - q.gap) > 1 { return p.gap < q.gap }
            return abs(p.shared - q.shared) > 1 ? p.shared > q.shared : a < b
        }
        guard let seat else {
            // Off by the nearer side, and far enough that nothing of him is left to see.
            let left = here.x - show.left < show.width / 2
            let beyond = 2.6 * size
            return Retreat(
                seat: nil, at: SCPoint(x: left ? show.left - beyond : show.left + show.width + beyond, y: here.y),
                look: look)
        }
        let room = displays[seat].open
        let margin = min(0.62 * size, room.width / 2)
        let left = room.left + margin, right = room.left + room.width - margin
        let beside = abs(look.x - room.left - room.width / 2) / (show.width + room.width)
        let above = abs(look.y - room.top - room.height / 2) / (show.height + room.height)
        let x = beside >= above ? (look.x > room.left + room.width / 2 ? right : left) : min(max(look.x, left), right)
        return Retreat(seat: seat, at: SCPoint(x: x, y: room.top + room.height - 0.36 * size), look: look)
    }
    /// Just out of sight, by the side that is nearer to a point on a display.
    static func outside(_ p: SCPoint, on d: SCDisplay, size: Double) -> SCPoint {
        let beyond = 1.7 * size
        return SCPoint(x: p.x - d.left < d.width / 2 ? d.left - beyond : d.left + d.width + beyond, y: p.y)
    }
    private static func same(_ a: SCDisplay, _ b: SCDisplay) -> Bool {
        a.left == b.left && a.top == b.top && a.width == b.width && a.height == b.height
    }
    private static func apart(_ a: SCDisplay, _ b: SCDisplay) -> (gap: Double, shared: Double) {
        let x = min(a.left + a.width, b.left + b.width) - max(a.left, b.left)
        let y = min(a.top + a.height, b.top + b.height) - max(a.top, b.top)
        return (hypot(max(0, -x), max(0, -y)), max(x, y))
    }
}

/// How much is going on in a game: clicks, and keys if he may hear of them. macOS counts
/// both for every app. It is only ever how many, and never which or where.
enum Bustle {
    static func count(keys: Bool) -> UInt32 {
        var sum: UInt32 = 0
        for kind in [CGEventType.leftMouseDown, .rightMouseDown] + (keys ? [.keyDown] : []) {
            sum &+= CGEventSource.counterForEventType(.combinedSessionState, eventType: kind)
        }
        return sum
    }
    /// How often the mouse has said that it moved.
    static var movement: UInt32 {
        CGEventSource.counterForEventType(.combinedSessionState, eventType: .mouseMoved)
    }
    /// The display with most of the largest window of an app. Sizes and owners of windows
    /// can be read without asking, their contents can't.
    static func window(of process: pid_t) -> CGRect? {
        let list =
            CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID)
            as? [[String: Any]] ?? []
        var best = CGRect.null
        for window in list where window[kCGWindowOwnerPID as String] as? pid_t == process {
            guard let box = window[kCGWindowBounds as String] as? NSDictionary,
                let frame = CGRect(dictionaryRepresentation: box),
                (window[kCGWindowAlpha as String] as? Double ?? 1) > 0.05,
                (window[kCGWindowLayer as String] as? Int ?? 0) >= 0
            else { continue }
            if best.isNull || frame.width * frame.height > best.width * best.height { best = frame }
        }
        guard !best.isNull, best.width > 40, best.height > 40 else { return nil }
        return best
    }
    static func display(of process: pid_t, among displays: [Display], ceiling: Double) -> Int? {
        guard let best = window(of: process) else { return nil }
        let share = displays.map { d -> Double in
            let part = d.area(below: ceiling).intersection(best)
            return part.isNull ? 0 : part.width * part.height
        }
        guard let most = share.max(), most > 0 else { return nil }
        return share.firstIndex(of: most)
    }
}

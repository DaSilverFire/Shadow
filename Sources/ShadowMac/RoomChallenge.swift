import AppKit
import ShadowCore

/// Record only completed rounds. Movement and clicks never leave the playfield.
struct PlayRecords {
    private static let key = "play.best.v1"
    private(set) var best: [String: Int] = [:]

    init(store: UserDefaults? = nil) {
        guard let saved = store?.dictionary(forKey: Self.key) else { return }
        for game in RoomGame.allCases {
            let zeroIsValid = game == .bells || game == .stars
            if let value = saved[game.rawValue] as? Int, value >= (zeroIsValid ? 0 : 1), value <= Int(Int32.max) {
                best[game.rawValue] = value
            }
        }
    }
    @discardableResult mutating func save(_ progress: RoundProgress, to store: UserDefaults) -> Bool {
        guard progress.finished else { return false }
        // The menu panel and main window can finish different games while both are open.
        self = Self(store: store)
        let value = progress.result
        let id = progress.game.rawValue
        if let earlier = best[id], earlier <= value { return false }
        best[id] = value
        store.set(best, forKey: Self.key)
        return true
    }
}

extension RoundProgress {
    var result: Int {
        switch game {
        case .toss, .bubbles: return max(1, Int((seconds * 10).rounded()))
        case .find, .bells, .stars, .post: return attempts
        }
    }
}

extension RoomGame {
    func resultLabel(_ n: Int) -> String {
        switch self {
        case .bubbles, .toss: return "\(n / 10).\(n % 10)s"
        case .find: return "\(n) guesses"
        case .bells: return n == 0 ? "Perfect" : n == 1 ? "1 replay" : "\(n) replays"
        case .stars: return n == 0 ? "Perfect" : n == 1 ? "1 miss" : "\(n) misses"
        case .post: return n == 1 ? "1 step" : "\(n) steps"
        }
    }
}

/// AppKit coordinates. All game locations adapt to the live floor size, including in a tear-down
/// or resize between a press and release. The toolbar occupies the top of the playfield.
struct GameBoard {
    let size: CGSize
    var middle: Double { size.width / 2 }
    var ceiling: Double { max(64, size.height - 86) }
    var scale: Double { min(1.24, size.width / 480, ceiling / 215) }
    var pitch: Double { min(173, size.width * 0.28) }
    func lane(_ index: Int) -> CGPoint {
        CGPoint(x: middle + Double(index - 1) * pitch, y: max(34, ceiling * 0.245))
    }
    func nearest(_ x: Double) -> Int {
        x < middle - 0.5 * pitch ? 0 : x > middle + 0.5 * pitch ? 2 : 1
    }
    var strideX: Double { min(123, size.width / 5.45, ceiling / 2.45) }
    var strideY: Double { min(strideX * 0.78, (ceiling - 24) / 3.25) }
    var gardenScale: Double { strideX / 109 }
    func stone(_ index: Int) -> CGPoint {
        CGPoint(x: middle + Double(index % 5 - 2) * strideX,
                y: ceiling * 0.47 + Double(index / 5 - 1) * strideY)
    }
    func near(_ spot: CGPoint, _ p: CGPoint, x: Double, y: Double) -> Bool {
        abs(spot.x - p.x) < x && abs(spot.y - p.y) < y
    }
}

struct GameHint: Equatable {
    var words: String
    var pressed: Int? = nil
    var ready = true
    var directions = [Int]()
}

/// Scoring and sound are coordinated by PlayRounds, as for the original games.
struct GameBeat {
    var sound: PetEffect?
    var mark: CGPoint?
    var point: CGPoint?
    var count = false
}

final class RoomChallenge {
    let game: RoomGame
    let bells = BellSong()
    let stars = StarShower()
    let post = GardenPost()

    init?(_ game: RoomGame) {
        guard [.bells, .stars, .post].contains(game) else { return nil }
        self.game = game
    }

    func animating(reduced: Bool) -> Bool {
        switch game {
        case .bells: return !bells.hint.ready || bells.age < 0.55
        case .stars: return stars.rest > 0 || (stars.started && !reduced)
        default: return post.wait > 0
        }
    }

    func guide(_ board: GameBoard) -> CGPoint {
        switch game {
        case .bells:
            var p = board.lane(bells.lane)
            p.y += min(board.ceiling * 0.27, 56 * board.scale)
            return p
        case .stars:
            var p = board.lane(stars.lane)
            p.y += min(board.ceiling * 0.26, 39 * board.scale)
            return p
        default: return board.stone(post.cell)
        }
    }

    func hint(reduced: Bool) -> GameHint {
        switch game {
        case .bells: return bells.hint
        case .stars: return stars.hint(reduced: reduced)
        default: return post.hint
        }
    }

    func key(at p: CGPoint, in board: GameBoard, event: NSEvent.EventType, reduced: Bool) -> Int? {
        switch game {
        case .bells:
            let i = board.nearest(p.x)
            return event == .leftMouseDown && board.near(board.lane(i), p, x: 48 * board.scale, y: 44 * board.scale) ? i : nil
        case .stars:
            guard event == .leftMouseDown || (!reduced && (event == .mouseMoved || event == .leftMouseDragged)) else { return nil }
            return board.nearest(p.x)
        case .post:
            guard event == .leftMouseDown || event == .leftMouseDragged else { return nil }
            return post.directions.first { direction in
                let next = post.cell + GardenPost.steps[direction]
                return board.near(board.stone(next), p, x: board.strideX * 0.50, y: board.strideY * 0.5)
            }
        default: return nil
        }
    }

    func choose(_ index: Int, in board: GameBoard, reduced: Bool) -> GameBeat {
        switch game {
        case .bells: return bells.choose(index, in: board)
        case .stars: return stars.choose(index, in: board, reduced: reduced)
        case .post: return post.choose(index, in: board, reduced: reduced)
        default: return GameBeat()
        }
    }

    func advance(_ dt: Double, in board: GameBoard, score: Int, reduced: Bool) -> GameBeat {
        switch game {
        case .bells: return bells.advance(dt)
        case .stars: return stars.advance(dt, in: board, score: score, reduced: reduced)
        case .post: return post.advance(dt, score: score)
        default: return GameBeat()
        }
    }
}

/// The pet plays a short motif. Each correct response adds one note.
/// The three keys have both distinct profiles and distinct audible pitches.
final class BellSong {
    static let names = ["Star", "Heart", "Moon"]
    static let notes: [PetEffect] = [.tonic, .third, .fifth]
    private var tune = [Int.random(in: 0...2)]
    private var cursor = 0
    private var nextCue = 0.42
    private var response = false
    private var nextVerse = false
    private var mistake = false
    private(set) var lane = 1
    private(set) var age = 1.0
    var lit: Int? { age < 0.42 ? lane : nil }
    var hint: GameHint {
        let text: String
        if nextVerse { text = "Lovely! One more note…" }
        else if mistake { text = "Listen again" }
        else if response { text = "Your turn · \(cursor + 1) of \(tune.count)" }
        else if let lit { text = "Watch · \(lit + 1) \(Self.names[lit])" }
        else { text = "Watch the bells" }
        return GameHint(words: text, pressed: lit, ready: response)
    }
    init() { extend() }
    private func extend() {
        let previous = tune.last ?? 0
        tune.append((previous + Int.random(in: 1...2)) % 3)
    }
    private func ring(_ i: Int) -> GameBeat {
        age = 0
        lane = i
        return GameBeat(sound: Self.notes[i])
    }
    func advance(_ dt: Double) -> GameBeat {
        age += dt
        guard !response else { return GameBeat() }
        nextCue -= dt
        guard nextCue <= 0 else { return GameBeat() }
        if nextVerse { extend(); nextVerse = false }
        mistake = false
        guard cursor < tune.count else {
            cursor = 0
            response = true
            return GameBeat()
        }
        defer { cursor += 1 }
        nextCue = 0.82
        return ring(tune[cursor])
    }
    func choose(_ index: Int, in board: GameBoard) -> GameBeat {
        guard response && (0...3).contains(index) else { return GameBeat() }
        guard index == tune[cursor] else {
            cursor = 0
            response = false
            mistake = true
            age = 1
            nextCue = 0.58
            return GameBeat(sound: index == 3 ? .rustle : .lowPing, count: true)
        }
        var beat = ring(index)
        cursor += 1
        if cursor == tune.count {
            response = false
            nextVerse = true
            cursor = 0
            nextCue = 1.0
            beat.point = board.lane(index)
        }
        return beat
    }
}

/// Each star starts above a different lane from the basket. Parking the
/// pointer in one place can't complete a round by itself.
final class StarShower {
    private(set) var lane = 1
    private(set) var lucky = [0, 2].randomElement()!
    private(set) var rain = 1
    private(set) var progress = 0.0
    private(set) var rest = 0.0
    private(set) var missed = false
    private(set) var started = false
    private(set) var basket = 1.0
    private var from = 1.0
    private var slide = 1.0

    func hint(reduced: Bool) -> GameHint {
        let text: String
        if rest > 0 { text = missed ? "Just missed!" : "Caught it!" }
        else if reduced || !started { text = "Pick the star · lane \(lucky + 1)" }
        else { text = "Catch stars, avoid rain" }
        return GameHint(words: text, pressed: lane, ready: rest <= 0)
    }

    private func finishFall(_ board: GameBoard) -> GameBeat {
        missed = lane != lucky
        rest = 0.55
        if missed {
            // One miss pauses the shower. A pet left on its own never runs up penalties.
            started = false
            return GameBeat(sound: lane == rain ? .bubble : .lowPing, count: true)
        }
        return GameBeat(sound: .twinkle, point: board.lane(lane))
    }
    func choose(_ index: Int, in board: GameBoard, reduced: Bool) -> GameBeat {
        guard (0..<3).contains(index), rest <= 0 else { return GameBeat() }
        started = true
        if index != lane {
            from = basket
            lane = index
            slide = 0
        }
        if reduced {
            basket = Double(lane)
            return finishFall(board)
        }
        return GameBeat()
    }
    func advance(_ dt: Double, in board: GameBoard, score: Int, reduced: Bool) -> GameBeat {
        slide = min(1, slide + dt * 4.9)
        let ease = slide * slide * (3 - 2 * slide)
        basket = reduced ? Double(lane) : from + (Double(lane) - from) * ease
        if rest > 0 {
            rest = max(0, rest - dt)
            if rest == 0 {
                lucky = (lane + Int.random(in: 1...2)) % 3
                rain = (lucky + Int.random(in: 1...2)) % 3
                progress = 0
            }
        } else if started && !reduced {
            progress = min(1, progress + dt / (2.40 - 0.145 * Double(score)))
            if progress >= 1 { return finishFall(board) }
        }
        return GameBeat()
    }
}

/// Paws travel between adjacent stepping stones. Every board is solvable
/// with the same shortest path length when mirrored for a new round.
final class GardenPost {
    struct Map {
        let start, letter, box: Int
        let flowers: Set<Int>
        func reflected() -> Map {
            func flip(_ i: Int) -> Int { 5 * (i / 5) + (4 - i % 5) }
            return Map(start: flip(start), letter: flip(letter), box: flip(box), flowers: Set(flowers.map(flip)))
        }
    }
    static let maps = [
        Map(start: 0, letter: 11, box: 4, flowers: [6, 8]),
        Map(start: 14, letter: 3, box: 12, flowers: [4, 6, 7, 13]),
        Map(start: 2, letter: 4, box: 10, flowers: [3, 6, 8, 11]),
    ]
    static let steps = [-1, 5, -5, 1]
    let route = maps.map { Bool.random() ? $0 : $0.reflected() }
    private var level = 0
    private var map: Map { route[level] }
    private(set) var carrying = false
    private(set) var wait = 0.0
    private var pending = false
    private var lastMove: Int?
    private(set) var cell = 0
    var letter: Int { map.letter }
    var box: Int { map.box }
    var flowers: Set<Int> { map.flowers }
    var directions: [Int] {
        guard !pending else { return [] }
        return Self.steps.indices.filter { direction in
            let next = cell + Self.steps[direction]
            return (0..<15).contains(next) && abs(next % 5 - cell % 5) <= 1 && !map.flowers.contains(next)
        }
    }
    var hint: GameHint {
        let text = pending ? "Delivered!" : carrying ? "Walk to the mailbox" : "Walk to the letter"
        return GameHint(words: text, pressed: wait > 0 ? lastMove : nil, ready: !pending, directions: directions)
    }
    init() { cell = map.start }
    func choose(_ direction: Int, in board: GameBoard, reduced: Bool) -> GameBeat {
        guard directions.contains(direction) else { return GameBeat() }
        cell += Self.steps[direction]
        lastMove = direction
        wait = reduced ? 0 : 0.26
        if cell == letter && !carrying {
            carrying = true
            return GameBeat(sound: .chime, mark: board.stone(cell), count: true)
        }
        if cell == box && carrying {
            pending = true
            wait = reduced ? 0.48 : 0.85
            return GameBeat(point: board.stone(cell), count: true)
        }
        return GameBeat(sound: .paw, count: true)
    }
    func advance(_ dt: Double, score: Int) -> GameBeat {
        wait = max(0, wait - dt)
        if wait <= 0, pending, route.indices.contains(score) {
            level = score
            carrying = false
            pending = false
            cell = map.start
        }
        return GameBeat()
    }
}

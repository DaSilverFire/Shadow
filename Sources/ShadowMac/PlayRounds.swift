import AppKit
import ShadowCore

enum RoomGame: String, CaseIterable, Identifiable {
    case bubbles, toss, find, bells, stars, post
    var id: Self { self }
    var title: String {
        switch self {
        case .bubbles: return "Bubble Pop"
        case .toss: return "Target Toss"
        case .find: return "Peekaboo"
        case .bells: return "Moon Bells"
        case .stars: return "Star Catch"
        case .post: return "Paw Post"
        }
    }
    var symbol: PlayItem? {
        switch self {
        case .bubbles: return .bubbles
        case .toss: return .ball
        case .find: return .box
        case .bells, .stars, .post: return nil
        }
    }
    var goal: Int {
        switch self {
        case .bubbles: return 12
        case .bells: return 4
        case .stars: return 8
        default: return 3
        }
    }
    var prompt: String {
        switch self {
        case .bubbles: return "Pop twelve bubbles together"
        case .toss: return "Roll the ball through each target"
        case .find: return "Watch the mouse, then pick its box"
        case .bells: return "Watch the bells and echo the tune"
        case .stars: return "Steer the basket under the stars"
        case .post: return "Guide your pet to deliver three letters"
        }
    }
}

struct RoundProgress: Equatable {
    var game: RoomGame
    var score = 0
    var attempts = 0
    var found: Bool?
    var picking = false
    var hint: GameHint?
    var seconds = 0.0
    var finished: Bool { score == game.goal }
}

struct RoomAction: Equatable {
    enum Kind: Equatable {
        case place(PlayItem, CGPoint?)
        case start(RoomGame)
        case finish
        case assist(Int)
        case invite
    }
    let kind: Kind
    let id = UUID()
    init(_ kind: Kind) { self.kind = kind }
}

/// The Play shelf and the pet take turns choosing from the same toys.
/// Positions are in points in an unflipped, local play area.
final class PlayRounds {
    let floor = ToyLayer(frame: .zero)
    let cover = ToyLayer(frame: .zero)
    var report: ((RoundProgress?) -> Void)?
    var selection: ((Set<PlayItem>) -> Void)?
    var notice: ((String) -> Void)?
    var sound: ((PetEffect) -> Void)?
    private(set) var round: RoundProgress? {
        didSet { if oldValue != round { report?(round) } }
    }
    private(set) var active: Set<PlayItem> = [] {
        didSet { if active != oldValue { selection?(active) } }
    }
    private(set) var size = CGSize.zero
    var reduced = false
    var spontaneous = false
    private var autonomy = 0.0
    private(set) var focus: PlayItem?
    private var attention = 0.0
    private var hasArt = false
    private(set) var offered: PlayItem?
    private var bag = ToyBag()
    private var clock = 0.0
    private var played = 0.0
    private(set) var challenge: RoomChallenge?
    private var board: GameBoard { GameBoard(size: size) }
    var guide: CGPoint? {
        guard let challenge, size.width > 120, size.height > 120 else { return nil }
        return challenge.guide(board)
    }
    private var celebrate = 0.0
    private var dragged: PlayItem?
    private var grab = CGPoint.zero
    private var didDrag = false
    private var curtain = 0.0
    private var rowProgress = 0.0
    private var choice = 0
    private var answer = 0
    private var targetDelay = 0.0
    private var previousBall: CGPoint?
    private var priorContact = false
    private(set) var target = CGPoint.zero
    private(set) var runner = CGPoint.zero
    private var direction = 1.0
    private var scurry = CGVector.zero
    private var winding = 0.0
    private var windRest = 0.0
    private var axleTurns = 0.0
    private(set) var feather = CGPoint.zero
    private var perch = CGPoint.zero
    private var sway = CGVector.zero
    private var jingle = 0.0
    private var actionPause = 0.0
    private struct Bubble {
        var point: CGPoint
        var height: Double
        var life: Double
        let phase, radius: Double
        var center: CGPoint { CGPoint(x: point.x, y: point.y + height) }
    }
    private var bubbles: [Bubble] = []
    var bubbleCenters: [CGPoint] { bubbles.map(\.center) }
    private struct Burst {
        var spot: CGPoint
        var time = 0.0
    }
    private var bursts: [Burst] = []
    private var unit: Double { min(1, max(0.66, size.width / 500)) }
    private var safeHeight: Double { max(90, size.height - 88) }
    var playing: Bool { round != nil }
    private var showingBoxes: Bool { round?.game == .find && round?.finished == false }
    private func nextRow(_ elapsed: Double) -> Double {
        let step = reduced ? 1 : min(0.08, max(0, elapsed)) / 0.22
        return min(1, max(0, rowProgress + (showingBoxes ? step : -step)))
    }
    private func rowEase(_ u: Double) -> Double { u * u * (3 - 2 * u) }
    /// Only the pet's floor ends at the far edge of the Peekaboo row.
    /// The engine still gets the real pointer and all three hit targets.
    func petHeight(_ height: Double, elapsed: Double) -> Double {
        let progress = nextRow(elapsed)
        guard progress > 0 else { return height }
        return height - rowEase(progress) * min(height * 0.5, boxCenter(0).y + 16 * unit)
    }
    var needsFrames: Bool {
        if showingBoxes ? rowProgress < 1 : rowProgress > 0 { return true }
        if !bursts.isEmpty || celebrate > 0 { return true }
        if let round, !round.finished {
            if let challenge { return challenge.animating(reduced: reduced) }
            return round.game != .find || !round.picking
        }
        return !active.isEmpty
    }

    func resize(_ next: CGSize) {
        guard next.width > 120, next.height > 120, next != size else { return }
        let previous = size
        size = next
        for v in [floor, cover] { v.frame = CGRect(origin: .zero, size: next) }
        guard previous.width > 0, previous.height > 0 else { return }
        func moved(_ p: CGPoint) -> CGPoint {
            clamp(CGPoint(x: p.x * next.width / previous.width, y: p.y * next.height / previous.height))
        }
        target = moved(target)
        runner = moved(runner)
        perch = moved(perch)
        feather = moved(feather)
        previousBall = nil
        for i in bubbles.indices { bubbles[i].point = moved(bubbles[i].point) }
    }

    func reset() {
        release()
        round = nil
        played = 0
        challenge = nil
        autonomy = 0
        focus = nil
        attention = 0
        offered = nil
        active.removeAll()
        bubbles.removeAll()
        bursts.removeAll()
        celebrate = 0
        windRest = 0
        jingle = 0
        previousBall = nil
        targetDelay = 0
        clearArt()
    }
    func release() {
        dragged = nil
        didDrag = false
    }
    private func clearArt() {
        hasArt = false
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        floor.trim("", to: 0)
        cover.trim("", to: 0)
        CATransaction.commit()
    }
    private func clamp(_ p: CGPoint, margin: Double = 41, headroom: Double = 0) -> CGPoint {
        let edge = min(margin, size.width * 0.3)
        return CGPoint(
            x: min(size.width - edge, max(edge, p.x)),
            y: min(max(25, safeHeight - headroom), max(25, p.y)))
    }
    private func distance(_ a: CGPoint, _ b: CGPoint) -> Double { hypot(a.x - b.x, a.y - b.y) }
    private func input() {
        autonomy = 0
    }
    /// Let the newest invitation lead. If several toys are still out,
    /// revisit them in shelf order instead of staring at one indefinitely.
    private func attend(_ toy: PlayItem?) {
        focus = toy
        attention = 6.5
    }
    private func lookAround(_ dt: Double, toys: Toys) {
        if let held = dragged {
            attend(held)
            return
        }
        if let held = toys.heldItem {
            attend(held)
            return
        }
        guard !playing, !active.isEmpty || !toys.out.isEmpty else {
            focus = nil
            return
        }
        func out(_ item: PlayItem) -> Bool {
            active.contains(item) || item.classic.map { toys.out.contains($0) } == true
        }
        attention -= dt
        if attention > 0, let focus, out(focus) { return }
        let list = PlayItem.allCases.filter(out)
        if let focus, let index = list.firstIndex(of: focus) {
            attend(list[(index + 1) % list.count])
        } else {
            attend(list.first)
        }
    }
    private func burst(_ p: CGPoint) {
        if bursts.count >= 6 { bursts.removeFirst() }
        bursts.append(Burst(spot: p))
    }

    func action(_ kind: RoomAction.Kind, props: PlayProps, toys: Toys, pointer: CGPoint) {
        input()
        switch kind {
        case .place(let toy, let spot):
            if playing { end(props, toys) }
            if let previous = offered {
                if previous != toy { withdraw(previous, toys: toys) }
                offered = nil
            }
            place(toy, at: spot, pointer: pointer, props: props, toys: toys)
        case .start(let game):
            end(props, toys)
            challenge = RoomChallenge(game)
            round = RoundProgress(game: game, hint: challenge?.hint(reduced: reduced))
            props.isHidden = game != .toss
            if game == .bubbles { blow(at: nil, count: 5) }
            if game == .find { hide() }
            if game == .toss { nextTarget(from: props.center) }
        case .finish: end(props, toys)
        case .assist(let n):
            guard let round, !round.finished else { return }
            switch round.game {
            case .bubbles:
                if let i = bubbles.indices.min(by: { bubbles[$0].life > bubbles[$1].life }) { pop(i) }
            case .toss: props.toss(toward: target)
            case .find: pick(n)
            case .bells, .stars, .post: choose(n)
            }
        case .invite:
            guard !playing else { return }
            if let previous = offered { withdraw(previous, toys: toys) }
            let toy = bag.draw()
            if active.contains(toy) || toy.classic.map({ toys.out.contains($0) }) == true { return }
            offered = toy
            place(toy, at: nil, pointer: pointer, props: props, toys: toys)
        }
    }

    func end(_ props: PlayProps, _ toys: Toys) {
        reset()
        props.isHidden = false
        props.setArea(size, reset: true)
        toys.reset()
    }
    private func withdraw(_ item: PlayItem, toys: Toys) {
        if let classic = item.classic {
            toys.putAway(classic)
        } else if item == .bubbles {
            bubbles.removeAll()
        }
        active.remove(item)
    }
    private func place(
        _ item: PlayItem, at position: CGPoint?, pointer: CGPoint, props: PlayProps, toys: Toys
    ) {
        attend(item)
        if let classic = item.classic {
            toys.give(classic, pointer: pointer, at: position)
            return
        }
        let p = clamp(
            position
                ?? CGPoint(
                    x: pointer.x < size.width * 0.5 ? size.width * 0.76 : size.width * 0.24,
                    y: safeHeight * 0.42))
        if item == .ball {
            if let position { props.put(at: position) } else { _ = props.accessibilityPerformPress() }
            return
        }
        if item == .bubbles {
            blow(at: position, count: 5)
            notice?("Pop the bubbles")
            return
        }
        if position == nil && active.contains(item) {
            active.remove(item)
            return
        }
        active.insert(item)
        if item == .mouse {
            sound?(.squeak)
            runner = p
            direction = p.x > size.width / 2 ? -1 : 1
            scurry = .zero
            winding = 0
            windRest = 0.25
            axleTurns = 0
            notice?("Wind-up mouse")
        }
        if item == .feather {
            sound?(.rustle)
            perch = clamp(p, headroom: 40)
            feather = perch
            sway = .zero
            jingle = 0
            notice?("Drag the feather")
        }
    }
    private func blow(at point: CGPoint?, count: Int) {
        active.insert(.bubbles)
        for i in 0..<count where bubbles.count < 12 {
            let r = Double.random(in: 17...26) * unit
            var base =
                point
                ?? CGPoint(
                    x: Double.random(in: 0.14...0.86) * size.width,
                    y: Double.random(in: 0.14...0.51) * safeHeight)
            if count > 1, point != nil {
                base.x += Double(i - 2) * 34 * unit
                base.y += Double(i % 2) * 32 * unit
            }
            base = clamp(base, margin: r + 8, headroom: 45)
            for _ in 0..<8 where bubbles.contains(where: { distance($0.center, base) < 2.1 * r }) {
                base = clamp(
                    CGPoint(
                        x: Double.random(in: 0.12...0.88) * size.width,
                        y: Double.random(in: 0.10...0.58) * safeHeight), margin: r + 8, headroom: 45)
            }
            bubbles.append(
                Bubble(point: base, height: 6, life: 0, phase: Double.random(in: 0...6.28), radius: r))
        }
    }
    private func pop(_ i: Int) {
        guard bubbles.indices.contains(i) else { return }
        let point = bubbles.remove(at: i).center
        if round?.game == .bubbles {
            win(at: point)
        } else {
            sound?(.bubble)
            burst(point)
        }
        if bubbles.isEmpty { active.remove(.bubbles) }
    }
    private func win(at p: CGPoint, cue: PetEffect? = nil) {
        guard var progress = round, !progress.finished else { return }
        progress.score += 1
        sound?(progress.finished ? .chord : (cue ?? (progress.game == .bubbles ? .bubble : .highPing)))
        if progress.finished {
            active.removeAll()
            bubbles.removeAll()
            celebrate = 0.92
            // Keep the last destination until the pet arrives and the confetti settles.
            progress.seconds = played
            for i in 0..<4 {
                burst(
                    CGPoint(
                        x: size.width * (0.18 + Double(i) * 0.21),
                        y: safeHeight * (i % 2 == 0 ? 0.35 : 0.65)))
            }
        } else {
            burst(p)
        }
        round = progress
    }

    // MARK: Peekaboo
    private func hide() {
        choice = -1
        let old = answer
        answer = Int.random(in: 0...2)
        if round?.attempts ?? 0 > 0, old == answer { answer = (answer + 1) % 3 }
        curtain = 0
        round?.found = nil
        round?.picking = false
    }
    func boxCenter(_ i: Int) -> CGPoint {
        CGPoint(x: size.width * (0.22 + Double(i) * 0.28), y: safeHeight * 0.34)
    }
    private func pick(_ index: Int) {
        guard (0..<3).contains(index), round?.picking == true, round?.finished == false else { return }
        choice = index
        let hit = index == answer
        round?.attempts += 1
        round?.picking = false
        round?.found = hit
        curtain = 0
        if hit { win(at: boxCenter(index)) } else { sound?(.lowPing) }
    }
    private func nextTarget(from ball: CGPoint) {
        target = clamp(
            CGPoint(
                x: size.width * (ball.x > size.width / 2 ? 0.23 : 0.77),
                y: safeHeight * Double.random(in: 0.30...0.63)), margin: 68 * unit, headroom: 30)
        priorContact = false
        previousBall = nil
    }

    /// Resolve the same choice whether it came from a painted prop, a
    /// keyboard shortcut or an accessibility button in the shelf.
    private func choose(_ index: Int) {
        guard let challenge, let progress = round, !progress.finished else { return }
        beat(challenge.choose(index, in: board, reduced: reduced))
    }
    private func beat(_ beat: GameBeat) {
        guard let challenge, var progress = round, !progress.finished else { return }
        if beat.count { progress.attempts += 1 }
        let hint = challenge.hint(reduced: reduced)
        if progress.hint != hint || beat.count {
            progress.hint = hint
            round = progress
        }
        if let sound = beat.sound, beat.point == nil { self.sound?(sound) }
        if let mark = beat.mark { burst(mark) }
        if let p = beat.point { win(at: p, cue: beat.sound) }
    }

    // MARK: Direct play
    func handle(_ event: NSEvent, at point: CGPoint) -> PlayProps.Response {
        input()
        if let challenge, !event.modifierFlags.contains(.control),
           let i = challenge.key(at: point, in: board, event: event.type, reduced: reduced) {
            choose(i)
            return .taken
        }
        switch event.type {
        case .leftMouseDown:
            guard !event.modifierFlags.contains(.control) else { return .ignored }
            if let progress = round, progress.game == .find {
                if !progress.finished {
                    for i in 0..<3 where distance(point, boxCenter(i)) < 66 * unit {
                        pick(i)
                        return .tapped
                    }
                }
                return .ignored
            }
            if let i = bubbles.lastIndex(where: { distance(point, $0.center) < $0.radius + 8 }) {
                pop(i)
                return .tapped
            }
            if active.contains(.mouse), distance(point, runner) < 32 * unit + 9 {
                dragged = .mouse
            } else if active.contains(.feather), distance(point, feather) < 38 * unit + 10 {
                dragged = .feather
            } else {
                return .ignored
            }
            offered = nil
            attend(dragged)
            grab = point
            didDrag = false
            return .taken
        case .leftMouseDragged:
            guard let item = dragged else { return .ignored }
            if distance(point, grab) > 3 { didDrag = true }
            if item == .mouse {
                direction = point.x >= runner.x ? 1 : -1
                runner = clamp(point)
                scurry = .zero
                windRest = 0.4
            } else {
                perch = clamp(point, headroom: 20)
            }
            return .taken
        case .leftMouseUp:
            guard let item = dragged else { return .ignored }
            let tap = !didDrag
            if item == .mouse && tap {
                direction = -direction
                windRest = 0
                winding = 0
            }
            if item == .feather { jingle = 0.5 }
            release()
            return tap ? .tapped : .taken
        default: return .ignored
        }
    }

    /// The pointer, a thrown ball or a hand-off always wins. A spontaneous
    /// toy is tidied away before the next one, never a player's own toys.
    func tick(_ dt: Double, frame: SCOutput, pointer: CGPoint, props: PlayProps, toys: Toys) -> SCLure? {
        guard size.width > 120, size.height > 120 else { return nil }
        let step = min(0.08, max(0, dt))
        rowProgress = nextRow(step)
        clock += step
        if round?.finished == false { played += step }
        let paw = CGPoint(x: frame.paws.x, y: size.height - frame.paws.y)
        let head = CGPoint(x: frame.crown.x, y: size.height - frame.crown.y)
        let landed = PointerMark.active(frame).first { $0.age == 0 }.map {
            CGPoint(x: $0.at.x, y: size.height - $0.at.y)
        }
        if toys.handling { offered = nil }
        if !playing && !toys.handling && dragged == nil && !props.needsFrame {
            autonomy += step
            if let item = offered, !spontaneous || reduced || autonomy > 10.8 {
                withdraw(item, toys: toys)
                offered = nil
                autonomy = 0
            } else if spontaneous && !reduced && autonomy > 5.2 && offered == nil && !toys.occupied
                && active.isEmpty && !toys.needsFrame
            {
                action(.invite, props: props, toys: toys, pointer: pointer)
            }
        }

        lookAround(step, toys: toys)
        guard playing || !active.isEmpty || !bursts.isEmpty || celebrate > 0 else {
            if hasArt { clearArt() }
            return nil
        }
        hasArt = true
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        defer { CATransaction.commit() }
        func lure(_ kind: SCLureKind, _ p: CGPoint, _ high: Double = 0) -> SCLure {
            SCLure(kind: Int32(kind.rawValue), at: SCPoint(x: p.x, y: size.height - p.y), high: high)
        }
        var aim: SCLure?
        if let challenge, let progress = round {
            if !progress.finished {
                beat(challenge.advance(step, in: board, score: progress.score, reduced: reduced))
            }
            challenge.paint(on: board, floor: floor, front: cover, time: clock, reduced: reduced)
        }
        if showingBoxes {
            curtain += step
            if choice < 0 && curtain > 1.35 { round?.picking = true }
            if choice >= 0 && curtain > 1.25 { hide() }
            let peek = choice >= 0 || curtain < 0.91
            for i in 0..<3 {
                var p = boxCenter(i)
                if !reduced && i == choice && i != answer {
                    p.x += sin(curtain * 44) * 5 * max(0, 1 - curtain * 3)
                }
                let key = "crate\(i)"
                let lift =
                    peek && i == answer
                    ? (reduced
                        ? 1 : min(1, min(curtain * 5, max(0, (choice < 0 ? 0.91 : 1.25) - curtain) * 5)))
                    : 0
                // In this game only the mouse goes inside. Keep the whole
                // parcel in front of the pet, including its painted shadow.
                // The ordinary Play box still opens around a jumping pet.
                let appear = rowEase(rowProgress)
                cover.place("back", of: ToyArt.boxBack, key + "b", at: p, scale: 0.84 * unit,
                            opacity: appear)
                cover.place(
                    "mouse", of: ToyArt.mouse(at: reduced || lift == 0 ? 0 : 0.65 * curtain), key + "mouse",
                    at: CGPoint(x: p.x, y: p.y + (9 + 27 * lift) * unit),
                    scale: unit * 0.90, opacity: lift * appear)
                cover.place("front", of: ToyArt.boxFront, key + "f", at: p, scale: 0.84 * unit,
                            opacity: appear)
            }
            if choice >= 0 { aim = lure(SCLurePrey, boxCenter(answer)) }
        } else {
            cover.trim("crate", to: 0)
        }
        if round?.game == .toss, round?.finished == false {
            let ball = props.center
            targetDelay = max(0, targetDelay - step)
            let contact =
                props.held == SCHoldNothing && !props.carrying && nearTarget(previousBall ?? ball, ball)
            if contact && !priorContact && targetDelay <= 0 {
                round?.attempts += 1
                win(at: target)
                nextTarget(from: ball)
                targetDelay = 0.48
            }
            priorContact = contact
            previousBall = ball
            floor.place(
                "target", of: ToyArt.target, "target", at: target, scale: unit,
                opacity: round?.finished == true ? 0 : targetDelay > 0 ? (1 - targetDelay / 0.48) : 0.96)
        } else {
            floor.show("target", false)
        }

        for i in bubbles.indices.reversed() {
            if !bubbles.indices.contains(i) { continue }
            var b = bubbles[i]
            b.life += step
            if !reduced {
                b.height += step * (16 + 4 * sin(b.phase + b.life))
                b.point.x += step * (19 * cos(b.phase + 1.3 * b.life))
                b.point.x = max(28, min(size.width - 28, b.point.x))
            }
            let hit =
                b.life > 0.22
                && (distance(head, b.center) < b.radius + 13
                    || (landed.map { distance($0, b.center) < b.radius + 22 } ?? false)
                    || (frame.clip == Clip.leap.rawValue && distance(paw, b.point) < 38 && b.height < 108))
            if hit || b.center.y > safeHeight + 15 || b.life > 8.5 {
                if hit { pop(i) } else { bubbles.remove(at: i) }
            } else {
                bubbles[i] = b
            }
        }
        if round?.game == .bubbles && round?.finished == false && bubbles.count < 5 {
            blow(at: nil, count: 1)
        }
        if bubbles.isEmpty { active.remove(.bubbles) }
        cover.trim("soap", to: bubbles.count)
        for (i, b) in bubbles.enumerated() {
            let appear = reduced ? 1 : min(1, b.life * 6)
            cover.place(
                "bubble", of: ToyArt.soap, "soap\(i)", at: b.center, scale: b.radius / 22 * appear,
                turn: reduced ? 0 : 0.13 * sin(b.life * 2.8 + b.phase), opacity: 0.95)
        }
        if let b = bubbles.first { aim = lure(SCLureWings, b.point, min(83, b.height + 10)) }
        if active.contains(.mouse) {
            winding += step
            windRest = max(0, windRest - step)
            let previous = runner
            if dragged != .mouse && !reduced {
                if winding > 1.28 {
                    winding = 0
                    windRest = 0.78
                }
                let ease = 1 - exp(-step * 10)
                let pace = windRest > 0 ? 0 : 145 * unit
                scurry.dx += (direction * pace - scurry.dx) * ease
                scurry.dy += (sin(clock * 3.3) * pace * 0.40 - scurry.dy) * ease
                let x = runner.x + scurry.dx * step
                runner = clamp(CGPoint(x: x, y: runner.y + scurry.dy * step))
                if abs(x - runner.x) > 0.15 {
                    direction = x < runner.x ? 1 : -1
                    scurry.dx = 0
                    windRest = 0.24
                }
                // One slow revolution of the key per three wheel turns.
                axleTurns = (axleTurns + distance(runner, previous) / max(1, unit*91))
                    .truncatingRemainder(dividingBy: 1)
            }
            let bump = landed.map { distance($0, runner) < 44 } ?? false
            if (bump
                || (frame.clip == Clip.pounce.rawValue && frame.phase > 0.52 && distance(paw, runner) < 59))
                && clock - actionPause > 0.72 && dragged == nil
            {
                direction = runner.x < self.size.width / 2 ? 1 : -1
                scurry.dx = reduced ? 0 : direction * 335
                actionPause = clock
                winding = 0
                windRest = 0
                burst(runner)
            }
            let lean = reduced ? 0 : 0.036 * sin(6 * .pi * axleTurns)
            floor.place(
                "shadow", of: ToyArt.shade, "ms", at: CGPoint(x: runner.x, y: runner.y - 17 * unit),
                scale: 0.76 * unit)
            floor.place(
                "mouse", of: ToyArt.mouse(at: reduced ? 0 : axleTurns), "clock", at: runner,
                scale: unit, flipped: direction > 0,
                turn: lean)
            if aim == nil || focus == .mouse { aim = lure(SCLurePrey, runner) }
        } else {
            floor.show("clock", false)
            floor.show("ms", false)
        }
        if active.contains(.feather) {
            jingle = max(0, jingle - step)
            let flutter = reduced || dragged == .feather ? 0.0 : 1.0
            let goal = clamp(
                CGPoint(
                    x: perch.x + sin(clock * 2.8) * 52 * flutter,
                    y: perch.y + (22 + cos(clock * 3.3) * 20) * flutter), headroom: 18)
            let k = 1 - exp(-step * 12)
            sway.dx += (goal.x - feather.x) * step * 96
            sway.dy += (goal.y - feather.y) * step * 96
            sway.dx *= 1 - k
            sway.dy *= 1 - k
            feather =
                reduced
                ? goal
                : clamp(CGPoint(x: feather.x + sway.dx * step, y: feather.y + sway.dy * step), headroom: 19)
            let height = min(feather.y - 14, 39 + unit * 12)
            let ground = CGPoint(x: feather.x, y: feather.y - height)
            floor.place(
                "shade", of: ToyArt.shade, "plumeshadow", at: ground, scale: unit * 0.46, opacity: 0.62)
            if (distance(head, feather) < 38 || (landed.map { distance($0, feather) < 50 } ?? false))
                && jingle == 0
            {
                jingle = 0.63
                sway.dy = 200
                burst(feather)
            }
            cover.place(
                "plume", of: ToyArt.plume, "plume", at: feather, scale: unit,
                turn: reduced ? 0 : 0.34 * sin(clock * 5.4) - min(0.68, max(-0.68, sway.dx / 420)))
            if aim == nil || focus == .feather { aim = lure(SCLureWings, ground, min(84, height)) }
        } else {
            floor.show("plumeshadow", false)
            cover.show("plume", false)
        }
        celebrate = max(0, celebrate - step)
        if celebrate == 0, round?.finished == true, challenge != nil {
            challenge = nil
            floor.trim("joy", to: 0)
            cover.trim("joy", to: 0)
        }
        for i in bursts.indices { bursts[i].time += step }
        bursts.removeAll { $0.time > 0.48 }
        cover.trim("spark", to: bursts.count * 5)
        for (i, b) in bursts.enumerated() {
            let t = b.time / 0.48
            for j in 0..<5 {
                let a = 2 * Double.pi * Double(j) / 5 + 0.14
                let r = reduced ? 13 : 12 + t * 33
                let p = CGPoint(x: b.spot.x + r * cos(a), y: b.spot.y + r * sin(a) + (reduced ? 0 : 17 * t))
                cover.place(
                    "spark", of: ToyArt.twinkle, "spark\(i*5+j)", at: p,
                    scale: (1 - t * 0.76) * 0.70, turn: reduced ? 0 : t * 0.88, opacity: 1 - t * t)
            }
        }
        return dragged == .mouse ? nil : aim
    }

    private func nearTarget(_ a: CGPoint, _ b: CGPoint) -> Bool {
        let x = (a.x - target.x) / (53 * unit)
        let y = (a.y - target.y) / (35 * unit)
        let u = (b.x - a.x) / (53 * unit)
        let v = (b.y - a.y) / (35 * unit)
        let t = max(0, min(1, -(x * u + y * v) / max(0.00001, u * u + v * v)))
        return hypot(x + u * t, y + v * t) <= 1
    }
}

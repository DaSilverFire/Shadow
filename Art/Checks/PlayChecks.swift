import AppKit
import ShadowCore

@testable import ShadowMac

/// Local AppKit events are delivered straight to the toy handlers. No desktop
/// input monitors, installed preferences, speakers or live cursor are involved.
@MainActor enum PlayChecks {
    static func check(_ files: [URL]) {
        let still = ToyArt.clockwork
        let steps = (0..<12).map { ToyArt.mouse(at: (Double($0)+0.25)/12) }
        precondition(Set(steps.map { ObjectIdentifier($0.image) }).count == 12)
        precondition(ToyArt.mouse(at: 1).image === still.image && ToyArt.mouse(at: .nan).image === still.image)
        precondition(steps.allSatisfy { $0.image.width == 216 && $0.image.height == 138 && $0.anchor == still.anchor })
        for (item,size,origin) in [(ToyArt.boxBack, CGSize(width:164,height:104), CGPoint(x:82,y:34)),
                                  (ToyArt.boxFront, CGSize(width:112,height:50), CGPoint(x:56,y:16))] {
            precondition(item.size == size)
            precondition(abs(item.anchor.x * size.width - origin.x) < 0.001)
            precondition(abs(item.anchor.y * size.height - origin.y) < 0.001)
        }
        var deck = ToyBag()
        var previous: PlayItem?
        for _ in 0..<64 {
            var used = Set<PlayItem>()
            for _ in PlayItem.allCases {
                let toy = deck.draw()
                precondition(toy != previous && used.insert(toy).inserted)
                previous = toy
            }
            precondition(used == Set(PlayItem.allCases))
        }
        let suite = "local.shadowcat.playchecks." + UUID().uuidString
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        checkRecords(store)
        for size in [CGSize(width: 380, height: 402), CGSize(width: 762, height: 368),
                     CGSize(width: 862, height: 409), CGSize(width: 1680, height: 877)] {
            for reduced in [false, true] { challenges(size, reduced) }
        }
        let prefs = Preferences(store: store)
        precondition(prefs.playScene == .sunroom && prefs.independentPlay && !prefs.playInverted)
        prefs.independentPlay = false
        for room in PlayScene.allCases {
            prefs.playScene = room
            prefs.playInverted.toggle()
            let loaded = Preferences(store: store)
            precondition(loaded.playScene == room && !loaded.independentPlay && room.next != room)
            precondition(loaded.playInverted == prefs.playInverted)
        }
        for (i, family) in PetSpecies.allCases.enumerated() {
            let url = files.first { CatModel.family(named: CatModel.name($0)) == family }!
            let pet = CatModel(url: url)!
            let size = [
                CGSize(width: 380, height: 402), CGSize(width: 732, height: 362),
                CGSize(width: 862, height: 409), CGSize(width: 1810, height: 924),
            ][i % 4]
            flick(pet, size)
            rehearse(pet, size)
        }
        print(
            "Play • \(PetSpecies.allCases.count) families, all toys, six games, records, misses, assists, wins, replay, resize, solo play and reset"
        )
    }

    /// Deliver a whole gesture between two display ticks, including a
    /// later mouse-up position. There must be one throw from the last
    /// position, even if the intermediate frames never got to draw.
    private static func flick(_ pet: CatModel, _ size: CGSize) {
        let props = PlayProps(frame: .zero)
        props.fit(pet)
        var now = 120.0
        func send(_ kind: NSEvent.EventType, _ p: CGPoint) -> PlayProps.Response {
            let e = NSEvent.mouseEvent(
                with: kind, location: p, modifierFlags: [], timestamp: now,
                windowNumber: 0, context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
            return props.handle(e, at: p, now: 140)
        }
        for n in [1, 4, 12, 32] {
            for mode in 0..<3 {
                props.setArea(size, reset: true)
                props.reduceMotion = mode == 1
                var throwsMade = 0
                props.didPlay = { if $0 == "Fetch!" || $0 == "Yarn tossed" { throwsMade += 1 } }
                let a = props.center
                let b = CGPoint(x: a.x - min(134, size.width * 0.30), y: a.y + 33)
                precondition(send(.leftMouseDown, a) == .taken)
                for j in 1...n {
                    now += 0.061 / Double(n)
                    let t = Double(j) / (Double(n) + 0.5)
                    _ = send(.leftMouseDragged, CGPoint(x: a.x+(b.x-a.x)*t, y: a.y+(b.y-a.y)*t))
                }
                precondition(props.held == SCHoldBall)
                now += 0.002
                if n % 2 == 0 {
                    // This sample is also the up position. Waiting to let
                    // go is a deliberate placement, even during a stall.
                    _ = send(.leftMouseDragged, b)
                }
                let resting = mode == 2 && n % 2 == 0
                if resting { now += 0.24 }
                _ = send(.leftMouseUp,b)
                precondition(props.held == SCHoldNothing)
                let cast = mode != 1 && !resting
                precondition(hypot(props.center.x-b.x,props.center.y-b.y)<0.01)
                precondition(props.fetching == cast && throwsMade == (cast ? 1 : 0))
                precondition(send(.leftMouseUp,b) == .ignored)
                precondition(throwsMade == (cast ? 1 : 0))
                now += 0.2
            }
        }
        props.stop()
        props.setArea(size,reset:true)
        let spot = props.center
        precondition(send(.leftMouseDown,spot) == .taken)
        precondition(send(.leftMouseUp,spot) == .tapped)
        precondition(send(.leftMouseUp,spot) == .ignored && !props.fetching)
    }

    private static func rehearse(_ pet: CatModel, _ size: CGSize) {
        let props = PlayProps(frame: .zero)
        props.fit(pet)
        props.setArea(size, reset: true)
        let toys = Toys()
        toys.family = pet.movement
        toys.setArea(size)
        let rounds = PlayRounds()
        rounds.resize(size)
        let spot = CGPoint(x: size.width * 0.33, y: size.height * 0.40)
        var f = SCOutput()
        f.tile = sc_tile_for_size(108)
        f.anchor = SCPoint(x: -400, y: -400)
        f.paws = f.anchor
        f.crown = f.anchor
        var now = ProcessInfo.processInfo.systemUptime
        func act(_ what: RoomAction.Kind) { rounds.action(what, props: props, toys: toys, pointer: spot) }
        func step(_ count: Int = 1) {
            for _ in 0..<count {
                let dt = 1.0 / 30
                now += dt
                if !props.isHidden { _ = props.animate(f, picture: SCPortrait(), now: now, elapsed: dt) }
                _ = toys.animate(f, now: now, elapsed: dt)
                _ = rounds.tick(dt, frame: f, pointer: spot, props: props, toys: toys)
            }
        }
        func mouse(_ kind: NSEvent.EventType, _ point: CGPoint) {
            let e = NSEvent.mouseEvent(
                with: kind, location: point, modifierFlags: [], timestamp: now,
                windowNumber: 0, context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
            _ = rounds.handle(e, at: point)
        }
        for item in PlayItem.allCases {
            act(.place(item, spot))
            if let old = item.classic {
                precondition(toys.occupied && (old == .fish || toys.out.contains(old)))
            } else if item == .ball {
                precondition(hypot(props.center.x - spot.x, props.center.y - spot.y) < 0.1)
            } else {
                precondition(rounds.active.contains(item))
                if item == .mouse || item == .feather {
                    mouse(.leftMouseDown, spot)
                    let goal = CGPoint(x: spot.x + 85, y: spot.y - 34)
                    mouse(.leftMouseDragged, goal)
                    step(20)
                    let dest = item == .mouse ? rounds.runner : rounds.feather
                    precondition(hypot(goal.x - dest.x, goal.y - dest.y) < 7)
                    mouse(.leftMouseUp, goal)
                }
            }
            step()
            act(.finish)
            step()
            precondition(!toys.occupied && rounds.active.isEmpty && !rounds.playing && !props.isHidden)
        }
        act(.place(.mouse, spot))
        act(.place(.butterfly, spot))
        step()
        precondition(rounds.focus == .butterfly)
        step(207)
        precondition(rounds.focus == .mouse)
        act(.start(.bubbles))
        precondition(props.isHidden && rounds.bubbleCenters.count == 5)
        for hit in 1...RoomGame.bubbles.goal {
            mouse(.leftMouseDown, rounds.bubbleCenters.first!)
            step()
            precondition(rounds.round?.score == hit)
        }
        precondition(rounds.round?.finished == true && rounds.bubbleCenters.isEmpty)
        act(.start(.bubbles))
        precondition(rounds.round?.score == 0)
        step(12)
        let visible = rounds.bubbleCenters.first!
        f.crown = SCPoint(x: visible.x, y: size.height - visible.y)
        step()
        precondition((rounds.round?.score ?? 0) > 0)
        f.crown = f.anchor
        act(.start(.find))
        let maximum = size.height
        let firstHeight = rounds.petHeight(maximum, elapsed: 1/60)
        precondition(firstHeight < maximum && firstHeight > maximum - 5)
        precondition(firstHeight == rounds.petHeight(maximum, elapsed: 1/60))
        let miceByPose = Set((0..<12).map { ObjectIdentifier(ToyArt.mouse(at: (Double($0)+0.25)/12).image) })
        for attempt in 0...3 {
            step(12)
            precondition(rounds.round?.picking == false)
            let layers = (rounds.cover.layer?.sublayers ?? []).filter {
                guard !$0.isHidden, let image = $0.contents else { return false }
                return image as AnyObject === ToyArt.boxBack.image
                    || image as AnyObject === ToyArt.boxFront.image
                    || miceByPose.contains(ObjectIdentifier(image as AnyObject))
            }
            precondition(layers.count == 9, "All three parcels stay in front of the walking pet")
            for j in 0...2 {
                let back = layers[3*j], clue = layers[3*j+1], flap = layers[3*j+2]
                precondition(back.contents as AnyObject === ToyArt.boxBack.image
                    && flap.contents as AnyObject === ToyArt.boxFront.image)
                precondition(miceByPose.contains(ObjectIdentifier(clue.contents as AnyObject)))
                precondition(back.position == flap.position && clue.position.x == flap.position.x)
                precondition(back.opacity == 1 && flap.opacity == 1)
            }
            let roomHeight = rounds.petHeight(maximum, elapsed: 0)
            precondition(maximum - roomHeight > rounds.boxCenter(1).y + 9)
            precondition(roomHeight > maximum * 0.5)
            // Derive the answer from the rendered clue, never the random generator.
            let mice = (rounds.cover.layer?.sublayers ?? []).filter {
                guard !$0.isHidden, $0.opacity > 0.9, let image = $0.contents else { return false }
                return miceByPose.contains(ObjectIdentifier(image as AnyObject))
            }
            precondition(mice.count == 1)
            let box = (0...2).first { abs(rounds.boxCenter($0).x - mice[0].position.x) < 1 }!
            let unit = min(1, max(0.66, size.width / 500))
            let lift = (mice[0].position.y - rounds.boxCenter(box).y) / unit
            precondition((33...38).contains(lift), "The mouse should peek over the front flap")
            act(.assist(box))
            precondition(rounds.round?.found == nil)
            step(33)
            precondition(rounds.round?.picking == true)
            precondition(mice.allSatisfy { $0.isHidden || $0.opacity == 0 })
            mouse(.leftMouseDown, rounds.boxCenter(attempt == 0 ? (box + 1) % 3 : box))
            precondition(rounds.round?.found == (attempt != 0) && rounds.round?.score == attempt)
            act(.assist(box))
            precondition(rounds.round?.attempts == attempt + 1)
            if attempt < 3 { step(38) }
        }
        precondition(rounds.round?.finished == true)
        let returning = rounds.petHeight(maximum, elapsed: 1/60)
        precondition(returning < maximum)
        step(10)
        precondition(rounds.petHeight(maximum, elapsed: 0) == maximum)
        rounds.reduced = true
        act(.start(.find))
        let instant = rounds.petHeight(maximum, elapsed: 1/120)
        step()
        precondition(instant == rounds.petHeight(maximum, elapsed: 0) && instant < maximum)
        act(.finish)
        precondition(rounds.petHeight(maximum, elapsed: 0) == maximum)
        step()
        for calm in [false, true] {
            rounds.reduced = calm
            props.reduceMotion = calm
            act(.start(.toss))
            precondition(!props.isHidden && rounds.round?.score == 0)
            for score in 1...3 {
                act(.assist(0))
                step(48)
                precondition(rounds.round?.score == score, "Assisted throw missed in \(size)")
            }
            precondition(rounds.round?.finished == true)
        }
        act(.finish)
        rounds.spontaneous = true
        step(210)
        precondition(rounds.offered == nil)
        props.reduceMotion = false
        rounds.reduced = false
        act(.place(.food, spot))
        step(240)
        precondition(toys.occupied && rounds.offered == nil)
        act(.finish)
        step(120)
        precondition(rounds.offered == nil)
        step(72)
        precondition(rounds.offered != nil)
        act(.finish)
        precondition(rounds.offered == nil)
        act(.start(.find))
        rounds.resize(CGSize(width: size.width * 0.7, height: size.height * 0.85))
        step(10)
        precondition(rounds.boxCenter(2).x < rounds.size.width)
        act(.finish)
        // The boxes and game state leave immediately. Keep drawing only
        // through the short release of the pet's floor boundary.
        precondition(rounds.round == nil && rounds.active.isEmpty && !props.isHidden)
        precondition((rounds.cover.layer?.sublayers ?? []).allSatisfy { $0.isHidden })
        precondition(rounds.needsFrames)
        step(7)
        precondition(!rounds.needsFrames && rounds.round == nil && rounds.active.isEmpty)
        precondition(rounds.petHeight(maximum, elapsed: 0) == maximum)
    }

    private static func checkRecords(_ store: UserDefaults) {
        var window = PlayRecords(store: store)
        var panel = PlayRecords(store: store)
        precondition(window.best.isEmpty)
        for (i, game) in RoomGame.allCases.enumerated() {
            var progress = RoundProgress(game: game)
            precondition(!window.save(progress, to: store))
            progress.score = game.goal
            progress.attempts = 12
            progress.seconds = 24.15
            if i % 2 == 0 { precondition(window.save(progress, to: store)) }
            else { precondition(panel.save(progress, to: store)) }
            precondition(!panel.save(progress, to: store))
            progress.attempts += 2
            progress.seconds += 1
            precondition(!window.save(progress, to: store))
            progress.attempts = 6
            progress.seconds = 12.38
            precondition(panel.save(progress, to: store))
            let saved = PlayRecords(store: store)
            precondition(saved.best[game.rawValue] == progress.result && saved.best.count == i + 1)
            precondition(!game.resultLabel(progress.result).isEmpty)
        }
        precondition(RoomGame.allCases.count == 6)
    }

    /// Find the route separately from the game. Every obstacle and wraparound
    /// must be respected in both orientations and at every surface size.
    private static func route(_ post: GardenPost, to destination: Int) -> [Int] {
        var visited: Set<Int> = [post.cell]
        var queue: [(Int, [Int])] = [(post.cell, [])]
        while !queue.isEmpty {
            let (at, path) = queue.removeFirst()
            if at == destination { return path }
            for (dir, step) in [-1, 5, -5, 1].enumerated() {
                let next = at + step
                if !(0..<15).contains(next) || post.flowers.contains(next) { continue }
                if abs(next % 5 - at % 5) + abs(next / 5 - at / 5) != 1 { continue }
                if visited.insert(next).inserted { queue.append((next, path + [dir])) }
            }
        }
        preconditionFailure("Paw Post map is disconnected.")
    }

    private static func challenges(_ size: CGSize, _ reduced: Bool) {
        let rounds = PlayRounds()
        let props = PlayProps(frame: .zero)
        let toys = Toys()
        props.setArea(size, reset: true)
        toys.setArea(size)
        rounds.resize(size)
        rounds.reduced = reduced
        var frame = SCOutput()
        frame.paws = SCPoint(x: -600, y: -600)
        frame.crown = frame.paws
        var wins = 0
        var latest: RoundProgress?
        rounds.report = {
            if latest?.finished != true && $0?.finished == true { wins += 1 }
            latest = $0
        }
        func act(_ request: RoomAction.Kind) {
            rounds.action(request, props: props, toys: toys, pointer: .zero)
            precondition(rounds.round == latest)
        }
        func step(_ count: Int = 1) {
            for _ in 0..<count {
                _ = rounds.tick(1.0 / 30, frame: frame, pointer: .zero, props: props, toys: toys)
                if let p = rounds.guide { precondition(CGRect(origin: .zero, size: rounds.size).contains(p)) }
            }
        }
        func press(_ point: CGPoint, _ type: NSEvent.EventType = .leftMouseDown) {
            let e = NSEvent.mouseEvent(with: type, location: point, modifierFlags: [], timestamp: 3,
                                       windowNumber: 0, context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
            precondition(rounds.handle(e, at: point) == .taken)
        }
        func solved(_ game: RoomGame, count: Int) {
            precondition(rounds.round?.game == game && rounds.round?.finished == true)
            precondition(rounds.round?.attempts == count)
            act(.assist(0))
            precondition(rounds.round?.attempts == count)
            step(36)
            precondition(!rounds.needsFrames && rounds.guide == nil)
            act(.start(game))
            precondition(rounds.round?.score == 0 && rounds.guide != nil)
            act(.finish)
            step()
            precondition(!props.isHidden && rounds.round == nil && rounds.guide == nil)
            for layer in [rounds.floor, rounds.cover] {
                precondition((layer.layer?.sublayers ?? []).allSatisfy(\.isHidden))
            }
        }

        act(.start(.bells))
        func listen() -> [Int] {
            var notes = [Int]()
            // The player's last key may still be lit during the interlude.
            var preceding = rounds.round?.hint?.pressed
            for _ in 0..<210 {
                step()
                guard let hint = rounds.round?.hint else { preconditionFailure() }
                if hint.ready { return notes }
                if let playing = hint.pressed, preceding != playing { notes.append(playing) }
                preceding = hint.pressed
            }
            preconditionFailure("The bells never offered the player a turn.")
        }
        act(.assist(1))
        let first = listen()
        precondition(first.count == 2 && rounds.round?.attempts == 0)
        act(.assist((first[0]+1)%3))
        precondition(listen() == first && rounds.round?.attempts == 1)
        act(.assist(3))
        for verse in 0..<RoomGame.bells.goal {
            let notes = listen()
            precondition(notes.count == verse + 2 && Array(notes.prefix(2)) == first)
            for (position, key) in notes.enumerated() {
                if position % 2 == 0 { press(GameBoard(size: rounds.size).lane(key)) }
                else { act(.assist(key)) }
            }
            precondition(rounds.round?.score == verse + 1)
        }
        solved(.bells, count: 2)

        act(.start(.stars))
        step(120)
        let drops = rounds.challenge!.stars
        precondition(!drops.started && drops.progress == 0)
        let lane = drops.lucky
        act(.assist((lane+1)%3))
        for _ in 0..<80 where drops.rest <= 0 { step() }
        precondition(drops.missed && rounds.round?.attempts == 1)
        step(100)
        precondition(!drops.started && !rounds.needsFrames && rounds.round?.attempts == 1)
        for index in 0..<RoomGame.stars.goal {
            let key = drops.lucky
            if index.isMultiple(of: 2) {
                press(GameBoard(size: rounds.size).lane(key), reduced ? .leftMouseDown : .mouseMoved)
            } else { act(.assist(key)) }
            for _ in 0..<80 where drops.rest <= 0 { step() }
            precondition(!drops.missed && rounds.round?.score == index + 1)
            step(17)
        }
        solved(.stars, count: 1)

        act(.start(.post))
        let post = rounds.challenge!.post
        act(.assist(-1))
        act(.assist(4))
        precondition(rounds.round?.attempts == 0)
        var total = 0
        for number in 0..<RoomGame.post.goal {
            for fetch in [true, false] {
                let path = route(post, to: fetch ? post.letter : post.box)
                for dir in path {
                    let board = GameBoard(size: rounds.size)
                    let target = post.cell + GardenPost.steps[dir]
                    precondition(post.directions.contains(dir))
                    if total.isMultiple(of: 2) { act(.assist(dir)) }
                    else { press(board.stone(target), total % 4 == 1 ? .leftMouseDown : .leftMouseDragged) }
                    total += 1
                    precondition(post.cell == target && rounds.round?.attempts == total)
                    step(2)
                }
                precondition(post.carrying)
            }
            precondition(rounds.round?.score == number + 1)
            rounds.resize(CGSize(width: rounds.size.width * 0.85, height: rounds.size.height * 0.9))
            step(30)
            rounds.resize(size)
        }
        solved(.post, count: total)
        precondition(wins == 3)
    }
}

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
            rehearse(pet, size)
        }
        print(
            "Play • \(PetSpecies.allCases.count) families, all toys, direct hits, misses, assists, wins, replay, resize, solo play and reset"
        )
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
}

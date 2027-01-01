import AppKit
import ShadowCore
import SwiftUI
@testable import ShadowMac

/// Standalone smoke tests for the Mac adapter. No desktop instance, cursor lease,
/// keyboard observer, user preference domain or permission prompt.
@main @MainActor enum PetChecks {
    static func spin(_ seconds: Double) {
        RunLoop.main.run(until: Date(timeIntervalSinceNow: seconds))
    }

    static func testProfile(_ original: CatModel) {
        let id = "local.shadow.tests.pet.\(UUID().uuidString)"
        let store = UserDefaults(suiteName: id)!
        defer { store.removePersistentDomain(forName: id) }
        let prefs = Preferences(store: store)
        precondition(prefs.options.idleDelay == 15 && prefs.activeNap == 60)
        prefs.cat = original.name
        let outfit = PetFinish(coat: 0x9860bb, eyes: 0xffb741, otherEye: 0x62c9ff, beans: 0x53b3d3,
                               wear: .collar, pattern: .dots, charm: .heart, fabric: 0xcc4257)
        let draft = PetProfile(nickname: "  Blue  ", finish: outfit, accent: 0xe8cd96, motion: .curious)
        let pet = original.wearing(outfit)
        precondition(pet.handle == original.handle && original.finish.isPlain)
        precondition(pet.trim?.vertices.isEmpty == false && pet.trim?.indices.isEmpty == false)
        let renderer = CatRenderer.shared!
        func pixels(_ m: CatModel, _ clip: Clip = .sit) -> Data {
            let image = renderer.still(m, clip, phase: 0.36, yaw: 0, side: 250)!
            return image.dataProvider!.data! as Data
        }
        let plain = pixels(original)
        precondition(pixels(pet) != plain)
        precondition(pixels(original.wearing(PetFinish(coat: 0xab5e90))) != plain)
        precondition(pixels(original.wearing(PetFinish(eyes: 0x93ab58))) != plain)
        let pads: Clip = original.isDog ? .both : .duck
        let tinted = original.wearing(PetFinish(beans: 0x79ffcc))
        func swatch(_ m: CatModel) -> Data {
            let close = StudioPreview.image(m, clip: pads, yaw: 0, pixels: 384)!
            return close.dataProvider!.data! as Data
        }
        precondition(swatch(tinted) != swatch(original), "Toe pads hidden on \(original.name)")
        for style in [PetFinish.Wear.collar, .bandana, .bow] {
            let dressed = original.wearing(PetFinish(wear: style))
            precondition(pixels(dressed) != plain)
            precondition(pixels(dressed.wearing(PetFinish())) == plain)
        }
        prefs.save(draft, on: original)
        let copy = Preferences(store: store)
        precondition(copy.profile == draft.clean(for: original.name))
        precondition(copy.thumbnail(for: original.name) != nil && copy.displayName == "Blue")
        copy.activeDelay = 29
        precondition(copy.options.idleDelay == 29 && copy.delay != 29)
        copy.activeNap = 10
        precondition(copy.activeNap == 35)
        copy.activeNap = 90
        precondition(Preferences(store: store).activeNap == 90)
        copy.cat = original.isDog ? "Shadow" : "Biscuit"
        precondition(copy.profile == PetProfile() && copy.options.idleDelay == copy.delay && copy.activeNap == 60)
        copy.cat = original.name
        precondition(copy.activeDelay == 29 && copy.activeNap == 90)
        copy.resetMotion()
        precondition(copy.profile.motion == nil && copy.profile.finish == outfit)
        precondition(copy.activeDelay == 15 && copy.activeNap == 60)
        copy.save(PetProfile(), on: original)
        precondition(copy.thumbnail(for: original.name) == nil && copy.profile == PetProfile())
        precondition(pixels(original) == plain)
    }

    static func testDot() {
        let suite = "local.shadow.tests.dot.\(UUID().uuidString)"
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        let prefs = Preferences(store: store)
        precondition(prefs.dotStyle == DotStyle())
        let dark = DotStyle(outer: 0x24eab6, outline: 0x28233d, inner: 0xfa4775, diameter: 13, innerPercent: 70)
        prefs.dotStyle = dark
        prefs.cat = "Koda"
        precondition(Preferences(store: store).dotStyle == dark)
        let view = PointerDot(frame: CGRect(x: 0, y: 0, width: 160, height: 160))
        let spot = CGPoint(x: 41.5, y: 116)
        for style in [dark, DotStyle(diameter: 7, innerPercent: 55), DotStyle(diameter: 18, innerPercent: 90), DotStyle()] {
            for writing in [false, true, false] {
                view.show(at: spot, away: 1, typing: writing, style: style)
                let rim = view.layer!.sublayers!.first!, core = rim.sublayers!.first!
                precondition(!rim.isHidden && rim.position == spot && view.hitTest(spot) == nil)
                precondition(core.position == CGPoint(x: style.radius, y: style.radius))
                precondition(rim.bounds.width == 2 * style.radius && core.bounds.width == 2 * style.innerRadius)
                precondition(rim.borderColor == style.rim && core.borderColor == style.line)
                precondition(rim.backgroundColor == (writing ? nil : style.rim))
                precondition(core.backgroundColor == (writing ? nil : style.center))
            }
        }
        view.show(at: nil, away: 0)
        precondition(view.layer!.sublayers!.first!.isHidden)
        prefs.dotStyle = DotStyle()
        precondition(Preferences(store: store).dotStyle == DotStyle())
    }

    static func testCreator(_ files: [URL]) {
        let suite = "local.shadow.tests.studio.\(UUID().uuidString)"
        let store = UserDefaults(suiteName: suite)!
        defer { store.removePersistentDomain(forName: suite) }
        let base = CatModel(url: files.first { CatModel.name($0) == "Mango" }!)!
        let prefs = Preferences(store: store)
        let previous = Data(#"{"wear":0,"pattern":1,"charm":0,"fabric":15222864}"#.utf8)
        precondition((try? JSONDecoder().decode(PetFinish.self, from: previous))?.wardrobe.isPlain == true)
        var look = PetFinish(wear: .bandana)
        look.wardrobe = .init(hat: .cap, clothes: .overalls, hatTint: 0x4fafd3, clothTint: 0x4c58ac,
                              ears: .short, tail: .plume, face: .round, mark: .socks)
        let before = try! JSONEncoder().encode(look)
        precondition(try! JSONDecoder().decode(PetFinish.self, from: before) == look)
        look.wardrobe.glasses = .round
        look.wardrobe.eyeTint = 0x123123
        look.wardrobe.back = .angel
        look.wardrobe.backTint = 0x73fdea
        look.coat = 0x435578
        look.otherEye = 0x0faded
        let sets = OutfitSet.Collection.allCases.flatMap(\.outfits)
        precondition(sets.count == 24 && Set(sets.map(\.id)).count == sets.count)
        // Everyday gear precedes Orange and Gala. Keep the original IDs
        // under test even as additional pieces are appended to each rack.
        precondition(Set(OutfitSet.fresh.map(\.clothes.wardrobe.hat)) == Set(PetFinish.Hat.allCases[30..<36]))
        precondition(Set(OutfitSet.fresh.map(\.clothes.wardrobe.clothes)) == Set(PetFinish.Clothes.allCases[18..<24]))
        precondition(Set(OutfitSet.fresh.map(\.clothes.wardrobe.back)) == Set(PetFinish.Back.allCases[18..<24]))
        precondition(Set(OutfitSet.fresh.map(\.clothes.wardrobe.glasses)) == Set(PetFinish.Eyewear.allCases[18..<24]))
        for set in sets {
            let trial = look.withOutfit(set.clothes)
            precondition(trial.coat == look.coat && trial.otherEye == look.otherEye)
            precondition(trial.wardrobe.tail == look.wardrobe.tail && trial.wardrobe.mark == look.wardrobe.mark)
            precondition(trial.withOutfit(look) == look)
            let data = try! JSONEncoder().encode(trial)
            precondition(try! JSONDecoder().decode(PetFinish.self, from: data) == trial)
        }
        let draft = PetProfile(nickname: "Juniper", finish: look, motion: .curious)
        prefs.createPet()
        prefs.customizing = false
        precondition(prefs.customIDs.isEmpty && !prefs.creating)
        prefs.createPet()
        prefs.save(draft, on: base)
        let first = prefs.cat
        precondition(prefs.profile(for: "Mango") == PetProfile() && first != "Mango")
        let fresh = Preferences(store: store)
        precondition(fresh.base == "Mango" && fresh.cat == first && fresh.displayName == "Juniper")
        precondition(fresh.profile.finish == look && fresh.thumbnail(for: first) != nil)
        fresh.choose(.dog)
        precondition(fresh.isDog)
        fresh.choose(.cat)
        precondition(fresh.cat == first)
        fresh.createPet()
        fresh.save(draft, on: base)
        let second = fresh.cat
        precondition(first != second && fresh.customIDs == [first, second])
        fresh.save(PetProfile(nickname: "Pip"), on: base)
        precondition(fresh.name(for: first) == "Juniper" && fresh.profile.template == "Mango")
        fresh.removePet(second)
        let removed = Preferences(store: store)
        precondition(removed.customIDs == [first] && removed.cat == "Mango")
        removed.removePet("Mango")
        precondition(removed.profile(for: "Mango") == PetProfile())
        for url in files {
            autoreleasepool {
                let pet = CatModel(url: url)!
                let hats = PetFinish.Hat.allCases
                let backs = PetFinish.Back.allCases
                let frames = PetFinish.Eyewear.allCases
                let clothes = PetFinish.Clothes.allCases
                for i in 1..<max(hats.count, backs.count, frames.count, clothes.count) {
                    var outfit = look
                    outfit.wardrobe.hat = hats[i % hats.count]
                    outfit.wardrobe.clothes = clothes[i % clothes.count]
                    outfit.wardrobe.glasses = frames[i % frames.count]
                    outfit.wardrobe.back = backs[i % backs.count]
                    let dressed = pet.wearing(outfit)
                    precondition(dressed.handle == pet.handle)
                    let extra = dressed.trim!
                    precondition(!extra.indices.isEmpty && extra.indices.allSatisfy { Int($0) < extra.vertices.count })
                    precondition(extra.vertices.allSatisfy { v in
                        v.position.0.isFinite && v.position.1.isFinite && v.position.2.isFinite
                        && v.normal.0.isFinite && v.normal.1.isFinite && v.normal.2.isFinite
                    })
                    precondition(dressed.faceImage() != nil)
                    var bareHead = outfit
                    bareHead.wardrobe.glasses = .none
                    bareHead.wardrobe.back = .none
                    let removed = dressed.wearing(bareHead)
                    if outfit.wardrobe.glasses != .none || outfit.wardrobe.back != .none {
                        precondition((removed.trim?.indices.count ?? 0) < extra.indices.count)
                    }
                    precondition(dressed.wearing(PetFinish()).trim == nil)
                }
            }
        }
    }

    static func testEffects(_ original: CatModel) {
        for effect in PetEffect.allCases {
            let samples = effect.pcm()
            precondition(samples.first == 0 && samples.last == 0 && samples.map(abs).max()! > 200)
            precondition(NSSound(data: PetAudio.wav(samples, rate: 24_000)) != nil)
        }
        let engine = sc_create(3)!
        defer { sc_destroy(engine) }
        sc_use_model(engine, original.handle)
        sc_cursor_mode(engine, 2)
        var cues = EffectTiming(), heard = [PetEffect]()
        var input = SCInput()
        input.pointer = SCPoint(x: 456, y: 318)
        input.scale = 1
        input.screen = SCDisplay(left: 0, top: 0, width: 940, height: 620)
        var options = sc_defaults()
        options.idleDelay = 15
        for i in 0..<480 {
            input.now += 1.0/60
            input.pressed = i == 34 ? 1 : i == 76 ? 4 : 0
            input.scroll = i == 128 ? 32 : 0
            if i == 203 { sc_pop(engine) }
            if i == 305 { sc_request(engine, Clip.spin.rawValue) }
            let f = sc_step(engine, options, input)
            if let fx = cues.next(f, popped: sc_pop_visible(engine) != 0) { heard.append(fx) }
        }
        precondition(heard == [.paw,.paws,.roll,.pop,.spin,.land], "Unexpected effects \(heard)")
        for speed in [0.5, 1.0, 1.65, 2.0] {
          for rate in [30,60,120] {
            var timing = EffectTiming()
            func sequence(_ kind: SCFlourish) -> [PetEffect] {
                let code = Int32(kind.rawValue)
                let frames = sc_flourish_seconds(code) * Double(rate) / speed
                return (0...Int(frames)).compactMap { timing.accent(code,at:Double($0)/frames) }
            }
            precondition(sequence(SCFlourishGnarp) == [.highPing,.lowPing])
            precondition(sequence(SCFlourishGeeble) == [.lowPing,.highPing,.land])
            precondition(sequence(SCFlourishKeys) == [.fifth,.tonic,.sixth,.third,.sixth,.tonic,.fifth,.third,.chord])
            precondition(sequence(SCFlourishSnoop) == [.sniff,.sniff])
            precondition(sequence(SCFlourishBongo) == [.drumL,.drumR,.drumL,.drumR,.drumL,.drumR,
                                                        .drumL,.drumR,.drumL,.drumR,.flam])
            precondition(sequence(SCFlourishHuh) == [.question])
            precondition(sequence(SCFlourishSip) == [.sniff,.clink])
            precondition(sequence(SCFlourishBonk) == [.squeak,.squeak])
            precondition(sequence(SCFlourishSong) == [.yipUp,.yipDown,.yipUp,.yipDown])
            precondition(sequence(SCFlourishDive) == [.leap,.snow])
            precondition(sequence(SCFlourishPhone) == [.shutter])
            precondition(sequence(SCFlourishLeaves) == [.leaves,.leaves])
            precondition(sequence(SCFlourishStack) == [.flip,.dough])
            precondition(sequence(SCFlourishCarrot) == [.crunch,.crunch,.crunch])
            precondition(sequence(SCFlourishMagic) == [.chime,.paws])
            precondition(sequence(SCFlourishMoon) == [.dough,.dough,.dough])
            precondition(sequence(SCFlourishBamboo) == [.nibble,.crunch,.nibble])
            precondition(sequence(SCFlourishBee) == [.buzz,.squeak,.paws])
            precondition(sequence(SCFlourishSushi) == [.flip,.dough])
            precondition(sequence(SCFlourishLantern) == [.third,.fifth,.twinkle])
            precondition(sequence(SCFlourishBin) == [.tin,.tin,.pop])
            precondition(sequence(SCFlourishCookie) == [.rustle,.paws,.crunch])
            precondition(sequence(SCFlourishSplash) == [.bubble,.bubble,.bubble,.bubble])
            precondition(sequence(SCFlourishSleuth) == [.rustle,.rustle,.twinkle])
            precondition(sequence(SCFlourishCheer) == [.clap,.clap,.clap,.clap,.clap])
            precondition(sequence(SCFlourishSolo) == [.third,.fifth,.tonic])
            precondition(sequence(SCFlourishDiver) == [.highPing,.lowPing])
            precondition(sequence(SCFlourishSpa) == [.bubble,.bubble,.twinkle])
            precondition(sequence(SCFlourishDisco) == [.drumL,.drumR,.flam])
            precondition(sequence(SCFlourishTwist) == [.rustle,.leap])
          }
        }
    }

    static func testIdleMigration() {
        let id = "local.shadow.tests.idle.\(UUID().uuidString)"
        let store = UserDefaults(suiteName: id)!
        defer { store.removePersistentDomain(forName: id) }
        store.set(1.0, forKey: "delay")
        precondition(Preferences(store: store).activeDelay == 15)
        store.set(24.0, forKey: "delay")
        let prefs = Preferences(store: store)
        precondition(prefs.activeDelay == 24 && prefs.activeNap == 60)
        prefs.activeDelay = 60
        precondition(prefs.activeNap == 65)
        prefs.activeNap = 120
        let restored = Preferences(store: store)
        precondition(restored.activeDelay == 60 && restored.activeNap == 120)
        restored.resetMotion()
        precondition(Preferences(store: store).sharedMotion == .standard)
    }

    static func testVoices(_ files: [URL]) {
        let board = Soundboard()
        let cues = [SCVoicePurr, SCVoiceMeow, SCVoiceBark, SCVoicePant, SCVoiceYip, SCVoiceChuckle, SCVoiceSniff, SCVoiceThump,
                    SCVoiceTwitter, SCVoiceTrill, SCVoiceChitter, SCVoicePatter,
                    SCVoiceWhistle, SCVoicePeep, SCVoiceDook, SCVoiceRustle,
                    SCVoiceHowl, SCVoiceHuff, SCVoiceGrunt, SCVoiceHum]
        for file in files + files.reversed() {
            let pet = CatModel(url: file)!
            let dog = pet.family.canine
            precondition(CatModel.family(named: pet.name) == pet.family)
            precondition(pet.isDog == dog)
            precondition(CatModel.isDog(named: CatModel.name(file)) == pet.isDog)
            board.match(pet, speed: 1)
            let accepted = cues.compactMap { board.voice(for: Int32($0.rawValue)) }
            if pet.family.woodland {
                let expected: [PetSpecies: ([Soundboard.Voice],String,String)] = [
                    .fox: ([.yip,.chuckle], "Cheek nuzzle", "Yip"),
                    .rabbit: ([.sniff,.thump], "Forehead nudge", "Nose twitch"),
                    .redPanda: ([.twitter,.trill], "Branch hug", "Twitter"),
                    .raccoon: ([.chitter,.patter], "Paw wash", "Chitter"),
                    .otter: ([.whistle,.peep], "Paw cuddle", "Whistle"),
                    .ferret: ([.dook,.rustle], "Forehead rub", "Dook"),
                    .squirrel: ([.twitter,.chitter], "Snack stash", "Chitter"),
                    .skunk: ([.sniff,.rustle], "Nose lean", "Sniff"),
                    .hamster: ([.twitter,.peep], "Cheek rub", "Peep"),
                    .guineaPig: ([.trill,.whistle], "Chin scritch", "Wheek"),
                    .wolf: ([.howl,.huff], "Pack greeting", "Howl"),
                    .bear: ([.grunt,.hum], "Bear hug", "Grunt")
                ]
                let goal = expected[pet.family]!
                precondition(accepted == goal.0)
                precondition(pet.label(.purr) == goal.1 && pet.label(.meow) == goal.2)
                precondition(PetAudio.purr(pet, speed: 1) == nil)
                for rate in [0.5, 1, 2] {
                    let audio = accepted.compactMap { WildVoice.wav($0, pet: pet.name, speed: rate) }
                    precondition(audio.count == 2 && audio[0] != audio[1])
                    for data in audio {
                        precondition(NSSound(data: data) != nil)
                        let peak = data.dropFirst(44).withUnsafeBytes {
                            $0.bindMemory(to: Int16.self).map { abs(Int($0)) }.max() ?? 0
                        }
                        precondition(peak > 700 && peak < 3000)
                    }
                }
                continue
            }
            precondition(accepted == (dog ? [.bark, .pant] : [.purr, .meow]))
            precondition(pet.label(.purr) == (dog ? "Play bow" : "Purr and knead"))
            precondition(pet.label(.meow) == (dog ? "Bark" : "Meow"))
            if dog {
                precondition(PetAudio.purr(pet, speed: 1) == nil)
                for rate in [0.5, 1, 2] {
                    let bark = PuppyVoice.wav(bark: true, dog: pet.name, speed: rate)
                    let huff = PuppyVoice.wav(bark: false, dog: pet.name, speed: rate)
                    precondition(bark != huff && NSSound(data: bark) != nil && NSSound(data: huff) != nil)
                }
            } else {
                let data = PetAudio.purr(pet, speed: 1)!
                precondition(data.count == 44 + 62_400 * 2 && NSSound(data: data) != nil)
            }
            let bubble = SpeechBubble(frame: NSRect(origin: .zero, size: SpeechBubble.size))
            bubble.isDog = dog
            precondition(bubble.word == (dog ? "WOOF!" : "MEOW!"))
        }
    }

    static func testFields() {
        var hand = SCGesture()
        hand.kind = Int32(SCGestureSwipe.rawValue)
        hand.live = 1
        hand.at = 14
        precondition(!TypingSpace.available(after: hand, now: 19))
        hand.live = 0
        precondition(!TypingSpace.available(after: hand, now: 14.2))
        precondition(TypingSpace.available(after: hand, now: 19))
        for x in [-1920.0, 0, 1536] {
            for y in [-2200.0, -900, 150] {
                let screen = SCDisplay(left: x, top: y, width: 1440, height: 900)
                for width in [130.0, 870] {
                    for h in [32.0, 128, 380] {
                        for a in [0.0, 0.5, 1] {
                            let field = CGRect(x: x + (1440 - width) * a, y: y + (900 - h) * a, width: width, height: h)
                            let p = SCPoint(x: field.midX, y: field.midY)
                            let seat = WritingField.box(field).seat(root: p, pointer: p, size: 108,
                                                                    screen: screen, nearText: false)!
                            let occupied = CGRect(x: seat.x - 60, y: seat.y - 114, width: 140, height: 139)
                            precondition(!occupied.intersects(field))
                            precondition(CGRect(x: x, y: y, width: 1440, height: 900).contains(occupied))
                        }
                    }
                }
            }
        }
        let screen = SCDisplay(left: 0, top: -1080, width: 1920, height: 1080)
        let p = SCPoint(x: 560, y: -471)
        func placement(_ box: WritingField, _ text: Bool = true) -> SCPoint? {
            box.seat(root: p, pointer: p, size: 108, screen: screen, nearText: text)
        }
        precondition(placement(.unknown) != nil && placement(.unknown, false) == nil && placement(.secure) == nil)
        precondition(placement(.otherControl) == nil)
        precondition(placement(.box(CGRect(x: 810, y: -900, width: 220, height: 70))) == nil)
        precondition(placement(.box(CGRect(x: 0, y: -1080, width: 1920, height: 1080))) != nil)

        var input = SCInput()
        input.pointer = p
        input.now = 100
        let space = TypingSpace { _, _ in .box(CGRect(x: 200, y: -500, width: 600, height: 58)) }
        func tick(_ count: UInt32) -> SCPoint? {
            input.now += 0.12
            return space.step(input, count: count, root: p, size: 108, screen: screen, ceiling: 1080,
                              textCursor: false)
        }
        precondition(tick(800) == nil && tick(802) == nil)
        spin(0.07)
        precondition(tick(803) == nil && tick(804) != nil)
        input.now += 4
        precondition(tick(804) != nil)
        input.pointer.x += 20
        precondition(tick(804) == nil)
        precondition(tick(808) == nil)
        input.pressed = 1
        precondition(tick(809) == nil)
        input.pressed = 0
        spin(0.07)
        precondition(tick(809) == nil)
    }

    /// Test Play through its ordinary event handlers, including the window and
    /// menu sizes. Offscreen windows do not receive tracking area callbacks,
    /// so give moves directly to the same view AppKit would deliver them to.
    static func testGestures(_ model: CatModel, width: Double) {
        let rect = CGRect(x: -18000, y: -13000, width: width, height: 402)
        let window = NSWindow(contentRect: rect, styleMask: .borderless, backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        let view = PlayView(album: CatAlbum(model), sounds: Soundboard())
        window.contentView = view
        window.orderFrontRegardless()
        view.useRoom(PlayControls(reset: 0, call: 0, volume: 0, event: { _ in }))
        var options = sc_defaults()
        options.idleDelay = 15
        view.configure(options, command: nil, audible: false, running: true, reducedMotion: false)
        defer { view.stop(); window.contentView = nil; window.close() }

        var events: [Clip] = []
        view.feedback = { if let kind = $0 { events.append(kind) } }
        let origin = CGPoint(x: width * 0.40, y: 216)
        // These CGEvents are converted to local objects and never posted.
        let at = CGPoint(x: origin.x, y: (NSScreen.screens.first?.frame.maxY ?? 0) - origin.y)
        let clock = ProcessInfo.processInfo
        func mouse(_ type: NSEvent.EventType, _ offset: Double = 0, control: Bool = false,
                   stamp: Double? = nil) {
            let p = CGPoint(x: origin.x + offset, y: origin.y)
            let event = NSEvent.mouseEvent(with: type, location: p, modifierFlags: control ? .control : [],
                                           timestamp: stamp ?? clock.systemUptime, windowNumber: window.windowNumber,
                                           context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
            if type == .mouseMoved { view.mouseMoved(with: event) }
            else { window.sendEvent(event) }
        }
        func check(_ expected: Clip...) {
            precondition(events.contains(where: expected.contains),
                         "\(model.name) expected \(expected.map(model.label)), saw \(events.map(model.label))")
            events = []
        }
        func wiggle(seconds: Double, width: Double, hz: Double) {
            let start = clock.systemUptime
            // The fixture stands in for a mouse reporting every 11 ms.
            // Rendering can hold the run loop longer than a full stroke.
            // Deliver late reports together with their original timestamps,
            // so a slow redraw cannot erase the motion we meant to test.
            let step = 0.011
            let count = Int(ceil(seconds / step))
            for i in 0...count {
                let time = min(seconds, Double(i) * step)
                let due = start + time
                let wait = due - clock.systemUptime
                if wait > 0 { spin(wait) }
                let x = i == count ? 0 : width * sin(2 * .pi * hz * time)
                mouse(.mouseMoved, x, stamp: due)
            }
            spin(0.12)
        }

        spin(0.22)
        mouse(.mouseMoved)
        spin(0.26)
        for (down, up, ctrl, expected) in [
            (NSEvent.EventType.leftMouseDown, NSEvent.EventType.leftMouseUp, false, Clip.left),
            (.rightMouseDown, .rightMouseUp, false, .right),
            (.leftMouseDown, .leftMouseUp, true, .right),
        ] {
            mouse(down, control: ctrl)
            spin(0.075)
            mouse(up)
            spin(0.59)
            check(expected)
        }
        for down in [true, false] {
            let cg = CGEvent(mouseEventSource: nil, mouseType: down ? .otherMouseDown : .otherMouseUp,
                             mouseCursorPosition: at, mouseButton: .center)!
            let event = NSEvent(cgEvent: cg)!
            if down { view.otherMouseDown(with: event) }
            else { view.otherMouseUp(with: event) }
            spin(down ? 0.075 : 0.59)
        }
        check(.both)
        for direction: Int32 in [-1, 1] {
            let scroll = CGEvent(scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1,
                                 wheel1: 31 * direction, wheel2: 0, wheel3: 0)!
            scroll.location = at
            view.scrollWheel(with: NSEvent(cgEvent: scroll)!)
            spin(1.16)
            check(.roll)
        }
        wiggle(seconds: 1.27, width: 22, hz: 2.4)
        check(.purr) // this input slot is a play bow on a dog
        mouse(.leftMouseDown)
        spin(0.082)
        mouse(.leftMouseUp)
        spin(0.69)
        check(.left)
        wiggle(seconds: 0.97, width: 80, hz: 4.3)
        check(.spin, .teeter, .trip, .copter, .coin, .timber)
    }

    static func testToy(_ model: CatModel, width: Double) {
        // A real NSWindow off the display. Only this window receives the events.
        let rect = CGRect(x: -16000, y: -9000, width: width, height: 402)
        let w = NSWindow(contentRect: rect, styleMask: .borderless, backing: .buffered, defer: false)
        w.isReleasedWhenClosed = false
        let view = PlayView(album: CatAlbum(model), sounds: Soundboard())
        w.contentView = view
        w.orderFrontRegardless()
        view.useRoom(PlayControls(reset: 0, call: 0, volume: 0, event: { _ in }))
        view.configure(sc_defaults(), command: nil, audible: false, running: true, reducedMotion: false)
        spin(0.16)
        defer { view.stop(); w.contentView = nil; w.close() }
        let props = view.subviews.compactMap { $0 as? PlayProps }.first!
        let ball = props.center
        func mouse(_ type: NSEvent.EventType, _ t: Double) {
            let point = CGPoint(x: ball.x - min(144, width * 0.28) * t, y: ball.y + 32 * t)
            let e = NSEvent.mouseEvent(with: type, location: point, modifierFlags: [],
                                       timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: w.windowNumber,
                                       context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
            // Offscreen NSWindows do not dispatch tracking-area moves.
            // Send just the move to its view, as in testGestures.
            if type == .mouseMoved { view.mouseMoved(with: e) }
            else { w.sendEvent(e) }
            spin(0.022)
        }
        mouse(.mouseMoved, 0)
        spin(0.25)
        // A press during the initial dash is queued until the pet reaches
        // the ball. Measure the swat separately from the approach. Heavy
        // rendering can leave this offscreen window several frames behind.
        let stage = view.subviews.compactMap { $0 as? StageView }.first!
        let arrival = ProcessInfo.processInfo.systemUptime + 2
        while hypot(stage.root.x - ball.x, stage.root.y - ball.y) > sc_defaults().size * 0.89 {
            precondition(ProcessInfo.processInfo.systemUptime < arrival, "Pet did not approach the ball")
            spin(0.012)
        }
        precondition(hypot(props.center.x - ball.x, props.center.y - ball.y) < 1)
        mouse(.leftMouseDown, 0)
        mouse(.leftMouseUp, 0)
        spin(0.48)
        precondition(hypot(props.center.x - ball.x, props.center.y - ball.y) > 16, "Tap missed the ball")
        props.setArea(view.bounds.size, reset: true)
        spin(0.16)
        mouse(.leftMouseDown, 0)
        for j in 1...12 { mouse(.leftMouseDragged, Double(j) / 12) }
        precondition(props.held == SCHoldBall)
        mouse(.leftMouseUp, 1)
        precondition(props.held == SCHoldNothing && props.fetching)
        var pickedUp = false
        let limit = ProcessInfo.processInfo.systemUptime + 8.8
        while props.fetching || props.carrying {
            precondition(ProcessInfo.processInfo.systemUptime < limit, "Throw timed out")
            if props.carrying { pickedUp = true }
            spin(0.03)
        }
        precondition(model.isDog == pickedUp)
    }

    static func main() {
        NSApplication.shared.setActivationPolicy(.prohibited)
        setbuf(stdout,nil)
        if CommandLine.arguments.contains("--paper") {
            PaperChecks.check()
            return
        }
        if CommandLine.arguments.contains("--set-frames") {
            SetChecks.framing(CatModel.files())
            return
        }
        precondition(WindowPage.allCases.map(\.title) == ["Pets", "Play", "Studio", "Settings"])
        if CommandLine.arguments.contains("--profiles") {
            checkProfiles(CatModel.files())
            return
        }
        testIdleMigration()
        ClickChecks.check()
        testDot()
        print("Dot colors, sizes, exact center, typing, persistence and reset checked")
        let files = CatModel.files()
        precondition(files.count == 118)
        SpaceChecks.check(CatModel(url: files[0])!)
        EdgeChecks.check(files)
        ZoomChecks.check(files)
        DreamChecks.check(files)
        MouthChecks.check(files)
        UpdateChecks.check()
        GameModeChecks.check()
        ArrowChecks.check()
        ShakeChecks.check(files)
        FreeRoamChecks.check()
        PaperChecks.check()
        VideoChecks.check()
        PlayChecks.check(files)
        LookChecks.check(files)
        FamilyChecks.check(files)
        try! ExchangeChecks.check(files)
        LoadingChecks.check(files)
        checkProfiles(files)
    }

    static func checkProfiles(_ files: [URL]) {
        let totals = [18, 21, 11, 11, 6, 6, 7, 7, 6, 4, 6, 7, 4, 4]
        precondition(totals.reduce(0, +) == files.count)
        precondition(totals.count == PetSpecies.allCases.count)
        for (family, total) in zip(PetSpecies.allCases, totals) {
            precondition(files.filter { CatModel.family(named: CatModel.name($0)) == family }.count == total)
        }
        testCreator(files)
        testEffects(CatModel(url: files[0])!)
        print("Saved and edited two independent designs. Checked headwear, clothing, cue timing and audio decoding.")
        testVoices(files)
        print("Species, reactions, voice routing and speech checked through two passes of the picker")
        for file in files {
            autoreleasepool { testProfile(CatModel(url: file)!) }
        }
        print("Profiles, original colors, eyes, paws and outfits checked for \(files.count) pets")
        testFields()
        print("Text fields, negative display origins, secure fields, delayed replies and input checked")
        for name in ["Shadow", "Koda", "Clover", "Ember", "Jun", "Bandit", "Brook", "Noodle", "Pretzel"] {
            let model = CatModel(url: files.first { CatModel.name($0) == name }!)!
            testGestures(model, width: model.isDog ? 380 : 862)
            print("\(name) taps, Control-click, wheels, \(model.label(.purr)), interruption and tumble passed")
        }
        for id in ["Biscuit", "Shadow", "Sunny", "Clover", "Ember", "Jun", "Bandit", "Brook", "Noodle"] {
            let file = files.first { CatModel.name($0) == id }!
            testToy(CatModel(url: file)!, width: id == "Sunny" ? 380 : 862)
            print("Checked throw and \(CatModel.family(named: id).canine ? "fetch" : "swat") with \(id)")
        }
    }
}

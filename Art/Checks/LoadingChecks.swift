import AppKit
import ShadowCore

@testable import ShadowMac

@MainActor enum LoadingChecks {
    static func check(_ files: [URL]) {
        var loads = LoadWatch()
        func step(
            _ t: Double, cursor: Bool = false, allowed: Bool = true, button: Bool = false,
            reduced: Bool = false
        ) -> Int32 {
            loads.step(now: t, cursor: cursor, allowed: allowed, interrupt: button, reduce: reduced)
        }
        let chase = Int32(SCWaitChase.rawValue)
        let old = Int32(SCWaitSpinner.rawValue)
        loads.launched(1, now: 0)
        precondition(step(0) == 0 && step(0.10) == chase)
        loads.launched(2, now: 0.56)
        loads.finished(1)
        precondition(step(5) == chase)
        loads.finished(2)
        precondition(step(5.05) == 0)
        precondition(step(5.1, cursor: true) == 0 && step(5.25, cursor: true) == old)
        precondition(step(5.27) == old && step(5.46) == 0)
        loads.launched(3, now: 6)
        precondition(
            step(6) == 0 && step(6.11) == chase && step(6.12, button: true) == 0 && step(6.55) == 0)
        loads.finished(3)
        precondition(step(6.56) == 0)
        precondition(
            step(7, cursor: true, allowed: false) == 0 && step(7.4, cursor: true, allowed: false) == 0)
        precondition(step(7.6) == 0)
        precondition(
            step(8, cursor: true, reduced: true) == 0 && step(8.2, cursor: true, reduced: true) == old)
        loads.reset()
        precondition(!loads.anticipating && !loads.needsFrames)
        for hz in [30, 60, 120] {
            for speed in [0.5, 1, 2] {
                var ring = LoadingChase()
                let dt = 1 / Double(hz)
                var prev = [LoadingChase.Runner]()
                for i in 0..<(hz * 9) {
                    let u = Double(i) * dt
                    ring.advance(dt, running: u < 7.9, speed: speed)
                    let positions = (0..<5).map(ring.runner)
                    precondition((0...1).contains(ring.extensionAmount))
                    precondition(ring.mainScale > 0 && ring.squash > -0.1 && ring.squash < 0.2)
                    for (index, pet) in positions.enumerated() {
                        precondition((0..<LoadingChase.frames).contains(pet.frame))
                        precondition((0...1).contains(pet.pull))
                        if index > 0 { precondition(pet.pull <= positions[index - 1].pull + 1e-10) }
                        precondition(hypot(pet.x, pet.y) + 0.55 * pet.scale < 0.62)
                        if !prev.isEmpty {
                            precondition(hypot(pet.x - prev[index].x, pet.y - prev[index].y) < 5.4 * dt)
                        }
                    }
                    prev = positions
                }
                precondition(!ring.active && ring.mainScale == 1 && ring.mainOpacity == 1)
                ring.advance(0.08, running: true, speed: speed)
                ring.advance(0.08, running: false, speed: speed)
                precondition(!ring.active)
                // Drop a load before the runners are out and resume it as
                // the necks are rejoining. Keep the same orbit and silhouette.
                for i in 0..<(3 * hz) {
                    let t = Double(i) / Double(hz)
                    let before = ring.extensionAmount
                    let separate = t < 0.32 || (t >= 0.44 && t < 0.69) || t >= 0.86
                    ring.advance(dt, running: separate, speed: speed)
                    let delta = ring.extensionAmount - before
                    precondition(separate ? delta >= -1e-12 : delta <= 1e-12)
                    precondition(abs(delta) < 3.95 * dt)
                }
                precondition(ring.spread == 1)
                ring.advance(dt, running: false, speed: speed, interrupt: true)
                for _ in 1...Int(ceil(0.135 * Double(hz))) {
                    ring.advance(dt, running: false, speed: speed)
                }
                precondition(!ring.active && ring.squash == 0)
            }
        }
        let specialNames = Set(["Frankie", "Schnitzel", "Pretzel"])
        var found = Set<String>()
        for url in files {
            let name = CatModel.name(url)
            if !specialNames.contains(name) { continue }
            let dog = CatModel(url:url)!
            precondition(dog.dachshund)
            for kind in [old,chase] {
                precondition(sc_wait_style(dog.handle,kind,0) == SCWaitLongDog.rawValue)
                precondition(sc_wait_style(dog.handle,kind,1) == old)
            }
            let runner = sc_create(321)!
            defer { sc_destroy(runner) }
            sc_use_model(runner,dog.motionHandle)
            sc_cursor_mode(runner,2)
            let surface = CatView(frame:NSRect(x:0,y:0,width:400,height:400))
            var input = SCInput()
            input.pointer = SCPoint(x:330,y:290)
            input.screen = SCDisplay(left:0,top:0,width:1600,height:900)
            input.scale = 1
            for step in 0..<182 {
                if step == 32 { sc_loading(runner,sc_wait_style(dog.handle,chase,0)) }
                if step == 138 { sc_loading(runner,0) }
                input.now += 1.0/60
                let f = sc_step(runner,sc_defaults(),input)
                precondition(f.hotspot.x==330 && f.hotspot.y==290)
                if step % 6 != 0 { continue }
                var p=SCPortrait()
                sc_portrait(runner,&p)
                precondition(!wheel(&p))
                if step>66 && step<137 { precondition(p.elevation>0.85) }
                precondition(surface.show(dog,p,at:CGPoint(x:200,y:175)))
                precondition(surface.layer?.sublayers?.count == 1)
            }
            surface.rest()
            found.insert(name)
        }
        precondition(found == specialNames)
        for family in PetSpecies.allCases {
            let model = CatModel(url: files.first { CatModel.name($0) == family.favorite }!)!
            let engine = sc_create(478)!
            defer { sc_destroy(engine) }
            sc_use_model(engine, model.motionHandle)
            sc_cursor_mode(engine, 2)
            var input = SCInput()
            input.pointer = SCPoint(x: 280, y: 160)
            input.screen = SCDisplay(left: -200, top: -125, width: 1700, height: 920)
            input.scale = 1
            var frame = SCOutput()
            let options = sc_defaults()
            func advance(_ count: Int) {
                for _ in 0..<count {
                    input.now += 1.0 / 60
                    frame = sc_step(engine, options, input)
                    precondition(frame.hotspot.x == input.pointer.x && frame.hotspot.y == input.pointer.y)
                }
            }
            advance(60)
            sc_loading(engine, chase)
            advance(352)
            precondition(frame.clip == Clip.loading.rawValue)
            var portrait = SCPortrait()
            sc_portrait(engine, &portrait)
            precondition(!wheel(&portrait))
            let test = CatView(frame: NSRect(x: 0, y: 0, width: 400, height: 400))
            precondition(
                LoadingLiquid(model: model, pixels: 128) != nil, "Metal must compile the liquid pass")
            func surfaces() -> [CALayer] {
                (test.layer?.sublayers ?? []).filter {
                    !$0.isHidden && $0.opacity > 0 && $0.contents != nil
                }
            }
            let root = CGPoint(x: 200, y: 158)
            var stage = LoadingChase()
            let modelDraws = CatRenderer.shared!.drawings
            for i in 0..<185 {
                stage.advance(1.0 / 60, running: true, speed: 1)
                precondition(test.show(model, portrait, at: root, chase: stage))
                if i == 14 || i == 24 {
                    precondition(surfaces().count == 1 && test.layer?.sublayers?.first?.opacity == 0)
                }
                if i > 38 { precondition(test.layer?.sublayers?.count == 6 && surfaces().count == 5) }
            }
            precondition(CatRenderer.shared!.drawings - modelDraws <= 36)
            let before = CatRenderer.shared!.drawings
            stage.advance(1.0 / 60, running: true, speed: 1)
            precondition(
                test.show(model, portrait, at: root, chase: stage) && before == CatRenderer.shared!.drawings
            )
            sc_loading(engine, 0)
            advance(1)
            precondition(frame.clip != Clip.loading.rawValue)
            for i in 0..<34 {
                stage.advance(1.0 / 60, running: false, speed: 1)
                precondition(test.show(model, portrait, at: root, chase: stage))
                if i == 15 { precondition(surfaces().count == 1 && stage.merging && stage.active) }
            }
            precondition(!stage.active && surfaces().count == 1)
            let main = test.layer!.sublayers!
            precondition(main.count == 1 && main[0].opacity == 1 && main[0].affineTransform().isIdentity)
            sc_loading(engine, old)
            advance(62)
            sc_portrait(engine, &portrait)
            precondition(frame.clip == Clip.loading.rawValue && wheel(&portrait))
            sc_loading(engine, 0)
            input.pressed = 1
            advance(1)
            precondition(frame.clip != Clip.loading.rawValue)
            // Hiding during a short load must unpin all the temporary
            // surfaces so a resumed window cannot show a residual blob.
            for _ in 0..<16 { stage.advance(1 / 60, running: true, speed: 1) }
            precondition(test.show(model, portrait, at: root, chase: stage))
            test.rest()
            precondition(test.isEmpty && surfaces().isEmpty && test.layer?.sublayers?.count == 1)
        }
        print(
            "Loading checked across all families. Overlapping launches, input priority, reduced motion, liquid necks, interrupted reunion, cached stride and cleanup."
        )
    }
    static func wheel(_ portrait: inout SCPortrait) -> Bool {
        let count = Int(portrait.markCount)
        return withUnsafeBytes(of: &portrait.marks) {
            $0.bindMemory(to: SCMark.self).prefix(count).contains { $0.kind == Int32(SCMarkWheel.rawValue) }
        }
    }
}

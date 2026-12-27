import AppKit
import ShadowCore

@testable import ShadowMac

@MainActor final class Players {
    let renderer = CatRenderer.shared!
    private var pets = [String: CatModel]()
    private var canvases = [Int: CatRenderer.Canvas]()
    let path: URL
    private var plates = [String: Plate]()
    init(_ directory: URL) { path = directory }
    func page(_ id: String) -> Plate {
        if let ready = plates[id] { return ready }
        let next = try! Plate(path, id)
        plates[id] = next
        return next
    }
    func pet(_ key: String) -> CatModel {
        if let old = pets[key] { return old }
        let model: CatModel
        if key == "Acorn" || key == "Phlox" {
            var pet = try! PetFile.read(URL(fileURLWithPath: "Art/Creator/Acorn.shadowpet"), starting: .cat)
            pet.template = "Shadow"
            pet.movement = key == "Acorn" ? .cat : .redPanda
            model = try! pet.draft().model
        } else {
            let split = key.split(separator: "/").map(String.init)
            let src = CatModel.files().first { CatModel.name($0) == split[0] }!
            let plain = CatModel(url: src)!
            var finish = PetFinish()
            if split.count > 1 {
                if let design = PetLook.catalog.first(where: { $0.id == split[1] }) {
                    precondition(design.base == plain.name)
                    finish.selectLook(design)
                    if split.count > 2 {
                        let set = OutfitSet.fresh.first { $0.id == split[2] }!
                        finish = finish.withOutfit(set.clothes)
                    }
                } else {
                    finish.wearMeme(PetMeme(rawValue: split[1]))
                }
            }
            model = plain.wearing(finish)
        }
        pets[key] = model
        return model
    }
    func render(
        _ b: Board, _ model: CatModel, _ p: SCPortrait, at foot: CGPoint, size: Double, line: Bool? = nil
    ) {
        let edge = size < 200 ? 480 : size < 400 ? 832 : 1336
        if canvases[edge] == nil { canvases[edge] = renderer.canvas(wide: edge, high: edge) }
        let canvas = canvases[edge]!
        let w = Double(edge)
        let ratio = 0.695
        let scale = w * ratio / (4.76 * p.span)
        let root = point(w * 0.5, w * 0.677)
        precondition(
            renderer.draw(
                model, p, on: canvas, root: root, pixels: scale, outline: line ?? !model.hasPaleLine))
        let img = CatRenderer.image(canvas)!
        let side = size * 1.54 / ratio
        b.image(img, CGRect(x: foot.x - side * 0.5, y: foot.y - side * 0.677, width: side, height: side))
    }
    func pose(
        _ b: Board, _ key: String, _ clip: Clip, _ phase: Double, _ yaw: Double,
        _ foot: CGPoint, _ size: Double, outline: Bool? = nil, action: Double? = nil
    ) {
        let m = pet(key)
        var p = m.portrait(clip, phase: phase - floor(phase), yaw: yaw, size: 108)
        if let t = action, let style = m.meme {
            sc_model_flourish(
                m.motionHandle, style.kind, min(1, max(0, t)), -1, 0.05 + 0.56 * t, yaw, 108, &p)
        }
        render(b, m, p, at: foot, size: size, line: outline)
    }
    func portrait(
        _ b: Board, _ key: String, _ clip: Clip, _ time: Double, _ yaw: Double, at box: CGRect,
        _ extra: Double = 1
    ) {
        let turn = 0.5 - 0.075 * sin(yaw)
        let size = box.width * (key == "Acorn" || key == "Phlox" ? 0.73 : 0.78) * extra
        pose(
            b, key, clip, time / clip.seconds, yaw,
            point(box.minX + box.width * turn, box.minY + box.height * 0.788), size)
    }
    func clear() {
        pets.removeAll()
        plates.removeAll()
    }
}

@MainActor final class PointerTake {
    let model: CatModel
    let engine = sc_create(1971)!
    var input = SCInput()
    var options = sc_defaults()
    var output = SCOutput()
    var pose = SCPortrait()
    var tick = -1
    var target = CGPoint.zero
    var lastClip = Int32(-1)
    init(
        _ model: CatModel, _ target: CGPoint, width: Double = 1920, height: Double = 1080, scale: Double = 1
    ) {
        self.model = model
        sc_use_model(engine, model.motionHandle)
        sc_cursor_mode(engine, 2)
        sc_nap_after(engine, 60)
        input.screen = SCDisplay(left: 0, top: 0, width: width, height: height)
        input.scale = scale
        options.size = 114
        options.idleDelay = 15
        for _ in 0..<84 { step(target) }
    }
    deinit { sc_destroy(engine) }
    func step(_ p: CGPoint, down: Bool = false, press: UInt32 = 0, scroll: Double = 0) {
        target = p
        input.pointer = SCPoint(x: p.x, y: p.y)
        input.held = down ? 1 : 0
        input.pressed = press
        input.scroll = scroll
        input.now += 1.0 / 60
        output = sc_step(engine, options, input)
        sc_portrait(engine, &pose)
        if output.clip != lastClip && tick >= 0 {
            lastClip = output.clip
            let label = Clip(rawValue: output.clip).map { model.label($0) } ?? "?"
            FileHandle.standardError.write(Data("\(model.name) \(tick) \(label)\n".utf8))
        }
    }
    func draw(_ b: Board, _ cast: Players) {
        let root = point(output.anchor.x, output.anchor.y)
        cast.render(b, model, pose, at: root, size: output.tile / 1.54, line: true)
    }
}

/// Rehearse the same throw recorded in the live hidden window. Sample the
/// Play physics, paw contacts, mouth attachment and chase at a fixed rate.
@MainActor final class FetchTake {
    static let field = CGSize(width: 862, height: 409)
    let dog: PointerTake
    let props = PlayProps(frame: NSRect(origin: .zero, size: FetchTake.field))
    let toys = Toys()
    let rounds = PlayRounds()
    static let mouseFrame = 282
    let ball: CGPoint
    var caught = false, returned = false
    let h = FetchTake.field.height
    init(_ cast: Players) {
        let model = cast.pet("Biscuit")
        dog = PointerTake(model, point(428, 258), width: Self.field.width, height: Self.field.height)
        props.fit(model)
        props.setArea(props.bounds.size, reset: true)
        toys.family = .dog
        toys.setArea(props.bounds.size)
        rounds.resize(props.bounds.size)
        rounds.action(.place(.box, point(124, 80)), props: props, toys: toys, pointer: .zero)
        ball = point(props.center.x, h - props.center.y)
    }
    func seek(_ n: Int) {
        while dog.tick < n {
            dog.tick += 1
            let i = dog.tick
            let start = point(428, 258)
            let release = point(ball.x - 122, ball.y - 34)
            var p = move(start, ball, ease(Double(i), 0, 39), arc: 44)
            let type: NSEvent.EventType
            if i < 39 {
                type = .mouseMoved
            } else if i == 39 {
                type = .leftMouseDown
            } else if i < 66 {
                type = .leftMouseDragged
                p = move(ball, release, pow(clamp((Double(i) - 43) / 22), 1.54))
            } else if i == 66 {
                type = .leftMouseUp
                p = release
            } else {
                type = .mouseMoved
                p = release
            }
            if i == Self.mouseFrame {
                precondition(returned)
                rounds.action(.place(.mouse, point(266, 100)), props: props, toys: toys, pointer: p)
            }
            let local = point(p.x, h - p.y)
            let event = NSEvent.mouseEvent(
                with: type, location: local, modifierFlags: [], timestamp: dog.input.now,
                windowNumber: 0, context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
            props.handle(event, at: local, now: dog.input.now)
            dog.input.hold = Int32(props.held.rawValue)
            dog.step(p, down: i >= 39 && i < 66)
            let l = props.animate(dog.output, picture: dog.pose, now: dog.input.now, elapsed: 1 / 60)
            _ = toys.animate(dog.output, now: dog.input.now, elapsed: 1 / 60)
            let chase = rounds.tick(1 / 60, frame: dog.output, pointer: local, props: props, toys: toys)
            // Keep the throw in charge until the dog has brought the ball back.
            sc_lure(dog.engine, l ?? chase ?? SCLure())
            props.holdBall(&dog.pose, now: dog.input.now)
            if props.carrying { caught = true }
            if caught && !props.carrying { returned = true }
            if i == 352 { precondition(caught && returned, "Fetch did not finish") }
        }
    }
    func paint(_ b: Board, _ cast: Players) {
        if !props.carrying {
            b.layer {
                b.c.translateBy(x: 0, y: h)
                b.c.scaleBy(x: 1, y: -1)
                b.c.beginTransparencyLayer(auxiliaryInfo: nil)
                NSGraphicsContext.saveGraphicsState()
                NSGraphicsContext.current = NSGraphicsContext(cgContext: b.c, flipped: false)
                props.draw(props.bounds)
                NSGraphicsContext.restoreGraphicsState()
                b.c.endTransparencyLayer()
            }
        }
        func overlay(_ layers: ToyLayer) {
            for l in layers.layer?.sublayers ?? [] where !l.isHidden && l.opacity > 0 {
                guard let content = l.contents, CFGetTypeID(content as CFTypeRef) == CGImage.typeID else {
                    continue
                }
                let art = content as! CGImage
                b.layer(Double(l.opacity)) {
                    b.c.translateBy(x: l.position.x, y: h - l.position.y)
                    b.c.scaleBy(x: 1, y: -1)
                    b.c.concatenate(l.affineTransform())
                    b.c.draw(
                        art,
                        in: CGRect(
                            x: -l.anchorPoint.x * l.bounds.width, y: -l.anchorPoint.y * l.bounds.height,
                            width: l.bounds.width, height: l.bounds.height))
                }
            }
        }
        overlay(rounds.floor)
        overlay(toys.floor)
        dog.draw(b, cast)
        overlay(props.mouth)
        overlay(toys.cover)
        overlay(rounds.cover)
        let mouse = cast.page("room").at("Mouse")
        let frame = Double(dog.tick)
        let press = Double(Self.mouseFrame)
        let p = move(dog.target, mouse, kick(frame, press - 33, press, press + 35), arc: 18)
        b.cursor(p, 6, kick(frame, press - 6, press, press + 12) + kick(frame, 33, 39, 54))
    }
}

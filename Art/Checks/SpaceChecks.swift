import AppKit
import Metal
import QuartzCore
import ShadowCore

@testable import ShadowMac

@MainActor enum SpaceChecks {
    private static func checkGestures() {
        var transition = WorkspaceTransition()
        var fingers = SCGesture()
        fingers.live = 1
        fingers.kind = Int32(SCGesturePinch.rawValue)
        transition.track(fingers, at: 1)
        precondition(!transition.active(at: 1))
        for kind in [SCGestureSwipe, SCGestureGather] {
            fingers.kind = Int32(kind.rawValue)
            fingers.live = 1
            for i in 0...240 {
                let now = 2 + Double(i) / 120
                transition.track(fingers, at: now)
                precondition(transition.active(at: now))
            }
            fingers.live = 0
            transition.track(fingers, at: 4.4)
            precondition(transition.active(at: 4.5) && !transition.active(at: 4.7))
            transition = WorkspaceTransition()
        }
        transition.begin(at: 5)
        precondition(transition.active(at: 5.25) && !transition.active(at: 6))
    }

    /// No display link is attached here. The short transition timer needs
    /// to cover the gap and go quiet again, including on a pause.
    private static func checkMissedFrames() {
        var frames = 0
        let pulse = Pulse { frames += 1 }
        pulse.start(on: nil)
        pulse.bridge(until: ProcessInfo.processInfo.systemUptime + 0.4)
        pump { frames > 1 }
        pulse.bridge(until: ProcessInfo.processInfo.systemUptime)
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
        let ended = frames
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.06))
        precondition(frames == ended)
        pulse.bridge(until: ProcessInfo.processInfo.systemUptime + 2)
        pulse.stop()
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.06))
        precondition(!pulse.running && frames == ended)
    }

    private static func pump(until finished: () -> Bool) {
        let limit = CACurrentMediaTime() + 2
        while !finished() && CACurrentMediaTime() < limit {
            RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.005))
        }
        precondition(finished())
    }

    private static func checkWindowChanges() {
        let ui = "com.apple.screencaptureui"
        precondition(!Surroundings.isSelector(owner: ui, level: 24, coversDisplay: true))
        precondition(Surroundings.isSelector(owner: ui, level: 1498, coversDisplay: false))
        precondition(Surroundings.isSelector(owner: nil, level: 1498, coversDisplay: true))
        precondition(!Surroundings.isSelector(owner: "com.apple.SecurityAgent", level: 1498, coversDisplay: false))
        precondition(!Surroundings.isSelector(owner: nil, level: 0, coversDisplay: true))
        let picker = Surroundings { id, _, _ in
            let shield = id == 30 || id == 31
            return Surroundings.Reading(level: shield ? 1498 : 24, covers: shield, screenshot: shield)
        }
        picker.check(window: 30, pet: 9, now: 1)
        pump { picker.screenshot }
        picker.check(window: 31, pet: 9, now: 2)
        precondition(picker.screenshot, "The crosshair must survive a display change")
        pump { picker.level == 1498 }
        picker.check(window: 32, pet: 9, now: 3)
        pump { !picker.screenshot }
        picker.check(window: 30, pet: 9, now: 4)
        pump { picker.screenshot }
        picker.forget()
        precondition(!picker.screenshot)

        let read = DispatchSemaphore(value: 0)
        let resume = DispatchSemaphore(value: 0)
        let second = DispatchSemaphore(value: 0)
        let observer = Surroundings { id, _, _ in
            precondition(!Thread.isMainThread)
            if id == 1 || id == 24 {
                read.signal()
                precondition(resume.wait(timeout: .now() + 2) == .success)
                return Surroundings.Reading(level: 101, dialog: true, covers: true)
            }
            precondition(id == 23 || id == 25, "Queued an obsolete window")
            second.signal()
            return Surroundings.Reading(level: id, dock: id == 23)
        }
        var applied: [Int] = []
        observer.changed = { [weak observer] in
            precondition(Thread.isMainThread)
            if let observer { applied.append(observer.level) }
        }
        observer.check(window: 1, pet: 2, now: 0)
        precondition(read.wait(timeout: .now() + 1) == .success)
        precondition(observer.keepDock(now: 0.01) && !observer.keepDock(now: 0.1))
        for id in 2...23 { observer.check(window: id, pet: 2, now: 1) }
        resume.signal()
        pump { observer.level == 23 }
        precondition(second.wait(timeout: .now()) == .success)
        precondition(observer.belongsToDock && !observer.overDialog && !observer.takesOver)
        observer.check(window: 24, pet: 2, now: 2)
        precondition(read.wait(timeout: .now() + 1) == .success)
        observer.forget()
        observer.check(window: 25, pet: 3, now: 3)
        resume.signal()
        pump { observer.level == 25 }
        precondition(applied == [23, 25])
        precondition(!observer.belongsToDock && !observer.overDialog && !observer.takesOver)
    }

    /// Once a pose is available, the room must still accept pointer input,
    /// move the toy and close while the next pose waits for Metal.
    private static func checkPlay(_ model: CatModel) {
        let window = NSWindow(
            contentRect: CGRect(x: -19000, y: -13000, width: 862, height: 402),
            styleMask: .borderless, backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        let view = PlayView(album: CatAlbum(model), sounds: Soundboard())
        window.contentView = view
        window.orderFrontRegardless()
        defer { window.close() }
        view.useRoom(PlayControls(reset: 0, call: 0, volume: 0, event: { _ in }))
        func refresh() {
            view.configure(sc_defaults(), command: nil, audible: false, running: true, reducedMotion: false)
        }
        refresh()
        let stage = view.subviews.compactMap { $0 as? StageView }.first!
        let props = view.subviews.compactMap { $0 as? PlayProps }.first!
        let p = props.center
        func send(_ type: NSEvent.EventType) {
            let event = NSEvent.mouseEvent(
                with: type, location: p, modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime,
                windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
            if type == .mouseMoved { view.mouseMoved(with: event) }
            else { window.sendEvent(event) }
        }
        send(.mouseMoved)
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.42))
        let studio = CatRenderer.shared!
        let gate = studio.device.makeSharedEvent()!
        let blocker = studio.queue.makeCommandBuffer()!
        blocker.encodeWaitForEvent(gate, value: 1)
        blocker.commit()
        DispatchQueue.global().asyncAfter(deadline: .now() + 1.5) { gate.signaledValue = 1 }
        let before = studio.drawings
        send(.leftMouseDown)
        send(.leftMouseUp)
        let until = Date(timeIntervalSinceNow: 1.1)
        while hypot(props.center.x - p.x, props.center.y - p.y) <= 16 && Date() < until {
            refresh()
            RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.012))
        }
        let moved = hypot(props.center.x - p.x, props.center.y - p.y) > 16
        let jobs = studio.drawings - before
        view.stop()
        window.contentView = nil
        let pending = gate.signaledValue == 0
        gate.signaledValue = 1
        let done = studio.queue.makeCommandBuffer()!
        done.commit()
        done.waitUntilCompleted()
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.04))
        precondition(pending && moved, "The tap waited for the pet renderer")
        precondition(jobs <= 2 && stage.isEmpty, "Play retained stale frames")
        print("Play input stayed responsive through a blocked GPU frame and a closed window")
    }

    static func check(_ model: CatModel) {
        checkGestures()
        checkMissedFrames()
        checkWindowChanges()
        checkPlay(model)
        let panel = CompanionPanel(
            on: Display(frame: CGRect(x: -18000, y: -12000, width: 820, height: 490)))
        defer { panel.close() }
        let stage = panel.surface
        let cat = stage.subviews.compactMap { $0 as? CatView }.first!
        let page = cat.layer!.sublayers!.first!
        let dot = stage.subviews.compactMap { $0 as? PointerDot }.first!.layer!.sublayers!.first!
        let renderer = CatRenderer.shared!
        func pose(_ i: Int, as selected: CatModel? = nil) {
            let actor = selected ?? model
            let at = SCPoint(x: 130.25 + Double(i) * 8, y: 211.5)
            var frame = SCOutput()
            frame.anchor = at
            frame.hotspot = at
            frame.opacity = 1
            let pose = actor.portrait(.run, phase: Double(i % 10) / 10, yaw: 0.5, size: 108)
            stage.show(actor, pose, frame, dotted: true, place: { CGPoint(x: $0.x, y: $0.y) })
            precondition(abs(dot.position.x - at.x) <= 0.5 && abs(dot.position.y - at.y) <= 0.5)
        }
        pose(0)
        pump { page.contents != nil }
        let oldPoint = page.position
        let initial = page.contents as AnyObject?
        let gate = renderer.device.makeSharedEvent()!
        let barrier = renderer.queue.makeCommandBuffer()!
        barrier.encodeWaitForEvent(gate, value: 1)
        barrier.commit()
        // If drawing blocks, the watchdog still lets the test finish.
        DispatchQueue.global().asyncAfter(deadline: .now() + 0.35) { gate.signaledValue = 1 }
        let count = renderer.drawings
        let start = CACurrentMediaTime()
        for i in 1...20 { pose(i) }
        let time = CACurrentMediaTime() - start
        let pending = gate.signaledValue == 0
        let before = page.contents as AnyObject?
        gate.signaledValue = 1
        print(
            "During a GPU stall, 20 desktop updates took \(Int(time * 1000)) ms. Metal submissions \(renderer.drawings - count)."
        )
        precondition(pending && before === initial, "Desktop waited for the GPU")
        precondition(renderer.drawings == count + 1)
        precondition(abs(page.position.x - oldPoint.x - 160) < 0.01)
        pump { page.contents as AnyObject? !== initial }
        precondition(abs(page.position.x - oldPoint.x - 160) < 0.01)
        // A result queued before a Space switch cannot resurrect a hidden panel.
        pose(21)
        stage.clear()
        let done = renderer.queue.makeCommandBuffer()!
        done.commit()
        done.waitUntilCompleted()
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.04))
        precondition(stage.isEmpty && page.contents == nil && dot.isHidden)
        pose(22)
        pump { page.contents != nil }
        precondition(!stage.isEmpty && !dot.isHidden)
        stage.rest()
        // Restart with one canvas, hide, then switch pets while the third
        // canvas is in flight. Never paint over the one still on display.
        let other = CatModel(url: CatModel.files().first { $0 != model.url }!)!
        pose(23)
        stage.clear()
        pose(24)
        pump { page.contents != nil }
        let visible = page.contents as AnyObject?
        let lock = renderer.device.makeSharedEvent()!
        let hold = renderer.queue.makeCommandBuffer()!
        hold.encodeWaitForEvent(lock, value: 1)
        hold.commit()
        DispatchQueue.global().asyncAfter(deadline: .now() + 1.5) { lock.signaledValue = 1 }
        let drawn = renderer.drawings
        pose(25)
        pose(26, as: other)
        // An asynchronous pet switch keeps the previous image visible
        // until the replacement has actually finished on the GPU.
        precondition(lock.signaledValue == 0 && renderer.drawings == drawn + 2)
        precondition(page.contents as AnyObject? === visible && !stage.isEmpty)
        lock.signaledValue = 1
        pump { page.contents as AnyObject? !== visible }
        let replacement = page.contents as AnyObject?
        precondition(visible != nil && replacement != nil && replacement !== visible)
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.04))
        precondition(page.contents as AnyObject? === replacement)
        stage.rest()
        print("Space checks passed for stale window replies, pointer accuracy and delayed frames")
    }
}

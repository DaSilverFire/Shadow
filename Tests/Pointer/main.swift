import AppKit

// Checks CursorLease against the window server of this Mac. It starts itself again
// as a stand-in for the Dock, as a game that hides its own pointer, and as a copy of
// Shadow that gets killed. Your arrow comes and goes for a few seconds while it runs.
// Quit Shadow first, or the two of them will compete. `script/test_pointer.sh` does it all.

typealias Connection = @convention(c) () -> Int32
typealias Property = @convention(c) (Int32, Int32, CFString, CFTypeRef) -> Int32
typealias One = @convention(c) (Int32) -> Int32
typealias Two = @convention(c) (Int32, Int32) -> Int32
typealias Region = @convention(c) (CGRect) -> Unmanaged<CFTypeRef>?
typealias Reserve = @convention(c) (Int32, CFTypeRef?) -> Int32
let process = dlopen(nil, RTLD_LAZY)
func call<T>(_ name: String, _ type: T.Type) -> T {
    guard let found = dlsym(process, name) else {
        print("This version of macOS has no \(name).")
        exit(2)
    }
    return unsafeBitCast(found, to: type)
}
let app = NSApplication.shared
app.setActivationPolicy(.accessory)
func area(_ inset: Double) -> CGRect {
    let p = CGEvent(source: nil)?.location ?? .zero
    return CGRect(x: p.x - inset, y: p.y - inset, width: inset * 2, height: inset * 2)
}

let arguments = CommandLine.arguments
var kept: CursorLease?
if arguments.count > 1, arguments[1] != "--overview" {
    let id = call("CGSMainConnectionID", Connection.self)()
    let property = call("CGSSetConnectionProperty", Property.self)
    let force = call("CGSForceShowCursor", One.self)
    let pointer = call("CGSSetSystemDefinedCursor", Two.self)
    let region = call("CGRegionCreateWithRect", Region.self)
    let reserve = call("SLSSetCursorRegionLock", Reserve.self)
    if arguments[1] == "victim" {
        // A new process, so this also covers taking over right after launch.
        let lease = CursorLease()
        let began = ProcessInfo.processInfo.systemUptime
        while !lease.claim(now: ProcessInfo.processInfo.systemUptime),
            ProcessInfo.processInfo.systemUptime - began < 0.3
        { usleep(8000) }
        lease.shelter(area(4000))
        kept = lease
    }
    func allow(_ on: Bool) {
        _ = property(id, id, "SetsCursorInBackground" as CFString, on ? kCFBooleanTrue : kCFBooleanFalse)
    }
    while let line = readLine() {
        for word in line.split(separator: " ") {
            switch word {
            case "allow": allow(true)
            case "leave": allow(false)
            // What the Dock does each time the pointer moves over it.
            case "enter":
                _ = reserve(id, region(area(260))?.takeRetainedValue())
                _ = pointer(id, 0)
                _ = force(id)
            case "exit": _ = reserve(id, nil)
            case "beam": _ = pointer(id, 1)
            case "hide": CGDisplayHideCursor(CGMainDisplayID())
            case "show": CGDisplayShowCursor(CGMainDisplayID())
            default: break
            }
        }
        print("done")
        fflush(stdout)
    }
    exit(0)
}

final class Actor {
    private let process = Process()
    private let input = Pipe()
    private let output = Pipe()
    init(_ role: String) throws {
        process.executableURL = URL(fileURLWithPath: arguments[0])
        process.arguments = [role]
        process.standardInput = input
        process.standardOutput = output
        try process.run()
    }
    func does(_ words: String) {
        input.fileHandleForWriting.write(Data((words + "\n").utf8))
        _ = output.fileHandleForReading.availableData
    }
    func kill() {
        Darwin.kill(process.processIdentifier, SIGKILL)
        process.waitUntilExit()
    }
}
var failures = 0
var checks = 0
func check(_ passed: Bool, _ what: String) {
    checks += 1
    if !passed { failures += 1 }
    print("  \(passed ? "ok    " : "FAILED") \(what)")
}
var now: Double { ProcessInfo.processInfo.systemUptime }
func pause(_ seconds: Double) { RunLoop.main.run(until: Date(timeIntervalSinceNow: seconds)) }

let lease = CursorLease()
var hidden: Bool {
    pause(0.06)
    return lease.pointerIsVisible == false
}
guard lease.pointerIsVisible == true else {
    print("Something is hiding the arrow already. Quit Shadow and try again.")
    exit(2)
}
let dock = try Actor("dock")
let game = try Actor("game")

print("Plain hiding and showing")
_ = lease.prepare()
pause(0.05)
check(lease.claim(now: now) && hidden, "the arrow hides")
lease.release(revoke: true)
check(!hidden, "and comes back")

print("The Dock, when it gets there first")
dock.does("allow enter")
pause(0.1)
check(!lease.claim(now: now) && !hidden, "Shadow is refused and leaves the arrow alone")
dock.does("exit")
pause(0.25)
check(lease.claim(now: now) && hidden, "he gets it once the Dock lets go")
dock.does("enter")
var gaveUp = false
let began = now
while now - began < 1, !gaveUp {
    gaveUp = !lease.acquire(now: now)
    pause(0.008)
}
check(gaveUp && !hidden, "taken from him, he gives up within a second")
dock.does("exit")
pause(0.25)

print("The Dock, when Shadow is there first")
check(lease.claim(now: now) && hidden, "the arrow hides")
lease.shelter(area(4000))
var looks = 0
var seen = 0
let started = now
while now - started < 1 {
    dock.does("enter")
    _ = lease.acquire(now: now)
    for _ in 0..<20 {
        looks += 1
        if lease.pointerIsVisible != false { seen += 1 }
        usleep(400)
    }
}
check(seen == 0, "never shows through (\(seen) of \(looks) looks)")
lease.shelter(nil)
pause(0.03)
dock.does("enter")
check(!hidden, "letting go leaves the Dock its pointer")
dock.does("exit leave")
lease.release(revoke: true)
pause(0.1)

print("A game that hides its own pointer")
game.does("allow beam")
_ = lease.prepare()
pause(0.05)
check(lease.claim(now: now) && hidden, "Shadow hides the arrow")
lease.shelter(area(4000))
game.does("hide")
lease.release(revoke: true)
check(hidden, "asked for at the Dock: still hidden after Shadow steps back")
game.does("show")
check(!hidden, "the game can show it")
pause(0.1)
_ = lease.prepare()
pause(0.05)
check(lease.claim(now: now) && hidden, "Shadow hides the arrow again")
game.does("beam hide")
lease.release(revoke: true)
check(hidden, "asked for anywhere else: still hidden after Shadow steps back")
game.does("show leave")
check(!hidden, "the game can show it")
pause(0.1)

print("When Shadow is in trouble")
let victim = try Actor("victim")
victim.does("answer")
check(hidden, "a second copy hides the arrow")
victim.kill()
check(!hidden, "killed, and the arrow is back at once")
_ = lease.prepare()
pause(0.05)
check(lease.claim(now: now) && hidden, "Shadow hides the arrow")
lease.shelter(area(4000))
usleep(2_500_000)
check(lease.pointerIsVisible == false, "a hang of 2.5 s goes unnoticed")
_ = lease.acquire(now: now)
usleep(3_500_000)
check(lease.pointerIsVisible == true, "after 3 s without a sign of life the arrow is back")
pause(0.05)
_ = lease.acquire(now: now)
check(hidden && lease.rescues == 1, "and he takes over again when he recovers")
lease.release(revoke: true)
if CommandLine.arguments.contains("--overview") {
    print("In Mission Control")
    let door = URL(fileURLWithPath: "/System/Applications/Mission Control.app")
    check(Overview.isHeard, "the window server can say when it opens")
    // The window server only talks to an app that listens to its events.
    func live(_ seconds: Double) {
        let end = Date(timeIntervalSinceNow: seconds)
        while end.timeIntervalSinceNow > 0 {
            if let event = app.nextEvent(matching: .any, until: end, inMode: .default, dequeue: true) { app.sendEvent(event) }
        }
    }
    var heard = 0
    Overview.changed = {
        heard += 1
        lease.shelter(area(-60))
        lease.brace(for: 0.8)
    }
    live(0.3)
    _ = lease.prepare()
    live(0.05)
    _ = lease.claim(now: now)
    var seen = 0, looks = 0
    let watch = Timer(timeInterval: 0.001, repeats: true) { _ in
        looks += 1
        if lease.pointerIsVisible == true { seen += 1 }
        if looks % 8 == 0 { _ = lease.acquire(now: now) }
    }
    RunLoop.main.add(watch, forMode: .common)
    NSWorkspace.shared.openApplication(at: door, configuration: .init())
    live(1.3)
    check(heard > 0, "it opens, and that is heard")
    check(lease.owned && hidden, "the arrow stays hidden while it is open")
    NSWorkspace.shared.openApplication(at: door, configuration: .init())
    live(1.2)
    watch.invalidate()
    check(lease.owned && hidden, "and when it has closed again")
    check(seen * 50 < looks, "it was seen for \(seen) of \(looks) milliseconds")
    lease.release(revoke: true)
}
check(!hidden, "the arrow is back at the end")
print("\(checks) checks, \(failures) failed")
exit(failures == 0 ? 0 : 1)

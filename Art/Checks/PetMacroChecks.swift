// Standalone, never linked into Shadow. Build in a fresh private folder:
//   xcrun swiftc -parse-as-library PetMacro.swift PetMacroChecks.swift -o /absolute/temp/path/probe
// Start "probe --receive" in a separate terminal. Run the other commands
// with that exact executable during its 20-second window. No app launches,
// preferences or desktop actions are involved.
//
// --hide-pet, --toggle-pet and --show-pet each yield exit 0.
// Repeated or mixed commands must yield 64 without a callback.
// An identical copy in another location returns 69, as does a stopped
// receiver. For a negative ACK use --refuse instead of --receive.
// To exercise a delayed acknowledgement send --toggle-pet as soon as the
// --busy receiver prints ready. Expected exit 75, no late toggle.
// Each mode tests an immediate stop and restart, then a second listener
// competing for the same installation. The competing handler must never run.
import Foundation
import Darwin

@main @MainActor
struct PetMacroChecks {
    static func main() {
        let args = Array(CommandLine.arguments.dropFirst())
        if let result = PetMacro.sendIfRequested(args) {
            exit(result)
        }
        guard args == ["--receive"] || args == ["--refuse"] || args == ["--busy"] else {
            precondition(PetMacro.sendIfRequested([]) == nil)
            precondition(PetMacro.sendIfRequested(["--help"]) == nil)
            precondition(PetMacro.sendIfRequested(["--show-pet","--hide-pet"]) == 64)
            precondition(PetMacro.sendIfRequested(["--toggle-pet","extra"]) == 64)
            precondition(PetMacro.sendIfRequested(["other","--hide-pet"]) == 64)
            print("Argument checks passed")
            return
        }
        var visible = true
        let service = PetMacro()
        service.start { _ in preconditionFailure("retired handler") }
        service.stop()
        service.stop()
        service.start { action in
            precondition(Thread.isMainThread)
            guard args[0] != "--refuse" else {
                print("refused")
                fflush(nil)
                return false
            }
            visible = action ?? !visible
            print(action.map { $0 ? "show" : "hide" } ?? "toggle", visible)
            fflush(nil)
            return true
        }
        let duplicate = PetMacro()
        duplicate.start { _ in preconditionFailure("second receiver took the live endpoint") }
        print("ready")
        fflush(nil)
        if args == ["--busy"] { Thread.sleep(forTimeInterval: 2.3) }
        let stop = Date(timeIntervalSinceNow: args == ["--receive"] ? 20 : 1.5)
        while Date() < stop && RunLoop.main.run(mode: .default, before: stop) {}
        duplicate.stop()
        service.stop()
        print("stopped")
    }
}

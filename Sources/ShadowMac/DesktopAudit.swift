#if SHADOW_AUDIT
    import AppKit
    import ShadowCore
    /// Test builds only. No coordinates, raw events, keys, window titles, or
    /// external processes are recorded. The opt-in output is a local tally.
    final class DesktopAudit {
        static weak var development: DesktopAudit?
        private var stageClips: [String: Int] = [:]
        private var stageLast: Int32 = -1
        private var stageFrames: [String: Set<Int32>] = [:]
        func preview(_ clip: Int32, _ frame: Int32) {
            guard let current = Clip(rawValue: clip) else { return }
            let key = current.title
            let registered = stageFrames[key, default: []].insert(frame).inserted
            if stageLast != clip {
                stageClips[key, default: 0] += 1
                stageLast = clip
                persist()
            } else if registered && frame == current.count - 1 {
                persist()
            }
        }
        private var toys: [String: Int] = [:]
        func toy(_ key: String) {
            toys[key, default: 0] += 1
            persist()
        }
        private var animatedSamples = 0
        private var actualRest = Set<Int32>()
        private var actualSteps = 0
        private var previousRest: Int32?
        var inspectingRest: Bool { animatedSamples < 620 }
        func sampleRest(_ i: Int32?) {
            animatedSamples += 1
            if let i {
                actualRest.insert(i)
                if previousRest != i { actualSteps += 1 }
                previousRest = i
            }
        }
        private let file: URL
        private var counts: [String: Int] = [:]
        private var last: Int32 = -1
        private var previous: Int32 = -1
        private var changes = 0
        private var ticks = 0
        private var states: [String: Int] = [:]
        private var cursorHidden = false
        private var systemVisible: Bool?
        private var maskedTicks = 0
        var misses = 0
        var renewals = 0
        var fallbacks = 0
        private var turns = [String: Int]()
        private var rendered: [String: Set<Int32>] = [:]
        private var completePasses: [String: Int] = [:]
        private var lastFrame: Int32 = -1
        private var counting = false
        private var maxStep = 0
        private var lastHeading: Int32?
        private var precisionError = 0.0
        private var measurements = 0
        private var trackingWindows = true
        func hidden() {
            panelVisible = false
            panelActive = false
            lastHeading = nil
            last = -1
            counting = false
            persist()
        }
        func cursorReport(hidden: Bool, visible: Bool?) {
            cursorHidden = hidden
            systemVisible = visible
            if hidden && visible == false { maskedTicks += 1 }
        }
        private var lastState = "Starting"
        private var panelVisible = false
        private var panelActive = false
        private var eventAgreement = 0
        private var eventChecks = 0
        private var windowObservations = 0
        private var panelsOK = true
        private var written = 0.0
        private var headings = Set<Int32>()
        private var monitorEvents: [String: Int] = [:]
        static func fromArguments() -> DesktopAudit? {
            let args = ProcessInfo.processInfo.arguments
            guard let i = args.firstIndex(of: "--audit-file"), i + 1 < args.count else { return nil }
            let audit = DesktopAudit(url: URL(fileURLWithPath: args[i + 1]))
            development = audit
            return audit
        }
        private init(url: URL) { file = url }
        func event(_ event: NSEvent) {
            let name: String
            switch event.type {
            case .leftMouseDown: name = "primary"
            case .rightMouseDown: name = "secondary"
            case .otherMouseDown: name = "other"
            case .scrollWheel: name = "scroll"
            case .leftMouseDragged, .rightMouseDragged, .otherMouseDragged: name = "drag"
            default: return
            }
            if event.type == .leftMouseDown || event.type == .rightMouseDown
                || event.type == .otherMouseDown,
                let cg = event.cgEvent, let screen = NSScreen.screens.first
            {
                let current = NSEvent.mouseLocation
                let difference = hypot(
                    current.x - cg.location.x, current.y - (screen.frame.maxY - cg.location.y))
                eventChecks += 1
                if difference <= 1 { eventAgreement += 1 }
            }
            monitorEvents[name, default: 0] += 1
        }
        func note(frame: SCOutput, input: SCInput, panels: [CompanionPanel]) {
            ticks += 1
            if frame.sprite != previous {
                changes += 1
                previous = frame.sprite
            }
            headings.insert(frame.heading)
            let changed = frame.clip != last
            let clip = Clip(rawValue: frame.clip)
            let key = clip?.title ?? "invalid"
            rendered[key, default: []].insert(frame.frame)
            if changed || frame.frame != lastFrame {
                if frame.frame == 0 {
                    counting = true
                } else if changed || frame.frame != lastFrame + 1 {
                    counting = false
                }
                if counting && Int(frame.frame) + 1 == clip?.count {
                    completePasses[key, default: 0] += 1
                    counting = false
                }
                lastFrame = frame.frame
            }
            if let clip, clip.stride == 1 {
                if let h = lastHeading {
                    let step = Int(abs(frame.heading - h))
                    let delta = min(step, 32 - step)
                    if delta > 1 {
                        let from = Clip(rawValue: last)?.title ?? "start"
                        turns[from + " to " + key, default: 0] += 1
                    }
                    maxStep = max(maxStep, delta)
                }
                lastHeading = frame.heading
            } else {
                lastHeading = nil
            }
            if changed {
                counts[key, default: 0] += 1
                last = frame.clip
            }
            panelVisible = panels.contains { $0.isVisible && $0.occlusionState.contains(.visible) }
            panelActive = panels.contains { $0.isVisible && $0.isOnActiveSpace }
            if panelVisible && panelActive { windowObservations += 1 }
            for panel in panels where panel.isVisible {
                trackingWindows = trackingWindows && (frame.opacity == 0 || !panel.surface.isEmpty)
                panelsOK =
                    panelsOK && panel.ignoresMouseEvents && !panel.isKeyWindow && !panel.canBecomeKey
                    && !panel.canBecomeMain && !panel.isOpaque
                    && panel.collectionBehavior.contains(.fullScreenAuxiliary)
                if cursorHidden {
                    let x = panel.frame.minX + panel.surface.root.x
                    let y = -panel.frame.minY - panel.surface.root.y
                    precisionError = max(precisionError, hypot(x - frame.anchor.x, y - frame.anchor.y))
                    measurements += 1
                }
            }
            if changed || input.now - written > 0.62 {
                written = input.now
                persist()
            }
        }
        func suspended(_ text: String) {
            lastState = text
            states[text, default: 0] += 1
            persist()
        }
        func finish() {
            lastState = "Exited"
            persist()
        }
        private func persist() {
            let value: [String: Any] = [
                "playObjects": toys, "clips": counts, "screenStates": states, "latest": lastState,
                "previewClips": stageClips, "previewFrames": stageFrames.mapValues { $0.count },
                "uniqueFrames": rendered.mapValues { $0.count }, "completeForwardPasses": completePasses,
                "spriteReadFailures": misses, "maxTurnStep": maxStep,
                "allWindowsHaveArtwork": trackingWindows,
                "anchorMeasurements": measurements, "maxAnchorErrorInPoints": precisionError,
                "currentClip": Clip(rawValue: last)?.title ?? "none", "headings": headings.sorted(),
                "safePanelFlags": panelsOK,
                "hiddenByApp": cursorHidden, "confirmedHidden": maskedTicks,
                "animatedRestSamples": animatedSamples, "actualRestFrames": actualRest.count,
                "actualRestChanges": actualSteps, "renewals": renewals, "fallbacks": fallbacks,
                "unexpectedTurns": turns,
                "cursorVisible": systemVisible.map { String($0) } ?? "unknown",
                "panelVisible": panelVisible, "activeSpace": panelActive,
                "visibleTicks": windowObservations,
                "eventComparisons": eventChecks, "withinOnePoint": eventAgreement,
                "ticks": ticks, "imageChanges": changes, "passiveMouseEvents": monitorEvents,
            ]
            if let data = try? JSONSerialization.data(
                withJSONObject: value, options: [.prettyPrinted, .sortedKeys])
            {
                try? data.write(to: file, options: .atomic)
            }
        }
    }
#endif

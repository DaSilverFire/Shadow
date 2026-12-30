import AppKit
import CoreAudio
import ShadowCore

struct GameRhythm: Codable, Equatable {
    // Optional additions keep the v1 per-game choices readable and independent.
    var player: FollowedApp?
    var playerAutomatic: Bool?
    // Consent belongs to this saved player. Missing timing metadata must
    // never turn a manual or older selection into a capture request.
    func detectsBeats(in app: FollowedApp) -> Bool {
        !app.id.isEmpty && app.id == player?.id && playerAutomatic == true
    }
    var games: [String:String] = [:]
    var automatic = true
    var detection: [String:Bool]? = nil
    func mode(for id:String) -> Self {
        var game=self
        game.automatic=detection?[id] ?? automatic
        return game
    }
    var tempo = 120.0

    func permits(_ id:String?, route:DesktopRoute, music:Bool, still:Bool,
                 pointerOnly:Bool, sight:Bool, screens:Int) -> Bool {
        guard music, !still, !pointerOnly, let id, games[id] != nil, !route.drawing else { return false }
        if route.reason == .active { return true }
        if route.reason == .game && sight { return false }
        return screens > 1 && [.game,.ownCursor,.fullscreen].contains(route.reason)
    }
    static func gameTitle(_ name:String) -> String? {
        let key=name.lowercased().filter { $0.isLetter || $0.isNumber }
        if key=="osu" || key.hasPrefix("osulazer") || key.hasSuffix("ppyosu") { return "osu!" }
        if key.contains("fridaynightfunkin") || key=="fnf" || key.hasSuffix("funkin") { return "Friday Night Funkin’" }
        if key.contains("danceoffireandice") || key.contains("adofai") { return "A Dance of Fire and Ice" }
        if key.contains("bitsandbops") || key.contains("bitsbops") { return "Bits & Bops" }
        return nil
    }
    var safeTempo: Double { tempo.isFinite ? min(240,max(60,tempo)) : 120 }
    func tap(_ now: Double, times: inout [Double]) -> Double? {
        if let last=times.last, now-last>1.05 { times=[] }
        if let last=times.last, now-last<0.235 { return nil }
        times=Array((times+[now]).suffix(6))
        guard times.count>1 else { return nil }
        let steps=zip(times.dropFirst(),times).map { $0-$1 }.sorted()
        let count=steps.count
        let mid=(steps[count/2]+steps[(count-1)/2])/2
        return min(240,max(60,(60/mid).rounded()))
    }
}

/// Only timing and strength reach the desktop. The serial worker owns
/// app selection, the device, and tap reattachment after output changes.
final class RhythmSession {
    private var target: BeatSource?
    private var auto = false, tempo = 120.0, mix = 0.0, lastFrame = 0.0
    private var driver: BeatDriver?
    private var sample = SCBeat()
    var live: Bool { sample.strength > 0.01 }
    var reading: SCBeat { sample }
    var waitingForPermission: Bool { driver?.snapshot().blocked == true }

    func configure(_ pid:pid_t?, _ config:GameRhythm, wake:@escaping ()->Void) {
        let game = pid.flatMap { $0 > 1 && $0 != ProcessInfo.processInfo.processIdentifier ? BeatSource.game($0) : nil }
        set(game, automatic:config.automatic, tempo:config.safeTempo, wake:wake)
    }
    func selectPlayer(_ player: FollowedApp, config: GameRhythm, wake:@escaping ()->Void) {
        guard player.id == config.player?.id else { stop(); return }
        set(.player(player.id), automatic:config.detectsBeats(in: player), tempo:config.safeTempo, wake:wake)
    }
    func status(for player: FollowedApp) -> String {
        guard target == .player(player.id), let driver else { return "Paused while your pet is away." }
        let state=driver.snapshot()
        if state.blocked { return "Check System Audio access or use My tempo." }
        if !state.playing { return "Waiting for playback in " + player.name + "." }
        if auto && state.tap == nil { return "Reconnecting to " + player.name + "." }
        if !auto { return "Using your tempo · " + String(Int(tempo.rounded())) + " BPM" }
        if live { return "Following the beat · " + String(Int(sample.bpm.rounded())) + " BPM" }
        return "Listening for a beat. If audio is protected, try My tempo."
    }
    private func set(_ next:BeatSource?, automatic:Bool, tempo:Double, wake:@escaping ()->Void) {
        guard target != next || auto != automatic || (!automatic && self.tempo != tempo) else { return }
        stop()
        guard let next else { return }
        target=next
        auto=automatic
        self.tempo=tempo
        let driver=BeatDriver(source:next, automatic:automatic)
        self.driver=driver
        driver.start { [weak self, weak driver] in
            guard let self, let driver, self.driver === driver else { return }
            wake()
        }
    }
    func stop() {
        driver?.cancel()
        driver=nil
        target=nil
        sample=SCBeat()
        mix=0
        lastFrame=0
    }
    func observe(now:Double) {
        guard let snapshot=driver?.snapshot(), snapshot.playing else { sample=SCBeat();return }
        if auto {
            sample=snapshot.tap?.beat(now) ?? SCBeat()
        } else {
            let t=max(0,now-snapshot.start)*tempo/120
            sample=SCBeat(phase:t-floor(t),strength:1,bpm:tempo)
        }
    }
    func apply(_ model:CatModel, _ frame:inout SCOutput, _ pose:inout SCPortrait, now:Double) {
        guard target != nil else { return }
        observe(now:now)
        let dt=max(0,min(0.1,now-lastFrame))
        lastFrame=now
        let clip=Clip(rawValue:frame.clip)
        let standing = clip == .idle || clip == .sit || clip == .groove
        let walking = clip == .walk || clip == .trot || clip == .tiptoe
        let goal = live && frame.holding==0 && pose.reaction==0 ? (standing ? 1.0 : walking ? 0.22 : 0) : 0
        mix+=(goal-mix)*(1-exp(-dt/(goal>mix ? 0.16:0.065)))
        guard live else { return }
        frame.breath=0
        frame.beat=0
        frame.nextTick=min(frame.nextTick,1.0/60)
        if standing || walking { sc_rhythm_pose(model.motionHandle,sample,mix,&pose) }
    }
    deinit { stop() }
}

/// Core Audio may wait for user approval inside tap creation. Check the
/// same lease before and after every hardware step, and on each IO callback.
final class BeatLease {
    enum Result: Equatable { case ready, retry, blocked, cancelled }
    private let lock = NSLock()
    private var valid = true

    func revoke() {
        lock.lock()
        valid = false
        lock.unlock()
    }

    // The audio thread may drop a buffer but must never wait for teardown.
    var acceptsBuffer: Bool {
        guard lock.try() else { return false }
        defer { lock.unlock() }
        return valid
    }

    var active: Bool {
        lock.lock()
        defer { lock.unlock() }
        return valid
    }

    func install(_ stages: [() -> OSStatus]) -> Result {
        guard active else { return .cancelled }
        for stage in stages {
            let status = stage()
            guard active else { return .cancelled }
            switch status {
            case noErr: continue
            case kAudioHardwareBadObjectError, kAudioHardwareBadDeviceError, kAudioHardwareNotRunningError:
                return .retry
            default:
                // Never replay a denial or an ambiguous permission result.
                return .blocked
            }
        }
        return .ready
    }
}

/// A running IO callback, even one carrying silence, proves the attachment
/// is alive. Allow three retries per outage. A fresh driver follows explicit
/// changes of source or timing mode. Route churn alone never clears a denial.
struct BeatRecovery {
    private(set) var blocked = false
    private var attempts = 0
    private var retryAt: Double?

    mutating func routeChanged() {
        attempts = 0
        retryAt = nil
    }
    mutating func failed(_ result: BeatLease.Result, now: Double) {
        retryAt = nil
        if result == .blocked { blocked = true }
        if !blocked, result == .retry, attempts < 3 {
            retryAt = now + [0.75, 1.5, 3.0][attempts]
            attempts += 1
        }
    }

    var waiting: Bool { retryAt != nil }
    mutating func due(at now: Double) -> Bool {
        guard let retryAt, now >= retryAt else { return false }
        self.retryAt = nil
        return true
    }
    mutating func stalled(at now: Double, started: Double, callback: Double?) -> Bool {
        if let callback, now - callback < 3 {
            attempts = 0
            return false
        }
        return now - (callback ?? started) >= 3
    }
}

private final class BeatDriver {
    struct Snapshot {
        var playing=false
        var blocked=false
        var start=0.0
        var tap:ProcessBeatTap?
    }
    private let source: BeatSource
    private let automatic: Bool
    // Serialize successive selections too. A former source stops first.
    private static let queue=DispatchQueue(label:"Shadow.beat.route", qos:.utility)
    private let mutex=NSLock()
    private var state=Snapshot()
    private var stopped=false
    private var last:BeatSource.Output?
    private let lease = BeatLease()
    private var recovery = BeatRecovery()
    init(source:BeatSource, automatic:Bool) {
        self.source=source
        self.automatic=automatic
    }
    func snapshot() -> Snapshot {
        mutex.lock()
        defer {mutex.unlock()}
        return state
    }
    private var active:Bool {
        mutex.lock()
        defer {mutex.unlock()}
        return !stopped
    }
    func start(_ wake:@escaping ()->Void) {
        Self.queue.async { [weak self] in self?.poll(wake) }
    }
    func cancel() {
        lease.revoke()
        mutex.lock()
        stopped=true
        let former=state.tap
        state=Snapshot()
        mutex.unlock()
        Self.queue.async { former?.stop() }
    }
    private func poll(_ wake:@escaping ()->Void) {
        guard active else { return }
        let next=autoreleasepool { source.output() }
        guard active else { return }
        let now = ProcessInfo.processInfo.systemUptime
        let prior = snapshot()
        let changed = next != last
        if changed { recovery.routeChanged() }
        let stalled = !changed && prior.tap.map {
            recovery.stalled(at: now, started: prior.start, callback: $0.lastCallback)
        } == true
        if changed || stalled || recovery.due(at: now) {
            prior.tap?.stop()
            last = next
            var updated = Snapshot()
            if let next, active {
                updated.playing = true
                updated.start = prior.playing && !automatic ? prior.start : now
                if stalled {
                    recovery.failed(.retry, now: now)
                } else if automatic && !recovery.blocked {
                    let tap = ProcessBeatTap()
                    let result = tap.start(next.objects, lease: lease, wake: wake)
                    updated.start = ProcessInfo.processInfo.systemUptime
                    if result == .ready {
                        updated.tap = tap
                    } else {
                        tap.stop()
                        recovery.failed(result, now: updated.start)
                    }
                }
                updated.blocked = automatic && updated.tap == nil && !recovery.waiting
            }
            mutex.lock()
            guard !stopped else { mutex.unlock(); updated.tap?.stop(); return }
            state = updated
            mutex.unlock()
            DispatchQueue.main.async(execute: wake)
        }
        Self.queue.asyncAfter(deadline:.now() + (next == nil ? 0.6 : 0.32)) { [weak self] in
            self?.poll(wake)
        }
    }
}


private final class ProcessBeatTap {
    private var device=AudioObjectID(kAudioObjectUnknown)
    private var tap=AudioObjectID(kAudioObjectUnknown)
    private var token:AudioDeviceIOProcID?
    private let io=DispatchQueue(label:"Shadow.selectedApp.audio",qos:.userInteractive)
    private let meter=sc_rhythm_new()
    private var released=false
    private var started=false
    private var callbackTime: Double?
    var lastCallback: Double? {
        lock.lock()
        defer { lock.unlock() }
        return callbackTime
    }
    private var lastHit = -1.0
    private var frozen=SCBeat()
    private let lock=NSLock()
    private static func address(_ selector:AudioObjectPropertySelector)->AudioObjectPropertyAddress {
        AudioObjectPropertyAddress(mSelector:selector,mScope:kAudioObjectPropertyScopeGlobal,mElement:kAudioObjectPropertyElementMain)
    }
    func start(_ processes: [AudioObjectID], lease: BeatLease, wake: @escaping () -> Void) -> BeatLease.Result {
        guard !processes.isEmpty, !processes.contains(0), #available(macOS 14.2, *), let meter,
              Bundle.main.object(forInfoDictionaryKey: "NSAudioCaptureUsageDescription") != nil
        else { return .blocked }
        let selection = CATapDescription(monoMixdownOfProcesses: processes)
        selection.name = "Shadow · App beat"
        selection.isPrivate = true
        selection.muteBehavior = .unmuted
        var format = AudioStreamBasicDescription()
        return lease.install([
            { AudioHardwareCreateProcessTap(selection, &self.tap) },
            {
                var size = UInt32(MemoryLayout.size(ofValue: format))
                var query = Self.address(kAudioTapPropertyFormat)
                let result = AudioObjectGetPropertyData(self.tap, &query, 0, nil, &size, &format)
                guard result == noErr else { return result }
                guard size == MemoryLayout<AudioStreamBasicDescription>.size,
                      format.mFormatID == kAudioFormatLinearPCM, format.mBitsPerChannel == 32,
                      format.mFormatFlags & kAudioFormatFlagIsFloat != 0,
                      format.mSampleRate.isFinite, format.mSampleRate > 0
                else { return kAudioHardwareBadDeviceError }
                return noErr
            },
            {
                let description: [String: Any] = [
                    kAudioAggregateDeviceNameKey: "Shadow · App beat",
                    kAudioAggregateDeviceUIDKey: UUID().uuidString,
                    kAudioAggregateDeviceIsPrivateKey: true,
                    kAudioAggregateDeviceTapAutoStartKey: true,
                    kAudioAggregateDeviceTapListKey: [[kAudioSubTapUIDKey: selection.uuid.uuidString]],
                ]
                return AudioHardwareCreateAggregateDevice(description as CFDictionary, &self.device)
            },
            { [self] in
                let rate = format.mSampleRate
                return AudioDeviceCreateIOProcIDWithBlock(&self.token, self.device, self.io) {
                    [weak self] _, input, _, _, _ in
                    guard lease.acceptsBuffer, let self else { return }
                    let now = ProcessInfo.processInfo.systemUptime
                    if self.lock.try() {
                        self.callbackTime = now
                        self.lock.unlock()
                    }
                    guard input.pointee.mNumberBuffers > 0 else { return }
                    let buffer = input.pointee.mBuffers
                    guard let ptr = buffer.mData, (1...8).contains(buffer.mNumberChannels) else { return }
                    let count = Int32(buffer.mDataByteSize / 4 / buffer.mNumberChannels)
                    sc_rhythm_audio(meter, ptr.assumingMemoryBound(to: Float.self), count,
                                    Int32(buffer.mNumberChannels), rate, now)
                    let pulse = sc_rhythm_beat(meter, now)
                    if self.lock.try() {
                        self.frozen = pulse
                        let alert = pulse.strength > 0 && now - self.lastHit > 1
                        if pulse.strength > 0 { self.lastHit = now }
                        self.lock.unlock()
                        if alert { DispatchQueue.main.async { wake() } }
                    }
                }
            },
            {
                guard let token = self.token else { return kAudioHardwareBadDeviceError }
                let result = AudioDeviceStart(self.device, token)
                self.started = result == noErr
                return result
            },
        ])
    }
    func beat(_ now:Double)->SCBeat {
        lock.lock()
        defer { lock.unlock() }
        let elapsed = now - lastHit
        guard elapsed < 0.3, frozen.strength > 0 else { return SCBeat() }
        var sample=frozen
        let phase=sample.phase + max(0,elapsed)*sample.bpm/120
        sample.phase=phase-floor(phase)
        return sample
    }
    func stop() {
        guard !released else { return }
        released=true
        if let token {
            if started { AudioDeviceStop(device, token) }
            AudioDeviceDestroyIOProcID(device,token)
            self.token=nil
        }
        if device != 0 { AudioHardwareDestroyAggregateDevice(device); device=0 }
        if #available(macOS 14.2,*),tap != 0 { AudioHardwareDestroyProcessTap(tap); tap=0 }
    }
    deinit { stop(); sc_rhythm_free(meter) }
}

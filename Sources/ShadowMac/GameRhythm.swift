import AppKit
import CoreAudio
import ShadowCore

struct GameRhythm: Codable, Equatable {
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

/// The render thread reads a small timing estimate. Only the opted-in,
/// frontmost process is included. There is no global or microphone fallback.
final class RhythmSession {
    private var target:pid_t?
    private var auto=false
    private var manualStart=0.0, tempo=120.0
    private var mix=0.0, lastFrame=0.0
    private var tap:ProcessBeatTap?
    private var outputActive=false
    private var started=false
    private var nextAttempt=0.0
    private var sample=SCBeat()
    private var wake:(()->Void)?
    var live:Bool { sample.strength>0.01 }
    var reading:SCBeat { sample }
    var waitingForPermission:Bool { auto && started && tap?.ready != true }
    func configure(_ pid:pid_t?, _ config:GameRhythm, wake:@escaping ()->Void) {
        guard target != pid || auto != config.automatic || tempo != config.safeTempo else { return }
        stop()
        guard let pid, pid>0, pid != ProcessInfo.processInfo.processIdentifier else { return }
        target=pid
        auto=config.automatic
        tempo=config.safeTempo
        manualStart=ProcessInfo.processInfo.systemUptime
        self.wake=wake
        observe(now:manualStart)
    }
    func stop() {
        target=nil
        tap?.stop()
        tap=nil
        outputActive=false
        started=false
        nextAttempt=0
        sample=SCBeat()
        mix=0
        wake=nil
    }
    func observe(now:Double) {
        guard let pid=target else { return }
        if now>=nextAttempt {
            nextAttempt=now+0.32
            guard let process=ProcessBeatTap.output(of:pid) else {
                outputActive=false
                if !auto { started=false }
                sample=SCBeat()
                return
            }
            outputActive=true
            if !started {
                manualStart=now
                if auto {
                    let feed=ProcessBeatTap()
                    tap=feed
                    feed.start(process,wake:wake)
                }
                started=true
            }
        }
        guard outputActive else { return }
        if auto { sample=tap?.beat(now) ?? SCBeat() }
        else {
            let t=(now-manualStart)*tempo/120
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

private final class ProcessBeatTap {
    private var device=AudioObjectID(kAudioObjectUnknown)
    private var tap=AudioObjectID(kAudioObjectUnknown)
    private var token:AudioDeviceIOProcID?
    private let io=DispatchQueue(label:"Shadow.selectedGame.audio",qos:.userInteractive)
    private let meter=sc_rhythm_new()
    private var released=false
    var ready:Bool { token != nil && !released }
    private var lastHit = -1.0
    private var frozen=SCBeat()
    private let lock=NSLock()
    private static func address(_ selector:AudioObjectPropertySelector)->AudioObjectPropertyAddress {
        AudioObjectPropertyAddress(mSelector:selector,mScope:kAudioObjectPropertyScopeGlobal,mElement:kAudioObjectPropertyElementMain)
    }
    static func output(of pid:pid_t)->AudioObjectID? {
        var query=address(kAudioHardwarePropertyTranslatePIDToProcessObject)
        var who=pid, object:AudioObjectID=0, bytes:UInt32=4
        guard AudioObjectGetPropertyData(AudioObjectID(kAudioObjectSystemObject),&query,4,&who,&bytes,&object)==noErr,
              object != 0 else { return nil }
        var playing:UInt32=0
        query=address(kAudioProcessPropertyIsRunningOutput)
        guard AudioObjectGetPropertyData(object,&query,0,nil,&bytes,&playing)==noErr, playing != 0 else { return nil }
        return object
    }
    func start(_ process:AudioObjectID,wake:(()->Void)?) {
        guard #available(macOS 14.2,*), let meter,
              Bundle.main.object(forInfoDictionaryKey:"NSAudioCaptureUsageDescription") != nil else { return }
        let selection=CATapDescription(monoMixdownOfProcesses:[process])
        selection.name="Shadow · Game beat"
        selection.isPrivate=true
        selection.muteBehavior = .unmuted
        guard AudioHardwareCreateProcessTap(selection,&tap)==noErr else { return }
        var format=AudioStreamBasicDescription()
        var size=UInt32(MemoryLayout.size(ofValue:format))
        var query=Self.address(kAudioTapPropertyFormat)
        guard AudioObjectGetPropertyData(tap,&query,0,nil,&size,&format)==noErr,
              format.mFormatID==kAudioFormatLinearPCM,format.mBitsPerChannel==32,
              format.mFormatFlags & kAudioFormatFlagIsFloat != 0,format.mSampleRate>0 else { stop(); return }
        let description:[String:Any]=[
            kAudioAggregateDeviceNameKey:"Shadow · Game beat",
            kAudioAggregateDeviceUIDKey:UUID().uuidString,
            kAudioAggregateDeviceIsPrivateKey:true,
            kAudioAggregateDeviceTapAutoStartKey:true,
            kAudioAggregateDeviceTapListKey:[[kAudioSubTapUIDKey:selection.uuid.uuidString]]]
        guard AudioHardwareCreateAggregateDevice(description as CFDictionary,&device)==noErr else { stop(); return }
        let rate=format.mSampleRate
        let result=AudioDeviceCreateIOProcIDWithBlock(&token,device,io) { [weak self] _,input,_,_,_ in
            guard let self, input.pointee.mNumberBuffers>0 else { return }
            let buffer=input.pointee.mBuffers
            guard let ptr=buffer.mData,buffer.mNumberChannels>0 else { return }
            let now=ProcessInfo.processInfo.systemUptime
            let count=Int32(buffer.mDataByteSize/4/buffer.mNumberChannels)
            sc_rhythm_audio(meter,ptr.assumingMemoryBound(to:Float.self),count,Int32(buffer.mNumberChannels),rate,now)
            let pulse=sc_rhythm_beat(meter,now)
            if self.lock.try() {
                self.frozen=pulse
                let alert=pulse.strength>0 && now-self.lastHit>1
                if pulse.strength>0 { self.lastHit=now }
                self.lock.unlock()
                if alert, let wake { DispatchQueue.main.async { wake() } }
            }
        }
        guard result==noErr,let token,AudioDeviceStart(device,token)==noErr else { stop(); return }
    }
    func beat(_ now:Double)->SCBeat {
        lock.lock()
        defer { lock.unlock() }
        return now-lastHit<0.3 ? frozen:SCBeat()
    }
    func stop() {
        guard !released else { return }
        released=true
        if let token {
            AudioDeviceStop(device,token)
            AudioDeviceDestroyIOProcID(device,token)
            self.token=nil
        }
        if device != 0 { AudioHardwareDestroyAggregateDevice(device); device=0 }
        if #available(macOS 14.2,*),tap != 0 { AudioHardwareDestroyProcessTap(tap); tap=0 }
    }
    deinit { stop(); sc_rhythm_free(meter) }
}

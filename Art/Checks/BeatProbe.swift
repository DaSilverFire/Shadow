import AppKit
import AVFAudio
import ShadowCore
@testable import ShadowMac

// Optional local QA app. Run only with the owner's approval. The target is
// always our own child. There is no PID, file or input-device parameter.
@main @MainActor enum BeatProbe {
    static func player() throws {
        let audio=AVAudioEngine()
        let player=AVAudioPlayerNode()
        audio.attach(player)
        let format=AVAudioFormat(standardFormatWithSampleRate:48000,channels:2)!
        audio.connect(player,to:audio.mainMixerNode,format:format)
        let buffer=AVAudioPCMBuffer(pcmFormat:format,frameCapacity:24000)!
        buffer.frameLength=24000
        for c in 0...1 { buffer.floatChannelData![c].update(repeating:0,count:24000) }
        try audio.start()
        player.scheduleBuffer(buffer,at:nil,options:.loops)
        player.play()
        // Run silent until the parent has attached its app-specific tap.
        if readLine() == "begin" {
            let drum=AVAudioPCMBuffer(pcmFormat:format,frameCapacity:24000)!
            drum.frameLength=24000
            for j in 0..<24000 {
                let t=Double(j)/48000
                let wave=sin(2*Double.pi*124*t)*min(1,t*220)*exp(-t*32)
                for c in 0...1 { drum.floatChannelData![c][j]=Float(0.026*wave) }
            }
            player.scheduleBuffer(drum,at:nil,options:[.interruptsAtLoop,.loops])
            Thread.sleep(forTimeInterval:4.9)
        }
        player.stop()
        audio.stop()
    }
    static func main() throws {
        if CommandLine.arguments.contains("--player") { try player(); return }
        guard Bundle.main.bundleIdentifier=="local.shadowcat.beatcheck81",
              let path=Bundle.main.executableURL else { throw CocoaError(.fileNoSuchFile) }
        let report=URL(fileURLWithPath:CommandLine.arguments[1])
        let application=NSApplication.shared
        application.setActivationPolicy(.accessory)
        application.finishLaunching()
        func record(_ s:String) { try? s.write(to:report,atomically:true,encoding:.utf8) }
        let child=Process(), control=Pipe()
        child.executableURL=path
        child.arguments=["--player"]
        child.standardInput=control
        try child.run()
        defer {
            control.fileHandleForWriting.closeFile()
            if child.isRunning { child.terminate() }
        }
        let session=RhythmSession()
        defer { session.stop() }
        var config=GameRhythm()
        config.automatic=true
        record("Starting a silent isolated player")
        session.configure(child.processIdentifier,config,wake:{})
        var waiting=0
        for i in 0..<120 {
            RunLoop.current.run(until:Date(timeIntervalSinceNow:0.025))
            session.observe(now:ProcessInfo.processInfo.systemUptime)
            if session.waitingForPermission { waiting+=1 }
            if i==40 { record("Checking process playback before the 120 BPM test") }
        }
        if session.waitingForPermission { record("Audio setup unavailable. No test sound played."); return }
        record("Playing 120 BPM for five seconds")
        try control.fileHandleForWriting.write(contentsOf:Data("begin\n".utf8))
        var bpms=[Double](),peak=0.0
        while child.isRunning {
            RunLoop.current.run(until:Date(timeIntervalSinceNow:0.02))
            session.observe(now:ProcessInfo.processInfo.systemUptime)
            let current=session.reading
            peak=max(current.strength,peak)
            if current.strength>0.65 { bpms.append(current.bpm) }
        }
        child.waitUntilExit()
        for _ in 0..<40 {
            RunLoop.current.run(until:Date(timeIntervalSinceNow:0.025))
            session.observe(now:ProcessInfo.processInfo.systemUptime)
        }
        let bpm=bpms.isEmpty ? 0:bpms.sorted()[bpms.count/2]
        let ok=peak>0.8 && abs(bpm-120)<1 && !session.live && child.terminationStatus==0
        record("\(ok ? "PASS" : "FAIL") 120 BPM, measured \(bpm), locked samples \(bpms.count), peak \(peak), stopped \(!session.live), setup failures \(waiting)")
    }
}

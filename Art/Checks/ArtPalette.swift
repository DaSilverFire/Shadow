// Appended to ArtToolWatch.swift by check-drawing.sh for this test only.
// The child queries its own fixture process, never a user's drawing window.
extension Palette {
    static func test(_ pid: pid_t, _ index: Int) -> Bool {
        guard pid == getppid(), AXIsProcessTrusted() else { return false }
        let root = AXUIElementCreateApplication(pid)
        var list: CFTypeRef?
        let result = AXUIElementCopyAttributeValue(root, kAXWindowsAttribute as CFString, &list)
        guard result == .success, let windows = list as? [AXUIElement], windows.count == 1 else {
            print("windows unavailable",result.rawValue,(list as? [AXUIElement])?.count ?? -1)
            return false
        }
        let view = Palette(pid: pid)
        let items = view.children(windows[0], 24)
        for item in items {
            guard view.isTools(item) else { continue }
            var selected:Int32?
            for _ in 0..<6 where selected == nil { selected = Palette(pid:pid).selection(in:item,depth:0) }
            let buttons = Palette(pid:pid).children(item,48)
            let pressed = buttons.map { Palette(pid:pid).pressed($0) ?? -1 }
            print("selection",selected ?? -1, "press labels", pressed)
            return selected == [1,2,0][index] && pressed == [1,2,0]
        }
        return false
    }
}

@main enum Probe {
    @MainActor static func main() throws {
        setbuf(stdout,nil)
        if CommandLine.arguments.count == 3 {
            guard let pid = pid_t(CommandLine.arguments[1]), let index = Int(CommandLine.arguments[2]),
                  (0..<3).contains(index) else { exit(2) }
            exit(Palette.test(pid,index) ? 0 : 1)
        }
        guard AXIsProcessTrusted() else {
            print("Skipping native controls because Accessibility is unavailable. No access requested.")
            return
        }
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        app.finishLaunching()
        let panel = NSPanel(contentRect:NSRect(x:40,y:40,width:320,height:240), styleMask:[.titled,.nonactivatingPanel],backing:.buffered,defer:false)
        panel.alphaValue=0
        panel.hasShadow=false
        panel.ignoresMouseEvents=true
        panel.isReleasedWhenClosed=false
        let group = NSView(frame:panel.contentView!.bounds)
        group.setAccessibilityElement(true)
        group.setAccessibilityRole(.group)
        group.setAccessibilityIdentifier("Tools")
        panel.contentView!.addSubview(group)
        let buttons = ["Paint","Pixel Paint","Erase"].enumerated().map { i,n in
            let b=NSButton(radioButtonWithTitle:n,target:nil,action:nil)
            b.setAccessibilityElement(true)
            b.setAccessibilityRole(.radioButton)
            b.setAccessibilityLabel(n)
            b.frame=NSRect(x:15,y:190-i*40,width:200,height:24)
            group.addSubview(b)
            b.setAccessibilityParent(group)
            return b
        }
        group.setAccessibilityChildren(buttons)
        panel.orderBack(nil)
        print("visible",panel.isVisible, "key",panel.isKeyWindow,"active",app.isActive)
        defer {panel.orderOut(nil);panel.close()}
        for i in buttons.indices {
            for j in buttons.indices {buttons[j].state = i==j ? .on : .off; buttons[j].setAccessibilityValue(NSNumber(value:i==j))}
            RunLoop.current.run(until: Date(timeIntervalSinceNow:0.1))
            let child=Process()
            child.executableURL=URL(fileURLWithPath:CommandLine.arguments[0])
            child.arguments=["\(getpid())","\(i)"]
            try child.run()

            let end = Date(timeIntervalSinceNow:6)
            while child.isRunning && Date() < end { RunLoop.current.run(until:Date(timeIntervalSinceNow:0.01)) }
            if child.isRunning { child.terminate() }
            precondition(!child.isRunning && child.terminationStatus == 0, "Art control probe failed")
        }
        print("PASS real NSPanel Tools group, 3 radio selections and 9 hit labels")
    }
}

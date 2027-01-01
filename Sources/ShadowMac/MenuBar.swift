import AppKit
import SwiftUI

/// The cat in the menu bar. A click drops the whole app down from it. The other mouse
/// button, or Control, has a plain menu with everything in it.
final class MenuBar: NSObject, NSMenuDelegate {
    private let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
    private let menu = NSMenu()
    private let prefs: Preferences
    private let desktop: Desktop
    private let clicked: () -> Void
    private let openWindow: () -> Void
    init(
        _ prefs: Preferences, desktop: Desktop, clicked: @escaping () -> Void, openWindow: @escaping () -> Void
    ) {
        self.prefs = prefs
        self.desktop = desktop
        self.clicked = clicked
        self.openWindow = openWindow
        super.init()
        menu.delegate = self
        menu.autoenablesItems = false
        item.button?.target = self
        item.button?.action = #selector(pressed)
        item.button?.sendAction(on: [.leftMouseDown, .rightMouseDown])
        update()
    }
    var button: NSStatusBarButton? { item.button }
    @objc private func pressed() {
        let event = NSApp.currentEvent
        if event?.type == .rightMouseDown || event?.modifierFlags.contains(.control) == true {
            item.menu = menu
            item.button?.performClick(nil)
            item.menu = nil
        } else {
            clicked()
        }
    }
    /// It stays lit while the app hangs from it.
    func light(_ on: Bool) {
        DispatchQueue.main.async { [weak self] in self?.item.button?.highlight(on) }
    }
    func remove() { NSStatusBar.system.removeStatusItem(item) }
    func update() {
        item.button?.image = Self.icon(for: prefs.family)
        item.button?.title = prefs.studio.badge
        item.button?.imagePosition = prefs.studio.session == nil ? .imageOnly : .imageLeading
        item.button?.toolTip = prefs.displayName + " · " + prefs.status
        if prefs.studio.session != nil {
            item.button?.toolTip = prefs.displayName + " · " + prefs.studio.timerStatus
        }
        item.button?.setAccessibilityLabel("Shadow")
        item.button?.setAccessibilityValue(prefs.studio.timerStatus)
        item.button?.appearsDisabled = prefs.suspension != .active && !prefs.watching
    }
    static func symbol() -> NSImage {
        let image = NSImage(size: NSSize(width: 20, height: 18), flipped: false) { _ in
            let p = NSBezierPath()
            p.move(to: NSPoint(x: 1.8, y: 8.8))
            p.curve(
                to: NSPoint(x: 3.2, y: 16.8), controlPoint1: NSPoint(x: 1.8, y: 11.5),
                controlPoint2: NSPoint(x: 1.8, y: 16.8))
            p.curve(
                to: NSPoint(x: 8.3, y: 13.1), controlPoint1: NSPoint(x: 4.4, y: 16.8),
                controlPoint2: NSPoint(x: 6.3, y: 14.3))
            p.curve(
                to: NSPoint(x: 11.7, y: 13.1), controlPoint1: NSPoint(x: 9.2, y: 12.65),
                controlPoint2: NSPoint(x: 10.8, y: 12.65))
            p.curve(
                to: NSPoint(x: 16.8, y: 16.8), controlPoint1: NSPoint(x: 13.7, y: 14.3),
                controlPoint2: NSPoint(x: 15.6, y: 16.8))
            p.curve(
                to: NSPoint(x: 18.2, y: 8.8), controlPoint1: NSPoint(x: 18.2, y: 16.8),
                controlPoint2: NSPoint(x: 18.2, y: 11.5))
            p.curve(
                to: NSPoint(x: 10, y: 1.4), controlPoint1: NSPoint(x: 18.6, y: 3.2),
                controlPoint2: NSPoint(x: 14.9, y: 1.4))
            p.curve(
                to: NSPoint(x: 1.8, y: 8.8), controlPoint1: NSPoint(x: 5.1, y: 1.4),
                controlPoint2: NSPoint(x: 1.4, y: 3.2))
            p.close()
            p.windingRule = .evenOdd
            for x in [6.55, 13.45] {
                p.appendOval(in: NSRect(x: x - 2.03, y: 5.3, width: 4.06, height: 4.06))
                p.appendOval(in: NSRect(x: x - 0.93, y: 6.4, width: 1.86, height: 1.86))
            }
            NSColor.black.setFill()
            p.fill()
            return true
        }
        image.isTemplate = true
        return image
    }
    private func action(
        _ label: String, _ symbol: String? = nil, _ selector: Selector, _ shortcut: String = ""
    ) -> NSMenuItem {
        let m = NSMenuItem(title: label, action: selector, keyEquivalent: shortcut)
        m.target = self
        if let symbol { m.image = NSImage(systemSymbolName: symbol, accessibilityDescription: nil) }
        return m
    }
    private func presets(
        _ name: String, _ values: [Double], _ current: Double, _ format: (Double) -> String, _ key: Int
    ) -> NSMenuItem {
        let m = NSMenuItem()
        let choices = NSMenu(title: name)
        m.title = name + " · " + format(current)
        var list = values
        if !list.contains(where: { abs(current - $0) < 0.001 }) {
            list.append(current)
            list.sort()
        }
        for v in list {
            let row = action(format(v), nil, #selector(change(_:)))
            row.tag = key
            row.representedObject = NSNumber(value: v)
            row.state = abs(current - v) < 0.001 ? .on : .off
            choices.addItem(row)
        }
        m.submenu = choices
        return m
    }
    private func sizes(_ name: String, _ guide: SizeGuide, _ value: Double, key: Int) -> NSMenuItem {
        let parent = NSMenuItem()
        let menu = NSMenu(title: name)
        let selected = guide.index(for: value)
        parent.title = name + " · " + guide.labels[selected]
        for (i, stop) in guide.stops.enumerated() {
            let row = action(guide.labels[i], nil, #selector(change(_:)))
            row.tag = key
            row.representedObject = NSNumber(value: stop)
            row.state = selected == i ? .on : .off
            menu.addItem(row)
        }
        parent.submenu = menu
        return parent
    }
    private func gameChoices() -> NSMenuItem {
        let parent = NSMenuItem()
        parent.title = "Games & Apps · " + prefs.gameMode.title
        let menu = NSMenu(title: "Games & Apps")
        for choice in GameMode.allCases {
            let row = action(choice.title, choice.symbol, #selector(game(_:)))
            row.representedObject = choice.rawValue
            row.state = choice == prefs.gameMode ? .on : .off
            row.toolTip = choice.detail
            menu.addItem(row)
        }
        menu.addItem(.separator())
        menu.addItem(action("Choose apps to follow…", "plus", #selector(chooseFollowers)))
        for app in prefs.followedList {
            let group = NSMenuItem()
            group.title = app.name
            let choices = NSMenu(title: app.name)
            for cursor in GamePointer.allCases {
                let row = action(cursor.title, cursor.symbol, #selector(appCursor(_:)))
                var rule = app
                rule.cursor = cursor
                row.representedObject = rule
                row.state = app.cursor == cursor ? .on : .off
                choices.addItem(row)
            }
            choices.addItem(.separator())
            let remove = action("Stop following", "minus", #selector(removeFollower(_:)))
            remove.representedObject = app.id
            choices.addItem(remove)
            group.submenu = choices
            menu.addItem(group)
        }
        parent.submenu = menu
        return parent
    }
    @objc private func celebrate() { desktop.celebrateNewYear() }
    @objc private func playTrick(_ row:NSMenuItem) { desktop.perform(Int32(row.tag)) }
    @objc private func focusStart() { prefs.studio.start(.focus) }
    @objc private func focusToggle() { prefs.studio.toggle() }
    @objc private func focusEnd() { prefs.studio.stop() }
    @objc private func nextVisitor() { _ = prefs.visitNext() }
    @MainActor func menuNeedsUpdate(_ menu: NSMenu) {
        menu.removeAllItems()
        let title = NSMenuItem(
            title: prefs.displayName + " · " + prefs.status, action: nil, keyEquivalent: "")
        title.isEnabled = false
        menu.addItem(title)
        menu.addItem(
            action(
                prefs.enabled ? "Pause \(prefs.displayName)" : "Resume \(prefs.displayName)",
                prefs.enabled ? "pause.fill" : "play.fill", #selector(toggle)))
        let cursor = action("Use \(prefs.displayName) as Cursor", nil, #selector(cursorOnly))
        cursor.state = prefs.cursorOnly && prefs.pointerTheme == nil ? .on : .off
        menu.addItem(cursor)
        let lock = action("Pin Paws to Pointer", nil, #selector(pin))
        lock.state = prefs.pinned ? .on : .off
        lock.isEnabled = prefs.cursorOnly && prefs.pointerTheme == nil
        menu.addItem(lock)
        let solo = action("Cursor Only", "cursorarrow", #selector(cursorAlone))
        solo.state = prefs.pointerTheme == nil ? .off : .on
        menu.addItem(solo)
        menu.addItem(action("Open as Window", "macwindow", #selector(showWindow)))
        menu.addItem(.separator())
        let cats = CatModel.files()
        if cats.count > 1 {
            let who = NSMenuItem()
            who.title = "Pet · " + prefs.displayName
            who.image = Self.icon(for: prefs.family)
            let choices = NSMenu()
            for family in PetSpecies.allCases {
                let group = cats.filter { CatModel.family(named: CatModel.name($0)) == family }
                guard !group.isEmpty || !prefs.designs(in:family).isEmpty else { continue }
                let section = NSMenuItem()
                section.title = family.title
                section.image = Self.icon(for: family)
                section.state = prefs.family == family ? .on : .off
                let rows = NSMenu()
                section.submenu = rows
                choices.addItem(section)
                for url in group {
                    let id = CatModel.name(url)
                    let row = action(prefs.label(for: id), nil, #selector(chooseCat(_:)))
                    row.representedObject = id
                    row.state = id == prefs.cat ? .on : .off
                    if let face = prefs.thumbnail(for: id)?.copy() as? NSImage ?? CatModel.face(url)?.copy() as? NSImage {
                        face.size = NSSize(width: 22, height: 22)
                        row.image = face
                    }
                    rows.addItem(row)
                }
                for id in prefs.designs(in: family) {
                    let row = action(prefs.label(for: id), nil, #selector(chooseCat(_:)))
                    row.representedObject = id
                    row.state = id == prefs.cat ? .on : .off
                    let base = cats.first { CatModel.name($0) == prefs.profile(for: id).template }
                    if let face = prefs.thumbnail(for: id)?.copy() as? NSImage ?? base.flatMap(CatModel.face)?.copy() as? NSImage {
                        face.size = NSSize(width: 22, height: 22)
                        row.image = face
                    }
                    rows.addItem(row)
                }
            }
            who.submenu = choices
            menu.addItem(who)
        }
        let perform = NSMenuItem()
        perform.title = "Perform a Trick"
        let moves = NSMenu(title:perform.title)
        moves.autoenablesItems = false
        for trick in StudioTrick.all {
            let entry = action(trick.name,trick.icon,#selector(playTrick(_:)))
            entry.tag = Int(trick.id)
            entry.state = prefs.studio.favorite == trick.id ? .on:.off
            entry.isEnabled = desktop.reason == .active && prefs.gameFollower == nil &&
                !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
            moves.addItem(entry)
        }
        perform.submenu = moves
        menu.addItem(perform)
        let sparkles = action("New Year Sparkles", "sparkles", #selector(celebrate))
        sparkles.toolTip = "Let the pointer rest for a star jump with fireworks."
        sparkles.isEnabled = desktop.canCelebrateNewYear
        menu.addItem(sparkles)
        if let session = prefs.studio.session {
            if !session.done {
                menu.addItem(action(session.paused ? "Resume Timer":"Pause Timer","timer",#selector(focusToggle)))
            }
            menu.addItem(action(session.done ? "Dismiss Timer":"End Timer","stop.circle",#selector(focusEnd)))
        } else {
            menu.addItem(action("Focus for \(prefs.studio.minutes) Minutes","timer",#selector(focusStart)))
        }
        if prefs.visitingPets.count >= 2 {
            let visit = action("Next Favorite","heart",#selector(nextVisitor))
            visit.isEnabled = !prefs.customizing && !prefs.collectionOpen && !prefs.importing
            menu.addItem(visit)
        }
        menu.addItem(action("Pet Library…", "square.grid.2x2", #selector(chooseLibrary)))
        menu.addItem(action("Customize…", "slider.horizontal.3", #selector(customize)))
        menu.addItem(action("Import Pet…", "tray.and.arrow.down", #selector(importPet)))
        menu.addItem(action("Export Pet…", "square.and.arrow.up", #selector(exportPet)))
        if let item = desktop.model.meme {
            let tryIt = action("Play " + item.action, "play.fill", #selector(playCostume))
            tryIt.isEnabled = desktop.reason == .active && !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
            menu.addItem(tryIt)
        }
        menu.addItem(sizes("Pet Size", .pet, prefs.size, key: 0))
        menu.addItem(sizes("Dot Size", .dot, prefs.dotStyle.diameter, key: 5))
        menu.addItem(
            presets(
                "Animation Speed", [0.5, 0.75, 1, 1.25, 1.5, 2], prefs.activeSpeed, CompanionSettings.rate, 1))
        menu.addItem(
            presets(
                "Mouse Sensitivity", [0.5, 0.75, 1, 1.25, 1.5, 2], prefs.activeSensitivity,
                { "\(Int(($0*100).rounded()))%" }, 2))
        menu.addItem(presets("Sit After", [1, 2, 5, 10, 15, 30, 60], prefs.activeDelay, { "\(Int($0)) sec" }, 3))
        let naps = [15.0, 30, 45, 60, 90, 120, 180, 240, 300].filter {
            PetMotion.naps(after: prefs.activeDelay).contains($0)
        }
        menu.addItem(presets("Sleep After", naps, prefs.activeNap, CompanionSettings.wait, 4))
        menu.addItem(.separator())
        let sound = action("Sound Effects", nil, #selector(audio))
        sound.state = prefs.sound ? .on : .off
        menu.addItem(sound)
        menu.addItem(gameChoices())
        let edges = action("Play at Screen Edges", "rectangle.leadinghalf.inset.filled", #selector(toggleEdges))
        edges.state = prefs.edges.enabled ? .on : .off
        menu.addItem(edges)
        menu.addItem(.separator())
        let updates = ShadowUpdates.shared
        let check = action(updates.looking ? "Checking for Updates…" :
            (updates.available == nil ? "Check for Updates…" : "Update Shadow…"),
            "arrow.down.circle", #selector(checkForUpdates))
        check.isEnabled = !updates.looking
        let login = LoginItem.shared
        login.refresh()
        let review = login.state == .approval || login.state == .unavailable
        let startup = action(review ? "Review Login Items…" : "Open at Login", nil, #selector(toggleLogin))
        startup.state = login.state == .on ? .on : .off
        startup.isEnabled = login.state != .portable
        startup.toolTip = login.note
        menu.addItem(startup)
        menu.addItem(check)
        menu.addItem(action("Quit Shadow", "power", #selector(quit), "q"))
    }
    @MainActor @objc private func toggleLogin() {
        let login = LoginItem.shared
        login.refresh()
        switch login.state {
        case .approval, .unavailable: login.review()
        case .on, .off: login.request(login.state == .off)
        case .portable: break
        }
    }
    @MainActor @objc private func checkForUpdates() { ShadowUpdates.shared.check(alert: true) }
    @objc private func customize() { prefs.customize() }
    @MainActor @objc private func importPet() { PetExchange.choose(prefs) }
    @MainActor @objc private func exportPet() {
        PetExchange.save(desktop.model,name:prefs.displayName,profile:prefs.profile,prefs:prefs)
    }
    @objc private func playCostume() { desktop.playCostume() }
    @objc private func showWindow() { openWindow() }
    @objc private func quit() { NSApp.terminate(nil) }
    @objc private func toggle() { prefs.enabled.toggle() }
    @objc private func pin() { prefs.pinned.toggle() }
    @objc private func cursorOnly() {
        if prefs.pointerTheme != nil { prefs.cursorChoice=2 } else { prefs.cursorOnly.toggle() }
    }
    @objc private func cursorAlone() {
        if prefs.pointerTheme == nil { prefs.cursorChoice=3 } else { prefs.pointerTheme=nil }
    }
    @objc private func audio() { prefs.sound.toggle() }
    @MainActor @objc private func chooseFollowers() {
        for app in FollowPicker.choose() where prefs.followedApps[app.id] == nil { prefs.follow(app) }
    }
    @objc private func appCursor(_ item: NSMenuItem) {
        if let rule = item.representedObject as? FollowedApp { prefs.follow(rule) }
    }
    @objc private func removeFollower(_ item: NSMenuItem) {
        if let id = item.representedObject as? String { prefs.stopFollowing(id) }
    }
    @objc private func game(_ item: NSMenuItem) {
        guard let value = item.representedObject as? String, let mode = GameMode(rawValue: value) else { return }
        prefs.gameMode = mode
    }
    @objc private func toggleEdges() { prefs.edges.enabled.toggle() }
    @MainActor @objc private func chooseLibrary() {
        prefs.openEditor?()
        prefs.browse()
    }
    @MainActor @objc private func chooseCat(_ item: NSMenuItem) {
        guard let name = item.representedObject as? String, name != prefs.cat else { return }
        if prefs.profile(for:name).template != nil {
            prefs.chooseDesign(name)
            if prefs.collectionOpen { openWindow() }
        } else { prefs.cat = name }
    }
    @objc private func change(_ item: NSMenuItem) {
        guard let value = (item.representedObject as? NSNumber)?.doubleValue else { return }
        switch item.tag {
        case 0: prefs.size = value
        case 1: prefs.activeSpeed = value
        case 2: prefs.activeSensitivity = value
        case 3: prefs.activeDelay = value
        case 4: prefs.activeNap = value
        case 5: prefs.dotStyle.diameter = value
        default: break
        }
    }
}

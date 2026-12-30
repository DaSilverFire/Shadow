import AppKit

@testable import ShadowMac

/// These checks use locally rasterized cursors and an unattached layer tree.
/// The mouse and windows of other applications are never changed.
@MainActor enum ArrowChecks {
    static func check() {
        checkSettings()
        checkFeedback()
        checkGrips()
        checkSystemCursors()
        checkPixels()
        checkTextChanges()
        print(
            "Title drags, custom grips, saved styles, 180 arrows, 84 tool rasters and busy cleanup passed")
    }

    private static func checkSettings() {
        let prior = Data(#"{"diameter":12,"innerPercent":55,"outer":63,"inner":255}"#.utf8)
        var style = try! JSONDecoder().decode(DotStyle.self, from: prior)
        precondition(style.arrowSettings == nil && style.arrows == ArrowStyle())
        style.arrows = ArrowStyle(length: 27, open: true, titleBars: false)
        style.writing.kind = .slim
        let data = try! JSONEncoder().encode(style)
        let saved = try! JSONDecoder().decode(DotStyle.self, from: data)
        precondition(style == saved && saved.arrows.open && !saved.arrows.titleBars)
        style.arrows = ArrowStyle()
        precondition(
            style.arrowSettings == nil && style.writing.kind == .slim && style.outer == 63
                && style.inner == 255)
        precondition(ArrowStyle(length: -5).span == 20 && ArrowStyle(length: 250).span == 28)
        precondition(ArrowStyle(length: .infinity).span == 24)
    }

    private static func checkFeedback() {
        var grip = ArrowFeedback()
        func step(
            _ hint: CursorArrow?, _ down: Bool, text: TextMouse.Phase = .plain,
            moving: Bool = false, titles: Bool = true, on: Bool = true
        ) -> CursorArrow? {
            grip.sample(hint, overTitle: moving, down: down, enabled: on, titleBars: titles, text: text)
        }
        for role in CursorArrow.allCases {
            precondition(step(role, false) == role)
            precondition(step(role, true) == role)
            precondition(step(nil, true, text: .hover) == role)
            precondition(step(.rising, true, text: .selecting) == role)
            precondition(step(nil, false) == nil)
            precondition(step(role, false, text: .hidden) == nil)
            precondition(step(nil, true) == nil && step(role, true) == nil)
            precondition(step(role, false) == role)
            precondition(step(role, true, on: false) == nil)
        }
        precondition(step(nil, true, moving: true, titles: false) == nil)
        precondition(step(nil, false) == nil)
        precondition(step(nil, true) == nil && step(nil, true, moving: true) == .move)
        precondition(step(nil, true) == .move && step(nil, false) == nil)

        let frame = CGRect(x: -940, y: -70, width: 705, height: 458)
        let start = CGPoint(x: -638, y: -54)
        var track = WindowDrag()
        func drag(
            _ x: Double, window: CGRect, down: Bool = true, number: Int = 14, candidate: Bool = true,
            y: Double = 0, time: Double = 1.12
        ) -> Bool {
            track.sample(
                CGPoint(x: start.x + x, y: start.y + y), down: down, candidate: candidate,
                number: number, frame: window, now: time)
        }
        let moved = frame.offsetBy(dx: 28, dy: 0)
        precondition(!drag(0, window: frame, time: 1) && track.checking)
        precondition(!track.requestsFrame(at: 1))
        precondition(!drag(28, window: frame))
        precondition(track.requestsFrame(at: 1.15) && !track.requestsFrame(at: 1.3))
        precondition(drag(34, window: moved) && !track.checking)
        precondition(drag(40, window: moved, candidate: false))
        precondition(!drag(45, window: moved, down: false))
        for kind in 0..<7 {
            let delta = kind == 0 ? 120.0 : 0
            precondition(!drag(0, window: frame, candidate: kind != 1, y: delta, time: 1))
            let other = kind == 3 ? moved.insetBy(dx: 5, dy: 0) : moved
            precondition(
                !drag(
                    kind == 4 ? -20 : kind == 5 ? 0 : 30, window: other, number: kind == 2 ? 13 : 14,
                    y: delta, time: kind == 6 ? 6 : 1.12))
            precondition(!drag(0, window: frame, down: false))
        }
    }

    private static func checkGrips() {
        for scale in 1...5 {
            for horizontal in [true, false] {
                let n = 32 * scale
                var mask = [Bool](repeating: false, count: n * n)
                for v in 0..<14 {
                    for u in 0..<20 {
                        let axis = min(u, 19 - u)
                        let center = abs(2 * v - 13)
                        let wing = axis <= 4 && center <= 2 * axis + 1
                        let shaft = axis < 8 && center <= 1
                        if !wing && !shaft && axis != 8 { continue }
                        for i in 0..<scale {
                            for j in 0..<scale {
                                let x = (u + 6) * scale + i
                                let y = (v + 9) * scale + j
                                mask[horizontal ? y * n + x : x * n + y] = true
                            }
                        }
                    }
                }
                let hot = CGPoint(x: n / 2, y: n / 2)
                let role: CursorArrow = horizontal ? .horizontal : .vertical
                precondition(CursorArrow.divider(mask, width: n, height: n, hot: hot) == role)
                precondition(CursorArrow.divider(mask, width: n, height: n, hot: .zero) == nil)
                let row = n * 4 + 8
                var pixels = [UInt8](repeating: 0, count: row * n)
                for i in mask.indices where mask[i] { pixels[(i / n) * row + (i % n) * 4 + 3] = 255 }
                pixels.withUnsafeBytes {
                    precondition(
                        CursorPicture.customGrip($0, row: row, width: n, height: n, hot: hot) == role)
                    precondition(
                        CursorPicture.customGrip($0, row: row, width: n, height: n + 1, hot: hot) == nil)
                }
                for i in mask.indices { mask[i] = i % n == n / 2 || i / n == n / 2 }
                precondition(CursorArrow.divider(mask, width: n, height: n, hot: hot) == nil)
            }
        }
        precondition(CursorArrow.divider([], width: 30, height: 30, hot: .zero) == nil)
        precondition(CursorArrow(resource: "crosshair") == nil)
        precondition(CursorArrow(resource: "resizeNorthEast") == .rising)
        precondition(CursorArrow(resource: "resizeNorthWestSouthEast") == .falling)
    }

    private static func checkSystemCursors() {
        var samples: [(NSCursor, CursorGlyph?)] = [
            (.arrow, nil), (.iBeam, nil), (.crosshair, .tool(.precise)), (.pointingHand, .tool(.link)),
            (.openHand, .tool(.grab)), (.closedHand, .tool(.grabbing)),
            (.operationNotAllowed, .tool(.unavailable)),
            (.dragLink, .tool(.alias)), (.dragCopy, .tool(.copy)), (.contextualMenu, .tool(.menu)),
        ]
        if #available(macOS 15, *) {
            samples += [
                (.columnResize, .arrow(.horizontal)), (.rowResize, .arrow(.vertical)),
                (.zoomIn, .tool(.zoomIn)), (.zoomOut, .tool(.zoomOut)),
            ]
            let edges: [(NSCursor.FrameResizePosition, CursorArrow)] = [
                (.left, .horizontal), (.right, .horizontal), (.top, .vertical), (.bottom, .vertical),
                (.topLeft, .falling), (.bottomRight, .falling), (.topRight, .rising),
                (.bottomLeft, .rising),
            ]
            for (side, role) in edges {
                for direction in [NSCursor.FrameResizeDirection.Set.inward, .outward, .all] {
                    samples.append((.frameResize(position: side, directions: direction), .arrow(role)))
                }
            }
        } else {
            samples += [(.resizeLeftRight, .arrow(.horizontal)), (.resizeUpDown, .arrow(.vertical))]
        }
        for (cursor, expected) in samples {
            let image = cursor.image
            let source = image.cgImage(forProposedRect: nil, context: nil, hints: nil)!
            for density in 1...2 {
                let width = Int(image.size.width) * density
                let height = Int(image.size.height) * density
                let row = (width + 3) * 4
                let c = CGContext(
                    data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: row,
                    space: CGColorSpaceCreateDeviceRGB(),
                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
                c.draw(source, in: CGRect(x: 0, y: 0, width: width, height: height))
                let pixels = UnsafeRawBufferPointer(start: c.data!, count: row * height)
                let shape = CursorPicture.drawing(pixels, row: row, width: width, height: height)
                let kind = shape?.arrow.map(CursorGlyph.arrow) ?? shape?.tool.map(CursorGlyph.tool)
                precondition(kind == expected, "Incorrect cursor for \(width)×\(height) at \(density)x")
            }
        }
        print("Matched \(samples.count*2) AppKit cursor samples at 1x and 2x")
    }

    private static func checkPixels() {
        let view = PointerDot(frame: CGRect(x: 0, y: 0, width: 430, height: 350))
        let p = CGPoint(x: 42.75, y: 83.5)
        precondition(view.hitTest(p) == nil)
        let layers = view.layer!.sublayers!
        let target = layers.last!
        for role in CursorArrow.allCases {
            for open in [true, false] {
                for length in [20.0, 24, 28] {
                    var style = DotStyle()
                    style.arrows = ArrowStyle(length: length, open: open)
                    if open {
                        style.inner = 0x11ece0
                        style.outer = 0xffdd9a
                        style.outline = 0x213890
                    }
                    view.show(at: p, away: 0, style: style, mark: .arrow(role))
                    precondition(layers.filter { !$0.isHidden } == [target] && target.position == p)
                    let old = target.contents!
                    view.show(at: p, away: 2, style: style, mark: .arrow(role))
                    precondition((old as AnyObject) === (target.contents! as AnyObject))
                    for k in [1.0, 1.25, 1.5, 2, 3, 4] {
                        let image = ArrowInk.image(role, style: style, scale: k)
                        let data = image.dataProvider!.data!
                        let bytes = CFDataGetBytePtr(data)!
                        let side = image.width
                        precondition(side == Int(ArrowInk.side * k) && image.height == side)
                        let center = (side / 2 * side + side / 2) * 4
                        precondition(bytes[center + 3] == 255)
                        if k >= 2 {
                            let c =
                                UInt32(bytes[center]) << 16 | UInt32(bytes[center + 1]) << 8
                                | UInt32(bytes[center + 2])
                            precondition(c == (style.inner ?? DotStyle.gold))
                        }
                        for i in 0..<(side * side) {
                            let a = bytes[4 * i + 3]
                            if i < side || i >= side * (side - 1) || i % side == 0 || i % side == side - 1 {
                                precondition(a == 0)
                            }
                            precondition(a == bytes[(side * side - 1 - i) * 4 + 3])
                            precondition(max(bytes[4 * i], bytes[4 * i + 1], bytes[4 * i + 2]) <= a)
                        }
                    }
                }
            }
        }
        for tool in CursorTool.allCases {
            let mark = CursorGlyph.tool(tool)
            view.show(at: p, away: 0, mark: mark)
            if tool == .link {
                precondition(target.position == layers.first!.position && !target.isHidden && !layers.first!.isHidden)
            } else {
                precondition(target.position == p && !target.isHidden && layers.first!.isHidden)
            }
            precondition(target.bounds.size == CGSize(width: mark.side, height: mark.side))
            if tool != .busy { precondition(target.animation(forKey: "waiting") == nil) }
            for k in [1.0, 2.0, 3.0] {
                for size in [20.0, 28.0] {
                    let style = DotStyle(diameter: 18, arrowSettings: ArrowStyle(length: size))
                    let image = mark.image(style: style, scale: k)
                    let data = image.dataProvider!.data!
                    let bytes = CFDataGetBytePtr(data)!
                    let side = image.width
                    var opaque = 0
                    for i in 0..<(side * side) {
                        let a = bytes[4 * i + 3]
                        if i < side || i >= side * (side - 1) || i % side == 0 || i % side == side - 1 {
                            precondition(a == 0)
                        }
                        if a > 200 { opaque += 1 }
                    }
                    precondition(opaque > 60)
                }
            }
        }
        // A link changes only the clear space on either side of the dot.
        let disc = layers.first!, core = disc.sublayers!.first!
        for diameter in [7.0, 9.0, 13.5, 18.0] {
            let style = DotStyle(outer:0x971254, outline:0x292254, inner:0x43dcbf,
                                 diameter:diameter, innerPercent: 72)
            view.show(at:p,away:0.72,style:style)
            let center = disc.position, bounds = disc.bounds, transform = disc.affineTransform()
            view.show(at:p,away:0.72,style:style,mark:.tool(.link))
            precondition(!disc.isHidden && !target.isHidden && center==disc.position && bounds==disc.bounds)
            precondition(target.position==center && disc.affineTransform()==transform && target.affineTransform()==transform)
            precondition(disc.backgroundColor==style.rim && core.backgroundColor==style.center && core.borderColor==style.line)
            for k in [1.0,1.5,2.0,3.0] {
                let overlay = LinkInk.image(style,side:52,scale:k,includeDot:false)
                let buffer = overlay.dataProvider!.data!
                let bytes = CFDataGetBytePtr(buffer)!
                defer { withExtendedLifetime(buffer) {} }
                let h = overlay.width/2
                let alpha = { (x:Int,y:Int) in bytes[y*overlay.bytesPerRow+x*4+3] }
                let side = Int(((style.radius+3.25)*k).rounded())
                precondition(alpha(h+side,h)>180 && alpha(h-side,h)>180 && alpha(h,h+side)==0)
                for y in 0..<overlay.height {
                    for x in 0..<overlay.width where hypot(Double(x-h)+0.5, Double(y-h)+0.5) <= style.radius*k {
                        precondition(alpha(x,y)==0)
                    }
                }
            }
            view.show(at:p,away:0,style:style,mark:.tool(.grab))
            precondition(disc.isHidden && target.affineTransform().isIdentity && target.position==p)
            view.show(at:p,away:0,style:style,mark:.tool(.link))
            view.show(at:p,away:0,style:style,textCursor:.selecting)
            precondition(target.isHidden && !disc.isHidden)
        }
        print("Clickable dot stayed intact across four sizes, four scales, reveal, selection and pan")
        view.show(at: p, away: 0, mark: .tool(.busy))
        view.show(at: p, away: 0)
        precondition(target.animation(forKey: "waiting") == nil)
        precondition(target.isHidden && !layers.first!.isHidden)
        view.show(at: nil, away: 0)
        precondition(layers.allSatisfy(\.isHidden))
        let stage = StageView(frame: view.frame)
        let dot = stage.subviews.compactMap { $0 as? PointerDot }.first!
        let glyph = dot.layer!.sublayers!.last!
        precondition(stage.hitTest(p) == nil)
        stage.pointerMark = .tool(.busy)
        stage.showDot(at: p)
        let turns = !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
        precondition((glyph.animation(forKey: "waiting") != nil) == turns)
        for i in 0..<200 {
            let spot = CGPoint(x: 5 + Double(i) * 1.25, y: 240 - Double(i) * 0.75)
            stage.showDot(at: spot)
            precondition(glyph.position == spot)
        }
        stage.clear()
        precondition(glyph.isHidden && glyph.animation(forKey: "waiting") == nil && stage.isEmpty)
        stage.pointerMark = nil
        stage.textCursor = .selecting
        stage.showDot(at: p)
        precondition(glyph.isHidden && dot.layer!.sublayers!.first!.isHidden == false)
        stage.rest()
    }

    // A custom dot can enter and leave a text field between two frames.
    // Confirm no stale shape or hit region survives a style change.
    private static func checkTextChanges() {
        let view=PointerDot(frame:CGRect(x:0,y:0,width:90,height:90))
        var n=0
        for palette in CursorDetails.Palette.allCases {
            for shape in CursorShape.allCases {
                for d in [7.0,9.0,12.5,18.0] {
                    for kind in TextPointer.Kind.allCases {
                        var style=DotStyle().colored(palette).shaped(shape)
                        style.writing.kind=kind
                        style.diameter=d
                        for mode: TextMouse.Phase in [.plain,.hover,.selecting,.plain,.hidden] {
                            let point=CGPoint(x:33.25,y:42.75)
                            view.show(at:point,away:0,style:style,textCursor:mode)
                            precondition((mode == .hidden) != view.isShowing && view.hitTest(point)==nil)
                            if kind.usesBeam && (mode == .hover || mode == .selecting) {
                                let beam=view.layer!.sublayers!.compactMap{$0 as? CAShapeLayer}.first!
                                precondition(!beam.isHidden && beam.position==point)
                            }
                            n+=1
                        }
                    }
                }
            }
        }
        print("PASS",n,"text and custom shape switches")
    }
}

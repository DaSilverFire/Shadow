import CoreGraphics
import Darwin
import Foundation

/// Which cursor the app in front has asked for. It is the same picture that would be on
/// screen if Shadow weren't there, and the window server tells it to anyone. Reading it
/// needs no permission, and says nothing about what is on the screen.
///
/// An ordinary cursor is one of the system's: the arrow, the hand, the text cursor, the ones
/// for resizing and so on. macOS has a drawing of each, and they are recognized by their
/// size and shape. Anything else was brought along by the app.
final class CursorPicture {
    enum Kind: Equatable {
        case ordinary
        /// A picture of the app's own.
        case own
        /// Nothing to see. The app draws a cursor by itself, or wants none.
        case empty
    }
    private typealias Connection = @convention(c) () -> Int32
    private typealias Seed = @convention(c) () -> Int32
    private typealias CurrentSize = @convention(c) (Int32, UnsafeMutablePointer<Int32>) -> Int32
    private typealias Current =
        @convention(c) (
            Int32, UnsafeMutableRawPointer, UnsafeMutablePointer<Int32>, UnsafeMutablePointer<Int32>,
            UnsafeMutablePointer<CGRect>, UnsafeMutablePointer<CGPoint>, UnsafeMutablePointer<Int32>,
            UnsafeMutablePointer<Int32>, UnsafeMutablePointer<Int32>
        ) -> Int32
    private typealias NumberedSize = @convention(c) (Int32, Int32, UnsafeMutablePointer<Int32>) -> Int32
    private typealias Numbered =
        @convention(c) (
            Int32, Int32, UnsafeMutableRawPointer, UnsafeMutablePointer<Int32>, UnsafeMutablePointer<Int32>,
            UnsafeMutablePointer<CGRect>, UnsafeMutablePointer<CGPoint>, UnsafeMutablePointer<Int32>,
            UnsafeMutablePointer<Int32>, UnsafeMutablePointer<Int32>
        ) -> Int32
    private let connection: Connection?
    private let seedNow: Seed?
    private let currentSize: CurrentSize?
    private let current: Current?
    private let numberedSize: NumberedSize?
    private let numbered: Numbered?

    private var seed: Int32?
    private var last = Kind.ordinary
    private struct Key: Hashable {
        let picture: Print
        let hotX: Double
        let hotY: Double
    }
    private struct Reading {
        let kind: Kind
        let text, busy, standard: Bool
        let arrow: CursorArrow?
        let tool: CursorTool?
    }
    private var known: [Key: Reading] = [:]
    private var resize: CursorArrow?
    private var icon: CursorTool?
    var tool: CursorTool? {
        _ = kind
        return icon
    }
    private var regular = false
    var arrow: CursorArrow? {
        _ = kind
        return resize
    }
    var standardArrow: Bool {
        _ = kind
        return regular
    }
    private var text = false
    private var busy = false
    var isBusy: Bool {
        _ = kind
        return busy
    }
    /// The I-beam is also an inexpensive hint on a Mac without Accessibility access.
    var isText: Bool {
        _ = kind
        return text
    }

    /// Enough to recognize a picture by.
    struct Print: Hashable {
        var width = 0, height = 0
        var sum: UInt64 = 0
    }

    init() {
        let process = dlopen(nil, RTLD_LAZY)
        func find<T>(_ symbol: String, _ type: T.Type) -> T? {
            dlsym(process, symbol).map { unsafeBitCast($0, to: type) }
        }
        connection = find("CGSMainConnectionID", Connection.self)
        seedNow = find("CGSCurrentCursorSeed", Seed.self)
        currentSize = find("CGSGetGlobalCursorDataSize", CurrentSize.self)
        current = find("CGSGetGlobalCursorData", Current.self)
        numberedSize = find("CGSGetSystemDefinedCursorDataSize", NumberedSize.self)
        numbered = find("CGSGetSystemDefinedCursorData", Numbered.self)
        if let process { dlclose(process) }
        DispatchQueue.global(qos: .utility).async { _ = Self.drawings }
    }

    /// Costs nothing until the picture changes, and very little then. Whatever can't be
    /// told counts as ordinary, so that he never leaves without a reason.
    var changed: Bool { seedNow.map { $0() != seed } ?? false }

    var kind: Kind {
        guard let seedNow else { return .ordinary }
        let now = seedNow()
        if now != seed {
            seed = now
            last = look()
        }
        return last
    }

    private func look() -> Kind {
        text = false
        busy = false
        resize = nil
        icon = nil
        regular = false
        guard let connection, let currentSize, let current else { return .ordinary }
        var size: Int32 = 0
        guard currentSize(connection(), &size) == 0, size > 0, size < 8_000_000 else { return .ordinary }
        var bytes = [UInt8](repeating: 0, count: Int(size))
        var row: Int32 = 0
        var bits: Int32 = 0
        var parts: Int32 = 0
        var depth: Int32 = 0
        var area = CGRect.zero
        var hot = CGPoint.zero
        let answer = bytes.withUnsafeMutableBytes {
            current(connection(), $0.baseAddress!, &size, &row, &area, &hot, &bits, &parts, &depth)
        }
        let wide = Int(area.width)
        let high = Int(area.height)
        guard answer == 0, bits == 32, wide > 0, high > 0, Int(row) >= wide * 4,
            Int(row) * high <= bytes.count
        else { return .ordinary }
        return bytes.withUnsafeBytes { raw in
            guard let print = Self.print(raw, row: Int(row), width: wide, height: high) else {
                return .empty
            }
            let key = Key(picture: print, hotX: hot.x, hotY: hot.y)
            if let seen = known[key] {
                text = seen.text
                busy = seen.busy
                resize = seen.arrow
                icon = seen.tool
                regular = seen.standard
                return seen.kind
            }
            let number = systemNumber(print)
            let shape =
                number == 0 || number == 1 || number == 7
                ? nil : Self.drawing(raw, row: Int(row), width: wide, height: high)
            text = number == 1 || shape?.text == true
            icon = number == 7 ? .busy : shape?.tool
            busy = icon == .busy
            regular = number == 0
            resize = shape?.arrow
            if number == nil && shape == nil {
                resize = Self.customGrip(raw, row: Int(row), width: wide, height: high, hot: hot)
            }
            let ordinary = number != nil || shape != nil || resize != nil || Self.drawings.isEmpty
            let kind = ordinary ? Kind.ordinary : .own
            // An app can go through any number of them.
            if known.count > 200 { known.removeAll() }
            known[key] = Reading(
                kind: kind, text: text, busy: busy, standard: regular, arrow: resize, tool: icon)
            return kind
        }
    }

    /// Nil for a picture in which nothing can be seen. The rows may be padded.
    static func print(_ raw: UnsafeRawBufferPointer, row: Int, width: Int, height: Int) -> Print? {
        var sum: UInt64 = 14_695_981_039_346_656_037
        var seen = false
        for y in 0..<height {
            for x in 0..<width {
                let pixel = raw.loadUnaligned(fromByteOffset: y * row + x * 4, as: UInt32.self)
                // The colours are multiplied by the alpha, so nothing is left where it is 0.
                if pixel != 0 { seen = true }
                sum = (sum ^ UInt64(pixel)) &* 1_099_511_628_211
            }
        }
        return seen ? Print(width: width, height: height, sum: sum) : nil
    }

    // ---- The system's own -----------------------------------------------------
    /// The arrow, the text cursor and the one to wait by have no drawing. They go by number.
    private func systemNumber(_ print: Print) -> Int32? {
        guard let connection, let numberedSize, let numbered else { return 0 }
        for id in Int32(0)..<9 {
            var size: Int32 = 0
            guard numberedSize(connection(), id, &size) == 0, size > 0, size < 8_000_000 else { continue }
            var bytes = [UInt8](repeating: 0, count: Int(size))
            var row: Int32 = 0
            var bits: Int32 = 0
            var parts: Int32 = 0
            var depth: Int32 = 0
            var area = CGRect.zero
            var hot = CGPoint.zero
            let answer = bytes.withUnsafeMutableBytes {
                numbered(connection(), id, $0.baseAddress!, &size, &row, &area, &hot, &bits, &parts, &depth)
            }
            let wide = Int(area.width)
            let high = Int(area.height)
            guard answer == 0, bits == 32, wide == print.width, high > 0,
                Int(row) >= wide * 4, Int(row) * high <= bytes.count
            else { continue }
            // WindowServer can supply a single frame of its own animated
            // wait cursor. Match against the local strip, never the screen.
            if id == 7, high > print.height, print.height == wide, high % wide == 0,
                (2...120).contains(high / wide)
            {
                let matches = bytes.withUnsafeBytes { raw -> Bool in
                    let length = Int(row) * wide
                    for i in 0..<(high / wide) {
                        let frame = UnsafeRawBufferPointer(rebasing: raw[(i * length)..<((i + 1) * length)])
                        if Self.print(frame, row: Int(row), width: wide, height: wide) == print {
                            return true
                        }
                    }
                    return false
                }
                if matches { return id }
            }
            guard high == print.height else { continue }
            if bytes.withUnsafeBytes({ Self.print($0, row: Int(row), width: wide, height: high) }) == print
            {
                return id
            }
        }
        return nil
    }
    /// Which points of a picture are solid. A shadow around it isn't, and it differs from one
    /// version of macOS to the next.
    struct Shape {
        let width: Int, height: Int
        var solid: [Bool]
        var brightness: [UInt8] = []
        var text = false
        var arrow: CursorArrow?
        var tool: CursorTool?
        static let level = 140
        /// The same shape as a drawing, or one half of it. The edge of a window that can only be
        /// pulled one way shows one of the two arrows that the drawing has.
        func similarity(to drawing: Shape) -> Double {
            guard width == drawing.width, height == drawing.height else { return 0 }
            var both = 0
            var either = 0
            var mine = 0
            var difference = 0
            for i in solid.indices {
                if solid[i] { mine += 1 }
                if solid[i] && drawing.solid[i] {
                    both += 1
                    difference += abs(Int(brightness[i]) - Int(drawing.brightness[i]))
                }
                if solid[i] || drawing.solid[i] { either += 1 }
            }
            guard mine > 0 && both > 0 else { return 0 }
            let like = Double(both) / Double(either)
            guard like > 0.78 || (like > 0.5 && Double(both) / Double(mine) > 0.96) else { return 0 }
            // The + and − magnifiers share an opaque silhouette. Their
            // interior ink separates them even when the outline is identical.
            return like - 0.24 * Double(difference) / Double(255 * both)
        }
    }
    private static let folder =
        "/System/Library/Frameworks/ApplicationServices.framework/Frameworks/HIServices.framework/Resources/cursors"

    /// One for every cursor, and for every picture of those that move.
    static let drawings: [Shape] = {
        guard let names = FileManager.default.enumerator(atPath: folder) else { return [] }
        var shapes: [Shape] = []
        for case let name as String in names where name.hasSuffix(".pdf") {
            let url = URL(fileURLWithPath: folder).appendingPathComponent(name)
            guard let page = CGPDFDocument(url as CFURL)?.page(at: 1) else { continue }
            let box = page.getBoxRect(.mediaBox)
            let about = NSDictionary(
                contentsOf: url.deletingLastPathComponent().appendingPathComponent("info.plist"))
            let frames = max(1, about?["frames"] as? Int ?? 1)
            let wide = Int(box.width.rounded())
            let high = Int(box.height.rounded())
            let each = high / frames
            guard wide > 0, each > 0, wide * high < 1_000_000,
                let paper = CGContext(
                    data: nil, width: wide, height: high, bitsPerComponent: 8, bytesPerRow: wide * 4,
                    space: CGColorSpaceCreateDeviceRGB(),
                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
            else { continue }
            paper.translateBy(x: -box.minX, y: -box.minY)
            paper.drawPDFPage(page)
            guard let data = paper.data else { continue }
            let pixels = data.assumingMemoryBound(to: UInt8.self)
            for frame in 0..<frames {
                let solid = (0..<wide * each).map {
                    Int(pixels[(frame * each * wide + $0) * 4 + 3]) > Shape.level
                }
                let resource = url.deletingLastPathComponent().lastPathComponent
                let brightness = (0..<wide * each).map { pixels[(frame * each * wide + $0) * 4 + 1] }
                shapes.append(
                    Shape(
                        width: wide, height: each, solid: solid, brightness: brightness,
                        text: name.lowercased().contains("ibeam"), arrow: CursorArrow(resource: resource),
                        tool: CursorTool(resource: resource)))
            }
        }
        return shapes
    }()

    /// If this macOS keeps its drawings elsewhere, no cursor counts as an app's own.
    static func isDrawn(_ raw: UnsafeRawBufferPointer, row: Int, width: Int, height: Int) -> Bool {
        drawings.isEmpty || drawing(raw, row: row, width: width, height: height) != nil
    }
    static func customGrip(_ raw: UnsafeRawBufferPointer, row: Int, width: Int, height: Int, hot: CGPoint)
        -> CursorArrow?
    {
        guard (9...256).contains(width), (9...256).contains(height), row >= 4 * width,
            row <= raw.count / height
        else { return nil }
        let mask = (0..<(width * height)).map { n in
            Int(raw[(n / width) * row + (n % width) * 4 + 3]) > Shape.level
        }
        return CursorArrow.divider(mask, width: width, height: height, hot: hot)
    }
    private static let byWidth = Dictionary(grouping: drawings, by: \.width)

    static func drawing(_ raw: UnsafeRawBufferPointer, row: Int, width: Int, height: Int) -> Shape? {
        guard width > 0, height > 0, width <= 8192, row >= width * 4, row <= raw.count / height else {
            return nil
        }
        // WindowServer may return a Retina raster instead of logical points.
        // Keep the reference geometry exact, including transparent padding.
        // An animated cursor arrives as a vertical strip of its pictures.
        for scale in 1...3 where width % scale == 0 && height % scale == 0 {
            let w = width / scale
            let h = height / scale
            guard let sizes = byWidth[w] else { continue }
            for each in Set(sizes.map(\.height)) where h % each == 0 {
                var solid = [Bool](repeating: false, count: w * each)
                var ink = [UInt8](repeating: 0, count: w * each)
                for y in 0..<each {
                    for x in 0..<w {
                        let first = scale * (y * row + x * 4) + 3
                        var alpha = 0
                        var shade = 0
                        for dy in 0..<scale {
                            for dx in 0..<scale {
                                let i = first + dy * row + dx * 4
                                alpha += Int(raw[i])
                                shade += Int(raw[i - 2])
                            }
                        }
                        solid[y * w + x] = alpha > Shape.level * scale * scale
                        ink[y * w + x] = UInt8(shade / (scale * scale))
                    }
                }
                let shape = Shape(width: w, height: each, solid: solid, brightness: ink)
                var best: Shape?
                var score = 0.0
                for drawing in sizes where drawing.height == each {
                    let match = shape.similarity(to: drawing)
                    if match > score {
                        score = match
                        best = drawing
                    }
                    if match == 1 { break }
                }
                if let best { return best }
            }
        }
        return nil
    }
}

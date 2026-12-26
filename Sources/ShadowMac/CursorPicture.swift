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
    private var known: [Print: (kind: Kind, text: Bool)] = [:]
    private var text = false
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
        guard let connection, let currentSize, let current else { return .ordinary }
        var size: Int32 = 0
        guard currentSize(connection(), &size) == 0, size > 0, size < 8_000_000 else { return .ordinary }
        var bytes = [UInt8](repeating: 0, count: Int(size))
        var row: Int32 = 0, bits: Int32 = 0, parts: Int32 = 0, depth: Int32 = 0
        var area = CGRect.zero, hot = CGPoint.zero
        let answer = bytes.withUnsafeMutableBytes {
            current(connection(), $0.baseAddress!, &size, &row, &area, &hot, &bits, &parts, &depth)
        }
        let wide = Int(area.width), high = Int(area.height)
        guard answer == 0, bits == 32, wide > 0, high > 0, Int(row) >= wide * 4, Int(row) * high <= bytes.count
        else { return .ordinary }
        return bytes.withUnsafeBytes { raw in
            guard let print = Self.print(raw, row: Int(row), width: wide, height: high) else { return .empty }
            if let seen = known[print] {
                text = seen.text
                return seen.kind
            }
            let number = systemNumber(print)
            let shape = number == nil ? Self.drawing(raw, row: Int(row), width: wide, height: high) : nil
            text = number == 1 || shape?.text == true
            let ordinary = number != nil || shape != nil || Self.drawings.isEmpty
            let kind = ordinary ? Kind.ordinary : .own
            // An app can go through any number of them.
            if known.count > 200 { known.removeAll() }
            known[print] = (kind, text)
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
            var row: Int32 = 0, bits: Int32 = 0, parts: Int32 = 0, depth: Int32 = 0
            var area = CGRect.zero, hot = CGPoint.zero
            let answer = bytes.withUnsafeMutableBytes {
                numbered(connection(), id, $0.baseAddress!, &size, &row, &area, &hot, &bits, &parts, &depth)
            }
            let wide = Int(area.width), high = Int(area.height)
            guard answer == 0, bits == 32, wide == print.width, high == print.height, Int(row) * high <= bytes.count
            else { continue }
            if bytes.withUnsafeBytes({ Self.print($0, row: Int(row), width: wide, height: high) }) == print {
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
        var text = false
        static let level = 140
        /// The same shape as a drawing, or one half of it. The edge of a window that can only be
        /// pulled one way shows one of the two arrows that the drawing has.
        func isLike(_ drawing: Shape) -> Bool {
            guard width == drawing.width, height == drawing.height else { return false }
            var both = 0, either = 0, mine = 0
            for i in solid.indices {
                if solid[i] { mine += 1 }
                if solid[i] && drawing.solid[i] { both += 1 }
                if solid[i] || drawing.solid[i] { either += 1 }
            }
            guard mine > 0 else { return false }
            let like = Double(both) / Double(either)
            return like > 0.78 || (like > 0.5 && Double(both) / Double(mine) > 0.96)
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
            let about = NSDictionary(contentsOf: url.deletingLastPathComponent().appendingPathComponent("info.plist"))
            let frames = max(1, about?["frames"] as? Int ?? 1)
            let wide = Int(box.width.rounded()), high = Int(box.height.rounded()), each = high / frames
            guard wide > 0, each > 0, wide * high < 1_000_000,
                let paper = CGContext(
                    data: nil, width: wide, height: high, bitsPerComponent: 8, bytesPerRow: wide * 4,
                    space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
            else { continue }
            paper.translateBy(x: -box.minX, y: -box.minY)
            paper.drawPDFPage(page)
            guard let data = paper.data else { continue }
            let pixels = data.assumingMemoryBound(to: UInt8.self)
            for frame in 0..<frames {
                let solid = (0..<wide * each).map { Int(pixels[(frame * each * wide + $0) * 4 + 3]) > Shape.level }
                shapes.append(Shape(width: wide, height: each, solid: solid, text: name.lowercased().contains("ibeam")))
            }
        }
        return shapes
    }()

    /// If this macOS keeps its drawings elsewhere, no cursor counts as an app's own.
    static func isDrawn(_ raw: UnsafeRawBufferPointer, row: Int, width: Int, height: Int) -> Bool {
        drawings.isEmpty || drawing(raw, row: row, width: width, height: height) != nil
    }
    private static func drawing(_ raw: UnsafeRawBufferPointer, row: Int, width: Int, height: Int) -> Shape? {
        // One that moves arrives as a strip of all its pictures.
        for each in Set(drawings.map(\.height)) where height % each == 0 {
            let candidates = drawings.filter { $0.width == width && $0.height == each }
            guard !candidates.isEmpty else { continue }
            var solid = [Bool](repeating: false, count: width * each)
            for y in 0..<each {
                for x in 0..<width { solid[y * width + x] = Int(raw[y * row + x * 4 + 3]) > Shape.level }
            }
            let shape = Shape(width: width, height: each, solid: solid)
            if let match = candidates.first(where: { shape.isLike($0) }) { return match }
        }
        return nil
    }
}

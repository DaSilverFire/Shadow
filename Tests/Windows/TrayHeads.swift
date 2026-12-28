// Reuse the Mac vector paths at each Windows tray size without opening either app.
// swiftc -parse-as-library Sources/ShadowMac/StatusFaces.swift Tests/Windows/TrayHeads.swift -o /tmp/heads
// /tmp/heads Windows/Art
import AppKit

// Stand-ins only for the two names the shared drawing file needs. The cat
// icon and the five older pairs are already supplied by windows_art.sh.
enum PetSpecies: CaseIterable {
    case cat, dog, fox, rabbit, redPanda, raccoon, otter, ferret
    static let allCases: [Self] = [.otter, .ferret]
}
enum MenuBar {
    static func symbol() -> NSImage { preconditionFailure("Use the existing cat icon") }
}

func word(_ x: Int, _ bytes: Int = 4) -> [UInt8] {
    (0..<bytes).map { UInt8(truncatingIfNeeded: x >> ($0 * 8)) }
}

func dib(_ side: Int, _ shade: UInt8, _ art: NSImage) -> [UInt8] {
    let ctx = CGContext(data: nil, width: side, height: side, bitsPerComponent: 8, bytesPerRow: side * 4,
                        space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.scaleBy(x: Double(side)/20, y: Double(side)/20)
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = NSGraphicsContext(cgContext: ctx, flipped: false)
    art.draw(in: NSRect(x: 0, y: 1, width: 20, height: 18), from: .zero, operation: .copy, fraction: 1)
    NSGraphicsContext.restoreGraphicsState()
    let rgba = ctx.data!.assumingMemoryBound(to: UInt8.self)
    let maskBytes = ((side + 31) / 32) * 4 * side
    // Windows stores the colour bitmap bottom-up, followed by a one-bit mask.
    var bytes = word(40) + word(side) + word(2 * side) + word(1, 2) + word(32, 2)
    bytes += word(0) + word(4 * side * side + maskBytes) + [UInt8](repeating: 0, count: 16)
    for y in (0..<side).reversed() {
        for x in 0..<side { bytes += [shade, shade, shade, rgba[(y*side+x)*4+3]] }
    }
    return bytes + [UInt8](repeating: 0, count: maskBytes)
}

@main enum TrayHeads {
    static func main() throws {
        let directory = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        let sizes = [16, 20, 24, 28, 32, 40, 48, 64]
        for (family, name) in [(PetSpecies.otter, "Otter"), (.ferret, "Ferret")] {
            let art = MenuBar.icon(for: family)
            for (theme, shade) in [("light", UInt8(255)), ("dark", UInt8(20))] {
                var header = word(0, 2) + word(1, 2) + word(sizes.count, 2)
                var body = [UInt8]()
                for s in sizes {
                    let block = dib(s, shade, art)
                    header += [UInt8(s), UInt8(s), 0, 0, 1, 0, 32, 0]
                    header += word(block.count) + word(6 + sizes.count * 16 + body.count)
                    body += block
                }
                try Data(header + body).write(to: directory.appendingPathComponent("\(name)-\(theme).ico"))
            }
        }
    }
}

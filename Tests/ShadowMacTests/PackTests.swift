import ShadowCore
import XCTest

@testable import ShadowMac

/// The app has its cats packed. They have to be the same ones as in the project.
final class PackTests: XCTestCase {
    func testPackedCats() throws {
        let cats = TestCat.root.appendingPathComponent("Assets/Cats")
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: folder) }
        let packer = Process()
        packer.executableURL = URL(fileURLWithPath: "/usr/bin/env")
        packer.arguments = ["python3", "-B", TestCat.root.appendingPathComponent("script/pack.py").path, "mac", cats.path, folder.path]
        try packer.run()
        packer.waitUntilExit()
        XCTAssertEqual(packer.terminationStatus, 0)

        let files = try FileManager.default.contentsOfDirectory(atPath: cats.path).filter { $0.hasSuffix(".cat") }
        XCTAssertGreaterThan(files.count, 6)
        var slowest = 0.0
        for file in files {
            let (whole, packed) = (cats.appendingPathComponent(file), folder.appendingPathComponent(file))
            let size = { (url: URL) in try XCTUnwrap(try url.resourceValues(forKeys: [.fileSizeKey]).fileSize) }
            XCTAssertLessThan(try size(packed), try size(whole) * 2 / 5, file)
            XCTAssertEqual(CatModel.page(packed), CatModel.page(whole), file)
            let one = try XCTUnwrap(CatModel(url: whole), file)
            let began = ProcessInfo.processInfo.systemUptime
            let other = try XCTUnwrap(CatModel(url: packed), file)
            slowest = max(slowest, ProcessInfo.processInfo.systemUptime - began)
            XCTAssertEqual(one.name, other.name)
            let (a, b) = (sc_model_mesh(one.handle), sc_model_mesh(other.handle))
            XCTAssertEqual(a.vertexCount, b.vertexCount)
            XCTAssertEqual(memcmp(a.vertices, b.vertices, Int(a.vertexCount) * MemoryLayout<SCVertex>.stride), 0, file)
            XCTAssertEqual(memcmp(a.indices, b.indices, Int(a.indexCount) * 4), 0, file)
            XCTAssertEqual(memcmp(a.pictures, b.pictures, Int(a.pictureCount * a.pictureSide * a.pictureSide) * 4), 0, file)
            for clip in [Clip.idle, .run, .spin] {
                var (p, q) = (one.portrait(clip, phase: 0.3, yaw: 0.4, size: 108), other.portrait(clip, phase: 0.3, yaw: 0.4, size: 108))
                XCTAssertEqual(memcmp(&p, &q, MemoryLayout<SCPortrait>.size), 0, "\(file) \(clip)")
            }
        }
        print("Opened", files.count, "packed cats, the slowest in", slowest * 1000, "ms")
    }
}

import XCTest

@testable import ShadowMac

/// The cat that ships with the app, opened once for all tests.
enum TestCat {
    static let root = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
        .deletingLastPathComponent().deletingLastPathComponent()
    static let file = root.appendingPathComponent("Assets/Cats/Shadow.cat")
    private static let shared = CatModel(url: file)
    static func model() throws -> CatModel { try XCTUnwrap(shared, "Assets/Cats/Shadow.cat won't open") }
}

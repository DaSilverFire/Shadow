import AppKit
import ShadowCore
import XCTest

@testable import ShadowMac

final class GalaGeometryTests: XCTestCase {
    func testIndependentPiecesAndSwatches() throws {
        let base = try TestCat.model()
        for item in 0..<7 {
            var f = PetFinish()
            let swatch: Float
            switch item {
            case 0: f.wardrobe.hat = .fireworks; swatch = 2
            case 1: f.wardrobe.hat = .sparkler; swatch = 2
            case 2: f.wardrobe.glasses = .year; swatch = 16
            case 3: f.wardrobe.back = .confetti; swatch = 20
            case 4: f.wardrobe.back = .firework; swatch = 20
            case 5: f.wear = .collar; f.charm = .clock; swatch = 1
            default: f.wardrobe.clothes = .gala; swatch = 6
            }
            let model = base.wearing(f)
            let b = try XCTUnwrap(model.trim)
            XCTAssertTrue(b.vertices.contains { $0.uv.0 == swatch })
            XCTAssertTrue(b.indices.allSatisfy { $0 < b.vertices.count })
            XCTAssertTrue(b.vertices.allSatisfy { v in
                let n = v.normal
                let length = n.0*n.0+n.1*n.1+n.2*n.2
                return abs(length-1) < 0.001 && v.bones.0 < 43 && v.weights.0 == 255
                    && v.position.0.isFinite && v.position.1.isFinite && v.position.2.isFinite
            })
            XCTAssertFalse(b.indices.isEmpty)
            XCTAssertEqual(b.indices.count % 3, 0)
            XCTAssertEqual(b.vertices.contains { $0.uv.1 < -1.5 }, item == 3)
            XCTAssertNil(model.wearing(PetFinish()).trim)
        }
    }

    @MainActor func testCapeMovesOnlyWithPoseAndNeverLeaksIntoOtherTrims() throws {
        let pet = try TestCat.model()
        let renderer = try XCTUnwrap(CatRenderer.shared)
        let canvas = try XCTUnwrap(renderer.canvas(wide: 320, high: 320))
        var pose = pet.portrait(.idle, phase: 0.4, yaw: 2.65, size: 354)
        func render(_ model: CatModel, _ phase: Double) throws -> Data {
            pose.expressionPhase = phase
            XCTAssertTrue(renderer.draw(model,pose,on:canvas,root:CGPoint(x:160,y:233),pixels:1))
            return try XCTUnwrap(CatRenderer.image(canvas)?.dataProvider?.data) as Data
        }
        var f = PetFinish()
        f.wardrobe.back = .firework
        let rocket = pet.wearing(f)
        let original = try render(rocket,0)
        f.wardrobe.back = .confetti
        let cape = pet.wearing(f)
        let first = try render(cape,0.25)
        XCTAssertNotEqual(first,try render(cape,0.75))
        XCTAssertEqual(first,try render(cape,0.25))
        XCTAssertEqual(original,try render(rocket,0.75))
    }

    func testBadMeshesAndConflictingItems() throws {
        var body = sc_model_mesh(try TestCat.model().handle)
        var items = SCGalaItems()
        var out = SCMemeMesh()
        items.confetti = 1
        items.firework = 1
        XCTAssertNil(sc_gala_make(&body,0,items,&out))
        XCTAssertEqual(out.vertexCount,0)
        items.firework = 0
        body.indexCount = 4
        XCTAssertNil(sc_gala_make(&body,0,items,&out))
        XCTAssertEqual(out.indexCount,0)
        sc_gala_free(nil)
    }
}

import Foundation
import XCTest
@testable import ShadowMac

final class OrangeArchiveTests: XCTestCase {
    func testOlderProfileReaderAndIndependentHatReset() throws {
        let name = "local.shadowcat.orange-test." + UUID().uuidString
        let defaults = try XCTUnwrap(UserDefaults(suiteName: name))
        defer { defaults.removePersistentDomain(forName: name) }
        var pet = PetProfile()
        pet.finish.wardrobe.hat = .orange
        pet.finish.wardrobe.hatTint = 0xdd7635
        var profiles = ["Shadow":pet, "Oat":pet, "Lotus":pet, "Biscuit":PetProfile()]
        XCTAssertTrue(PetProfileArchive.save(profiles, to:defaults))
        XCTAssertEqual(PetProfileArchive.load(from:defaults), profiles)
        // An earlier version reads whole dictionaries. Its decoder does
        // not know the Orange enum case, including inside mixed outfits.
        for key in ["petProfiles.v1", "petProfiles.riverside.v1",
                    "petProfiles.grove.v1", "petProfiles.outfits.v1"] {
            if let data = defaults.data(forKey:key) {
                XCTAssertNil(data.range(of: Data("\"Orange\"".utf8)), key)
            }
        }
        let key = PetProfileArchive.classicKey
        let bytes = try XCTUnwrap(defaults.data(forKey:key))
        var old = try JSONDecoder().decode([String:PetProfile].self,from:bytes)
        XCTAssertEqual(old["Shadow"]?.finish.wardrobe.hat, PetFinish.Hat.none)
        old["Biscuit"]?.nickname = "Sunny"
        profiles["Biscuit"]?.nickname = "Sunny"
        defaults.set(try JSONEncoder().encode(old),forKey:key)
        XCTAssertEqual(PetProfileArchive.load(from:defaults),profiles)
        old["Shadow"]?.finish.wardrobe.hat = .crown
        defaults.set(try JSONEncoder().encode(old),forKey:key)
        let restored = PetProfileArchive.load(from:defaults)
        XCTAssertEqual(restored["Shadow"]?.finish.wardrobe.hat, .crown)
        XCTAssertEqual(restored["Oat"],pet)
        XCTAssertEqual(restored["Lotus"],pet)
        XCTAssertTrue(PetProfileArchive.save(["Shadow":PetProfile()],to:defaults))
        XCTAssertEqual(PetProfileArchive.load(from:defaults),["Shadow":PetProfile()])
        XCTAssertNil(defaults.object(forKey:"petProfiles.orange.v1"))
    }
}

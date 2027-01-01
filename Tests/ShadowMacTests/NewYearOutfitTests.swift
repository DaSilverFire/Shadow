import Foundation
import XCTest
@testable import ShadowMac

final class NewYearOutfitTests: XCTestCase {
    func testLocalHolidayPageDoesNotOverrideAnExistingLook() throws {
        let east = try XCTUnwrap(TimeZone(secondsFromGMT: 3600))
        let west = try XCTUnwrap(TimeZone(secondsFromGMT: -3600))
        let formatter = ISO8601DateFormatter()
        let opening = try XCTUnwrap(formatter.date(from: "2026-12-26T00:00:00Z"))
        let closing = try XCTUnwrap(formatter.date(from: "2027-01-08T00:00:00Z"))
        let blank = PetFinish()
        XCTAssertEqual(OutfitSet.Collection.suggested(for: blank, at: opening, zone: west), .fresh)
        XCTAssertEqual(OutfitSet.Collection.suggested(for: blank, at: opening, zone: east), .gala)
        XCTAssertEqual(OutfitSet.Collection.suggested(for: blank, at: closing, zone: west), .gala)
        XCTAssertEqual(OutfitSet.Collection.suggested(for: blank, at: closing, zone: east), .fresh)
        for page in OutfitSet.Collection.allCases {
            for item in page.outfits {
                for zone in [east, west] {
                    XCTAssertEqual(OutfitSet.Collection.suggested(for: item.clothes, at: opening, zone: zone),
                                   page, item.id)
                }
            }
        }
    }

    func testNewYearClothesArePortableAndKeepThePetsFeatures() throws {
        let looks = OutfitSet.newYear
        XCTAssertEqual(looks.count, 6)
        XCTAssertEqual(Set(looks.map(\.id)).count, 6)
        XCTAssertEqual(Set(looks.map(\.clothes.wardrobe.hat)).count, 6)
        var base = PetFinish()
        base.coat = 0xe7c8ad
        base.eyes = 0x077ca3
        base.wardrobe.mark = .blaze
        base.wardrobe.markTint = 0xffe9da
        base.wardrobe.ears = .tilted
        base.wardrobe.tail = .plume
        base.wardrobe.face = .round
        base.wardrobe.hat = .orange
        for look in looks + OutfitSet.gala {
            let chosen = base.withOutfit(look.clothes)
            XCTAssertEqual(chosen.withOutfit(base), base, look.id)
            var mixed = chosen
            mixed.wardrobe.hat = .none
            mixed.wardrobe.hatTint = nil
            XCTAssertEqual(mixed.wardrobe.clothes, look.clothes.wardrobe.clothes)
            XCTAssertEqual(mixed.wardrobe.backTint, chosen.wardrobe.backTint)
            for finish in [chosen, mixed] {
                let file = PetFile(name: look.id, template: "Shadow", profile: PetProfile(finish: finish))
                XCTAssertEqual(file.version, 1)
                let again = try PetFile.decode(JSONEncoder().encode(file))
                XCTAssertEqual(again.finish, finish, look.id)
                XCTAssertEqual(again.finish?.wardrobe.mark, base.wardrobe.mark)
                XCTAssertEqual(again.finish?.wardrobe.markTint, base.wardrobe.markTint)
                XCTAssertEqual(again.finish?.wardrobe.ears, base.wardrobe.ears)
                XCTAssertEqual(again.finish?.wardrobe.tail, base.wardrobe.tail)
                XCTAssertEqual(again.finish?.wardrobe.face, base.wardrobe.face)
            }
        }
    }

    func testGalaSlotsAndClockShortcut() throws {
        XCTAssertEqual(PetFinish.Charm.clock.rawValue, 5)
        XCTAssertEqual(PetFinish.Eyewear.allCases.firstIndex(of: .year), 24)
        XCTAssertEqual(PetFinish.Clothes.allCases.firstIndex(of: .gala), 24)
        XCTAssertEqual(PetFinish.Back.allCases.suffix(2), [.confetti, .firework])
        let looks = OutfitSet.gala.map(\.clothes)
        XCTAssertEqual(looks.count, 6)
        XCTAssertTrue(looks.contains { $0.wardrobe.hat == .fireworks })
        XCTAssertTrue(looks.contains { $0.wardrobe.hat == .sparkler })
        XCTAssertTrue(looks.contains { $0.wardrobe.glasses == .year })
        XCTAssertTrue(looks.contains { $0.wardrobe.back == .firework })
        XCTAssertTrue(looks.contains { $0.wardrobe.back == .confetti })
        XCTAssertTrue(looks.contains { $0.wardrobe.clothes == .gala })
        XCTAssertTrue(looks.contains { $0.neckChoice == .midnight })
        var finish = try XCTUnwrap(looks.first)
        finish.fabric = 0x1a2b3c
        finish.neckChoice = .midnight
        XCTAssertEqual(finish.wear, .collar)
        XCTAssertEqual(finish.charm, .clock)
        XCTAssertEqual(finish.wardrobe, looks.first?.wardrobe)
        finish.neckChoice = .standard(.collar)
        XCTAssertEqual(finish.charm, .disc)
        XCTAssertEqual(finish.fabric, 0x1a2b3c)
        finish.charm = .bell
        finish.neckChoice = .standard(.collar)
        XCTAssertEqual(finish.charm, .bell)
    }

    func testGalaSeparatesEveryLegacyArchiveAndHonorsSlotEdits() throws {
        let name = "local.shadowcat.gala-test." + UUID().uuidString
        let store = try XCTUnwrap(UserDefaults(suiteName: name))
        defer { store.removePersistentDomain(forName: name) }
        var finish = try XCTUnwrap(OutfitSet.gala.last?.clothes)
        finish.wardrobe.clothes = .gala
        finish.wardrobe.clothTint = 0xeba945
        finish.wardrobe.eyeTint = 0x8845cc
        finish.wardrobe.mark = .blaze
        var profiles = ["Shadow": PetProfile(finish: finish),
                        "Brook": PetProfile(finish: finish),
                        "Oat": PetProfile(finish: finish),
                        "Custom": PetProfile(finish: finish, template: "Shadow", created: Date(timeIntervalSince1970: 99))]
        profiles["Oat"]?.finish.wardrobe.hat = .orange
        profiles["Brook"]?.finish.wardrobe.hat = .fireworks
        profiles["Brook"]?.finish.wardrobe.back = .confetti
        profiles["Custom"]?.finish.equip(.head, from: .cheer)
        XCTAssertTrue(PetProfileArchive.save(profiles, to: store))
        XCTAssertEqual(PetProfileArchive.load(from: store), profiles)
        let classic = PetProfileArchive.classicKey
        for key in [classic, "petProfiles.riverside.v1", "petProfiles.grove.v1",
                    "petProfiles.outfits.v1", "petProfiles.orange.v1"] {
            let data = try XCTUnwrap(store.data(forKey: key), key)
            let old = String(decoding: data, as: UTF8.self)
            for token in ["Fireworks crown", "Sparkler band", "Golden tux", "\"2027\"",
                          "Confetti cape", "\"Firework\"", "\"charm\":5"] {
                XCTAssertFalse(old.contains(token), key + " contained " + token)
            }
        }
        let data = try XCTUnwrap(store.data(forKey: classic))
        var prior = try JSONDecoder().decode([String: PetProfile].self, from: data)
        let old = try XCTUnwrap(prior["Shadow"]?.finish)
        XCTAssertEqual(old.wardrobe.hat, .none)
        XCTAssertEqual(old.wardrobe.clothes, .none)
        XCTAssertEqual(old.wardrobe.back, .none)
        XCTAssertEqual(old.wardrobe.glasses, .none)
        XCTAssertEqual(old.charm, .none)
        XCTAssertNil(old.wardrobe.backTint)
        XCTAssertNil(old.wardrobe.hatTint)
        XCTAssertNil(old.wardrobe.clothTint)
        XCTAssertNil(old.wardrobe.eyeTint)
        prior["Shadow"]?.finish.wardrobe.hat = .crown
        prior["Shadow"]?.finish.wardrobe.back = .angel
        prior["Shadow"]?.finish.charm = .bell
        prior["Custom"]?.created = Date(timeIntervalSince1970: 100)
        store.set(try JSONEncoder().encode(prior), forKey: classic)
        let restored = PetProfileArchive.load(from: store)
        finish.wardrobe.hat = .crown
        finish.wardrobe.hatTint = nil
        finish.wardrobe.back = .angel
        finish.wardrobe.backTint = nil
        finish.charm = .bell
        XCTAssertEqual(restored["Shadow"]?.finish, finish)
        XCTAssertEqual(restored["Custom"], prior["Custom"])
        XCTAssertEqual(restored["Brook"], profiles["Brook"])
        XCTAssertEqual(restored["Oat"], profiles["Oat"])
        XCTAssertTrue(PetProfileArchive.save(["Shadow": PetProfile()], to: store))
        XCTAssertNil(store.data(forKey: "petProfiles.gala.v1"))
    }
}

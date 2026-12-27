import AppKit
import ShadowCore

/// A headless command for artists and agents. Never constructs the desktop
/// controller, touches the user's library or starts the update service.
@MainActor enum PetCheck {
    static func run(_ args: [String]) -> Int32 {
        do {
            if args == ["--pet-guide"] {
                print(PetExchange.guide)
                return 0
            }
            guard args.count >= 2, args[0] == "--check-pet", args.count % 2 == 0 else {
                return usage()
            }
            var movement: PetSpecies?
            var folder: URL?
            for i in stride(from: 2, to: args.count, by: 2) {
                switch args[i] {
                case "--movement" where movement == nil:
                    guard let value = PetSpecies(rawValue: args[i + 1].lowercased()) else { return usage() }
                    movement = value
                case "--out" where folder == nil:
                    folder = URL(fileURLWithPath: args[i + 1], isDirectory: true)
                default: return usage()
                }
            }
            let url = URL(fileURLWithPath: args[1])
            var file = try PetFile.read(url, starting: movement ?? .cat)
            if let movement { file.movement = movement }
            let draft = try file.draft()
            let pet = draft.model
            // All six movement families keep the same named joint count.
            for clip in Clip.allCases {
                for t in [0.0, 0.31, 0.66, 0.99] {
                    var pose = pet.portrait(clip, phase: t, yaw: -0.34, size: 108)
                    guard pose.boneCount == 48,
                        withUnsafeBytes(
                            of: &pose.skin,
                            { bytes in
                                bytes.bindMemory(to: Float.self).prefix(48 * 12).allSatisfy(\.isFinite)
                            })
                    else { throw PetFileError.rig }
                }
            }
            if let folder {
                // Requiring a new folder prevents an accidental overwrite of
                // a model or an existing artist's render directory.
                if FileManager.default.fileExists(atPath: folder.path) {
                    FileHandle.standardError.write(Data("Choose a new output folder.\n".utf8))
                    return 2
                }
                let art = try proof(pet)
                let portable = PetFile(
                    name: draft.profile.nickname, template: file.template, profile: draft.profile,
                    mesh: file.mesh)
                try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
                try portable.write(folder.appendingPathComponent("Pet.shadowpet"))
                try art.write(to: folder.appendingPathComponent("Preview.png"), options: .atomic)
            }
            let info: [String: Any] = [
                "valid": true, "name": draft.profile.nickname, "template": file.template,
                "movement": pet.movement.rawValue, "clips": Clip.allCases.count, "bones": 48,
                "geometry": pet.imported?.fit.mode.rawValue ?? "template",
                "vertices": file.mesh?.vertices.count ?? Int(sc_model_mesh(pet.handle).vertexCount),
                "triangles": (file.mesh?.triangles.count ?? Int(sc_model_mesh(pet.handle).indexCount)) / 3,
            ]
            let data = try JSONSerialization.data(withJSONObject: info, options: [.sortedKeys])
            print(String(decoding: data, as: UTF8.self))
            return 0
        } catch {
            FileHandle.standardError.write(Data((error.localizedDescription + "\n").utf8))
            return 1
        }
    }
    private static func usage() -> Int32 {
        FileHandle.standardError.write(
            Data("Usage: Shadow --check-pet FILE [--movement FAMILY] [--out NEW_FOLDER]\n".utf8))
        return 2
    }
    static func proof(_ pet: CatModel) throws -> Data {
        let side = 312
        guard
            let c = CGContext(
                data: nil, width: side * 4, height: side * 2, bitsPerComponent: 8,
                bytesPerRow: side * 4 * 4,
                space: CGColorSpace(name: CGColorSpace.sRGB)!,
                bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
        else { throw PetFileError.storage }
        let angles: [(Clip, Double, Double)] = [
            (.idle, 0.03, 0), (.idle, 0.08, -0.67), (.idle, 0.1, 1.57), (.idle, 0.31, 2.67),
            (.walk, 0.21, -1.14), (.run, 0.52, 1.2), (.purr, 0.46, -0.36), (.sleep, 0.45, -0.28),
        ]
        c.interpolationQuality = .high
        for (i, entry) in angles.enumerated() {
            let rect = CGRect(x: (i % 4) * side, y: (1 - i / 4) * side, width: side, height: side)
            let rgb = PetFinish.rgb((i + i / 4) % 2 == 0 ? 0xffedc8 : 0xd3defa)
            c.setFillColor(
                CGColor(srgbRed: CGFloat(rgb.x), green: CGFloat(rgb.y), blue: CGFloat(rgb.z), alpha: 1))
            c.fill(rect)
            guard
                let image = StudioPreview.image(
                    pet, clip: entry.0, yaw: entry.2, pixels: side * 2, phase: entry.1)
            else { throw PetFileError.rig }
            c.draw(image, in: rect)
        }
        guard let image = c.makeImage(),
            let data = NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:])
        else { throw PetFileError.storage }
        return data
    }
}

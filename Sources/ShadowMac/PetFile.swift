import Foundation
import ShadowCore

/// Design files are inert UTF-8 JSON recipes. No absolute path, user identifier,
/// timestamps, installed apps, passwords or desktop settings are serialized.
struct PetFile: Codable {
    static let limit = 24 * 1024 * 1024
    static let type = "shadowpet"
    let format: String
    let version: Int
    var name: String
    var template: String
    var movement: PetSpecies?
    var finish: PetFinish?
    var accent: UInt32?
    var motion: PetMotion?
    var greeting: Greeting?
    var fit: ModelFit?
    var mesh: PetMeshSource?
    // Short form for a hand-authored recipe. Exported recipes store these
    // options in finish so a re-import never loses a more detailed choice.
    var coat, eyes, beans: String?
    var animations: [PetAction]?

    init(name: String, template: String, profile: PetProfile = PetProfile(), mesh: PetMeshSource? = nil) {
        self.format = "shadow.pet"
        self.version = profile.finish.creator == nil ? 1 : profile.finish.creator?.expressions == nil ? 2 : 3
        self.name = name
        self.template = template
        self.movement = profile.movement ?? CatModel.family(named: template)
        self.finish = profile.finish == PetFinish() ? nil : profile.finish
        self.accent = profile.accent
        self.motion = profile.motion?.safe
        self.greeting = profile.favorite
        self.animations = profile.animations
        self.mesh = mesh
        self.fit =
            mesh == nil ? nil : profile.fit ?? ModelFit(mode: mesh?.inBindSpace == true ? .named : .auto)
    }

    // Unknown keys are normally safe to ignore. These preview-only fields
    // change the entire body, so importing just the template would be lossy.
    private struct Import: Decodable {
        private enum Root: String, CodingKey { case finish }
        private enum Design: String, CodingKey, CaseIterable { case mascot, anthro }
        let recipe: PetFile

        init(from decoder: Decoder) throws {
            let root = try decoder.container(keyedBy: Root.self)
            if root.contains(.finish), try !root.decodeNil(forKey: .finish) {
                let finish = try root.nestedContainer(keyedBy: Design.self, forKey: .finish)
                for key in Design.allCases where finish.contains(key) {
                    guard try finish.decodeNil(forKey: key) else { throw PetFileError.unsupportedDesign }
                }
            }
            recipe = try PetFile(from: decoder)
        }
    }

    static func decode(_ data: Data) throws -> PetFile {
        try JSONDecoder().decode(Import.self, from: data).recipe
    }

    static func data(from url: URL) throws -> Data {
        guard url.isFileURL else { throw PetFileError.unreadable }
        let info = try url.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey, .fileSizeKey])
        guard info.isRegularFile == true, info.isSymbolicLink != true else { throw PetFileError.unreadable }
        guard let size = info.fileSize, (1...limit).contains(size) else { throw PetFileError.large }
        let f = try FileHandle(forReadingFrom: url)
        defer { try? f.close() }
        guard let data = try f.read(upToCount: limit + 1), data.count == size else {
            throw PetFileError.unreadable
        }
        return data
    }

    static func read(_ url: URL, starting family: PetSpecies, bodyOnly: Bool = false) throws -> PetFile {
        do {
            let data = try Self.data(from: url)
            let source: PetMeshSource
            var actions: [PetAction]?
            switch url.pathExtension.lowercased() {
            case type:
                return try decode(data)
            case "glb":
                if bodyOnly { source = try PetGLB.read(data) }
                else {
                    let contents = try PetGLB.character(data)
                    source = contents.body
                    actions = contents.actions
                }
            case "obj":
                source = try PetOBJ.read(data)
            default: throw PetFileError.format
            }
            let stem = url.deletingPathExtension().lastPathComponent
            // An external mesh only needs a starter rig. Its movement can
            // come from any family, even one with no installed bodies.
            let template = CatModel.files().contains { CatModel.name($0) == family.favorite }
                ? family.favorite : (family == .cat || family == .rabbit ? "Shadow" : "Koda")
            var file = Self(name: stem, template: template, mesh: source)
            file.movement = family
            file.animations = try PetAction.checked(actions)
            return file
        } catch let error as PetFileError { throw error } catch is DecodingError {
            throw PetFileError.profile
        } catch { throw PetFileError.unreadable }
    }

    func write(_ url: URL) throws {
        guard url.isFileURL, url.pathExtension.lowercased() == Self.type else { throw PetFileError.format }
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.sortedKeys, .withoutEscapingSlashes, .prettyPrinted]
        var data = try encoder.encode(self)
        // Dense freehand paths can be dominated by indentation.
        if data.count > Self.limit && version == 3 {
            encoder.outputFormatting = [.sortedKeys, .withoutEscapingSlashes]
            data = try encoder.encode(self)
        }
        guard data.count <= Self.limit else { throw PetFileError.large }
        try data.write(to: url, options: .atomic)
    }

    var supportedRecipe: Bool { version == (finish?.creator == nil ? 1 : finish?.creator?.expressions == nil ? 2 : 3) && (finish?.creator == nil || mesh == nil) }

    func draft(files: [URL] = CatModel.files()) throws -> PetDraft {
        guard format == "shadow.pet" else { throw PetFileError.format }
        guard supportedRecipe else { throw PetFileError.version }
        let assignments = try PetAction.checked(animations)
        if let fit, !fit.valid { throw PetFileError.rig }
        guard let url = files.first(where: { CatModel.name($0) == template }),
            let model = CatModel(url: url),
            accent.map({ $0 <= 0xffffff }) ?? true, (fit == nil) == (mesh == nil),
            name.utf8.count <= PetProfile.nameByteLimit
        else { throw PetFileError.profile }
        var appearance = finish ?? PetFinish()
        if let art=appearance.creator, !art.dabs.isEmpty {
            guard art.fits(model), let surface=sc_paint_make(model.handle,nil,0) else { throw PetFileError.profile }
            defer { sc_paint_free(surface) }
            guard art.dabs.allSatisfy({sc_paint_accepts(surface,$0.hit)==1}) else {throw PetFileError.profile}
        }
        func color(_ hex: String) throws -> UInt32 {
            let value = hex.hasPrefix("#") ? String(hex.dropFirst()) : hex
            guard value.utf8.count == 6, let c = UInt32(value, radix: 16) else {
                throw PetFileError.profile
            }
            return c
        }
        if let coat { appearance.coat = try color(coat) }
        if let eyes { appearance.eyes = try color(eyes) }
        if let beans { appearance.beans = try color(beans) }
        guard appearance.workshop.fits(model), appearance.furColors.valid, appearance.lookKey == nil || appearance.look?.base == template,
            appearance.validSet(for: model.family),
            mesh == nil || appearance == PetFinish()
        else { throw PetFileError.profile }
        let w = appearance.wardrobe
        let inks: [UInt32?] = [
            appearance.coat, appearance.eyes, appearance.otherEye, appearance.beans,
            appearance.fabric, appearance.tipColor, appearance.glintColor, w.hatTint, w.clothTint,
            w.markTint, w.eyeTint, w.backTint,
        ]
        guard inks.compactMap({ $0 }).allSatisfy({ $0 <= 0xffffff }) else { throw PetFileError.profile }
        var profile = PetProfile(
            nickname: name, finish: appearance, accent: accent, motion: motion, template: template)
        profile.favorite = greeting
        profile.animations = assignments
        profile.fit = fit
        profile.movement = movement == model.family ? nil : movement
        profile = profile.clean(for: "")
        if profile.nickname.isEmpty { profile.nickname = template }
        let chosen = try model.customized(profile, source: mesh)
        return PetDraft(model: chosen, profile: profile)
    }
}

struct PetDraft: Identifiable {
    let id = UUID()
    let model: CatModel
    let profile: PetProfile
    enum Origin { case file, copy, clips }
    var origin: Origin = .file
}

/// Keep large mesh bytes out of preferences. Filenames are generated by Shadow
/// and can never be supplied by an imported file. Originals are never modified.
struct PetLibrary {
    let directory: URL
    init(_ folder: URL? = nil) {
        let support = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first
        directory =
            folder
            ?? (support ?? FileManager.default.homeDirectoryForCurrentUser)
            .appendingPathComponent("Shadow", isDirectory: true).appendingPathComponent(
                "Models", isDirectory: true)
    }
    func file(_ id: String) throws -> URL {
        guard id.hasPrefix("custom-"), let uuid = UUID(uuidString: String(id.dropFirst(7))) else {
            throw PetFileError.profile
        }
        return directory.appendingPathComponent(uuid.uuidString).appendingPathExtension("mesh")
    }
    func store(_ source: PetMeshSource, for id: String) throws {
        let url = try file(id)
        let data = try JSONEncoder().encode(source)
        guard data.count <= PetFile.limit else { throw PetFileError.large }
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        try data.write(to: url, options: .atomic)
    }
    func read(_ id: String) throws -> PetMeshSource {
        do { return try JSONDecoder().decode(PetMeshSource.self, from: PetFile.data(from: file(id))) } catch
        { throw PetFileError.missing }
    }
    func remove(_ id: String) {
        guard let url = try? file(id) else { return }
        try? FileManager.default.removeItem(at: url)
    }
}

extension CatModel {
    /// Motion uses its own strongly held, read-only actor. The shared bind
    /// matrices keep the visible template, physical head and paw pivots intact.
    var motionHandle: OpaquePointer { actor?.handle ?? handle }
    var movement: PetSpecies { actor?.family ?? family }
    var allowsCostumes: Bool { imported == nil && movement == family }

    func customized(_ profile: PetProfile, source: PetMeshSource? = nil) throws -> CatModel {
        let rules = profile.movement ?? family
        let mesh: PetMesh?
        if let fit = profile.fit {
            if let imported, fit == imported.fit, source == nil || source === imported.source {
                mesh = imported
            } else if let data = source ?? imported?.source {
                mesh = try data.bind(to: self, fit: fit)
            } else {
                throw PetFileError.missing
            }
        } else {
            mesh = nil
        }
        let links = mesh?.tailJoints ?? sc_tail_joints(handle)
        var engine: CatModel?
        if rules == family && links == sc_tail_joints(handle) {
            engine = nil
        } else if let actor, actor.family == rules && sc_tail_joints(actor.handle) == links {
            engine = actor.motionSource ?? actor
        } else {
            guard let url = rules == family ? self.url : PetSupply.shared.movement(rules),
                let chosen = CatModel(url: url, followingTail: links), chosen.family == rules
            else { throw PetFileError.profile }
            engine = chosen
        }
        if let actions = profile.assignedActions {
            let source = engine ?? bareBody
            if let actor, actor.motionSource === source, actor.keyedActions == actions {
                engine = actor
            } else {
                engine = try CatModel(animating: source, actions: actions)
            }
        }
        if actor === engine && mesh === imported { return wearing(profile.finish) }
        let base = CatModel(self, finish: PetFinish(), trim: nil, actor: engine, imported: mesh)
        return base.wearing(profile.finish)
    }
}

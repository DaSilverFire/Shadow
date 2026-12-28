import AppKit
import SwiftUI
import UniformTypeIdentifiers

/// These commands operate only on a file chosen or dropped by the user.
/// An import opens a new draft. Saving is always a separate action.
@MainActor enum PetExchange {
    static let extensions = [PetFile.type, "glb", "obj"]
    static func choose(_ prefs: Preferences) {
        guard !prefs.importing else { return }
        let panel = NSOpenPanel()
        panel.title = "Import a pet"
        panel.message = "Choose a Shadow pet or a 3D model in GLB or OBJ format."
        panel.prompt = "Preview"
        panel.canChooseDirectories = false
        panel.allowsMultipleSelection = false
        panel.allowedContentTypes = extensions.compactMap { UTType(filenameExtension: $0) }
        present(panel) { url in load(url, into: prefs) }
    }

    static func load(_ url: URL, into prefs: Preferences) {
        guard !prefs.importing else { return }
        prefs.importing = true
        let group = prefs.family
        let files = CatModel.files()
        Task {
            defer { prefs.importing = false }
            do {
                let draft = try await Task.detached(priority: .userInitiated) {
                    let scoped = url.startAccessingSecurityScopedResource()
                    defer { if scoped { url.stopAccessingSecurityScopedResource() } }
                    let file = try PetFile.read(url, starting: group)
                    return try file.draft(files: files)
                }.value
                prefs.preview(draft)
            } catch {
                prefs.openEditor?()
                prefs.fileIssue = error.localizedDescription
            }
        }
    }

    static func drop(_ items: [NSItemProvider], into prefs: Preferences) -> Bool {
        guard items.count == 1, let item = items.first, !prefs.importing else { return false }
        let receive: @MainActor @Sendable (URL?) -> Void = { [weak prefs] url in
            guard let prefs else { return }
            if let url, url.isFileURL {
                load(url, into: prefs)
            } else {
                prefs.fileIssue = PetFileError.format.localizedDescription
            }
        }
        item.loadDataRepresentation(forTypeIdentifier: UTType.fileURL.identifier) { bytes, _ in
            let url = bytes.flatMap { URL(dataRepresentation: $0, relativeTo: nil) }
            DispatchQueue.main.async { receive(url) }
        }
        return true
    }

    static func suggestedFilename(_ name: String) -> String {
        let stem = PetProfile.cleanName(name).components(separatedBy: CharacterSet(charactersIn: "/:\\"))
            .joined(separator: "-").trimmingCharacters(in: CharacterSet(charactersIn: ". "))
        let suffix = "." + PetFile.type
        let safe = PetProfile.limited(stem, bytes: 255 - suffix.utf8.count)
        return (safe.isEmpty ? "Pet" : safe) + suffix
    }

    static func save(_ pet: CatModel, name: String, profile: PetProfile, prefs: Preferences) {
        let panel = NSSavePanel()
        panel.title = "Export a pet"
        panel.prompt = "Export"
        panel.message = "Share this pet’s look and motion. Your desktop settings stay on this Mac."
        panel.canCreateDirectories = true
        if let type = UTType(filenameExtension: PetFile.type) { panel.allowedContentTypes = [type] }
        panel.nameFieldStringValue = suggestedFilename(name)
        let file = PetFile(
            name: name, template: CatModel.name(pet.url), profile: profile, mesh: pet.imported?.source)
        present(panel) { url in
            Task {
                do { try await Task.detached(priority: .userInitiated) { try file.write(url) }.value } catch
                {
                    prefs.openEditor?()
                    prefs.fileIssue = error.localizedDescription
                }
            }
        }
    }

    private static func present(_ panel: NSSavePanel, _ picked: @escaping (URL) -> Void) {
        let finish: (NSApplication.ModalResponse) -> Void = { response in
            guard response == .OK, let url = panel.url else { return }
            picked(url)
        }
        if let window = NSApp.keyWindow, window.isVisible, !(window is NSPanel), window.attachedSheet == nil
        {
            panel.beginSheetModal(for: window, completionHandler: finish)
        } else {
            NSApp.activate(ignoringOtherApps: true)
            panel.begin(completionHandler: finish)
        }
    }

    static var guide: String {
        let templates = PetSpecies.allCases.map { family in
            let names = CatModel.files().map(CatModel.name).filter { CatModel.family(named: $0) == family }
            return "- \(family.rawValue) — " + names.joined(separator: ", ")
        }
        let pieces = PetMeme.allCases.map { style in
            let slots = style.pieces.map { part in
                "\(part.rawValue) (\(part.name(in: style)!))"
            }
            return "- \(style.family.rawValue) / \(style.rawValue) — \(style.title) — " + slots.joined(separator: ", ")
        }
        return """
            Make an original Shadow companion. Return one local .shadowpet file as UTF-8 JSON.
            Start with this working example and change the name, template, movement and colors.
            {"format":"shadow.pet","version":1,"name":"Fig","template":"Clover","movement":"fox","coat":"C78449","eyes":"4B795E","beans":"EEAA99"}

            The template is the visible pet. Choose an exact name. Movement can use any of these lower-case family names.
            \(templates.joined(separator:"\n"))

            Use at most 18 characters for the name. Colors are optional six-digit RGB. For a custom pace, add "motion" with all four numbers, e.g. {"speed":1.05,"sensitivity":1.2,"delay":15,"napAfter":60}. Both times are seconds from the last pointer motion.

            In 0.4.2 or later, mix set pieces on a built-in body. Example with a Clap Club bow and a Bongo Beat jacket
            {"format":"shadow.pet","version":1,"name":"Pep","template":"Shadow","movement":"cat","finish":{"wear":0,"pattern":1,"charm":0,"fabric":15222864,"setPieces":{"head":"cheer","clothes":"bongo"}}}
            Use only listed slots with their lowercase set keys, one item per slot, from the template's own family. Omit empty slots. Do not combine setPieces with the legacy full-set field memeKey. All pieces of one set must match to unlock its reaction. For Happy Claps use cheer for both head and clothes. A different movement family suspends set items. Free Roam acts are independent.
            \(pieces.joined(separator:"\n"))

            For detailed clothing, modify a file exported by Shadow. Keep the finish and any mesh intact. For a new 3D body use a self-contained GLB 2.0 or vertex-colored OBJ, in a standing pose facing +Z with +Y up. Use simple opaque triangles, at most 160,000 vertices, 240,000 triangles and 24 MB. No external textures, scripts, links or compressed mesh extensions. Automatic fitting works best for four-legged models. When using the Shadow skeleton, keep its bind coordinates and joint names.
            Verify with the installed app's Contents/MacOS/Shadow --check-pet FILE --out NEW_FOLDER. Check its exit status and review Preview.png. It also creates Pet.shadowpet. Inspect every angle, then try walking, running, reacting and sleeping. Open Pets → Import, preview and press Create. No application edits or network access are needed.
            """
    }
}

struct FileDropArea: ViewModifier {
    @ObservedObject var prefs: Preferences
    @State private var over = false
    @Environment(\.look) private var look
    func body(content: Content) -> some View {
        content
            .onDrop(of: [UTType.fileURL], isTargeted: $over) { PetExchange.drop($0, into: prefs) }
            .overlay {
                if over || prefs.importing {
                    ZStack {
                        RoundedRectangle(cornerRadius: 24).fill(look.page.opacity(0.96))
                        RoundedRectangle(cornerRadius: 24).strokeBorder(
                            look.ink.opacity(0.46),
                            style: StrokeStyle(lineWidth: 2, dash: [7, 6]))
                        VStack(spacing: 10) {
                            if prefs.importing {
                                ProgressView().controlSize(.large)
                            } else {
                                Image(systemName: "tray.and.arrow.down").font(
                                    .system(size: 35, weight: .bold))
                            }
                            Text(prefs.importing ? "Preparing your pet…" : "Drop a pet to preview")
                                .font(.round(23, .heavy))
                            Text("Shadow pet, GLB or OBJ").font(.round(15))
                        }.foregroundStyle(look.ink)
                    }.padding(14).allowsHitTesting(false)
                }
            }
            .alert(
                "Pet file",
                isPresented: Binding(
                    get: { prefs.fileIssue != nil }, set: { if !$0 { prefs.fileIssue = nil } })
            ) {
                Button("OK") { prefs.fileIssue = nil }
            } message: {
                Text(prefs.fileIssue ?? "")
            }
    }
}

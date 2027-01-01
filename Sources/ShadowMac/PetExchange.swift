import AppKit
import SwiftUI
import UniformTypeIdentifiers

/// These commands operate only on a file chosen or dropped by the user.
/// An import opens a new draft. Saving is always a separate action.
@MainActor enum PetExchange {
    static let extensions = [PetFile.type, "glb", "obj", "shadowpack"]
    static func choose(_ prefs: Preferences, bodyOnly: Bool = false) {
        guard !prefs.importing else { return }
        let panel = NSOpenPanel()
        panel.title = bodyOnly ? "Import geometry only" : "Import a pet"
        panel.message = bodyOnly ? "Use a model’s shape and Shadow’s movements." : "Choose a Shadow pet, GLB, OBJ or offline collection."
        panel.prompt = "Preview"
        panel.canChooseDirectories = false
        panel.allowsMultipleSelection = false
        panel.allowedContentTypes = (bodyOnly ? ["glb","obj"] : extensions).compactMap { UTType(filenameExtension: $0) }
        present(panel) { url in load(url, into: prefs, bodyOnly:bodyOnly) }
    }

    static func load(_ url: URL, into prefs: Preferences, bodyOnly:Bool = false) {
        guard !prefs.importing else { return }
        if url.pathExtension.lowercased()=="shadowpack" {
            do { try prefs.downloads.choosePack(url); prefs.browse() }
            catch {prefs.fileIssue=error.localizedDescription}
            return
        }
        prefs.importing = true
        let group = prefs.family
        let files = prefs.downloads.supply.files()
        Task {
            defer { prefs.importing = false }
            do {
                let input = try await Task.detached(priority: .userInitiated) { () throws -> (PetFile?,[PetAction]?) in
                    let scoped = url.startAccessingSecurityScopedResource()
                    defer { if scoped { url.stopAccessingSecurityScopedResource() } }
                    do { return (try PetFile.read(url, starting:group, bodyOnly:bodyOnly),nil) }
                    catch PetFileError.empty where !bodyOnly && url.pathExtension.lowercased() == "glb" {
                        return (nil,try PetAction.readClips(url))
                    }
                }.value
                guard let file = input.0 else {
                    if let clips = input.1 { try prefs.duplicate(clips:clips) }
                    return
                }
                if file.format=="shadow.pet",file.supportedRecipe,
                   !prefs.downloads.installed.contains(file.template),
                   let item=prefs.downloads.supply.entries.first(where:{$0.name==file.template}) {
                    prefs.browse(item.family,pending:file)
                    return
                }
                let draft=try await Task.detached(priority:.userInitiated){try file.draft(files:files)}.value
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

    static func present(_ panel: NSSavePanel, _ picked: @escaping (URL) -> Void) {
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
            let shelf = PetSupply.shared
            let names = shelf.entries.filter { $0.family == family }.map { item in
                item.name + (shelf.file(item.name) == nil ? " (download)" : "")
            }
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
            {"format":"shadow.pet","version":1,"name":"Fig","template":"Shadow","movement":"fox","coat":"C78449","eyes":"4B795E","beans":"EEAA99"}

            The template is the visible pet. Choose an exact name. Movement can use any of these lower-case family names.
            \(templates.joined(separator:"\n"))

            Omit the (download) annotation from the template name. Choosing one of those bodies requires getting it from Pets first. All movement families work offline. A recipe can include a few custom actions. The remaining ones use built-in movement.
            {"format":"shadow.pet","version":1,"name":"Pip","template":"Shadow","animations":[{"name":"Head tilt","slot":"idle","frames":[{"at":0,"values":{}},{"at":0.38,"values":{"tilt":0.45,"earL":0.7}},{"at":1,"values":{}}]}]}
            Shadow uses normalized local time from 0 through 1 and additive controls in -1…1. Use 2–181 strictly ordered poses including both endpoints. Use matching endpoints for a loop. Optional curve is smooth, linear or hold. Optional strength is 0…1 per action. Use one action per slot, or omit slot to leave a take in the editor. Limits are 64 takes and 4,096 poses total.
            Slots — \(Clip.allCases.map(\.actionID).joined(separator:", "))
            Controls — \(PoseLane.allCases.map(\.rawValue).joined(separator:", "))
            For a clip-only GLB, target named joints such as Head, Ear.L, Hand.L, Tail.01 and Root. Use local rotations, translations and supported scales with LINEAR, STEP or CUBICSPLINE samplers. Motion is retargeted to the selected action. Run --check-clips FILE --out NEW_FOLDER to inspect the first assigned take in Motion.png.

            Use at most 18 characters for the name. Colors are optional six-digit RGB. For a custom pace, add "motion" with all four numbers, e.g. {"speed":1.05,"sensitivity":1.2,"delay":15,"napAfter":60}. Both times are seconds from the last pointer motion.

            Optional finish.groom integers are head (0 original, 1 apple, 2 wedge, 3 square, 4 heart), tail (0 original, 1 fan, 2 taper, 3 paddle, 4 pom), pattern (0 original, 1 tiger, 2 rosettes, 3 saddle, 4 dapple, 5 tuxedo, 6 marble), fluff (0–100) and pigment (0–16777215). Omit pigment to have Shadow choose a contrasting color.
            Optional finish.proportions accepts signed integers from -100 through 100 for build, chest, belly, hips, legs, paws, head, ears and tail. Optional finish.regions uses integer RGB for light, dark, head, muzzle, nose, ears, innerEars, chest, belly, back, frontLegs, backLegs, frontPaws, backPaws and tail.

            Gala pieces require Shadow 0.7.1 or later. Use hat "Fireworks crown" or "Sparkler band", clothes "Golden tux", spectacles "2027" or pack "Confetti cape" or "Firework". Wear 1 and charm 5 select the Midnight clock necklace.
            {"format":"shadow.pet","version":1,"name":"Gala","template":"Shadow","finish":{"wear":1,"pattern":1,"charm":5,"fabric":8202317,"additions":{"hat":"Sparkler band","clothes":"Golden tux","spectacles":"2027","pack":"Confetti cape","ears":"Original","tail":"Original","face":"Original","mark":"Original"}}}

            In 0.4.2 or later, mix set pieces on a built-in body. Example with a Clap Club bow and a Bongo Beat jacket
            {"format":"shadow.pet","version":1,"name":"Pep","template":"Shadow","movement":"cat","finish":{"wear":0,"pattern":1,"charm":0,"fabric":15222864,"setPieces":{"head":"cheer","clothes":"bongo"}}}
            Use only listed slots with their lowercase set keys, one item per slot, from the template's own family. Omit empty slots. Do not combine setPieces with the legacy full-set field memeKey. All pieces of one set must match to unlock its reaction. For Happy Claps use cheer for both head and clothes. A different movement family suspends set items. Free Roam acts are independent.
            \(pieces.joined(separator:"\n"))

            Use version 4 for finish.creator.detail, including separate eye and ear shapes, pupils, brows, lashes, fur, tufts, hair, bounce and up to 32 accessory decals. Start from Nova, Bramley, Juliet or Maple tea in Art/Creator/Details. See the README there for fields and ranges. Omit neutral fields and empty decal arrays. Keep black swatches as 0.
            On 0.5.2 template pets use version 2 for finish.creator. Use version 3 when finish.creator.expressions is present. Start from the editable Solstice, Truffle or Sorbet example. Set each of eyes, nose and mouth to 0 for the original, 1 through 3 for a mesh or -1 for a drawing. In the matching eyeFrames, noseFrames or mouthFrames array include at least one rest frame with track -1. Missing actions animate from rest. Keep saved frames when switching styles. Inspect all eight angles after export.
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
                            Text("Shadow pet, GLB, OBJ or offline pack").font(.round(15))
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

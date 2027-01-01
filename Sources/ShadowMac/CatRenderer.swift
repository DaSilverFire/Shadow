import AppKit
import IOSurface
import Metal
import ShadowCore
import simd

/// The file packer also compiles this renderer on its own. Colors are sRGB
/// triples packed as 0xRRGGBB. Absent overrides retain the authored materials.
struct PetFinish: Equatable, Codable {
    enum Wear: UInt32, Codable, CaseIterable { case none, collar, bandana, bow, scarf }
    enum Pattern: UInt32, Codable, CaseIterable { case plain, edge, dots, plaid, chevron }
    enum Charm: UInt32, Codable, CaseIterable { case disc, heart, star, none, bell, clock }
    enum Hat: String, Codable, CaseIterable {
        case none = "None", beanie = "Beanie", cap = "Cap", crown = "Crown", top = "Top hat", sprout = "Sprout"
        case beret = "Beret", wizard = "Wizard", mushroom = "Mushroom", daisy = "Daisy", frog = "Frog", chef = "Chef"
        case cowboy = "Cowboy", party = "Party", propeller = "Propeller", pirate = "Pirate", berry = "Strawberry", sailor = "Sailor cap"
        case duck = "Duckling", hearts = "Hearts", halo = "Halo", saucer = "UFO", night = "Nightcap", ribbon = "Ribbon"
        case santa = "Santa hat", deer = "Antlers", elf = "Elf hat", frost = "Snow hat", cookie = "Cookie", pine = "Fir tree"
        case teacup = "Teacup", post = "Post cap", vinyl = "Vinyl", tulip = "Tulip", planet = "Planet", trail = "Trail hat", orange = "Orange"
        case fireworks = "Fireworks crown", sparkler = "Sparkler band"
        var color: UInt32 {
            switch self {
            case .beanie: return 0xd84255
            case .cap: return 0x347ccc
            case .crown: return 0xffbd34
            case .top: return 0x38345a
            case .sprout: return 0x5cba47
            case .beret: return 0xcd344e
            case .wizard: return 0x6741be
            case .mushroom: return 0xf03839
            case .daisy: return 0xfff4dd
            case .frog: return 0x75c84f
            case .chef: return 0xfff7e4
            case .cowboy: return 0xc27b3f
            case .party: return 0x25baca
            case .propeller: return 0xffb025
            case .pirate: return 0x363252
            case .berry: return 0xf64363
            case .sailor: return 0xf4f3e2
            case .duck: return 0xffd03f
            case .hearts: return 0xff406a
            case .halo: return 0xffd33e
            case .saucer: return 0x709bdb
            case .night: return 0x796bd5
            case .ribbon: return 0xf5417c
            case .santa: return 0xe12939
            case .deer: return 0x995832
            case .elf: return 0x169565
            case .frost: return 0x333353
            case .cookie: return 0xcf7639
            case .pine: return 0x139258
            case .teacup: return 0x4cbaba
            case .post: return 0x3860a9
            case .vinyl: return 0xef4778
            case .tulip: return 0xf45565
            case .planet: return 0x8961db
            case .trail: return 0xb97446
            case .orange: return 0xff901e
            case .fireworks: return 0xffbc35
            case .sparkler: return 0x5663db
            case .none: return 0
            }
        }
    }
    enum Clothes: String, Codable, CaseIterable {
        case none = "None", knit = "Sweater", varsity = "Varsity", overalls = "Overalls", sailor = "Sailor", rain = "Raincoat"
        case tux = "Tuxedo", bee = "Bumblebee", stars = "Pajamas", argyle = "Argyle", explorer = "Explorer", check = "Gingham"
        case claus = "Santa coat", nordic = "Snowflakes", elf = "Elf tunic", snow = "Snow coat", icing = "Icing", tinsel = "Tinsel"
        case cafe = "Cafe apron", courier = "Courier", spectrum = "Equalizer", meadow = "Meadow", comet = "Comet", quilt = "Puffer"
        case gala = "Golden tux"
        var color: UInt32 {
            switch self {
            case .knit: return 0xd44451
            case .varsity: return 0x328568
            case .overalls: return 0x346bb5
            case .sailor: return 0x284e94
            case .rain: return 0xffbd29
            case .tux: return 0x353046
            case .bee: return 0xffb824
            case .stars: return 0x8672d5
            case .argyle: return 0x569179
            case .explorer: return 0xb48a4e
            case .check: return 0xe9495e
            case .claus: return 0xd8203a
            case .nordic: return 0xb4213b
            case .elf: return 0x178151
            case .snow: return 0xebf7ff
            case .icing: return 0xbd692e
            case .tinsel: return 0x097048
            case .cafe: return 0x269493
            case .courier: return 0x3e68b4
            case .spectrum: return 0x363056
            case .meadow: return 0x15826c
            case .comet: return 0x5840a6
            case .quilt: return 0xe76733
            case .gala: return 0xffb838
            case .none: return 0
            }
        }
    }
    enum Eyewear: String, Codable, CaseIterable {
        case none = "None", round = "Round", shades = "Shades", love = "Heart eyes", scholar = "Bookworm"
        case flower = "Daisies", aviator = "Pilot", star = "Superstar", cat = "Cat eye", monocle = "Monocle"
        case arcade = "Arcade", goggles = "Goggles"
        case rudolf = "Red nose", candy = "Peppermint", holly = "Holly", ice = "Frost"
        case lights = "Lights", snowball = "Snowballs"
        case sugar = "Sugar rings", wings = "Wing tips", remix = "Remix", vine = "Vines", astral = "Starlight", peak = "Alpine"
        case year = "2027"
        var color: UInt32 {
            switch self {
            case .none: return 0
            case .round, .monocle: return 0xffbd42
            case .shades: return 0x433c69
            case .love: return 0xff4678
            case .scholar: return 0xa76640
            case .flower: return 0xfff5c7
            case .aviator: return 0xf19a37
            case .star: return 0xffca23
            case .cat: return 0x2ebbbb
            case .arcade: return 0x282843
            case .goggles: return 0xfb612c
            case .rudolf: return 0xf22232
            case .candy: return 0xf1243e
            case .holly: return 0x0c7d4c
            case .ice: return 0x81dffb
            case .lights: return 0x29604c
            case .snowball: return 0x6495d3
            case .sugar: return 0xc26d43
            case .wings: return 0x2853a2
            case .remix: return 0xff3978
            case .vine: return 0x317350
            case .astral: return 0x7b54cb
            case .peak: return 0x264957
            case .year: return 0xffc336
            }
        }
    }
    enum Back: String, Codable, CaseIterable {
        case none = "None", pack = "Backpack", angel = "Angel", butterfly = "Butterfly", bat = "Bat wings"
        case windup = "Wind-up", ladybug = "Ladybug", dino = "Dinosaur", rocket = "Jetpack", bear = "Teddy"
        case bee = "Bee wings", gift = "Present"
        case sack = "Toy sack", sleigh = "Sleigh", snow = "Snow pal", canes = "Candy canes"
        case wreath = "Wreath", stocking = "Stocking"
        case teapot = "Teapot", mail = "Mailbag", stereo = "Stereo", bouquet = "Bouquet", scope = "Telescope", bedroll = "Bedroll"
        case confetti = "Confetti cape", firework = "Firework"
        var color: UInt32 {
            switch self {
            case .none: return 0
            case .pack: return 0xe34143
            case .angel: return 0xfff5de
            case .butterfly: return 0xdb68cd
            case .bat: return 0x554488
            case .windup: return 0xffb52a
            case .ladybug: return 0xf04348
            case .dino: return 0x359870
            case .rocket: return 0x5699f1
            case .bear: return 0xcf884c
            case .bee: return 0x94def3
            case .gift: return 0xe43d50
            case .sack: return 0xb81632
            case .sleigh: return 0xc33236
            case .snow: return 0xecfaff
            case .canes: return 0xe62b3c
            case .wreath: return 0x159659
            case .stocking: return 0xe63040
            case .teapot: return 0x55babb
            case .mail: return 0xbb633a
            case .stereo: return 0x4969d7
            case .bouquet: return 0xffaa56
            case .scope: return 0x6352be
            case .bedroll: return 0x35795a
            case .confetti: return 0x753bc7
            case .firework: return 0xf04460
            }
        }
    }
    enum Ears: String, Codable, CaseIterable { case natural = "Original", short = "Short", tall = "Tall", tilted = "Tilted" }
    enum Tail: String, Codable, CaseIterable { case natural = "Original", slim = "Slim", plume = "Plume", brush = "Brush" }
    enum Face: String, Codable, CaseIterable { case natural = "Original", round = "Round", narrow = "Narrow" }
    enum Mark: String, Codable, CaseIterable { case natural = "Original", socks = "Socks", blaze = "Blaze", spots = "Spots" }
    struct Wardrobe: Equatable, Codable {
        var hat = Hat.none
        var clothes = Clothes.none
        var hatTint: UInt32?
        var clothTint: UInt32?
        var ears = Ears.natural
        var tail = Tail.natural
        var face = Face.natural
        var mark = Mark.natural
        var markTint: UInt32?
        // Optional fields decode older designs without migrating the profile store.
        private(set) var spectacles: Eyewear?
        private(set) var pack: Back?
        var eyeTint: UInt32?
        var backTint: UInt32?
        var glasses: Eyewear {
            get { spectacles ?? .none }
            set { spectacles = newValue == .none ? nil : newValue }
        }
        var back: Back {
            get { pack ?? .none }
            set { pack = newValue == .none ? nil : newValue }
        }
        var isPlain: Bool {
            hat == .none && clothes == .none && glasses == .none && back == .none
                && ears == .natural && tail == .natural && face == .natural && mark == .natural
        }
    }
    // Both optional recipe groups are absent on all earlier pets.
    var regions: FurColors?
    var proportions: BodyShape?
    var groom: GroomStyle?
    var creator: CreatorStyle?
    var lookKey: String?
    var memeKey: String?
    var setPieces: [String: String]?
    var keepMemeCoat: Bool?
    var useRegularReaction: Bool?
    var coat: UInt32?
    var eyes: UInt32?
    var otherEye: UInt32?
    var beans: UInt32?
    var wear = Wear.none
    var pattern = Pattern.edge
    var charm = Charm.disc
    var fabric: UInt32 = 0xe84850
    // Keep older saved looks readable. A new pet only needs the options it uses.
    var additions: Wardrobe?
    enum TailInk: String, CaseIterable, Codable {
        case natural = "Original", tip = "Tip", rings = "Rings", fade = "Fade"
    }
    enum Glint: String, CaseIterable, Codable {
        case natural = "Original", sparkle = "Shine", star = "Star", heart = "Heart"
    }
    var paintedTail: TailInk?
    var eyeLight: Glint?
    var tipColor: UInt32?
    var glintColor: UInt32?
    var tip: TailInk {
        get { paintedTail ?? .natural }
        set { paintedTail = newValue == .natural ? nil:newValue }
    }
    var glint: Glint {
        get { eyeLight ?? .natural }
        set { eyeLight = newValue == .natural ? nil:newValue }
    }
    var wardrobe: Wardrobe {
        get { additions ?? Wardrobe() }
        set { additions = newValue == Wardrobe() ? nil : newValue }
    }

    static func rgb(_ value: UInt32) -> SIMD3<Float> {
        SIMD3(Float((value >> 16) & 255), Float((value >> 8) & 255), Float(value & 255)) / 255
    }
    var isPlain: Bool {
        creator == nil && regions == nil && proportions == nil && groom == nil && lookKey == nil && memeKey == nil && setPieces == nil && coat == nil && eyes == nil && otherEye == nil && beans == nil && wear == .none && wardrobe.isPlain
            && tip == .natural && glint == .natural
    }
}

/// All wearable pieces share the pet's skeleton and one draw call.
struct PetTrim {
    var vertices: [SCVertex] = []
    var indices: [UInt32] = []
}

/// One cat, ready to be posed and drawn. Everything about him is in his file, so
/// another cat is another file and nothing else.
final class CatModel {
    let handle: OpaquePointer
    let name: String
    let url: URL
    let finish: PetFinish
    let trim: PetTrim?
    let actor: CatModel?
    let imported: PetMesh?
    private let original: CatModel?
    private(set) var motionSource: CatModel?
    private(set) var keyedActions: [PetAction]?
    var bareBody: CatModel { original ?? self }
    private lazy var meshID = String(format:"%016llx",sc_paint_topology(handle))
    var paintID: String { bareBody.meshID }

    /// The core borrows immutable track and mesh bytes from one owner.
    /// A new drag on a slider never retains a chain of previous edits.
    init(animating base: CatModel, actions: [PetAction]) throws {
        let source = base.motionSource ?? base.bareBody
        let keys = try PetAction.native(actions)
        guard let h = keys.withUnsafeBufferPointer({ sc_motion_actor(source.handle, $0.baseAddress, Int32($0.count)) })
        else { throw PetFileError.animation }
        original = nil
        motionSource = source
        actor = nil
        imported = nil
        trim = nil
        finish = PetFinish()
        handle = h
        name = source.name
        url = source.url
        keyedActions = actions
    }

    /// Keep one owner of the file and the engine pointer, including when
    /// comparing an edited pet to its original in the same window.
    init(_ model: CatModel, finish: PetFinish, trim: PetTrim?, actor: CatModel?, imported: PetMesh?) {
        original = model.original ?? model
        self.actor = actor
        self.imported = imported
        handle = model.handle
        name = model.name
        url = model.url
        self.finish = finish
        self.trim = trim
    }

    init?(url: URL, followingTail: Int32? = nil) {
        let loaded = PetSupply.shared.open(url,links:followingTail)
        guard let model = loaded else { return nil }
        original = nil
        actor = nil
        imported = nil
        finish = PetFinish()
        trim = nil
        handle = model
        self.url = url
        name = String(cString: sc_model_mesh(model).name)
    }
    deinit {
        if original == nil { sc_model_close(handle) }
    }

    static let riversideDogs = [
        "Pretzel": "Long-haired dachshund", "Schnitzel": "Wire-haired dachshund",
        "Flynn": "Whippet", "Onyx": "Doberman", "Skye": "Australian shepherd", "Kodiak": "Newfoundland",
    ]
    static let dogs = [
        "Biscuit": "Corgi", "Bruno": "Pit bull", "Frankie": "Dachshund",
        "Koda": "Husky", "Pepper": "Spotted puppy", "Sunny": "Golden retriever",
        "Yuzu": "Shiba Inu", "Ranger": "German shepherd", "Fifi": "Poodle",
        "Bean": "Pug", "Dash": "Dalmatian",
    ].merging(riversideDogs) { a, _ in a }
    static let breeds = dogs.merging([
        "Atlas": "Maine Coon", "Chai": "Bengal", "Dumpling": "Scottish Fold", "Miso": "Ragdoll",
        "Domino": "Tuxedo", "Latte": "Siamese", "Mango": "Orange tabby", "Mochi": "White longhair",
        "Pebble": "Blue shorthair", "Poppy": "Calico",
    ]) { original, _ in original }.merging(foxes) { a, _ in a }.merging(rabbits) { a, _ in a }
        .merging(redPandas) { a, _ in a }.merging(raccoons) { a, _ in a }
        .merging(otters) { a, _ in a }.merging(ferrets) { a, _ in a }
        .merging(grove.mapValues { $0.breed }) { a, _ in a }
    // Read just the species flag once per bundled file. The picker, toys and
    // settings should agree with the rig even if a new file has an unknown name.
    private static let species: [String: Bool] = {
        var pets: [String: Bool] = [:]
        for url in bundledFiles(.main) {
            let flag = sc_model_file_is_dog(url.path)
            if flag >= 0 { pets[name(url)] = flag != 0 }
        }
        return pets
    }()
    static func isDog(named id: String) -> Bool {
        species[id] ?? grove[id]?.family.canine ?? (dogs[id] != nil || foxes[id] != nil || redPandas[id] != nil || raccoons[id] != nil
            || otters[id] != nil || ferrets[id] != nil)
    }
    var isDog: Bool { sc_model_is_dog(handle) != 0 }
    func label(_ clip: Clip) -> String {
        String(cString: sc_model_clip(motionHandle, clip.rawValue).title).replacingOccurrences(of: " his ", with: " ")
    }
    /// Short and folded ears leave more space above the eyes in the round menu crop.
    var faceCenter: Double {
        switch name {
        case "Frankie", "Pretzel", "Schnitzel": return 0.482
        case "Nibbles", "Sesame", "Boba", "Crumble", "Fudge", "Wisp",
             "Marsh", "Dusk", "Reed", "Ripple", "Taffy", "Smudge": return 0.51
        case "Honey", "Berry", "Bjorn", "Stripe", "Petal", "Mallow", "Copper": return 0.56
        case "Brook", "Kelp", "Skipper", "Noodle", "Pearl", "Churro": return 0.512
        case "Onyx", "Skye", "Flynn", "Kodiak": return 0.543
        case "Sunny", "Pepper", "Dumpling", "Maple", "Dash": return 0.526
        case "Bruno", "Bean": return 0.553
        case "Fifi": return 0.61
        case "Bandit", "Nutmeg", "Ash": return 0.555
        case "Jun", "Saffron", "Cedar": return 0.593
        default: return 0.64
        }
    }

    /// Every pet that came with the app, by name, and Shadow before all others.
    static func files(in bundle: Bundle = .main) -> [URL] {
        bundle === Bundle.main ? PetSupply.shared.files() : bundledFiles(bundle)
    }
    static func bundledFiles(_ bundle:Bundle) -> [URL] {
        (bundle.urls(forResourcesWithExtension: "cat", subdirectory: "Cats") ?? [])
            .sorted { a, b in
                let (x, y) = (name(a), name(b))
                return x == "Shadow" ? y != "Shadow" : y != "Shadow" && x < y
            }
    }
    static func name(_ url: URL) -> String { url.deletingPathExtension().lastPathComponent }
    /// The picture of his face that lies next to his file.
    static func face(_ url: URL) -> NSImage? {
        PetSupply.shared.face(name(url)) ?? NSImage(contentsOf:url.deletingPathExtension().appendingPathExtension("png"))
    }
    /// What a page of his is painted in, red, green and blue from 0 to 1. It goes with his
    /// eyes. One who brings no colour gets Shadow's gold.
    static func page(_ url: URL) -> SIMD3<Double> {
        var c: [Float] = [1, 0.8235, 0.3412]
        _ = sc_model_page(url.path, &c)
        return SIMD3(Double(c[0]), Double(c[1]), Double(c[2]))
    }
    /// The line around him is the pale one, which he only needs where it is dark.
    var hasPaleLine: Bool {
        if imported != nil { return false }
        let m = sc_model_mesh(handle)
        return appearance.coat == nil && design == nil && !(0..<Int(m.paintCount)).contains { m.paints[$0].kind == SCPaintOutline.rawValue }
    }
    /// A single moment of one performance, for the sprite sheet and the settings.
    func portrait(_ clip: Clip, phase: Double, yaw: Double, size: Double) -> SCPortrait {
        var p = SCPortrait()
        sc_model_portrait(motionHandle, clip.rawValue, phase, yaw, size, &p)
        return p
    }
}

/// Draws a posed cat. One skinned shape, coloured by the angle of its surface, then a
/// second pass for the shade under him and the pale line around him. There is no scene,
/// no light and no clock in here: it draws when it is asked to, and is idle otherwise.
final class CatRenderer {
    static let shared = CatRenderer()

    // LoadingLiquid submits one short compositing pass on this same device
    // and queue. A pet never needs a second renderer or a pixel readback.
    let device: MTLDevice
    let queue: MTLCommandQueue
    private let shape: MTLRenderPipelineState
    private let finish: MTLRenderPipelineState
    private let sign: MTLRenderPipelineState
    private let splash: MTLRenderPipelineState
    private let depth: MTLDepthStencilState
    private let linear: MTLSamplerState
    private let signs: MTLTexture
    private var coats: [ObjectIdentifier: Coat] = [:]
    private var easels: [Easel] = []
    private(set) var drawings = 0

    /// Fitted once per head. The chin and tongue use spare rows in the skin
    /// palette so that a turn or a pant never reuploads the geometry.
    private struct DogHead {
        var paintLayer: MTLBuffer?
        let fit: SCSnout
        let vertices, indices: MTLBuffer
        let headCount, mouthCount: Int
        init?(_ model: CatModel, _ device: MTLDevice, _ buffer: MTLBuffer, count: Int32, layer: MTLBuffer?) {
            let base = buffer.contents().assumingMemoryBound(to: SCVertex.self)
            var mesh = SCMuzzleMesh()
            guard let handle = sc_muzzle_make(model.handle, base, count, &mesh) else { return nil }
            defer { sc_muzzle_free(handle) }
            if let layer {
                let bytes = layer.contents().assumingMemoryBound(to:UInt8.self)
                guard let remap = device.makeBuffer(length:Int(mesh.vertexCount)*4,options:.storageModeShared),
                    sc_muzzle_paint(handle,bytes,count,remap.contents().assumingMemoryBound(to:UInt8.self),mesh.vertexCount) == 1
                else { return nil }
                paintLayer = remap
            }
            fit = mesh.fit
            headCount = Int(mesh.headCount)
            mouthCount = Int(mesh.mouthCount)
            guard let v = device.makeBuffer(bytes: mesh.vertices,
                                            length: Int(mesh.vertexCount) * MemoryLayout<SCVertex>.stride),
                  let i = device.makeBuffer(bytes: mesh.indices, length: (headCount + mouthCount) * 4)
            else { return nil }
            vertices = v
            indices = i
        }
    }

    private struct Costume {
        let fit: SCMemeFit
        let vertices, indices: MTLBuffer
        let count: Int
        init?(_ model: CatModel, _ device: MTLDevice, _ buffer: MTLBuffer, count: Int32) {
            guard model.allowsCostumes else { return nil }
            let fitted = buffer.contents().assumingMemoryBound(to: SCVertex.self)
            var mesh = SCMemeMesh()
            let made: OpaquePointer?
            if model.finish.setPieces != nil {
                made = sc_set_make(model.handle, model.finish.parts, fitted, count, &mesh)
            } else if let style = model.meme {
                made = sc_meme_make(model.handle, style.kind, fitted, count, &mesh)
            } else { return nil }
            guard let kit = made else { return nil }
            defer { sc_meme_free(kit) }
            self.init(mesh, device)
        }
        init?(_ mesh: SCMemeMesh, _ device: MTLDevice) {
            guard mesh.vertexCount > 0, mesh.indexCount > 0,
                  let v = device.makeBuffer(bytes: mesh.vertices,
                                           length: Int(mesh.vertexCount) * MemoryLayout<SCVertex>.stride),
                  let i = device.makeBuffer(bytes: mesh.indices, length: Int(mesh.indexCount) * 4)
            else { return nil }
            fit = mesh.fit
            self.count = Int(mesh.indexCount)
            vertices = v
            indices = i
        }
    }

    /// What the graphics chip holds of one pet. Editing shares the original
    /// immutable buffers, including a fitted head when the coat stays the same.
    private final class Coat {
        let vertices: MTLBuffer
        let indices: MTLBuffer
        let pictures: [MTLTexture]
        var mapCoordinates: MTLBuffer?
        var parts: [(first: Int, count: Int, paint: Paint)] = []
        var muzzle: DogHead?
        var made: Costume?
        var features: Costume?
        var playback: FacePlayback?
        var faceParts=SCFaceParts()
        var studio: SCStudioDetail?
        var activeFeatures: UInt32 = 0
        var faceFamily: UInt32 = 0
        var paintLayer: MTLBuffer?
        var faceInk: MTLTexture?
        var fit = SCFaceFit()
        weak var painting: CreatorSurface?
        func paintSurface(_ pet: CatModel) -> CreatorSurface? {
            if let painting { return painting }
            let result = CreatorSurface(pet, vertices:vertices, shape:shape)
            painting = result
            return result
        }
        var lidL = SIMD4<Float>.zero
        var lidR = SIMD4<Float>.zero
        private var faceValues = SIMD3<Float>.zero  // left eye, right eye, muzzle

        /// Read the dyed control surface once, when the coat is fitted.
        /// A patch may sit under only one of the two eyelids.
        private static func furValues(_ mesh: SCMesh, _ buffer: MTLBuffer, eye: Float, height: Float) -> SIMD3<Float> {
            guard mesh.partCount > 2 else { return .zero }
            let head = mesh.parts[2]
            let pigment = mesh.paints[Int(head.paint)].kind
            guard pigment == SCPaintDyed.rawValue || pigment == SCPaintByAngle.rawValue else { return .zero }
            let v = buffer.contents().assumingMemoryBound(to: SCVertex.self)
            var total = SIMD3<Float>.zero, count = SIMD3<Float>.zero
            for j in stride(from: Int(head.first), to: Int(head.first + head.count), by: 5) {
                let vertex = v[Int(mesh.indices[j])]
                let (x,y,z) = vertex.position
                if y > -1.045 { continue }
                let index: Int
                if abs(z - height) < 0.046 && abs(abs(x) - eye) < 0.087 { index = x > 0 ? 0 : 1 }
                else if abs(x) < 0.068 && abs(z - 1.215) < 0.054 { index = 2 }
                else { continue }
                guard vertex.uv.0 >= 0, vertex.uv.0 <= 65535, vertex.uv.1 >= 0, vertex.uv.1 <= 255 else { continue }
                let packed = UInt32(vertex.uv.0)
                let luma = Float(packed >> 8) * 0.32 + Float(packed & 255) * 0.56 + vertex.uv.1 * 0.12
                total[index] += luma / 255
                count[index] += 1
            }
            return total / simd_max(count, SIMD3(repeating: 1))
        }

        private static func eyelid(_ authored: SIMD4<Float>, over value: Float) -> SIMD4<Float> {
            let tone = simd_dot(authored, SIMD4<Float>(0.32, 0.56, 0.12, 0))
            let ink: SIMD3<Float>
            if abs(tone - value) >= 0.27 {
                ink = SIMD3(authored.x, authored.y, authored.z)
            } else {
                ink = value < 0.42 ? SIMD3(1, 0.86, 0.65) : SIMD3(0.13, 0.085, 0.16)
            }
            return SIMD4(1, ink.x, ink.y, ink.z)
        }
        var costume: Costume?
        // One lazy upload per tool and fitted head. Never bind a prop to an
        // imported body whose face has no known muzzle landmarks.
        private var implements: [Int32: Costume] = [:]
        func implement(_ tool: Int32) -> Costume? {
            guard tool == Int32(SCArtBrush.rawValue) || tool == Int32(SCArtPencil.rawValue),
                  let model, model.imported == nil else { return nil }
            if let ready = implements[tool] { return ready }
            var mesh = SCMemeMesh()
            let fitted = vertices.contents().assumingMemoryBound(to: SCVertex.self)
            let count = sc_model_mesh(model.handle).vertexCount
            guard let kit = sc_art_make(model.handle, tool, fitted, count, &mesh) else { return nil }
            defer { sc_art_free(kit) }
            let result = Costume(mesh, vertices.device)
            implements[tool] = result
            return result
        }
        var headPaint: Paint?
        let ink: SIMD3<Float>
        /// The line around him, and how strong it is. Pale, unless his file says otherwise.
        var outline = SIMD4<Float>(1, 248.0 / 255, 229.0 / 255, 0.83)
        weak var model: CatModel?
        var accessory: (vertices: MTLBuffer, indices: MTLBuffer, count: Int, paint: Paint)?
        let shape: SIMD4<Float>
        init?(_ model: CatModel, _ device: MTLDevice, sharing shared: Coat?) {
            if let mesh = model.imported {
                let data = mesh.source
                guard let v = device.makeBuffer(bytes:mesh.vertices, length:mesh.vertices.count*MemoryLayout<SCVertex>.stride),
                      let i = device.makeBuffer(bytes:data.triangles, length:data.triangles.count*4) else { return nil }
                self.model = model
                vertices = v
                indices = i
                ink = SIMD3(0.18,0.14,0.22)
                outline = SIMD4(0.19,0.14,0.23,0.94)
                shape = SIMD4(0,1,0,data.maps == nil ? 0 : -1)
                if let maps = data.maps {
                    mapCoordinates = maps.uv.withUnsafeBytes { bytes in
                        device.makeBuffer(bytes:bytes.baseAddress!,length:bytes.count)
                    }
                    guard mapCoordinates != nil else { return nil }
                    pictures = maps.images.compactMap { im in
                        let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat:.rgba8Unorm,
                            width:im.width,height:im.height,mipmapped:false)
                        guard let texture = device.makeTexture(descriptor:descriptor) else { return nil }
                        im.rgba.withUnsafeBytes { bytes in
                            texture.replace(region:MTLRegionMake2D(0,0,im.width,im.height),mipmapLevel:0,
                                            withBytes:bytes.baseAddress!,bytesPerRow:im.width*4)
                        }
                        return texture
                    }
                    guard pictures.count == maps.images.count else { return nil }
                    for section in maps.sections {
                        let paint = Paint(colour:.zero,kind:section.image == nil ? 9 : 10,picture:UInt32(section.image ?? 0),
                                          room:SIMD2(section.clampU ? 1:0,section.clampV ? 1:0))
                        parts.append((section.first,section.count,paint))
                    }
                } else {
                    pictures = []
                    parts = [(0,data.triangles.count,Paint(colour:.zero,kind:9,picture:0,room:.zero))]
                }
                return
            }
            let m = sc_model_mesh(model.handle)
            let finish = model.appearance
            let outfit = finish.wardrobe
            shape = SIMD4(Float(PetFinish.Ears.allCases.firstIndex(of: outfit.ears)!),
                          finish.styling.head != 0 ? 1 : outfit.face == .round ? 1.105 : outfit.face == .narrow ? 0.908 : 1,
                          finish.styling.tail != 0 ? 0 : Float(PetFinish.Tail.allCases.firstIndex(of: outfit.tail)!),
                          finish.tip == .natural ? 0:Float(sc_tail_joints(model.handle)))
            let hat = outfit.hatTint ?? outfit.hat.color
            let cloth = outfit.clothTint ?? outfit.clothes.color
            let cut = UInt32(PetFinish.Clothes.allCases.firstIndex(of: outfit.clothes)!)
            let marking = UInt32(PetFinish.Mark.allCases.firstIndex(of: outfit.mark)!)
            let design = model.design
            ink = PetFinish.rgb(finish.coat ?? design?.coat ?? sc_model_ink(model.handle))
            // Reuse geometry only when the fitted mesh, including pigment
            // data, has not changed. An eye or outfit edit stays inexpensive.
            let alien = (model.meme == .gnarp || model.meme == .geeble) && model.finish.keepMemeCoat != true
            let regions = alien ? nil : finish.regions
            var styling = finish.styling
            if alien { styling.pattern = 0 }
            let fittedFur = styling != GroomStyle()
            let recolor = !alien && (regions != nil || styling.fluff > 0 || styling.pattern != 0 || (design == nil && finish.coat != nil))
            let body = finish.bodyShape
            let creator = finish.workshop
            let detail = creator.details
            let extraFit = detail.hasSculpt
            if creator.detail != nil { studio = detail.native }
            fit = sc_creator_face_fit(model.handle, finish.creatorFaceNative)
            let art = model.finish.drawings
            activeFeatures = art.active
            faceFamily = model.isDog ? 1 : model.family == .rabbit ? 2 : 0
            var effective=art
            effective.iris=art.iris ?? finish.eyes ?? design?.iris
            effective.otherIris=art.otherIris ?? finish.otherEye
            effective.noseTint=art.noseTint ?? regions?.nose
            faceParts = effective.native(finish.creatorFaceNative)
            if art.ink != 0 { playback = FacePlayback(art) }
            if let shared, let previous = shared.model, previous.design?.id == design?.id,
               previous.appearance.coat == finish.coat, previous.appearance.regions == finish.regions,
               previous.appearance.proportions == finish.proportions, previous.appearance.groom == finish.groom, previous.appearance.workshop.face == creator.face,
               previous.appearance.workshop.details.sameSculpt(detail),
               previous.meme == model.meme, previous.finish.keepMemeCoat == model.finish.keepMemeCoat {
                vertices = shared.vertices
                if shape == shared.shape { painting = shared.painting }
                if previous.finish.creator?.dabs == finish.creator?.dabs &&
                    previous.finish.creator?.topology == finish.creator?.topology && shape == shared.shape {
                    faceInk = shared.faceInk
                    paintLayer = shared.paintLayer
                    if (art.mouth ?? 0) == 0 { muzzle = shared.muzzle }
                }
                if previous.finish.visibleCreatorParts == model.finish.visibleCreatorParts,
                   previous.finish.workshop.details.decals == detail.decals,
                   previous.finish.workshop.details[.bounce] == detail[.bounce] { made = shared.made }
                if let first = shared.model, model.allowsCostumes == first.allowsCostumes,
                    model.finish.memeKey == first.finish.memeKey, model.finish.setPieces == first.finish.setPieces {
                    costume = shared.costume
                }
            } else {
                guard let buffer = device.makeBuffer(bytes: m.vertices,
                    length: Int(m.vertexCount) * MemoryLayout<SCVertex>.stride) else { return nil }
                if let design {
                    let out = buffer.contents().bindMemory(to: SCVertex.self, capacity: Int(m.vertexCount))
                    guard sc_model_look(model.handle, design.index, finish.coat.map { Int32($0 & 0xffffff) } ?? -1,
                                        out, m.vertexCount) != 0 else { return nil }
                }
                if recolor || body.fitted || fittedFur {
                    let out = buffer.contents().assumingMemoryBound(to: SCVertex.self)
                    if recolor {
                        let palette = finish.furColors.pigments(coat: design == nil ? finish.coat : nil)
                        guard sc_fur_colors(model.handle,palette,out,m.vertexCount) == 1 else { return nil }
                    }
                    if body.fitted && sc_shape_body(model.handle,body.form,out,m.vertexCount) != 1 { return nil }
                    if styling != GroomStyle() && sc_groom(model.handle,styling.native,out,m.vertexCount) != 1 { return nil }
                }
                if creator.face != FaceSculpt() {
                    let out = buffer.contents().assumingMemoryBound(to:SCVertex.self)
                    guard sc_creator_face(model.handle, creator.face.native, out, m.vertexCount) == 1 else { return nil }
                }
                if extraFit {
                    let out=buffer.contents().assumingMemoryBound(to:SCVertex.self)
                    guard sc_detail_fit(model.handle,detail.native,out,m.vertexCount)==1 else {return nil}
                }
                #if arch(x86_64)
                if buffer.storageMode == .managed && (extraFit || design != nil || recolor || body.fitted || fittedFur || creator.face != FaceSculpt()) {
                    buffer.didModifyRange(0..<buffer.length)
                }
                #endif
                vertices = buffer
            }
            // The workbench retains the picking surface while editing. A normal
            // desktop coat retains only the baked, four-byte vertex colors.
            if !creator.dabs.isEmpty && paintLayer == nil && creator.fits(model) {
                guard let surface = painting ?? CreatorSurface(model, vertices:vertices, shape:shape),
                      let layer = device.makeBuffer(length:Int(m.vertexCount)*4,options:.storageModeShared)
                else { return nil }
                let ink = layer.contents().assumingMemoryBound(to:UInt8.self)
                let points = creator.dabs.map(\.native)
                if sc_paint_apply(surface.handle,points,Int32(points.count),ink,m.vertexCount) == 1 {
                    paintLayer = layer
                    var map = [UInt8](repeating:0,count:256*256*4)
                    if sc_paint_detail(surface.handle,&map,262144) == 1 {
                        let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat:.rgba8Unorm,width:256,height:256,mipmapped:false)
                        descriptor.usage = .shaderRead
                        guard let texture=device.makeTexture(descriptor:descriptor) else {return nil}
                        map.withUnsafeBytes { texture.replace(region:MTLRegionMake2D(0,0,256,256),mipmapLevel:0,withBytes:$0.baseAddress!,bytesPerRow:1024) }
                        faceInk=texture
                    }
                }
            }
            var cutDetail=detail
            if detail[.hair] != 0 && model.finish.coversHair {cutDetail[.hair]=0}
            if art.hasMesh || cutDetail.hasLocks {
                var mesh = SCMemeMesh()
                let fitted = vertices.contents().assumingMemoryBound(to: SCVertex.self)
                guard let kit = sc_detail_face(model.handle, faceParts, cutDetail.native, fitted, m.vertexCount, &mesh) else {return nil}
                features = Costume(mesh,device)
                sc_face_free(kit)
                guard features != nil else {return nil}
            }
            if model.isDog && muzzle == nil && (art.mouth ?? 0) == 0 {
                muzzle = DogHead(model,device,vertices,count:m.vertexCount,layer:paintLayer)
            }
            if !model.finish.visibleCreatorParts.isEmpty && made == nil {
                var mesh = SCMemeMesh()
                let parts = model.finish.visibleCreatorParts.map(\.native)
                let fitted = vertices.contents().assumingMemoryBound(to:SCVertex.self)
                let decals=detail.decals.map(\.native)
                if let kit = sc_detail_wear(model.handle,parts,Int32(parts.count),fitted,m.vertexCount,
                                            detail.native,decals,Int32(decals.count),&mesh) {
                    made = Costume(mesh,device)
                    sc_wear_free(kit)
                }
            }
            if model.setSilhouette != nil, costume == nil {
                costume = Costume(model, device, vertices, count: m.vertexCount)
            }
            if let shared {
                indices = shared.indices
                pictures = shared.pictures
            } else {
                guard
                    let i = device.makeBuffer(bytes: m.indices, length: Int(m.indexCount) * 4)
                else { return nil }
                indices = i
                let side = Int(m.pictureSide)
                pictures = (0..<Int(m.pictureCount)).compactMap { n in
                    let d = MTLTextureDescriptor.texture2DDescriptor(
                        pixelFormat: .rgba8Unorm, width: side, height: side, mipmapped: false)
                    guard let t = device.makeTexture(descriptor: d) else { return nil }
                    t.replace(
                        region: MTLRegionMake2D(0, 0, side, side), mipmapLevel: 0,
                        withBytes: m.pictures + n * side * side * 4, bytesPerRow: side * 4)
                    return t
                }
                guard pictures.count == Int(m.pictureCount) else { return nil }
            }
            if let extra = model.trim, !extra.indices.isEmpty {
                guard let v = device.makeBuffer(bytes: extra.vertices, length: extra.vertices.count * MemoryLayout<SCVertex>.stride),
                      let i = device.makeBuffer(bytes: extra.indices, length: extra.indices.count * 4) else { return nil }
                let tints = SIMD2(outfit.eyeTint ?? outfit.glasses.color, outfit.backTint ?? outfit.back.color)
                accessory = (v, i, extra.indices.count,
                    Paint(colour: SIMD4(PetFinish.rgb(finish.fabric), 1), kind: 8, picture: 0,
                          room: SIMD2(hat, cloth), extra: tints))
            }
            for n in 0..<Int(m.paintCount) where m.paints[n].kind == SCPaintOutline.rawValue {
                let c = m.paints[n].colour
                outline = SIMD4(c.0, c.1, c.2, c.3)
            }
            if !model.isDog {
                if let shared, shared.vertices === vertices {
                    faceValues = shared.faceValues
                } else {
                    faceValues = Self.furValues(m, vertices, eye: fit.eyeX, height:fit.eyeZ+0.01)
                }
            }
            var contrast = faceValues
            if !recolor, let tint = finish.coat {
                let value = simd_dot(PetFinish.rgb(tint), SIMD3<Float>(0.32, 0.56, 0.12))
                if model.meme == .gnarp && model.finish.keepMemeCoat != true {
                    contrast = SIMD3(repeating: value)
                } else if design == nil {
                    if model.name == "Shadow" {
                        contrast = SIMD3(repeating: value)
                    } else if model.name == "Mochi" || model.name == "Pebble" {
                        contrast = (0.36 + 0.64 * faceValues) * value
                    }
                }
            }
            if outfit.mark == .blaze {
                contrast.z = simd_dot(PetFinish.rgb(outfit.markTint ?? 0xffefcf), SIMD3<Float>(0.32, 0.56, 0.12))
            }
            for n in 0..<Int(m.partCount) {
                let part = m.parts[n]
                let p = m.paints[Int(part.paint)]
                if activeFeatures & 1 != 0 && part.count > 0 {
                    let joint = m.vertices[Int(m.indices[Int(part.first)])].bones.0
                    if (8...11).contains(joint) || (13...16).contains(joint) { continue }
                }
                if activeFeatures & 2 != 0 && model.isDog && n == 3 { continue }
                // Both species retain the old inserts as rig landmarks. Cats
                // use a surface expression. Dogs have a separate hinged chin.
                if p.kind == SCPaintFlat.rawValue && part.count > 0
                    && m.vertices[Int(m.indices[Int(part.first)])].bones.0 == 6 { continue }
                var paint = Paint(colour: SIMD4(p.colour.0, p.colour.1, p.colour.2, p.colour.3),
                                  kind: p.kind, picture: p.picture, room: .zero)
                if n == 2 && faceInk != nil { paint.detailWidth = shape.y }
                if !model.isDog, p.kind == SCPaintFlat.rawValue, part.count > 0 {
                    let joint = m.vertices[Int(m.indices[Int(part.first)])].bones.0
                    if joint == 11 || joint == 16 {
                        // The iris narrows into the lid. Drawing a separate
                        // inlay here used to leave a gap at half closure.
                        if joint == 11 { lidL = Self.eyelid(paint.colour, over: contrast.x) }
                        else { lidR = Self.eyelid(paint.colour, over: contrast.y) }
                        if model.family == .rabbit { lidL.x = 2 }
                        continue
                    }
                    if joint == 8 || joint == 13 { paint.feature = 3 }
                }
                if p.kind == SCPaintDyed.rawValue || p.kind == SCPaintByAngle.rawValue {
                    if recolor && p.kind == SCPaintByAngle.rawValue { paint.room.x = 11 }
                    if n == 2 {
                        if !model.isDog, let nose = regions?.nose {
                            paint.colour = SIMD4(PetFinish.rgb(nose), 2)
                        }
                        paint.feature = model.isDog ? 2 : model.family == .rabbit ? 6 : 1
                        paint.muzzleTone = contrast.z
                        paint.muzzleScale = fit.muzzleScale
                        paint.noseScale = fit.noseScale
                    }
                    if n == 0 && cut != 0 { paint.extra.x = (cloth << 8) | cut }
                    if n == 1 && finish.tip != .natural {
                        let style = UInt32(PetFinish.TailInk.allCases.firstIndex(of:finish.tip)!)
                        paint.extra.x = ((finish.tipColor ?? 0xfff2d2) << 8) | 128 | style
                    }
                    if n <= 2 && marking != 0 {
                        paint.extra.y = ((outfit.markTint ?? 0xffefcf) << 8) | (UInt32(n) << 4) | marking
                    }
                    // The nose is the first separate fur detail after trunk, tail and head.
                    if !recolor, let tint = finish.coat, design == nil, !model.isDog || n != 3 {
                        paint.colour = SIMD4(PetFinish.rgb(tint), 1)
                        switch model.name {
                        case "Shadow": paint.room.x = 1
                        case "Mochi", "Pebble": paint.room.x = 2
                        case "Domino", "Koda", "Pepper", "Bruno": paint.room.x = 3
                        case "Latte", "Miso": paint.room.x = 4
                        case "Poppy": paint.room.x = 5
                        case "Frankie", "Pretzel", "Schnitzel": paint.room.x = 7
                        case "Chai", "Atlas": paint.room.x = 8
                        case "Dumpling": paint.room.x = 9
                        default: paint.room.x = 6
                        }
                    }
                    if let style = model.meme, (style == .gnarp || style == .geeble),
                       model.finish.keepMemeCoat != true, !model.isDog || n != 3, let tint = finish.coat {
                        paint.colour = SIMD4(PetFinish.rgb(tint), 1)
                        paint.room.x = model.name == "Shadow" ? 1 : 10
                    }
                    if n == 0 && finish.wear != .none {
                        paint.room.y = (finish.fabric << 8) | (finish.pattern.rawValue << 4) | finish.wear.rawValue
                    }
                } else if p.kind == SCPaintByMap.rawValue {
                    if p.picture == 1 && part.count > 0 {
                        let start = m.vertices[Int(m.indices[Int(part.first)])]
                        let right = start.position.0 < 0
                        // The spiral behind each lens shares its material. Only
                        // deform the iris surface bound to Eye and Gaze.
                        let joint = start.bones.0
                        if joint == 8 || joint == 9 || joint == 13 || joint == 14 {
                            paint.feature = model.isDog ? 4 : 3
                            paint.kind = 6
                            paint.colour.w = -1
                        }
                        if let eye = (right ? finish.otherEye : nil) ?? finish.eyes ?? design?.iris {
                            paint.kind = 6
                            paint.colour = SIMD4(PetFinish.rgb(eye), model.isDog ? 0.718 : model.name == "Shadow" ? 0.752 : 0.66)
                        }
                        if finish.glint != .natural {
                            if paint.kind != 6 { paint.colour.w = -1 }
                            paint.kind = 6
                            paint.room.x = UInt32(PetFinish.Glint.allCases.firstIndex(of:finish.glint)!)
                            paint.room.y = finish.glintColor ?? 0xfff8de
                        }
                    } else if p.picture == 2, let pads = finish.beans {
                        paint.kind = 7
                        paint.colour = SIMD4(PetFinish.rgb(pads),1)
                    }
                }
                if n == 2, let muzzle {
                    paint.feature = muzzle.fit.profile == 0 ? 5 : 7
                    headPaint = paint
                } else {
                    parts.append((Int(part.first), Int(part.count), paint))
                }
            }
            if let design {
                outline = SIMD4(PetFinish.rgb(design.outline), 0.78)
            }
            if let dye = finish.coat {
                // A pale coat needs ink against a white desktop, and vice versa.
                let rgb = PetFinish.rgb(dye)
                let dark = simd_dot(rgb, SIMD3(0.21,0.72,0.07)) < 0.35
                outline = dark ? SIMD4(1,0.96,0.87,0.83) : SIMD4(rgb*0.33+SIMD3(0.16,0.13,0.18),0.70)
            }
            self.model = model
        }
    }
    /// Keep projection and texture sampling in the requested pixel grid.
    /// A large preview must not change rounding on the desktop, or force
    /// every subsequent cursor frame to clear a window-sized texture.
    private final class Easel {
        var lastUsed = 0
        let wide: Int
        let high: Int
        let rough: MTLTexture
        let distance: MTLTexture
        let clean: MTLTexture
        init?(_ device: MTLDevice, wide: Int, high: Int) {
            self.wide = wide
            self.high = high
            func make(_ format: MTLPixelFormat, samples: Int, usage: MTLTextureUsage) -> MTLTexture? {
                let d = MTLTextureDescriptor.texture2DDescriptor(
                    pixelFormat: format, width: wide, height: high, mipmapped: false)
                d.usage = usage
                d.storageMode = samples > 1 && device.supportsFamily(.apple1) ? .memoryless : .private
                if samples > 1 {
                    d.textureType = .type2DMultisample
                    d.sampleCount = samples
                }
                return device.makeTexture(descriptor: d)
            }
            guard let r = make(.bgra8Unorm, samples: 4, usage: .renderTarget),
                let z = make(.depth32Float, samples: 4, usage: .renderTarget),
                let c = make(.bgra8Unorm, samples: 1, usage: [.renderTarget, .shaderRead])
            else { return nil }
            rough = r
            distance = z
            clean = c
        }
    }

    private struct Paint {
        var colour: SIMD4<Float>
        var kind: UInt32
        var picture: UInt32
        var room: SIMD2<UInt32>
        var extra = SIMD2<UInt32>.zero
        var feature: UInt32 = 0
        var muzzleTone: Float = 0
        var muzzleScale: Float = 1
        var noseScale: Float = 1
        var detailWidth: Float = 0
    }
    private struct View {
        var turn: SIMD4<Float>  // cosine and sine of the yaw, then of the camera's height
        var place: SIMD4<Float>  // where his root is, pixels per model unit, and the outline's width
        var area: SIMD4<Float>  // pixels wide and high. Shape uses tip and reach, shade uses pool count.
        var line: SIMD4<Float>  // the colour of the outline, and how strong it is
        var shape = SIMD4<Float>.zero
        var lidL = SIMD4<Float>.zero
        var lidR = SIMD4<Float>.zero
        var socket = SIMD4<Float>(0.262,1.429,1,0)
    }
    private struct Pool {
        var at: SIMD4<Float>  // centre, and one over the width and height
        var weight: SIMD4<Float>
    }
    private struct Sign {
        var at: SIMD4<Float>  // centre, half the side, and how it is squashed
        var look: SIMD4<Float>  // cosine and sine of its angle, alpha, and which one
    }

    private init?(device wanted: MTLDevice? = nil) {
        // The low power chip where a Mac has two. He is a very small picture.
        let all = MTLCopyAllDevices()
        guard
            let device = wanted ?? all.first(where: { $0.isLowPower && !$0.isRemovable })
                ?? MTLCreateSystemDefaultDevice(),
            let queue = device.makeCommandQueue(),
            let library = try? device.makeLibrary(source: Self.source, options: nil)
        else { return nil }
        self.device = device
        self.queue = queue
        let layout = MTLVertexDescriptor()
        for (n, (format, offset)) in [
            (MTLVertexFormat.float3, 0), (.float3, 12), (.float2, 24), (.uchar4, 32), (.uchar4Normalized, 36),
        ].enumerated() {
            layout.attributes[n].format = format
            layout.attributes[n].offset = offset
            layout.attributes[n].bufferIndex = 0
        }
        layout.layouts[0].stride = MemoryLayout<SCVertex>.stride
        func pipeline(_ vertex: String, _ fragment: String, blend: Bool, samples: Int, mesh: Bool)
            -> MTLRenderPipelineState?
        {
            let d = MTLRenderPipelineDescriptor()
            d.vertexFunction = library.makeFunction(name: vertex)
            d.fragmentFunction = library.makeFunction(name: fragment)
            d.rasterSampleCount = samples
            if mesh {
                d.vertexDescriptor = layout
                d.depthAttachmentPixelFormat = .depth32Float
            }
            let c = d.colorAttachments[0]!
            c.pixelFormat = .bgra8Unorm
            c.isBlendingEnabled = blend
            c.sourceRGBBlendFactor = .one
            c.sourceAlphaBlendFactor = .one
            c.destinationRGBBlendFactor = .oneMinusSourceAlpha
            c.destinationAlphaBlendFactor = .oneMinusSourceAlpha
            return try? device.makeRenderPipelineState(descriptor: d)
        }
        let z = MTLDepthStencilDescriptor()
        z.depthCompareFunction = .less
        z.isDepthWriteEnabled = true
        let s = MTLSamplerDescriptor()
        s.minFilter = .linear
        s.magFilter = .linear
        s.sAddressMode = .clampToEdge
        s.tAddressMode = .clampToEdge
        s.rAddressMode = .clampToEdge
        guard let shape = pipeline("poseVertex", "paintFragment", blend: false, samples: 4, mesh: true),
            let finish = pipeline("wholeVertex", "finishFragment", blend: true, samples: 1, mesh: false),
            let sign = pipeline("signVertex", "signFragment", blend: true, samples: 1, mesh: false),
            let splash = pipeline("signVertex", "inkFragment", blend: true, samples: 1, mesh: false),
            let depth = device.makeDepthStencilState(descriptor: z),
            let linear = device.makeSamplerState(descriptor: s),
            let signs = Signs.texture(device, queue)
        else { return nil }
        self.shape = shape
        self.finish = finish
        self.sign = sign
        self.splash = splash
        self.depth = depth
        self.linear = linear
        self.signs = signs
    }

    /// A surface that a layer can show, and that he can be drawn on.
    final class Canvas {
        let surface: IOSurface
        let texture: MTLTexture
        let wide: Int
        let high: Int
        fileprivate init?(_ device: MTLDevice, wide: Int, high: Int) {
            guard
                let surface = IOSurface(properties: [
                    .width: wide, .height: high, .bytesPerElement: 4, .pixelFormat: kCVPixelFormatType_32BGRA,
                ])
            else { return nil }
            if let space = CGColorSpace(name: CGColorSpace.sRGB)?.copyPropertyList() {
                IOSurfaceSetValue(surface, kIOSurfaceColorSpace, space)
            }
            let d = MTLTextureDescriptor.texture2DDescriptor(
                pixelFormat: .bgra8Unorm, width: wide, height: high, mipmapped: false)
            d.usage = [.renderTarget, .shaderRead]
            d.storageMode = device.hasUnifiedMemory ? .shared : .managed
            guard let t = device.makeTexture(descriptor: d, iosurface: surface, plane: 0) else { return nil }
            self.surface = surface
            texture = t
            self.wide = wide
            self.high = high
        }
    }
    func canvas(wide: Int, high: Int) -> Canvas? { Canvas(device, wide: max(1, wide), high: max(1, high)) }

    private func easel(for canvas: Canvas) -> Easel? {
        // The desktop, main window and menu can all draw at once. Drop
        // inactive sizes as the remaining views draw their next frames.
        if drawings.isMultiple(of: 32) { easels.removeAll { drawings - $0.lastUsed > 90 } }
        if let found = easels.first(where: { $0.wide == canvas.wide && $0.high == canvas.high }) {
            found.lastUsed = drawings
            return found
        }
        if easels.count >= 3, let oldest = easels.indices.min(by: { easels[$0].lastUsed < easels[$1].lastUsed }) {
            easels.remove(at: oldest)
        }
        guard let next = Easel(device, wide: canvas.wide, high: canvas.high) else { return nil }
        next.lastUsed = drawings
        easels.append(next)
        return next
    }

    func accessorySurface(_ model:CatModel, pose:SCPortrait, mount:Int)->AccessorySurface? {
        guard model.imported == nil, let coat=coats[ObjectIdentifier(model)], coat.model === model,
              coat.made != nil else {return nil}
        return AccessorySurface(model,pose:pose,mount:mount,width:Double(coat.shape.y),
                                vertices:coat.vertices.contents().assumingMemoryBound(to:SCVertex.self))
    }

    /// Sample the very same fitted vertices and transforms that were drawn.
    func creatorGeometry(_ model: CatModel, pose: SCPortrait, wantPaint: Bool) -> (CreatorSurface?, SCPortrait, SCFacePoints)? {
        guard model.imported == nil, let coat = coats[ObjectIdentifier(model)], coat.model === model else { return nil }
        var p = pose
        if let muzzle = coat.muzzle { sc_muzzle_pose(muzzle.fit,&p) }
        if let kit = coat.costume { _ = sc_meme_pose(kit.fit,&p) }
        sc_creator_face_pose(model.handle,model.finish.creatorFaceNative,&p)
        if let size = model.finish.proportions {
            sc_shape_head(model.handle,Int32(size.head),Int32(size.ears),&p)
        }
        var points = SCFacePoints()
        if !wantPaint {
            _ = CreatorSurface.withPositions(model,coat.vertices,coat.shape) { v,count in
                sc_creator_face_points(model.handle,v,count,&p,&points)
            }
        }
        return (wantPaint ? coat.paintSurface(model) : nil,p,points)
    }

    /// With a completion handler the caller gets the finished surface on the
    /// main queue. Callers that immediately read pixels still wait for them.
    @discardableResult
    func draw(
        _ model: CatModel, _ portrait: SCPortrait, on canvas: Canvas, root: CGPoint, pixels: Double,
        outline: Bool = true, body whole: Bool = true, mouthInk: Bool = true, pieceOnly: Bool = false,
        artTool: Int32 = 0, frame: FacePlayback.Selection? = nil, paperCut: PaperCut? = nil, completion: ((Bool) -> Void)? = nil
    ) -> Bool {
        let key = ObjectIdentifier(model)
        if coats[key]?.model !== model {
            coats = coats.filter { $0.value.model != nil }
            let shared = coats.values.first { $0.model?.handle == model.handle && $0.model?.imported === model.imported }
            coats[key] = Coat(model, device, sharing: shared)
        }
        guard let coat = coats[key], let easel = easel(for: canvas), portrait.boneCount > 0,
            let commands = queue.makeCommandBuffer()
        else { return false }
        var p = portrait
        let carrying = whole && artTool != 0 && p.impactAlpha <= 0 && p.reaction == 0 && p.desk <= 0
            ? coat.implement(artTool) : nil
        if carrying != nil {
            // A slight grip keeps the tongue behind the handle throughout
            // the stride. Never change the actor or a concurrently drawn pose.
            p.face.jaw = coat.muzzle == nil ? 0.16 : 0.27
            p.face.articulation = 0
        }
        var nose: Float = 0
        if whole, let muzzle = coat.muzzle { sc_muzzle_pose(muzzle.fit, &p) }
        if whole || pieceOnly, let kit = coat.costume { nose = sc_meme_pose(kit.fit, &p) }
        if whole, model.finish.creator?.face != nil {
            sc_creator_face_pose(model.handle, model.finish.creatorFaceNative, &p)
        }
        if whole, model.imported == nil, let proportions = model.finish.proportions {
            sc_shape_head(model.handle, Int32(proportions.head), Int32(proportions.ears), &p)
        }
        if whole, coat.features != nil {sc_face_pose(model.handle,coat.faceParts,&p)}
        let unit = p.span * pixels
        let c = cos(p.yaw), s = sin(p.yaw)
        let ce = cos(p.elevation), se = sin(p.elevation)
        let tile = p.span * 4.76 * pixels
        // A full-width halo merges the six fine whiskers into a single
        // solid shape. Leave separation between strands in large previews.
        let wisps = model.imported == nil && (model.name == "Lilac" || model.name == "Nimbus")
        let line = wisps ? min(tile * 4.2 / 384, max(0.85 * pixels, tile * 1.12 / 384)) : tile * 4.2 / 384
        var view = View(
            turn: SIMD4(Float(c), Float(s), Float(ce), Float(se)),
            place: SIMD4(Float(root.x), Float(root.y), Float(unit), Float(outline ? line : 0)),
            area: SIMD4(Float(easel.wide), Float(easel.high), -(coat.costume?.fit.tipY ?? 0), nose),
            line: coat.outline, shape: coat.shape, lidL: coat.lidL, lidR: coat.lidR)
        if whole && model.imported == nil {
            let fit = coat.fit
            view.socket = SIMD4(fit.eyeX,fit.eyeZ,fit.eyeScale,0)
        }
        let window = MTLViewport(
            originX: 0, originY: 0, width: Double(easel.wide), height: Double(easel.high), znear: 0, zfar: 1)
        let part = MTLScissorRect(x: 0, y: 0, width: canvas.wide, height: canvas.high)

        // His shape.
        let first = MTLRenderPassDescriptor()
        first.colorAttachments[0].texture = easel.rough
        first.colorAttachments[0].resolveTexture = easel.clean
        first.colorAttachments[0].loadAction = .clear
        first.colorAttachments[0].storeAction = .multisampleResolve
        first.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0)
        first.depthAttachment.texture = easel.distance
        first.depthAttachment.loadAction = .clear
        first.depthAttachment.storeAction = .dontCare
        first.depthAttachment.clearDepth = 1
        guard let body = commands.makeRenderCommandEncoder(descriptor: first) else { return false }
        body.setViewport(window)
        body.setScissorRect(part)
        body.setRenderPipelineState(shape)
        body.setDepthStencilState(depth)
        func inkLayer(_ layer: MTLBuffer?) {
            // Always bind a buffer. The shader reads only on a painted part.
            var hasInk: UInt32 = layer == nil ? 0 : 1
            body.setVertexBuffer(layer ?? coat.vertices,offset:0,index:4)
            body.setVertexBytes(&hasInk,length:4,index:5)
        }
        inkLayer(coat.paintLayer)
        body.setVertexBuffer(coat.vertices, offset: 0, index: 0)
        body.setVertexBuffer(coat.mapCoordinates ?? coat.vertices, offset: 0, index: 3)
        body.setVertexBytes(&view, length: MemoryLayout<View>.stride, index: 1)
        withUnsafeBytes(of: p.skin) {
            body.setVertexBytes($0.baseAddress!, length: Int(p.boneCount) * 48, index: 2)
        }
        body.setFragmentTexture(coat.faceInk ?? coat.pictures.first,index:1)
        body.setFragmentSamplerState(linear, index: 0)
        var originalPose=portrait
        var inkMotion=SCInkMotion()
        var overrideFlags=SIMD4<UInt32>(coat.faceFamily,coat.activeFeatures,0,0)
        for i in 2...4 { body.setFragmentTexture(coat.pictures.first,index:i) }
        if whole,let player=coat.playback {
            inkMotion=sc_face_ink_motion(model.handle,&originalPose)
            // A painted eye follows the tangent of a lateral socket. The
            // lower bits still carry the general expression family.
            if model.imported == nil {
                switch CatModel.name(model.url) {
                case "Kiwi": overrideFlags.x |= UInt32(SCMouthGecko.rawValue) << 16
                case "Shelly": overrideFlags.x |= UInt32(SCMouthTurtle.rawValue) << 16
                default: break
                }
            }
            overrideFlags.z=player.art.ink
            overrideFlags.w=player.bind(body,device,&originalPose,frame)
        }
        var geometry=coat.fit
        body.setFragmentBytes(&overrideFlags,length:MemoryLayout<SIMD4<UInt32>>.stride,index:2)
        body.setFragmentBytes(&inkMotion,length:MemoryLayout<SCInkMotion>.stride,index:3)
        body.setFragmentBytes(&geometry,length:MemoryLayout<SCFaceFit>.stride,index:4)
        var expression = p.face
        body.setFragmentBytes(&expression, length: MemoryLayout<SCFace>.stride, index: 1)
        for var run in coat.parts where whole {
            // The art inspector can isolate painted features against the
            // same posed fur. Suppress ink only on the local paint copy.
            if !mouthInk && (run.paint.feature == 1 || run.paint.feature == 6) { run.paint.feature = 0 }
            body.setFragmentBytes(&run.paint, length: MemoryLayout<Paint>.stride, index: 0)
            body.setFragmentTexture(
                coat.pictures.isEmpty ? nil : coat.pictures[min(coat.pictures.count - 1, Int(run.paint.picture))],
                index: 0)
            body.drawIndexedPrimitives(
                type: .triangle, indexCount: run.count, indexType: .uint32, indexBuffer: coat.indices,
                indexBufferOffset: run.first * 4)
        }
        if whole, let muzzle = coat.muzzle, var paint = coat.headPaint, coat.pictures.indices.contains(Int(paint.picture)) {
            inkLayer(muzzle.paintLayer)
            body.setVertexBuffer(muzzle.vertices, offset: 0, index: 0)
            body.setFragmentTexture(coat.pictures[Int(paint.picture)], index: 0)
            body.setFragmentBytes(&paint, length: MemoryLayout<Paint>.stride, index: 0)
            body.drawIndexedPrimitives(type: .triangle, indexCount: muzzle.headCount, indexType: .uint32,
                                       indexBuffer: muzzle.indices, indexBufferOffset: 0)
            // Leave the inner lip and tongue free of any coat dye and markings.
            paint = Paint(colour: .zero, kind: SCPaintDyed.rawValue, picture: paint.picture, room: .zero)
            body.setFragmentBytes(&paint, length: MemoryLayout<Paint>.stride, index: 0)
            body.drawIndexedPrimitives(type: .triangle, indexCount: muzzle.mouthCount, indexType: .uint32,
                                       indexBuffer: muzzle.indices, indexBufferOffset: muzzle.headCount * 4)
        }
        if coat.paintLayer != nil { inkLayer(nil) }
        if whole, var extra = coat.accessory {
            // Only this draw uses negative accessory UVs. A paused or exported
            // portrait always shows the same folds, including on a second GPU.
            let flutter = model.appearance.wardrobe.back == .confetti
            if flutter {
                view.socket.w = 1 + Float(min(1, max(0, p.expressionPhase)))
                body.setVertexBytes(&view, length: MemoryLayout<View>.stride, index: 1)
            }
            body.setVertexBuffer(extra.vertices, offset: 0, index: 0)
            body.setFragmentBytes(&extra.paint, length: MemoryLayout<Paint>.stride, index: 0)
            body.drawIndexedPrimitives(type: .triangle, indexCount: extra.count, indexType: .uint32,
                                       indexBuffer: extra.indices, indexBufferOffset: 0)
            if flutter {
                view.socket.w = 0
                body.setVertexBytes(&view, length: MemoryLayout<View>.stride, index: 1)
            }
        }
        func drawKit(_ kit: Costume) {
            var material = Paint(colour: .zero, kind: 9, picture: 0, room: .zero)
            body.setVertexBuffer(kit.vertices, offset: 0, index: 0)
            body.setFragmentBytes(&material, length: MemoryLayout<Paint>.stride, index: 0)
            body.drawIndexedPrimitives(type: .triangle, indexCount: kit.count, indexType: .uint32,
                                       indexBuffer: kit.indices, indexBufferOffset: 0)
        }
        if whole || pieceOnly, let kit = coat.costume { drawKit(kit) }
        if let carrying { drawKit(carrying) }
        if whole, let detail=coat.studio, coat.features != nil || coat.made != nil {
            // The original dog tongue also uses extension slots. It has
            // already been encoded with its own unmodified palette above.
            var copy=p
            sc_detail_pose(model.handle,detail,&copy)
            let count = Int(copy.boneCount)
            withUnsafeBytes(of:copy.skin) { body.setVertexBytes($0.baseAddress!,length:count*48,index:2) }
        }
        if whole, let kit = coat.features { drawKit(kit) }
        if whole, let made = coat.made { drawKit(made) }
        body.endEncoding()

        // The shade under him, the line around him, and the small signs about him.
        var pools: [Pool] = []
        withUnsafeBytes(of: p.pools) { raw in
            let v = raw.bindMemory(to: Float.self)
            for n in 0..<(whole ? Int(p.poolCount) : 0) {
                let x = Double(v[n * 5]), y = Double(v[n * 5 + 1]), z = Double(v[n * 5 + 2])
                let radius = Double(v[n * 5 + 3])
                let gap = max(0, z - radius * 0.83)
                let weight = Double(v[n * 5 + 4]) * exp(-gap * 1.82)
                if weight < 0.006 { continue }
                let across = x * c - y * s + 0.046 * z
                let away = x * s + y * c - 0.055 * z
                pools.append(
                    Pool(
                        at: SIMD4(
                            Float(root.x + unit * across), Float(root.y - unit * away * se),
                            Float(1 / (unit * (radius * 0.88 + 0.18 * gap))),
                            Float(1 / (unit * (radius * 0.42 + 0.133 * gap)))),
                        weight: SIMD4(Float(weight), 0, 0, 0)))
            }
        }
        if pools.isEmpty { pools.append(Pool(at: .zero, weight: .zero)) }
        var last = view
        last.area = SIMD4(Float(canvas.wide), Float(canvas.high), Float(pools.count), 0)
        let second = MTLRenderPassDescriptor()
        second.colorAttachments[0].texture = canvas.texture
        second.colorAttachments[0].loadAction = .clear
        second.colorAttachments[0].storeAction = .store
        second.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0)
        guard let page = commands.makeRenderCommandEncoder(descriptor: second) else { return false }
        page.setFragmentSamplerState(linear, index: 0)
        func pin(behind: Bool) {
            if p.impactAlpha > 0 {
                // Let the first sliver of the returning head break the surface.
                guard behind == (p.impactAge > 0.345) else { return }
                var card = Sign(
                    at: SIMD4(Float(root.x), Float(root.y - tile * 0.133), Float(tile * 0.495), 1),
                    look: SIMD4(1, 0, p.impactAlpha, 0))
                var ink = SIMD4(coat.ink, p.impactAge)
                page.setRenderPipelineState(splash)
                page.setVertexBytes(&card, length: MemoryLayout<Sign>.stride, index: 0)
                page.setVertexBytes(&last, length: MemoryLayout<View>.stride, index: 1)
                page.setFragmentBytes(&ink, length: MemoryLayout<SIMD4<Float>>.stride, index: 0)
                page.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
                return
            }
            withUnsafeBytes(of: p.marks) { raw in
                let all = raw.bindMemory(to: SCMark.self)
                for n in 0..<Int(p.markCount) where (all[n].behind != 0) == behind {
                    let m = all[n]
                    var look = Sign(
                        at: SIMD4(
                            Float(root.x + m.at.x * pixels), Float(root.y + m.at.y * pixels),
                            Float(m.size * pixels / 2), Float(m.squash)),
                        look: SIMD4(Float(cos(m.angle)), Float(sin(m.angle)), Float(m.alpha), Float(m.kind)))
                    page.setRenderPipelineState(sign)
                    page.setVertexBytes(&look, length: MemoryLayout<Sign>.stride, index: 0)
                    page.setVertexBytes(&last, length: MemoryLayout<View>.stride, index: 1)
                    page.setFragmentTexture(signs, index: 0)
                    page.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
                }
            }
        }
        pin(behind: true)
        page.setRenderPipelineState(finish)
        var corner = paperCut?.uniforms(scale: pixels) ?? (SIMD4<Float>.zero, SIMD4<Float>.zero)
        page.setFragmentBytes(&corner, length: MemoryLayout.size(ofValue: corner), index: 2)
        page.setFragmentBytes(&last, length: MemoryLayout<View>.stride, index: 0)
        page.setFragmentBytes(pools, length: MemoryLayout<Pool>.stride * pools.count, index: 1)
        page.setFragmentTexture(easel.clean, index: 0)
        page.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 3)
        pin(behind: false)
        page.endEncoding()
        if !device.hasUnifiedMemory, let copy = commands.makeBlitCommandEncoder() {
            copy.synchronize(resource: canvas.texture)
            copy.endEncoding()
        }
        drawings += 1
        if let completion {
            commands.addCompletedHandler { buffer in
                let succeeded = buffer.status == .completed
                DispatchQueue.main.async { completion(succeeded) }
            }
            commands.commit()
            return true
        }
        commands.commit()
        commands.waitUntilCompleted()
        return commands.status == .completed
    }

    /// A finished picture of one moment, with his root in the usual place. He is a little
    /// smaller in it than a cell would allow, or a flung tail would not fit.
    func still(
        _ model: CatModel, _ clip: Clip, phase: Double, yaw: Double, side: Int, outline: Bool = true
    ) -> CGImage? {
        guard side > 0, let canvas = canvas(wide: side, high: side) else { return nil }
        let size = Double(side) / 1.54 * 0.9
        let p = model.portrait(clip, phase: phase, yaw: yaw, size: size)
        guard
            draw(
                model, p, on: canvas,
                root: CGPoint(x: Double(side) / 2, y: Double(side) * sc_pivot_y()), pixels: 1, outline: outline)
        else { return nil }
        return Self.image(canvas)
    }
    static func image(_ canvas: Canvas) -> CGImage? {
        let s = canvas.surface
        s.lock(options: .readOnly, seed: nil)
        defer { s.unlock(options: .readOnly, seed: nil) }
        let row = s.bytesPerRow
        let data = Data(bytes: s.baseAddress, count: row * canvas.high)
        guard let source = CGDataProvider(data: data as CFData),
            let space = CGColorSpace(name: CGColorSpace.sRGB)
        else { return nil }
        return CGImage(
            width: canvas.wide, height: canvas.high, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: row,
            space: space,
            bitmapInfo: CGBitmapInfo(
                rawValue: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue),
            provider: source, decode: nil, shouldInterpolate: true, intent: .defaultIntent)
    }

    // Colours are used as they are stored, the way they appear on screen.
    private static let source = """
        #include <metal_stdlib>
        using namespace metal;
        struct View { float4 turn, place, area, line, shape, lidL, lidR, socket; };
        struct Paint { float4 colour; uint kind, picture; uint2 room, extra; uint feature; float muzzleTone, muzzleScale, noseScale, detailWidth; };
        struct Face { float pupil, glint, joy, jaw, articulation; };
        struct Pool { float4 at, weight; };
        struct Sign { float4 at, look; };
        struct Rest {
            float3 position [[attribute(0)]]; float3 normal [[attribute(1)]]; float2 uv [[attribute(2)]];
            uint4 bones [[attribute(3)]]; float4 weights [[attribute(4)]];
        };
        struct Posed { float4 position [[position]]; float3 normal; float2 uv; float3 dye; float3 rest; float tail; float4 ink; };

        vertex Posed poseVertex(Rest v [[stage_in]], constant View &view [[buffer(1)]],
                                constant float4 *skin [[buffer(2)]], device const float2 *maps [[buffer(3)]],
                                device const uchar4 *ink [[buffer(4)]], constant uint &painted [[buffer(5)]],
                                uint index [[vertex_id]]) {
            float4 a = 0, b = 0, c = 0;
            for (int i = 0; i < 4; i++) {
                const uint k = v.bones[i] * 3;
                a += skin[k] * v.weights[i];
                b += skin[k + 1] * v.weights[i];
                c += skin[k + 2] * v.weights[i];
            }
            float3 fitted = v.position;
            const uint mainBone = v.bones.x;
            // Tiny dormant props can otherwise leave a one-sample speck
            // which the outline pass then enlarges.
            if (mainBone>=43 && mainBone<=47 && dot(a.xyz,a.xyz)<.0004) {
                Posed hidden={};
                hidden.position=float4(2.,2.,0.,1.);
                return hidden;
            }
            if ((mainBone>=5 && mainBone<=16) || mainBone>=48) {
                fitted.x *= view.shape.y;
                if (view.area.w>0 && (mainBone==5 || (mainBone>=48 && mainBone<=50))) {
                    // Pull the bridge forward with the button nose. The
                    // cheek, eyes, ears and jaw pivot stay in place.
                    float snout = smoothstep(1.09,view.area.z-.075,-fitted.y);
                    snout *= 1.-smoothstep(1.396,1.53,fitted.z);
                    fitted.y -= view.area.w*snout;
                }
                if (view.shape.x>0 && (mainBone==7 || mainBone==12)) {
                    float ear = smoothstep(1.84,2.3,v.position.z)*v.weights.x;
                    if (view.shape.x==1) fitted.z -= .17*ear;
                    if (view.shape.x==2) fitted.z += .115*ear;
                    if (view.shape.x==3) {
                        fitted.x += sign(v.position.x)*.139*ear;
                        fitted.z -= .07*ear;
                    }
                }
            } else if (view.shape.z>0 && mainBone>=31 && mainBone<=42) {
                float arc=dot(float4(v.bones),v.weights)-31;
                // Brush has one soft crest. Keep the tip narrower than
                // Plume, including when it sits on top of a fluffy coat.
                float brush=.016+.077*smoothstep(0.,4.9,arc)*(1.-smoothstep(5.6,11.,arc));
                float amount=view.shape.z==1 ? -.027 : view.shape.z==2
                    ? .098*smoothstep(0.,5.,arc) : brush;
                fitted += normalize(v.normal)*amount;
            }
            if (view.socket.w > 0. && v.uv.y < -1.5) {
                float u = saturate(-v.uv.y - 2.);
                float wave = 6.2831853*(view.socket.w-1.) - 3.8*u + 2.4*v.position.x;
                fitted.z += .054*u*sin(wave);
                fitted.x += .042*u*u*cos(wave);
                fitted.y += .025*u*sin(wave+.8);
            }
            const float4 rest = float4(fitted, 1);
            float3 p = float3(dot(a, rest), dot(b, rest), dot(c, rest));
            float2 tex=float2(v.uv.x,1.-v.uv.y);
            float closing=0.;
            bool lens=mainBone==8 || mainBone==9 || mainBone==13 || mainBone==14;
            if (view.lidL.x>0. && lens) {
                // Compare the Eye and Head vertical axes. Body squash and the
                // balloon trick scale both, while a wink closes only one lens.
                uint k=v.position.x>0. ? 24 : 39;
                float3 hx=float3(skin[15].x,skin[16].x,skin[17].x);
                float3 hy=float3(skin[15].y,skin[16].y,skin[17].y);
                float3 hz=float3(skin[15].z,skin[16].z,skin[17].z);
                float h=length(float3(skin[k].z,skin[k+1].z,skin[k+2].z))/max(1.e-6,length(hz));
                bool bunny=view.lidL.x>1.5;
                float3 axis=sign(v.position.x)*(bunny ? .515 : .390)*normalize(hx)-(bunny ? .857 : .921)*normalize(hy);
                float3 camera=float3(-view.turn.yx*view.turn.z,view.turn.w);
                float facing=dot(axis,camera);
                if (h<.96) {
                    float opening=smoothstep(.37,.977,h);
                    float tuck=1.-opening;
                    closing=1.-smoothstep(.409,.711,h);
                    float2 uv=(v.position.xz-float2(sign(v.position.x)*view.socket.x,view.socket.y))
                              /(float2(bunny ? .1406 : .146,.148)*view.socket.z);
                    float x=uv.x;
                    float v0=(v.position.z-view.socket.y)/view.socket.z;
                    float crown=.025-.052*saturate(x*x);
                    // Follow the sockets as each amber disk narrows into the
                    // crescent. The rim and glints close on the same frame.
                    float3 q=fitted;
                    q.x-=view.shape.y*.0185*x*tuck*view.socket.z;
                    q.z=view.socket.y+view.socket.z*(v0*(.122+.878*opening)+crown*tuck);
                    float radius=length(uv);
                    float depth=.039-.027*radius*radius-.023*smoothstep(.98,1.12,radius);
                    q.y+=tuck*(depth-.031+.105*v0-.77*v0*v0-.008*x*sign(q.x));
                    float3 onFace=hx*q.x+hy*q.y+hz*q.z+float3(skin[15].w,skin[16].w,skin[17].w);
                    p=mix(p,onFace,1.-smoothstep(.535,.96,h));
                    tex.y=.5+(tex.y-.5)*mix(1.,opening,.14);
                }
                // The far socket faces sideways before the cheek hides it. Narrow
                // both iris and rim along the curved cheek during that interval.
                // Keep the rear tuck when the whole head turns away.
                float front=smoothstep(.04,.34,-dot(normalize(hy),camera));
                float edge=front*(1.-smoothstep(.02,.55,facing));
                float side=sign(v.position.x);
                float across=v.position.x-side*view.socket.x;
                float3 tangent=hx*view.shape.y+hy*side*(bunny ? .36 : .30);
                p-=edge*(tangent*(.43*across)+hx*(view.shape.y*side*.060));
                // A running head pitches down, reducing the view cosine even
                // on a shallow turn. Use the head up axis to account for that.
                float pitch=smoothstep(.24,.585,abs(dot(normalize(hz),camera)));
                float tuck=1.-smoothstep(.07,.462,facing+(.33+.11*pitch)*front);
                p+=hy*(.016*(1.-pitch)*edge+.142*tuck);
            }
            const float3 n = float3(dot(cross(b.xyz, c.xyz), v.normal), dot(cross(c.xyz, a.xyz), v.normal),
                                    dot(cross(a.xyz, b.xyz), v.normal));
            const float2 q = float2(p.x * view.turn.x - p.y * view.turn.y, p.x * view.turn.y + p.y * view.turn.x);
            const float2 m = float2(n.x * view.turn.x - n.y * view.turn.y, n.x * view.turn.y + n.y * view.turn.x);
            const float up = p.z * view.turn.z + q.y * view.turn.w;
            const float nearer = p.z * view.turn.w - q.y * view.turn.z;
            const float2 at = view.place.xy + float2(q.x, -up) * view.place.z;
            Posed out;
            out.position = float4(at / view.area.xy * float2(2, -2) + float2(-1, 1), 0.5 - nearer / 12, 1);
            out.normal = float3(m.x, n.z * view.turn.z + m.y * view.turn.w, n.z * view.turn.w - m.y * view.turn.z);
            out.rest = v.position;
            out.ink = painted ? float4(ink[index]) / 255.0 : float4(0.);
            // Weighted joint position follows the arc as the tail bends. A bobtail
            // uses its own skinned length, even with the full twelve-bone rig.
            out.tail = view.shape.w>0 ? saturate((dot(float4(v.bones),v.weights)-30.8)/max(1.,view.shape.w-0.82)) : 0.;
            out.uv = view.shape.w < 0 ? maps[index] : tex;
            const float red = floor(v.uv.x / 256);
            out.dye = float3(red, v.uv.x - red * 256, v.uv.y) / 255;
            if (view.lidL.x>0. && lens) {
                // Eye and rim runs have no fur dye or tail coordinate.
                // Carry their local lid colour and coverage in those slots.
                out.dye=v.position.x>0. ? view.lidL.yzw : view.lidR.yzw;
                out.tail=closing;
            }
            return out;
        }
        float3 dyedFur(float3 original, float3 pigment, float3 tint, float3 n, uint group) {
            float v = dot(pigment, float3(0.30,0.55,0.15));
            float chroma = max(pigment.r, max(pigment.g, pigment.b))-min(pigment.r, min(pigment.g, pigment.b));
            float shade = 0.78 + 0.22*saturate(dot(n,float3(-0.38,0.61,0.67))+.28);
            float edge = pow(saturate(1-n.z), 2.6);
            float3 fresh = tint*shade + 0.08*edge;
            if (group == 10) {
                // Keep stripes, but tint spots and pale patches as one alien coat.
                float3 tone = mix(float3(.15,.38,.31),tint,smoothstep(.06,.55,v));
                tone = mix(tone,float3(.72,1.,.74),.56*smoothstep(.69,.98,v));
                return tone*shade+.08*edge;
            }
            if (group == 1) return fresh;
            // Preserve ear linings, socks, points, stripes and markings.
            if (group == 2) return mix(fresh * (0.36+0.64*v), original, smoothstep(.065,.185,pigment.r-pigment.g));
            if (group == 3) return mix(fresh * (.75+.58*v), original, smoothstep(.43,.82,v));
            if (group == 4) return mix(original, fresh, smoothstep(.27,.89,v));
            if (group == 5) return mix(original, fresh, smoothstep(.27,.63,chroma)*smoothstep(.49,.77,pigment.r));
            // Keep tan points and brows, the Bengal's dark rosettes and the Fold's pale bib.
            if (group == 7) return mix(fresh*(.76+.72*v), original, smoothstep(.14,.35,chroma));
            if (group == 8) return mix(original, fresh*(.46+.77*v), smoothstep(.28,.68,v)*smoothstep(.11,.31,chroma));
            if (group == 9) return mix(original, fresh*(.44+.68*v), smoothstep(.06,.26,chroma));
            return mix(original, fresh * (.42+.82*v), smoothstep(.22,.54,chroma));
        }
        // Cut the cloth in rest space, so it follows the fur exactly as the
        // shoulders and paws move. The seam follows the lower point of the scarf.
        float3 fabric(float3 base, float3 at, float3 normal, uint choice) {
            float3 dye = float3((choice>>24)&255,(choice>>16)&255,(choice>>8)&255)/255;
            uint kind=choice&15, pattern=(choice>>4)&15;
            float slope=at.z-.774-.73*(at.y+.93)-.17*at.x*at.x;
            float drape=kind==2 ? .30*saturate(1-abs(at.x)/.42)*smoothstep(.56,.76,-at.y) : 0;
            float width=kind==2 ? .105 : kind==4 ? .139 : .079;
            float hem=min(width-slope,slope+width+drape);
            float aa=clamp(fwidth(hem),.003,.04);
            float3 cloth=dye*(.77+.24*saturate(dot(normal,float3(-.42,.57,.73))+.41));
            float stitch=0;
            if(pattern==1) stitch=1-smoothstep(.006,.012+aa*.65,abs(hem-.039));
            if(pattern==2) {
                // Twenty in a row around the neck, and every other row between them.
                // The chest leans away under the chin, which would press them flat.
                // So the distance to the middle of a dot is measured the way it is seen.
                float2 from=float2(at.x,-.5-at.y);
                float2 on=float2(atan2(from.x,from.y)*3.1831,slope*4.2+.5);
                float2 off=fract(float2(on.x+floor(on.y)*.5,on.y))-.5;
                float3 p=dfdx(at), q=dfdy(at);
                float3 across=3.1831*float3(from.y,from.x,0)/(dot(from,from)+1e-6);
                float3 down=4.2*float3(-.34*at.x,-.73,1);
                float2 a=float2(dot(p,across),dot(p,down)), b=float2(dot(q,across),dot(q,down));
                float2 away=float2(off.x*b.y-off.y*b.x,off.y*a.x-off.x*a.y)/(abs(a.x*b.y-a.y*b.x)+1e-9);
                float e=dot(p,p), f=dot(p,q), g=dot(q,q);
                float pixel=sqrt(max(1e-9,.5*(e+g-sqrt((e-g)*(e-g)+4*f*f))));
                stitch=1-smoothstep(.024-pixel*.5,.024+pixel*.7,length(away)*pixel);
            }
            if(pattern>=3) {
                float along=atan2(at.x,-.5-at.y);
                if (pattern==3) {
                    float a=smoothstep(-.08,.11,sin(12*along));
                    float b=smoothstep(-.10,.10,sin(39*slope));
                    cloth*=.63+.37*a;
                    stitch=.55*b+.32*a*b;
                } else {
                    float zig=abs(fract(along*1.91)-.5)*.21;
                    stitch=1-smoothstep(.018,.029+aa,abs(slope+zig-.049));
                }
            }
            cloth=mix(cloth,float3(1,.963,.845),.88*stitch);
            cloth*=.8+.20*smoothstep(.00,.039,hem);
            return mix(base,cloth,smoothstep(-aa*.5,aa*.5,hem));
        }
        float3 rgb24(uint code) {
            return float3((code>>16)&255,(code>>8)&255,code&255)/255.0;
        }
        float stroke(float value, float halfWidth) {
            float aa = clamp(fwidth(value)*.57,.001,.034);
            return 1-smoothstep(halfWidth-aa,halfWidth+aa,abs(value));
        }
        float3 marking(float3 fur,float3 p,float3 n,uint choice) {
            uint part=(choice>>4)&15, kind=choice&15;
            float x=abs(p.x), y=p.y, z=p.z;
            float amount=0;
            if(kind==1) {
                if (part==0) amount=1-smoothstep(.303,.331,z+.048*sin(8*p.x+4*y));
                if (part==1) amount=smoothstep(2.045,2.078,z);
            } else if(kind==2) {
                if (part==2) {
                    float width=.072+.228*saturate((1.41-z)*4.1)+.034*sin(z*8.1);
                    amount=(1-smoothstep(width-.014,width+.014,x))*smoothstep(.86,1.,-y)
                           *(1-smoothstep(1.69,1.81,z));
                }
                if(part==0) amount=smoothstep(.62,.82,-y)*(1-smoothstep(.19,.28,x));
            } else {
                float2 uv=float2(y,z)*float2(2.5,2.2);
                uv.x+=.38*floor(uv.y);
                float a=length((fract(uv+.3)-.5)*float2(1,1.19));
                if(part==0) amount=(1-smoothstep(.21,.25,a))*smoothstep(.26,.40,x);
                if(part==2) amount=(1-smoothstep(.112,.145,length(float2(x-.36,z-1.2))))*smoothstep(.91,1.16,-y);
                if(part==1) amount=smoothstep(.13,.25,sin((z+y*.43)*16.));
            }
            float lit=.81+.2*saturate(dot(n,float3(-.38,.61,.67))+.23);
            return mix(fur,rgb24(choice>>8)*lit,amount);
        }
        // Pattern pieces are laid out on the rest mesh. The neck, torso
        // and sleeves follow exactly the same weighted joints as the fur.
        float3 clothes(float3 fur,float3 p,float3 n,uint choice) {
            uint cut=choice&255;
            float3 dye=rgb24(choice>>8);
            float3 milk=float3(1,.966,.866), accent=float3(.93,.205,.235);
            float x=abs(p.x), y=p.y, z=p.z;
            float chest=smoothstep(.26,.53,-y);
            float cuff=z-(cut==5 ? .445 : .392);
            float end=.45-y+.102*(z-.9);
            float side=smoothstep(.18,.42,y);
            float lower=mix(cuff,z-.71,side);
            float hem=min(lower,end);
            float seam=z-.785-.73*(y+.93)-.17*x*x;
            float neck=-seam+.135;
            float edge=min(hem,neck);
            float aa=clamp(fwidth(edge),.003,.032);
            float3 c=dye;
            float rib=stroke(hem-.049,.012);
            float front=smoothstep(.60,.87,-y);
            float sleeve=1-smoothstep(.70,.91,z-.06*front);
            if(cut==1) {
                float courses=-y+z*.50;
                float stripe=sin(20*courses+.8);
                c=mix(dye,milk,.91*smoothstep(.38,.57,stripe));
                c=mix(c,dye*.85,1-smoothstep(.09,.113,edge));
                c*=.97+.03*cos(x*89+z*6)*cos(y*74);
            } else if(cut==2) {
                c=mix(dye,milk,sleeve);
                c=mix(c,dye,1-smoothstep(.095,.113,edge));
                c=mix(c,milk,max(rib,stroke(neck-.064,.014)));
                c=mix(c,milk,front*stroke(x,.028));
                float badge=length(float2(p.x+.215,z-.716));
                c=mix(c,milk,(1-smoothstep(.084,.101,badge))*front);
            } else if(cut==3) {
                float strap=stroke(x-.23,.059);
                float bib=(1-smoothstep(.26,.29,x))*front*(1-smoothstep(.73,.75,z));
                float trousers=smoothstep(-.042,.008,y);
                float denim=max(max(trousers,bib),strap*smoothstep(.70,.83,z));
                c=mix(milk,dye,denim);
                c=mix(c,milk,.7*stroke(y-.109,.009)*denim);
                c=mix(c,float3(1,.73,.18),front*(1-smoothstep(.031,.049,length(float2(x-.226,z-.746)))));
            } else if(cut==4) {
                float band=sin(26*(z*.65-y*.78));
                c=mix(milk,dye,smoothstep(.05,.28,band));
                float collar=neck-.24-.16*front*saturate(1-x*2.8);
                c=mix(c,dye,1-smoothstep(-.01,.012,collar));
                c=mix(c,milk,stroke(collar+.05,.013));
                c=mix(c,accent,front*stroke(x,.066)*(1-smoothstep(.76,.93,z)));
            } else if(cut==5) {
                c=mix(dye,dye*.64,front*stroke(x,.018));
                c=mix(c,milk,max(stroke(end-.13,.045),stroke(cuff-.10,.027)*chest));
                float stud=length(float2(p.x-.049,(fract((z+.027)*6.)-.5)/6.));
                c=mix(c,float3(.18,.16,.24),front*(1-smoothstep(.022,.037,stud)));
            } else if(cut==6) {
                float bib=x-.48*(z-.441);
                c=mix(dye,milk,front*(1-smoothstep(-.01,.01,bib)));
                c=mix(c,dye*1.58,front*stroke(bib-.05,.039));
                c=mix(c,milk,max(stroke(cuff-.044,.032)*chest,stroke(end-.06,.013)));
                float button=length(float2(p.x,(fract((z+.015)*8.)-.5)/8.));
                c=mix(c,float3(.98,.63,.18),front*(1-smoothstep(.021,.034,button)));
            } else if(cut==7) {
                float band=sin(17*(y-.28*z)+.83);
                c=mix(dye,float3(.155,.117,.155),smoothstep(-.18,.19,band));
                c=mix(c,dye,1-smoothstep(.092,.11,edge));
                c=mix(c,milk,max(rib,stroke(neck-.048,.014)));
            } else if(cut==8) {
                float2 q=float2((y-.28*z)*3.38,(z+x*.81)*3.21);
                float2 f=fract(q+float2(.5*floor(q.y),0))-.5;
                float r=length(f);
                float radius=.24+.079*cos(5*atan2(f.x,f.y));
                float stars=1-smoothstep(radius-.013,radius+.041,r);
                c=mix(dye,mix(milk,float3(1,.81,.39),step(1.,fmod(abs(floor(q.y)),2.))),stars);
                c=mix(c,milk,max(stroke(neck-.045,.022),stroke(hem-.046,.024)));
            } else if(cut==9) {
                float2 point=float2((y-.28*z)*2.55,(z+.45*x)*3.3);
                float2 diamond=abs(fract(point)-.5);
                float k=diamond.x+diamond.y;
                c=mix(dye*.68,mix(dye,milk,.54),smoothstep(.48,.52,k));
                c=mix(c,milk,stroke(abs(diamond.x-diamond.y),.023));
                c=mix(c,milk,sleeve);
                c=mix(c,dye,1-smoothstep(.072,.094,edge));
            } else if(cut==10) {
                float belt=y-.31*z+.45;
                c=mix(dye,dye*.46,max(stroke(belt,.049),front*stroke(x,.035)));
                float flap=max(abs(y-.103)-.151,abs(z-.942)-.107);
                c=mix(c,dye*.72,1-smoothstep(-.005,.013,flap));
                c=mix(c,milk,stroke(flap+.023,.008));
                c=mix(c,float3(1,.775,.22),1-smoothstep(.023,.042,length(float2(y-.103,z-.942))));
                c=mix(c,milk,stroke(hem-.06,.013));
            } else if (cut==11) {
                float a=smoothstep(-.22,.22,sin(34.*(y-.31*z)));
                float b=smoothstep(-.22,.22,sin(34.*(z+x*.56)));
                c=mix(dye,milk,.5*(a+b));
                c=mix(c,dye,1-smoothstep(.072,.092,edge));
                c=mix(c,milk,max(rib,stroke(neck-.038,.011)));
            } else if(cut==12 || cut==14) {
                float trim = 1.-smoothstep(.088,.112,hem);
                float band=y-.25*z+.22;
                float buckle=max(abs(band)-.066,abs(z-1.023)-.087);
                if(cut==12) {
                    c=mix(dye,milk,max(trim,max(front*stroke(x,.077),1.-smoothstep(.108,.144,neck))));
                } else {
                    float points=neck-.209-.102*cos(29*x+18*y);
                    c=mix(dye,accent,max(trim,1-smoothstep(-.014,.012,points)));
                    c=mix(c,float3(1,.74,.21),stroke(points,.014));
                }
                c=mix(c,float3(.17,.102,.135),stroke(band,.082));
                c=mix(c,float3(1,.72,.115),stroke(buckle,.022));
                float button=length(float2(p.x,(fract(z*7.)-.5)/7.));
                c=mix(c,float3(1,.69,.163),front*(1-smoothstep(.027,.042,button)));
            } else if(cut==13) {
                float u=.32*z-y, v=z+.48*x;
                float2 tile=fract(float2(u*3.1,v*2.66))-.5;
                float a=atan2(tile.y,tile.x);
                float f=length(tile);
                float star=stroke(f*sin(3*a),.045)*(1.-smoothstep(.31,.37,f));
                float tips=stroke(f-.22,.023)*stroke(f*sin(3*a),.088);
                c=mix(dye,milk,max(tips,star));
                c=mix(c,dye,1.-smoothstep(.12,.16,edge));
                c=mix(c,milk,max(stroke(edge-.047,.020),stroke(edge-.116,.011)));
            } else if(cut==15) {
                c=mix(dye,float3(.23,.43,.64),stroke(hem-.074,.032));
                float coal=length(float2(p.x,(fract((z+.04)*5.7)-.5)/5.7));
                c=mix(c,float3(.12,.105,.153),front*(1.-smoothstep(.048,.062,coal)));
            } else if(cut==16) {
                float icing=stroke(edge-.071-.023*sin(46*(x+y)),.033);
                c=mix(dye,milk,max(icing,stroke(y-.28*z+.53+.036*cos(27*x+21*z),.023)));
                float sweet=length(float2(p.x,(fract((z+.04)*5.7)-.5)/5.7));
                float3 candy=z>.714?accent:z>.532?float3(.13,.76,.69):float3(1,.75,.19);
                c=mix(c,candy,front*(1.-smoothstep(.049,.064,sweet)));
            } else if(cut==17) {
                float turn=3.28*(y-.28*z+.061*cos(11*x+8*z));
                float strand=fract(turn)-.5;
                float along=5.8*(z+.62*x);
                float bulb=length(float2(strand,0.56*(fract(along)-.5)));
                c=mix(dye,milk,stroke(strand,.049));
                float tone=fmod(abs(floor(along)+floor(turn)),3.);
                float3 light=tone<1?float3(1,.8,.14):tone<2?float3(1,.16,.24):float3(.46,.88,1);
                c=mix(c,light,1.-smoothstep(.112,.147,bulb));
                c=mix(c,float3(1,.8,.17),stroke(edge-.041,.021));
            } else if(cut==18) {
                // Cafe apron with a bib, two straps and a tied waist.
                float weft=smoothstep(.05,.33,cos(23.*(z-.31*y)));
                c=mix(milk,mix(dye,milk,.69),weft);
                float stripe=stroke(x-.222,.042)*smoothstep(.72,.82,z);
                float bib=max((1.-smoothstep(.254,.271,x))*chest,
                              (1.-smoothstep(.69,.72,z))*chest);
                float band=stroke(y-.24*z+.251,.068);
                c=mix(c,dye,max(max(stripe,bib),band));
                c=mix(c,milk,stroke(z-.595+.4*x*x,.017)*bib);
                float button=length(float2(x-.215,z-.761));
                c=mix(c,float3(1,.70,.15),front*(1.-smoothstep(.03,.044,button)));
            } else if(cut==19) {
                // Diagonal courier sash, bound seams and brass buttons.
                c=mix(dye,dye*.69,stroke(p.x,.016)*front);
                c=mix(c,milk,stroke(hem-.067,.023));
                float button=length(float2(p.x+.048,(fract((z-.02)*6.)-.5)/6.));
                c=mix(c,float3(1,.77,.28),front*(1.-smoothstep(.022,.037,button)));
                float strap=stroke(z-.76+p.x*.78-.088*y,.086);
                c=mix(c,float3(.63,.285,.122),strap);
                c=mix(c,float3(1,.788,.46),stroke(abs(z-.76+p.x*.78-.088*y)-.065,.007));
            } else if(cut==20) {
                float u=(p.x+1.35*y)*8.2;
                float j=floor(u);
                float bar=1.-smoothstep(.24,.34,abs(fract(u)-.5));
                float peak=.78+.193*cos(j*5.16)+.079*cos(j*2.93);
                bar*=smoothstep(.546,.568,z)*(1.-smoothstep(peak,peak+.026,z));
                float3 neon=mix(float3(.225,.898,.978),float3(1.,.229,.532),saturate((z-.55)*2.75));
                c=mix(dye,neon,bar);
                c=mix(c,milk,stroke(hem-.053,.013));
                c=mix(c,float3(1.,.333,.51),stroke(hem-.092,.014));
            } else if(cut==21 || cut==22) {
                // Project on the three local planes of the unposed skin.
                // A flower on the flank should stay round even in profile.
                float3 axes=abs(cross(dfdx(p),dfdy(p)));
                axes/=max(.00000001,max(axes.x,max(axes.y,axes.z)));
                axes*=axes;
                axes*=axes;
                axes*=axes;
                axes/=max(.00001,axes.x+axes.y+axes.z);
                float3 ground=cut==21 ? dye : dye*(.84+.151*cos(10.*(p.x-.93*y)+z*4.));
                c=ground;
                for(int k=0;k<3;++k) {
                    float2 uv=(k==0 ? p.yz : k==1 ? p.xz : p.xy)*3.14+float2(.13,.37);
                    uv.x+=.50*floor(uv.y);
                    float2 a=fract(uv)-.5;
                    float r=length(a);
                    float aaPrint=clamp(.59*fwidth(r),.036,.148);
                    float3 swatch;
                    if(cut==21) {
                        float petals=.215+.065*cos(5.*atan2(a.y,a.x));
                        float3 ivory=mix(milk,float3(1.,.618,.70),step(0.,cos(floor(uv.x)*7.+floor(uv.y)*2.)));
                        swatch=mix(ground,ivory,1.-smoothstep(petals-aaPrint,petals+aaPrint,r));
                        swatch=mix(swatch,float3(1.,.695,.10),1.-smoothstep(.069,.119,r));
                    } else {
                        float star=.25-.515*sqrt(abs(a.x*a.y));
                        swatch=mix(ground,milk,1.-smoothstep(star-aaPrint,star+aaPrint,r));
                    }
                    c+=(swatch-ground)*axes[k];
                }
                if(cut==21) {
                    c=mix(c,milk,stroke(edge-.046,.024));
                } else {
                    float trail=z-.826+.50*p.x+.224*cos(2.*y);
                    c=mix(c,float3(.92,.48,.929),stroke(trail+.058,.019));
                    c=mix(c,float3(1.,.764,.25),stroke(trail,.039));
                    c=mix(c,milk,stroke(hem-.043,.017));
                }
            } else if(cut==23) {
                float ribbing=cos(34.*(z-.43*y-.131*x*x));
                c=dye*(.901+.092*ribbing);
                c=mix(c,dye*.60,1.-smoothstep(-.96,-.73,ribbing));
                c=mix(c,float3(.157,.24,.274),1.-smoothstep(.113,.137,edge));
                c=mix(c,milk,max(front*stroke(x,.02),stroke(edge-.068,.014)));
            } else if(cut==24) {
                // Satin dinner jacket. Folded ink lapels edged in gold, an
                // ivory shirt and double piping that follows the sleeve cut.
                float3 velvet=float3(.10,.066,.184);
                float3 foil=float3(1.,.84,.38);
                float fold=.5+.5*cos(15.*(p.x+.55*y-.33*z));
                float sheen=pow(saturate(dot(n,float3(-.24,.38,.885))),9.);
                c=mix(dye*(.83+.16*fold),milk,.36*sheen);
                float bib=x-.51*(z-.476);
                float notch=smoothstep(.70,.73,z)*(1.-smoothstep(.73,.788,z));
                float lapel=bib-.099+.053*notch;
                c=mix(c,velvet,front*(1.-smoothstep(-.014,.014,lapel)));
                c=mix(c,foil,front*stroke(lapel,.012));
                c=mix(c,milk,front*(1.-smoothstep(-.017,.015,bib)));
                float stud=length(float2(p.x,fract((z-.012)*8.)*.125-.0625));
                c=mix(c,velvet,(1.-smoothstep(.014,.029,stud))*front);
                c=mix(c,velvet,max(1.-smoothstep(.083,.102,hem),stroke(neck-.031,.028)));
                c=mix(c,foil,max(stroke(hem-.041,.012),stroke(hem-.113,.01)));
                float2 facet=abs(fract(float2(4.*(y-.32*z),4.*(z+.25*x)))-.5);
                float glint=.14-facet.x-facet.y+.052*abs(facet.x-facet.y);
                c=mix(c,milk,.83*smoothstep(-.032,.04,glint)*(1.-front)*smoothstep(.14,.2,edge));
            }
            float lit=saturate(dot(n,float3(-.46,.60,.69))*.68+.36);
            c=(c*(.68+.36*lit)+.09*pow(saturate(1.-n.z),2.5))*(.76+.24*smoothstep(.0,.042,edge));
            if(cut==5) c+=.18*pow(lit,17.);
            return mix(fur,c,smoothstep(-aa*.5,aa*.5,edge));
        }
        // One soft cleft that stays put while the lower lip opens. The
        // unposed cheek coordinates move with the same skin as the eyes.
        float3 kitten(float3 fur, float3 at, float facing, constant Paint &paint, Face f, uint active) {
            float x=abs(at.x)/paint.muzzleScale, z=at.z;
            if (x>.17 || at.y>-.93 || z<1.01 || z>1.34) return fur;
            float grin=smoothstep(.20,.81,f.joy);
            bool bunny=paint.feature==6;
            float accent=bunny ? 1. : max(grin,smoothstep(.083,.29,f.jaw));
            float seen=accent*smoothstep(.074,.377,facing);
            bool paintedNose = paint.colour.w == 2.;
            bool customNose=abs(paint.noseScale-1.)>.0001;
            if(seen<.001 && !paintedNose && !customNose) return fur;

            float call=max(0.,f.articulation);
            float lick=max(0.,-f.articulation);
            float gap=smoothstep(.11,.99,f.jaw);
            float w=(bunny ? .073 : .085)+.010*grin-.011*call*gap;
            float u=min(x/w,1.);
            float pad=4.*(sqrt(u*u+.011)-.1049)*(1.-u);
            float sniff=bunny ? smoothstep(.0,.037,f.jaw)*(1.-gap) : 0.;
            // The rabbit's two cheek pads turn sharply into the chin.
            // Keep the opening and the tongue on their front hemisphere.
            float crest=bunny ? 1.254+.010*sniff : 1.226;
            float top=crest-(.016+.007*grin-.006*gap)*pad+(.004+.007*grin-.008*gap)*u*u;
            float width=.0105-.005*u*u*u*u;
            float aa=clamp(.49*fwidth(z)+.08*fwidth(at.x),.002,.029);
            float edge=max(0.,x-w);
            float lip=length(float2(edge,z-top))-width;
            float curve=pow(max(0.,1.-u*u),.67);
            float depthAtCentre=bunny ? .072+.005*call : .106+.012*call;
            float lower=mix(top,crest+.004-(depthAtCentre+.004)*curve,gap);
            float bowl=max(z-top,lower-z);
            float dist=min(lip,max(x-w,bowl-.004));

            // A small rounded triangular nose with a short centre seam.
            float y=(z-(crest+.037+.004*sniff))/paint.noseScale;
            float nx=abs(at.x)/paint.noseScale;
            if (bunny) y*=.78;
            float nostril=max(y-.011+6.*nx*nx,.724*nx-.767*y-.014);
            if (bunny) nostril-=.007+.003*sniff;
            nostril=max(nostril,length(float2(nx*.56,y))-.018);
            float bridge=length(float2(x,max(0.,abs(z-crest-.014)-.014)))-.007;
            if ((active&2u)!=0u) {
                nostril=1.; bridge=1.; customNose=false; paintedNose=false;
            }
            if ((active&4u)!=0u) {dist=1.;bridge=1.;}
            dist=min(dist,min(nostril,bridge));
            // A single contrast choice for the whole mouth. Following each
            // texel of a split coat can make one lip vanish on a turn.
            float dark=paint.muzzleTone<.42 ? 1. : 0.;
            float3 line=mix(float3(.156,.071,.117),float3(.96,.747,.586),dark);
            float3 nose=mix(float3(.435,.189,.248),float3(1.,.584,.548),dark);
            float3 color=mix(line,nose,1.-smoothstep(-aa,aa,nostril));
            float cavity=smoothstep(.026,.25,gap)*(1.-smoothstep(-aa,aa,bowl+.003));
            float3 depth=mix(float3(.158,.067,.112),float3(.329,.088,.158),dark);
            float h=.014+.047*gap;
            float tip=crest-(bunny ? .041 : .069)*gap+.017*lick-.008*call;
            float tongue=length(float2(x/(w*.62),(z-tip+h*.69)/(h*.69)))-1.;
            float soft=clamp(aa/h,.055,1.);
            float blush=(1.-smoothstep(-soft,soft,tongue))*smoothstep(.13,.46,gap);
            float3 pink=mix(float3(.935,.357,.426),float3(1.,.633,.635),smoothstep(0.,.05,tip-z));
            color=mix(color,depth,smoothstep(.005,.03,top-z)*gap);
            color=mix(color,mix(depth,pink,blush),cavity);
            if ((active&4u)!=0u) color=nose;
            float3 result = mix(fur,color,seen*(1.-smoothstep(-aa,aa,dist)));
            if(customNose && !paintedNose) {
                float a=(1.-smoothstep(-aa,aa,nostril))*smoothstep(.074,.377,facing);
                result=mix(result,pink,a);
            }
            if (paintedNose) {
                float shape = max(y-.019+5.*nx*nx,.68*nx-.76*y-.024);
                float coverage = (1.-smoothstep(-aa,aa,shape))*smoothstep(.074,.377,facing);
                result = mix(result,paint.colour.rgb*(.90+.10*saturate(.5+y*25.)),coverage);
            }
            return result;
        }
        // Fallback for a dog whose fitted mesh could not be loaded.
        float3 dogFallback(float3 fur, float3 at, float3 dye, float facing, constant Paint &paint, Face f) {
            float smile=smoothstep(.16,.84,f.joy);
            float visible=max(smile,smoothstep(.17,.385,f.jaw));
            float x=abs(at.x);
            if (visible<=0. || at.y>-.93 || x>.225 || at.z<1. || at.z>1.37) return fur;

            // A flattened oval at rest. Round the opening on a bark or howl,
            // lifting the corners independently on a pant.
            float open=smoothstep(.255,.96,f.jaw);
            float call=max(0.,f.articulation)*smoothstep(.015,.32,f.jaw);
            float lick=max(0.,-f.articulation);
            float width=.106+.032*smile-.009*open;
            width=mix(width,.057+.019*open,call);
            float u=min(1.,x/width);
            float pad=4.*(sqrt(u*u+.008)-.08944)*(1.-u);
            float base=1.199;
            float seam=base+.024*u*u-.013*pad;
            float curve=base-.051+.061*u*u*u-.005*pad;
            float centre=mix(mix(seam,curve,open),base-.046*open,call);
            float height=mix(.014,.062,open);
            float2 q=float2(x/width,(at.z-centre)/height);
            float d=(length(q)-1.)*height;
            float aa=clamp(.56*fwidth(d),.002,.031);
            float coverage=1.-smoothstep(-aa,aa,d);

            // Choose the ink in constant light. Shading changes throughout
            // a turn, but a cream smile must stay cream on the same coat.
            float3 forward=float3(0,0,1);
            float3 coat=paint.room.x ? dyedFur(dye,dye,paint.colour.rgb,forward,paint.room.x) : dye;
            if (paint.extra.y) coat=marking(coat,at,forward,paint.extra.y);
            float value=dot(coat,float3(.32,.56,.12));
            float3 line=value<.32 ? float3(.99,.775,.564) : float3(.137,.068,.119);
            float3 inside=mix(float3(.37,.10,.174),float3(.127,.049,.087),smoothstep(.04,.29,value));
            float3 ink=mix(line,inside,smoothstep(.006,.24,open));

            // One soft arc rises on a lick and recedes during a howl.
            float tip=base+open*(-.036+.044*lick-.021*call-.091*u*u);
            float pink=(1.-smoothstep(tip-aa,tip+aa,at.z))*smoothstep(.14,.46,open);
            pink*=1.-smoothstep(-.013-aa,-.004+aa,d);
            float3 tongue=mix(float3(.929,.368,.435),float3(1.,.630,.639),smoothstep(0.,.052,tip-at.z));
            ink=mix(ink,tongue,pink);
            return mix(fur,ink,visible*coverage*smoothstep(.035,.235,facing));
        }
        struct SCInkMotion { float openL,openR,lookX,lookY,jaw,joy,pupil,articulation; };
        struct SCFaceFit { float eyeX,eyeZ,eyeScale,noseScale,muzzleScale; };
        // All textures are premultiplied RGBA8, top row first. Call on the unsplit
        // head surface using its fitted rest position before any legacy X scale.
        // Motion belongs to the raw portrait. Mask bits 1, 2 and 4 enable the
        // eyes, nose and mouth. Set the corresponding automatic bit only when
        // the current frame falls back to the base drawing.
        float4 layeredFace(float3 rest, float facing, SCInkMotion motion, SCFaceFit fit,
                           uint encoded, uint mask, uint automatic, texture2d<float> eyes,
                           texture2d<float> nose, texture2d<float> mouth, sampler s) {
            uint family=encoded&65535u, profile=encoded>>16;
            bool dog=family==1u, bunny=family==2u;
            float front=smoothstep(.738,.971,-rest.y)*smoothstep(.015,.215,facing);
            if (mask==0u || front<=0.) return float4(0.);
            float4 result=float4(0.);
            if ((mask&1u)!=0u) {
                bool moving=(automatic&1u)!=0u;
                float side=rest.x<0. ? -1. : 1.;
                float open=moving ? (side>0. ? motion.openL : motion.openR) : 1.;
                float close=1.-open;
                float2 size=float2(.448,.336)*fit.eyeScale;
                float2 center=float2(side*fit.eyeX,fit.eyeZ);
                if (moving) {
                    center+=float2(.017*motion.lookX,.017*motion.lookY-.009*close)*open;
                    size*=1.+.035*motion.pupil*open;
                }
                float axial=rest.x-center.x;
                if (profile==2u) axial=.724147*axial+side*.689646*(rest.y+1.2251765);
                else if (profile==3u) axial=.775051*axial+side*.631898*(rest.y+1.2128585);
                float x=axial/size.x;
                float arc=close*(.013-.258*x*x)+.004*close*motion.joy;
                float height=size.y*(.122+.878*open);
                float2 uv=float2(.5+x,.5+(center.y+arc-rest.z)/height);
                if (all(uv>=0.) && all(uv<=1.)) {
                    uv=clamp(uv,float2(.5/256.,.5/192.),float2(1.-.5/256.,1.-.5/192.));
                    uv.x=uv.x*.5+(side>0. ? .5 : 0.);
                    result=eyes.sample(s,uv,level(0.));
                }
                // As a blink finishes, carry the uppermost drawn ink through
                // to a single curved lid instead of squeezing iris pixels into it.
                if (close>.69) {
                    float d=abs(center.y+arc-rest.z);
                    float4 lid=float4(0.);
                    float edge=clamp(.58*fwidth(rest.z-arc),.001,.018);
                    float halfWidth=.0104*fit.eyeScale;
                    if (abs(x)<.5 && d<halfWidth+edge) {
                        float col=(side>0. ? .75 : .25)+x*.5;
                        for (int i=0;i<24;++i) {
                            float4 tap=eyes.sample(s,float2(col,(float(i)+.5)/24.),level(0.));
                            if (tap.a>lid.a) lid=tap;
                            if (lid.a>.95) break;
                        }
                        lid*=(1.-smoothstep(halfWidth-edge,halfWidth+edge,d))*
                             (1.-smoothstep(.24,.50,abs(x)));
                    }
                    result=mix(result,lid,smoothstep(.69,.958,close));
                }
            }
            if ((mask&4u)!=0u) {
                bool moving=(automatic&4u)!=0u;
                float jaw=moving ? smoothstep(.04,.94,motion.jaw) : 0.;
                float grin=moving ? motion.joy : 0.;
                float voice=max(0.,motion.articulation)*jaw;
                float width=(dog ? .397 : bunny ? .310 : .344)*fit.muzzleScale;
                float x=rest.x/(width*(1.+.095*grin-.165*voice));
                float center=dog ? 1.193 : bunny ? 1.217 : 1.191;
                float bowl=max(0.,1.-4.*x*x);
                center+=grin*(.016-.024*bowl)-jaw*(dog ? .028 : .034)*bowl;
                float height=.625*width*(1.+jaw*(.82+.26*voice)*bowl);
                float2 uv=float2(.5+x,.5+(center-rest.z)/height);
                if (all(uv>=0.) && all(uv<=1.)) {
                    uv=clamp(uv,float2(.5/256.,.5/160.),float2(1.-.5/256.,1.-.5/160.));
                    float4 c=mouth.sample(s,uv,level(0.));
                    result=c+result*(1.-c.a);
                }
            }
            if ((mask&2u)!=0u) {
                bool moving=(automatic&2u)!=0u;
                float center=dog ? 1.330 : bunny ? 1.291 : 1.263;
                float width=(dog ? .250 : bunny ? .158 : .152)*fit.noseScale;
                if (moving) {
                    center+=.005*motion.jaw+.003*motion.joy;
                    width*=1.+.044*motion.jaw;
                }
                float2 uv=.5+float2(rest.x,center-rest.z)/float2(width,.75*width);
                if (all(uv>=0.) && all(uv<=1.)) {
                    uv=clamp(uv,float2(.5/256.,.5/192.),float2(1.-.5/256.,1.-.5/192.));
                    float4 c=nose.sample(s,uv,level(0.));
                    result=c+result*(1.-c.a);
                }
            }
            return result*front;
        }

        fragment float4 paintFragment(Posed in [[stage_in]], constant Paint &paint [[buffer(0)]],
                                      constant Face &feeling [[buffer(1)]],
                                      constant uint4 &featureFlags [[buffer(2)]],
                                      constant SCInkMotion &inkMotion [[buffer(3)]],
                                      constant SCFaceFit &faceFit [[buffer(4)]],
                                      texture2d<float> paintedEyes [[texture(2)]],
                                      texture2d<float> paintedNose [[texture(3)]],
                                      texture2d<float> paintedMouth [[texture(4)]],
                                      texture2d<float> detail [[texture(1)]],
                                      texture2d<float> picture [[texture(0)]], sampler s [[sampler(0)]]) {
            if (paint.kind == 0 || paint.kind == 3) {
                const float3 n = normalize(in.normal);
                const float3 light = picture.sample(s, float2(n.x * 0.5 + 0.5, 0.5 - n.y * 0.5)).rgb;
                float3 fur=paint.kind==3 ? light*in.dye : light;
                if (paint.kind == 0 && paint.room.x == 11)
                    fur += in.dye*(.78+.22*saturate(dot(n,float3(-.38,.61,.67))+.28));
                else if (paint.room.x) fur=dyedFur(fur,in.dye,paint.colour.rgb,n,paint.room.x);
                if (paint.extra.y) fur=marking(fur,in.rest,n,paint.extra.y);
                float4 coatInk = in.ink;
                if (paint.detailWidth > 0.) {
                    float x = in.rest.x * paint.detailWidth;
                    float2 t = float2((x+.80)/1.60,(2.40-in.rest.z)/1.60);
                    float w = smoothstep(.81,.99,-in.rest.y)*(1.-smoothstep(.52,.68,abs(x)))
                              *(1.-smoothstep(1.98,2.14,in.rest.z));
                    coatInk = mix(coatInk,detail.sample(s,t),w);
                }
                if (coatInk.a>0.) {
                    float shade=.72+.32*saturate(dot(n,float3(-.38,.61,.67))+.26);
                    fur=fur*(1.-coatInk.a)+coatInk.rgb*shade;
                }
                if (paint.extra.x & 128) {
                    float u=in.tail;
                    uint style=paint.extra.x&127;
                    float edge=clamp(fwidth(u),.007,.065);
                    float f=smoothstep(.719-edge,.72+edge,u);
                    if(style==2) {
                        float band=abs(fract(u*3.75+.23)-.5);
                        f=max(1.-smoothstep(.155-edge*2,.165+edge*2,band),smoothstep(.883,.911,u));
                    }
                    if(style==3) f=smoothstep(.19,.965,u);
                    float light=.7+.31*saturate(.39+dot(n,float3(-.41,.61,.67))*.72);
                    fur=mix(fur,rgb24(paint.extra.x>>8)*light+.057*pow(saturate(1-n.z),2.6),f);
                } else if (paint.extra.x) fur=clothes(fur,in.rest,n,paint.extra.x);
                if (paint.room.y) fur=fabric(fur,in.rest,n,paint.room.y);
                if (paint.feature==5) {
                    // The shallow cleft from nose to upper lip belongs to the
                    // stationary pads. The lip itself is the opening in the mesh.
                    float x=abs(in.rest.x), z=in.rest.z;
                    float edge=clamp(.5*fwidth(in.rest.x),.002,.02);
                    float seam=1.-smoothstep(.008-edge,.008+edge,x);
                    float shade=1.-smoothstep(.005,.046,x);
                    float t=smoothstep(1.191,1.207,z)*(1.-smoothstep(1.256,1.276,z));
                    float ink=(.59*seam+.19*shade)*t*smoothstep(1.28,1.375,-in.rest.y);
                    fur=mix(fur,float3(.103,.058,.083),ink);
                } else if (paint.feature==1 || paint.feature==6)
                    fur=kitten(fur,in.rest,n.z,paint,feeling,featureFlags.y);
                else if (paint.feature==2 && (featureFlags.y&4u)==0u)
                    fur=dogFallback(fur,in.rest,in.dye,n.z,paint,feeling);
                if (featureFlags.z && (paint.feature==1 || paint.feature==2 || paint.feature==5 || paint.feature==6 || paint.feature==7)) {
                    float4 ink=layeredFace(in.rest,n.z,inkMotion,faceFit,featureFlags.x,featureFlags.z,
                                          featureFlags.w,paintedEyes,paintedNose,paintedMouth,s);
                    fur=ink.rgb+fur*(1.-ink.a);
                }
                return float4(saturate(fur),1);
            }
            if (paint.kind == 1) return float4(picture.sample(s, in.uv).rgb*(1.-in.ink.a)+in.ink.rgb, 1);
            if (paint.kind == 6) {
                float2 lens=(in.uv-.5)*2;
                float2 irisPoint=lens;
                if (paint.feature==3) irisPoint.y*=1.-.69*in.tail;
                if (paint.feature>=3) {
                    // Keep the outer gold or coloured ring fixed to the socket.
                    // Cats narrow vertically to track prey. Dogs stay round.
                    float falloff=saturate(1.-dot(lens,lens));
                    float opening=feeling.pupil*falloff;
                    irisPoint/=1.+.34*max(0.,opening);
                    irisPoint*=1.+max(0.,-opening)*(paint.feature==3 ? float2(.69,.04) : float2(.272));
                }
                float3 eye=picture.sample(s,irisPoint*.5+.5).rgb;
                float r=length(irisPoint);
                float3 iris=mix(paint.colour.rgb*.86, min(paint.colour.rgb*1.18+.055,1.),in.uv.y);
                if(paint.colour.w>=0) eye=mix(eye,iris,smoothstep(paint.colour.w-.03,paint.colour.w+.017,r));
                if(paint.room.x>0) {
                    float2 pt=(in.uv-float2(.395,.398))*2;
                    float d=length(pt)-.151;
                    if(paint.room.x==2) {
                        float2 u=abs(pt);
                        d=sqrt(u.x)+sqrt(u.y)-.536;
                    } else if(paint.room.x==3) {
                        float2 h=float2(abs(pt.x),pt.y);
                        d=length(float2(h.x-.091,h.y+.068))-.132;
                        if(h.y>.015) d=h.x*.78+h.y*.72-.163;
                    }
                    float aa=clamp(fwidth(d)*.62,.013,.076);
                    float mask=1.-smoothstep(-aa,aa,d);
                    float dotSize=length((in.uv-float2(.608,.59))*2);
                    mask=max(mask,1.-smoothstep(.042,.116,dotSize));
                    eye=mix(eye,rgb24(paint.room.y),mask);
                } else if (paint.feature>=3 && feeling.glint>0.01) {
                    float glint=length(lens+float2(.243,.232));
                    float second=length(lens-float2(.23,.194));
                    float aa=clamp(fwidth(glint)*.63,.012,.113);
                    float flash=paint.feature==3 ? 1.-smoothstep(.148-aa,.148+aa,glint) : 0.;
                    flash=max(flash,.86*(1.-smoothstep(.078-aa,.078+aa,second)));
                    eye=mix(eye,float3(1.,.981,.891),flash*feeling.glint);
                }
                if (paint.feature==3 && in.tail>0.) {
                    float border=abs(lens.y + .108*in.tail);
                    float cover=smoothstep(1.-.17,1.+.15,border + 1.18*in.tail);
                    eye=mix(eye,in.dye,cover);
                }
                return float4(eye,1);
            }
            if (paint.kind == 7) {
                float2 v=in.uv-.5;
                float shine=exp(-dot((v+float2(.14,.18))*float2(7,9),(v+float2(.14,.18))*float2(7,9)));
                float3 pad=paint.colour.rgb*(1-.29*smoothstep(.15,.54,length(v)));
                return float4(mix(pad,float3(1,.98,.96),shine*.43),1);
            }
            if (paint.kind == 9 || paint.kind == 10) {
                float3 n=normalize(in.normal);
                float lit=saturate(dot(n,float3(-.44,.65,.64))*.68+.36);
                float rim=pow(saturate(1-n.z),2.3);
                float3 ink=in.dye;
                if (paint.kind == 10) {
                    float2 uv=float2(paint.room.x ? saturate(in.uv.x) : fract(in.uv.x),
                                     paint.room.y ? saturate(in.uv.y) : fract(in.uv.y));
                    float4 color=picture.sample(s,uv);
                    if (color.a < .5) discard_fragment();
                    ink*=color.rgb/max(.5,color.a);
                }
                return float4(saturate(ink*(.69+.37*lit)+.083*rim+.15*pow(lit,18.)),1);
            }
            if (paint.kind == 8) {
                float3 n=normalize(in.normal);
                float lit=saturate(dot(n,float3(-.44,.65,.64))*.68+.36);
                uint id=uint(round(in.uv.x));
                float3 hat=rgb24(paint.room.x);
                // The accessory's UV selects a swatch shared by all its vertices.
                // Keep in sync with PetTrim.Ink. No texture atlas or extra draw passes.
                float3 pigment;
                switch(id) {
                    case 0: pigment=paint.colour.rgb; break;
                    case 1: pigment=float3(1,.736,.258); break;
                    case 2: pigment=hat; break;
                    case 3: pigment=hat*.69; break;
                    case 4: pigment=float3(1.,.963,.849); break;
                    case 5: pigment=float3(.94,.19,.29); break;
                    case 6: pigment=rgb24(paint.room.y); break;
                    case 7: pigment=rgb24(paint.room.y)*.71; break;
                    case 8: pigment=mix(hat,float3(1),.23); break;
                    case 9: pigment=float3(.115,.086,.161); break;
                    case 10: pigment=float3(.30,.72,.21); break;
                    case 11: pigment=float3(.954,.705,.416); break;
                    case 12: pigment=float3(1,.52,.64); break;
                    case 13: pigment=float3(.46,.86,1); break;
                    case 14: pigment=float3(.71,.57,.99); break;
                    case 15: pigment=float3(1,.441,.073); break;
                    case 16: pigment=rgb24(paint.extra.x); break;
                    case 17: pigment=rgb24(paint.extra.x)*.61; break;
                    case 18: pigment=mix(rgb24(paint.extra.x),float3(1),.40); break;
                    case 19: pigment=mix(float3(.075,.064,.152),float3(.22,.27,.45),saturate(.32+.91*n.y)); break;
                    case 20: pigment=rgb24(paint.extra.y); break;
                    case 21: pigment=rgb24(paint.extra.y)*.65; break;
                    case 22: pigment=mix(rgb24(paint.extra.y),float3(1),.37); break;
                    case 23: pigment=float3(.145,.247,.592); break;
                    case 24: pigment=float3(.408,.196,.135); break;
                    default: pigment=float3(1); break;
                }
                float rim=pow(saturate(1-n.z),2.3);
                float gloss=id==19 ? .38 : id<2 || id==5 || id==13 || id==16 ? .22 : .056;
                return float4(saturate(pigment*(.66+.41*lit)+.13*rim+gloss*pow(lit,15.)),1);
            }
            if (paint.feature==3) return float4(mix(paint.colour.rgb,in.dye,in.tail),1);
            return float4(paint.colour.rgb*(1.-in.ink.a)+in.ink.rgb, 1);
        }

        struct Page { float4 position [[position]]; };
        vertex Page wholeVertex(uint i [[vertex_id]]) {
            const float2 p[3] = { float2(-1, -1), float2(3, -1), float2(-1, 3) };
            return { float4(p[i], 0, 1) };
        }
        \(PaperCut.contact)
        fragment float4 finishFragment(Page in [[stage_in]], constant View &view [[buffer(0)]],
                                       constant Pool *pools [[buffer(1)]], constant float4* paper [[buffer(2)]],
                                       texture2d<float> cat [[texture(0)]],
                                       sampler s [[sampler(0)]]) {
            const float2 at = in.position.xy;
            float shade = 0;
            for (int i = 0; i < int(view.area.z); i++) {
                const float2 d = (at - pools[i].at.xy) * pools[i].at.zw;
                shade += pools[i].weight.x * exp(-dot(d, d));
            }
            shade = min(shade, 0.33);
            float4 out = float4(float3(25, 15, 30) / 255 * shade, shade);
            const float2 whole = 1 / float2(cat.get_width(), cat.get_height());
            const float wide = view.place.w;
            if (wide > 0) {
                float edge = cat.sample(s, at * whole).a;
                for (int i = 0; i < 24 && edge < 0.999; i++) {
                    const float a = 0.2618 * float(i);
                    const float2 way = float2(cos(a), sin(a));
                    edge = max(edge, cat.sample(s, (at + way * wide) * whole).a);
                    if (i % 2 == 0) edge = max(edge, cat.sample(s, (at + way * wide * 0.55) * whole).a);
                }
                edge *= view.line.w;
                out = float4(view.line.rgb * edge, edge) + out * (1 - edge);
            }
            const float4 c = cat.sample(s, at * whole);
            float4 result = c + out * (1 - c.a);
            // Keep the model in the opening until the hem rolls over it.
            // Include the entire outline and ground shadow in the cut.
            if (paper[0].z>0.) {
                float4 origin=paper[0], corner=paper[1];
                float2 q=(at-view.place.xy)/origin.z;
                float d=origin.x-origin.w*q.x, v=origin.y-q.y;
                float width=corner.x, lift=corner.y;
                lift*=1.+corner.w*.39*smoothstep(.08,.36,corner.z);
                if(corner.w<.5) {
                    float aa=max(.004,.88/origin.z);
                    float2 roof=canopy(d,width,lift,corner.z);
                    float reach=shelter(d,corner.z);
                    float delta=roof.x-v;
                    float inShade=reach*smoothstep(.0,.15,roof.x);
                    float shade=inShade*(.72+.28*exp2(-abs(delta)*12.));
                    float3 shaded=result.rgb*float3(.37,.306,.408)+float3(.024,.017,.055)*result.a;
                    result.rgb=mix(result.rgb,shaded,shade);
                    result*=mix(1.,smoothstep(-aa,aa,delta),reach);
                    return result;
                }
                // Returning feet and face emerge around the far corner.
                float projected=width*(1.24-.24*saturate(v/max(.001,lift)));
                float t=saturate(d/max(.001,width));
                float above=v-lift*(1.17-.17*t*t);
                float tucked=max(corner.w,smoothstep(.005,.065,corner.z));
                float margin=max(d-projected,above-tucked*1.8);
                float aa=max(.004,.82/origin.z);
                float contact=1.-smoothstep(-aa,.077,margin);
                float cast=saturate(lift*6.)*contact;
                result.rgb=mix(result.rgb,result.rgb*float3(.53,.48,.59),cast*.67);
                result*=smoothstep(-aa,aa,margin);
            }
            return result;
        }

        struct Pinned { float4 position [[position]]; float2 uv; float alpha; uint kind [[flat]]; };
        vertex Pinned signVertex(uint i [[vertex_id]], constant Sign &sign [[buffer(0)]],
                                 constant View &view [[buffer(1)]]) {
            const float2 corner = float2(i & 1 ? 1 : -1, i & 2 ? 1 : -1);
            const float2 d = corner * sign.at.z;
            const float2 at = sign.at.xy + float2(d.x * sign.look.x - d.y * sign.look.y,
                                                  d.x * sign.look.y + d.y * sign.look.x);
            Pinned out;
            out.position = float4(at / view.area.xy * float2(2, -2) + float2(-1, 1), 0, 1);
            out.uv = float2(corner.x * sign.at.w, corner.y) * 0.5 + 0.5;
            out.alpha = sign.look.z;
            out.kind = uint(sign.look.w + 0.5);
            return out;
        }
        // One continuous silhouette. A pair of swept crests breaks off
        // into drops, then the shallow pool pulls inward under the rebound.
        float inkOval(float2 p, float2 radius) {
            return (length(p / radius) - 1.) * min(radius.x, radius.y);
        }
        float inkCrest(float2 p, float root, float tip, float height, float width) {
            float u = saturate((p.y-.021) / height);
            float center = mix(root, tip, u * (.53+.47*u));
            float edge = abs(p.x-center) - width * (1.-u) * (1.-.56*u);
            return max(edge, max(.005-p.y, p.y-.021-height));
        }
        float4 splashColor(float2 p, float4 pigment, float alpha) {
            float t = pigment.w;
            float left = step(p.x, 0.);
            float2 q = float2(abs(p.x), p.y);
            float spread = 1.-pow(1.-saturate(t/.104), 3.);
            float jet = smoothstep(.002,.049,t)*(1.-smoothstep(.052,.197,t));
            float recoil = smoothstep(.263,.398,t);
            float width = (.175+.204*spread-.046*smoothstep(.093,.222,t))*(1.-.83*recoil);
            float crest = .076*(1.-smoothstep(.004,.082,t))+.082*recoil;
            float depth = .038+.022*jet+.45*crest;
            float ripple = (.005+.003*jet) * (sin(48.*p.x-38.*t)+.46*sin(91.*p.x+3.2));
            float2 core = float2(p.x, p.y-.009-crest*.45-ripple);
            float d = inkOval(core, float2(width, depth));
            float rim = inkOval(float2(p.x+.015, p.y+.003-ripple*.45), float2(width*1.13,.021));
            d = min(d, rim);
            if (t < .199) {
                float h = jet * (.242-.049*left);
                d = min(d, inkCrest(q, width*.61, width*1.09, .001+h, .112*jet));
                d = min(d, inkCrest(q, width*.83, width*1.19, .001+h*(.45+.18*left), .073*jet));
                d = min(d, inkCrest(q, width*.28, width*.64, .001+h*(.63+.23*left), .106*jet));
            }
            for (int i=0; i<4; ++i) {
                float id = float(i);
                float u = (t-.017-.007*id)/(.165+id*.022+.041*left);
                if (u<=0. || u>=1.) continue;
                float arc = 4.*u*(1.-u);
                float start = .268-.065*id;
                float2 dotAt = float2(start+(.203+.014*id)*u,
                    .015+(.106+.052*id+.047*left*sin(4.*id))*arc);
                float2 v = q-dotAt;
                v.y -= v.x*(1.-2.*u)*(1.6+id*.82);
                float radius = (.015-.0015*id)*sqrt(arc);
                d = min(d, inkOval(v,float2(radius, radius*1.18)));
            }
            // Two glints stretch across the ripples as the pool settles.
            float shine = min(inkOval(core-float2(-width*.39,.51*depth),float2(width*.13,.004)),
                              inkOval(core-float2(width*.55,.44*depth),float2(width*.062,.003)));
            float aa = max(.0006,.63*fwidth(d));
            float key = smoothstep(.29,.61,dot(pigment.xyz,float3(.2126,.7152,.0722)));
            float3 line = mix(float3(1.,.966,.902),pigment.xyz*.27+float3(.12,.08,.16),key);
            float3 fill = pigment.xyz*(.83+.17*smoothstep(-.025,.053,p.y));
            fill += (1.-smoothstep(-aa,aa,shine))*.22;
            float stroke = .0053;
            float cover = (1.-smoothstep(stroke-aa,stroke+aa,d))*alpha;
            float3 rgb = mix(fill,line,smoothstep(-aa,aa,d)*.87);
            return float4(rgb*cover,cover);
        }
        fragment float4 inkFragment(Pinned in [[stage_in]], constant float4 &ink [[buffer(0)]]) {
            float2 p = (in.uv-.5)*.99;
            p.y = .133-p.y;
            return splashColor(p,ink,in.alpha);
        }
        fragment float4 signFragment(Pinned in [[stage_in]], texture2d_array<float> signs [[texture(0)]],
                                     sampler s [[sampler(0)]]) {
            return signs.sample(s, in.uv, in.kind) * in.alpha;
        }
        """
}

/// The stars, hearts, z's, notes and all the other little signs, drawn once and kept.
enum Signs {
    static let side = 160
    static func texture(_ device: MTLDevice, _ queue: MTLCommandQueue) -> MTLTexture? {
        let d = MTLTextureDescriptor()
        d.textureType = .type2DArray
        d.pixelFormat = .rgba8Unorm
        d.width = side
        d.height = side
        d.arrayLength = Int(SCMarkKindCount.rawValue)
        d.mipmapLevelCount = 4
        d.usage = .shaderRead
        guard let t = device.makeTexture(descriptor: d) else { return nil }
        for kind in 0..<d.arrayLength {
            guard
                let c = CGContext(
                    data: nil, width: side, height: side, bitsPerComponent: 8, bytesPerRow: side * 4,
                    space: CGColorSpace(name: CGColorSpace.sRGB)!,
                    bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
            else { return nil }
            // Measured from the top left, like everything else he is made of.
            c.translateBy(x: 0, y: CGFloat(side))
            c.scaleBy(x: 1, y: -1)
            draw(SCMarkKind(UInt32(kind)), c)
            guard let bytes = c.data else { return nil }
            t.replace(
                region: MTLRegionMake2D(0, 0, side, side), mipmapLevel: 0, slice: kind, withBytes: bytes,
                bytesPerRow: side * 4, bytesPerImage: side * side * 4)
        }
        guard let work = queue.makeCommandBuffer(), let blit = work.makeBlitCommandEncoder() else { return nil }
        blit.generateMipmaps(for: t)
        blit.endEncoding()
        work.commit()
        return t
    }
    private static func tone(_ r: Double, _ g: Double, _ b: Double, _ a: Double = 255) -> CGColor {
        CGColor(srgbRed: r / 255, green: g / 255, blue: b / 255, alpha: a / 255)
    }
    static func draw(_ kind: SCMarkKind, _ c: CGContext) {
        let ink = tone(37, 32, 43), gold = tone(255, 187, 63)
        c.setLineJoin(.round)
        c.setLineCap(.round)
        func stroke(_ path: CGPath, _ colour: CGColor, _ width: CGFloat) {
            c.addPath(path)
            c.setStrokeColor(colour)
            c.setLineWidth(width)
            c.strokePath()
        }
        func fill(_ path: CGPath, _ colour: CGColor) {
            c.addPath(path)
            c.setFillColor(colour)
            c.fillPath()
        }
        let path = CGMutablePath()
        switch kind {
        case SCMarkStar:
            for m in 0..<10 {
                let b = Double.pi * Double(m) / 5 - .pi / 2
                let q = m % 2 == 0 ? 55.0 : 25.0
                let p = CGPoint(x: 80 + q * cos(b), y: 80 + q * sin(b))
                m == 0 ? path.move(to: p) : path.addLine(to: p)
            }
            path.closeSubpath()
            stroke(path, tone(255, 248, 229, 236), 30)
            fill(path, gold)
            stroke(path, gold, 9)
        case SCMarkHeart:
            for n in 0..<60 {
                let a = 2 * Double.pi * Double(n) / 60
                let x = 16 * pow(sin(a), 3)
                let y = 13 * cos(a) - 5 * cos(2 * a) - 2 * cos(3 * a) - cos(4 * a)
                let p = CGPoint(x: 80 + x * 3.8, y: 74 - y * 3.8)
                n == 0 ? path.move(to: p) : path.addLine(to: p)
            }
            path.closeSubpath()
            stroke(path, tone(255, 247, 233, 246), 17)
            fill(path, tone(247, 91, 113))
            let glint = CGMutablePath()
            glint.move(to: CGPoint(x: 37, y: 53))
            glint.addQuadCurve(to: CGPoint(x: 57, y: 42), control: CGPoint(x: 42, y: 39))
            stroke(glint, tone(255, 217, 203), 9)
        case SCMarkSnooze:
            path.addLines(between: [(25, 37), (80, 25), (46, 100), (105, 86)].map {
                CGPoint(x: Double($0.0) * 1.25, y: Double($0.1) * 1.25)
            })
            stroke(path, tone(255, 248, 229, 215), 42)
            stroke(path, ink, 20)
        case SCMarkRipple:
            for n in 0...24 {
                let f = Double(n) / 24 - 0.5
                let p = CGPoint(x: 72 + 26 * cos(1.58 * .pi * f) * 0.56, y: 80 + 132 * f)
                n == 0 ? path.move(to: p) : path.addLine(to: p)
            }
            stroke(path, tone(255, 248, 228, 226), 11)
            stroke(path, tone(37, 27, 39, 188), 5.5)
        case SCMarkWheel:
            for n in 0..<9 {
                let age = 1 - Double(n) / 9
                let b = 2 * Double.pi * Double(n) / 9 - .pi / 2
                let v = 70 + 185 * pow(1 - age, 1.5)
                let line = CGMutablePath()
                line.move(to: CGPoint(x: 80 + 36 * cos(b), y: 80 + 36 * sin(b)))
                line.addLine(to: CGPoint(x: 80 + 63 * cos(b), y: 80 + 63 * sin(b)))
                stroke(line, tone(v, v, min(255, v + 3)), 15.5)
            }
        case SCMarkNote:
            // The head of it, then the stem, and a flag in the wind.
            var lean = CGAffineTransform(translationX: 60, y: 116).rotated(by: -0.35)
            path.addEllipse(in: CGRect(x: -23, y: -16, width: 46, height: 32), transform: lean)
            lean = .identity
            let stem = CGMutablePath()
            stem.move(to: CGPoint(x: 79, y: 108))
            stem.addLine(to: CGPoint(x: 79, y: 32))
            stem.addCurve(to: CGPoint(x: 112, y: 80), control1: CGPoint(x: 84, y: 56), control2: CGPoint(x: 124, y: 54))
            for (colour, width) in [(tone(255, 248, 229, 225), 33.0), (ink, 15.0)] {
                stroke(stem, colour, width)
                stroke(path, colour, width - 10)
                fill(path, colour)
            }
        case SCMarkBolt:
            path.addLines(between: [(96, 12), (42, 90), (75, 90), (62, 148), (120, 64), (86, 64)].map {
                CGPoint(x: Double($0.0), y: Double($0.1))
            })
            path.closeSubpath()
            stroke(path, tone(255, 248, 229, 236), 26)
            stroke(path, ink, 13)
            fill(path, gold)
            stroke(path, gold, 4)
        case SCMarkBattery:
            let shell = CGPath(
                roundedRect: CGRect(x: 18, y: 50, width: 108, height: 62), cornerWidth: 15, cornerHeight: 15, transform: nil)
            let tip = CGPath(
                roundedRect: CGRect(x: 131, y: 68, width: 13, height: 26), cornerWidth: 6, cornerHeight: 6, transform: nil)
            for part in [shell, tip] { stroke(part, tone(255, 248, 229, 232), 26) }
            fill(shell, tone(255, 250, 240))
            fill(tip, ink)
            stroke(shell, ink, 10)
            fill(
                CGPath(
                    roundedRect: CGRect(x: 31, y: 63, width: 20, height: 36), cornerWidth: 5, cornerHeight: 5,
                    transform: nil), tone(226, 72, 56))
        case SCMarkStreak:
            // The near half of a ring round him, thin at both ends.
            func sickle(_ thick: Double) -> CGPath {
                let p = CGMutablePath()
                p.move(to: CGPoint(x: 9, y: 66))
                p.addCurve(
                    to: CGPoint(x: 151, y: 66), control1: CGPoint(x: 34, y: 98 + thick),
                    control2: CGPoint(x: 126, y: 98 + thick))
                p.addCurve(
                    to: CGPoint(x: 9, y: 66), control1: CGPoint(x: 126, y: 98 - thick),
                    control2: CGPoint(x: 34, y: 98 - thick))
                p.closeSubpath()
                return p
            }
            stroke(sickle(3.4), tone(37, 27, 39, 70), 3.6)
            fill(sickle(3.4), tone(255, 251, 240, 250))
        case SCMarkPuff:
            path.addEllipse(in: CGRect(x: 20, y: 20, width: 120, height: 120))
            // The colour of dust, which shows on white and on black.
            stroke(path, tone(255, 250, 240, 235), 13)
            fill(path, tone(216, 205, 190))
        case SCMarkQuestion:
            path.move(to: CGPoint(x: 47, y: 58))
            path.addCurve(to: CGPoint(x: 80, y: 25), control1: CGPoint(x: 47, y: 37), control2: CGPoint(x: 61, y: 25))
            path.addCurve(to: CGPoint(x: 113, y: 57), control1: CGPoint(x: 100, y: 25), control2: CGPoint(x: 113, y: 38))
            path.addCurve(to: CGPoint(x: 80, y: 98), control1: CGPoint(x: 113, y: 79), control2: CGPoint(x: 80, y: 76))
            let dot = CGMutablePath()
            dot.move(to: CGPoint(x: 80, y: 130))
            dot.addLine(to: CGPoint(x: 80, y: 130.1))
            for (colour, width) in [(tone(255, 248, 229, 236), 42.0), (ink, 32.0), (gold, 18.0)] {
                stroke(path, colour, width)
                stroke(dot, colour, width + 4)
            }
        default: break
        }
    }
}

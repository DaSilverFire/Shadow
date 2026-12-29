// Standalone verification linked against the testable ShadowMac module.
// expressionFiles Assets/Cats Art/Creator/Faces
// Reads recipes and bodies only. All edits and round trips stay in memory.
import Foundation
import ShadowCore
@testable import ShadowMac

@main @MainActor enum FaceFiles {
    typealias Object = [String: Any]
    static var checks = 0
    static var rejected = 0
    static var frames = 0

    static func check(_ condition: Bool, _ label: String) {
        checks += 1
        if !condition { fatalError("FaceFiles failed on " + label) }
    }

    static func canonical(_ file: PetFile) throws -> Data {
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.sortedKeys, .withoutEscapingSlashes]
        return try encoder.encode(file)
    }

    static func roundTrip(_ file: PetFile, assets: URL) throws -> PetDraft {
        let url = assets.appendingPathComponent(file.template + ".cat")
        check(file.supportedRecipe, file.name + " version")
        let draft = try file.draft(files: [url])
        let exported = PetFile(name: draft.profile.nickname, template: file.template, profile: draft.profile)
        let bytes = try canonical(exported)
        check(bytes.count < PetFile.limit, "export size")
        check(bytes == (try canonical(file)), file.name + " exported fields")
        let frozen = try PetFile.decode(bytes)
        let again = try frozen.draft(files: [url])
        check(frozen.version == file.version && frozen.finish == file.finish, file.name + " finish")
        check(draft.model.finish == again.model.finish && again.profile == draft.profile, file.name + " profile")
        check(again.profile.finish.creator == file.finish?.creator, file.name + " full creator")
        return again
    }

    static func fixture(_ url: URL, version: Int, assets: URL) throws {
        let data = try PetFile.data(from: url)
        let file = try PetFile.read(url, starting: .cat)
        let name = url.deletingPathExtension().lastPathComponent
        check(file.name == name && file.version == version, name + " identity")
        let draft = try roundTrip(file, assets: assets)
        if version < 3 {
            check(draft.profile.finish.creator?.expressions == nil, name + " legacy")
            return
        }
        // Compare every original JSON field, including key order within
        // arrays, optional values and coordinates beyond Float precision.
        let original = try JSONSerialization.jsonObject(with: data) as! NSDictionary
        let encoded = try JSONSerialization.jsonObject(with: canonical(file)) as! NSDictionary
        check(original == encoded, name + " source fields")
        let art = draft.profile.finish.drawings
        check(art.valid && art != FaceArt(), name + " artwork")
        for channel in FaceChannel.allCases {
            let decoded = file.finish!.drawings[keyPath: channel.frames] ?? []
            let reopened = art[keyPath: channel.frames] ?? []
            check(decoded == reopened, name + " frame order and values")
            for (a,b) in zip(decoded,reopened) {
                let raster = a.raster(channel)
                let (width,height) = channel.size
                check(raster?.count == width*height*4 && raster == b.raster(channel), name + " pixels")
                frames += 1
            }
        }
    }

    static func timeline(_ assets: URL) throws {
        let line = InkLine(color: 0x533ed3, width: 0.005, opacity: 0.92345678901234,
                           points: [InkPoint(x: 0.05555555555555, y: 0), InkPoint(x: 1, y: 1)])
        let eraser = InkLine(color: 0xffffff, width: 0.50, opacity: 1, erase: true,
                            points: [InkPoint(x: 0.45, y: 0.52)])
        let plain = FaceFrame(track: -1, ticks: 100, strokes: [line,line.reflected,eraser])
        let call = Int(SCMeow.rawValue)
        let last = Int(SCClipCount.rawValue) - 1
        let rows = [
            plain, FaceFrame(track: call, ticks: 1, strokes: [line]),
            FaceFrame(track: -4, ticks: 12, strokes: [line.reflected]),
            FaceFrame(track: call, ticks: 3, strokes: []),
            FaceFrame(track: -2, ticks: 1, strokes: [line,eraser]),
            FaceFrame(track: -5, ticks: 2, strokes: [eraser]),
            FaceFrame(track: last, ticks: 1, strokes: [line])
        ]
        let keys = rows.map(\.key)
        func sample(_ clip: Int, _ phase: Double, _ expected: Int, blink: Float = 0) {
            var p = SCPortrait()
            p.expressionClip = Int32(clip)
            p.expressionPhase = phase
            p.blink = (blink,blink)
            let result = sc_expression_sample(&p,keys,Int32(keys.count))
            check(result.frame == Int32(expected) && result.track == keys[expected].track,
                  "interleaved overrides")
            check(result.automatic == (expected == 0 ? 1 : 0), "automatic fallback")
        }
        sample(Int(SCWalk.rawValue), 0.5, 0)
        sample(call, 0.24, 1)
        sample(call, 0.25, 3)
        sample(Int(SCIdle.rawValue), 0.1, 4, blink: 1)
        sample(Int(SCSleep.rawValue), 0.62, 5, blink: 1)
        sample(last, 0.50, 6)
        let blank = rows[3].raster(.eyes)
        check(blank?.allSatisfy { $0 == 0 } == true, "intentional empty override")
        var art = FaceArt()
        art.eyeFrames = rows
        art.noseFrames = [plain]
        art.mouthFrames = [plain,rows[2]]
        var profile = PetProfile()
        profile.nickname = "Studio"
        for kind: Int? in [-1,0,nil,3,-1] {
            art.eyes = kind
            art.nose = kind
            art.mouth = kind
            profile.finish.workshop.expressions = art
            let export = PetFile(name: profile.nickname, template: "Shadow", profile: profile)
            let after = try roundTrip(export, assets: assets)
            let reopened = after.profile.finish.drawings
            check(reopened == art && export.version == 3, "preserve active and dormant drawing arrays")
            check(reopened.ink == (kind == -1 ? 7 : 0), "ink mask")
            check(reopened.hasMesh == (kind == 3), "built-in mask")
            art = reopened
        }
        profile.finish.workshop.expressions = nil
        check(PetFile(name: "Studio", template: "Shadow", profile: profile).version == 1,
              "removing final edit returns to v1")
    }

    static func limits() throws {
        let point = InkPoint(x: 0.5,y: 0.5)
        let line = InkLine(color: 0, width: 0.01, points: Array(repeating: point, count: 32))
        let full = FaceFrame(strokes: Array(repeating: line, count: 256))
        check(full.valid, "256 strokes and 8192 points accepted")
        var big = FaceFrame(strokes: [InkLine(color: 0xffffff, width: 0.005,
                                             points: Array(repeating: point, count: 8000))])
        var art = FaceArt()
        art.eyeFrames = Array(repeating: big, count: 10)
        art.noseFrames = Array(repeating: big, count: 10)
        art.mouthFrames = Array(repeating: big, count: 10)
        check(art.valid, "combined point limit inclusive")
        big.strokes[0].points.append(point)
        art.mouthFrames![9] = big
        check(big.valid && !art.valid, "combined point limit across dormant channels")
        var style = CreatorStyle()
        style.expressions = art
        do {
            _ = try JSONEncoder().encode(style)
            fatalError("Encoded over-budget design")
        } catch PetFileError.profile { rejected += 1 }
        art = FaceArt()
        art.eyeFrames = Array(repeating: FaceFrame(), count: 48)
        check(art.valid, "48 frames accepted")
        let bytes = try JSONEncoder().encode(art)
        check(try JSONDecoder().decode(FaceArt.self, from: bytes) == art, "48 frames preserved")
    }

    static func malformed(_ assets: URL) throws {
        let body = assets.appendingPathComponent("Shadow.cat")
        let point: Object = ["x": 0.25,"y": 0.51]
        let line: Object = ["width": 0.125,"opacity": 1.0,"color": 0,"erase": false,"points": [point]]
        let base: Object = ["track": -1,"ticks": 1,"strokes": [line]]
        func with(_ data: Object, _ key: String, _ value: Any) -> Object {
            var copy = data
            copy[key] = value
            return copy
        }
        func recipe(_ art: Object, _ version: Int = 3) -> Object {
            let creator: Object = ["expressions": art]
            let finish: Object = ["wear": 0,"charm": 0,"pattern": 1,"fabric": 15222864,"creator": creator]
            return ["format":"shadow.pet","name":"Check","template":"Shadow","movement":"cat",
                    "version":version,"finish":finish]
        }
        func rejectBytes(_ data: Data, _ label: String) throws {
            do {
                let file = try PetFile.decode(data)
                _ = try file.draft(files: [body])
                fatalError("Accepted " + label)
            } catch is DecodingError { rejected += 1 }
              catch is PetFileError { rejected += 1 }
        }
        func reject(_ data: Object, _ label: String) throws {
            try rejectBytes(JSONSerialization.data(withJSONObject: data), label)
        }
        let good: Object = ["eyes":-1,"eyeFrames":[base]]
        let original = try PetFile.decode(JSONSerialization.data(withJSONObject: recipe(good)))
        _ = try roundTrip(original, assets: assets)
        for version in [0,1,2,4] { try reject(recipe(good,version),"version \(version)") }
        try reject(recipe([:]),"empty expression group")
        try reject(with(recipe(good),"format","not.shadow"),"unknown format")
        try reject(with(recipe(good),"template","missing"),"wrong body")
        try reject(with(recipe(good),"finish",["wear":0,"charm":0,"pattern":1,"fabric":0]),"v3 without creator")
        for key in ["eyes","nose","mouth"] {
            for k in [-2,-1,4] { try reject(recipe([key:k]),"invalid or incomplete \(key)") }
        }
        for key in ["iris","otherIris","noseTint","mouthTint"] {
            for color in [-1,0x1000000] { try reject(recipe([key:color]),"invalid \(key)") }
        }
        for key in ["eyeFrames","noseFrames","mouthFrames"] {
            for bad in [[Object](),[with(base,"track",-2)],Array(repeating:base,count:49)] {
                try reject(recipe([key:bad]),"invalid dormant \(key)")
            }
            for value in [-6,Int(SCClipCount.rawValue),Int(Int32.max)] {
                try reject(recipe([key:[base,with(base,"track",value)]]),"invalid override")
            }
            for value in [0,101] {
                try reject(recipe([key:[base,with(base,"ticks",value)]]),"invalid duration")
            }
        }
        func rejectLines(_ lines: [Object], _ why: String) throws {
            let action = with(with(base,"track",1),"strokes",lines)
            try reject(recipe(["eyes": -1, "eyeFrames": [base,action]]),why)
        }
        for (field,value) in [("width",0.00499),("width",0.5001),("opacity",-0.0001),("opacity",1.00001)] {
            try rejectLines([with(line,field,value)],field)
        }
        for key in ["x","y"] {
            for v in [-0.0001,1.0001] {
                try rejectLines([with(line,"points",[with(point,key,v)])],"invalid point \(key)")
            }
        }
        try rejectLines([with(line,"points",[Object]())],"line without points")
        try rejectLines([with(line,"color",0x1000000)],"line pigment")
        try rejectLines([with(line,"erase","true")],"invalid eraser")
        try rejectLines(Array(repeating:line,count:257),"stroke limit")
        try rejectLines([with(line,"points",Array(repeating:point,count:8192)),line],"frame point limit")
        for raw in ["", "{", "[]", "null", "{\"version\":3}", "{\"finish\":{\"creator\":false}}"] {
            try rejectBytes(Data(raw.utf8),"malformed JSON")
        }
    }

    static func main() throws {
        precondition(CommandLine.arguments.count == 3, "expressionFiles Assets/Cats Art/Creator/Faces")
        let assets = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        let dir = URL(fileURLWithPath: CommandLine.arguments[2], isDirectory: true)
        let creator = dir.deletingLastPathComponent()
        let files = try FileManager.default.contentsOfDirectory(at: dir, includingPropertiesForKeys:nil)
            .filter { $0.pathExtension == PetFile.type }.sorted { $0.path < $1.path }
        check(files.count >= 3, "v3 fixtures")
        for url in files { try fixture(url,version:3,assets:assets) }
        for sample in ["Eclipse","Valentine","Stardust"] {
            try fixture(creator.appendingPathComponent("Workshop/\(sample).shadowpet"),version:2,assets:assets)
        }
        try fixture(creator.appendingPathComponent("WildStudio/Sprout.shadowpet"),version:1,assets:assets)
        try timeline(assets)
        try limits()
        try malformed(assets)
        print("FaceFiles PASS • \(files.count) v3, 3 v2, 1 v1, \(frames) raster round trips, \(checks) checks, \(rejected) rejections")
    }
}

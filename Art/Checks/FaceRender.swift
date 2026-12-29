// Offscreen Metal sweep, linked against a testable ShadowMac.
// FaceRender Assets/Cats Art/Creator/Faces OUTPUT_DIRECTORY
import AppKit
import CoreText
import ShadowCore
@testable import ShadowMac

@main @MainActor enum FaceRender {
    static let side = 256
    static let names = ["Solstice", "Truffle", "Sorbet"]
    static let yaw = [0.0, -0.77, 1.25]
    static var frames = 0
    static var issues = [String]()
    static var minimum = [String: Int]()

    // CatRenderer.image supplies BGRA8. Compare bytes within each row,
    // excluding IOSurface alignment padding and single-level edge noise.
    @MainActor struct Tile {
        let image: CGImage
        let data: CFData
        let stride: Int
        init(_ image: CGImage, _ tag: String) {
            self.image = image
            data = image.dataProvider!.data!
            stride = image.bytesPerRow / 4
            precondition(image.width == side && image.height == side && image.bitsPerPixel == 32)
            var clear = 0, solid = 0
            let src = CFDataGetBytePtr(data)!
            for y in Swift.stride(from: 0, to: side, by: 4) {
                for x in Swift.stride(from: 0, to: side, by: 4) {
                    let a = src[(y*stride+x)*4+3]
                    if a == 0 { clear += 1 }
                    if a > 230 { solid += 1 }
                }
            }
            if clear < 96 || solid < 250 { issues.append("\(tag) clear \(clear), solid \(solid)") }
        }

        func changes(from other: Tile, _ tag: String, key: String, floor: Int) {
            let a = CFDataGetBytePtr(data)!, b = CFDataGetBytePtr(other.data)!
            var pixels = 0
            for y in 0..<side {
                let rowA = a.advanced(by: y*stride*4)
                let rowB = b.advanced(by: y*other.stride*4)
                if memcmp(rowA, rowB, side*4) == 0 { continue }
                for x in 0..<side {
                    let i = x*4
                    if abs(Int(rowA[i])-Int(rowB[i])) > 12 ||
                       abs(Int(rowA[i+1])-Int(rowB[i+1])) > 12 ||
                       abs(Int(rowA[i+2])-Int(rowB[i+2])) > 12 { pixels += 1 }
                }
            }
            minimum[key] = min(minimum[key] ?? Int.max, pixels)
            if pixels < floor {
                let warning = "\(tag) \(key) changed only \(pixels) pixels"
                print(warning)
                issues.append(warning)
            }
        }
    }

    static func sheet(_ rows: [(String,[CGImage])], to url: URL) throws {
        let cell = 168, left = 116, height = 38+cell*rows.count, width = 8*cell+left
        let context = CGContext(data:nil,width:width,height:height,bitsPerComponent:8,bytesPerRow:0,
                                space:CGColorSpace(name:CGColorSpace.sRGB)!,
                                bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
        context.interpolationQuality = .high
        context.setFillColor(CGColor(srgbRed:0.114,green:0.106,blue:0.157,alpha:1))
        context.fill(CGRect(x:0,y:0,width:width,height:height))
        @MainActor func label(_ value: String, _ x: Int, _ y: Int, size: CGFloat = 15) {
            let text = NSAttributedString(string:value,attributes:[
                .font:NSFont.systemFont(ofSize:size,weight:.semibold),.foregroundColor:NSColor.white])
            context.textPosition = CGPoint(x:x,y:y)
            CTLineDraw(CTLineCreateWithAttributedString(text),context)
        }
        for (i,name) in (["Original"]+names).enumerated() {
            label(name,left+cell*2*i+12,height-25,size:17)
        }
        for (j,row) in rows.enumerated() {
            let y = (rows.count-1-j)*cell
            label(row.0,12,y+cell/2-5)
            for (k,img) in row.1.enumerated() {
                let rect = CGRect(x:left+k*cell,y:y+1,width:cell-1,height:cell-2)
                context.setFillColor(j%2 == 0 ? CGColor(srgbRed:1,green:0.897,blue:0.77,alpha:1)
                                              : CGColor(srgbRed:0.767,green:0.914,blue:0.90,alpha:1))
                context.fill(rect)
                context.draw(img,in:rect)
            }
        }
        try PhotoLens.png(context.makeImage()!)!.write(to:url,options:.atomic)
    }

    static func main() throws {
        precondition(CommandLine.arguments.count==4, "FaceRender Assets/Cats Art/Creator/Faces OUTPUT_DIRECTORY")
        NSApplication.shared.setActivationPolicy(.prohibited)
        let root = URL(fileURLWithPath:CommandLine.arguments[1],isDirectory:true)
        let folder = URL(fileURLWithPath:CommandLine.arguments[2],isDirectory:true)
        let output = URL(fileURLWithPath:CommandLine.arguments[3],isDirectory:true)
        let files = try FileManager.default.contentsOfDirectory(at:root,includingPropertiesForKeys:nil)
            .filter { $0.pathExtension=="cat" }.sorted { $0.lastPathComponent<$1.lastPathComponent }
        precondition(files.count==109,"Use the complete 0.5.2 catalog")
        let looks = try names.map { name -> FaceArt in
            let source = try PetFile.read(folder.appendingPathComponent(name+".shadowpet"),starting:.cat)
            let art = try source.draft(files:files).profile.finish.drawings
            precondition(art.valid && art.active==7)
            return art
        }
        let renderer = CatRenderer.shared!
        let canvas = renderer.canvas(wide:side,high:side)!
        var gallery = [String:[CGImage]]()
        for (i,url) in files.enumerated() {
            autoreleasepool {
                let pet = CatModel(url:url)!
                let member = pet.name == pet.family.favorite || ["Bean","Latte"].contains(pet.name)
                var row = [CGImage]()
                let poses = yaw.map { angle -> SCPortrait in
                    let scale = pet.portrait(.idle,phase:0.08,yaw:angle,size:1).span
                    return pet.portrait(.idle,phase:0.08,yaw:angle,size:Double(side)*0.42/scale)
                }
                @MainActor func sample(_ body: CatModel,_ j: Int,_ name: String) -> Tile {
                    let p=poses[j]
                    let center=CGPoint(x:Double(side)*0.5-p.head.x,y:Double(side)*0.48-p.head.y)
                    let tag="\(pet.name) \(name) angle \(j)"
                    precondition(renderer.draw(body,p,on:canvas,root:center,pixels:1,outline:false),tag)
                    frames += 1
                    return Tile(CatRenderer.image(canvas)!,tag)
                }
                @MainActor func apply(_ art:FaceArt) -> CatModel {
                    var finish = PetFinish()
                    finish.workshop.expressions = art
                    return pet.wearing(finish)
                }
                let plain = yaw.indices.map { sample(pet,$0,"stock") }
                if member { row += [plain[0].image,plain[2].image] }
                for (id,art) in looks.enumerated() {
                    let body=apply(art), label=names[id]
                    let images=yaw.indices.map { sample(body,$0,label) }
                    for j in yaw.indices {
                        images[j].changes(from:plain[j],pet.name+" "+label,key:"angle \(j)",floor:12)
                    }
                    if member { row += [images[0].image,images[2].image] }
                    // A missing eye could still differ from the original pet if
                    // the app hid its stock eye. Keep all other features fixed,
                    // and compare the replacement against a truly empty layer.
                    for channel in FaceChannel.allCases {
                        var blank=art
                        blank[keyPath:channel.style] = -1
                        blank[keyPath:channel.frames] = [FaceFrame()]
                        let control=sample(apply(blank),0,label+" without "+channel.rawValue)
                        images[0].changes(from:control,pet.name,key:label+" "+channel.rawValue,
                                          floor:channel == .eyes ? 25 : 3)
                    }
                }
                if member { gallery[pet.name]=row }
            }
            if i%10==9 { print("Rendered",i+1,"pets,",issues.count,"issues"); fflush(stdout) }
        }
        let rows=PetSpecies.allCases.map { ($0.favorite,gallery[$0.favorite]!) }
        let controls=["Latte","Bean"].map { ($0,gallery[$0]!) }
        try sheet(controls,to:output.appendingPathComponent("FaceRenderContrast.png"))
        for first in Swift.stride(from:0,to:rows.count,by:7) {
            let page=Array(rows[first..<min(first+7,rows.count)])
            try sheet(page,to:output.appendingPathComponent("FaceRender\(first/7+1).png"))
        }
        for key in minimum.keys.sorted() {print("Minimum changed pixels",key,minimum[key]!)}
        for issue in issues {print("FAILED",issue)}
        fflush(stdout)
        if !issues.isEmpty { exit(1) }
        print("FaceRender PASS •",files.count,"pets,",rows.count,"families,",frames,"Metal renders")
    }
}

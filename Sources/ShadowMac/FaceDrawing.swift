import AppKit
import Metal
import ShadowCore

/// Artwork lives in feature-local coordinates, never in screen pixels.
enum FaceChannel: String, CaseIterable, Identifiable {
    case eyes = "Eyes", nose = "Nose", mouth = "Mouth"
    var id: Self {self}
    var bit: UInt32 { self == .eyes ? 1 : self == .nose ? 2 : 4 }
    var size:(Int, Int) {self == .eyes ? (512,192) : self == .nose ? (256,192) : (256,160)}
    var cuts:[String] {
        switch self {
        case .eyes: return ["Round","Oval","Almond"]
        case .nose: return ["Button","Triangle","Heart"]
        case .mouth: return ["Smile","W","Grin"]
        }
    }
    var frames:WritableKeyPath<FaceArt,[FaceFrame]?> {
        switch self {case .eyes:return \.eyeFrames; case .nose:return \.noseFrames;case .mouth:return \.mouthFrames}
    }
    var style:WritableKeyPath<FaceArt,Int?> {
        switch self {case .eyes:return \.eyes;case .nose:return \.nose;case .mouth:return \.mouth}
    }
    var pigment:WritableKeyPath<FaceArt,UInt32?> {
        switch self {case .eyes:return \.iris;case .nose:return \.noseTint;case .mouth:return \.mouthTint}
    }
    var color:UInt32 {self == .eyes ? 0xf5b842:self == .nose ? 0xf08383:0x552038}
}
struct InkPoint: Codable, Equatable {
    var x,y:Double
    var valid:Bool { (0...1).contains(x) && (0...1).contains(y) }
}
struct InkLine: Codable, Equatable {
    var color:UInt32
    var width:Double
    var opacity:Double = 1
    var erase=false
    var points:[InkPoint]
    var valid:Bool {
        color<=0xffffff && (0.005...0.50).contains(width) && (0...1).contains(opacity)
            && !points.isEmpty && points.allSatisfy(\.valid)
    }
    var reflected:InkLine {
        var next=self
        next.points=points.map {InkPoint(x:1-$0.x,y:$0.y)}
        return next
    }
}
struct FaceFrame: Codable, Equatable {
    var track:Int = -1
    var ticks=10
    var strokes:[InkLine]=[]
    var valid:Bool {
        (-5..<Int(SCClipCount.rawValue)).contains(track) && (1...100).contains(ticks)
            && strokes.count<=256 && strokes.reduce(0,{$0+$1.points.count})<=8192 && strokes.allSatisfy(\.valid)
    }
    var key:SCExpressionKey {SCExpressionKey(track:Int32(track),ticks:Int32(ticks))}
    func raster(_ channel:FaceChannel) -> Data? {
        guard valid else {return nil}
        var points=[SCInkPoint](),lines=[SCInkStroke]()
        for stroke in strokes {
            lines.append(SCInkStroke(first:Int32(points.count),count:Int32(stroke.points.count),
                color:Int32(stroke.color),erase:stroke.erase ? 1:0,width:Float(stroke.width),opacity:Float(stroke.opacity)))
            points.append(contentsOf:stroke.points.map {SCInkPoint(x:Float($0.x),y:Float($0.y))})
        }
        let (w,h)=channel.size
        var rgba=Data(count:w*h*4)
        let result=rgba.withUnsafeMutableBytes { bytes in
            sc_face_ink_raster(points,Int32(points.count),lines,Int32(lines.count),
                Int32(w),Int32(h),bytes.bindMemory(to:UInt8.self).baseAddress,Int32(bytes.count))
        }
        return result==1 ? rgba:nil
    }
    func image(_ channel:FaceChannel) -> CGImage? {
        let (w,h)=channel.size
        guard let data=raster(channel), let provider=CGDataProvider(data:data as CFData) else {return nil}
        return CGImage(width:w,height:h,bitsPerComponent:8,bitsPerPixel:32,bytesPerRow:w*4,
            space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGBitmapInfo(rawValue:CGImageAlphaInfo.premultipliedLast.rawValue),
            provider:provider,decode:nil,shouldInterpolate:true,intent:.defaultIntent)
    }
}

struct FaceArt: Codable, Equatable {
    var eyes,nose,mouth:Int?
    var iris,otherIris,noseTint,mouthTint:UInt32?
    var eyeFrames,noseFrames,mouthFrames:[FaceFrame]?
    var valid:Bool {
        guard [iris,otherIris,noseTint,mouthTint].compactMap({$0}).allSatisfy({$0<=0xffffff}) else {return false}
        var total=0
        for channel in FaceChannel.allCases {
            let kind=self[keyPath:channel.style] ?? 0
            guard (-1...3).contains(kind) else {return false}
            if let rows=self[keyPath:channel.frames] {
                guard rows.count<=48, rows.contains(where:{$0.track == -1}),rows.allSatisfy(\.valid) else {return false}
                total+=rows.reduce(0) {n,r in n+r.strokes.reduce(0,{$0+$1.points.count})}
            } else if kind == -1 {return false}
        }
        return total<=240_000
    }
    var ink:UInt32 {
        FaceChannel.allCases.reduce(0) { $0 | (self[keyPath:$1.style] == -1 ? $1.bit : 0) }
    }
    var active:UInt32 {
        FaceChannel.allCases.reduce(0) { $0 | ((self[keyPath:$1.style] ?? 0) != 0 ? $1.bit : 0) }
    }
    var hasMesh:Bool {active & ~ink != 0}
    func native(_ face:SCCreatorFace) -> SCFaceParts {
        func rgb(_ value:UInt32?) -> Int32 {value.map {Int32($0)} ?? -1}
        return SCFaceParts(eyes:Int32(eyes ?? 0),nose:Int32(nose ?? 0),mouth:Int32(mouth ?? 0),
            iris:rgb(iris),otherIris:rgb(otherIris),noseTint:rgb(noseTint),mouthTint:rgb(mouthTint),sculpt:face)
    }
}

extension PetFinish {
    var drawings:FaceArt { creator?.expressions ?? FaceArt() }
}

/// Per-coat texture cache. Animated faces use at most three recently shown
/// frames per feature, even in recipes with long sequences.
final class FacePlayback {
    struct Selection:Equatable { var channel:FaceChannel; var index:Int }
    let art:FaceArt
    let keys:[FaceChannel:[SCExpressionKey]]
    private var textures:[FaceChannel:[(Int,MTLTexture)]]=[:]
    init(_ art:FaceArt) {
        self.art=art
        keys=Dictionary(uniqueKeysWithValues:FaceChannel.allCases.map { c in
            (c,(art[keyPath:c.frames] ?? []).map(\.key))
        })
    }
    func bind(_ encoder:MTLRenderCommandEncoder,_ device:MTLDevice,_ pose:inout SCPortrait,
              _ selected:Selection?) -> UInt32 {
        var automatic:UInt32=0
        for (slot,c) in FaceChannel.allCases.enumerated() where art[keyPath:c.style] == -1 {
            guard let frames=art[keyPath:c.frames],let k=keys[c] else {continue}
            let sample=sc_expression_sample(&pose,k,Int32(k.count))
            let editing=selected?.channel==c
            let i=editing ? selected!.index:Int(sample.frame)
            guard frames.indices.contains(i) else {continue}
            if !editing && sample.automatic != 0 {automatic |= c.bit}
            var list=textures[c] ?? []
            let tex:MTLTexture
            if let found=list.firstIndex(where:{$0.0==i}) {
                tex=list.remove(at:found).1
            } else {
                let (w,h)=c.size
                let desc=MTLTextureDescriptor.texture2DDescriptor(pixelFormat:.rgba8Unorm,width:w,height:h,mipmapped:false)
                desc.usage = .shaderRead
                guard let bytes=frames[i].raster(c),let tile=device.makeTexture(descriptor:desc) else {continue}
                bytes.withUnsafeBytes {
                    tile.replace(region:MTLRegionMake2D(0,0,w,h),mipmapLevel:0,withBytes:$0.baseAddress!,bytesPerRow:w*4)
                }
                tex=tile
            }
            list.insert((i,tex),at:0)
            if list.count>3 {list.removeLast()}
            textures[c]=list
            encoder.setFragmentTexture(tex,index:slot+2)
        }
        return automatic
    }
}

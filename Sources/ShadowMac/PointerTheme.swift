import AppKit
import SwiftUI

/// Desktop-only. Leave the saved pet pointer style intact while using a theme.
enum PointerTheme:String,CaseIterable,Codable {
    case ink="Inkwell", honey="Honey", lagoon="Lagoon", orchid="Orchid", fern="Fern", ember="Ember"

    private var palette:(UInt32,UInt32,UInt32) {
        switch self {
        case .ink: return (0xffffff,0x171b26,0x333c53)
        case .honey: return (0xfff9eb,0x40232c,0xffbf42)
        case .lagoon: return (0xf2ffff,0x093450,0x4ae2ef)
        case .orchid: return (0xfff1ff,0x391c4a,0xe0a0ff)
        case .fern: return (0xf5ffe8,0x0e3d31,0x90e4a2)
        case .ember: return (0xfff6df,0x4f1827,0xff7764)
        }
    }
    func style(size:Double) -> DotStyle {
        let (white,stroke,fill)=palette
        var dot=DotStyle()
        dot.inner=fill;dot.outer=white;dot.outline=stroke
        dot.diameter = max(7,min(18,size))
        dot.arrows.length = min(28,max(20,24+(dot.diameter-9)))
        dot.arrows.open = self == .lagoon || self == .ember
        dot.writing.kind = self == .fern || self == .ink ? .beam : self == .lagoon ? .slim : .ends
        dot.writing.color = self == .ink ? stroke : fill
        dot.writing.height = dot.arrows.length-3
        dot.writing.weight = self == .ink ? 1.65:2
        return dot
    }

    /// The very tip of each arrow and index finger is the exact mouse coordinate.
    /// Core Animation places a transparent square centered on that point.
    func image(link:Bool,style:DotStyle,density:Double) -> CGImage {
        let n=Int(ceil(64*max(1,min(6,density))))
        let c=CGContext(data:nil,width:n,height:n,bitsPerComponent:8,bytesPerRow:0,
            space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
        c.translateBy(x:Double(n)/2,y:Double(n)/2)
        let factor=Double(n)/64 * min(1.17,max(0.78,style.diameter/10))
        c.scaleBy(x:factor,y:-factor)
        c.setLineJoin(.round);c.setLineCap(.round)
        func paint(_ path:CGPath,_ fill:CGColor) {
            c.addPath(path);c.setStrokeColor(style.rim);c.setLineWidth(4.25);c.strokePath()
            c.addPath(path);c.setStrokeColor(style.line);c.setFillColor(fill);c.setLineWidth(1.8);c.drawPath(using:.fillStroke)
        }
        let path=CGMutablePath()
        if link {
            path.move(to:CGPoint(x:-2,y:12))
            path.addLine(to:CGPoint(x:-2,y:2))
            path.addCurve(to:CGPoint(x:2.4,y:2),control1:CGPoint(x:-2,y:-0.85),control2:CGPoint(x:2.4,y:-0.85))
            path.addLine(to:CGPoint(x:2.4,y:8))
            for i in 0..<3 {
                let x=2.4+Double(i)*3.65, y=8+Double(i)
                path.addCurve(to:CGPoint(x:x+3.65,y:y+1),control1:CGPoint(x:x+1,y:y-1.9),control2:CGPoint(x:x+3.65,y:y-1.1))
            }
            path.addCurve(to:CGPoint(x:10.5,y:21),control1:CGPoint(x:14,y:15),control2:CGPoint(x:12.3,y:19))
            path.addLine(to:CGPoint(x:1,y:21))
            path.addCurve(to:CGPoint(x:-6.5,y:12.8),control1:CGPoint(x:-2,y:18.8),control2:CGPoint(x:-7.4,y:14))
            path.addQuadCurve(to:CGPoint(x:-2,y:12),control:CGPoint(x:-6.3,y:9.5))
            path.closeSubpath()
            paint(path,style.rim)
            paint(CGPath(roundedRect:CGRect(x:0,y:20,width:11.5,height:4),cornerWidth:1.7,cornerHeight:1.7,transform:nil),style.center)
        } else {
            path.move(to:.zero)
            switch self {
            case .lagoon,.ember:
                path.addLine(to:CGPoint(x:18,y:14))
                path.addLine(to:CGPoint(x:9.5,y:14.6))
                path.addLine(to:CGPoint(x:4.2,y:21))
            case .fern,.orchid:
                path.addCurve(to:CGPoint(x:16.8,y:14.9),control1:CGPoint(x:3,y:2),control2:CGPoint(x:15,y:10))
                path.addQuadCurve(to:CGPoint(x:9.4,y:15),control:CGPoint(x:16,y:16))
                path.addLine(to:CGPoint(x:12,y:21))
                path.addQuadCurve(to:CGPoint(x:8,y:22.6),control:CGPoint(x:11,y:24.8))
                path.addLine(to:CGPoint(x:5,y:16.6))
                path.addQuadCurve(to:CGPoint(x:0,y:19.6),control:CGPoint(x:-0.5,y:22.8))
            default:
                for (x,y) in [(16.4,14.4),(9.2,14.4),(12.7,21.7),(8.3,23.7),(4.8,16.4),(0,21.3)] {
                    path.addLine(to:CGPoint(x:x,y:y))
                }
            }
            path.closeSubpath()
            paint(path,style.center)
            c.setStrokeColor(style.rim.copy(alpha:0.84)!)
            c.setLineWidth(1.28)
            c.move(to:CGPoint(x:3,y:6));c.addLine(to:CGPoint(x:self == .lagoon || self == .ember ? 4.7:3,y:13))
            c.strokePath()
        }
        return c.makeImage()!
    }
}

struct PointerThemes:View {
    let panel:Bool
    @ObservedObject var prefs:Preferences
    @Environment(\.look) private var look
    var body:some View {
        VStack(spacing:6) {
            LazyVGrid(columns:Array(repeating:GridItem(.flexible(),spacing:7),count:3),spacing:7) {
                ForEach(PointerTheme.allCases,id:\.self) { theme in
                    let chosen=prefs.pointerTheme == theme
                    let color=theme.style(size:10)
                    let card=RoundedRectangle(cornerRadius:13,style:.continuous)
                    Button { prefs.pointerTheme=theme } label:{
                        VStack(spacing:0) {
                            HStack(spacing:1) {
                                Image(decorative:theme.image(link:false,style:color,density:3),scale:3)
                                    .offset(x:-9,y:-11).frame(width:27,height:34)
                                Image(decorative:theme.image(link:true,style:color,density:3),scale:3)
                                    .offset(x:-3,y:-11).frame(width:27,height:34)
                            }
                            Text(theme.rawValue).font(.round(13,.bold)).lineLimit(1).minimumScaleFactor(0.8)
                        }
                        .foregroundStyle(look.ink).frame(maxWidth:.infinity,minHeight:panel ? 55 : 60)
                        .background(chosen ? look.full:look.pale,in:card)
                        .overlay(card.strokeBorder(chosen ? look.strong:.clear,lineWidth:2))
                        .contentShape(card)
                    }.buttonStyle(.plain).accessibilityAddTraits(chosen ? .isSelected:[])
                }
            }
            if panel, let theme=prefs.pointerTheme {
                ThemeSamples(theme:theme,size:prefs.themeSize)
            }
            HStack {
                Text("Small")
                Slide(name:"Cursor size",said:"Cursor size",value:$prefs.themeSize,range:8...14,step:1)
                Text("Large")
            }.font(.round(13,.bold)).foregroundStyle(look.soft).frame(height:31)
        }
    }
}

private struct ThemeSamples: View {
    let theme: PointerTheme
    let size: Double
    @Environment(\.look) private var look
    var body: some View {
        let style=theme.style(size:size)
        return HStack(spacing:0) {
            ForEach(0..<5,id:\.self) { index in
                let labels=["Arrow","Text","Link","Resize","Busy"]
                let glyphs:[CursorGlyph]=[.tip(theme,link:false),.tip(theme,link:false),.tip(theme,link:true),.arrow(.horizontal),.tool(.busy)]
                let role=glyphs[index]
                VStack(spacing:2) {
                    Group {
                        if index==1 {
                            let path=Path(style.writing.path).offsetBy(dx:14,dy:15)
                            ZStack {
                                path.stroke(Color(cgColor:style.writing.outline),lineWidth:style.writing.width+2)
                                path.stroke(Color(cgColor:style.writing.ink),lineWidth:style.writing.width)
                            }.frame(width:28,height:30)
                        } else {
                            Image(decorative:role.image(style:style,scale:2),scale:2)
                                .offset(x:index==0 ? -8 : index==2 ? -3 : 0,y:index==0 || index==2 ? -11 : 0)
                        }
                    }.frame(width:45,height:34)
                    Text(labels[index]).font(.round(11,.semibold)).foregroundStyle(look.soft)
                }.frame(maxWidth:.infinity)
            }
        }.padding(.vertical,3)
    }
}

/// Inspect the exact glyph on two contrasting surfaces without moving or
/// hiding the system cursor. Only the busy indicator rotates.
struct CursorDesk: View {
    let theme: PointerTheme
    let size: Double
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var role = 0
    private let names = ["Arrow","Text","Link","Resize","Busy"]

    private var style: DotStyle { theme.style(size:size) }
    private var glyph: CursorGlyph {
        switch role {
        case 2: return .tip(theme,link:true)
        case 3: return .arrow(.horizontal)
        case 4: return .tool(.busy)
        default: return .tip(theme,link:false)
        }
    }
    @ViewBuilder private var sample: some View {
        if role==1 {
            let text=style.writing
            let path=Path(text.path).offsetBy(dx:22,dy:22)
            ZStack {
                path.stroke(Color(cgColor:text.outline),lineWidth:text.width+2)
                path.stroke(Color(cgColor:text.ink),lineWidth:text.width)
            }.frame(width:44,height:44)
        } else {
            let art=Image(decorative:glyph.image(style:style,scale:6),scale:6)
                .offset(x:role==0 ? -8 : role==2 ? -3:0,y:role==0 || role==2 ? -11:0)
            if role==4 && !reduced {
                TimelineView(.animation(minimumInterval:1/30)) { frame in
                    art.rotationEffect(.degrees(frame.date.timeIntervalSinceReferenceDate.truncatingRemainder(dividingBy:0.94)*360/0.94))
                }
            } else { art }
        }
    }
    var body: some View {
        VStack(alignment:.leading,spacing:12) {
            HStack {
                Text(theme.rawValue).font(.round(29,.heavy)).foregroundStyle(look.ink)
                Spacer()
                Text("Cursor only").font(.round(14,.medium)).foregroundStyle(look.soft)
            }
            HStack(spacing:0) {
                ForEach([false,true],id:\.self) { dark in
                    ZStack {
                        dark ? Color(red:0.094,green:0.086,blue:0.136) : Color(red:1,green:0.962,blue:0.876)
                        sample.scaleEffect(2.8)
                    }
                }
            }.clipShape(RoundedRectangle(cornerRadius:16,style:.continuous))
            .accessibilityElement().accessibilityLabel(theme.rawValue+" "+names[role]+" on light and dark")
            PetSegments(title:"Preview",items:Array(names.indices),selection:$role,label:{names[$0]},height:33)
            Text("Try a cursor state above. Your pet is still available in Pets, Play and Studio.")
                .font(.round(14,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
        }.padding(16).background(look.card,in:RoundedRectangle(cornerRadius:22,style:.continuous))
    }
}

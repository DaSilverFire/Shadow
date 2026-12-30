import SwiftUI
import AppKit

extension FaceChannel {
    /// A few editable brush marks give a new drawing its scale and center.
    func sketch(forShadow:Bool) -> FaceFrame {
        func mark(_ rgb:UInt32,_ width:Double,_ points:[(Double,Double)]) -> InkLine {
            InkLine(color:rgb,width:width,points:points.map {InkPoint(x:$0.0,y:$0.1)})
        }
        switch self {
        case .eyes:
            // Automatic blinks use the first opaque stroke along the upper rim.
            let a = [mark(forShadow ? 0xffd788:0x181321,0.50,[(0.25,0.40),(0.25,0.58)]),
                     mark(0xffcc56,0.415,[(0.25,0.42),(0.25,0.58)]),
                     mark(0x181321,0.296,[(0.25,0.407),(0.25,0.51)]),
                     mark(0xfff8e8,0.106,[(0.215,0.31)])]
            return FaceFrame(strokes:a+a.prefix(3).map(\.reflected)+[mark(0xfff8e8,0.106,[(0.715,0.31)])])
        case .nose:
            return FaceFrame(strokes:[mark(0xb24c5f,0.34,[(0.32,0.396),(0.68,0.396),(0.5,0.666),(0.32,0.396)]),
                mark(0xffcbb0,0.073,[(0.365,0.34),(0.45,0.34)])])
        case .mouth:
            let a=mark(0x722338,0.10,[(0.5,0.38),(0.46,0.50),(0.39,0.57),(0.33,0.565),(0.27,0.50)])
            var edge=a;edge.color=0xffdfc0;edge.width=0.183
            return FaceFrame(strokes:[edge,edge.reflected,a,a.reflected])
        }
    }
}

@MainActor extension CreatorSession {
    var frames: [FaceFrame] {finish.drawings[keyPath:channel.frames] ?? []}
    var cut: Int {finish.drawings[keyPath:channel.style] ?? 0}
    var sequenceIndices: [Int] {frames.indices.filter {frames[$0].track==track}}
    var inkIndex: Int? {
        let a=sequenceIndices
        return a.isEmpty ? nil : a[min(a.count-1,max(0,number))]
    }
    var viewingFrame: FacePlayback.Selection? {
        guard designingFace && mode == .face && !locked && cut == -1,let i=inkIndex else {return nil}
        return .init(channel:channel,index:i)
    }
    func editArt(_ change:(inout FaceArt)->Void) {
        alter { s in
            var art=s.expressions ?? FaceArt()
            change(&art)
            s.expressions = art == FaceArt() ? nil : art
        }
    }
    func chooseCut(_ choice:Int) {
        editArt { a in
            a[keyPath:channel.style] = choice == 0 ? nil : choice
            if choice == -1 && a[keyPath:channel.frames] == nil {
                a[keyPath:channel.frames]=[channel.sketch(forShadow:pet.name == "Shadow")]
            }
        }
        chooseTrack(-1)
    }
    func chooseTrack(_ id:Int,_ at:Int=0) {
        track=id
        number=max(0,min(at,sequenceIndices.count-1))
        invalidate()
    }
    func editFrame(_ change:(inout FaceFrame)->Void) {
        guard let i=inkIndex else {return}
        editArt {a in change(&a[keyPath:channel.frames]![i])}
    }
    func addFrame(copy: Bool) {
        guard frames.count<48,cut == -1 else {return}
        let index=inkIndex ?? frames.firstIndex(where:{$0.track == -1})
        guard let i=index else {return}
        var newFrame=copy ? frames[i] : FaceFrame()
        newFrame.track=track
        let target=inkIndex.map { $0+1 } ?? frames.count
        let n=sequenceIndices.firstIndex(of:i).map {$0+1} ?? 0
        editArt { $0[keyPath:channel.frames]?.insert(newFrame,at:target) }
        chooseTrack(track,n)
    }
    func removeFrame(all:Bool=false) {
        guard let i=inkIndex, track != -1 || (!all && sequenceIndices.count>1) else {return}
        editArt { a in
            if all {a[keyPath:channel.frames]?.removeAll {$0.track == track}}
            else {a[keyPath:channel.frames]?.remove(at:i)}
        }
        chooseTrack(track,number)
    }
    func shiftFrame(_ by:Int) {
        let a=sequenceIndices
        guard let i=inkIndex,let n=a.firstIndex(of:i),a.indices.contains(n+by) else {return}
        editArt { $0[keyPath:channel.frames]?.swapAt(i,a[n+by]) }
        chooseTrack(track,n+by)
    }
}

/// One mouse-down through mouse-up is one undo step, including its reflection.
/// Coordinates stay normalized even when the pad is expanded mid-session.
final class DrawingBoard: NSView {
    weak var doc: CreatorSession?
    var color:UInt32=0xffcc56
    var size=0.065, opacity=1.0
    var erasing=false,mirror=false, light=false
    private var cached:FaceFrame?, previous:FaceFrame?
    private var feature:FaceChannel = .eyes
    private var displayed:CGImage?,ghost:CGImage?
    private var base:[InkLine]?, line:InkLine?
    private var selection:FacePlayback.Selection?
    private var transaction:UInt64=0
    override var isFlipped:Bool {true}
    override func resetCursorRects() {addCursorRect(bounds,cursor:.crosshair)}
    func show(_ doc:CreatorSession,_ onion:Bool) {
        self.doc=doc
        let now=doc.inkIndex.map {doc.frames[$0]}
        let prior=onion && doc.number>0 && doc.sequenceIndices.indices.contains(doc.number-1)
            ? doc.frames[doc.sequenceIndices[doc.number-1]]:nil
        if now != cached || feature != doc.channel { displayed=now?.image(doc.channel) }
        if prior != previous || feature != doc.channel { ghost=prior?.image(doc.channel) }
        feature=doc.channel;cached=now;previous=prior;needsDisplay=true
    }
    override func draw(_ dirtyRect:NSRect) {
        guard let context=NSGraphicsContext.current?.cgContext else {return}
        let tone=light ? 0.86:0.245
        NSColor(white:tone,alpha:1).setFill();bounds.fill()
        NSColor(white:tone+0.035,alpha:1).setFill()
        for row in 0...Int(bounds.height/14) {
            for col in stride(from:row%2,through:Int(bounds.width/14),by:2) {
                NSRect(x:col*14,y:row*14,width:14,height:14).fill()
            }
        }
        context.setStrokeColor(NSColor(white:light ? 0:1,alpha:0.32).cgColor)
        context.setLineWidth(1);context.setLineDash(phase:0,lengths:[3,4])
        context.move(to:CGPoint(x:0,y:bounds.midY));context.addLine(to:CGPoint(x:bounds.maxX,y:bounds.midY))
        for x in feature == .eyes ? [0.25,0.5,0.75] : [0.5] {
            context.move(to:CGPoint(x:x*bounds.width,y:0));context.addLine(to:CGPoint(x:x*bounds.width,y:bounds.height))
        }
        context.strokePath()
        context.saveGState()
        context.translateBy(x:0,y:bounds.height);context.scaleBy(x:1,y:-1)
        if let ghost {context.setAlpha(0.24);context.draw(ghost,in:bounds);context.setAlpha(1)}
        if let displayed {context.draw(displayed,in:bounds)}
        context.restoreGState()
    }
    override func mouseDown(with event:NSEvent) {
        guard let doc,let selected=doc.viewingFrame else {return}
        doc.message="";doc.begin();transaction=doc.transaction
        selection=selected;base=doc.frames[selected.index].strokes
        line=InkLine(color:color,width:size,opacity:opacity,erase:erasing,points:[])
        append(event)
    }
    private func append(_ event:NSEvent) {
        guard let doc,transaction==doc.transaction,doc.viewingFrame==selection,let base,var next=line,bounds.width>0,bounds.height>0 else {return}
        let at=convert(event.locationInWindow,from:nil)
        let point=InkPoint(x:min(1,max(0,at.x/bounds.width)),y:min(1,max(0,at.y/bounds.height)))
        if let p=next.points.last,hypot((p.x-point.x)*bounds.width,(p.y-point.y)*bounds.height)<0.9 {return}
        next.points.append(point)
        let marks=base+(mirror ? [next,next.reflected]:[next])
        guard marks.count<=256,marks.reduce(0,{$0+$1.points.count})<=8192 else {
            doc.message="Frame full. Start another frame or undo a stroke.";return
        }
        line=next
        doc.editFrame {$0.strokes=marks}
    }
    override func mouseDragged(with event:NSEvent) {append(event)}
    override func mouseUp(with event:NSEvent) {append(event);end()}
    func end() {
        if line != nil,let doc,doc.transaction==transaction {doc.finishDrag()}
        line=nil;base=nil;selection=nil
    }
    override func viewWillMove(toWindow newWindow:NSWindow?) {if newWindow==nil {end()}}
}

private struct DrawingPad: NSViewRepresentable {
    @ObservedObject var doc: CreatorSession
    let color:UInt32, size:Double, opacity:Double
    let erasing:Bool,mirror:Bool,light:Bool,onion:Bool
    func makeNSView(context:Context)->DrawingBoard {
        let v=DrawingBoard()
        v.setAccessibilityElement(true);v.setAccessibilityLabel("Draw on the selected face frame")
        v.setAccessibilityIdentifier("creator.drawing")
        return v
    }
    func updateNSView(_ view:DrawingBoard,context:Context) {
        view.color=color;view.size=size;view.opacity=opacity;view.mirror=mirror
        view.erasing=erasing;view.light=light
        view.show(doc,onion)
    }
}

struct ExpressionEditor: View {
    @ObservedObject var doc:CreatorSession
    @Environment(\.look) private var look
    @State private var erasing=false
    @State private var mirrored=true
    @State private var light=false
    @State private var onion=false
    @State private var enlarged=false
    @State private var loop=false
    @State private var color:UInt32=0xffda8b
    @State private var size=7.0
    @State private var opacity=100.0
    private var helpers:CreatorInspector {CreatorInspector(doc:doc,controlLook:look)}
    private var channel:FaceChannel {doc.channel}
    private var seq:[Int] {doc.sequenceIndices}
    private var art:FaceArt {doc.finish.drawings}
    private var actionNames:[Int:String] {[-1:"Rest",-2:"Blink",-3:"Happy",-4:"Voice",-5:"Sleep"]}
    private var aspect:Double {Double(channel.size.0)/Double(channel.size.1)}
    private func action(_ num:Int) -> String {
        if let n=actionNames[num] {return n}
        return Clip(rawValue:Int32(num)).map{doc.current.label($0)} ?? "Move"
    }
    var body:some View {
        VStack(alignment:.leading,spacing:11) {
            PetSegments(title:"Feature",items:FaceChannel.allCases,selection:Binding(get:{channel},set:{ value in
                loop=false;doc.channel=value;doc.chooseTrack(-1);doc.message=""
                mirrored=value == .eyes;erasing=false
            }),label:{$0.rawValue},height:28)
            HStack(spacing:7) {
                forMode(0,"Original","arrow.counterclockwise")
                forMode(1,"3D","cube.fill")
                forMode(-1,"Draw","pencil.tip")
            }
            if doc.cut>0 {mesh}
            else if doc.cut == -1 {drawing}
            else {
                Text("Keep the original \(channel.rawValue.lowercased()), choose a 3D shape or draw a new one. You can mix these on the same pet.")
                    .font(.round(13,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
            }
            if channel == .eyes { DetailInspector(doc:doc,tab:.expression) }
        }
        .onDisappear {loop=false}
        .onChange(of:doc.finish) {_,_ in
            loop=false
            if !seq.indices.contains(doc.number) && doc.number != 0 {doc.chooseTrack(doc.track,doc.number)}
        }
        .task(id:loop) {
            guard loop else {return}
            do {
                while !Task.isCancelled,let i=doc.inkIndex,seq.count>1 {
                    let frame=doc.frames[i]
                    try await Task.sleep(for:.milliseconds(max(45,frame.ticks*18)))
                    guard loop,let n=seq.firstIndex(of:i) else {return}
                    doc.chooseTrack(doc.track,(n+1)%seq.count)
                }
            } catch {return}
        }
    }
    private func forMode(_ id:Int,_ title:String,_ symbol:String) -> some View {
        let active=doc.cut==id || (id==1 && doc.cut>0)
        return Button {
            if !active {loop=false;doc.chooseCut(id)}
        } label:{
            Label(title,systemImage:symbol).font(.round(12,.bold)).lineLimit(1).minimumScaleFactor(0.8)
                .frame(maxWidth:.infinity,minHeight:34)
                .foregroundStyle(active ? look.onStrong:look.ink)
                .background(active ? look.strong:look.pale,in:RoundedRectangle(cornerRadius:11))
                .contentShape(Rectangle())
        }.buttonStyle(.plain).accessibilityIdentifier("face."+title)
    }
    @ViewBuilder private var mesh:some View {
        if channel == .eyes { DetailInspector(doc:doc,tab:.eyes) }
        else {
            PetSegments(title:"Style",items:[1,2,3],selection:Binding(get:{doc.cut},set:{doc.chooseCut($0)}),
                        label:{channel.cuts[$0-1]},height:30)
        }
        dye(channel == .eyes ? "Left iris":channel.rawValue,channel.pigment)
        if channel == .eyes {dye("Right iris",\.otherIris)}
        Text("Your 3D features follow the pet’s movement. Switch to Draw to make individual frames.")
            .font(.round(12,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
    }
    private func dye(_ title:String,_ key:WritableKeyPath<FaceArt,UInt32?>) -> some View {
        VStack(spacing:6) {
            HStack {
                Text(title).font(.round(14,.bold));Spacer()
                Button("Use pet color") {doc.editArt {$0[keyPath:key]=nil}}
                    .press(Press(height:26,side:9,size:11)).disabled(art[keyPath:key]==nil)
            }
            helpers.swatches(art[keyPath:key] ?? 0xffffffff) {value in doc.editArt {$0[keyPath:key]=value}}
        }
    }
    private func icon(_ title:String,_ name:String,_ active:Bool=false,task:@escaping()->Void) -> some View {
        Button(action:task){Image(systemName:name)}
            .press(.disc(29,size:12,on:active)).help(title).accessibilityLabel(title)
            .accessibilityIdentifier("face."+title)
    }
    private func trackButton(_ id:Int) -> some View {
        Button {
            loop=false;doc.chooseTrack(id)
        } label:{
            Text(action(id)+(doc.frames.contains {$0.track == id} ? "  •":""))
        }
    }
    private var trackMenu:some View {
        Menu {
            ForEach([-1,-2,-3,-4,-5],id:\.self) {trackButton($0)}
            Divider()
            ForEach(Clip.shelf.indices,id:\.self) {n in
                Menu(Clip.shelf[n].0) {ForEach(Clip.shelf[n].1) {trackButton(Int($0.rawValue))}}
            }
            Menu("Other moves") {
                ForEach(Clip.allCases.filter {!Clip.shelf.flatMap(\.1).contains($0)}) {trackButton(Int($0.rawValue))}
            }
        } label:{
            Text((doc.track>=0 ? "Move · ":"")+action(doc.track)).font(.round(13,.bold))
                .lineLimit(1).frame(maxWidth:.infinity,alignment:.leading)
        }.menuStyle(.borderlessButton).accessibilityLabel("Choose expression or motion")
    }
    @ViewBuilder private var drawing:some View {
        HStack(spacing:6) {
            trackMenu.frame(maxWidth:.infinity,alignment:.leading)
            if !seq.isEmpty {
                icon(loop ? "Pause frames":"Loop frames",loop ? "pause.fill":"play.fill",loop){loop.toggle()}
                    .disabled(seq.count<2)
                icon("Add blank frame","plus"){loop=false;doc.addFrame(copy:false)}.disabled(doc.frames.count>=48)
                icon("Copy frame","square.on.square"){loop=false;doc.addFrame(copy:true)}.disabled(doc.frames.count>=48)
                Menu {
                    Button("Move earlier"){doc.shiftFrame(-1)}.disabled(doc.number==0)
                    Button("Move later"){doc.shiftFrame(1)}.disabled(doc.number>=seq.count-1)
                    Button("Clear drawing"){doc.editFrame{$0.strokes=[]}}
                    Button("Delete frame"){doc.removeFrame()}.disabled(doc.track == -1 && seq.count<=1)
                    if doc.track != -1 {Button("Restore automatic animation"){doc.removeFrame(all:true)}}
                } label:{Image(systemName:"ellipsis.circle").font(.system(size:15))}
                    .menuStyle(.borderlessButton).frame(width:32).accessibilityLabel("Frame options")
            }
        }
        if let i=doc.inkIndex {
            if seq.count>1 {strip}
            pad
            tools
            helpers.slider("Duration",Double(doc.frames[i].ticks),1...100) {v in doc.editFrame{$0.ticks=Int(v)}}
            Text(doc.track == -1 ? "Rest frames animate automatically. Choose Blink, Voice or a move to draw your own version." :
                "These frames replace the automatic motion for \(action(doc.track)). Duration is relative to the other frames.")
                .font(.round(12,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
        } else {
            Label("Automatic",systemImage:"sparkles").font(.round(15,.bold))
            Text("Your rest drawing follows this action until you add a frame.")
                .font(.round(13,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
            HStack {
                Button("Copy rest") {doc.addFrame(copy:true)}.press(Press(kind:.strong,height:34,size:13,wide:true))
                Button("Start blank") {doc.addFrame(copy:false)}.press(Press(height:34,size:13,wide:true))
            }.disabled(doc.frames.count>=48)
            if doc.frames.count>=48 {Text("All 48 frames are in use. Delete a frame to free a space.")}
        }
    }
    private var strip:some View {
        ScrollViewReader {proxy in
            ScrollView(.horizontal,showsIndicators:false) {
                HStack(spacing:4) {
                    ForEach(seq.indices,id:\.self) {n in
                        Button("\(n+1)") {loop=false;doc.chooseTrack(doc.track,n)}
                            .press(Press(kind:seq[n]==doc.inkIndex ? .strong:.pale,height:26,side:10,size:12))
                            .accessibilityLabel("Frame \(n+1)").id(n)
                    }
                }
            }.onChange(of:doc.number,initial:true) {_,new in proxy.scrollTo(new,anchor:.center)}
        }
    }
    private var pad:some View {
        DrawingPad(doc:doc,color:color,size:size/100,opacity:opacity/100,
                   erasing:erasing,mirror:mirrored,light:light,onion:onion)
            .aspectRatio(aspect,contentMode:.fit).frame(maxWidth:.infinity)
            .clipShape(RoundedRectangle(cornerRadius:13))
            .overlay(RoundedRectangle(cornerRadius:13).stroke(look.groove))
            .disabled(loop)
    }
    private var tools:some View {
        VStack(spacing:8) {
            HStack(spacing:5) {
                icon("Brush","paintbrush.pointed.fill",!erasing){erasing=false}
                icon("Eraser","eraser.fill",erasing){erasing=true}
                icon("Mirror strokes","arrow.left.and.right.righttriangle.left.righttriangle.right",mirrored){mirrored.toggle()}
                icon("Trace previous frame","square.2.layers.3d",onion){onion.toggle()}.disabled(doc.number==0)
                icon("Switch background","circle.lefthalf.filled",light){light.toggle()}
                Spacer(minLength:0)
                icon("Expand drawing pad","arrow.up.left.and.arrow.down.right"){loop=false;enlarged=true}
                    .popover(isPresented:$enlarged) {largePad}
            }
            helpers.swatches(color) {color=$0;erasing=false}
            helpers.slider("Brush size",size,0.5...50,step:0.5,suffix:"%"){size=$0}
            helpers.slider("Opacity",opacity,1...100,suffix:"%"){opacity=$0}
        }
    }
    private var largePad:some View {
        VStack(spacing:12) {
            HStack {
                Text(channel.rawValue+" · "+action(doc.track)).font(.round(15,.bold));Spacer()
                icon("Undo","arrow.uturn.backward"){doc.undo()}.disabled(!doc.canUndo)
                icon("Redo","arrow.uturn.forward"){doc.undo(true)}.disabled(!doc.canRedo)
                icon("Eraser","eraser.fill",erasing){erasing.toggle()}
                icon("Mirror strokes","arrow.left.and.right.righttriangle.left.righttriangle.right",mirrored){mirrored.toggle()}
                Button("Done"){enlarged=false}.press(Press(kind:.strong,height:30,size:13))
            }
            pad
            HStack(spacing:18) {
                helpers.swatches(color){color=$0;erasing=false}
                helpers.slider("Size",size,0.5...50,step:0.5,suffix:"%"){size=$0}
            }
        }.padding(16).frame(width:channel == .eyes ? 620:510).background(look.card)
    }
}

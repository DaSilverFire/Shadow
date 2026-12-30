import SwiftUI
import AppKit

/// The three tools use the same surface, transaction history and color picker.
struct CreatorInspector: View {
    @ObservedObject var doc: CreatorSession
    @Environment(\.look) private var look
    var controlLook: Look? = nil
    @State private var title=""
    @State private var showDrawer=false

    var body: some View {
        ScrollView {
            VStack(alignment:.leading,spacing:14) {
                switch doc.mode {
                case .paint: paint
                case .face:
                    PetSegments(title:"Edit face",items:[0,1,2],selection:Binding(get:{
                        doc.grooming ? 2:doc.designingFace ? 1:0
                    },set:{ value in
                        doc.finishDrag()
                        doc.designingFace=value==1;doc.grooming=value==2
                        doc.pan = .zero;doc.zoom=value==2 ? 1.22:1.72
                        doc.message="";doc.invalidate()
                    }),label:{["Shape","Custom face","Fur & ears"][$0]},height:30)
                    if doc.grooming {DetailInspector(doc:doc,tab:.grooming)}
                    else if doc.designingFace {ExpressionEditor(doc:doc)}
                    else {face}
                case .wear: wear
                }
            }
            .padding(.horizontal,18).padding(.top,14).padding(.bottom,20)
        }
        .id(doc.mode)
        .scrollIndicatorsFlash(onAppear:true)
        .disabled(doc.locked)
        .opacity(doc.locked ? 0.5:1)
    }

    private func heading(_ label:String, detail:String?=nil) -> some View {
        HStack {
            Text(label).font(.round(16,.heavy))
            Spacer()
            if let detail { Text(detail).font(.round(12,.semibold)).foregroundStyle(look.soft) }
        }
    }
    func slider(_ text:String,_ value:Double,_ limits:ClosedRange<Double>,step:Double=1,suffix:String="",
                        update:@escaping(Double)->Void) -> some View {
        let look = controlLook ?? self.look
        return HStack(spacing:8) {
            Text(text).font(.round(13,.semibold)).lineLimit(1).minimumScaleFactor(0.75)
                .frame(width:77,alignment:.leading)
            Slider(value:Binding(get:{max(limits.lowerBound,min(limits.upperBound,value))},set:update),in:limits,step:step,onEditingChanged:{ active in
                if active {doc.begin()} else {doc.finishDrag()}
            })
            .tint(look.strong).controlSize(.small).accessibilityLabel(text)
            .accessibilityIdentifier("creator.slider."+text)
            Text((value == value.rounded() ? String(Int(value)):String(format:"%.1f",value))+suffix).font(.round(12,.bold)).monospacedDigit()
                .foregroundStyle(look.soft).frame(width:44,alignment:.trailing)
        }
        .frame(minHeight:21)
    }

    private func color(_ code:UInt32) -> Color {
        let v=PetFinish.rgb(code)
        return Color(.sRGB,red:Double(v.x),green:Double(v.y),blue:Double(v.z))
    }
    func swatches(_ code:UInt32,apply:@escaping(UInt32)->Void) -> some View {
        let look = controlLook ?? self.look
        let inks:[UInt32]=[0xfff8e8,0xffda8b,0xf59149,0xef6272,0x9966bb,0x2f62a0,0x257c71,0x553a36,0x181321]
        return HStack(spacing:4) {
            ForEach(inks,id:\.self) { rgb in
                Button {
                    apply(rgb)
                } label:{
                    Circle().fill(color(rgb)).aspectRatio(1,contentMode:.fit)
                        .overlay(Circle().strokeBorder(look.ink.opacity(0.18)))
                        .padding(3).overlay(Circle().strokeBorder(code == rgb ? look.ink:Color.clear,lineWidth:2))
                }
                .buttonStyle(.plain).accessibilityLabel(String(format:"Color %06X",rgb))
            }
            ColorPicker("Custom color",selection:Binding(get:{color(code)},set:{ next in
                guard let rgb=NSColor(next).usingColorSpace(.sRGB) else {return}
                func channel(_ n:CGFloat)->UInt32 { UInt32((max(0,min(1,n))*255).rounded()) }
                apply(channel(rgb.redComponent)<<16 | channel(rgb.greenComponent)<<8 | channel(rgb.blueComponent))
            }),supportsOpacity:false)
            .labelsHidden().frame(width:46).help("Choose any color").accessibilityLabel("Custom color")
            PaletteButton(doc:doc,color:code,apply:apply)
        }.frame(maxHeight:40)
    }
    private var rule:some View {look.groove.frame(height:1)}
    private func option(_ title:String,_ symbol:String,active:Bool=false,action:@escaping()->Void) -> some View {
        Button(action:action) {
            VStack(spacing:5) {
                Image(systemName:symbol).font(.system(size:18,weight:.semibold)).frame(height:22)
                Text(title).font(.round(11,.bold)).lineLimit(1).minimumScaleFactor(0.72)
            }.frame(maxWidth:.infinity,minHeight:58)
                .foregroundStyle(active ? look.onStrong:look.ink)
                .background(active ? look.strong:look.pale,in:RoundedRectangle(cornerRadius:14,style:.continuous))
                .contentShape(Rectangle())
        }.buttonStyle(.plain).help(title).accessibilityIdentifier("creator."+title)
    }

    @ViewBuilder private var paint:some View {
        heading("Paint the coat",detail:doc.style.dabs.count>3800 ? "Nearly full" : "Layer \(doc.layer+1)")
        HStack(spacing:5) {
            option("Brush","paintbrush.pointed.fill",active:doc.brush.shape==0 && !doc.eraser) { doc.chooseBrush(0) }
            option("Erase","eraser.fill",active:doc.eraser) { doc.chooseBrush(-1) }
            option("Heart","heart.fill",active:doc.brush.shape==1) { doc.chooseBrush(1) }
            option("Star","star.fill",active:doc.brush.shape==2) { doc.chooseBrush(2) }
            option("Moon","moon.fill",active:doc.brush.shape==3) { doc.chooseBrush(3) }
        }
        if !doc.eraser {
            swatches(doc.brush.color) { doc.brush.color=$0;doc.updateStamp() }
        }
        VStack(spacing:7) {
            slider("Size",Double(doc.brush.radius)*400,4...180) {
                doc.brush.radius=($0/400);doc.updateStamp()
            }
            slider("Softness",Double(doc.brush.softness)*100,0...100,suffix:"%") {
                doc.brush.softness=($0/100);doc.updateStamp()
            }
            slider("Opacity",Double(doc.brush.opacity)*100,0...100,suffix:"%") {
                doc.brush.opacity=($0/100);doc.updateStamp()
            }
            if doc.brush.shape>0 {
                slider("Turn",Double(doc.brush.angle)*180/Double.pi,-180...180,suffix:"°") {
                    doc.brush.angle=($0*Double.pi/180);doc.updateStamp()
                }
            }
        }
        Toggle(isOn:Binding(get:{doc.brush.mirror},set:{ doc.brush.mirror=$0;doc.updateStamp() })) {
            Label("Mirror left and right",systemImage:"arrow.left.and.right.righttriangle.left.righttriangle.right")
                .font(.round(13,.bold))
        }.toggleStyle(.switch).controlSize(.small).tint(look.strong).accessibilityIdentifier("creator.mirror")
        if let i=doc.editingStamp,doc.focusedDab != nil {
            HStack {
                Button("Remove stamp") {
                    doc.alter { $0.dabs.remove(at:i) };doc.editingStamp=nil
                }.press(Press(height:31,size:12))
                Spacer()
                Button("Apply stamp") {doc.editingStamp=nil}
                    .press(Press(kind:.strong,height:31,size:12))
            }
        }
        rule
        heading("Layers",detail:"Top layer first")
        VStack(spacing:4) {
            ForEach([3,2,1,0],id:\.self) { i in layerRow(i) }
        }
        Text("Drag to paint. Tap with a stamp, then drag it into place. An eraser only affects the selected layer.")
            .font(.round(12,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
    }
    private func layerRow(_ i:Int) -> some View {
        let count=doc.style.dabs.filter{$0.layer==i}.count
        let active=doc.layer==i
        return HStack(spacing:6) {
            Button {
                doc.layer=i; doc.editingStamp=nil
            } label:{
                HStack {
                    Image(systemName:count==0 ? "square.dashed":"square.stack.fill").frame(width:19)
                    Text("Layer \(i+1)").font(.round(13,.bold))
                    Spacer()
                    Text(count==0 ? "Empty":"\(count)").font(.round(11,.bold)).opacity(0.72)
                }.padding(.horizontal,10).frame(height:32)
                    .foregroundStyle(active ? look.onStrong:look.ink)
                    .background(active ? look.strong:look.pale,in:RoundedRectangle(cornerRadius:10))
                    .contentShape(Rectangle())
            }.buttonStyle(.plain).accessibilityLabel("Layer \(i+1)")
            if active {
                shift("Raise layer",up:true,disabled:i==3){doc.moveLayer(1)}
                shift("Lower layer",up:false,disabled:i==0){doc.moveLayer(-1)}
            }
        }
    }
    private func shift(_ label:String,up:Bool,disabled:Bool,action:@escaping()->Void) -> some View {
        Button(action:action){Image(systemName:up ? "arrow.up":"arrow.down")}.press(.disc(27,size:12))
            .help(label).accessibilityLabel(label).disabled(disabled)
    }
    private func sculpt(_ text:String, _ key:WritableKeyPath<FaceSculpt,Int>) -> some View {
        slider(text,Double(doc.style.face[keyPath:key]),-100...100) { value in
            doc.alter { $0.face[keyPath:key]=Int(value) }
        }
    }
    private func feature(_ name:String,_ icon:String,_ reset:@escaping(inout FaceSculpt)->Void) -> some View {
        HStack {
            Label(name,systemImage:icon).font(.round(14,.heavy))
                .foregroundStyle(doc.activeFeature==name ? look.strong:look.ink)
            Spacer()
            Button{doc.alter {reset(&$0.face)}} label:{Image(systemName:"arrow.uturn.backward")}
                .press(.disc(25,size:11)).help("Reset "+name).accessibilityLabel("Reset "+name)
        }
    }
    @ViewBuilder private var face:some View {
        heading("Shape the face")
        Text("Drag a ring on the face. Both sides move together. Use the sliders to fine-tune a feature.")
            .font(.round(12,.semibold)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
        VStack(spacing:7) {
            feature("Eyes","eye.fill"){ $0.eyeSize=0;$0.eyeSpacing=0;$0.eyeHeight=0 }
            sculpt("Size",\.eyeSize);sculpt("Spacing",\.eyeSpacing);sculpt("Height",\.eyeHeight)
            rule
            feature(doc.crownHandles ? "Crown" : "Ears",doc.crownHandles ? "circle.dashed" : "ear"){ $0.earSpread=0;$0.earTilt=0 }
            sculpt("Spread",\.earSpread);sculpt("Tilt",\.earTilt)
            rule
            feature("Cheeks","face.smiling"){$0.cheeks=0}
            sculpt("Fullness",\.cheeks)
            feature("Muzzle","pawprint.fill"){ $0.muzzleWidth=0;$0.muzzleLength=0 }
            sculpt("Width",\.muzzleWidth);sculpt("Length",\.muzzleLength)
            feature("Nose","triangle.fill"){$0.nose=0}
            sculpt("Nose size",\.nose)
        }
    }

    @ViewBuilder private var wear:some View {
        HStack {
            heading("Make an accessory")
            Button{ showDrawer.toggle() } label: { Label("Drawer",systemImage:"tray.full.fill") }
                .press(Press(kind:showDrawer ? .strong:.pale,height:31,side:10,size:12))
        }
        if showDrawer { drawer }
        PetSegments(title:"Wear on",items:[1,2,3,4],
            selection:Binding(get:{doc.mount},set:{doc.chooseMount($0)}),label:{WearPart.mounts[$0]},height:30)
        PetSegments(title:"Accessory editor",items:[false,true],selection:Binding(get:{doc.coloringPiece},set:{ink in
            doc.finishDrag();doc.coloringPiece=ink;doc.selectStamp(at:nil)
            doc.angle=doc.mount==4 ? .pi:0
            doc.zoom=ink ? 1.27:1
            doc.orbit=false;doc.reposition=false;doc.pan = .zero;doc.invalidate()
        }),label:{$0 ? "Paint decals":"Pieces"},height:28)
        if doc.coloringPiece {
            DetailInspector(doc:doc,tab:.decals)
        } else { pieces }
    }
    @ViewBuilder private var pieces:some View {
        LazyVGrid(columns:Array(repeating:GridItem(.flexible(),spacing:6),count:4),spacing:6) {
            ForEach(0..<8,id:\.self) { shape in
                option(shape==0 ? WearPart.mounts[doc.mount] : WearPart.shapes[shape],
                       shape==0 ? ["","graduationcap.fill","eyeglasses","circle.dotted","backpack.fill"][doc.mount] : WearPart.icons[shape]) {
                    doc.add(shape)
                }
            }
        }
        if doc.finish.occupied(doc.mount) {
            Text("Clothing or a Set is using this spot. Custom pieces here stay hidden until it is free.")
                .font(.round(12,.bold)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
        }
        if let part=doc.currentPart {
            swatches(part.color) { value in doc.part { $0.color=value } }
            VStack(spacing:5) {
                fitting("Across",\.x); fitting("Height",\.y); fitting("Depth",\.depth)
                fitting("Size",\.size,50...160,"%");fitting("Turn",\.tilt,-180...180,"°")
            }
            HStack {
                Button("Remove") {doc.deletePart()}.press(Press(height:30,side:11,size:12))
                if part.shape != 0 {
                    Button("Duplicate") {
                        var extra=part;extra.x = part.x<70 ? part.x+24 : part.x-24
                        doc.attach([extra],replace:false)
                    }.press(Press(height:30,side:11,size:12))
                    Button {doc.part { $0.x = -$0.x; $0.tilt = -$0.tilt }} label: {Image(systemName:"arrow.left.and.right")}
                        .press(.disc(30,size:12)).accessibilityLabel("Mirror part").help("Mirror part")
                }
            }
        } else {
            Text("Choose a base or a decoration. Drag the selected part on your pet to position it.")
                .font(.round(13,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
        }
        if doc.style.parts.contains(where:{$0.mount==doc.mount}) {
            rule
            slider("Bounce",Double(doc.style.details[.bounce]),0...100,suffix:"%") {doc.update(.bounce,Int($0))}
            Text("Try a walk or run to see the movement.").font(.round(12,.medium)).foregroundStyle(look.soft)
            heading("Pieces",detail:"\(doc.style.parts.count) / 24")
            ForEach(doc.style.parts.indices.reversed(),id:\.self) { index in
                partRow(index)
            }
            HStack {
                TextField("Name this accessory",text:$title).textFieldStyle(.roundedBorder)
                Button("Save to drawer") {doc.saveParts(title);title=""}
                    .press(Press(kind:.strong,height:32,side:10,size:12))
            }
        }
    }
    private func fitting(_ name:String,_ key:WritableKeyPath<WearPart,Int>,_ range:ClosedRange<Double> = -100...100,_ unit:String="") -> some View {
        slider(name,Double(doc.currentPart?[keyPath:key] ?? 0),range,suffix:unit) { v in
            doc.part {$0[keyPath:key]=Int(v)}
        }
    }
    @ViewBuilder private func partRow(_ n:Int) -> some View {
        if doc.style.parts.indices.contains(n), doc.style.parts[n].mount==doc.mount {
            let piece=doc.style.parts[n]
            let list=doc.style.parts.indices.filter {doc.style.parts[$0].mount==doc.mount && doc.style.parts[$0].shape != 0}
            HStack {
                Button { doc.selected=n } label:{
                    HStack {
                        Image(systemName:WearPart.icons[piece.shape])
                        Text(piece.shape==0 ? WearPart.mounts[piece.mount] : WearPart.shapes[piece.shape])
                        Spacer()
                        Circle().fill(color(piece.color)).frame(width:16,height:16)
                    }
                }.press(Press(kind:n==doc.selected ? .strong:.pale,height:32,size:13,wide:true))
                if n==doc.selected && piece.shape != 0 {
                    shift("Bring forward",up:true,disabled:n==list.last){doc.movePart(1)}
                    shift("Send back",up:false,disabled:n==list.first){doc.movePart(-1)}
                }
            }
        }
    }
    @ViewBuilder private var drawer:some View {
        if doc.drawer.isEmpty {
            Text("Save a finished item here to fit it to another pet.").font(.round(13,.medium)).foregroundStyle(look.soft)
        }
        ForEach(doc.drawer) { saved in
            HStack {
                Button {doc.attach(saved.parts,replace:true,saved:saved);showDrawer=false} label:{
                    HStack {
                        Text(saved.title).lineLimit(1)
                        Spacer()
                        ForEach(Array(saved.parts.prefix(4).enumerated()),id:\.offset) { item in
                            Circle().fill(color(item.element.color)).frame(width:10,height:10)
                        }
                    }
                }.press(Press(height:34,size:13,wide:true))
                Button {doc.drawer.removeAll{$0.id==saved.id};doc.persistDrawer()} label:{Image(systemName:"trash")}
                    .press(.disc(28,size:12)).help("Remove from drawer").accessibilityLabel("Remove "+saved.title)
            }
        }
        rule
    }
}

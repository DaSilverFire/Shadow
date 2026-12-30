import SwiftUI

struct DetailInspector:View {
    enum Tab {case grooming,eyes,expression,decals}
    @ObservedObject var doc:CreatorSession
    let tab:Tab
    @Environment(\.look) private var look
    @State private var side=0
    private typealias Field=StudioDetail.Field
    private var style:StudioDetail {doc.style.details}
    private var inspector:CreatorInspector { CreatorInspector(doc:doc,controlLook:look) }

    var body:some View {
        VStack(alignment:.leading,spacing:13) {
            switch tab {
            case .grooming: grooming
            case .eyes: eyes
            case .expression: expression
            case .decals: decals
            }
        }
    }
    private func label(_ title:String,_ symbol:String,reset:@escaping()->Void)->some View {
        HStack {
            Label(title,systemImage:symbol).font(.round(15,.heavy))
            Spacer()
            Button(action:reset) {Image(systemName:"arrow.uturn.backward")}
                .press(.disc(24,size:10)).help("Reset "+title).accessibilityLabel("Reset "+title)
        }
    }
    private func reset(_ keys:[Field]) {
        doc.alter {v in for key in keys {v.details[key]=key.tint ? -1:0}}
    }
    private func pair(_ id:Field,_ other:Field?)->[Field] {
        guard let other else {return [id]}
        if side==0 {return [id,other]}
        return [side==1 ? id:other]
    }
    private func choose(_ title:String,_ key:Field,_ labels:[String],other:Field?=nil)->some View {
        let keys=pair(key,other)
        func resolved(_ id:Field)->Int {
            if key == .eyeL, style[id]==0 {return doc.cut}
            return style[id]
        }
        let choice=keys.count>1 && resolved(keys[0]) != resolved(keys[1]) ? -1:resolved(keys[0])
        let first=key == .eyeL ? 1:0
        return VStack(alignment:.leading,spacing:5) {
            if !title.isEmpty {
                HStack {
                    Text(title).font(.round(13,.bold))
                    Spacer()
                    if choice<0 { Text("Mixed").font(.round(12,.medium)).foregroundStyle(look.soft) }
                }
            }
            LazyVGrid(columns:Array(repeating:GridItem(.flexible(),spacing:4),count:labels.count-first),spacing:4) {
                ForEach(first..<labels.count,id:\.self) { index in
                    Button {
                        doc.alter {a in
                            if key == .eyeL, side==0, index<=3 {
                                a.expressions?.eyes=index
                                a.details[.eyeL]=0; a.details[.eyeR]=0
                            } else {
                                for field in keys {a.details[field]=(key == .eyeL && doc.cut==index) ? 0:index}
                            }
                        }
                    } label:{
                        Text(labels[index]).font(.round(12,.bold)).minimumScaleFactor(0.76).lineLimit(1)
                            .frame(maxWidth:.infinity,minHeight:32)
                            .foregroundStyle(index==choice ? look.onStrong:look.ink)
                            .background(index==choice ? look.strong:look.pale,in:RoundedRectangle(cornerRadius:10))
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain).accessibilityLabel(title+" "+labels[index])
                    .accessibilityIdentifier("detail."+key.rawValue+"."+String(index))
                    .accessibilityAddTraits(index==choice ? .isSelected:[])
                }
            }
        }
    }
    private func amount(_ title:String,_ key:Field,other:Field?=nil)->some View {
        let fields=pair(key,other)
        let mixed=fields.count>1 && style[fields[0]] != style[fields[1]]
        let value=fields.map{style[$0]}.reduce(0,+)/fields.count
        return inspector.slider(title+(mixed ? " ±":""),Double(value),Double(key.allowed.lowerBound)...Double(key.allowed.upperBound),suffix:"%") { x in
            doc.alter {v in for id in fields {v.details[id]=Int(x)}}
        }
    }
    private func tint(_ title:String,_ field:Field)->some View {
        VStack(alignment:.leading,spacing:4) {
            HStack {
                Text(title).font(.round(13,.bold))
                Spacer()
                Button("Automatic"){doc.update(field,-1)}
                    .press(Press(height:25,side:9,size:11)).disabled(style[field]<0)
            }
            inspector.swatches(style[field]<0 ? 0xffffffff:UInt32(style[field])) {doc.update(field,Int($0))}
        }
    }
    private var rule:some View {look.groove.frame(height:1)}
    private var sideChoice:some View {
        PetSegments(title:"Choose a side",items:[0,1,2],selection:$side,label:{["Both","Pet’s left","Pet’s right"][$0]},height:29)
    }
    @ViewBuilder private var grooming:some View {
        label("Ears","ear"){reset([.earL,.earR,.lengthL,.lengthR,.tiltL,.tiltR])}
        sideChoice
        choose("Shape",.earL,["Natural","Point","Round","Fold","Sweep"],other:.earR)
        amount("Length",.lengthL,other:.lengthR)
        amount("Tilt",.tiltL,other:.tiltR)
        rule
        label("Fur","pawprint.fill"){reset([.fur,.cheekTufts,.earTufts,.mane,.furColor])}
        amount("Length",.fur)
        amount("Ear tips",.earTufts)
        amount("Cheeks",.cheekTufts)
        choose("Mane",.mane,["None","Ruff","Full","Tousled"])
        if style[.cheekTufts]+style[.earTufts]+style[.mane]>0 {tint("Tufts & mane",.furColor)}
        rule
        label("Hair","comb"){reset([.hair,.hairColor])}
        choose("",.hair,["None","Sweep","Crest","Bob","Curls"])
        if style[.hair]>0 {
            if doc.finish.coversHair {
                Label("Take off the hat to see this haircut.",systemImage:"eye.slash")
                    .font(.round(12,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
            }
            tint("Hair color",.hairColor)
        }
    }
    @ViewBuilder private var eyes:some View {
        label("Eye shapes","eye"){reset([.eyeL,.eyeR,.pupil])}
        sideChoice
        choose("Shape",.eyeL,["","Round","Oval","Almond","Cushion","Sleepy"],other:.eyeR)
        choose("Pupils",.pupil,["Round","Slit","Heart","Star","Wide"])
    }
    @ViewBuilder private var expression:some View {
        rule
        label("Expression","face.smiling"){reset([.brow,.lash,.browColor])}
        choose("Brows",.brow,["None","Soft","Bold","Curious","Earnest"])
        choose("Lashes",.lash,["None","Flick","Fan","Double"])
        if style[.brow]+style[.lash]>0 { tint("Brow & lash color",.browColor) }
    }

    private var layers:[Int] {style.decals.indices.filter{style.decals[$0].mount==doc.mount}}
    private var names:[String] {["Dot","Heart","Star","Stripe"]}
    private var icons:[String] {["circle.fill","heart.fill","star.fill","minus"]}
    private var stamp:SurfaceDecal {doc.currentStamp ?? doc.decalStamp}
    @ViewBuilder private var decals:some View {
        if doc.style.parts.contains(where:{$0.mount==doc.mount}) {
            HStack {
                Text(doc.currentStamp == nil ? "New decal":"Move decal").font(.round(16,.heavy))
                Spacer()
                Text("\(style.decals.count) / \(StudioDetail.limit)").font(.round(12,.bold)).foregroundStyle(look.soft)
                Button("New"){doc.selectStamp(at:nil)}
                    .press(Press(kind:.strong,height:28,side:12,size:12)).disabled(doc.currentStamp==nil)
            }
            PetSegments(title:"Decal",items:[0,1,2,3],
                        selection:Binding(get:{stamp.shape},set:{v in doc.modifyStamp{$0.shape=v}}),
                        label:{names[$0]},height:31)
            inspector.swatches(stamp.color) {v in doc.modifyStamp {$0.color=v}}
            inspector.slider("Size",Double(stamp.size),20...160,suffix:"%") {v in doc.modifyStamp{$0.size=Int(v)}}
            if let n=doc.decalIndex,doc.currentStamp != nil {
                inspector.slider("Across",Double(stamp.x),-100...100) {v in doc.modifyStamp{$0.x=Int(v)}}
                inspector.slider("Height",Double(stamp.y),-100...100) {v in doc.modifyStamp{$0.y=Int(v)}}
                HStack {
                    Button("Remove"){doc.deleteStamp()}.press(Press(height:31,side:11,size:12))
                    Spacer()
                    Button {doc.moveStamp(1)}label:{Image(systemName:"arrow.up")}.press(.disc(29,size:12))
                        .disabled(n==layers.last).accessibilityLabel("Raise decal")
                    Button {doc.moveStamp(-1)}label:{Image(systemName:"arrow.down")}.press(.disc(29,size:12))
                        .disabled(n==layers.first).accessibilityLabel("Lower decal")
                }
            } else {
                Text("Press on the accessory and drag to place your mark. Right-drag to turn the pet.")
                    .font(.round(13,.medium)).fixedSize(horizontal:false,vertical:true).foregroundStyle(look.soft)
            }
            if !layers.isEmpty {
                rule
                Text("Layers · front first").font(.round(13,.bold))
                LazyVGrid(columns:Array(repeating:GridItem(.flexible()),count:4),spacing:6) {
                    ForEach(layers.reversed(),id:\.self){n in
                        if style.decals.indices.contains(n) {
                            let d=style.decals[n]
                            Button {doc.selectStamp(at:n)} label:{
                                Image(systemName:icons[d.shape]).foregroundStyle(Color.studioRGB(d.color)).shadow(radius:1)
                                    .frame(maxWidth:.infinity,minHeight:36)
                                    .background(look.pale,in:RoundedRectangle(cornerRadius:9))
                                    .overlay(RoundedRectangle(cornerRadius:9).stroke(doc.decalIndex==n ? look.strong:Color.clear,lineWidth:2))
                            }.buttonStyle(.plain).accessibilityLabel(names[d.shape]+" layer "+String(n+1))
                        }
                    }
                }
            }
        } else {
            Text("Make a piece first, then add decals directly to it.").font(.round(13,.medium))
            Button("Add "+WearPart.mounts[doc.mount]){doc.add(0)}
                .press(Press(kind:.strong,height:33,side:14,size:13))
        }
    }
}

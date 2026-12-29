import SwiftUI

/// Existing face and tail edits and new fitted shapes occupy the same shelf.
/// Choose one silhouette at a time. Color and proportions stay independent.
struct GroomShelf: View {
    let model: CatModel
    @Binding var finish: PetFinish
    @Binding var turning: Double
    @Environment(\.look) private var look

    enum Group: String, CaseIterable {
        case head = "Head shape", tail = "Tail shape", pattern = "Coat pattern"
        var names: [String] {
            switch self {
            case .head: return ["Original","Round","Narrow","Apple","Wedge","Square","Heart"]
            case .tail: return ["Original","Slim","Plume","Brush","Fan","Taper","Paddle","Pom"]
            case .pattern: return ["Original","Tiger","Rosettes","Saddle","Dapple","Tuxedo","Marble"]
            }
        }
        var yaw:Double { self == .head ? -0.12 : self == .tail ? -1.67 : -0.88 }
        func selected(_ f:PetFinish) -> Int {
            switch self {
            case .head: return f.styling.head == 0 ? (PetFinish.Face.allCases.firstIndex(of:f.wardrobe.face) ?? 0) : 2 + f.styling.head
            case .tail: return f.styling.tail == 0 ? (PetFinish.Tail.allCases.firstIndex(of:f.wardrobe.tail) ?? 0) : 3 + f.styling.tail
            case .pattern: return f.styling.pattern
            }
        }
        func apply(_ i:Int,to f:inout PetFinish) {
            switch self {
            case .head:
                f.wardrobe.face = i < 3 ? PetFinish.Face.allCases[i] : .natural
                f.styling.head = max(0,i-2)
            case .tail:
                f.wardrobe.tail = i < 4 ? PetFinish.Tail.allCases[i] : .natural
                f.styling.tail = max(0,i-3)
            case .pattern:
                f.styling.pattern = i
                if i == 0 { f.styling.pigment = nil }
            }
        }
    }
    @State private var pictures:[Group:[Int:CGImage]] = [:]
    private func set(_ group:Group, _ index:Int) {
        var next=finish
        group.apply(index,to:&next)
        finish=next
        turning=group.yaw
    }
    private func section(_ group:Group) -> some View {
        let index=group.selected(finish)
        let active=index != 0 || (group == .pattern && finish.styling.pigment != nil)
        return VStack(alignment:.leading,spacing:6) {
            MakerHeader(title:group.rawValue,changed:active) { set(group,0) }
            LazyVGrid(columns:Array(repeating:GridItem(.flexible(minimum:30),spacing:5),count:4),spacing:5) {
                ForEach(group.names.indices,id:\.self) { i in
                    let chosen=i == index
                    let shape=RoundedRectangle(cornerRadius:13,style:.continuous)
                    Button { set(group,i) } label: {
                        VStack(spacing:1) {
                            GroupBoxImage(image:pictures[group]?[i]).frame(height:56)
                            Text(group.names[i]).font(.round(12.5,.bold)).lineLimit(1).minimumScaleFactor(0.76)
                        }
                        .frame(maxWidth:.infinity).padding(.vertical,5)
                        .foregroundStyle(look.ink).background(chosen ? look.full : look.pale,in:shape)
                        .overlay(shape.strokeBorder(chosen ? look.strong : .clear,lineWidth:2))
                        .contentShape(shape)
                    }
                    .buttonStyle(.plain).accessibilityLabel(group.names[i]+" "+group.rawValue.lowercased())
                    .accessibilityAddTraits(chosen ? .isSelected:[])
                }
            }
        }
    }
    /// Keep the samples in a single, stable light coat for dark animals.
    private func preview(_ group:Group, _ i:Int) -> CGImage? {
        var f=PetFinish()
        f.selectLook(finish.look)
        f.coat=0xcb8b61
        if group == .pattern { f.styling.pigment=0x502d43 }
        group.apply(i,to:&f)
        let sample=model.wearing(f)
        if group == .head {
            let side=152
            let pose=sample.portrait(.sit,phase:0.01,yaw:group.yaw,size:Double(side)*(sample.longEars ? 1.14:1.33))
            let root=CGPoint(x:Double(side)*0.5-pose.head.x,y:Double(side)*(sample.longEars ? 0.69:0.61)-pose.head.y)
            guard let renderer=CatRenderer.shared, let canvas=renderer.canvas(wide:side,high:side),
                renderer.draw(sample,pose,on:canvas,root:root,pixels:1,outline:look.dark) else { return nil }
            return CatRenderer.image(canvas)
        }
        return StudioPreview.image(sample,clip:.idle,yaw:group.yaw,pixels:180,onDark:look.dark)
    }
    var body:some View {
        let amount=finish.styling.fluff
        VStack(alignment:.leading,spacing:9) {
            MakerHeader(title:"Fluff",changed:amount != 0) { finish.styling.fluff=0 }
            HStack(spacing:10) {
                Text("Smooth")
                Slide(name:"Fluff",said:"\(amount) percent",value:Binding(
                    get:{Double(finish.styling.fluff)},set:{finish.styling.fluff=Int($0.rounded());turning = -1.32}),
                      range:0...100,step:2)
                Text("Fluffy")
            }.font(.round(13,.bold)).foregroundStyle(look.soft)
            section(.head)
            section(.tail)
            section(.pattern)
            if finish.styling.pattern != 0 {
                DyeRow(name:"Pattern",family:.coat,tint:$finish.styling.pigment,picked:{turning = -0.88},original:0x592e35)
            }
        }
        .task(id:model.name+"/"+(finish.lookKey ?? "")+(look.dark ? "D":"L")) {
            pictures.removeAll()
            for group in Group.allCases {
                for i in group.names.indices {
                    guard !Task.isCancelled else { return }
                    pictures[group,default:[:]][i]=autoreleasepool { preview(group,i) }
                    try? await Task.sleep(nanoseconds:16_000_000)
                }
            }
        }
    }
    private struct GroupBoxImage: View {
        let image:CGImage?
        var body:some View {
            if let image { Image(decorative:image,scale:2).resizable().interpolation(.high).scaledToFit() }
            else { Color.clear }
        }
    }
}

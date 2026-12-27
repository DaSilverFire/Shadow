import SwiftUI
import ShadowCore

/// Both Customize entries open the same draft. The grid shows the current
/// pet with each accessory in motion, not thumbnails of a different breed.
struct MemeShelf: View {
    let model: CatModel
    @Binding var finish: PetFinish
    let play: (PetMeme?) -> Void
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var images: [PetMeme: CGImage] = [:]

    private var selected: PetMeme? { finish.meme(for: model.family) }
    private var options: [PetMeme] { PetMeme.allCases.filter { $0.family == model.family } }
    private var choice: Binding<PetMeme?> {
        Binding(get: { selected }, set: { style in
            finish.wearMeme(style)
            play(style)
        })
    }
    private var ownColors: Binding<Bool> {
        Binding(get: { finish.keepMemeCoat == true }, set: { finish.keepMemeCoat = $0 ? true : nil })
    }
    private func sample(_ style: PetMeme) -> CGImage? {
        var recipe = finish
        recipe.wearMeme(style)
        let pet = model.wearing(recipe)
        let frame: Double
        switch style {
        case .gnarp: frame = 0.37
        case .keyboard: frame = 0.352
        case .banana: frame = 0.412
        case .toast: frame = 0.512
        case .geeble: frame = 0.49
        case .wow: frame = 0.455
        case .fetch: frame = 0.465
        case .snoop: frame = 0.54
        case .bongo: frame = 0.455
        case .huh: frame = 0.524
        case .fine: frame = 0.563
        case .bonk: frame = 0.542
        case .sing: frame = 0.522
        case .dive: frame = 0.482
        case .phone: frame = 0.602
        case .leaves: frame = 0.583
        case .pancake: frame = 0.47
        case .tax: frame = 0.42
        case .magic: frame = 0.534
        case .moon: frame = 0.504
        case .buffet: frame = 0.462
        case .fierce: frame = 0.482
        case .sushi: frame = 0.416
        case .lantern: frame = 0.537
        case .bin: frame = 0.573
        case .heist: frame = 0.532
        case .suds: frame = 0.485
        case .sleuth: frame = 0.585
        }
        let n = 348
        var p = SCPortrait()
        let size = Double(n) * 0.625
        sc_model_flourish(pet.handle,style.kind,frame,-1,0.06,style.heading,size,&p)
        guard let studio = CatRenderer.shared, let canvas = studio.canvas(wide:n,high:n),
              studio.draw(pet,p,on:canvas,root:CGPoint(x:Double(n)/2,y:Double(n)*sc_pivot_y()),pixels:1,outline:!pet.hasPaleLine),
              let image = CatRenderer.image(canvas), let data = image.dataProvider?.data
        else { return nil }
        // Fit this one still to its ink, including airborne props and tails.
        // This never changes the camera or pivot for the moving preview.
        var x0=n, y0=n, x1=0, y1=0
        let stride = image.bytesPerRow/4
        (data as Data).withUnsafeBytes { raw in
            let pixels = raw.bindMemory(to:UInt32.self)
            for y in 0..<n {
                for x in 0..<n where pixels[y*stride+x] >> 24 > 16 {
                    x0=min(x0,x)
                    x1=max(x1,x)
                    y0=min(y0,y)
                    y1=max(y1,y)
                }
            }
        }
        guard x0 < x1, y0 < y1 else { return image }
        let area = CGRect(x:x0,y:y0,width:x1-x0+1,height:y1-y0+1).insetBy(dx:-7,dy:-7)
        return image.cropping(to:area.intersection(CGRect(x:0,y:0,width:n,height:n))) ?? image
    }

    var body: some View {
        VStack(spacing: 9) {
            Choice(name:"Meme looks",items:options.map(Optional.some),chosen:choice,gap:8,columns:options.count > 4 ? 3 : 2,
                   words:{ item in item.map { $0.title + ", " + $0.action } ?? "" },
                   help:{ item in item.map { "Wear " + $0.title + " and try " + $0.action } }) {
                item, chosen, lit, focused in
                if let item {
                    let shape = RoundedRectangle(cornerRadius:17,style:.continuous)
                    VStack(spacing:1) {
                        if let image = images[item] {
                            Image(decorative:image,scale:2).resizable().scaledToFit()
                                .frame(maxWidth:.infinity,maxHeight:.infinity)
                        } else { Color.clear }
                        Text(item == .fetch ? "Only Throw" : item.title)
                            .font(.round(15,.heavy)).lineLimit(1).minimumScaleFactor(0.76)
                        Text(item.action).font(.round(12.5,.semibold)).foregroundStyle(look.ink.opacity(0.78))
                            .lineLimit(1).minimumScaleFactor(0.82)
                    }
                    .padding(.horizontal,7).padding(.top,2).padding(.bottom,8)
                    .frame(maxWidth:.infinity,maxHeight:.infinity)
                    .background(shape.fill(chosen ? look.full : lit ? look.paleLit : look.pale))
                    .overlay(shape.strokeBorder(chosen ? look.strong : Color.clear,lineWidth:2))
                    .overlay(alignment:.topTrailing) {
                        if chosen {
                            Image(systemName:"checkmark.circle.fill").font(.system(size:16))
                                .foregroundStyle(look.strong).padding(7)
                        }
                    }
                    .overlay(FocusRing(on:focused,corner:17,gap:1))
                }
            }
            HStack(spacing:8) {
                if selected != nil {
                    Text("My colors").font(.round(13.5,.bold)).accessibilityHidden(true)
                    Toggle("Use my colors",isOn:ownColors).labelsHidden().toggleStyle(.switch).controlSize(.small)
                        .tint(look.strong)
                        .accessibilityLabel("Use my colors")
                        .help("Keep this pet’s own coat and eyes with the costume")
                    Spacer(minLength:1)
                    Button("Take off") { choice.wrappedValue = nil }
                        .press(Press(height:32,side:11,size:13.5))
                        .help("Restore your previous look and double-click reaction")
                    Button("Replay") { play(selected) }.press(.strong(32)).disabled(reduced)
                        .accessibilityLabel("Replay meme reaction")
                } else {
                    Text("Pick a look to try its reaction.").font(.round(14,.semibold))
                        .lineLimit(1).minimumScaleFactor(0.8)
                    Spacer(minLength:0)
                }
            }.frame(height:34)
        }
        .task(id: model.name + (finish.keepMemeCoat == true ? ".own" : ".themed")) {
            for style in options {
                guard !Task.isCancelled else { return }
                images[style] = autoreleasepool { sample(style) }
                await Task.yield()
            }
        }
    }
}

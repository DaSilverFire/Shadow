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

    private var selected: PetMeme? { finish.meme(dog: model.isDog) }
    private var options: [PetMeme] { PetMeme.allCases.filter { $0.dog == model.isDog } }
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
        }
        let n = 254
        var p = SCPortrait()
        let size = style == .gnarp || style == .geeble ? 187.0 : 205.0
        sc_model_flourish(pet.handle,style.kind,frame,-1,0.06,style.heading,size,&p)
        guard let studio = CatRenderer.shared, let canvas = studio.canvas(wide:n,high:n),
              studio.draw(pet,p,on:canvas,root:CGPoint(x:127,y:208),pixels:1,outline:!pet.hasPaleLine)
        else { return nil }
        return CatRenderer.image(canvas)
    }

    var body: some View {
        VStack(spacing: 9) {
            Choice(name:"Meme looks",items:options.map(Optional.some),chosen:choice,gap:8,columns:2,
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
                        Text(item.title).font(.round(15,.heavy)).lineLimit(1).minimumScaleFactor(0.79)
                        Text(item.action).font(.round(12.5,.semibold)).foregroundStyle(look.ink.opacity(0.78))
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
        .task(id:finish.keepMemeCoat == true) {
            for style in options {
                guard !Task.isCancelled else { return }
                images[style] = autoreleasepool { sample(style) }
                await Task.yield()
            }
        }
    }
}

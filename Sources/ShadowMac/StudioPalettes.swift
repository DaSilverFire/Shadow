import SwiftUI
import AppKit

extension Color {
    static func studioRGB(_ rgb:UInt32)->Color {
        let c=PetFinish.rgb(rgb)
        return Color(.sRGB,red:Double(c.x),green:Double(c.y),blue:Double(c.z))
    }
}

struct PaletteButton:View {
    @ObservedObject var doc:CreatorSession
    let color:UInt32
    let apply:(UInt32)->Void
    @State private var showing=false

    var body:some View {
        Button {showing.toggle()} label:{Image(systemName:"swatchpalette.fill")}
            .press(.disc(28,size:13)).accessibilityLabel("Saved palettes").help("Saved palettes")
            .accessibilityIdentifier("studio.palettes")
            .popover(isPresented:$showing) {
                PaletteBook(doc:doc,color:color<=0xffffff ? color:0xffcc56) {rgb in
                    apply(rgb);showing=false
                }
            }
    }
}

private struct PaletteBook:View {
    @ObservedObject var doc:CreatorSession
    let color:UInt32
    let apply:(UInt32)->Void
    @Environment(\.look) private var look
    @State private var editing=false
    @State private var id:UUID?
    @State private var title=""
    @State private var draft:[UInt32]=[]
    @State private var selected:UInt32=0
    @State private var removing=false
    private var room:Bool {doc.palettes.count<12}
    private func start(_ palette:StudioPalette?) {
        id=palette?.id
        title=palette?.title ?? ""
        draft=palette?.colors ?? [color]
        selected=color
        editing=true
    }
    private func row(_ colors:[UInt32],action:@escaping(Int)->Void)->some View {
        HStack(spacing:4) {
            ForEach(colors.indices,id:\.self) { i in
                Button {action(i)} label:{
                    Circle().fill(Color.studioRGB(colors[i])).frame(width:22,height:22)
                        .overlay(Circle().strokeBorder(look.ink.opacity(0.19)))
                        .overlay {if editing {Image(systemName:"minus").font(.system(size:9,weight:.heavy)).foregroundStyle(.white).shadow(radius:2)}}
                }.buttonStyle(.plain).help((editing ? "Remove " : "Use ")+String(format:"#%06X",colors[i]))
                 .accessibilityLabel((editing ? "Remove " : "Use ")+String(format:"#%06X",colors[i]))
            }
        }
    }

    var body:some View {
        VStack(alignment:.leading,spacing:12) {
            HStack {
                Text(editing ? (id == nil ? "New palette":"Edit palette"):"My palettes").font(.round(18,.heavy))
                Spacer()
                if !editing {
                    Button("New"){start(nil)}.press(Press(kind:.strong,height:29,side:12,size:13)).disabled(!room)
                }
            }
            if editing {
                TextField("Name this palette",text:$title).textFieldStyle(.roundedBorder)
                    .onChange(of:title){_,new in if new.count>28 {title=String(new.prefix(28))}}
                HStack {
                    ColorPicker("Color",selection:Binding(get:{Color.studioRGB(selected)},set:{next in
                        guard let c=NSColor(next).usingColorSpace(.sRGB) else {return}
                        func byte(_ x:CGFloat)->UInt32 {UInt32((min(1,max(0,x))*255).rounded())}
                        selected=byte(c.redComponent)<<16 | byte(c.greenComponent)<<8 | byte(c.blueComponent)
                    }),supportsOpacity:false).labelsHidden()
                    Text(String(format:"#%06X",selected)).font(.round(13,.medium)).monospacedDigit()
                    Spacer()
                    Button("Add color") {draft.append(selected)}
                        .press(Press(height:30,side:12,size:13)).disabled(draft.count>=12 || draft.contains(selected))
                }
                row(draft){i in draft.remove(at:i)}
                Text("Tap a swatch to remove it. Each palette holds up to twelve colors.")
                    .font(.round(12,.medium)).fixedSize(horizontal:false,vertical:true).foregroundStyle(look.soft)
                HStack {
                    if id != nil {
                        Button {removing=true} label:{Image(systemName:"trash")}
                            .press(.disc(31,size:13)).accessibilityLabel("Delete palette")
                    }
                    Spacer()
                    Button("Back"){editing=false}.press(Press(height:32,side:12,size:13))
                    Button("Save") {doc.keepPalette(id:id,title:title,colors:draft);editing=false}
                        .press(Press(kind:.strong,height:32,side:14,size:13))
                        .disabled(draft.isEmpty || title.trimmingCharacters(in:.whitespacesAndNewlines).isEmpty)
                }
            } else if doc.palettes.isEmpty {
                Text("Keep your favorite colors together for fur, drawings and accessories.")
                    .font(.round(14,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
                Button("Start with this color"){start(nil)}.press(Press(height:34,size:13,wide:true))
            } else {
                ScrollView {
                    VStack(alignment:.leading,spacing:13) {
                        ForEach(doc.palettes) { item in
                            VStack(alignment:.leading,spacing:5) {
                                HStack {
                                    Text(item.title).font(.round(14,.bold)).lineLimit(1)
                                    Spacer()
                                    Button {start(item)} label:{Image(systemName:"pencil")}
                                        .press(.disc(25,size:12)).accessibilityLabel("Edit "+item.title)
                                }
                                row(item.colors){i in apply(item.colors[i])}
                            }
                        }
                    }.padding(.trailing,7)
                }.frame(height:min(295,CGFloat(doc.palettes.count)*69))
                Text("Tap to use a color. Saved on this Mac.").font(.round(12,.medium)).foregroundStyle(look.soft)
            }
        }.padding(16).frame(width:360).background(look.card).foregroundStyle(look.ink)
         .alert("Delete this palette?",isPresented:$removing) {
             Button("Keep",role:.cancel){}
             Button("Delete",role:.destructive){if let id {doc.removePalette(id)};editing=false}
         }
    }
}

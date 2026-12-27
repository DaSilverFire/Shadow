import SwiftUI

/// Only the + creator and pets it has saved use this shelf. The main pet rail
/// stays the same length until somebody chooses Create.
struct LookShelf: View {
    let files: [URL]
    let faces: [URL: NSImage?]
    let model: CatModel
    let selected: PetLook?
    let choose: (URL, PetLook?) -> Void
    @Environment(\.look) private var theme
    @State private var page: PetLook.Collection?
    private var looks: [PetLook] {
        model.family.woodland ? [] : PetLook.available(forDog: model.isDog, in: files)
    }

    private func use(_ look: PetLook) {
        if let url = files.first(where: { CatModel.name($0) == look.base }) { choose(url,look) }
    }
    var body: some View {
        GeometryReader { space in
            let available = looks
            let pages = PetLook.Collection.allCases.filter { section in
                available.contains { $0.collection == section }
            }
            let current = page ?? selected?.collection ?? pages.first ?? .new
            let entries = available.filter { $0.collection == current }
            let wide = space.size.width, height = space.size.height
            let gap: Double = height < 290 ? 5 : 8
            let header: Double = pages.count > 1 ? 34 + gap : 0
            let size = max(32, min((height - header - 59 - 4*gap) / 2 - 22, (wide - 3*gap) / 4 - 9, 84))
            VStack(alignment: .leading, spacing: gap) {
                if !available.isEmpty {
                    if pages.count > 1 {
                        PetSegments(title: "Coat collection", items: pages,
                                    selection: Binding(get: { current }, set: { page = $0 }),
                                    label: { $0.rawValue }, height: 26)
                    }
                    Choice(name: "Coat styles", items: entries.map(Optional.some),
                           chosen: Binding(get: { selected }, set: { if let value = $0 { use(value) } }),
                           gap: gap, columns: 4, words: { $0?.title ?? "" },
                           help: { $0?.title }) { item, on, lit, focused in
                        if let item {
                            tile(item, side: size, on: on, lit: lit, focused: focused)
                        }
                    }
                    Spacer(minLength: 0)
                    Text("Original " + model.family.title.lowercased()).font(.round(14,.bold))
                    originals(wide)
                } else {
                    breeds(wide, height)
                }
            }.frame(maxWidth:.infinity, maxHeight:.infinity)
                .onChange(of: model.family) { _, _ in page = nil }
        }
    }

    private func breeds(_ width: Double, _ height: Double) -> some View {
        let current = Binding<URL>(get: { model.url }, set: { choose($0,nil) })
        let words: (URL) -> String = { CatModel.breeds[CatModel.name($0)] ?? CatModel.name($0) }
        let columns = files.count <= 3 ? files.count : 4
        let rows = files.count <= 3 ? 1.0 : 2.0
        let side = max(40, min(92, height / rows - 54, width / Double(max(1,columns)) - 21))
        return Choice(name: model.family.title, items: files, chosen: current, gap: 8, columns: columns,
                      words: words, help: words) { url, on, lit, focused in
            let card = RoundedRectangle(cornerRadius:18, style:.continuous)
            VStack(spacing: 7) {
                ZStack {
                    Circle().fill(Look.tone(Look.eye(of:url)))
                    if let face = faces[url] ?? nil {
                        Image(nsImage:face).resizable().scaledToFit().padding(3)
                    }
                }.frame(width:side,height:side).clipShape(Circle())
                Text(words(url)).font(.round(14,.bold)).lineLimit(2).minimumScaleFactor(0.82)
                    .multilineTextAlignment(.center).padding(.horizontal, 4).frame(height: 33)
            }
            .frame(maxWidth:.infinity,maxHeight:.infinity)
            .background(card.fill(on ? theme.full : lit ? theme.paleLit : theme.pale))
            .overlay(card.strokeBorder(on ? theme.strong : Color.clear,lineWidth:2))
            .overlay(alignment:.topTrailing) {
                if on {
                    Image(systemName:"checkmark.circle.fill").font(.system(size:17))
                        .foregroundStyle(theme.strong).padding(9)
                }
            }
            .overlay(FocusRing(on:focused,corner:18,gap:1))
        }
    }

    private func tile(_ look: PetLook, side: Double, on: Bool, lit: Bool, focused: Bool) -> some View {
        let accent = Look.tone(SIMD3<Double>(PetFinish.rgb(look.accent)))
        return VStack(spacing: 4) {
            ZStack {
                Circle().fill(accent)
                if let face = look.face {
                    Image(decorative:face, scale:2).resizable().scaledToFit().padding(side * 0.047)
                } else if let url = files.first(where: {CatModel.name($0)==look.base}), let icon = faces[url] ?? nil {
                    Image(nsImage:icon).resizable().scaledToFit().padding(3)
                }
                Circle().strokeBorder(theme.ink.opacity(0.08),lineWidth:1)
            }
            .frame(width:side,height:side).clipShape(Circle())
            .overlay {
                Circle().strokeBorder(on ? theme.ink : lit ? theme.soft : Color.clear, lineWidth:on ? 2.5 : 1.5)
            }
            .overlay(alignment:.bottomTrailing) {
                if on {
                    Image(systemName:"checkmark").font(.system(size:10,weight:.black)).foregroundStyle(theme.onStrong)
                        .frame(width:19,height:19).background(Circle().fill(theme.strong))
                        .overlay(Circle().stroke(theme.card,lineWidth:2))
                }
            }
            .overlay(FocusRing(on:focused,gap:1.5))
            Text(look.title).font(.round(13.5, on ? .heavy : .bold))
                .lineLimit(1).minimumScaleFactor(0.74).frame(maxWidth:.infinity)
        }.frame(minWidth:0,maxWidth:.infinity)
    }
    private func originals(_ width: Double) -> some View {
        let gap = min(8,(width - Double(files.count) * 23) / Double(max(1,files.count-1)))
        let diameter = min(38,(width+gap)/Double(max(1,files.count))-gap)
        let current = Binding<URL?>(get: {selected == nil ? model.url : nil}, set: { if let url = $0 {choose(url,nil)} })
        let title: (URL?) -> String = { $0.map { "Base · " + CatModel.name($0) } ?? "" }
        return Choice(name: "Base " + model.family.rawValue,items:files.map(Optional.some),
                      chosen:current,gap:gap,words:title,help:title) { url, on, lit, focused in
            if let url {
                ZStack {
                    Circle().fill(Look.tone(Look.eye(of:url)))
                    if let face = faces[url] ?? nil {
                        Image(nsImage:face).resizable().scaledToFit().padding(2)
                    }
                    Circle().strokeBorder(on ? theme.ink : lit ? theme.soft : Color.clear,lineWidth:on ? 2.5 : 1.5)
                }
                .frame(width:diameter,height:diameter).clipShape(Circle()).overlay(FocusRing(on:focused,gap:0.5))
            }
        }
    }
}

import SwiftUI

struct StudioPalette: Identifiable,Codable,Equatable {
    let id:UUID
    var title:String
    var colors:[UInt32]
    var valid:Bool {
        !title.isEmpty && title.count<=28 && (1...12).contains(colors.count) && colors.allSatisfy {$0<=0xffffff}
    }
}

@MainActor extension CreatorSession {
    private static let paletteKey="creator.palettes.1"
    func loadPalettes() {
        guard let data=defaults.data(forKey:Self.paletteKey),data.count<48_000,
              let items=try? JSONDecoder().decode([StudioPalette].self,from:data),
              items.count<=12 && Set(items.map(\.id)).count==items.count else {return}
        palettes=items.filter(\.valid)
    }
    func keepPalette(id:UUID?,title:String,colors:[UInt32]) {
        let name=String(title.trimmingCharacters(in:.whitespacesAndNewlines).prefix(28))
        let value=StudioPalette(id:id ?? UUID(),title:name,colors:colors)
        guard value.valid else {return}
        if let index=palettes.firstIndex(where:{$0.id==id}) {palettes[index]=value}
        else if palettes.count<12 {palettes.insert(value,at:0)}
        if let bytes=try? JSONEncoder().encode(palettes) {defaults.set(bytes,forKey:Self.paletteKey)}
    }
    func removePalette(_ id:UUID) {
        palettes.removeAll { $0.id==id }
        if let bytes=try? JSONEncoder().encode(palettes) {defaults.set(bytes,forKey:Self.paletteKey)}
    }
    var resetTitle:String {
        if mode == .wear {return coloringPiece ? "decals":WearPart.mounts[mount]}
        if mode == .paint {return "layer"}
        return grooming ? "fur and ears":designingFace ? "custom features":"shape"
    }
    func update(_ key:StudioDetail.Field,_ value:Int) { alter {$0.details[key]=value} }
    var currentStamp:SurfaceDecal? {
        let all=style.details.decals
        guard let n=decalIndex,all.indices.contains(n),all[n].mount==mount else {return nil}
        return all[n]
    }
    func selectStamp(at index:Int?) {
        decalIndex=index
        if let stamp=currentStamp {decalStamp=stamp}
        message=""
    }
    func setStamp(x:Int,y:Int) {
        if let i=decalIndex,currentStamp != nil {
            alter { work in
                work.details.decals[i].x=x
                work.details.decals[i].y=y
            }
        } else if style.details.decals.count<StudioDetail.limit {
            var stamp=decalStamp
            stamp.x=x; stamp.y=y; stamp.mount=mount
            alter {$0.details.decals.append(stamp)}
            decalIndex=style.details.decals.count-1
        } else { message="You can use up to 32 decals. Remove a mark to add another." }
    }
    func modifyStamp(_ change:(inout SurfaceDecal)->Void) {
        change(&decalStamp)
        if let n=decalIndex,currentStamp != nil {alter {change(&$0.details.decals[n])}}
    }
    func deleteStamp() {
        guard let i=decalIndex,currentStamp != nil else {return}
        alter {$0.details.decals.remove(at:i)}
        selectStamp(at:nil)
    }
    func moveStamp(_ step:Int) {
        guard let i=decalIndex,currentStamp != nil else {return}
        let list=style.details.decals.indices.filter {style.details.decals[$0].mount==mount}
        guard let n=list.firstIndex(of:i),list.indices.contains(n+step) else {return}
        let target=list[n+step]
        alter {$0.details.decals.swapAt(i,target)}
        selectStamp(at:target)
    }
}

import AppKit
import ShadowCore
import SwiftUI

struct AccessoryLook: Codable, Identifiable {
    var id = UUID()
    var title: String
    var parts: [WearPart]
    var decals:[SurfaceDecal]?
    var bounce:Int?
}

/// One editor transaction owns the image, mesh picker and history. It never
/// writes to a saved pet. A pending working copy is offered on the next open.
@MainActor final class CreatorSession: ObservableObject {
    let pet: CatModel
    let original: PetFinish
    let defaults: UserDefaults
    let recoveryKey: String
    private let drawerKey = "creator.drawer.1"
    @Published private(set) var finish: PetFinish
    @Published var mode: CreatorTool
    @Published var angle = 0.0
    @Published var zoom = 1.0
    @Published var pan = CGSize.zero
    @Published var orbit = false
    @Published var reposition = false
    @Published var compare = false
    @Published var checkMotion = false
    @Published var message = ""
    @Published var layer = 0
    @Published var brush = FurDab(triangle:0,u:0,v:0)
    @Published var eraser = false
    @Published var editingStamp: Int?
    @Published var mount = 3
    @Published var selected: Int?
    @Published var drawer: [AccessoryLook]
    @Published var pending: PetFinish?
    @Published var image: CGImage?
    @Published var slotConflict: [WearPart]?
    @Published var designingFace = false
    @Published var grooming = false
    @Published var coloringPiece = false
    @Published var decalIndex:Int?
    @Published var decalStamp=SurfaceDecal(mount:1)
    @Published var palettes:[StudioPalette] = []
    private var pieceTarget:AccessorySurface?
    private var pendingLook:AccessoryLook?
    @Published var channel: FaceChannel = .eyes
    @Published var track = -1
    @Published var number = 0
    @Published var activeFeature = "Cheeks"
    var crownHandles: Bool {
        guard pet.imported == nil else { return false }
        let body = CatModel.name(pet.url)
        return body == "Kiwi" || body == "Shelly"
    }
    @Published var undoCount = 0
    @Published var redoCount = 0
    @Published var renderFailed = false

    var current: CatModel
    private var history: [PetFinish] = [], future: [PetFinish] = []
    private var initial: PetFinish?
    // A keyboard command can end a stroke before AppKit sends mouseUp.
    private(set) var transaction: UInt64=0
    private var autosave: DispatchWorkItem?
    private var closed = false
    private var needsFrame = false
    private var surface: CreatorSurface?
    private var backing: CatRenderer.Canvas?
    private var pose = SCPortrait()
    private(set) var points = SCFacePoints()
    private(set) var root = CGPoint.zero
    static let edge = 760.0
    var style: CreatorStyle { finish.workshop }
    var mismatch: Bool { style.topology.map { $0 != pet.paintID } ?? false }
    var locked: Bool { compare || checkMotion }
    var canUndo: Bool { undoCount > 0 }
    var canRedo: Bool { redoCount > 0 }
    var token: String { pet.paintID }
    var radius: CGFloat { CGFloat(brush.radius)*pose.span }
    var currentPart: WearPart? {
        guard let i=selected, style.parts.indices.contains(i) else {return nil}
        return style.parts[i]
    }
    var focusedDab: FurDab? {
        guard let i=editingStamp, style.dabs.indices.contains(i) else {return nil}
        return style.dabs[i]
    }
    init(_ pet:CatModel, tool:CreatorTool, defaults:UserDefaults, key:String) {
        self.pet=pet; original=pet.finish; finish=pet.finish
        mode=tool; current=pet; self.defaults=defaults
        recoveryKey="creator.resume.1."+key+"."+pet.name
        if let data=defaults.data(forKey:recoveryKey),
           let prior=try? JSONDecoder().decode(PetFinish.self,from:data),
           prior != pet.finish && prior.workshop.fits(pet) && prior.validSet(for:pet.family) { pending=prior }
        let data=defaults.data(forKey:drawerKey) ?? Data()
        drawer=((try? JSONDecoder().decode([AccessoryLook].self,from:data)) ?? []).filter {
            !$0.parts.isEmpty && CreatorStyle.validParts($0.parts) &&
                ($0.decals?.count ?? 0)<=StudioDetail.limit &&
                ($0.decals?.allSatisfy(\.valid) ?? true) && (0...100).contains($0.bounce ?? 0)
        }
        loadPalettes()
        select(tool)
    }

    func select(_ tool: CreatorTool) {
        finishDrag()
        grooming=false; coloringPiece=false; decalIndex=nil; pieceTarget=nil
        mode=tool; designingFace=false;track = -1;number=0;compare=false; checkMotion=false
        message=""; orbit=false; reposition=false; pan = .zero; editingStamp=nil
        angle = tool == .wear ? -0.55 : 0
        zoom = tool == .face ? 1.72 : 1
        if tool == .wear { chooseMount(currentPart?.mount ?? mount) }
        invalidate()
    }
    func chooseMount(_ id: Int) {
        mount=id; decalIndex=nil; pieceTarget=nil
        selected=style.parts.lastIndex { $0.mount == id }
        angle = coloringPiece ? (id==4 ? .pi:0) : id == 4 ? -2.70 : id == 3 ? -0.63 : 0
        message=""
        invalidate()
    }
    func begin() { if initial == nil { initial=finish } }
    func finishDrag() {
        defer { initial=nil;transaction &+= 1 }
        if let before=initial, before != finish {
            history.append(before)
            if history.count > 32 { history.removeFirst() }
            future.removeAll()
            counts(); scheduleSave()
        }
    }
    func alter(_ edit:(inout CreatorStyle)->Void) {
        let grouped = initial != nil
        begin()
        var changed=style
        edit(&changed)
        if changed.dabs.isEmpty { changed.topology=nil }
        guard changed.valid else {
            message="That change is outside the supported range."
            if !grouped { finishDrag() }
            return
        }
        if changed != style {
            finish.workshop=changed
            invalidate()
        }
        if !grouped { finishDrag() }
    }
    func counts() { undoCount=history.count; redoCount=future.count }
    func undo(_ redo:Bool=false) {
        finishDrag()
        if redo {
            guard let next=future.popLast() else {return}
            history.append(finish); finish=next
        } else {
            guard let last=history.popLast() else {return}
            future.append(finish); finish=last
        }
        counts(); selected=nil; editingStamp=nil; decalIndex=nil; pieceTarget=nil; message=""
        scheduleSave(); invalidate()
    }
    func reset() {
        alter { work in
            switch mode {
            case .paint: work.dabs.removeAll { $0.layer == layer }
            case .face:
                if designingFace {
                    work.expressions=nil
                    for id in [StudioDetail.Field.eyeL,.eyeR,.pupil,.brow,.lash,.browColor] {
                        work.details[id]=id.tint ? -1:0
                    }
                } else if grooming {
                    for id in [StudioDetail.Field.earL,.earR,.lengthL,.lengthR,.tiltL,.tiltR,
                               .fur,.cheekTufts,.earTufts,.hair,.mane,.hairColor,.furColor] {
                        work.details[id]=id.tint ? -1:0
                    }
                } else {work.face = FaceSculpt()}
            case .wear:
                if !coloringPiece {work.parts.removeAll { $0.mount == mount }}
                work.details.decals.removeAll { $0.mount == mount }
                if work.parts.isEmpty {work.details[.bounce]=0}
                decalIndex=nil
            }
        }
        editingStamp=nil; selected=nil
    }
    private func scheduleSave() {
        autosave?.cancel()
        let work=DispatchWorkItem { [weak self] in self?.saveProgress() }
        autosave=work
        DispatchQueue.main.asyncAfter(deadline:.now()+0.42,execute:work)
    }
    // A shortcut, a sheet dismissal or a page change may destroy the editor
    // before the delayed autosave gets a chance to run.
    func suspend() {
        finishDrag()
        autosave?.cancel()
        saveProgress()
    }
    func saveProgress() {
        guard !closed, pending==nil else {return}
        if finish == original { defaults.removeObject(forKey:recoveryKey) }
        else if let data=try? JSONEncoder().encode(finish) { defaults.set(data,forKey:recoveryKey) }
    }
    func restore(_ take:Bool) {
        if take,let prior=pending { begin(); finish=prior; finishDrag(); invalidate() }
        pending=nil; defaults.removeObject(forKey:recoveryKey)
        if take {saveProgress()}
    }
    func close() {
        closed=true
        autosave?.cancel()
        defaults.removeObject(forKey:recoveryKey)
    }

    func saveParts(_ title:String) {
        let parts=style.parts.filter { $0.mount==mount }
        guard !parts.isEmpty else { return }
        guard drawer.count<48 else { message="Your drawer is full. Remove an item to save another.";return }
        let text=title.trimmingCharacters(in:.whitespacesAndNewlines)
        let label=text.isEmpty ? WearPart.mounts[mount]+" \(drawer.count+1)" : String(text.prefix(32))
        let d=style.details
        let ink=d.decals.filter { $0.mount == mount }
        drawer.insert(AccessoryLook(title:label,parts:parts,decals:ink.isEmpty ? nil:ink,
                                    bounce:d[.bounce]==0 ? nil:d[.bounce]),at:0)
        persistDrawer()
        message="Saved \(label) in your drawer."
    }
    func persistDrawer() {
        if let bytes=try? JSONEncoder().encode(drawer) { defaults.set(bytes,forKey:drawerKey) }
    }
    func add(_ shape:Int) {
        attach([.make(mount,shape)],replace:false)
    }
    func attach(_ pieces:[WearPart],replace:Bool,cleared:Bool=false,saved:AccessoryLook?=nil) {
        guard let first=pieces.first,CreatorStyle.validParts(pieces) else {return}
        let id=first.mount
        var next=style
        if replace {
            next.parts.removeAll { $0.mount==id }
            next.details.decals.removeAll { $0.mount==id }
            if let saved {
                next.details.decals += saved.decals ?? []
                if let bounce=saved.bounce {next.details[.bounce]=bounce}
            }
            guard next.details.valid else {message="Make room for these painted pieces first.";return}
        }
        if pieces.contains(where:{$0.shape==0}) {next.parts.removeAll { $0.mount==id && $0.shape==0 }}
        guard next.parts.count+pieces.count<=24 else {message="Use up to 24 parts on one pet.";return}
        if !cleared && finish.occupied(id) {
            pendingLook=saved
            slotConflict=pieces
            replaceConflict=replace
            return
        }
        begin()
        if finish.occupied(id) {finish.clearMount(id)}
        if first.shape==0 {next.parts.insert(contentsOf:pieces,at:0);selected=pieces.count-1}
        else {next.parts+=pieces;selected=next.parts.count-1}
        finish.workshop=next
        finishDrag()
        if mount != id {chooseMount(id)}
        message="";invalidate()
    }
    var replaceConflict=false
    func resolveConflict() {
        if let parts=slotConflict {attach(parts,replace:replaceConflict,cleared:true,saved:pendingLook)}
        pendingLook=nil;slotConflict=nil
    }
    func part(_ change:(inout WearPart)->Void) {
        guard let i=selected,style.parts.indices.contains(i) else {return}
        alter {change(&$0.parts[i])}
    }
    func movePart(_ direction:Int) {
        guard let i=selected,let item=currentPart,item.shape != 0 else {return}
        let picks=style.parts.indices.filter { style.parts[$0].mount == mount && style.parts[$0].shape != 0 }
        guard let at=picks.firstIndex(of:i),picks.indices.contains(at+direction) else {return}
        let to=picks[at+direction]
        alter { $0.parts.swapAt(i,to) }; selected=to
    }
    func deletePart() {
        guard let i=selected,currentPart != nil else {return}
        alter {
            $0.parts.remove(at:i)
            if !$0.parts.contains(where:{$0.mount==mount}) {$0.details.decals.removeAll {$0.mount==mount}}
            if $0.parts.isEmpty {$0.details[.bounce]=0}
        }
        selected=style.parts.lastIndex {$0.mount==mount}
    }
    func placeDecal(_ p:CGPoint, drag:Bool=false) {
        if !drag {pieceTarget=CatRenderer.shared?.accessorySurface(current,pose:pose,mount:mount)}
        let at=CGPoint(x:p.x-root.x,y:p.y-root.y)
        guard let xy=pieceTarget?.hit(at) else {
            if !drag {message="Tap a visible part of your accessory. Right-drag to turn."}
            return
        }
        guard currentStamp != nil || !drag else {return}
        message=""
        setStamp(x:Int(xy.x),y:Int(xy.y))
    }
    func endPlacement() {pieceTarget=nil}

    func chooseBrush(_ n:Int) {
        editingStamp=nil; eraser=n == -1; brush.shape=max(0,n)
        brush.radius=n>0 ? 0.19:0.07
        brush.angle=0; orbit=false; reposition=false; message=""
    }
    func selectStamp(_ i:Int) {
        guard style.dabs.indices.contains(i) else {return}
        editingStamp=i; brush=style.dabs[i]; layer=brush.layer; eraser=false; orbit=false
    }
    func updateStamp() {
        guard let i=editingStamp,focusedDab != nil else {return}
        let placed=style.dabs[i]
        var new=brush; new.triangle=placed.triangle; new.u=placed.u; new.v=placed.v; new.layer=layer
        alter { $0.dabs[i]=new }
    }
    func moveLayer(_ delta:Int) {
        let old=layer, other=old+delta
        guard (0..<4).contains(other) else {return}
        alter { a in
            for n in a.dabs.indices {
                if a.dabs[n].layer==old {a.dabs[n].layer=other}
                else if a.dabs[n].layer==other {a.dabs[n].layer=old}
            }
        }
        layer=other;editingStamp=nil
    }
    func putInk(_ at:CGPoint,move:Bool=false) {
        guard !mismatch else {message="This paint belongs to a different body. Restore that model before painting.";return}
        let local=CGPoint(x:at.x-root.x,y:at.y-root.y)
        guard let hit=surface?.pick(local,pose:&pose) else {
            message="Choose a fur surface. Eyes, nose and pads stay clear."
            return
        }
        var d=brush; d.hit=hit;d.erase=eraser;d.layer=layer
        if d.shape != 0, let i=editingStamp, focusedDab != nil {
            alter { $0.dabs[i]=d }
        } else {
            guard !move || brush.shape==0 else {return}
            guard style.dabs.count<CreatorStyle.limit else {message="Paint limit reached. Erase a layer to continue.";return}
            alter { a in
                if a.topology == nil { a.topology=token }
                a.dabs.append(d)
            }
            if brush.shape != 0 {editingStamp=style.dabs.count-1}
        }
        message=""
    }
    func mirrored(_ p:CGPoint) -> CGPoint? {
        let local=CGPoint(x:p.x-root.x,y:p.y-root.y)
        guard let surface,let hit=surface.pick(local,pose:&pose) else {return nil}
        var out=SCPoint()
        guard sc_paint_mirror(surface.handle,&pose,hit,&out)==1 else {return nil}
        return onScreen(out)
    }
    func nearestStamp(_ p:CGPoint) -> Int? {
        guard let surface else {return nil}
        var out=SCPoint()
        for i in style.dabs.indices.reversed() {
            let d=style.dabs[i]
            if d.shape>0 && d.layer==layer && sc_paint_project(surface.handle,&pose,d.hit,&out)==1 {
                let at=onScreen(out)
                if hypot(p.x-at.x,p.y-at.y) < max(12,Double(d.radius)*pose.span*0.75) {return i}
            }
        }
        return nil
    }
    var stampCenter:CGPoint? {
        guard let dab=focusedDab,let surface else {return nil}
        var p=SCPoint()
        guard sc_paint_project(surface.handle,&pose,dab.hit,&p) == 1 else {return nil}
        return onScreen(p)
    }
    func onScreen(_ p:SCPoint) -> CGPoint { CGPoint(x:root.x+p.x,y:root.y+p.y) }

    func invalidate() {
        if needsFrame {return}
        needsFrame=true
        DispatchQueue.main.async { [weak self] in
            guard let self,self.needsFrame else { return }
            self.render()
        }
    }
    func render() {
        needsFrame=false
        let side=Self.edge
        guard let renderer=CatRenderer.shared else {renderFailed=true;return}
        if backing==nil {backing=renderer.canvas(wide:Int(side),high:Int(side))}
        guard let canvas=backing else {renderFailed=true;return}
        let shown=compare ? original:finish
        let body=current.wearing(shown)
        // Use one lens across edits. Zoom toward the head for face editing.
        let factor = mode == .wear && mount == 4 ? 0.90 : 0.944
        let base=body.portrait(.idle,phase:0.085,yaw:angle,size:side)
        let ratio=side*0.257*factor/max(1,base.span)
        let p=body.portrait(.idle,phase:0.085,yaw:angle,size:side*ratio*zoom)
        let yFocus = 0.54
        let x=side*0.5-base.head.x*ratio*(zoom-1)
        let y=side*0.79-base.head.y*ratio*(zoom-1)
        let at=CGPoint(x:x+pan.width,y:(mode == .face ? side*yFocus-p.head.y:y)+pan.height)
        guard renderer.draw(body,p,on:canvas,root:at,pixels:1,outline:!body.hasPaleLine,frame:viewingFrame),
              let picture=CatRenderer.image(canvas),
              let result=renderer.creatorGeometry(body,pose:p,wantPaint:mode == .paint) else { renderFailed=true;return }
        renderFailed=false
        surface=result.0;pose=result.1;points=result.2;root=at
        current=body; image=picture
    }
}

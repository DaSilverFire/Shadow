import AppKit
import ShadowCore

/// The pointer follower keeps its own clock even while a social interaction
/// temporarily borrows the primary pet. The pointer hotspot never moves.
final class LivingScene {
    final class Body {
        let engine: OpaquePointer
        var model: CatModel
        let key: UInt
        let identity: String
        let profile: PetProfile?
        var revision:UInt64=0
        var input = SCLivingPet()
        var drawing = SCPortrait()
        var output = SCOutput()
        init?(_ id:String,_ model:CatModel,_ profile:PetProfile?) {
            identity=id;key=LivingIdentity.number(id); self.model=model;self.profile=profile
            guard let instance=sc_create(UInt64(key)) else {return nil}
            engine=instance
            sc_use_model(instance,model.motionHandle)
            sc_dog_bubbles(instance,1)
            input.key=key
            input.species=Int32(sc_model_species(model.motionHandle).rawValue)
        }
        deinit {sc_destroy(engine)}
    }
    private let world:OpaquePointer
    private var pinned=[UInt:(UInt,SCPoint)]()
    private var inputs=Array(repeating:SCLivingPet(),count:3)
    private var items=[SCLivingItem]()
    private(set) var cast=[Body?](repeating:nil,count:3)
    private(set) var actors=Array(repeating:SCLivingActor(),count:3)
    private(set) var objects=Array(repeating:SCLivingProp(),count:12)
    private(set) var wanted=false
    private(set) var next=0.25
    private(set) var visiting=false
    private var lastLayout:[PlacedItem]=[]
    private var lastScreens:[Int]=[]
    private var lastSize=0.0
    private var hour=0
    private var clockCheck:Double?
    // Only the local hour is used. Keep Calendar and clock reads out of the
    // inner rendering loop, including when several pets are visible.
    private func updatePeriod(_ now:Double) {
        if let previous=clockCheck,now>=previous && now-previous<15 {return}
        hour=Calendar.autoupdatingCurrent.component(.hour,from:Date())
        clockCheck=now
    }
    var driven:Bool {wanted && actors[0].visible != 0 && actors[0].driven != 0}
    var riding:Bool {wanted && (actors.contains {$0.visible != 0 && $0.ledge != 0} || objects.contains {$0.visible != 0 && $0.ledge != 0})}
    var quiet:Bool {actors.allSatisfy {$0.event==0 && $0.ledge==0}}
    init(seed:UInt64=UInt64.random(in:1...UInt64.max)) {world=sc_living_new(seed)!}
    deinit {sc_living_free(world)}
    func reset() {
        sc_living_reset(world)
        wanted=false;next=0.25
        actors=Array(repeating:SCLivingActor(),count:3)
        objects=Array(repeating:SCLivingProp(),count:12)
        pinned.removeAll();lastLayout=[]
        for p in cast {if let p {sc_reset(p.engine)}}
    }
    func pause(now:Double) {
        guard wanted else {return}
        var i=SCLivingInput()
        i.paused=1;i.now=now
        _=sc_living_step(world,&i,&actors,&objects)
        wanted=false
    }
    func release() {
        visiting=false
        if wanted || cast.contains(where:{$0 != nil}) { reset();cast=[nil,nil,nil] }
    }
    /// No file access on the animation tick. Refresh on preferences, library
    /// or visit changes. Preserve bound actors and clock across color edits.
    func prepare(_ preferences:Preferences, main:CatModel) {
        let book=preferences.living
        let state=book.layout
        let prior=cast
        let primary=preferences.cat
        if cast[0]?.model !== main || cast[0]?.key != LivingIdentity.number(primary) {
            cast[0]=Body(primary,main,nil)
        }
        cast[0]?.input.personality=(state.nature[primary] ?? .natural).rawValue
        visiting=false
        for slot in 1...2 {
            cast[slot]=nil
            guard state.occupants.indices.contains(slot-1) else {continue}
            let seat=state.occupants[slot-1]
            guard book.active.contains(seat.id),seat.member != primary else {continue}
            let profile=seat.member.map {preferences.profile(for:$0)}
            let key=LivingIdentity.number(seat.identity)
            let revision=preferences.downloads.revision(for:profile?.template ?? seat.identity)
            if let old=prior.compactMap({$0}).first(where:{$0.key==key && $0.profile==profile && $0.revision==revision}),
               seat.guest || preferences.downloads.supply.file(profile?.template ?? seat.identity) != nil {
                cast[slot]=old
            } else if let model=try? book.load(seat,prefs:preferences) {
                cast[slot]=Body(seat.identity,model,profile)
                cast[slot]?.revision=revision
            }
            cast[slot]?.input.personality=(state.nature[seat.identity] ?? .natural).rawValue
            if seat.guest && cast[slot] != nil {visiting=true}
        }
    }

    func ask(_ event:SCLivingEvent,slot:Int=0,partner:Int = -1,prop:UInt=0) {
        sc_living_force(world,Int32(event.rawValue),Int32(slot),Int32(partner),prop)
    }
    static func position(_ item:PlacedItem,_ rect:SCDisplay)-> SCPoint {
        SCPoint(x:rect.left+item.x*rect.width,y:rect.top+item.y*rect.height)
    }
    private func furnish(_ layout:LivingLayout, screens:[SCDisplay],displayIDs:[Int],
                         windows:[SCRoamSurface],size:Double,studio:Bool) {
        if lastLayout != layout.objects || lastScreens != displayIDs || size != lastSize {
            pinned.removeAll()
            lastLayout=layout.objects; lastScreens=displayIDs; lastSize=size
        }
        items.removeAll(keepingCapacity:true)
        for placed in layout.objects {
            guard let n=studio ? 0:displayIDs.firstIndex(of:placed.screen),screens.indices.contains(n) else {continue}
            var point=Self.position(placed,screens[n])
            let width=placed.size*size
            var ledge:UInt=0
            if layout.windows && placed.ledge {
                let prior=pinned[placed.key]
                if let existing=prior, windows.contains(where:{$0.key==existing.0}) ||
                    objects.contains(where:{$0.key==placed.key && ($0.falling != 0 || $0.ledge==existing.0)}) {
                    ledge=existing.0;point=existing.1
                } else if let support=windows.filter({w in
                    let x=w.box.left, y=w.box.top, zone=screens[n]
                    return w.perch != 0 && w.box.width>width && y>=zone.top+1.17*max(size,width) && y<zone.top+zone.height
                        && x<zone.left+zone.width && x+w.box.width>zone.left && (studio || point.x>=x && point.x<=x+w.box.width)
                }).min(by:{abs($0.box.top-point.y)<abs($1.box.top-point.y)}) {
                    ledge=support.key
                    point=SCPoint(x:min(support.box.left+support.box.width-width*0.5,max(support.box.left+width*0.5,point.x)),y:support.box.top)
                    pinned[placed.key]=(ledge,point)
                } else if let existing=prior {
                    // Keep the settled object on the floor until a new support appears.
                    ledge=existing.0;point=existing.1
                }
            }
            items.append(SCLivingItem(key:placed.key,ledge:ledge,anchor:point,size:width,kind:placed.kind.rawValue,tint:-1))
        }
    }

    func advance(now:Double, options:SCOptions, layout:LivingLayout, pointer:SCPoint,
                 held:UInt32,press:UInt32,screens:[SCDisplay],displayIDs:[Int],windows:[SCRoamSurface],
                 primary:SCOutput,yaw:Double,studio:Bool=false,reduced:Bool=false) {
        guard let first=screens.first,cast[0] != nil else {release();return}
        var input=SCLivingInput()
        input.now=now;input.pointer=pointer;input.primaryYaw=yaw
        input.held=held;input.pressed=press
        input.button=studio ? 1:UInt32(layout.pickup.rawValue)
        input.flags=(layout.windows ? 1:0) | (layout.surprises ? 2:0) | (input.button == 0 ? 0:4)
                   | (layout.pointerGames ? 8:0) | (reduced ? 16:0)
        let base=options.size
        updatePeriod(now)
        for i in 0..<3 {
            guard let body=cast[i] else {inputs[i]=SCLivingPet();continue}
            let habit=layout.habits?[body.identity]
            let favorite=habit?.favorite.map {LivingIdentity.number($0.uuidString)} ?? 0
            sc_living_habit(world,Int32(i),body.key,favorite,habit?.mode(at:hour) ?? 0,Int32(hour))
            var pet=body.input
            pet.size=base*(i==0 ? 1:0.91)
            let start=screens.first(where:{pointer.x >= $0.left && pointer.x < $0.left+$0.width && pointer.y >= $0.top && pointer.y < $0.top+$0.height}) ?? first
            let initial=studio ? (i==1 ? 0.239 : i==2 ? 0.773:0.50) : (i==1 ? 0.25 : i==2 ? 0.79:0.51)
            pet.anchor=SCPoint(x:start.left+start.width*initial,
                               y:start.top+start.height*(studio ? 0.651:0.86))
            inputs[i]=pet
        }
        furnish(layout,screens:screens,displayIDs:displayIDs,windows:windows,size:base,studio:studio)
        var regular=primary
        input.screenCount=Int32(min(8,screens.count));input.windowCount=Int32(min(64,windows.count))
        input.petCount=3;input.itemCount=Int32(min(12,items.count))
        next=withUnsafePointer(to:&regular) { leader in
            screens.withUnsafeBufferPointer { areas in
                windows.withUnsafeBufferPointer { stack in
                    inputs.withUnsafeBufferPointer { group in
                        items.withUnsafeBufferPointer { props in
                            input.screens=areas.baseAddress;input.windows=stack.baseAddress
                            input.pets=group.baseAddress;input.items=props.baseAddress;input.primary=leader
                            return sc_living_step(world,&input,&actors,&objects)
                        }
                    }
                }
            }
        }
        wanted=true
        for i in cast.indices where actors[i].visible != 0 && actors[i].driven != 0 {
            guard let body=cast[i] else {continue}
            var actor=actors[i]
            body.output=sc_living_act(body.engine,options,&actor,now)
            sc_portrait(body.engine,&body.drawing)
        }
    }
    func replaceIfNeeded(_ output:inout SCOutput,_ pose:inout SCPortrait) {
        guard driven,let main=cast[0] else {return}
        let dot=output.hotspot
        output=main.output
        output.hotspot=dot
        output.marker=1.6
        output.breath=0
        pose=main.drawing
    }
    /// Keep a sleeping face above the cardboard front while the feet
    /// settle behind it. This is camera placement only. Hit tests, the
    /// pointer, ledge contacts and the world all retain their true roots.
    func cushion(_ slot:Int)->CGFloat {
        let actor=actors[slot]
        if actor.event==SCLiveLedgePeek.rawValue && actor.ledge != 0 {
            func smooth(_ x:Double)->Double {let a=max(0,min(1,x));return a*a*(3-2*a)}
            let t=actor.eventPhase
            return -0.30*actor.size*smooth((t-0.465)/0.145)*smooth((0.982-t)/0.155)
        }
        let box=actor.event==SCLiveBoxNap.rawValue
        guard box || actor.event==SCLiveBed.rawValue,actor.prop != 0,
              let prop=objects.first(where:{$0.key==actor.prop && $0.actor==slot}) else {return 0}
        func ease(_ n:Double)->Double {let t=max(0,min(1,n));return t*t*(3-2*t)}
        let t=actor.eventPhase
        return min(actor.size*0.29,prop.size*(box ? 0.255:0.045))*ease(t/0.25)*ease((1-t)/0.19)
    }
    func visible(on screen:NSRect)->Bool {
        guard wanted else {return false}
        for i in 1...2 where actors[i].visible != 0 {
            let p=actors[i].anchor, r=actors[i].size
            if screen.insetBy(dx:-r,dy:-r).contains(CGPoint(x:p.x,y:-p.y)) {return true}
        }
        for prop in objects where prop.visible != 0 {
            if screen.insetBy(dx:-prop.size,dy:-prop.size).contains(CGPoint(x:prop.anchor.x,y:-prop.anchor.y)) {return true}
        }
        return false
    }
}


/// WindowServer geometry comes from ScreenSurvey's background queue.
/// Interpolate short translations between observations. Disappearance,
/// reordering, resize, and Space jumps must take effect immediately.
struct LivingWindowTrack {
    private var samples=[SCRoamSurface]()
    private var shifts=[(index:Int,dx:Double,dy:Double)]()
    private var started=0.0
    private static let span=0.038
    func moving(_ now:Double)->Bool {!shifts.isEmpty && now-started<Self.span}
    func surfaces(_ now:Double)->[SCRoamSurface] {
        guard moving(now) else {return samples}
        let fade=max(0,min(1,(started+Self.span-now)/Self.span))
        var rows=samples
        for shift in shifts {
            rows[shift.index].box.left+=shift.dx*fade
            rows[shift.index].box.top+=shift.dy*fade
        }
        return rows
    }
    mutating func observe(_ next:[SCRoamSurface],at now:Double,smoothing:Bool) {
        let last=surfaces(now)
        shifts.removeAll(keepingCapacity:true)
        samples=next;started=now
        guard smoothing else {return}
        for (i,row) in next.enumerated() where row.perch != 0 {
            guard let old=last.first(where:{$0.key==row.key && $0.perch != 0})?.box,
                  old.width==row.box.width,old.height==row.box.height else {continue}
            let dx=old.left-row.box.left,dy=old.top-row.box.top
            if (dx != 0 || dy != 0) && hypot(dx,dy)<160 {shifts.append((i,dx,dy))}
        }
    }
}

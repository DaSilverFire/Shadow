// Link to the local testable ShadowMac product with all .cat resources.
// Usage: check Assets/Cats Art/Creator/Details OUTPUT [--quick] [--skip-window]
import SwiftUI
import ShadowCore
@testable import ShadowMac

@main @MainActor enum StudioDetailChecks {
    private static let examples = ["Nova","Bramley","Juliet","Maple tea"]
    private static let args = CommandLine.arguments
    static var draws=0
    static var checks=0
    private static func expect(_ truth:Bool,_ reason:String) {
        if !truth { print("FAILED",reason);exit(1) }
        checks+=1
    }
    static func main() throws {
        setbuf(stdout,nil)
        NSApplication.shared.setActivationPolicy(.prohibited)
        let roots = (1...3).map { URL(fileURLWithPath:args[$0],isDirectory:true) }
        let files = try FileManager.default.contentsOfDirectory(at:roots[0],includingPropertiesForKeys:nil)
            .filter{$0.pathExtension=="cat"}.sorted{$0.lastPathComponent<$1.lastPathComponent}
        if !args.contains("--quick") {expect(files.count==118,"complete catalog")}
        let samples=try examples.map { try PetFile.read(roots[1].appendingPathComponent($0+".shadowpet"),starting:.cat) }
        let suite="local.shadowcat.details."+UUID().uuidString
        let store=UserDefaults(suiteName:suite)!
        defer {store.removePersistentDomain(forName:suite)}
        let out=roots[2]
        try FileManager.default.createDirectory(at:out,withIntermediateDirectories:true)
        var designs=[CatModel]()
        for sample in samples {
            let draft=try sample.draft(files:files)
            let export=PetFile(name:sample.name,template:sample.template,profile:draft.profile)
            let url=out.appendingPathComponent(sample.name+".shadowpet")
            try export.write(url)
            let reopened=try PetFile.read(url,starting:.cat)
            expect(export.version==4 && reopened.finish==sample.finish,"v4 preserved "+export.name)
            expect(PetProfileArchive.save(["local":draft.profile],to:store),"archive")
            expect(PetProfileArchive.load(from:store)["local"]==draft.profile,"archive load")
            designs.append(draft.model)
        }
        try rejectMalformed(samples[0])
        let angles=[0.0,-0.53,0.98,1.53,2.82,0.08]
        let clips:[Clip]=[.idle,.sit,.walk,.run,.idle,.sleep]
        var images=[CGImage]()
        for (id,model) in designs.enumerated() {
            for (k,angle) in angles.enumerated() {
                images.append(render(model,clip:clips[k],yaw:angle,phase:k==5 ? 0.52:0.08))
            }
            expect(model.finish.creator?.detail != nil,"Missing detail \(id)")
        }
        try sheet(images,columns:angles.count,name:"Details",out:out,cell:238)
        let black=try JSONDecoder().decode(StudioDetail.self,from:Data(#"{"browColor":0,"lash":0,"pupil":0}"#.utf8))
        let recoded=try JSONEncoder().encode(black)
        let value=try JSONSerialization.jsonObject(with:recoded) as! [String:Int]
        expect(value==["browColor":0],"omit inactive controls, keep black")
        var turns=[CGImage]()
        for design in designs {
            for direction in 0..<8 {
                turns.append(render(design,clip:.idle,yaw:Double(direction)*Double.pi/4,phase:0.08))
            }
        }
        try sheet(turns,columns:8,name:"Turns",out:out,cell:180)
        var legacy=designs[0].finish
        legacy.creator?.detail=nil
        expect(PetFile(name:"Legacy",template:"Shadow",profile:PetProfile(finish:legacy)).version==3,"Revert v3")
        legacy.workshop.expressions=nil
        expect(PetFile(name:"Legacy",template:"Shadow",profile:PetProfile(finish:legacy)).version==2,"Revert v2")
        legacy.creator=nil
        expect(PetFile(name:"Legacy",template:"Shadow",profile:PetProfile(finish:legacy)).version==1,"Revert v1")

        var species=[CGImage]()
        var pets=0
        for (index,url) in files.enumerated() {
            let example=PetSpecies.allCases.contains{$0.favorite==CatModel.name(url)}
            if !example && args.contains("--quick") {continue}
            autoreleasepool {
                let original=CatModel(url:url)!
                var style=designs[index%designs.count].finish
                let cut=index%5
                style.workshop.details[.hair]=cut
                style.workshop.details[.mane]=index%4
                style.workshop.details[.earTufts]=76
                style.workshop.details[.cheekTufts]=87
                if cut != 0 {style.workshop.details[.hairColor]=0x9d6735}
                let dressed=original.wearing(style)
                let a=render(dressed,clip:.idle,yaw:0,phase:0.171)
                let b=render(dressed,clip:.walk,yaw:-0.96,phase:0.24)
                let plain=render(original,clip:.idle,yaw:0,phase:0.171)
                expect(!CFEqual(plain.dataProvider!.data!,a.dataProvider!.data!),"unchanged "+original.name)
                if example {species+=[a,b]}
                pets+=1
            }
        }
        expect(species.count==2*PetSpecies.allCases.count,"all families")
        try sheet(species,columns:4,name:"Families",out:out,cell:198)
        if !args.contains("--skip-window") {
            try window(designs[0],store:store,out:out)
        }
        print("PASS \(pets) templates, \(draws) Metal images, \(checks) checks")
    }

    static func rejectMalformed(_ file:PetFile)throws {
        typealias Keyed=[String:Any]
        let data=try JSONEncoder().encode(file)
        let sample=try JSONSerialization.jsonObject(with:data) as! Keyed
        let malformed:[Keyed]=[[:],["hair":0],["bogus":1],["mane":4],["hair":5],["earL":5],
            ["eyeR":6],["browColor":-1],["lengthR":101],["tiltL":-101],["decals":[]],["decals":[["x":4]]],
            ["decals":[["x":0,"y":0,"mount":0,"color":1,"shape":0,"size":22]]]]
        for i in 0...malformed.count {
            var value=sample
            var finish=value["finish"] as! Keyed
            var creator=finish["creator"] as! Keyed
            if i==malformed.count {value["version"]=3} else {creator["detail"]=malformed[i]}
            finish["creator"]=creator;value["finish"]=finish
            let encoded=try JSONSerialization.data(withJSONObject:value)
            do { _=try PetFile.decode(encoded).draft();expect(false,"invalid v4 \(i)") } catch {checks+=1}
        }
    }

    static func render(_ pet:CatModel,clip:Clip,yaw:Double,phase:Double)->CGImage {
        guard let image=StudioPreview.image(pet,clip:clip,yaw:yaw,pixels:352,phase:phase) else {
            print("Missing image",pet.name);exit(1)
        }
        draws+=1
        let data=image.dataProvider!.data!
        let pixels=CFDataGetBytePtr(data)!
        var clear=0,solid=0
        for j in stride(from:0,to:image.height,by:6) {
            for i in stride(from:0,to:image.width,by:6) {
                let a=pixels[j*image.bytesPerRow+i*4+3]
                if a==0 {clear+=1}
                if a>=225 {solid+=1}
            }
        }
        expect(clear>200 && solid>50,"empty or solid "+pet.name)
        return image
    }
    static func sheet(_ photos:[CGImage],columns:Int,name:String,out:URL,cell:Int)throws {
        let height=cell*((photos.count+columns-1)/columns)
        let board=CGContext(data:nil,width:cell*columns,height:height,bitsPerComponent:8,bytesPerRow:0,
                            space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
        board.interpolationQuality = .high
        for (i,img) in photos.enumerated() {
            let box=CGRect(x:(i%columns)*cell,y:height-(i/columns+1)*cell,width:cell,height:cell)
            board.setFillColor((i+i/columns)%2==0 ? CGColor(srgbRed:0.82,green:0.84,blue:1,alpha:1):
                               CGColor(srgbRed:1,green:0.87,blue:0.70,alpha:1))
            board.fill(box)
            board.draw(img,in:box)
        }
        try PhotoLens.png(board.makeImage()!)!.write(to:out.appendingPathComponent(name+".png"))
        print("Rendered",name)
    }
    private final class Hidden:NSPanel { override var canBecomeKey:Bool {true} }
    private static func window(_ model:CatModel,store:UserDefaults,out:URL)throws {
        let doc=CreatorSession(model,tool:.face,defaults:store,key:"Studio")
        let panel=Hidden(contentRect:NSRect(x:0,y:0,width:862,height:541),
                         styleMask:[.nonactivatingPanel,.borderless],backing:.buffered,defer:false)
        panel.alphaValue=0;panel.ignoresMouseEvents=true;panel.hasShadow=false
        panel.isReleasedWhenClosed=false;panel.becomesKeyOnlyIfNeeded=true
        defer {panel.orderOut(nil);panel.contentView=nil;panel.close()}
        func wait(_ s:Double=0.28){RunLoop.main.run(until:Date(timeIntervalSinceNow:s))}
        func layout(_ w:Int,_ h:Int) {
            let page=CreatorWorkshop(doc:doc,name:"Nova",scene:.sunroom,running:true,pointerSize:100) {_,_ in}
                .environment(\.look,Look(eye:SIMD3(1,0.8,0.3),dark:w>800))
            let view=NSHostingView(rootView:page)
            view.frame=NSRect(x:0,y:0,width:w,height:h)
            panel.contentView=view;panel.setContentSize(NSSize(width:w,height:h));panel.orderBack(nil)
            wait()
        }
        func save(_ title:String)throws {
            wait()
            let view=panel.contentView!,area=view.bounds
            view.layoutSubtreeIfNeeded();view.displayIfNeeded()
            let rep=view.bitmapImageRepForCachingDisplay(in:area)!
            view.cacheDisplay(in:area,to:rep)
            try rep.representation(using:.png,properties:[:])!.write(to:out.appendingPathComponent(title+".png"))
            print("Checked",title)
        }
        func event(_ type:NSEvent.EventType,_ at:CGPoint){
            let e=NSEvent.mouseEvent(with:type,location:at,modifierFlags:[],timestamp:ProcessInfo.processInfo.systemUptime,
                                     windowNumber:panel.windowNumber,context:nil,eventNumber:1,clickCount:1,pressure:type == .leftMouseUp ? 0:1)!
            panel.sendEvent(e)
        }
        func click(_ x:Double,_ y:Double) {
            let p=CGPoint(x:x,y:panel.contentView!.bounds.height-y)
            event(.leftMouseDown,p);event(.leftMouseUp,p);wait()
        }
        layout(862,541)
        click(768,90)
        try save("Fur")
        expect(doc.grooming,"Fur and ears tab")
        let beforeEar=doc.finish
        click(660,180)
        click(727,247)
        expect(doc.style.details[.earL]==3 && doc.style.details[.earR]==2,"left-only ear fold")
        doc.undo();expect(beforeEar==doc.finish,"ear undo")
        click(660,90)
        try save("Eyes")
        expect(doc.designingFace,"Custom face tab")
        let beforeEye=doc.finish
        click(674,267)
        click(805,337)
        expect(doc.style.details[.eyeL]==5 && doc.style.details[.eyeR]==3,"left-only sleepy eye")
        doc.undo();expect(doc.finish==beforeEye,"eye undo")
        doc.select(.wear);doc.chooseMount(1)
        wait()
        click(746,179)
        try save("Wear")
        expect(doc.coloringPiece,"Paint decals tab")
        doc.selectStamp(at:nil)
        let markCount=doc.style.details.decals.count
        func surface(_ parent:NSView)->CreatorBoard? {
            if let b=parent as? CreatorBoard {return b}
            for sub in parent.subviews {if let b=surface(sub) {return b}}
            return nil
        }
        let board=surface(panel.contentView!)!
        var pos=CGPoint.zero
        for y in stride(from:18.0,through:280.0,by:11) {
            for x in stride(from:325.0,through:435.0,by:10) {
                let test=CGPoint(x:x,y:y)
                board.begin(test); board.end()
                if doc.currentStamp != nil {pos=test; break}
            }
            if doc.currentStamp != nil {break}
        }
        expect(doc.style.details.decals.count==markCount+1,"stamped on accessory")
        doc.undo()
        expect(doc.style.details.decals.count==markCount,"decal undo")
        doc.selectStamp(at:nil)
        let scale=board.bounds.width/CreatorSession.edge
        for i in 0...6 {
            let local=CGPoint(x:(pos.x+Double(i)*3)*scale,y:(pos.y+Double(i)*1.4)*scale)
            event(i==0 ? .leftMouseDown:i==6 ? .leftMouseUp:.leftMouseDragged,board.convert(local,to:nil))
        }
        wait()
        expect(doc.style.details.decals.count==markCount+1,"local paint gesture")
        let painted=doc.style.details.decals
        doc.moveStamp(-1)
        expect(doc.style.details.decals != painted,"decal order")
        doc.undo()
        expect(doc.style.details.decals==painted,"layer order undo")
        doc.saveParts("Bluebird")
        doc.keepPalette(id:nil,title:"Dusk",colors:[0x3e2a49,0xf3d090,0x786fb4])
        let other=CreatorSession(model,tool:.wear,defaults:store,key:"Second")
        expect(other.palettes.count==1 && other.palettes[0].title=="Dusk","named palette saved")
        let palette=other.palettes[0]
        other.keepPalette(id:palette.id,title:"Dawn",colors:[0,0xffffff])
        expect(other.palettes.count==1 && other.palettes[0].colors==[0,0xffffff],"edit named palette")
        other.removePalette(palette.id)
        let final=CreatorSession(model,tool:.wear,defaults:store,key:"Empty")
        expect(final.palettes.isEmpty,"remove palette");final.close()
        let saved=other.drawer.first!
        other.attach(saved.parts,replace:true,saved:saved)
        expect(other.style.details.decals.filter{$0.mount==1}.count==markCount+1,"drawer detail roundtrip")
        doc.select(.face)
        doc.grooming=true;doc.zoom=1.22;doc.invalidate()
        layout(762,500)
        try save("Small")
        doc.close();other.close()
    }
}

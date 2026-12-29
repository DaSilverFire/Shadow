import AppKit
import ShadowCore
@testable import ShadowMac

/// Export local examples through the actual recipe writer, then reopen for the gallery.
@main @MainActor enum HearthOutfits {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let root=URL(fileURLWithPath:CommandLine.arguments[1])
        let files=FileManager.default
        try files.createDirectory(at:root,withIntermediateDirectories:true)
        let suite="local.shadow.outfits."+UUID().uuidString
        let store=UserDefaults(suiteName:suite)!
        defer { store.removePersistentDomain(forName:suite) }
        let prefs=Preferences(store:store)
        let cast=["Mochi","Sunny","Miso","Shadow","Bruno","Pebble",
                  "Frankie","Latte","Koda","Atlas","Biscuit","Pepper"]
        let tiles:[PhotoScene]=[.cabin,.meadow,.coast,.moon]
        let angles=[-26.0,8.0,24.0,-14.0]
        let cell=448,high=336,pad=14
        let w=4*cell+5*pad, h=3*high+4*pad
        let screen=CGContext(data:nil,width:w,height:h,bitsPerComponent:8,bytesPerRow:0,
                             space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
        screen.setFillColor(CGColor(srgbRed:0.16,green:0.12,blue:0.18,alpha:1))
        screen.fill(CGRect(x:0,y:0,width:w,height:h))
        screen.interpolationQuality = .high
        precondition(Set(cast)==Set(prefs.downloads.supply.files().map(CatModel.name)))
        for (i,style) in HearthOutfit.all.enumerated() {
            try autoreleasepool {
                prefs.cat=cast[i]
                let template=prefs.cat
                let sample=style.look(for:prefs)
                let url=root.appendingPathComponent(style.id+".shadowpet")
                let profile=PetProfile(finish:sample.finish,accent:sample.accent)
                try PetFile(name:style.id,template:template,profile:profile).write(url)
                let file=try PetFile.read(url,starting:.cat)
                let restored=try file.draft()
                precondition(restored.profile.finish==sample.finish && restored.profile.accent==sample.accent)
                let model=CatModel(url:prefs.downloads.supply.file(template)!)!.wearing(restored.profile.finish)
                var shot=PhotoShot()
                shot.caption=style.id
                shot.choose(.clip(i%2==0 || i==5 ? .sit:.idle))
                shot.scene=tiles[(i+i/4)%4]
                shot.degrees=angles[i%4]
                let frame=PhotoLens().image(model,shot:shot)!
                let target=CGRect(x:pad+(i%4)*(cell+pad),y:pad+(2-i/4)*(high+pad),width:cell,height:high)
                screen.saveGState()
                screen.addPath(CGPath(roundedRect:target,cornerWidth:16,cornerHeight:16,transform:nil))
                screen.clip()
                screen.draw(frame,in:target)
                screen.restoreGState()
                print(template,style.id,"reopened")
            }
        }
        try PhotoLens.png(screen.makeImage()!)!.write(to:root.appendingPathComponent("Lookbook.png"))
    }
}

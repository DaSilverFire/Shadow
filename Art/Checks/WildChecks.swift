import AppKit
import ShadowCore
@testable import ShadowMac

@main @MainActor enum WildChecks {
    static func main() throws {
        NSApplication.shared.setActivationPolicy(.prohibited)
        let assets=URL(fileURLWithPath:CommandLine.arguments[1])
        let samples=URL(fileURLWithPath:CommandLine.arguments[2])
        let storeKey = "local.shadowcat.check051." + UUID().uuidString
        let store = UserDefaults(suiteName:storeKey)!
        defer { store.removePersistentDomain(forName:storeKey) }
        let prefs = Preferences(store:store)
        let dot = prefs.dotStyle
        let size=CGSize(width:720,height:540)
        let view=PointerDot(frame:CGRect(origin:.zero,size:size))
        let target=CGPoint(x:42.625,y:64.375)
        var total=0
        for theme in PointerTheme.allCases {
            prefs.pointerTheme=theme
            precondition(prefs.cursorChoice==3)
            let plain=DesktopRoute.choose(prefs,sleeping:false,identifier:"local.editor",detectedGame:false,customPointer:false)
            precondition(plain.reason == .active && plain.pointerMode(prefs) == 2)
            for (game,custom,sleep,video) in [(true,false,false,false),(false,false,false,true),(false,true,false,false),(false,false,true,false)] {
                let route=DesktopRoute.choose(prefs,sleeping:sleep,identifier:"local.test",detectedGame:game,customPointer:custom,avoidVideo:video)
                precondition(route.reason != .active && route.pointerMode(prefs)==0)
            }
            let roles:[CursorGlyph] = [.tip(theme,link:false),.tip(theme,link:true)] + CursorArrow.allCases.map(CursorGlyph.arrow) + CursorTool.allCases.filter{$0 != .link}.map(CursorGlyph.tool)
            for span in [8.0,10,14] {
                let style=theme.style(size:span)
                precondition(style.writing.kind.usesBeam)
                for scale in [1.0,2,3] {
                    for g in roles {
                        let image=g.image(style:style,scale:scale)
                        precondition(image.width==image.height && image.width>10)
                        if case .tip = g {
                            let data=image.dataProvider!.data!
                            let px=CFDataGetBytePtr(data)!
                            let h=image.width/2
                            precondition(px[h*image.bytesPerRow+h*4+3]>128)
                            for i in 0..<image.width {
                                precondition(px[i*image.bytesPerRow+3]==0 && px[(i+1)*image.bytesPerRow-1]==0)
                                precondition(px[i*4+3]==0 && px[(image.height-1)*image.bytesPerRow+i*4+3]==0)
                            }
                        }
                        view.show(at:target,away:1,style:style,mark:g)
                        let showing=view.layer!.sublayers!.filter{!$0.isHidden}
                        precondition(showing.count==1 && showing.first!.position==target)
                        total+=1
                    }
                }
                view.show(at:target,away:1,style:style,textCursor:.hover)
                precondition(view.layer!.sublayers!.contains{!$0.isHidden && $0.position==target})
                view.show(at:target,away:1,style:style,textCursor:.hidden)
                precondition(view.layer!.sublayers!.allSatisfy{$0.isHidden})
            }
            var mouse = TextMouse()
            precondition(mouse.sample(at:target,overText:true,count:81,buttons:0) == .hover)
            precondition(mouse.sample(at:target,overText:true,count:82,buttons:0) == .hidden)
            mouse.wake()
            precondition(mouse.sample(at:target,overText:true,count:82,buttons:0) == .hover)
            prefs.cursorChoice=1
            precondition(prefs.pointerTheme==nil && prefs.dotStyle==dot && prefs.pointerMode==1)
            prefs.cursorChoice=3
            precondition(prefs.pointerTheme==theme)
        }
        print("Six cursor themes,",total,"role / size / scale samples. Hotspots, text, game, suspension, video and cursor restoration passed.")
        let decoder=JSONDecoder(),encoder=JSONEncoder()
        for key in ["head","tail","pattern","pigment","fluff"] {
            for value in [-1,100_000_000] {
                let d = try encoder.encode([key:value])
                precondition((try? decoder.decode(GroomStyle.self,from:d))==nil)
            }
        }
        for n in ["Sprout","Campfire","Orbit"] {
            let file=try PetFile.read(samples.appendingPathComponent(n+".shadowpet"),starting:.cat)
            let template=assets.appendingPathComponent(file.template+".cat")
            let draft=try file.draft(files:[template])
            precondition(draft.profile.finish.groom != nil && draft.profile.finish.styling.fluff > 0)
            let original=draft.model.wearing(PetFinish())
            precondition(original.finish.groom == nil && draft.model.finish.groom == file.finish?.groom)
            let again = try decoder.decode(PetFile.self,from:encoder.encode(file))
            precondition(again.finish==draft.profile.finish)
            for body in [draft.model,original] {
                for clip in Clip.allCases {
                    let portrait=body.portrait(clip,phase:0.51,yaw:-0.7,size:100)
                    precondition(portrait.boneCount==48 && portrait.span.isFinite)
                }
            }
        }
        for name in ["Biscuit","Frankie","Koda","Pepper","Sunny","Bruno","Shadow","Ember"] {
            let pet=CatModel(url:assets.appendingPathComponent(name+".cat"))!
            let expected=pet.family == .dog ? SCVoiceBark : pet.family == .fox ? SCVoiceChuckle : SCVoicePurr
            for hz in [30,60,120] {
                let engine=sc_create(41)!
                defer { sc_destroy(engine) }
                sc_use_model(engine,pet.motionHandle);sc_cursor_mode(engine,2)
                var input=SCInput()
                input.scale=1;input.pointer=SCPoint(x:500,y:400)
                input.screen=SCDisplay(left:0,top:0,width:1100,height:800)
                var heard=0
                for frame in 1...hz*5 {
                    input.now=Double(frame)/Double(hz)
                    if frame==hz {sc_show(engine,1,SCPoint(x:460,y:315))}
                    if frame>hz {sc_pet(engine,sin(input.now*6.28),0.5,0)}
                    let output=sc_step(engine,sc_defaults(),input)
                    if frame>hz && output.cue != -1 {
                        precondition(output.cue==expected.rawValue)
                        heard+=1
                    }
                }
                precondition(pet.family == .dog ? heard==1:heard>0)
            }
        }
        print("Three editable designs round-tripped, 59 clips, 10 malformed fields rejected. Six dogs barked once per sustained petting gesture at 30, 60 and 120 Hz. Fox and cat calls stayed independent.")
    }
}

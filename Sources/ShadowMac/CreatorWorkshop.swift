import SwiftUI
import AppKit

/// Full-window editor. It works on a copy until Apply returns a finish to
/// PetStudio, where the user can still export it, save a copy or cancel.
struct CreatorWorkshop: View {
    @ObservedObject var doc: CreatorSession
    let name: String
    let scene: PlayScene
    let running: Bool
    let pointerSize: Double
    let close: (PetFinish?,Bool) -> Void
    @Environment(\.look) private var look
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var confirming = false
    @State private var showSmall = true
    @State private var playing = true
    @State private var action:Clip = .idle
    @State private var cycle=true
    @State private var turn=0.0

    var body:some View {
        GeometryReader { canvas in
            let tight = canvas.size.width < 835
            let gap:CGFloat=tight ? 12:18
            let width=min(452,max(319,canvas.size.width*0.428))
            let left=max(172,canvas.size.width-width-3*gap)
            let edge=max(120,min(left,canvas.size.height-170))
            VStack(spacing:0) {
                header(tight).frame(height:58)
                HStack(alignment:.center,spacing:gap) {
                    VStack(spacing:9) {
                        stage(edge)
                        controls(tight)
                        Text(hint).font(.round(12,.semibold)).foregroundStyle(look.soft)
                            .lineLimit(2).multilineTextAlignment(.center).minimumScaleFactor(0.8).frame(height:32)
                    }
                    .frame(width:left)
                    VStack(spacing:0) {
                        if doc.checkMotion { motion }
                        else { CreatorInspector(doc:doc) }
                    }.frame(width:width).frame(maxHeight:.infinity)
                    .background(look.card,in:RoundedRectangle(cornerRadius:24,style:.continuous))
                    .environment(\.look,look.onCard)
                }.padding(.horizontal,gap).padding(.bottom,gap)
            }.background(look.page)
        }
        .foregroundStyle(look.ink)
        .environment(\.colorScheme,look.dark ? .dark:.light)
        .onAppear { doc.render() }
        .onDisappear { doc.suspend() }
        .alert("Resume unfinished changes?",isPresented:Binding(get:{doc.pending != nil},set:{_ in})) {
            Button("Discard",role:.destructive){doc.restore(false)}
            Button("Resume"){doc.restore(true)}
        } message:{Text("An earlier draft for this pet is available on this Mac.")}
        .alert("Free this spot?",isPresented:Binding(get:{doc.slotConflict != nil},set:{_ in})) {
            Button("Keep current",role:.cancel){doc.slotConflict=nil}
            Button("Replace"){doc.resolveConflict()}
        } message:{Text("The existing item or Set piece here will come off. Other pieces stay in place.")}
        .alert("Discard these edits?",isPresented:$confirming) {
            Button("Keep editing",role:.cancel){}
            Button("Discard",role:.destructive){doc.close();close(nil,false)}
        }
    }
    private var hint:String {
        if doc.renderFailed {return "The preview could not be drawn. Undo the last change to try again."}
        if doc.mismatch {return "These markings belong to another body. Restore that body to paint them."}
        if doc.compare {return "Showing the original. Press Before again to return to the draft."}
        if doc.checkMotion {return "Choose a motion to check the fit. Turn the pet with the arrows."}
        if !doc.message.isEmpty {return doc.message}
        if doc.orbit {return "Drag left or right to turn. Select Turn again to edit."}
        if doc.reposition {return "Drag the canvas to move the camera. Select Move again to edit."}
        if doc.mode == .face && doc.grooming {return "Turn the pet to check both sides. Left and right follow the pet."}
        if doc.mode == .wear && doc.coloringPiece {return "Tap the accessory to place a mark. Drag to adjust, then choose New for another."}
        switch doc.mode {
        case .face:return doc.designingFace ? "Drag the pet to turn. Choose Try moves to see your face in motion." : "Drag a ring to shape the face. Drag elsewhere to turn."
        case .paint:return "Paint on the fur. Right-drag to turn, scroll to zoom and Shift-drag to pan."
        case .wear:return "Drag your piece into place. Right-drag to check the fit from the side."
        }
    }

    private func header(_ tight:Bool)->some View {
        HStack(spacing:tight ? 5:9) {
            if !tight { Text("Workshop").font(.round(18,.heavy)).lineLimit(1).minimumScaleFactor(0.8) }
            PetSegments(title:"Workshop",items:CreatorTool.allCases,
                        selection:Binding(get:{doc.mode},set:{doc.select($0)}),label:{$0.rawValue},height:31)
                .frame(maxWidth:tight ? 259:318)
            Spacer(minLength:2)
            Button{doc.undo()}label:{Image(systemName:"arrow.uturn.backward")}
                .press(.disc(32,size:13)).disabled(!doc.canUndo || doc.locked)
                .keyboardShortcut("z",modifiers:.command).help("Undo").accessibilityLabel("Undo")
            Button{doc.undo(true)}label:{Image(systemName:"arrow.uturn.forward")}
                .press(.disc(32,size:13)).disabled(!doc.canRedo || doc.locked)
                .keyboardShortcut("z",modifiers:[.shift,.command]).help("Redo").accessibilityLabel("Redo")
            Button {
                doc.compare.toggle();doc.checkMotion=false;doc.invalidate()
            } label:{Image(systemName:"rectangle.split.2x1")}
                .press(.disc(32,size:14,on:doc.compare)).help("Compare with the original").accessibilityLabel("Before")
            Menu {
                Button("Reset "+doc.resetTitle) {doc.reset()}
                    .disabled(doc.locked)
                Toggle("Cursor size preview",isOn:$showSmall)
                Button("Save a copy") {close(doc.finish,true)}.disabled(doc.mismatch)
            } label:{Image(systemName:"ellipsis.circle").font(.system(size:18))}
                .menuStyle(.borderlessButton).frame(width:36).accessibilityLabel("More options")
            Button("Cancel") {
                if doc.finish==doc.original {doc.close();close(nil,false)} else {confirming=true}
            }.press(Press(height:33,side:tight ? 9:14,size:13))
            Button("Apply") { close(doc.finish,false) }
                .press(Press(kind:.strong,height:33,side:tight ? 12:18,size:13))
                .disabled(doc.renderFailed || doc.mismatch)
                .accessibilityIdentifier("creator.apply")
        }.padding(.leading,83).padding(.trailing,14)
    }

    private func stage(_ side:CGFloat)->some View {
        ZStack {
            PetRoom(space:.fitting,look:look,scene:scene,center:CGPoint(x:side*0.5,y:side*0.79),scale:side/468)
                .equatable()
            if doc.checkMotion {
                StudioPreview(model:doc.current,clip:action,yaw:doc.angle+turn,speed:1,play:playing && running,workshop:true)
                    .task(id:cycle && playing && running && !reduced) {
                        guard cycle && playing && running && !reduced else {return}
                        let steps:[(Clip,Double)] = [(.idle,0),(.walk,-1.1),(.run,1.05),(.meow,0),
                            (.both,-0.38),(.purr,0.48),(.stretch,-0.9),(.sleep,-0.30)]
                        do {
                            while !Task.isCancelled {
                                for (clip,yaw) in steps {
                                    action=clip
                                    let from=turn
                                    for i in 1...16 {
                                        try await Task.sleep(for:.milliseconds(30))
                                        let t=Double(i)/16
                                        turn=from+(yaw-from)*t*t*(3-2*t)
                                    }
                                    try await Task.sleep(for:.seconds(min(3.6,max(1.15,clip.seconds-0.48))))
                                }
                            }
                        } catch { return }
                    }
            } else {
                if let img=doc.image {
                    Image(decorative:img,scale:2).resizable().interpolation(.high)
                }
                CreatorCanvas(session:doc)
            }
        }.frame(width:side,height:side)
        .clipShape(RoundedRectangle(cornerRadius:24,style:.continuous))
        .overlay(alignment:.topLeading) {
            Text(doc.compare ? "Before":name).font(.round(13,.heavy))
                .lineLimit(1).padding(.horizontal,13).frame(height:29)
                .background(look.card.opacity(0.94),in:Capsule()).padding(10).allowsHitTesting(false)
        }
        .overlay(alignment:.bottomTrailing) {
            if showSmall && !doc.checkMotion && side>=252 {
                let target=min(side*0.32,max(54,pointerSize))
                ZStack {
                    RoundedRectangle(cornerRadius:16).fill(look.card.opacity(0.91))
                    StudioPreview(model:doc.current,clip:.idle,yaw:doc.angle,speed:1,play:false)
                        .frame(width:target,height:target)
                }.frame(width:target,height:target)
                    .overlay(RoundedRectangle(cornerRadius:16).stroke(look.groove))
                    .padding(9).allowsHitTesting(false)
            }
        }
    }
    private func controls(_ tight:Bool)->some View {
        HStack(spacing:6) {
            Button { doc.angle -= .pi/4;doc.invalidate() }label:{Image(systemName:"arrow.counterclockwise")}
                .press(.disc(32,size:13)).help("Turn left").accessibilityLabel("Turn left")
            if !doc.checkMotion {
                Button {doc.orbit.toggle();doc.reposition=false} label:{Image(systemName:"rotate.3d")}
                    .press(.disc(32,size:15,on:doc.orbit)).accessibilityLabel("Turn").help("Turn")
                Button {doc.reposition.toggle();doc.orbit=false} label:{Image(systemName:"arrow.up.and.down.and.arrow.left.and.right")}
                    .press(.disc(32,size:13,on:doc.reposition)).accessibilityLabel("Move").help("Move")
            }
            Button {doc.angle += .pi/4;doc.invalidate()}label:{Image(systemName:"arrow.clockwise")}
                .press(.disc(32,size:13)).help("Turn right").accessibilityLabel("Turn right")
            if !doc.checkMotion {
                Menu {
                    ForEach(["Front","Left","Right","Back","Paws"],id:\.self) { view in
                        Button(view) {
                            doc.angle = view=="Left" ? -1.571 : view=="Right" ? 1.571 : view=="Back" ? .pi : 0
                            doc.zoom = view=="Paws" ? 1.84 : 1
                            doc.pan = view=="Paws" ? CGSize(width:0,height:-250) : .zero
                            doc.reposition=false;doc.orbit=false;doc.invalidate()
                        }
                    }
                    Divider()
                    Button("Zoom in"){doc.changeZoom(1.25)}
                    Button("Zoom out"){doc.changeZoom(0.8)}
                    Button("Fit"){doc.zoom=1;doc.pan = .zero; doc.invalidate()}
                }label:{Text("\(Int((doc.zoom*100).rounded()))%").font(.round(12,.bold))}
                    .menuStyle(.borderlessButton).frame(width:58).accessibilityLabel("Camera")
            }
            Button {
                doc.compare=false;doc.checkMotion.toggle()
                playing = !reduced; action = .idle; turn=0
                if doc.checkMotion && doc.designingFace && doc.cut == -1 && doc.track != -1 {
                    cycle=false
                    switch doc.track {
                    case -2: action = .idle
                    case -3: action = .purr
                    case -4: action = .meow
                    case -5: action = .sleep
                    default: action=Clip(rawValue:Int32(doc.track)) ?? .idle
                    }
                }
                doc.invalidate()
            }label:{
                if tight && !doc.checkMotion {Image(systemName:"play.circle.fill")}
                else {Label(doc.checkMotion ? "Edit":"Try moves",systemImage:doc.checkMotion ? "pencil":"play.fill")}
            }.press(Press(kind:doc.checkMotion ? .strong:.pale,height:32,side:10,size:12))
                .help("Check in motion").accessibilityIdentifier("creator.motion").accessibilityLabel("Check in motion")
        }
    }
    private var motion:some View {
        ScrollView {
        VStack(alignment:.leading,spacing:12) {
            Text("Check in motion").font(.round(21,.heavy))
            Text("Check the markings, face and accessories from different angles before you apply them.")
                .font(.round(14,.medium)).foregroundStyle(look.soft).fixedSize(horizontal:false,vertical:true)
            LazyVGrid(columns:Array(repeating:GridItem(.flexible()),count:2),spacing:9) {
                ForEach([Clip.idle,.walk,.run,.meow,.both,.purr,.stretch,.sleep]) { clip in
                    Button(doc.current.label(clip)) { cycle=false;action=clip;playing = !reduced }
                        .press(Press(kind:action==clip ? .strong:.pale,height:38,size:14,wide:true))
                }
            }
            Menu {
                ForEach(Clip.allCases) { clip in
                    Button(doc.current.label(clip)) {cycle=false;action=clip;playing = !reduced}
                }
            } label: {
                Text("Preview · "+doc.current.label(action)).lineLimit(1)
            }.accessibilityLabel("Preview any move")
            if !reduced {
                Toggle("Cycle through all moves",isOn:$cycle).toggleStyle(.switch)
                    .tint(look.strong).font(.round(13,.bold))
            }
            Button(playing ? "Pause":"Play"){playing.toggle()}.press(Press(height:36,size:14,wide:true))
            Spacer(minLength:0)
        }.padding(18)
        }
    }
}

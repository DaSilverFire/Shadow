import AppKit
import Metal
import ShadowCore

/// Location of the model relative to the lifted corner. Values are in
/// apparent pet sizes, with distance measured inward and up from that corner.
struct PaperCut {
    // The same overhang drives both passes and the finished actor.
    // x is height above the floor, y is the rolled underside's thickness.
    static let contact = """
        float2 canopy(float d,float w,float lift,float sink) {
            float pulled=smoothstep(.04,.38,w);
            float peak=.065+.287*pulled+.205*smoothstep(.12,.62,sink);
            // Give the haunch and trailing tail a travelling support.
            // The rim should meet the tip before the rear opening closes.
            float tuck=smoothstep(.134,.384,sink)*(1.-smoothstep(.482,.748,sink));
            float span=min(2.26,1.05*w+lift*(.19+.59*pulled+.27*tuck)-.31*smoothstep(.46,.89,sink));
            float t=saturate((d-peak)/max(.002,span-peak));
            float left=saturate((peak-d)/max(.01,peak));
            float crest=(1.-.118*left*left)*(1.-t*t*(3.-2.*t));
            float lip=lift*crest*(.952-.207*smoothstep(.18,.99,lift)-.310*smoothstep(.062,.56,sink));
            float support=(d-.957)/.412;
            lip+=.249*lift*tuck*exp2(-support*support)*(1.-smoothstep(.63,1.,t));
            float roll=lift*(.084+.095*left+.038*(1.-t))*(1.-t*t);
            return float2(lip,roll);
        }
        // The near side is initially behind the reaching pet. The head
        // can pass in front of the rim until it has dipped under it.
        float shelter(float d,float sink) {
            float depth=.30+.225*smoothstep(.0,.095,sink)+.966*smoothstep(.119,.788,sink);
            return smoothstep(.0005,.018,sink)*(1.-smoothstep(depth-.08,depth+.08,d));
        }
        """
    var origin: SIMD4<Float>
    let edge: SIMD4<Float>
    init(_ f: SCRoamFrame, _ pose: SCRoamPaper) {
        let side = f.direction < 0 ? -1.0 : 1.0
        origin = SIMD4(Float(0.94 - side * pose.dx), Float(0.38 - pose.dy), Float(f.size), Float(side))
        edge = SIMD4(Float(pose.pinch), Float(pose.curl), Float(f.sink), f.activity == SCRoamEmerge ? 1 : 0)
    }
    func uniforms(scale: Double) -> (SIMD4<Float>, SIMD4<Float>) {
        var scaled = origin
        scaled.z *= Float(scale)
        return (scaled, edge)
    }
}

/// Keep the geometry and the animation guide alive for as long as the
/// reduced surface uses their bones. Only the current pet is retained.
final class PaperImprint {
    private(set) var model: CatModel?
    private var surface: OpaquePointer?
    private(set) var pixels = [UInt8](repeating: 0, count: 192 * 160)
    var width: Int { pixels.count == 384 * 320 ? 384 : 192 }
    var height: Int { width * 5 / 6 }

    deinit { sc_paper_mesh_free(surface) }

    func prepare(_ pet: CatModel?) {
        guard model !== pet else { return }
        sc_paper_mesh_free(surface)
        surface = nil
        model = pet
        if let pet, pet.imported == nil {
            surface = sc_paper_mesh_make(pet.handle, pet.motionHandle)
        }
        resize(surface == nil ? 192 : 384)
    }

    private func resize(_ row: Int) {
        if row != width { pixels = [UInt8](repeating: 0, count: row * row * 5 / 6) }
    }

    func sample(_ frame: SCRoamFrame, family: PetSpecies, tall: Bool, links: Int) -> Bool {
        if let surface {
            resize(384)
            let ok = pixels.withUnsafeMutableBufferPointer {
                sc_paper_mesh_draw(surface, frame, $0.baseAddress, Int32($0.count))
            }
            if ok == 1 { return true }
        }
        guard let code = PetSpecies.allCases.firstIndex(of: family) else { return false }
        resize(192)
        return pixels.withUnsafeMutableBufferPointer {
            sc_paper_relief(frame, Int32(code), tall ? 1 : 0, Int32(clamping: links),
                            $0.baseAddress, Int32($0.count)) == 1
        }
    }
}

/// A small, transparent patch of moving light. The desktop itself is never
/// read. The back pass shows the outline under the wallpaper. A separate
/// front pass turns the raised edge over the entering or emerging pet.
final class RaisedPaper {
    private static let relief: MTLRenderPipelineState? = {
        guard let device = CatRenderer.shared?.device else { return nil }
        do {
            let library = try device.makeLibrary(source: source, options: nil)
            let spec = MTLRenderPipelineDescriptor()
            spec.vertexFunction = library.makeFunction(name: "sheet")
            spec.fragmentFunction = library.makeFunction(name: "paperLight")
            spec.colorAttachments[0].pixelFormat = .bgra8Unorm
            return try device.makeRenderPipelineState(descriptor: spec)
        } catch {
            #if DEBUG
                print("Unable to light the paper", error)
            #endif
            return nil
        }
    }()

    static func prepare() {
        DispatchQueue.global(qos: .utility).async { _ = relief }
    }

    /// Canvas sizes follow only the pet and the display density. Reuse
    /// the pet renderer and keep one GPU job at most in flight.
    private final class Plane {
        let page = CALayer()
        private var pool = [CatRenderer.Canvas]()
        private var next = 0
        init(_ host: ToyLayer) {
            page.isHidden = true
            page.anchorPoint = .zero
            page.contentsGravity = .bottomLeft
            page.actions = [
                "position": NSNull(), "bounds": NSNull(), "contents": NSNull(), "hidden": NSNull(),
            ]
            host.layer?.insertSublayer(page, at: 0)
        }
        func surface(_ studio: CatRenderer, width: Int, height: Int) -> CatRenderer.Canvas? {
            if let first = pool.first, first.wide != width || first.high != height { pool.removeAll() }
            if pool.count < 3 {
                guard let fresh = studio.canvas(wide: width, high: height) else { return nil }
                pool.append(fresh)
                return fresh
            }
            next = (next + 1) % pool.count
            if (page.contents as AnyObject?) === pool[next].surface { next = (next + 1) % pool.count }
            return pool[next]
        }
        func show(_ canvas: CatRenderer.Canvas?, at origin: CGPoint, scale: Double) {
            guard let canvas else {
                page.isHidden = true
                return
            }
            page.bounds = CGRect(
                x: 0, y: 0, width: Double(canvas.wide) / scale, height: Double(canvas.high) / scale)
            page.position = origin
            page.contentsScale = scale
            page.contents = canvas.surface
            page.isHidden = false
        }
        func clear() {
            page.isHidden = true
            page.contents = nil
            pool.removeAll()
        }
    }

    private let shadow: Plane
    private let curl: Plane
    private var generation: UInt64 = 0
    private(set) var drawing = false
    private var active = false
    init(back: ToyLayer, front: ToyLayer) {
        shadow = Plane(back)
        curl = Plane(front)
    }

    func clear() {
        guard active else { return }
        generation &+= 1
        active = false
        impression.prepare(nil)
        shadow.clear()
        curl.clear()
    }

    // A single bounded patch is shared by both passes. The live renderer
    // has at most one outstanding submission. Only replace the texture after
    // that submission completes, including across a cancelled gesture.
    private var reliefMap: MTLTexture?
    private let impression = PaperImprint()
    private func shape(
        _ device: MTLDevice, frame: SCRoamFrame, family: PetSpecies,
        tall: Bool, links: Int, visible: Bool, model: CatModel?
    ) -> MTLTexture? {
        impression.prepare(model)
        if visible && !impression.sample(frame, family: family, tall: tall, links: links) { return nil }
        let width = impression.width, height = impression.height
        if reliefMap?.width != width {
            let format = MTLTextureDescriptor.texture2DDescriptor(
                pixelFormat: .r8Unorm, width: width, height: height, mipmapped: false)
            format.usage = .shaderRead
            format.storageMode = device.hasUnifiedMemory ? .shared : .managed
            reliefMap = device.makeTexture(descriptor: format)
        }
        guard let map = reliefMap else { return nil }
        if visible {
            impression.pixels.withUnsafeBytes {
                map.replace(region: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0,
                            withBytes: $0.baseAddress!, bytesPerRow: width)
            }
        }
        return map
    }

    func draw(
        _ f: SCRoamFrame, family: PetSpecies, longEars: Bool, at root: CGPoint, scale: Double,
        covers: [SCDisplay]?, live: Bool, links: Int = 12, model: CatModel? = nil
    ) -> Bool {
        guard let studio = CatRenderer.shared, let material = Self.relief, f.size.isFinite,
            f.size > 0, f.size <= 512, scale.isFinite
        else { return false }
        if drawing { return true }
        let k = min(2, max(1, scale))
        let px = f.size * k
        let open = f.fold > 0.001
        // A rolled tip can project beyond the pet's tile. Leave enough
        // space on both sides for the soft end of its diagonal shadow.
        let width = Int(ceil(px * (open ? 1.65 : 1.25))) * 2
        let height = Int(ceil(px * (open ? 2.62 : 2.42)))
        let top = ceil(px * (open ? 1.66 : 1.46))
        let position = CGPoint(x: root.x - Double(width) / (2 * k), y: root.y - (Double(height) - top) / k)
        let side = f.direction < 0 ? -1.0 : 1.0
        let motion = sc_roam_paper(f)
        let amount = f.activity == SCRoamUnder && covers != nil ? 1 : f.ripple
        var stance = f
        stance.direction = motion.heading
        guard let map = shape(
            studio.device, frame: stance, family: family, tall: longEars,
            links: links, visible: amount > 0, model: model)
        else { return false }
        var data = [
            SIMD4<Float>(
                Float(width) / 2, Float(top), Float(px), Float(f.age.truncatingRemainder(dividingBy: 4096))),
            SIMD4<Float>(map.width == 384 ? 1 : 0, Float(amount), Float(f.sink), f.activity == SCRoamEmerge ? 1 : 0),
            SIMD4<Float>(repeating: 0),
            SIMD4<Float>(Float(motion.curl), Float(side), 0, 0),
            SIMD4<Float>(Float(motion.pressureX), Float(motion.pressureY), Float(motion.pinch), 0),
        ]
        if let covers {
            for box in covers where data.count < 69 {
                let x = (box.left - f.anchor.x) / f.size
                let y = (box.top - f.anchor.y) / f.size
                let right = x + box.width / f.size
                let bottom = y + box.height / f.size
                guard x <= 1.65, right >= -1.65, y <= 0.96, bottom >= -1.66 else { continue }
                data.append(SIMD4(Float(x), Float(y), Float(right), Float(bottom)))
            }
            data[3].w = Float(data.count - 5)
        }
        guard let behind = shadow.surface(studio, width: width, height: height),
            let buffer = studio.queue.makeCommandBuffer()
        else { return false }
        func paint(_ target: CatRenderer.Canvas) -> Bool {
            let plan = MTLRenderPassDescriptor()
            plan.colorAttachments[0].texture = target.texture
            plan.colorAttachments[0].loadAction = .dontCare
            plan.colorAttachments[0].storeAction = .store
            guard let pass = buffer.makeRenderCommandEncoder(descriptor: plan) else { return false }
            pass.setRenderPipelineState(material)
            pass.setFragmentTexture(map, index: 0)
            data.withUnsafeBytes { pass.setFragmentBytes($0.baseAddress!, length: $0.count, index: 0) }
            pass.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 3)
            pass.endEncoding()
            if !studio.device.hasUnifiedMemory, let sync = buffer.makeBlitCommandEncoder() {
                sync.synchronize(resource: target.texture)
                sync.endEncoding()
            }
            return true
        }
        guard paint(behind) else { return false }
        var front: CatRenderer.Canvas?
        if f.fold > 0.001 {
            data[3].z = 1
            guard let sheet = curl.surface(studio, width: width, height: height), paint(sheet) else {
                return false
            }
            front = sheet
        }
        active = true
        if !live {
            buffer.commit()
            buffer.waitUntilCompleted()
            guard buffer.status == .completed else { return false }
            shadow.show(behind, at: position, scale: k)
            curl.show(front, at: position, scale: k)
        } else {
            drawing = true
            let ticket = generation
            let forward = front
            buffer.addCompletedHandler { [weak self] done in
                let ok = done.status == .completed
                DispatchQueue.main.async { [weak self] in
                    guard let self else { return }
                    self.drawing = false
                    guard self.generation == ticket, self.active else { return }
                    CATransaction.begin()
                    CATransaction.setDisableActions(true)
                    defer { CATransaction.commit() }
                    guard ok else {
                        self.clear()
                        return
                    }
                    self.shadow.show(behind, at: position, scale: k)
                    self.curl.show(forward, at: position, scale: k)
                }
            }
            buffer.commit()
        }
        return true
    }

    // Metal equivalent of the Windows PaperLight shader in this project.
    private static let source = """
        #include <metal_stdlib>
        using namespace metal;

        vertex float4 sheet(uint i [[vertex_id]]) {
            const float2 v[3] = {float2(-1,-1),float2(3,-1),float2(-1,3)};
            return float4(v[i], 0, 1);
        }
        float relief(texture2d<float> field, float2 point) {
            constexpr sampler fetch(coord::normalized, address::clamp_to_edge, filter::linear);
            return field.sample(fetch,(point+float2(1.2,1.2))/float2(2.4,2.),level(0.)).r;
        }
        \(PaperCut.contact)
        float bell(float t) { return exp2(-t*t); }
        fragment float4 paperLight(float4 pos [[position]],
                                   constant float4* values [[buffer(0)]],
                                   texture2d<float> field [[texture(0)]]) {
            const float4 center=values[0], travel=values[1], edge=values[3], bend=values[4];
            float2 p=(pos.xy-center.xy)/center.z;
            for(int i=0;i<(int)edge.w;++i) {
                float4 b=values[5+i];
                if(p.x>=b.x && p.x<b.z && p.y>=b.y && p.y<b.w)return float4(0.);
            }

            // Measure a real corner from both boundaries of the display.
            // The upper face of the curl is in front. The dark space which
            // opens underneath is on the far side of the pet.
            float lift=edge.x, px=center.z, w=bend.z;
            float d=.94-p.x*edge.y, v=.38-p.y;
            // A folded corner, pinned to the two desktop edges. The
            // narrow corner follows the wrist. Its free edge rolls toward
            // the bottom as the animal slips under the sheet.
            // The returning ears push up the high point first.
            lift*=1.+travel.w*.39*smoothstep(.08,.36,travel.z);
            float t=saturate(d/max(.001,w));
            float s=saturate(d/max(.001,1.24*w));
            float lip=lift*(1.-s)*(1.17-.24*s);
            float top=lift*min(1.17-.17*t+.17*t*(1.-t), (1.-s)*5.166667);
            float aa=max(.006,.93/px);
            // Measure both sloping sides along their own normals. A
            // vertical offset makes the shadow snap at the sharp tip.
            float m=.24*w/max(.001,lift);
            float right=(1.24*w-d-m*v)*rsqrt(1.+m*m);
            float left=lift*(1.17-.17*t*t)-v;
            float margin=min(min(d,right),min(v-lip,left));
            float4 outColor=float4(0.), flap=float4(0.);
            bool entry=travel.w<.5;
            float2 roof=canopy(d,w,lift,travel.z);
            if(entry && lift>.001 && d>=0. && v>=0.) {
                // The sheet rolls back over itself, leaving a broad,
                // shallow arch. A narrow warm bounce lights the underside.
                float delta=v-roof.x, thick=roof.y;
                float shape=min(delta,thick-delta);
                float ratio=saturate(delta/max(.001,thick));
                float facing=smoothstep(0.,.40,ratio);
                float3 base=mix(float3(.313,.242,.263),float3(.973,.916,.824),facing);
                base+=float3(.079,.112,.109)*bell(4.4*(ratio-.64));
                base-=float3(.206,.179,.151)*smoothstep(.72,1.,ratio);
                float rim=bell((delta-aa)*.64*px);
                base+=float3(.45,.35,.29)*rim;
                float ink=smoothstep(-aa,aa,shape)*smoothstep(.0,1.7,thick*px)*smoothstep(0.,.046,roof.x);
                flap=float4(saturate(base)*ink,ink);
            } else if(!entry && lift>.001 && margin > -aa && d>=0.) {
                float r=saturate((v-lip)/max(top-lip,.001));
                // A matte reverse, a narrow rolled edge and a small line
                // where the paper is tight against the animal.
                float tint=.56*smoothstep(.0,.86,r)+.32*t+.12*s;
                float3 ivory=mix(float3(.633,.58,.583),float3(1.,.971,.867),tint);
                ivory+=.098*bell((r-.49)*3.6)-.081*bell((r-.025)*7.);
                float rimLight=bell((v-lip)*px*.79);
                float3 col=mix(ivory,float3(1.,.985,.911),.94*rimLight);
                float a=smoothstep(-aa,aa,margin)*saturate(lift*px*.46);
                flap=float4(saturate(col)*a,a);
            }
            if(edge.z>.5) return entry ? flap*shelter(d,travel.z) : flap;
            // Travel in local pet units. Derive the slope in that same
            // space on every display, independent of backing scale.
            if(travel.y>0.) {
                float2 u=p-bend.xy;
                if(abs(u.x)<1.2 && u.y>=-1.20 && u.y<.80) {
                    // A pressed surface has a broad quiet middle and a
                    // much tighter rim at the ear, toe and tail contacts.
                    float sampleWidth=travel.x>.5 ? .00625 : .0125;
                    float2 dx=float2(sampleWidth,0.), dy=dx.yx;
                    float level=relief(field,u);
                    float l=relief(field,u-dx), r=relief(field,u+dx);
                    float a=relief(field,u-dy), b=relief(field,u+dy);
                    float2 slope=float2(r-l,b-a)*(travel.x>.5 ? 7.25 : 6.6);
                    float3 n=normalize(float3(-slope,1.));
                    float light=dot(n,float3(-.525,-.749,.406))-.406;
                    float silk=pow(saturate(dot(n,float3(-.308,-.431,.848))),13.);
                    float ridge=saturate(1.63*length(slope));
                    float edgeBand=1.-smoothstep(.24,.68,level);
                    float shine=saturate(.86*max(0.,light)+.12*max(0.,silk-.121)
                                         +.039*level+.088*ridge*edgeBand);
                    float contact=relief(field,u-float2(.024,.038));
                    float wide=relief(field,u-float2(.043,.074));
                    float ring=relief(field,u+float2(.024,0.))+relief(field,u-float2(.024,0.))
                              +relief(field,u+float2(0.,.024))+relief(field,u-float2(0.,.024));
                    float crease=saturate(.25*ring-level);
                    float shade=saturate(.54*max(0.,-light)+.35*max(0.,contact-level)
                                 +.17*max(0.,wide-level)+.85*crease);
                    float3 color=float3(.049,.05,.106)*shade;
                    outColor=float4(mix(color,float3(.998,.982,.919),shine),mix(shade,1.,shine))*travel.y;
                }
            }

            if(entry && lift>.001 && d>=0. && v>=0.) {
                float height=roof.x, delta=height-v;
                float amount=smoothstep(.0,.089,height);
                float open=smoothstep(-aa,aa,delta)*smoothstep(.0,1.7,height*px);
                float floorGlow=saturate(delta/max(.01,height));
                float3 pocket=mix(float3(.074,.053,.089),float3(.53,.394,.403),floorGlow*(1.28-.28*floorGlow));
                float ground=(.271+.13*smoothstep(.092,.50,travel.z))*(1.-smoothstep(.47,.84,travel.z));
                float underfoot=bell((d-.59)*2.08)*bell((v-ground)/.082);
                float gathered=bell((v-ground)/.168)*bell((d-.46)*1.55);
                pocket*=1.-(.305*underfoot+.28*gathered)*smoothstep(.17,.71,lift);
                pocket+=float3(.094,.067,.032)*bell((d-.83)*2.3)*floorGlow;
                pocket*=1.-.40*bell(delta/.064);
                float cast=bell(max(0.,-delta-roof.y)/(.019+.128*lift));
                outColor=mix(outColor,float4(.036,.030,.081,1.),.46*cast*amount);
                outColor=mix(outColor,float4(pocket,1.),open*.989);
            } else if(!entry && lift>.001 && d>=0. && v>=0.) {
                // The free corner lifts from the bottom, leaving a tapering
                // dark pocket. A narrow cast shadow travels along the roll.
                float gap=min(1.24*w-d,lip-v);
                float open=smoothstep(-aa,aa,gap)*saturate(lift*px*.38);
                float fold=saturate(v/max(.001,lip));
                float3 pocket=mix(float3(.244,.22,.293),float3(.066,.048,.105),fold);
                pocket*=.76+.24*smoothstep(.0,.15,d);
                float contact=bell((v-lip)/(.016+.063*lift))*smoothstep(.0,.18,w+.08-d);
                pocket*=1.-.57*contact;
                float shadow=bell(max(0.,-margin)/(.015+.092*lift))*.43*saturate(4.*lift);
                outColor=mix(outColor,float4(.046,.031,.068,1.),shadow);
                outColor=mix(outColor,float4(pocket,1.),open*.97);
            }
            return flap+outColor*(1.-flap.a);
        }
        """
}

import AppKit
import Metal
import ShadowCore
import simd

/// The first and last few tenths of the chase share one continuous outline.
/// A droplet draws out a thin neck, breaks free, then unfolds into a runner.
/// The same surface works in reverse when a launch finishes early.
final class LoadingLiquid {
    static let width = 1.28
    private static let pipeline: MTLRenderPipelineState? = {
        guard let device = CatRenderer.shared?.device else { return nil }
        do {
            let lib = try device.makeLibrary(source: source, options: nil)
            let spec = MTLRenderPipelineDescriptor()
            spec.vertexFunction = lib.makeFunction(name: "cover")
            spec.fragmentFunction = lib.makeFunction(name: "separate")
            spec.colorAttachments[0].pixelFormat = .bgra8Unorm
            return try device.makeRenderPipelineState(descriptor: spec)
        } catch {
            #if DEBUG
                print("Unable to draw the loading transition", error)
            #endif
            return nil
        }
    }()

    static func warmUp() {
        DispatchQueue.global(qos: .utility).async { _ = pipeline }
    }

    private let artist: CatRenderer
    private let model: CatModel
    private let size: Int
    private let ink: SIMD3<Float>
    private let material: MTLRenderPipelineState
    private var center: CatRenderer.Canvas?
    private var surfaces: [CatRenderer.Canvas] = []
    private var next = 0

    init?(model: CatModel, pixels: Int) {
        guard let renderer = CatRenderer.shared, let pass = Self.pipeline else { return nil }
        artist = renderer
        material = pass
        self.model = model
        size = min(608, max(96, pixels * 3))
        if let imported = model.imported {
            // A few dozen coat samples, once. Textured models commonly have a
            // plain white tint. Give those a cool reflection in the highlights.
            var sum = SIMD3<Float>.zero
            var count: Float = 0
            for n in stride(
                from: 0, to: imported.vertices.count,
                by: max(1, imported.vertices.count / 96))
            {
                let dye = imported.vertices[n].uv
                let rg = UInt32(dye.0)
                sum += SIMD3(Float(rg >> 8), Float(rg & 255), dye.1) / 255
                count += 1
            }
            ink = sum / max(1, count)
        } else {
            ink = PetFinish.rgb(model.appearance.coat ?? model.design?.coat ?? sc_model_ink(model.handle))
        }
    }

    func draw(
        _ chase: LoadingChase, portrait: SCPortrait, outline: Bool,
        runner: (Int) -> CatRenderer.Canvas?
    ) -> CatRenderer.Canvas? {
        guard LoadingChase.count == 5 else { return nil }
        let main = chase.mainOpacity
        let tile = Double(size) / Self.width
        // During the final pull the center is already a tiny drop. Continue
        // deforming the last pose without skinning another whole model.
        if main > 0.001 && (center == nil || chase.spread < 0.49) {
            if center == nil { center = artist.canvas(wide: size, high: size) }
            let mid = Double(size) / 2
            let root = CGPoint(x: mid, y: mid + 0.225 * tile)
            guard let center,
                artist.draw(
                    model, portrait, on: center, root: root,
                    pixels: tile / (portrait.span * 4.76), outline: outline)
            else { return nil }
        }
        let press = chase.squash
        let sx = chase.mainScale * (1 + press)
        let sy = chase.mainScale * (1 - press)
        var data: [SIMD4<Float>] = [
            SIMD4(Float(chase.extensionAmount), Float(main), Float(sx), Float(sy)),
            SIMD4(ink, Float(1 / tile)),
        ]
        var poses: [CatRenderer.Canvas] = []
        for i in 0..<LoadingChase.count {
            let r = chase.runner(i)
            // Stage a few stride frames before they appear. Delay allocating
            // the rest until needed, especially when a short wait reverses.
            guard let pose = runner(r.pull < 0.275 ? 0 : r.frame) else { return nil }
            poses.append(pose)
            data.append(SIMD4(Float(r.x), Float(r.y), Float(cos(r.rotation)), Float(sin(r.rotation))))
            data.append(SIMD4(Float(r.pull), Float(r.scale), Float(r.opacity), Float(i) / 5))
        }
        if surfaces.count < 3 {
            guard let fresh = artist.canvas(wide: size, high: size) else { return nil }
            surfaces.append(fresh)
        }
        let target = surfaces[next]
        next = (next + 1) % 3
        let desc = MTLRenderPassDescriptor()
        desc.colorAttachments[0].texture = target.texture
        desc.colorAttachments[0].loadAction = .dontCare
        desc.colorAttachments[0].storeAction = .store
        guard let commands = artist.queue.makeCommandBuffer(),
            let pass = commands.makeRenderCommandEncoder(descriptor: desc)
        else { return nil }
        pass.setRenderPipelineState(material)
        pass.setFragmentTexture((center ?? poses[0]).texture, index: 0)
        for i in poses.indices { pass.setFragmentTexture(poses[i].texture, index: i + 1) }
        data.withUnsafeBytes { pass.setFragmentBytes($0.baseAddress!, length: $0.count, index: 0) }
        pass.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 3)
        pass.endEncoding()
        if !artist.device.hasUnifiedMemory, let sync = commands.makeBlitCommandEncoder() {
            sync.synchronize(resource: target.texture)
            sync.endEncoding()
        }
        commands.commit()
        commands.waitUntilCompleted()
        return commands.status == .completed ? target : nil
    }

    private static let source = """
        #include <metal_stdlib>
        using namespace metal;
        struct Point { float4 pos [[position]]; float2 xy; };
        vertex Point cover(uint i [[vertex_id]]) {
            const float2 v[3] = {float2(-1,-1),float2(3,-1),float2(-1,3)};
            return {float4(v[i],0.,1.),v[i]*.64};
        }
        // All distances are in pet tiles, with up positive.
        float unionSoft(float a, float b, float k) {
            float h = saturate(.5 + .5*(b-a)/k);
            return mix(b,a,h) - k*h*(1.-h);
        }
        float drop(float2 p,float2 axes) {
            return (length(p / max(axes,.0001))-1.)*min(axes.x,axes.y);
        }
        float4 over(float4 fore, float4 back) { return fore+back*(1.-fore.a); }

        // The width decreases as the neck gets longer. Two rounded ends
        // recoil toward their respective drops at the moment of separation.
        float throat(float2 p,float distance,float a,float b,float pinch,float breakUp,float bend) {
            const float u=saturate(p.y/max(.001,distance));
            const float low=.49*(1.-breakUp);
            const float high=.49+.51*breakUp;
            float d=1.;
            for (int side=0;side<2;side++) {
                float t=side==0 ? min(u,low):max(u,high);
                float v=side==0 ? t/max(.001,low):(1.-t)/max(.001,1.-high);
                float flared=(1.-v)*(1.-v);
                float w=mix(pinch,side==0 ? a:b,flared);
                float2 center=float2(-bend*t*(1.-t)*4.,distance*t);
                d=min(d,length(p-center)-w);
            }
            return d;
        }

        fragment float4 separate(Point in [[stage_in]],constant float4 *d [[buffer(0)]],
                                 texture2d<float> pet [[texture(0)]],
                                 array<texture2d<float>,5> run [[texture(1)]]) {
            constexpr sampler sampleAt(coord::normalized, address::clamp_to_zero, filter::linear);
            const float2 q=in.xy;
            const float spread=d[0].x;
            const float aa=max(.0013,d[1].w*.66);
            const float3 color=d[1].rgb;
            // The last runner carries the remaining hub. When returning, it
            // brings the first drop back to the middle to collect the others.
            const float tug=smoothstep(.544,.805,spread);
            const float2 hub=d[10].xy*tug;
            float4 original=0, buds=0;
            float2 stretch=0;
            float2 outward=(q-hub)/max(.032,length(q-hub));
            const float swell=smoothstep(.158,.329,spread);
            const float drawIn=1.-smoothstep(.39,.863,spread);
            const float core=.115*swell*drawIn;
            float field=length(q-hub)-core+.019*(1.-smoothstep(.001,.022,core));
            float light=0;
            for (uint i=0; i<5; i++) {
                float4 pose=d[2+i*2];
                float4 state=d[3+i*2];
                const float t=state.x;
                float2 axis=float2(-pose.w,pose.z);
                float2 along=pose.zw;
                const float2 delta=pose.xy-hub;
                float r=length(delta);
                float2 normalDir= r>.0001 ? delta/r:axis;
                float2 sideDir=float2(normalDir.y,-normalDir.x);
                float2 local=float2(dot(q-hub,sideDir),dot(q-hub,normalDir));
                float2 p=float2(dot(q-pose.xy,along),dot(q-pose.xy,axis));
                float part=smoothstep(.156,.357,t)*(1.-smoothstep(.45,.695,t));
                float detach=.468+.153*state.w;
                float release=smoothstep(detach,detach+.129,t);
                float snap=smoothstep(.312,detach,t)*(1.-smoothstep(detach,detach+.18,t));
                if(part>.001) {
                    float tension=smoothstep(.18,.345,t)*(1.-smoothstep(.35,.562,t));
                    float alignment=max(0.,dot(outward,axis));
                    alignment*=alignment;
                    alignment*=alignment;
                    stretch+=axis*(alignment*alignment*alignment)*tension;
                    float rad=part*(.061+.011*snap);
                    float2 oval=float2(rad*(1.-.09*snap),rad*(.91+.18*snap));
                    float pearl=drop(p,oval);
                    float minWidth=.008+.032*(1.-smoothstep(.32,detach+.022,t));
                    float tube=throat(local,r,.66*core,.79*rad,minWidth*(1.-.86*release),
                                      release,.045*smoothstep(.17,.58,t));
                    if (release>.001) tube+=.019*smoothstep(.48,1.,release);
                    float joined=unionSoft(pearl,tube,.018*part+.001);
                    field=unionSoft(field,joined,.021*part+.001);
                    // A highlight travels out the last of the strand.
                    float2 rel=q-pose.xy+float2(.021,-.029)*part;
                    float glint=drop(rel,float2(.016,.007)*part);
                    light=max(light,part*(1.-smoothstep(-aa,aa,glint)));
                    if(release>.02 && release<.96 && i!=4) {
                        float u=release;
                        float2 at=float2(-.051*(1.-u),r*(.43+.57*u));
                        float bead=length(local-at)-.015*sin(3.141593*u);
                        field=unionSoft(field,bead,.009);
                    }
                }
                if(state.z>.001) {
                    // The paws appear through the surface, stretch outwards
                    // and spring back to their actual stride after separation.
                    float bounce=sin(3.141593*smoothstep(detach+.028,detach+.27,t));
                    float2 dims=state.y*float2(1.-.20*snap+.091*bounce,
                                                1.+.25*snap-.089*bounce);
                    float2 uv=.5+p*float2(1.,-1.)/dims;
                    float reveal=smoothstep(.281,.594,t);
                    if (all(uv>=0.) && all(uv<=1.)) {
                        float4 sample=run[i].sample(sampleAt,uv);
                        float mask=1.-smoothstep(.32*reveal,.32*reveal+.025,length(p));
                        buds=over(sample*(state.z*mask),buds);
                    }
                }
            }
            float2 slope=float2(dfdx(field),-dfdy(field));
            float2 normal=normalize(slope+float2(.000001,.000002));
            float shine=max(0.,dot(normal,float2(-.53,.848)));
            float value=dot(color,float3(.2126,.7152,.0722));
            float3 edge=mix(float3(1,.982,.931),color*.28+float3(.12,.068,.14),
                            smoothstep(.235,.478,value));
            float inset=smoothstep(-.049,-.008,field);
            float gloss=powr(shine,5.)*inset;
            float3 sky=float3(.69,.79,1.);
            float3 body=mix(color*.89,sky,.015+.063*inset+.19*gloss);
            body=mix(body,float3(1.,.993,.944),light*.58+gloss*.255);
            float rim=smoothstep(-aa,aa,field);
            float coverage=(1.-smoothstep(.006-aa,.006+aa,field)) *
                            smoothstep(.119,.204,spread)*(1.-smoothstep(.753,.845,spread));
            float4 fluid=float4(mix(body,edge,.88*rim),1.)*coverage;
            // Blend away the inner seam while a paw still touches the slime.
            float wet=1.-smoothstep(-.014,.008,field);
            buds*=1.-wet*(1.-smoothstep(.77,.987,buds.a));
            if (d[0].y>.001) {
                // Tug only the outside of the body toward each bud. Restrict
                // the pull near the face, where the eyes should stay together.
                float dist=length(q-hub);
                float2 point=q-hub-stretch*(.021*smoothstep(.040,.175,dist));
                float2 uv=.5+point*float2(1.,-1.)/(1.28*d[0].zw);
                float4 coat=pet.sample(sampleAt,uv);
                coat*=1.-wet*(1.-smoothstep(.77,.987,coat.a));
                original=coat*d[0].y;
            }
            return over(original,over(buds,fluid));
        }
        """
}

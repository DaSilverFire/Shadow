import AppKit
import Metal
import ShadowCore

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
        shadow.clear()
        curl.clear()
    }

    static func features(_ family: PetSpecies, longEars: Bool) -> SIMD4<Float> {
        // Ear height, ear width, muzzle length and tail fullness. Use the
        // same values in the Windows wallpaper cutout.
        switch family {
        case .cat: return SIMD4(0.193, 0.093, 0, 1)
        case .dog: return SIMD4(0.105, 0.139, 0.07, 1)
        case .rabbit: return SIMD4(longEars ? 0.353 : 0.192, 0.10, 0, 0.35)
        case .fox: return SIMD4(longEars ? 0.31 : 0.225, 0.093, 0.075, 1.36)
        case .redPanda, .raccoon: return SIMD4(0.155, 0.122, 0, 1.37)
        case .squirrel: return SIMD4(0.147, 0.086, 0.019, 1.49)
        case .skunk: return SIMD4(0.089, 0.086, 0.061, 1.55)
        case .bear: return SIMD4(0.138, 0.14, 0.069, 0.23)
        case .otter: return SIMD4(0.088, 0.089, 0.045, 1.08)
        case .wolf: return SIMD4(0.212, 0.107, 0.114, 1.23)
        case .hamster: return SIMD4(0.118, 0.08, 0.026, 0.14)
        case .guineaPig: return SIMD4(0.073, 0.104, 0.043, 0)
        case .ferret: return SIMD4(0.12, 0.1, 0.065, 0.92)
        }
    }

    func draw(
        _ f: SCRoamFrame, family: PetSpecies, longEars: Bool, at root: CGPoint, scale: Double,
        covers: [SCDisplay]?, live: Bool
    ) -> Bool {
        guard let studio = CatRenderer.shared, let material = Self.relief, f.size.isFinite,
            f.size > 0, f.size <= 512, scale.isFinite
        else { return false }
        if drawing { return true }
        let k = min(2, max(1, scale))
        let px = f.size * k
        let width = Int(ceil(px * 1.25)) * 2
        let height = Int(ceil(px * 2.42))
        let top = ceil(px * 1.46)
        let position = CGPoint(x: root.x - Double(width) / (2 * k), y: root.y - (Double(height) - top) / k)
        let side = f.direction < 0 ? -1.0 : 1.0
        let heading = f.activity == SCRoamDive ? -side : side
        let amount = f.activity == SCRoamUnder && covers != nil ? 1 : f.ripple
        let speed = min(1, max(0, f.pace / (6 * f.size)))
        let stride = (f.age * 14.25).truncatingRemainder(dividingBy: 2 * .pi)
        var data = [
            SIMD4<Float>(
                Float(width) / 2, Float(top), Float(px), Float(f.age.truncatingRemainder(dividingBy: 4096))),
            SIMD4<Float>(Float(heading), Float(amount), Float(stride), Float(speed)),
            Self.features(family, longEars: longEars),
            SIMD4<Float>(Float(f.fold), Float(side), 0, 0),
        ]
        if let covers {
            for box in covers where data.count < 68 {
                let x = (box.left - f.anchor.x) / f.size
                let y = (box.top - f.anchor.y) / f.size
                let right = x + box.width / f.size
                let bottom = y + box.height / f.size
                guard x <= 1.21, right >= -1.21, y <= 0.91, bottom >= -1.41 else { continue }
                data.append(SIMD4(Float(x), Float(y), Float(right), Float(bottom)))
            }
            data[3].w = Float(data.count - 4)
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
        float dome(float2 p, float2 radii) {
            float2 q = p / radii;
            float v = saturate(1.0 - dot(q,q));
            return v*v*v;
        }
        // Return the pressure and its two analytical derivatives. Smooth gradients
        // keep the ears and feet stable even when they span only a few pixels.
        float3 pad(float2 p, float2 radii) {
            float2 u=p/radii;
            float q=saturate(1.-dot(u,u));
            return float3(q,-6.*u/radii)*q*q;
        }
        float3 reliefAt(float2 p, float z, float stepY, float4 features, float4 center) {
            float2 head=float2(.254+.026*z,-.127-.020*stepY-.016*z);
            float3 h=.206*pad(p-float2(-.056,.009),float2(.825,.518));
            h+=.084*pad(p-float2(-.274,.005+.031*z),float2(.491,.402));
            h+=.225*pad(p-head,float2(.475,.444));
            h+=.046*pad(p-head-float2(.227+features.z*.53,.076),float2(.253+features.z,.197));
            for(int n=0;n<2;n++){
                float side=n?1.:-1.;
                float2 tip=head+float2(side*.142-.024-.019*stepY,-.088-features.x+.020*side*z);
                float2 root=head+float2(side*.124,-.088);
                h+=.103*pad(p-mix(root,tip,.64),float2(.076+features.y,.157+features.x*.57));
                h+=.065*pad(p-tip,float2(.044+features.y,.126+features.x*.18));
                float2 toes=float2(.246+side*.082+.074*side*z,.208+.034*side*stepY);
                h+=(.027+.014*side*stepY)*pad(p-toes,float2(.202,.148));
                h+=(.024-.011*side*stepY)*pad(p-float2(-.278+side*(.065-.076*z),.201-.027*side*stepY),float2(.193,.147));
            }
            // Overlapping cushions make one continuous, tapering tail impression.
            for(int i=0;i<7;i++){
                float t=i/6.;
                float span=features.w < .3 ? .36 : 1.;
                float2 at=float2(-.301-.519*t*span,-.016-(t*(.234+.061*sin(center.w*4.1-2.3*t))-.078*sin(4.8*t)*t)*span);
                h+=.034*(1.-t*.39)*features.w*pad(p-at,float2(.182,.193-.041*t)*(.63+.37*features.w));
            }
            return h;
        }
        fragment float4 paperLight(float4 pos [[position]], constant float4* values [[buffer(0)]]) {
            const float4 center = values[0], travel = values[1], features = values[2], edge = values[3];
            float2 p=(pos.xy-center.xy)/center.z;
            // A roll of paper at a real work-area edge. The pet can pass beneath
            // its rounded lip. A darker, very narrow band is the turned-under side.
            float lift=edge.x, px=center.z;
            float x=.94-p.x*edge.y;
            float y=(p.y+.233)/(.90+.118*lift);
            float q=saturate(1.-y*y);
            float depth=lift*q*q*(1.-.174*y);
            float width=.765*depth;
            float dist=(width-x)*px;
            if(edge.z>.5) {
                float t=saturate(x/max(.001,width));
                float curling=smoothstep(0.,.15,t);
                float rounded=smoothstep(.08,.86,t);
                float3 c=mix(float3(.205,.185,.246),float3(.741,.723,.724),curling);
                c=mix(c,float3(.997,.983,.94),rounded);
                c-=.071*smoothstep(.86,1.,t);
                c+=.052*exp2(-pow(abs(t-.805)*6.3,2.));
                c-=.074*y;
                float lip=saturate(1.-abs(dist+.085)/max(1.,px*.017));
                float alpha=saturate(min(dist+.5,x*px+.5))*saturate(depth*px*.65);
                alpha=max(alpha,lip*saturate(depth*px*.31)*saturate(x*px+.5));
                return float4(mix(saturate(c),float3(1.,.995,.964),lip)*alpha,alpha);
            }
            // Occlude the actual footprint, not its centre point. A tail can
            // still be visible after the head has gone behind a nearby window.
            for(int i=0;i<(int)edge.w;++i) {
                float4 b=values[4+i];
                if(p.x>=b.x && p.x<b.z && p.y>=b.y && p.y<b.w)return float4(0.,0.,0.,0.);
            }
            float2 u=float2(p.x*travel.x,p.y+.249);
            float z=sin(travel.z), tread=sin(2.*travel.z-.65);
            u.y += .024*tread+.012*cos(center.w*4.);
            float stretch=.919+.066*travel.w+.024*tread;
            u.x /= stretch;
            float3 form=reliefAt(u,z,tread,features,center)*travel.y;
            float level=form.x;
            // The light always comes from the upper left of the screen, even on
            // the return trip. Use the same slopes at any pixel density.
            float2 slope=form.yz*float2(travel.x/stretch,1.);
            float3 normal=normalize(float3(-slope,1.0));
            float contrast=dot(normal, float3(-.50,-.72,.55))-.55;
            float ridgeLight=pow(saturate(dot(normal, float3(-.31,-.483,.818))),9.);
            float shine=saturate(max(0.,contrast)*.63+max(0.,ridgeLight-.169)*.137+.088*level);
            float shade=saturate(max(0.,-contrast)*.376);
            float2 touch=u-float2(.063*travel.x,.125);
            float shadow = (.325*dome(touch,float2(.896,.566))
                +.122*dome(touch-float2(.22,-.18),float2(.58,.54)))*travel.y;
            float mask=smoothstep(.006,.106,level);
            float a=saturate(shade+shadow*(1.-mask));
            float3 color=float3(.066,.054,.104)*a;
            color=color*(1.-shine)+float3(.982,.997,1.)*shine;
            a=shine+(1.-shine)*a;
            if(lift>.001 && x>=0) {
                float cast=saturate(1.-max(0.,x-width)/(.004+depth*.308));
                cast=cast*cast*saturate(depth*4.)*.50;
                color=mix(color,float3(.046,.034,.079),cast);
                a=mix(a,1.,cast);
            }
            return float4(color,a);
        }
        """
}

#pragma once
// Light and shade are premultiplied onto the backdrop. Only the small,
// pet-shaped height map is sampled. No desktop or wallpaper pixels are read.
namespace win {
inline constexpr char paperShader[] = R"SHADER(
// One arch drives the roll, its shadow, and the final cut through the pet.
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
#ifdef SHADOW_PAPER_PET
// The finished actor already includes its outline, shadow and accessories.
// SV_Position is canvas-relative. Normalising at the stationary corner is
// equivalent to subtracting the shifted root and adding its (d0, v0).
cbuffer Corner : register(b5) {
    float4 cutCenter, cutTravel, cutPhase, cutEdge, cutBend;
    float4 cutCovers[64];
};
float4 underPaper(float2 pixel, float4 pet) {
    float2 local = (pixel - cutCenter.xy) / cutCenter.z;
    float d = .94 - cutEdge.y * local.x;
    float v = .38 - local.y;
    if (d < 0. || v < 0.) return 0;
    [loop] for (int i = 0; i < (int)cutEdge.w; ++i) {
        float4 box = cutCovers[i];
        if (all(local >= box.xy) && all(local < box.zw)) return 0;
    }
    float4 corner = float4(cutBend.z, cutEdge.x, cutTravel.zw);
    float width=corner.x, lift=corner.y;
    lift*=1.+corner.w*.39*smoothstep(.08,.36,corner.z);
    if(corner.w<.5) {
        float aa=max(.004,.88/cutCenter.z);
        float2 roof=canopy(d,width,lift,corner.z);
        float reach=shelter(d,corner.z);
        float delta=roof.x-v;
        float inShade=reach*smoothstep(.0,.15,roof.x);
        float shade=inShade*(.72+.28*exp2(-abs(delta)*12.));
        float3 shaded=pet.rgb*float3(.37,.306,.408)+float3(.024,.017,.055)*pet.a;
        pet.rgb=lerp(pet.rgb,shaded,shade);
        pet*=lerp(1.,smoothstep(-aa,aa,delta),reach);
        return pet;
    }
    // Returning feet and face emerge around the far corner.
    float projected=width*(1.24-.24*saturate(v/max(.001,lift)));
    float t=saturate(d/max(.001,width));
    float above=v-lift*(1.17-.17*t*t);
    float tucked=max(corner.w,smoothstep(.005,.065,corner.z));
    float margin=max(d-projected,above-tucked*1.8);
    float aa=max(.004,.82/cutCenter.z);
    float contact=1.-smoothstep(-aa,.077,margin);
    float cast=saturate(lift*6.)*contact;
    pet.rgb=lerp(pet.rgb,pet.rgb*float3(.53,.48,.59),cast*.67);
    return pet * smoothstep(-aa,aa,margin);
}
float4 paperFinish(float4 position : SV_Position) : SV_Target {
    return underPaper(position.xy, finishPixel(position));
}
float4 paperSign(Pinned i) : SV_Target {
    return underPaper(i.position.xy, signPixel(i));
}
#else
cbuffer Sheet : register(b0) {
    float4 center;    // pose origin, pet size and clock
    float4 travel;    // high-resolution mesh, relief amount, submersion, return
    float4 progress;  // reserved to keep cover offsets identical
    float4 edge;      // curl, physical side, front pass and occluder count
    float4 bend;      // pressure offset and local pinch
    float4 covers[64];
}
Texture2D<float> field : register(t0);
SamplerState paperSampler : register(s0);
float relief(float2 at) {
    return field.SampleLevel(paperSampler, (at + float2(1.2,1.2)) / float2(2.4,2.), 0.);
}
float bell(float t) { return exp2(-t*t); }
float4 paperLight(float4 pos:SV_Position) : SV_Target {
    float2 p=(pos.xy-center.xy)/center.z;
    [loop] for(int i=0;i<(int)edge.w;++i) {
        float4 b=covers[i];
        if(p.x>=b.x && p.x<b.z && p.y>=b.y && p.y<b.w)return float4(0.,0.,0.,0.);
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
    float4 outColor=float4(0.,0.,0.,0.), flap=float4(0.,0.,0.,0.);
    bool entry=travel.w<.5;
    float2 roof=canopy(d,w,lift,travel.z);
    if(entry && lift>.001 && d>=0. && v>=0.) {
        // The sheet rolls back over itself, leaving a broad,
        // shallow arch. A narrow warm bounce lights the underside.
        float delta=v-roof.x, thick=roof.y;
        float shape=min(delta,thick-delta);
        float ratio=saturate(delta/max(.001,thick));
        float facing=smoothstep(0.,.40,ratio);
        float3 base=lerp(float3(.313,.242,.263),float3(.973,.916,.824),facing);
        base+=float3(.079,.112,.109)*bell(4.4*(ratio-.64));
        base-=float3(.206,.179,.151)*smoothstep(.72,1.,ratio);
        float rim=bell((delta-aa)*.64*px);
        base+=float3(.45,.35,.29)*rim;
        float ink=smoothstep(-aa,aa,shape)*smoothstep(.0,1.7,thick*px)*smoothstep(0.,.046,roof.x);
        flap=float4(saturate(base)*ink,ink);
    } else if(!entry && lift>.001 && margin > -aa && d>=0.) {
        float r=saturate((v-lip)/max(top-lip,.001));
        // A matte reverse, a narrow rolled edge and a small crease
        // where the paper is tight against the animal.
        float tint=.56*smoothstep(.0,.86,r)+.32*t+.12*s;
        float3 ivory=lerp(float3(.633,.58,.583),float3(1.,.971,.867),tint);
        ivory+=.098*bell((r-.49)*3.6)-.081*bell((r-.025)*7.);
        float rimLight=bell((v-lip)*px*.79);
        float3 col=lerp(ivory,float3(1.,.985,.911),.94*rimLight);
        float a=smoothstep(-aa,aa,margin)*saturate(lift*px*.46);
        flap=float4(saturate(col)*a,a);
    }
    [branch] if(edge.z>.5) return entry ? flap*shelter(d,travel.z) : flap;
    // Travel in local pet units. Derive the slope in that same
    // space on every display, independent of backing scale.
    [branch] if(travel.y>0.) {
        float2 u=p-bend.xy;
        [branch] if(abs(u.x)<1.2 && u.y>=-1.20 && u.y<.80) {
            // A pressed surface has a broad quiet middle and a
            // much tighter rim at the ear, toe and tail contacts.
            float sampleWidth=travel.x>.5 ? .00625 : .0125;
            float2 dx=float2(sampleWidth,0.), dy=dx.yx;
            float level=relief(u);
            float l=relief(u-dx), r=relief(u+dx);
            float a=relief(u-dy), b=relief(u+dy);
            float2 slope=float2(r-l,b-a)*(travel.x>.5 ? 7.25 : 6.6);
            float3 n=normalize(float3(-slope,1.));
            float light=dot(n,float3(-.525,-.749,.406))-.406;
            float silk=pow(saturate(dot(n,float3(-.308,-.431,.848))),13.);
            float ridge=saturate(1.63*length(slope));
            float edgeBand=1.-smoothstep(.24,.68,level);
            float shine=saturate(.86*max(0.,light)+.12*max(0.,silk-.121)
                                 +.039*level+.088*ridge*edgeBand);
            float contact=relief(u-float2(.024,.038));
            float wide=relief(u-float2(.043,.074));
            float ring=relief(u+float2(.024,0.))+relief(u-float2(.024,0.))
                      +relief(u+float2(0.,.024))+relief(u-float2(0.,.024));
            float crease=saturate(.25*ring-level);
            float shade=saturate(.54*max(0.,-light)+.35*max(0.,contact-level)
                         +.17*max(0.,wide-level)+.85*crease);
            float3 color=float3(.049,.05,.106)*shade;
            outColor=float4(lerp(color,float3(.998,.982,.919),shine),lerp(shade,1.,shine))*travel.y;
        }
    }

    if(entry && lift>.001 && d>=0. && v>=0.) {
        float height=roof.x, delta=height-v;
        float amount=smoothstep(.0,.089,height);
        float open=smoothstep(-aa,aa,delta)*smoothstep(.0,1.7,height*px);
        float floorGlow=saturate(delta/max(.01,height));
        float3 pocket=lerp(float3(.074,.053,.089),float3(.53,.394,.403),floorGlow*(1.28-.28*floorGlow));
        float ground=(.271+.13*smoothstep(.092,.50,travel.z))*(1.-smoothstep(.47,.84,travel.z));
        float underfoot=bell((d-.59)*2.08)*bell((v-ground)/.082);
        float gathered=bell((v-ground)/.168)*bell((d-.46)*1.55);
        pocket*=1.-(.305*underfoot+.28*gathered)*smoothstep(.17,.71,lift);
        pocket+=float3(.094,.067,.032)*bell((d-.83)*2.3)*floorGlow;
        pocket*=1.-.40*bell(delta/.064);
        float cast=bell(max(0.,-delta-roof.y)/(.019+.128*lift));
        outColor=lerp(outColor,float4(.036,.030,.081,1.),.46*cast*amount);
        outColor=lerp(outColor,float4(pocket,1.),open*.989);
    } else if(!entry && lift>.001 && d>=0. && v>=0.) {
        // The free corner lifts from the bottom, leaving a tapering
        // dark pocket. A narrow cast shadow travels along the roll.
        float gap=min(1.24*w-d,lip-v);
        float open=smoothstep(-aa,aa,gap)*saturate(lift*px*.38);
        float fold=saturate(v/max(.001,lip));
        float3 pocket=lerp(float3(.244,.22,.293),float3(.066,.048,.105),fold);
        pocket*=.76+.24*smoothstep(.0,.15,d);
        float contact=bell((v-lip)/(.016+.063*lift))*smoothstep(.0,.18,w+.08-d);
        pocket*=1.-.57*contact;
        float shadow=bell(max(0.,-margin)/(.015+.092*lift))*.43*saturate(4.*lift);
        outColor=lerp(outColor,float4(.046,.031,.068,1.),shadow);
        outColor=lerp(outColor,float4(pocket,1.),open*.97);
    }
    return flap+outColor*(1.-flap.a);
}
#endif
)SHADER";
} // namespace win

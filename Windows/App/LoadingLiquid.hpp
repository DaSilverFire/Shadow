#pragma once
// Windows counterpart of LoadingLiquid.swift. One pass over the cached
// run poses during separation and return. The stable orbit skips this pass.
namespace win {
inline constexpr char loadingShader[] = R"SHADER(
Texture2D<float4> pet : register(t0);
Texture2D<float4> run[5] : register(t1);
SamplerState sampleAt : register(s0);
cbuffer Drops : register(b0) { float4 d[12]; float4 box; };
// All distances are in pet tiles, with up positive.
float unionSoft(float a, float b, float k) {
    float h = saturate(.5 + .5*(b-a)/k);
    return lerp(b,a,h) - k*h*(1.-h);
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
    [unroll] for (int side=0;side<2;side++) {
        float t=side==0 ? min(u,low):max(u,high);
        float v=side==0 ? t/max(.001,low):(1.-t)/max(.001,1.-high);
        float flared=(1.-v)*(1.-v);
        float w=lerp(pinch,side==0 ? a:b,flared);
        float2 center=float2(-bend*t*(1.-t)*4.,distance*t);
        d=min(d,length(p-center)-w);
    }
    return d;
}

float4 separate(float4 position : SV_Position) : SV_Target {
    const float2 q=(position.xy-box.xy)*float2(1.,-1.)*box.z;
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
    [unroll] for (uint i=0; i<5; i++) {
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
                float4 stepColor=run[i].SampleLevel(sampleAt,uv,0.);
                float mask=1.-smoothstep(.32*reveal,.32*reveal+.025,length(p));
                buds=over(stepColor*(state.z*mask),buds);
            }
        }
    }
    float2 slope=float2(ddx(field),-ddy(field));
    float2 normal=normalize(slope+float2(.000001,.000002));
    float shine=max(0.,dot(normal,float2(-.53,.848)));
    float value=dot(color,float3(.2126,.7152,.0722));
    float3 edge=lerp(float3(1,.982,.931),color*.28+float3(.12,.068,.14),
                    smoothstep(.235,.478,value));
    float inset=smoothstep(-.049,-.008,field);
    float gloss=pow(shine,5.)*inset;
    float3 sky=float3(.69,.79,1.);
    float3 body=lerp(color*.89,sky,.015+.063*inset+.19*gloss);
    body=lerp(body,float3(1.,.993,.944),light*.58+gloss*.255);
    float rim=smoothstep(-aa,aa,field);
    float coverage=(1.-smoothstep(.006-aa,.006+aa,field)) *
                    smoothstep(.119,.204,spread)*(1.-smoothstep(.753,.845,spread));
    float4 fluid=float4(lerp(body,edge,.88*rim),1.)*coverage;
    // Blend away the inner seam while a paw still touches the slime.
    float wet=1.-smoothstep(-.014,.008,field);
    buds*=1.-wet*(1.-smoothstep(.77,.987,buds.a));
    if (d[0].y>.001) {
        // Tug only the outside of the body toward each bud. Restrict
        // the pull near the face, where the eyes should stay together.
        float dist=length(q-hub);
        float2 pulled=q-hub-stretch*(.021*smoothstep(.040,.175,dist));
        float2 uv=.5+pulled*float2(1.,-1.)/(1.28*d[0].zw);
        float4 coat=pet.SampleLevel(sampleAt,uv,0.);
        coat*=1.-wet*(1.-smoothstep(.77,.987,coat.a));
        original=coat*d[0].y;
    }
    return over(original,over(buds,fluid));
}
)SHADER";
} // namespace win

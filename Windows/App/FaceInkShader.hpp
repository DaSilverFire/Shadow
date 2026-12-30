#pragma once
// Shared FaceInk.arc.hlsl. Keep the coordinate system identical to Metal.
namespace win {
constexpr char faceInkShader[] = R"FACE(
struct SCInkMotion {
    float openL, openR, lookX, lookY, jaw, joy, pupil, articulation;
};
struct SCFaceFit {
    float eyeX, eyeZ, eyeScale, noseScale, muzzleScale;
};
Texture2D<float4> eyeDrawing : register(t3);
Texture2D<float4> noseDrawing : register(t4);
Texture2D<float4> mouthDrawing : register(t5);
// All textures are premultiplied RGBA8, top row first. Call on the unsplit
// head surface using its fitted rest position before any legacy X scale.
// Motion belongs to the raw portrait. Mask bits 1, 2 and 4 enable the
// eyes, nose and mouth. Set the corresponding automatic bit only when
// the current frame falls back to the base drawing.
float4 layeredFace(float3 rest, float facing, SCInkMotion motion, SCFaceFit fit,
                   uint profile, uint family, uint mask, uint automatic, Texture2D<float4> eyes,
                   Texture2D<float4> nose, Texture2D<float4> mouth, SamplerState s) {
    bool dog=family==1u, bunny=family==2u;
    float front=smoothstep(.738,.971,-rest.y)*smoothstep(.015,.215,facing);
    if (mask==0u || front<=0.) return float4(0.,0.,0.,0.);
    float4 result=float4(0.,0.,0.,0.);
    if ((mask&1u)!=0u) {
        bool moving=(automatic&1u)!=0u;
        float side=rest.x<0. ? -1. : 1.;
        float open=moving ? (side>0. ? motion.openL : motion.openR) : 1.;
        float close=1.-open;
        float2 size=float2(.448,.336)*fit.eyeScale;
        float2 center=float2(side*fit.eyeX,fit.eyeZ);
        if (moving) {
            center+=float2(.017*motion.lookX,.017*motion.lookY-.009*close)*open;
            size*=1.+.035*motion.pupil*open;
        }
        // Project sideways-facing eyes on their local tangent plane.
        float axial=rest.x-center.x;
        if (profile==2u) axial=.724147*axial+side*.689646*(rest.y+1.2251765);
        else if (profile==3u) axial=.775051*axial+side*.631898*(rest.y+1.2128585);
        float x=axial/size.x;
        float arc=close*(.013-.258*x*x)+.004*close*motion.joy;
        float height=size.y*(.122+.878*open);
        float2 uv=float2(.5+x,.5+(center.y+arc-rest.z)/height);
        if (all(uv>=0.) && all(uv<=1.)) {
            uv=clamp(uv,float2(.5/256.,.5/192.),float2(1.-.5/256.,1.-.5/192.));
            uv.x=uv.x*.5+(side>0. ? .5 : 0.);
            result=eyes.SampleLevel(s,uv,0.);
        }
        // As a blink finishes, carry the uppermost drawn ink through
        // to a single curved lid instead of squeezing iris pixels into it.
        if (close>.69) {
            float d=abs(center.y+arc-rest.z);
            float4 lid=float4(0.,0.,0.,0.);
            float edge=clamp(.58*fwidth(rest.z-arc),.001,.018);
            float halfWidth=.0104*fit.eyeScale;
            if (abs(x)<.5 && d<halfWidth+edge) {
                float col=(side>0. ? .75 : .25)+x*.5;
                for (int i=0;i<24;++i) {
                    float4 tap=eyes.SampleLevel(s,float2(col,(float(i)+.5)/24.),0.);
                    if (tap.a>lid.a) lid=tap;
                    if (lid.a>.95) break;
                }
                lid*=(1.-smoothstep(halfWidth-edge,halfWidth+edge,d))*
                     (1.-smoothstep(.24,.50,abs(x)));
            }
            result=lerp(result,lid,smoothstep(.69,.958,close));
        }
    }
    if ((mask&4u)!=0u) {
        bool moving=(automatic&4u)!=0u;
        float jaw=moving ? smoothstep(.04,.94,motion.jaw) : 0.;
        float grin=moving ? motion.joy : 0.;
        float voice=max(0.,motion.articulation)*jaw;
        float width=(dog ? .397 : bunny ? .310 : .344)*fit.muzzleScale;
        float x=rest.x/(width*(1.+.095*grin-.165*voice));
        float center=dog ? 1.193 : bunny ? 1.217 : 1.191;
        float bowl=max(0.,1.-4.*x*x);
        center+=grin*(.016-.024*bowl)-jaw*(dog ? .028 : .034)*bowl;
        float height=.625*width*(1.+jaw*(.82+.26*voice)*bowl);
        float2 uv=float2(.5+x,.5+(center-rest.z)/height);
        if (all(uv>=0.) && all(uv<=1.)) {
            uv=clamp(uv,float2(.5/256.,.5/160.),float2(1.-.5/256.,1.-.5/160.));
            float4 c=mouth.SampleLevel(s,uv,0.);
            result=c+result*(1.-c.a);
        }
    }
    if ((mask&2u)!=0u) {
        bool moving=(automatic&2u)!=0u;
        float center=dog ? 1.330 : bunny ? 1.291 : 1.263;
        float width=(dog ? .250 : bunny ? .158 : .152)*fit.noseScale;
        if (moving) {
            center+=.005*motion.jaw+.003*motion.joy;
            width*=1.+.044*motion.jaw;
        }
        float2 uv=.5+float2(rest.x,center-rest.z)/float2(width,.75*width);
        if (all(uv>=0.) && all(uv<=1.)) {
            uv=clamp(uv,float2(.5/256.,.5/192.),float2(1.-.5/256.,1.-.5/192.));
            float4 c=nose.SampleLevel(s,uv,0.);
            result=c+result*(1.-c.a);
        }
    }
    return result*front;
}
)FACE";
} // namespace win

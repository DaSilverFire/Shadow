#include "Studio.hpp"
#include "NewPets.hpp"
#include "StudioBounds.hpp"
#include "LoadingLiquid.hpp"
#include "PaperBounds.hpp"
#include "PaperLight.hpp"
#include "Cloth.hpp"
#include "FaceInkShader.hpp"
#include <d3dcompiler.h>
#include <wincodec.h>

namespace win {
namespace {
// Colours are used as they are stored, the way they appear on screen.
constexpr char pose[] = R"(
cbuffer View : register(b0) {
    float4 turn, place, area, line_, origin, shape, feeling, lidL, lidR, socket;
    uint4 featureFlags; float4 eyeMotion, mouthMotion;
};
cbuffer Skin : register(b1) { float4 skin[192]; };
cbuffer Paint : register(b2) { float4 colour; uint kind; uint picture; uint2 room; uint2 extra; uint partHint; float muzzleTone, muzzleScale, noseScale; uint hasDetail; float capePhase; };
cbuffer Pools : register(b3) { float4 poolAt[16]; float4 poolWeight[16]; };
cbuffer Sign : register(b4) { float4 signAt, signLook; };
SamplerState smooth_ : register(s0);
Texture2D<float4> image : register(t0);
Texture2DArray<float4> signs : register(t1);
Texture2D<float4> faceDetail : register(t2);

struct Rest { float3 position : POSITION; float3 normal : NORMAL; float2 uv : TEXCOORD; float2 mapped : TEXCOORD1;
              uint4 bones : BLENDINDICES; float4 weights : BLENDWEIGHT; float4 ink : COLOR1; };
struct Posed { float4 position : SV_Position; float3 normal : NORMAL; float2 uv : TEXCOORD0; float3 dye : COLOR0; float3 rest : TEXCOORD1; float tail : TEXCOORD2; float4 ink : COLOR1; };

Posed poseVertex(Rest v) {
    float4 a = 0, b = 0, c = 0;
    [unroll] for (int i = 0; i < 4; i++) {
        const uint k = v.bones[i] * 3;
        a += skin[k] * v.weights[i];
        b += skin[k + 1] * v.weights[i];
        c += skin[k + 2] * v.weights[i];
    }
    // Another shape for his head, his ears and his tail, before he moves.
    float3 fitted = v.position;
    const uint bone = v.bones.x;
    if (bone >= 43 && bone <= 47 && dot(a.xyz, a.xyz) < .0004) {
        Posed hidden = (Posed)0;
        hidden.position = float4(2, 2, 0, 1);
        return hidden;
    }
    if ((bone >= 5 && bone <= 16) || bone >= 48) {
        fitted.x *= shape.y;
        if (origin.w > 0 && (bone == 5 || (bone >= 48 && bone <= 50))) {
            float nose = smoothstep(1.09, origin.z - .075, -fitted.y);
            fitted.y -= origin.w * nose * (1 - smoothstep(1.396, 1.53, fitted.z));
        }
        if (shape.x > 0 && (bone == 7 || bone == 12)) {
            const float ear = smoothstep(1.84, 2.3, v.position.z) * v.weights.x;
            if (shape.x == 1) fitted.z -= 0.17 * ear;
            if (shape.x == 2) fitted.z += 0.115 * ear;
            if (shape.x == 3) {
                fitted.x += sign(v.position.x) * 0.139 * ear;
                fitted.z -= 0.07 * ear;
            }
        }
    } else if (shape.z > 0 && bone >= 31 && bone <= 42) {
        const float along = dot(float4(v.bones), v.weights) - 31;
        const float amount = shape.z == 1 ? -0.027 : shape.z == 2 ? 0.098 * smoothstep(0, 5, along)
            : 0.016 + 0.077 * smoothstep(0, 4.9, along) * (1 - smoothstep(5.6, 11, along));
        fitted += normalize(v.normal) * amount;
    }
    // Only the celebration cape and its stitched confetti have this tag.
    // The expression clock also drives stills, pauses and exported pictures.
    if (kind == 8 && capePhase >= 0 && v.uv.y < -1.5) {
        float u = saturate(-v.uv.y - 2.);
        float wave = 6.2831853 * capePhase - 3.8 * u + 2.4 * v.position.x;
        fitted.z += .054 * u * sin(wave);
        fitted.x += .042 * u * u * cos(wave);
        fitted.y += .025 * u * sin(wave + .8);
    }
    const float4 rest = float4(fitted, 1);
    float3 p = float3(dot(a, rest), dot(b, rest), dot(c, rest));
    float2 tex=float2(v.uv.x,1.-v.uv.y);
    float closing=0.;
    bool lens=bone==8 || bone==9 || bone==13 || bone==14;
    if (lidL.x>0. && lens) {
        // Compare the Eye and Head vertical axes. Body squash and the
        // balloon trick scale both, while a wink closes only one lens.
        uint k=v.position.x>0. ? 24 : 39;
        float3 hx=float3(skin[15].x,skin[16].x,skin[17].x);
        float3 hy=float3(skin[15].y,skin[16].y,skin[17].y);
        float3 hz=float3(skin[15].z,skin[16].z,skin[17].z);
        float h=length(float3(skin[k].z,skin[k+1].z,skin[k+2].z))/max(1.e-6,length(hz));
        bool bunny=lidL.x>1.5;
        float3 axis=sign(v.position.x)*(bunny ? .515 : .390)*normalize(hx)-(bunny ? .857 : .921)*normalize(hy);
        float3 camera=float3(-turn.yx*turn.z,turn.w);
        float facing=dot(axis,camera);
        if (h<.96) {
            float opening=smoothstep(.37,.977,h);
            float tuck=1.-opening;
            closing=1.-smoothstep(.409,.711,h);
            float2 uv=(v.position.xz-float2(sign(v.position.x)*socket.x,socket.y))
                      /(float2(bunny ? .1406 : .146,.148)*socket.z);
            float x=uv.x;
            float v0=(v.position.z-socket.y)/socket.z;
            float crown=.025-.052*saturate(x*x);
            // Follow the sockets as each amber disk narrows into the
            // crescent. The rim and glints close on the same frame.
            float3 q=fitted;
            q.x-=shape.y*.0185*x*tuck*socket.z;
            q.z=socket.y+socket.z*(v0*(.122+.878*opening)+crown*tuck);
            float radius=length(uv);
            float depth=.039-.027*radius*radius-.023*smoothstep(.98,1.12,radius);
            q.y+=tuck*(depth-.031+.105*v0-.77*v0*v0-.008*x*sign(q.x));
            float3 onFace=hx*q.x+hy*q.y+hz*q.z+float3(skin[15].w,skin[16].w,skin[17].w);
            p=lerp(p,onFace,1.-smoothstep(.535,.96,h));
            tex.y=.5+(tex.y-.5)*lerp(1.,opening,.14);
        }
        // The far socket faces sideways before the cheek hides it. Narrow
        // both iris and rim along the curved cheek during that interval.
        // Keep the rear tuck when the whole head turns away.
        float front=smoothstep(.04,.34,-dot(normalize(hy),camera));
        float edge=front*(1.-smoothstep(.02,.55,facing));
        float side=sign(v.position.x);
        float across=v.position.x-side*socket.x;
        float3 tangent=hx*shape.y+hy*side*(bunny ? .36 : .30);
        p-=edge*(tangent*(.43*across)+hx*(shape.y*side*.060));
        // A running head pitches down, reducing the view cosine even
        // on a shallow turn. Use the head up axis to account for that.
        float pitch=smoothstep(.24,.585,abs(dot(normalize(hz),camera)));
        float tuck=1.-smoothstep(.07,.462,facing+(.33+.11*pitch)*front);
        p+=hy*(.016*(1.-pitch)*edge+.142*tuck);
    }
    const float3 n = float3(dot(cross(b.xyz, c.xyz), v.normal), dot(cross(c.xyz, a.xyz), v.normal),
                            dot(cross(a.xyz, b.xyz), v.normal));
    const float2 q = float2(p.x * turn.x - p.y * turn.y, p.x * turn.y + p.y * turn.x);
    const float2 m = float2(n.x * turn.x - n.y * turn.y, n.x * turn.y + n.y * turn.x);
    const float up = p.z * turn.z + q.y * turn.w;
    const float nearer = p.z * turn.w - q.y * turn.z;
    const float2 at = place.xy + float2(q.x, -up) * place.z;
    Posed o;
    o.position = float4(at / area.xy * float2(2, -2) + float2(-1, 1), 0.5 - nearer / 12, 1);
    o.normal = float3(m.x, n.z * turn.z + m.y * turn.w, n.z * turn.w - m.y * turn.z);
    o.rest = v.position;
    o.ink = v.ink;
    // Weighted position along the skinned tail, including pets with a short tail.
    o.tail = shape.w > 0 ? saturate((dot(float4(v.bones), v.weights) - 30.8) / max(1., shape.w - .82)) : 0;
    o.uv = shape.w < 0 ? v.mapped : tex;
    const float red = floor(v.uv.x / 256);
    o.dye = float3(red, v.uv.x - red * 256, v.uv.y) / 255;
    if (lidL.x > 0 && lens) {
        o.dye = v.position.x > 0 ? lidL.yzw : lidR.yzw;
        o.tail = closing;
    }
    return o;
}
// Another colour for his coat. Which of his markings stay as they are goes by what he is painted like.
float3 dyedFur(float3 original, float3 pigment, float3 tint, float3 n, uint group) {
    const float v = dot(pigment, float3(0.30, 0.55, 0.15));
    const float chroma = max(pigment.r, max(pigment.g, pigment.b)) - min(pigment.r, min(pigment.g, pigment.b));
    const float shade = 0.78 + 0.22 * saturate(dot(n, float3(-0.38, 0.61, 0.67)) + 0.28);
    const float edge = pow(saturate(1 - n.z), 2.6);
    const float3 fresh = tint * shade + 0.08 * edge;
    if (group == 10) {
        float3 tone = lerp(float3(.15, .38, .31), tint, smoothstep(.06, .55, v));
        tone = lerp(tone, float3(.72, 1, .74), .56 * smoothstep(.69, .98, v));
        return tone * shade + .08 * edge;
    }
    if (group == 1) return fresh;
    if (group == 2) return lerp(fresh * (0.36 + 0.64 * v), original, smoothstep(0.065, 0.185, pigment.r - pigment.g));
    if (group == 3) return lerp(fresh * (0.75 + 0.58 * v), original, smoothstep(0.43, 0.82, v));
    if (group == 4) return lerp(original, fresh, smoothstep(0.27, 0.89, v));
    if (group == 5) return lerp(original, fresh, smoothstep(0.27, 0.63, chroma) * smoothstep(0.49, 0.77, pigment.r));
    if (group == 7) return lerp(fresh * (0.76 + 0.72 * v), original, smoothstep(0.14, 0.35, chroma));
    if (group == 8) return lerp(original, fresh * (0.46 + 0.77 * v), smoothstep(0.28, 0.68, v) * smoothstep(0.11, 0.31, chroma));
    if (group == 9) return lerp(original, fresh * (0.44 + 0.68 * v), smoothstep(0.06, 0.26, chroma));
    return lerp(original, fresh * (0.42 + 0.82 * v), smoothstep(0.22, 0.54, chroma));
}
)";
constexpr char surface[] = R"(
// One soft cleft that stays put while the lower lip opens. The
// unposed cheek coordinates move with the same skin as the eyes.
float3 kitten(float3 fur, float3 at, float facing) {
    float x=abs(at.x)/muzzleScale, z=at.z;
    if (x>.17 || at.y>-.93 || z<1.01 || z>1.34) return fur;
    float grin=smoothstep(.20,.81,feeling.z);
    bool bunny=partHint==6;
    float accent=bunny ? 1. : max(grin,smoothstep(.083,.29,feeling.w));
    float seen=accent*smoothstep(.074,.377,facing);
    bool paintedNose=colour.w==2.;
    bool customNose=abs(noseScale-1.)>.0001;
    if(seen<.001 && !paintedNose && !customNose) return fur;

    float call=max(0.,area.w);
    float lick=max(0.,-area.w);
    float gap=smoothstep(.11,.99,feeling.w);
    float w=(bunny ? .073 : .085)+.010*grin-.011*call*gap;
    float u=min(x/w,1.);
    float pad=4.*(sqrt(u*u+.011)-.1049)*(1.-u);
    float sniff=bunny ? smoothstep(.0,.037,feeling.w)*(1.-gap) : 0.;
    // The rabbit's two cheek pads turn sharply into the chin.
    // Keep the opening and the tongue on their front hemisphere.
    float crest=bunny ? 1.254+.010*sniff : 1.226;
    float top=crest-(.016+.007*grin-.006*gap)*pad+(.004+.007*grin-.008*gap)*u*u;
    float width=.0105-.005*u*u*u*u;
    float aa=clamp(.49*fwidth(z)+.08*fwidth(at.x),.002,.029);
    float edge=max(0.,x-w);
    float lip=length(float2(edge,z-top))-width;
    float curve=pow(max(0.,1.-u*u),.67);
    float depthAtCentre=bunny ? .072+.005*call : .106+.012*call;
    float lower=lerp(top,crest+.004-(depthAtCentre+.004)*curve,gap);
    float bowl=max(z-top,lower-z);
    float dist=min(lip,max(x-w,bowl-.004));

    // A small rounded triangular nose with a short centre seam.
    float y=(z-(crest+.037+.004*sniff))/noseScale;
    float nx=abs(at.x)/noseScale;
    if (bunny) y*=.78;
    float nostril=max(y-.011+6.*nx*nx,.724*nx-.767*y-.014);
    if (bunny) nostril-=.007+.003*sniff;
    nostril=max(nostril,length(float2(nx*.56,y))-.018);
    float bridge=length(float2(x,max(0.,abs(z-crest-.014)-.014)))-.007;
    if ((featureFlags.y & 2u)!=0u) {
        nostril=1.; bridge=1.; paintedNose=false; customNose=false;
    }
    if ((featureFlags.y & 4u)!=0u) { dist=1.; bridge=1.; }
    dist=min(dist,min(nostril,bridge));
    // A single contrast choice for the whole mouth. Following each
    // texel of a split coat can make one lip vanish on a turn.
    float dark=muzzleTone<.42 ? 1. : 0.;
    float3 lipInk=lerp(float3(.156,.071,.117),float3(.96,.747,.586),dark);
    float3 nose=lerp(float3(.435,.189,.248),float3(1.,.584,.548),dark);
    float3 color=lerp(lipInk,nose,1.-smoothstep(-aa,aa,nostril));
    float cavity=smoothstep(.026,.25,gap)*(1.-smoothstep(-aa,aa,bowl+.003));
    float3 depth=lerp(float3(.158,.067,.112),float3(.329,.088,.158),dark);
    float h=.014+.047*gap;
    float tip=crest-(bunny ? .041 : .069)*gap+.017*lick-.008*call;
    float tongue=length(float2(x/(w*.62),(z-tip+h*.69)/(h*.69)))-1.;
    float soft=clamp(aa/h,.055,1.);
    float blush=(1.-smoothstep(-soft,soft,tongue))*smoothstep(.13,.46,gap);
    float3 pink=lerp(float3(.935,.357,.426),float3(1.,.633,.635),smoothstep(0.,.05,tip-z));
    color=lerp(color,depth,smoothstep(.005,.03,top-z)*gap);
    color=lerp(color,lerp(depth,pink,blush),cavity);
    if ((featureFlags.y & 4u)!=0u) color=nose;
    float3 result=lerp(fur,color,seen*(1.-smoothstep(-aa,aa,dist)));
    if (customNose && !paintedNose) {
        float coverage=(1.-smoothstep(-aa,aa,nostril))*smoothstep(.074,.377,facing);
        result=lerp(result,pink,coverage);
    }
    if(paintedNose) {
        float edgeAtNose=max(y-.019+5.*nx*nx,.68*nx-.76*y-.024);
        float coverage=(1.-smoothstep(-aa,aa,edgeAtNose))*smoothstep(.074,.377,facing);
        result=lerp(result,colour.rgb*(.90+.10*saturate(.5+y*25.)),coverage);
    }
    return result;
}
// One opening on the skinned head. The upper edge curls around the
// cheek pads and the lower edge drops with the animated Jaw. Even in
// profile, the tongue and the mouth share the same depth sample.
float3 muzzle(float3 fur, float3 at, float3 dye, float facing, bool dressed) {
    bool dog = partHint==2;
    float smile = smoothstep(.16, .84, feeling.z);
    float visible = max(smile, smoothstep(dog ? .17 : .055, dog ? .385 : .34, feeling.w));
    float x = abs(at.x);
    if (visible<=0. || at.y>-.93 || x>.225 || at.z<1. || at.z>1.37) return fur;

    // A flattened oval at rest. Round the opening on a meow or howl,
    // lifting the corners independently on a pant.
    float aperture = dog ? smoothstep(.255, .96, feeling.w) : smoothstep(.045, .98, feeling.w);
    float call = max(0.,area.w)*smoothstep(.015, .32, feeling.w);
    float lick = max(0.,-area.w);
    float width = dog ? .106+.032*smile-.009*aperture : .095+.012*smile-.004*aperture;
    width = lerp(width, dog ? .057+.019*aperture : .027+.061*aperture, call);
    float u = min(1.,x/width);
    float pad = 4.*(sqrt(u*u+.008)-.08944)*(1.-u);
    float base = dog ? 1.199 : 1.245;
    float seam = base+(dog ? .024 : .006)*u*u-(dog ? .013 : .027)*pad;
    float curve = base-.051+(dog ? .061*u : .042)*u*u-.005*pad;
    float centre = lerp(lerp(seam, curve, aperture),base-(dog ? .046 : .042)*aperture, call);
    float height = lerp(.014, dog ? .062 : .072, aperture);
    float2 q = float2(x/width,(at.z-centre)/height);
    float d = (length(q)-1.)*height;
    float aa = clamp(.56*fwidth(d),.002, .031);
    float coverage = 1.-smoothstep(-aa, aa, d);

    // Choose the ink in constant light. Shading changes throughout
    // a turn, but a cream smile must stay cream on the same coat.
    float3 litFront = float3(0, 0, 1);
    float3 coat = room.x ? dyedFur(dye, dye, colour.rgb, litFront, room.x) : dye;
    if (dressed && extra.y) coat = marking(coat, at, litFront, extra.y);
    float value = dot(coat, float3(.32, .56, .12));
    float3 smileInk = value<.32 ? float3(.99, .775, .564) : float3(.137, .068, .119);
    float3 inside = lerp(float3(.37, .10, .174),float3(.127, .049, .087),smoothstep(.04, .29, value));
    float3 ink = lerp(smileInk, inside, smoothstep(.006, .24, aperture));

    // One soft arc rises on a lick and recedes during a howl.
    float tip = base+aperture*((dog ? -.036:-.044)+.044*lick-.021*call-.091*u*u);
    float pink = (1.-smoothstep(tip-aa, tip+aa, at.z))*smoothstep(.14, .46, aperture);
    pink*=1.-smoothstep(-.013-aa, -.004+aa, d);
    float3 tongue = lerp(float3(.929, .368, .435),float3(1.,.630, .639),smoothstep(0.,.052, tip-at.z));
    ink = lerp(ink, tongue, pink);
    return lerp(fur, ink, visible*coverage*smoothstep(.035, .235, facing));
}
// Few of them wear any of that, and it is a lot to work out for every pixel. So whoever does has a
// shader of his own.
float4 painted(Posed i, bool dressed) {
    const float3 n = normalize(i.normal);
    if (kind == 2)
        return float4(partHint == 3 ? lerp(colour.rgb, i.dye, i.tail) : colour.rgb*(1-i.ink.a)+i.ink.rgb, 1);
    if (kind == 9 || kind == 10) {
        float lit = saturate(dot(n, float3(-.44, .65, .64)) * .68 + .36);
        float rim = pow(saturate(1 - n.z), 2.3);
        float3 ink = i.dye;
        if (kind == 10) {
            float2 uv = float2(room.x ? saturate(i.uv.x) : frac(i.uv.x), room.y ? saturate(i.uv.y) : frac(i.uv.y));
            float4 base = image.Sample(smooth_, uv);
            clip(base.a - .5);
            ink *= base.rgb / max(.5, base.a);
        }
        return float4(saturate(ink * (.69 + .37 * lit) + .083 * rim + .15 * pow(lit, 18)), 1);
    }
    if (kind == 7) { // toe beans
        const float2 v = i.uv - 0.5, w = (v + float2(0.14, 0.18)) * float2(7, 9);
        const float3 pad = colour.rgb * (1 - 0.29 * smoothstep(0.15, 0.54, length(v)));
        return float4(lerp(pad, float3(1, 0.98, 0.96), exp(-dot(w, w)) * 0.43), 1);
    }
    if (kind == 8) { // a bow, a tag, a hat, glasses or what he carries
        const float lit = saturate(dot(n, float3(-0.44, 0.65, 0.64)) * 0.68 + 0.36);
        const uint ink = uint(round(i.uv.x));
        const float rim = pow(saturate(1 - n.z), 2.3);
        return float4(saturate(pigmentOf(ink, n) * (0.66 + 0.41 * lit) + 0.13 * rim + glossOf(ink) * pow(lit, 15)), 1);
    }
    const bool byAngle = kind == 0 || kind == 3;
    if (kind == 6) {
        const float2 lens = (i.uv - .5) * 2;
        float2 irisPoint = lens;
        if (partHint == 3) irisPoint.y *= 1 - .69 * i.tail;
        // Keep the socket fixed as the pupils respond to movement. The dog's pupils stay round.
        if (partHint >= 3) {
            const float opening = feeling.x * saturate(1 - dot(lens, lens));
            irisPoint /= 1 + .34 * max(0., opening);
            irisPoint *= 1 + max(0., -opening) * (partHint == 3 ? float2(.69, .04) : float2(.272, .272));
        }
        const float3 seen = image.SampleLevel(smooth_, irisPoint * .5 + .5, 0).rgb;
        const float r = length(irisPoint);
        const float3 iris = lerp(colour.rgb * 0.86, min(colour.rgb * 1.18 + 0.055, 1), i.uv.y);
        float3 eye = colour.a < 0 ? seen : lerp(seen, iris, smoothstep(colour.a - 0.03, colour.a + 0.017, r));
        if (room.x) {
            float2 pt = (i.uv - float2(.395, .398)) * 2;
            float d = length(pt) - .151;
            if (room.x == 2) {
                float2 u = abs(pt);
                d = sqrt(u.x) + sqrt(u.y) - .536;
            } else if (room.x == 3) {
                float2 h = float2(abs(pt.x), pt.y);
                d = h.y > .015 ? h.x * .78 + h.y * .72 - .163 : length(float2(h.x - .091, h.y + .068)) - .132;
            }
            float aa = clamp(fwidth(d) * .62, .013, .076);
            float mask = max(1 - smoothstep(-aa, aa, d), 1 - smoothstep(.042, .116, length((i.uv - float2(.608, .59)) * 2)));
            eye = lerp(eye, rgb24(room.y), mask);
        } else if (partHint >= 3 && feeling.y > .01) {
            const float glint = length(lens + float2(.243, .232));
            const float second = length(lens - float2(.23, .194));
            const float aa = clamp(fwidth(glint) * .63, .012, .113);
            const float flash = partHint == 3 ? 1 - smoothstep(.148 - aa, .148 + aa, glint) : 0.;
            const float gleam = max(flash, .86 * (1 - smoothstep(.078 - aa, .078 + aa, second)));
            eye = lerp(eye, float3(1., .981, .891), gleam * feeling.y);
        }
        if (partHint == 3 && i.tail > 0) {
            float border = abs(lens.y + .108 * i.tail);
            float cover = smoothstep(.83, 1.15, border + 1.18 * i.tail);
            eye = lerp(eye, i.dye, cover);
        }
        return float4(eye, 1);
    }
    const float2 where = byAngle ? float2(n.x * 0.5 + 0.5, 0.5 - n.y * 0.5) : i.uv;
    const float3 seen = image.SampleLevel(smooth_, where, 0).rgb;
    if (!byAngle)
        return float4(seen*(1-i.ink.a)+i.ink.rgb, 1);
    float3 fur = kind == 3 ? seen * i.dye : seen;
    if (kind==0 && room.x==11)
        fur += i.dye*(.78+.22*saturate(dot(n,float3(-.38,.61,.67))+.28));
    else if (room.x) fur = dyedFur(fur, i.dye, colour.rgb, n, room.x);
    if (dressed && extra.y) fur = marking(fur, i.rest, n, extra.y);
    float4 applied = i.ink;
    if (hasDetail) {
        // rest is unscaled, before the older round/narrow shader preset.
        float2 uv = float2((i.rest.x+.80)/1.60, (2.40-i.rest.z)/1.60);
        float weight = smoothstep(.81,.99,-i.rest.y)*(1.-smoothstep(.52,.68,abs(i.rest.x)))*
                       (1.-smoothstep(1.98,2.14,i.rest.z));
        applied = lerp(applied, faceDetail.SampleLevel(smooth_,uv,0),weight);
    }
    if (applied.a > 0) {
        float shade = .72+.32*saturate(dot(n,float3(-.38,.61,.67))+.26);
        fur = fur*(1.-applied.a)+applied.rgb*shade;
    }
    if (extra.x & 128) {
        float u = i.tail;
        uint style = extra.x & 127;
        float edge = clamp(fwidth(u), .007, .065);
        float f = smoothstep(.719 - edge, .72 + edge, u);
        if (style == 2) {
            float band = abs(frac(u * 3.75 + .23) - .5);
            f = max(1 - smoothstep(.155 - edge * 2, .165 + edge * 2, band), smoothstep(.883, .911, u));
        }
        if (style == 3) f = smoothstep(.19, .965, u);
        float light = .7 + .31 * saturate(.39 + dot(n, float3(-.41, .61, .67)) * .72);
        fur = lerp(fur, rgb24(extra.x >> 8) * light + .057 * pow(saturate(1 - n.z), 2.6), f);
    } else if (dressed && extra.x) fur = clothes(fur, i.rest, n, extra.x);
    if (room.y) fur = fabric(fur, i.rest, n, room.y);
    if (partHint == 5) {
        float x = abs(i.rest.x), z = i.rest.z;
        float edge = clamp(.5 * fwidth(i.rest.x), .002, .02);
        float crease = 1 - smoothstep(.008 - edge, .008 + edge, x);
        float shade = 1 - smoothstep(.005, .046, x);
        float t = smoothstep(1.191, 1.207, z) * (1 - smoothstep(1.256, 1.276, z));
        float groove = (.59 * crease + .19 * shade) * t * smoothstep(1.28, 1.375, -i.rest.y);
        fur = lerp(fur, float3(.103, .058, .083), groove);
    } else if (partHint == 1 || partHint == 6)
        fur = kitten(fur, i.rest, n.z);
    else if (partHint == 2 && (featureFlags.y & 4u)==0u)
        fur = muzzle(fur, i.rest, i.dye, n.z, dressed);
    if (featureFlags.z!=0u && (partHint==1 || partHint==2 || partHint==5 || partHint==6 || partHint==7)) {
        SCInkMotion motion;
        motion.openL=eyeMotion.x; motion.openR=eyeMotion.y;
        motion.lookX=eyeMotion.z; motion.lookY=eyeMotion.w;
        motion.jaw=mouthMotion.x; motion.joy=mouthMotion.y;
        motion.pupil=mouthMotion.z; motion.articulation=mouthMotion.w;
        SCFaceFit fit;
        fit.eyeX=socket.x; fit.eyeZ=socket.y; fit.eyeScale=socket.z;
        fit.noseScale=noseScale; fit.muzzleScale=muzzleScale;
        float4 drawn=layeredFace(i.rest,n.z,motion,fit,uint(socket.w),featureFlags.x,featureFlags.z,featureFlags.w,
                                 eyeDrawing,noseDrawing,mouthDrawing,smooth_);
        fur=drawn.rgb+fur*(1.-drawn.a);
    }
    return float4(saturate(fur), 1);
}
float4 paintPixel(Posed i) : SV_Target { return painted(i, false); }
float4 dressedPixel(Posed i) : SV_Target { return painted(i, true); }

float4 wholeVertex(uint i : SV_VertexID) : SV_Position {
    return float4(i == 1 ? 3 : -1, i == 2 ? 3 : -1, 0, 1);
}
// Static portraits average the nine premultiplied samples in each output pixel.
float4 portraitPixel(float4 position : SV_Position) : SV_Target {
    int2 first = 3 * int2(position.xy);
    float4 sum = 0;
    [unroll] for (int y = 0; y < 3; ++y)
        [unroll] for (int x = 0; x < 3; ++x)
            sum += image.Load(int3(first + int2(x,y), 0));
    return sum / 9;
}
float4 finishPixel(float4 position : SV_Position) : SV_Target {
    const float2 at = position.xy - origin.xy;
    float shade = 0;
    [loop] for (int i = 0; i < int(area.z); i++) {
        const float2 d = (at - poolAt[i].xy) * poolAt[i].zw;
        shade += poolWeight[i].x * exp(-dot(d, d));
    }
    shade = min(shade, 0.33);
    float4 o = float4(float3(25, 15, 30) / 255 * shade, shade);
    float2 whole;
    image.GetDimensions(whole.x, whole.y);
    whole = 1 / whole;
    const float wide = place.w;
    if (wide > 0) {
        float edge = image.SampleLevel(smooth_, at * whole, 0).a;
        [loop] for (int k = 0; k < 24; k++) {
            const float a = 0.2618 * float(k);
            const float2 way = float2(cos(a), sin(a));
            edge = max(edge, image.SampleLevel(smooth_, (at + way * wide) * whole, 0).a);
            edge = max(edge, image.SampleLevel(smooth_, (at + way * wide * 0.55) * whole, 0).a);
        }
        edge *= line_.w;
        o = float4(line_.rgb * edge, edge) + o * (1 - edge);
    }
    const float4 c = image.SampleLevel(smooth_, at * whole, 0);
    return c + o * (1 - c.a);
}

struct Pinned { float4 position : SV_Position; float2 uv : TEXCOORD0; };
Pinned signVertex(uint i : SV_VertexID) {
    const float2 corner = float2((i & 1) ? 1 : -1, (i & 2) ? 1 : -1);
    const float2 d = corner * signAt.z;
    const float2 at = signAt.xy + float2(d.x * signLook.x - d.y * signLook.y, d.x * signLook.y + d.y * signLook.x);
    Pinned o;
    o.position = float4(at / area.xy * float2(2, -2) + float2(-1, 1), 0, 1);
    o.uv = float2(corner.x * signAt.w, corner.y) * 0.5 + 0.5;
    return o;
}
// One continuous silhouette. A pair of swept crests breaks off
// into drops, then the shallow pool pulls inward under the rebound.
float inkOval(float2 p, float2 radius) {
    return (length(p / radius) - 1.) * min(radius.x, radius.y);
}
float inkCrest(float2 p, float root, float tip, float height, float across) {
    float u = saturate((p.y-.021) / height);
    float center = lerp(root, tip, u * (.53+.47*u));
    float edge = abs(p.x-center) - across * (1.0 - u) * (1.0 - .56*u);
    return max(edge, max(.005-p.y, p.y-.021-height));
}
float4 splashColor(float2 p, float4 pigment, float alpha) {
    float t = pigment.w;
    float negativeX = step(p.x, 0.);
    float2 q = float2(abs(p.x), p.y);
    float spread = 1.0 - pow(1.0 - saturate(t/.104), 3.);
    float jet = smoothstep(.002,.049,t)*(1.0 - smoothstep(.052,.197,t));
    float recoil = smoothstep(.263,.398,t);
    float across = (.175+.204*spread-.046*smoothstep(.093,.222,t))*(1.0 - .83*recoil);
    float crest = .076*(1.0 - smoothstep(.004,.082,t))+.082*recoil;
    float depth = .038+.022*jet+.45*crest;
    float ripple = (.005+.003*jet) * (sin(48.*p.x-38.*t)+.46*sin(91.*p.x+3.2));
    float2 core = float2(p.x, p.y-.009-crest*.45-ripple);
    float d = inkOval(core, float2(across, depth));
    float rim = inkOval(float2(p.x+.015, p.y+.003-ripple*.45), float2(across*1.13,.021));
    d = min(d, rim);
    if (t < .199) {
        float h = jet * (.242-.049*negativeX);
        d = min(d, inkCrest(q, across*.61, across*1.09, .001+h, .112*jet));
        d = min(d, inkCrest(q, across*.83, across*1.19, .001+h*(.45+.18*negativeX), .073*jet));
        d = min(d, inkCrest(q, across*.28, across*.64, .001+h*(.63+.23*negativeX), .106*jet));
    }
    [unroll] for (int i=0; i<4; ++i) {
        float id = float(i);
        float u = (t-.017-.007*id)/(.165+id*.022+.041*negativeX);
        if (u<=0. || u>=1.) continue;
        float arc = 4.*u*(1.0 - u);
        float start = .268-.065*id;
        float2 dotAt = float2(start+(.203+.014*id)*u,
            .015+(.106+.052*id+.047*negativeX*sin(4.*id))*arc);
        float2 v = q-dotAt;
        v.y -= v.x*(1.0 - 2.*u)*(1.6+id*.82);
        float radius = (.015-.0015*id)*sqrt(arc);
        d = min(d, inkOval(v,float2(radius, radius*1.18)));
    }
    // Two glints stretch across the ripples as the pool settles.
    float shine = min(inkOval(core-float2(-across*.39,.51*depth),float2(across*.13,.004)),
                      inkOval(core-float2(across*.55,.44*depth),float2(across*.062,.003)));
    float aa = max(.0006,.63*fwidth(d));
    float key = smoothstep(.29,.61,dot(pigment.xyz,float3(.2126,.7152,.0722)));
    float3 edgeColor = lerp(float3(1.,.966,.902),pigment.xyz*.27+float3(.12,.08,.16),key);
    float3 fill = pigment.xyz*(.83+.17*smoothstep(-.025,.053,p.y));
    fill += (1.0 - smoothstep(-aa,aa,shine))*.22;
    float stroke = .0053;
    float cover = (1.0 - smoothstep(stroke-aa,stroke+aa,d))*alpha;
    float3 rgb = lerp(fill,edgeColor,smoothstep(-aa,aa,d)*.87);
    return float4(rgb*cover,cover);
}
float4 signPixel(Pinned i) : SV_Target {
    float4 result = 0;
    if (signLook.w < 0) {
        float2 xy = (i.uv - .5) * .99;
        xy.y = .133 - xy.y;
        result = splashColor(xy, colour, signLook.z);
    } else {
        result = signs.Sample(smooth_, float3(i.uv, signLook.w)) * signLook.z;
    }
    return result;
}
)";
struct View {
    float turn[4];  // cosine and sine of the yaw, then of the camera's height
    float place[4]; // where his root is, pixels per model unit, and the outline's width
    float area[4];  // pixels wide and high, then pool count and mouth articulation
    float line[4];  // the colour of the outline, and how strong it is
    float origin[4]; // where on the page all this begins
    float shape[4];  // his ears, how wide his head is, and his tail
    float feeling[4]; // pupil opening, gleam, smile and jaw opening
    float lidL[4], lidR[4];
    float socket[4];
    uint32_t featureFlags[4]{}; // family, active, drawn, automatic
    SCInkMotion ink{};
};
static_assert(sizeof(SCInkMotion) == 8 * sizeof(float) && sizeof(View) == 13 * 16);
struct Paint {
    float colour[4];
    uint32_t kind, picture, room[2];
    uint32_t extra[2]; // clothes and markings with their colours, or those of glasses and what is on his back
    uint32_t partHint = 0; // heads (1–2, 6), irises (3–4), fitted canine (5) or pond (7) muzzle
    float muzzleTone = 0;
    float muzzleScale = 1, noseScale = 1;
    uint32_t hasDetail = 0;
    float capePhase = -1;
};
struct Pools {
    float at[16][4], weight[16][4];
};
struct Sign {
    float at[4], look[4];
};

using Compile = HRESULT(WINAPI *)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *, LPCSTR, LPCSTR,
                                  UINT, UINT, ID3DBlob **, ID3DBlob **);
/// That takes a while, so whoever needs the same one later gets it at once.
using Code = std::shared_ptr<const vector<uint8_t>>;
Code compile(const char *entry, const char *profile) {
    // Never taken down, as a thread may still be at it when the program ends.
    static auto &lock = *new std::mutex;
    static auto &made = *new std::map<std::string, Code>;
    const std::lock_guard<std::mutex> hold(lock);
    auto &one = made[entry];
    if (one)
        return one;
    static const auto run = [] {
        const HMODULE library = LoadLibraryExW(L"d3dcompiler_47.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        return library ? reinterpret_cast<Compile>(reinterpret_cast<void *>(GetProcAddress(library, "D3DCompile"))) : nullptr;
    }();
    Ref<ID3DBlob> code, words;
    if (!run) {
        note("no shader compiler on this system");
        return nullptr;
    }
    static const std::string source = std::string(pose) + cloth + faceInkShader + surface;
    // Compile the cutout only for the wallpaper pass. Ordinary cursor
    // rendering, exports and Play retain their own finishing shaders.
    static const std::string under = source + "\n#define SHADOW_PAPER_PET 1\n" + paperShader;
    const bool liquid = !std::strcmp(entry, "separate");
    const bool paper = !std::strcmp(entry, "paperLight");
    const bool inside = !std::strcmp(entry, "paperFinish") || !std::strcmp(entry, "paperSign");
    const char *program = paper ? paperShader : inside ? under.c_str() : liquid ? loadingShader : source.c_str();
    const HRESULT r = run(program, std::strlen(program),
                          paper    ? "wallpaper"
                          : liquid ? "loading"
                                   : "cat",
                          nullptr, nullptr, entry, profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
                          code.put(), words.put());
    if (FAILED(r))
        note("shader %s: %08lx %s", entry, r, words ? static_cast<const char *>(words->GetBufferPointer()) : "");
    if (code) {
        const auto *from = static_cast<const uint8_t *>(code->GetBufferPointer());
        one = std::make_shared<const vector<uint8_t>>(from, from + code->GetBufferSize());
    }
    return one;
}
Ref<ID3D11Buffer> constants(ID3D11Device *d, UINT bytes) {
    D3D11_BUFFER_DESC b{(bytes + 15) / 16 * 16, D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0};
    Ref<ID3D11Buffer> out;
    d->CreateBuffer(&b, nullptr, out.put());
    return out;
}
bool pour(ID3D11DeviceContext *c, ID3D11Buffer *into, const void *from, size_t bytes) {
    D3D11_MAPPED_SUBRESOURCE m{};
    if (into && SUCCEEDED(c->Map(into, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        std::memcpy(m.pData, from, bytes);
        c->Unmap(into, 0);
        return true;
    }
    return false;
}
Ref<ID3D11Texture2D> texture(ID3D11Device *d, Size s, DXGI_FORMAT format, UINT samples, UINT bind,
                             D3D11_USAGE usage = D3D11_USAGE_DEFAULT, const D3D11_SUBRESOURCE_DATA *data = nullptr,
                             UINT layers = 1, UINT levels = 1) {
    D3D11_TEXTURE2D_DESC t{};
    t.Width = UINT(s.wide), t.Height = UINT(s.high), t.MipLevels = levels, t.ArraySize = layers, t.Format = format;
    t.SampleDesc.Count = samples, t.Usage = usage, t.BindFlags = bind;
    t.CPUAccessFlags = usage == D3D11_USAGE_STAGING ? D3D11_CPU_ACCESS_READ : 0;
    Ref<ID3D11Texture2D> out;
    const HRESULT r = d->CreateTexture2D(&t, data, out.put());
    if (FAILED(r))
        note("texture %dx%d x%u format %d: %08lx", s.wide, s.high, samples, int(format), r);
    return out;
}
} // namespace

// ---- Pictures -------------------------------------------------------------------------------
vector<uint8_t> decode(const Resource &file, int &wide, int &high) {
    vector<uint8_t> out;
    Ref<IWICImagingFactory> factory;
    Ref<IWICStream> stream;
    Ref<IWICBitmapDecoder> decoder;
    Ref<IWICBitmapFrameDecode> frame;
    Ref<IWICFormatConverter> plain;
    UINT w = 0, h = 0;
    if (!file || FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, factory.any())) ||
        FAILED(factory->CreateStream(stream.put())) ||
        FAILED(stream->InitializeFromMemory(const_cast<BYTE *>(file.data), DWORD(file.size))) ||
        FAILED(factory->CreateDecoderFromStream(stream.get(), nullptr, WICDecodeMetadataCacheOnDemand, decoder.put())) ||
        FAILED(decoder->GetFrame(0, frame.put())) || FAILED(factory->CreateFormatConverter(plain.put())) ||
        FAILED(plain->Initialize(frame.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(plain->GetSize(&w, &h)) || !w || !h || w > 16384 || h > 16384) {
        note("a picture can't be read");
        return out;
    }
    out.resize(size_t(w) * h * 4);
    if (FAILED(plain->CopyPixels(nullptr, w * 4, UINT(out.size()), out.data())))
        out.clear();
    wide = int(w), high = int(h);
    return out;
}

vector<uint8_t> encode(const uint8_t *pixels, int wide, int high) {
    vector<uint8_t> out;
    Ref<IWICImagingFactory> factory;
    Ref<IWICBitmapEncoder> encoder;
    Ref<IWICBitmapFrameEncode> frame;
    Ref<IWICBitmap> bitmap;
    Ref<IWICFormatConverter> plain;
    Ref<IStream> stream;
    HGLOBAL memory = nullptr;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    const UINT w = UINT(wide), h = UINT(high);
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, factory.any())) ||
        FAILED(factory->CreateBitmapFromMemory(w, h, GUID_WICPixelFormat32bppPBGRA, w * 4, w * h * 4, const_cast<BYTE *>(pixels), bitmap.put())) ||
        FAILED(factory->CreateFormatConverter(plain.put())) ||
        FAILED(plain->Initialize(bitmap.get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(CreateStreamOnHGlobal(nullptr, TRUE, stream.put())) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.put())) || FAILED(encoder->Initialize(stream.get(), WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(frame.put(), nullptr)) || FAILED(frame->Initialize(nullptr)) || FAILED(frame->SetSize(w, h)) ||
        FAILED(frame->SetPixelFormat(&format)) || FAILED(frame->WriteSource(plain.get(), nullptr)) || FAILED(frame->Commit()) || FAILED(encoder->Commit()) ||
        FAILED(GetHGlobalFromStream(stream.get(), &memory)))
        return out;
    STATSTG about{};
    stream->Stat(&about, STATFLAG_NONAME);
    if (const void *p = GlobalLock(memory)) {
        out.assign(static_cast<const uint8_t *>(p), static_cast<const uint8_t *>(p) + about.cbSize.QuadPart);
        GlobalUnlock(memory);
    }
    return out;
}

// ---- The studio -----------------------------------------------------------------------------
/// What the graphics chip holds of one pet. His shape is shared by all who only wear something else.
struct Studio::Coat {
    uint64_t serial = 0, body = 0;
    BodyFit fitted;
    Ref<ID3D11Buffer> vertices, indices, mapUV, trimVertices, trimIndices;
    Ref<ID3D11Buffer> jawV, jawI, kitV, kitI;
    Ref<ID3D11Buffer> inkV, jawInkV, wearV, wearI;
    Ref<ID3D11ShaderResourceView> detail;
    SCFaceParts faceParts{};
    SCStudioDetail detailStyle{};
    bool detailed = false;
    using WearKit = std::unique_ptr<SCWearKit, decltype(&sc_wear_free)>;
    WearKit wearable(const Cat &, const SCVertex *, int, SCMemeMesh &) const;
    Ref<ID3D11Buffer> faceV, faceI;
    UINT faceCount = 0;
    uint32_t activeFeatures = 0, inkFeatures = 0;
    std::array<vector<SCExpressionKey>, FaceArt::Count> trackKeys;
    CreatorRef design;
    vector<WearPart> visible;
    UINT wearCount = 0;
    SCFaceFit sockets{.262f, 1.429f, 1, 1, 1};
    // A tool is fitted once per body and coat shape, then follows the same
    // head bone as the face. Ordinary pets never allocate tool buffers.
    struct Implement {
        Ref<ID3D11Buffer> vertices, indices;
        UINT count = 0;
        bool tried = false;
    };
    std::array<Implement, 2> tools;
    const Implement *implement(ID3D11Device *, const Cat &, int);
    Paint headPaint{};
    std::array<float, 3> faceValues{};
    std::array<float, 4> lidL{}, lidR{};
    SCMemeFit kit{};
    SetSelection selection{};
    SCSnout fit{};
    UINT headCount = 0, mouthCount = 0, kitCount = 0;
    uint32_t ink = 0;
    UINT trimCount = 0;
    Paint trim{};
    vector<Ref<ID3D11ShaderResourceView>> pictures;
    struct Run {
        UINT first, count;
        Paint paint;
    };
    vector<Run> parts;
    float line[4] = {1, 248.f / 255, 229.f / 255, .83f}; // pale, unless his file says otherwise
    float shape[4] = {0, 1, 0, 0};
    bool dressed = false; // in more than a collar
    // The same pose is used for drawing, face handles and picking a triangle.
    float pose(const Cat &cat, SCPortrait &p, bool body, bool piece) const {
        if (body && headCount) sc_muzzle_pose(fit, &p);
        const float nose = (body || piece) && kitCount ? sc_meme_pose(kit, &p) : 0;
        if (body && !cat.imported) {
            if (!fitted.face.empty()) sc_creator_face_pose(cat.model, fitted.face.native(), &p);
            const auto &shape = cat.finish.proportions;
            if (shape[BodyShape::Head] || shape[BodyShape::Ears])
                sc_shape_head(cat.model, shape[BodyShape::Head], shape[BodyShape::Ears], &p);
            if (faceCount) sc_face_pose(cat.model, faceParts, &p);
        }
        return nose;
    }
};
#include "StudioCreator.inc"
#include "StudioFaces.inc"
const Studio::Coat::Implement *Studio::Coat::implement(ID3D11Device *device, const Cat &cat, int tool) {
    if (cat.imported || (tool != SCArtBrush && tool != SCArtPencil))
        return nullptr;
    auto &item = tools[tool == SCArtPencil ? 1 : 0];
    if (item.tried)
        return item.count ? &item : nullptr;
    item.tried = true;
    const auto mesh = sc_model_mesh(cat.model);
    vector<SCVertex> copy;
    const auto *rest = fitted.apply(cat.model, mesh, copy);
    if (!rest)
        return nullptr;
    SCMemeMesh shape{};
    const std::unique_ptr<SCArtKit, decltype(&sc_art_free)> kit(
        sc_art_make(cat.model, tool, rest, mesh.vertexCount, &shape),
        sc_art_free);
    if (!kit || !shape.vertexCount || !shape.indexCount)
        return nullptr;
    const auto upload = [&](const void *p, size_t n, UINT flags, Ref<ID3D11Buffer> &to) {
        const D3D11_BUFFER_DESC desc{UINT(n), D3D11_USAGE_IMMUTABLE, flags, 0, 0, 0};
        const D3D11_SUBRESOURCE_DATA data{p, 0, 0};
        return SUCCEEDED(device->CreateBuffer(&desc, &data, to.put()));
    };
    if (!upload(shape.vertices, size_t(shape.vertexCount) * sizeof(SCVertex),
                D3D11_BIND_VERTEX_BUFFER, item.vertices) ||
        !upload(shape.indices, size_t(shape.indexCount) * sizeof(uint32_t),
                D3D11_BIND_INDEX_BUFFER, item.indices)) {
        item.vertices = nullptr;
        return nullptr;
    }
    item.count = shape.indexCount;
    return &item;
}
// One reusable R8 surface for this renderer. UpdateSubresource copies the
// packed rows before returning. The scratch bytes never belong to a pet.
struct Studio::PaperSurface {
    struct Map {
        Size size;
        Ref<ID3D11Texture2D> image;
        Ref<ID3D11ShaderResourceView> view;
        Map(ID3D11Device *device, Size extent) : size(extent) {
            image = texture(device, size, DXGI_FORMAT_R8_UNORM, 1, D3D11_BIND_SHADER_RESOURCE);
            if (image)
                device->CreateShaderResourceView(image.get(), nullptr, view.put());
        }
        ID3D11ShaderResourceView *upload(ID3D11DeviceContext *d, const uint8_t *pixels) const {
            d->UpdateSubresource(image.get(), 0, nullptr, pixels, size.wide, 0);
            return view.get();
        }
    };
    static constexpr Size fine{384, 320}, coarse{192, 160};
    std::array<uint8_t, fine.wide * fine.high> heights{};
    Map imprint, profile;
    Ref<ID3D11PixelShader> finish, sign;
    PaperUsage usage;

    // Rendering is serial on the owning Studio. The pose borrows the
    // movement guide, and the reduced surface borrows both pose and body.
    // Declaration order frees the surface before any of its sources.
    std::shared_ptr<SCModel> body, guide, authored;
    std::unique_ptr<SCPaperMesh, decltype(&sc_paper_mesh_free)> mesh{nullptr, sc_paper_mesh_free};
    explicit PaperSurface(ID3D11Device *device) : imprint(device, fine), profile(device, coarse) {
        if (const auto code = compile("paperFinish", "ps_4_0"))
            device->CreatePixelShader(code->data(), code->size(), nullptr, finish.put());
        if (const auto code = compile("paperSign", "ps_4_0"))
            device->CreatePixelShader(code->data(), code->size(), nullptr, sign.put());
    }
    void release() {
        mesh.reset();
        authored.reset();
        guide.reset();
        body.reset();
    }
    void prepare(const Cat &cat) {
        // A GLB has its own vertices. Its template supplies only a rig.
        if (!imprint.view || cat.imported || !cat.owner || cat.model != cat.owner.get()) {
            release();
            return;
        }
        if (body == cat.owner && guide == cat.actor && authored == cat.authored)
            return;
        release();
        body = cat.owner;
        guide = cat.actor;
        authored = cat.authored;
        mesh.reset(sc_paper_mesh_make(body.get(), cat.motion()));
        if (mesh)
            ++usage.prepared;
    }
    ID3D11ShaderResourceView *write(ID3D11DeviceContext *d, const Cat &cat, SCRoamFrame pose) {
        prepare(cat);
        if (mesh && sc_paper_mesh_draw(mesh.get(), pose, heights.data(), int32_t(heights.size()))) {
            ++usage.imprints;
            return imprint.upload(d, heights.data());
        }
        // On a missing or unsupported mesh write the smaller map from
        // scratch. A failed draw must never recycle the previous animal.
        if (!profile.view)
            return nullptr;
        const auto family = cat.movement();
        const bool upright = family == SCSpeciesDog ? sc_paper_prick_ears(cat.model) != 0 : cat.longEars();
        if (!sc_paper_relief(pose, family, upright, sc_tail_joints(cat.motion()),
                             heights.data(), coarse.wide * coarse.high))
            return nullptr;
        ++usage.profiles;
        return profile.upload(d, heights.data());
    }
};
Studio::~Studio() {
    if (copied)
        CloseHandle(copied);
}

std::unique_ptr<Studio> Studio::open(bool plain) {
    std::unique_ptr<Studio> s(new Studio);
    if (!s->begin(plain) || !s->build() || !s->makeSigns())
        return nullptr;
    return s;
}
bool Studio::begin(bool plain) {
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1,
                                        D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL got{};
    HRESULT r = E_FAIL;
    // He is a very small picture, so the chip that uses less power will do. Without one that
    // works, Windows can draw him with the processor.
    Ref<IDXGIFactory1> factory;
    Ref<IDXGIAdapter> chosen;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), factory.any()))) {
        SIZE_T least = SIZE_MAX;
        for (UINT i = 0;; i++) {
            Ref<IDXGIAdapter1> a;
            if (FAILED(factory->EnumAdapters1(i, a.put())))
                break;
            DXGI_ADAPTER_DESC1 d{};
            a->GetDesc1(&d);
            note("graphics %u: %s, %llu MB of its own%s", i, narrow(d.Description).c_str(),
                 static_cast<unsigned long long>(d.DedicatedVideoMemory >> 20), d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE ? ", software" : "");
            if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
                continue;
            if (d.DedicatedVideoMemory < least) {
                least = d.DedicatedVideoMemory;
                chosen = a.as<IDXGIAdapter>();
                adapterName = d.Description;
            }
        }
    }
    struct Try {
        IDXGIAdapter *adapter;
        D3D_DRIVER_TYPE kind;
    };
    const Try tries[] = {{chosen.get(), D3D_DRIVER_TYPE_UNKNOWN}, {nullptr, D3D_DRIVER_TYPE_HARDWARE}, {nullptr, D3D_DRIVER_TYPE_WARP}};
    for (const auto &t : tries) {
        if (plain ? t.kind != D3D_DRIVER_TYPE_WARP : t.kind == D3D_DRIVER_TYPE_UNKNOWN && !t.adapter)
            continue;
        for (UINT skip = 0; skip < 2 && FAILED(r); skip++) // a system without the update for 11.1 refuses to hear of it
            r = D3D11CreateDevice(t.adapter, t.kind, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels + skip, 4 - skip,
                                  D3D11_SDK_VERSION, d3d.put(), &got, context.put());
        if (SUCCEEDED(r)) {
            if (t.kind != D3D_DRIVER_TYPE_UNKNOWN)
                adapterName = t.kind == D3D_DRIVER_TYPE_WARP ? L"the processor" : L"the first one";
            break;
        }
        note("no device: %08lx", r);
    }
    if (!d3d)
        return false;
    for (const UINT n : {8u, 4u, 2u}) {
        if (n == 8 && adapterName == L"the processor")
            continue;
        UINT colours = 0, distances = 0;
        if (samples == 1 && SUCCEEDED(d3d->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM, n, &colours)) && colours &&
            SUCCEEDED(d3d->CheckMultisampleQualityLevels(DXGI_FORMAT_D32_FLOAT, n, &distances)) && distances)
            samples = n;
    }
    note("drawing with %s, level %x, %u samples", narrow(adapterName).c_str(), unsigned(got), samples);
    D2D1_FACTORY_OPTIONS options{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &options, factory2d.any())))
        return false;
    const auto dxgi = d3d.as<IDXGIDevice>();
    if (auto quick = d3d.as<IDXGIDevice1>())
        quick->SetMaximumFrameLatency(1);
    if (!dxgi || FAILED(factory2d->CreateDevice(dxgi.get(), device2d.put())) ||
        FAILED(device2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, context2d.put()))) {
        note("no Direct2D");
        return false;
    }
    context2d->SetUnitMode(D2D1_UNIT_MODE_PIXELS);
    context2d->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    return true;
}
bool Studio::build() {
    const auto pose = compile("poseVertex", "vs_4_0"), paint = compile("paintPixel", "ps_4_0"),
               whole = compile("wholeVertex", "vs_4_0"), finish = compile("finishPixel", "ps_4_0"),
               signV = compile("signVertex", "vs_4_0"), signP = compile("signPixel", "ps_4_0");
    if (!pose || !paint || !whole || !finish || !signV || !signP)
        return false;
    const auto vertex = [&](const Code &c, Ref<ID3D11VertexShader> &to) { return SUCCEEDED(d3d->CreateVertexShader(c->data(), c->size(), nullptr, to.put())); };
    const auto pixel = [&](const Code &c, Ref<ID3D11PixelShader> &to) { return SUCCEEDED(d3d->CreatePixelShader(c->data(), c->size(), nullptr, to.put())); };
    if (!vertex(pose, poseVertex) || !vertex(whole, wholeVertex) || !vertex(signV, signVertex) ||
        !pixel(paint, paintPixel) || !pixel(finish, finishPixel) || !pixel(signP, signPixel)) {
        note("shaders refused");
        return false;
    }
    const D3D11_INPUT_ELEMENT_DESC rows[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 1, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"BLENDINDICES", 0, DXGI_FORMAT_R8G8B8A8_UINT, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"BLENDWEIGHT", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 1, DXGI_FORMAT_R8G8B8A8_UNORM, 2, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    if (FAILED(d3d->CreateInputLayout(rows, UINT(std::size(rows)), pose->data(), pose->size(), layout.put())))
        return false;
    // Unpainted parts share one transparent sample with stride zero.
    const UINT blank = 0;
    const D3D11_BUFFER_DESC inkBuffer{4, D3D11_USAGE_IMMUTABLE, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0};
    const D3D11_SUBRESOURCE_DATA inkData{&blank, 0, 0};
    if (FAILED(d3d->CreateBuffer(&inkBuffer, &inkData, clearInk.put()))) return false;
    viewData = constants(d3d.get(), sizeof(View));
    skinData = constants(d3d.get(), sizeof(float) * 12 * SCBoneLimit);
    paintData = constants(d3d.get(), sizeof(Paint));
    poolData = constants(d3d.get(), sizeof(Pools));
    signData = constants(d3d.get(), sizeof(Sign));
    D3D11_SAMPLER_DESC s{};
    s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    s.MaxLOD = D3D11_FLOAT32_MAX;
    s.ComparisonFunc = D3D11_COMPARISON_NEVER;
    s.MaxAnisotropy = 1;
    d3d->CreateSamplerState(&s, linear.put());
    D3D11_DEPTH_STENCIL_DESC z{};
    z.DepthEnable = TRUE, z.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL, z.DepthFunc = D3D11_COMPARISON_LESS;
    d3d->CreateDepthStencilState(&z, nearer.put());
    z.DepthEnable = FALSE, z.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO, z.DepthFunc = D3D11_COMPARISON_ALWAYS;
    d3d->CreateDepthStencilState(&z, flat.put());
    D3D11_RASTERIZER_DESC f{};
    f.FillMode = D3D11_FILL_SOLID, f.CullMode = D3D11_CULL_NONE, f.DepthClipEnable = TRUE, f.ScissorEnable = TRUE;
    f.MultisampleEnable = TRUE;
    d3d->CreateRasterizerState(&f, both.put());
    D3D11_BLEND_DESC b{};
    auto &t = b.RenderTarget[0];
    t.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    t.SrcBlend = t.SrcBlendAlpha = D3D11_BLEND_ONE, t.DestBlend = t.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    t.BlendOp = t.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    d3d->CreateBlendState(&b, solid.put());
    t.BlendEnable = TRUE;
    d3d->CreateBlendState(&b, over.put());
    return viewData && skinData && paintData && poolData && signData && linear && nearer && flat && both && over && solid;
}
/// Whoever is about to choose some clothes shouldn't have to wait for their shader.
void Studio::warmLoading() {
    static std::atomic<bool> started{false};
    if (started.exchange(true))
        return;
    if (const HANDLE thread = CreateThread(
            nullptr, 0,
            [](void *) -> DWORD {
                const bool loading = bool(compile("separate", "ps_4_0"));
                return compile("paperLight", "ps_4_0") && compile("paperFinish", "ps_4_0") &&
                               compile("paperSign", "ps_4_0") && loading
                           ? 0 : 1;
            },
            nullptr, 0, nullptr))
        CloseHandle(thread);
}
bool Studio::liquid(Canvas &dest, const Drops &data, ID3D11ShaderResourceView *const (&pictures)[6]) {
    if (!std::exchange(triedLoading, true)) {
        if (const auto code = compile("separate", "ps_4_0"))
            d3d->CreatePixelShader(code->data(), code->size(), nullptr, separation.put());
        dropData = constants(d3d.get(), sizeof data);
        D3D11_SAMPLER_DESC s{};
        linear->GetDesc(&s);
        s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
        d3d->CreateSamplerState(&s, transparent.put());
    }
    if (!dropData || !separation || !transparent)
        return false;
    auto *d = context.get();
    pour(d, dropData.get(), &data, sizeof data);
    d->IASetInputLayout(nullptr);
    d->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    d->VSSetShader(wholeVertex.get(), nullptr, 0);
    d->PSSetShader(separation.get(), nullptr, 0);
    d->PSSetConstantBuffers(0, 1, dropData.list());
    d->PSSetSamplers(0, 1, transparent.list());
    d->PSSetShaderResources(0, 6, pictures);
    d->OMSetDepthStencilState(flat.get(), 0);
    d->OMSetRenderTargets(1, dest.target.list(), nullptr);
    d->OMSetBlendState(over.get(), nullptr, 0xffffffff);
    d->RSSetState(both.get());
    const float r = .64f / data.bounds[2];
    const float x = data.bounds[0], y = data.bounds[1];
    const D3D11_VIEWPORT view{0, 0, float(dest.size.wide), float(dest.size.high), 0, 1};
    const RECT region{LONG(std::floor(x-r)), LONG(std::floor(y-r)), LONG(std::ceil(x+r)), LONG(std::ceil(y+r))};
    d->RSSetViewports(1, &view);
    d->RSSetScissorRects(1, &region);
    d->Draw(3, 0);
    ID3D11ShaderResourceView *none[6]{};
    d->PSSetShaderResources(0, 6, none);
    d->OMSetRenderTargets(0, nullptr, nullptr);
    return true;
}

bool Studio::hasPaper() const {
    return paperLight && paperData && paperSurface && (paperSurface->imprint.view || paperSurface->profile.view) &&
           paperSurface->finish && paperSurface->sign;
}
Studio::PaperUsage Studio::paperUsage() const { return paperSurface ? paperSurface->usage : PaperUsage{}; }
uint64_t Studio::paperUpdates() const {
    const auto usage = paperUsage();
    return usage.imprints + usage.profiles;
}

bool Studio::paper(Canvas &dest, const Paper &data, const RECT &clip, const Cat &cat, SCRoamFrame stance) {
    const bool relief = data.edge[2] < .5f && data.travel[1] > 0;
    if (!std::exchange(triedPaper, true)) {
        if (const auto code = compile("paperLight", "ps_4_0"))
            d3d->CreatePixelShader(code->data(), code->size(), nullptr, paperLight.put());
        paperData = constants(d3d.get(), sizeof data);
        paperSurface = std::make_unique<PaperSurface>(d3d.get());
    }
    if (!hasPaper() || !dest.target)
        return false;
    if (!relief && data.edge[2] < .5f && stance.move == SCRoamEmerge)
        paperSurface->release();
    if (!relief && data.edge[0] <= .001f)
        return true;
    // Restrict the pass to the patch of paper covering this pose, even in a
    // maximized settings preview. No desktop image is bound to the shader.
    const float x = data.center[0], y = data.center[1], s = data.center[2];
    const auto sheet = PaperBounds::around(data.edge[1], data.edge[0] > .001f);
    const RECT area{std::max(clip.left, LONG(std::floor(x - sheet.left * s))),
                    std::max(clip.top, LONG(std::floor(y - sheet.top * s))),
                    std::min(clip.right, LONG(std::ceil(x + sheet.right * s))),
                    std::min(clip.bottom, LONG(std::ceil(y + sheet.bottom * s)))};
    if (area.right <= area.left || area.bottom <= area.top)
        return true;
    auto *d = context.get();
    // The fold never samples height. Inactive frames must not reuse a
    // previous crossing's relief or the pet atlas bound between passes.
    auto *height = relief ? paperSurface->write(d, cat, stance) : nullptr;
    if (relief && !height)
        return false;
    // Derive the slope sampling step from the actual texture used this
    // frame. A failed mesh sample can fall back even during a crossing.
    auto sheetData = data;
    sheetData.travel[0] = height && height == paperSurface->imprint.view.get() ? 1.f : 0.f;
    if (!pour(d, paperData.get(), &sheetData, sizeof sheetData))
        return false;
    d->IASetInputLayout(nullptr);
    d->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    d->VSSetShader(wholeVertex.get(), nullptr, 0);
    d->PSSetShader(paperLight.get(), nullptr, 0);
    d->PSSetConstantBuffers(0, 1, paperData.list());
    d->PSSetShaderResources(0, 1, &height);
    d->PSSetSamplers(0, 1, linear.list());
    d->OMSetDepthStencilState(flat.get(), 0);
    d->OMSetRenderTargets(1, dest.target.list(), nullptr);
    d->OMSetBlendState(over.get(), nullptr, 0xffffffff);
    d->RSSetState(both.get());
    const D3D11_VIEWPORT view{0, 0, float(dest.size.wide), float(dest.size.high), 0, 1};
    d->RSSetViewports(1, &view);
    d->RSSetScissorRects(1, &area);
    d->Draw(3, 0);
    ID3D11ShaderResourceView *none = nullptr;
    d->PSSetShaderResources(0, 1, &none);
    d->OMSetRenderTargets(0, nullptr, nullptr);
    return true;
}

void Studio::foresee() {
    static std::atomic<bool> begun{false};
    if (begun.exchange(true))
        return;
    if (const HANDLE t = CreateThread(nullptr, 0, [](void *) -> DWORD { return compile("dressedPixel", "ps_4_0") ? 0 : 1; }, nullptr, 0, nullptr))
        CloseHandle(t);
}
/// Made once somebody wants it.
bool Studio::dressedShader() {
    if (!dressedPixel && !std::exchange(triedDressed, true)) {
        const double t = now();
        if (const auto code = compile("dressedPixel", "ps_4_0"))
            d3d->CreatePixelShader(code->data(), code->size(), nullptr, dressedPixel.put());
        note("the shader for clothes took %.0f ms%s", 1000 * (now() - t), dressedPixel ? "" : ", and was refused");
    }
    return bool(dressedPixel);
}
bool Studio::makeSigns() {
    // One above the other in a picture, made by the Mac's own drawing of them. See Signs.swift.
    const auto file = Resource::find(L"SIGNS", L"PNG");
    if (!file)
        return false;
    int w = 0, h = 0;
    const auto pixels = decode(file, w, h);
    const int count = w > 0 ? h / w : 0;
    if (pixels.empty() || count < SCMarkKindCount)
        return false;
    int levels = 1;
    while (w >> levels > 8)
        levels++;
    levels = std::min(levels, 4);
    vector<vector<uint8_t>> kept;
    vector<D3D11_SUBRESOURCE_DATA> data;
    kept.reserve(size_t(count * levels));
    for (int n = 0; n < count; n++) {
        vector<uint8_t> now_(pixels.begin() + size_t(n) * w * w * 4, pixels.begin() + size_t(n + 1) * w * w * 4);
        for (int l = 0, side = w; l < levels; l++, side /= 2) {
            if (l) { // half as large, four pixels to one
                vector<uint8_t> half(size_t(side) * side * 4);
                for (int y = 0; y < side; y++)
                    for (int x = 0; x < side; x++)
                        for (int c = 0; c < 4; c++) {
                            const auto at = [&](int i, int j) { return int(now_[size_t((y * 2 + j) * side * 2 + x * 2 + i) * 4 + c]); };
                            half[size_t(y * side + x) * 4 + c] = uint8_t((at(0, 0) + at(1, 0) + at(0, 1) + at(1, 1) + 2) / 4);
                        }
                now_ = std::move(half);
            }
            kept.push_back(now_);
            data.push_back({kept.back().data(), UINT(side * 4), 0});
        }
    }
    const auto t = texture(d3d.get(), {w, w}, DXGI_FORMAT_B8G8R8A8_UNORM, 1, D3D11_BIND_SHADER_RESOURCE,
                           D3D11_USAGE_IMMUTABLE, data.data(), UINT(count), UINT(levels));
    return t && SUCCEEDED(d3d->CreateShaderResourceView(t.get(), nullptr, signs.put()));
}
namespace {
/// How he is dyed, which goes by what he is painted like. See dyedFur.
uint32_t markings(const wstring &name) {
    static const std::map<wstring, uint32_t> known{
        {L"Shadow", 1}, {L"Mochi", 2}, {L"Pebble", 2}, {L"Domino", 3}, {L"Koda", 3},  {L"Pepper", 3},  {L"Bruno", 3},
        {L"Latte", 4},  {L"Miso", 4},  {L"Poppy", 5},  {L"Frankie", 7}, {L"Pretzel", 7}, {L"Schnitzel", 7}, {L"Chai", 8}, {L"Atlas", 8},   {L"Dumpling", 9}};
    const auto i = known.find(name);
    return i == known.end() ? 6 : i->second;
}
void tint(float to[4], uint32_t dye, float a = 1) {
    const auto c = Finish::rgb(dye);
    to[0] = c[0], to[1] = c[1], to[2] = c[2], to[3] = a;
}
float luma(const float *rgb) { return rgb[0] * .32f + rgb[1] * .56f + rgb[2] * .12f; }
// Sample the fitted vertices once, before copying them to video memory. A
// two-tone coat often needs a different ink on each side of the face.
std::array<float, 3> furValues(const SCMesh &m, const SCVertex *rest, float eye) {
    std::array<float, 3> total{}, count{};
    if (m.partCount <= 2)
        return total;
    const auto kind = m.paints[m.parts[2].paint].kind;
    if (kind != SCPaintDyed && kind != SCPaintByAngle)
        return total;
    const auto &head = m.parts[2];
    for (uint32_t i = 0; i < head.count; i += 5) {
        const auto &v = rest[m.indices[head.first + i]];
        const auto &at = v.position;
        if (at[1] > -1.045f)
            continue;
        int region;
        if (std::abs(at[2] - 1.439f) < .046f && std::abs(std::abs(at[0]) - eye) < .087f)
            region = at[0] > 0 ? 0 : 1;
        else if (std::abs(at[0]) < .068f && std::abs(at[2] - 1.215f) < .054f)
            region = 2;
        else
            continue;
        if (!(v.uv[0] >= 0 && v.uv[0] <= 65535 && v.uv[1] >= 0 && v.uv[1] <= 255))
            continue;
        const auto packed = uint32_t(v.uv[0]);
        total[region] += ((packed >> 8) * .32f + (packed & 255) * .56f + v.uv[1] * .12f) / 255;
        count[region]++;
    }
    for (int i = 0; i < 3; ++i)
        total[i] /= std::max(count[i], 1.f);
    return total;
}
std::array<float, 4> eyelid(const float *rgb, float coat) {
    if (std::abs(luma(rgb) - coat) >= .27f)
        return {1, rgb[0], rgb[1], rgb[2]};
    if (coat < .42f)
        return {1, 1, .86f, .65f};
    return {1, .13f, .085f, .16f};
}
} // namespace
Studio::CacheUsage Studio::cacheUsage() const {
    CacheUsage usage{coats.size(), 0, coatBuilds, faces ? faces->rasters : 0};
    for (auto it = coats.begin(); it != coats.end(); ++it) {
        const auto *body = (*it)->vertices.get();
        if (std::none_of(coats.begin(), it, [body](const auto &c) { return c->vertices.get() == body; }))
            ++usage.bodies;
    }
    return usage;
}

Studio::Coat *Studio::remember(std::unique_ptr<Coat> fresh) {
    // Three independent actors may be drawn on every tick. A fourth body
    // leaves room for a transient preview. Keep the existing ten-outfit
    // bound as well, since most edits reuse a single fitted vertex buffer.
    constexpr size_t maxCoats = 10, maxBodies = SCLivePetLimit + 1;
    std::array<ID3D11Buffer *, maxBodies> live{fresh->vertices.get()};
    size_t used = 1;
    for (auto i = coats.rbegin(); i != coats.rend() && used < maxBodies; ++i) {
        auto *body = (*i)->vertices.get();
        if (std::find(live.begin(), live.end(), body) == live.end())
            live[used++] = body;
    }
    if (used == maxBodies)
        std::erase_if(coats, [&](const auto &c) {
            return std::find(live.begin(), live.end(), c->vertices.get()) == live.end();
        });
    if (coats.size() == maxCoats)
        coats.erase(coats.begin());
    coats.push_back(std::move(fresh));
    ++coatBuilds;
    return coats.back().get();
}

Studio::Coat *Studio::coat(const Cat &cat) {
    for (auto i = coats.end(); i != coats.begin();) {
        if ((*--i)->serial != cat.serial)
            continue;
        // A hit only moves owning pointers, never uploads or copies a mesh.
        if (i + 1 != coats.end())
            std::rotate(i, i + 1, coats.end());
        return coats.back().get();
    }
    const auto f = cat.finish.appearance(cat.family);
    const auto *look = f.design(cat.name);
    const auto fit = f.bodyFit(cat.name);
    const Coat *same = nullptr, *shape = nullptr;
    for (const auto &other : coats)
        if (other->body == cat.body) {
            same = other.get();
            if (other->fitted == fit && other->selection == f.wearing() &&
                (!cat.dog || bool(other->faceParts.mouth) == bool(f.creator->expressions.kind(FaceArt::Mouth))))
                shape = same;
        }
    const SCMesh m = sc_model_mesh(cat.model);
    auto c = std::make_unique<Coat>();
    c->serial = cat.serial, c->body = cat.body, c->fitted = fit;
    const auto buffer = [&](const void *from, size_t bytes, UINT bind, Ref<ID3D11Buffer> &to) {
        const D3D11_BUFFER_DESC b{UINT(bytes), D3D11_USAGE_IMMUTABLE, bind, 0, 0, 0};
        const D3D11_SUBRESOURCE_DATA d{from, 0, 0};
        return SUCCEEDED(d3d->CreateBuffer(&b, &d, to.put()));
    };
    if (cat.imported) {
        // Imported geometry owns the entire visible surface. Do not draw
        // the guide's eyes, jaws, clothing or markings through it.
        const auto &bound = *cat.imported;
        const auto &data = *bound.source;
        if (!buffer(bound.vertices.data(), bound.vertices.size() * sizeof(SCVertex), D3D11_BIND_VERTEX_BUFFER, c->vertices) ||
            !buffer(data.triangles.data(), data.triangles.size() * sizeof(uint32_t), D3D11_BIND_INDEX_BUFFER, c->indices))
            return nullptr;
        const float ink[] = {.19f, .14f, .23f, .94f};
        std::copy_n(ink, 4, c->line);
        if (data.uv.empty()) {
            Paint paint{};
            paint.kind = 9;
            c->parts.push_back({0, UINT(data.triangles.size()), paint});
        } else {
            c->shape[3] = -1;
            if (!buffer(data.uv.data(), data.uv.size() * sizeof(data.uv[0]), D3D11_BIND_VERTEX_BUFFER, c->mapUV))
                return nullptr;
            for (const auto &pic : data.images) {
                D3D11_SUBRESOURCE_DATA p{pic.rgba.data(), UINT(pic.width * 4), 0};
                auto t = texture(d3d.get(), {pic.width, pic.height}, DXGI_FORMAT_R8G8B8A8_UNORM, 1,
                                 D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_IMMUTABLE, &p);
                Ref<ID3D11ShaderResourceView> view;
                if (!t || FAILED(d3d->CreateShaderResourceView(t.get(), nullptr, view.put())))
                    return nullptr;
                c->pictures.push_back(view);
            }
            for (const auto &section : data.sections) {
                Paint paint{};
                paint.kind = section.image >= 0 ? 10 : 9;
                paint.picture = UINT(std::max(0, section.image));
                paint.room[0] = section.clampU;
                paint.room[1] = section.clampV;
                c->parts.push_back({section.first, section.count, paint});
            }
        }
        return remember(std::move(c));
    }
    // A design changes only the rest mesh. Indices, texture maps and animation stay shared.
    c->selection = f.wearing();
    const auto &art = f.creator->expressions;
    c->activeFeatures = art.active();
    c->inkFeatures = art.ink();
    c->detailed = !f.creator->detail.empty();
    if (c->detailed) {
        if (!f.creator->detail.valid())
            return nullptr;
        c->detailStyle = f.creator->detail.native();
    }
    if (c->activeFeatures || c->detailed) {
        const auto nose = f.regions[FurColors::Nose];
        c->faceParts = art.native(fit.face.native(), f.eyes ? int(*f.eyes) : look ? int(look->info.iris) : -1,
                                  f.otherEye ? int(*f.otherEye) : -1, nose ? int(*nose) : -1);
        for (int i = 0; i < FaceArt::Count; ++i)
            if (art.kind(i) == -1)
                for (const auto &frame : art.frames[i]) c->trackKeys[i].push_back(frame.key());
    }
    // Stock drawings use the original socket constants. Interchangeable
    // features use the actual eye centers of this rig, even if the mesh
    // was cached while the pet still had its stock face.
    if (shape && (bool(shape->activeFeatures) == bool(c->activeFeatures) || !fit.face.empty()))
        c->sockets = shape->sockets;
    else if (!fit.face.empty() || c->activeFeatures)
        c->sockets = sc_creator_face_fit(cat.model, fit.face.native());
    else if (cat.family == SCSpeciesRabbit) c->sockets.eyeX = .323f;
    // Keep the fitted copy alive through the face and accessory uploads.
    // A cold three-pet scene must not repeat the same sculpt for each kit.
    vector<SCVertex> styled;
    const SCVertex *rest = nullptr;
    if (shape) {
        c->vertices = shape->vertices;
        c->faceValues = shape->faceValues;
        c->jawV = shape->jawV, c->jawI = shape->jawI, c->fit = shape->fit;
        c->mouthCount = shape->mouthCount, c->headCount = shape->headCount;
        c->kitV = shape->kitV, c->kitI = shape->kitI, c->kit = shape->kit, c->kitCount = shape->kitCount;
        c->tools = shape->tools;
    } else {
        rest = c->fitted.apply(cat.model, m, styled);
        if (!rest && look) {
            // Keep the base available if a later catalogue drops a design.
            look = nullptr;
            c->fitted.design = 0;
            rest = c->fitted.apply(cat.model, m, styled);
        }
        if (!rest || !buffer(rest, size_t(m.vertexCount) * sizeof(SCVertex), D3D11_BIND_VERTEX_BUFFER, c->vertices))
            return nullptr;
        if (!cat.dog)
            c->faceValues = furValues(m, rest, c->sockets.eyeX);
        if (cat.dog && c->faceParts.mouth == 0) {
            SCMuzzleMesh head{};
            if (auto *life = sc_muzzle_make(cat.model, rest, m.vertexCount, &head)) {
                c->fit = head.fit;
                c->headCount = head.headCount, c->mouthCount = head.mouthCount;
                const bool ok = buffer(head.vertices, size_t(head.vertexCount) * sizeof(SCVertex), D3D11_BIND_VERTEX_BUFFER, c->jawV) &&
                    buffer(head.indices, size_t(head.headCount + head.mouthCount) * sizeof(uint32_t), D3D11_BIND_INDEX_BUFFER, c->jawI);
                sc_muzzle_free(life);
                if (!ok) return nullptr;
            }
        }
        if (f.hasSet()) {
            SCMemeMesh kit{};
            if (auto *life = f.meme ? sc_meme_make(cat.model, f.meme, rest, m.vertexCount, &kit)
                                    : sc_set_make(cat.model, parts(f.pieces), rest, m.vertexCount, &kit)) {
                c->kit = kit.fit;
                c->kitCount = kit.indexCount;
                const bool ok = buffer(kit.vertices, size_t(kit.vertexCount) * sizeof(SCVertex), D3D11_BIND_VERTEX_BUFFER, c->kitV) &&
                    buffer(kit.indices, size_t(kit.indexCount) * sizeof(uint32_t), D3D11_BIND_INDEX_BUFFER, c->kitI);
                sc_meme_free(life);
                if (!ok) return nullptr;
            }
        }
    }
    if (!decorate(*c, cat, shape, rest)) return nullptr;
    c->ink = f.coat.value_or(look ? look->info.coat : sc_model_ink(cat.model));
    if (same)
        c->indices = same->indices, c->pictures = same->pictures;
    else {
        if (!buffer(m.indices, size_t(m.indexCount) * 4, D3D11_BIND_INDEX_BUFFER, c->indices))
            return nullptr;
        const int side = m.pictureSide;
        for (int i = 0; i < m.pictureCount; i++) {
            D3D11_SUBRESOURCE_DATA p{m.pictures + size_t(i) * side * side * 4, UINT(side * 4), 0};
            const auto t = texture(d3d.get(), {side, side}, DXGI_FORMAT_R8G8B8A8_UNORM, 1, D3D11_BIND_SHADER_RESOURCE,
                                   D3D11_USAGE_IMMUTABLE, &p);
            Ref<ID3D11ShaderResourceView> v;
            if (!t || FAILED(d3d->CreateShaderResourceView(t.get(), nullptr, v.put())))
                return nullptr;
            c->pictures.push_back(v);
        }
    }
    if (!cat.trim.indices.empty()) {
        if (!buffer(cat.trim.vertices.data(), cat.trim.vertices.size() * sizeof(SCVertex), D3D11_BIND_VERTEX_BUFFER, c->trimVertices) ||
            !buffer(cat.trim.indices.data(), cat.trim.indices.size() * 4, D3D11_BIND_INDEX_BUFFER, c->trimIndices))
            return nullptr;
        c->trimCount = UINT(cat.trim.indices.size());
        c->trim.kind = 8;
        c->trim.capePhase = f.back == Back::confetti ? 0.f : -1.f;
        tint(c->trim.colour, f.fabric);
        c->trim.room[0] = f.hatColour(), c->trim.room[1] = f.clothColour(), c->trim.extra[0] = f.glassColour(), c->trim.extra[1] = f.backColour();
    }
    c->shape[0] = float(f.ears), c->shape[1] = f.face == Finish::Round ? 1.105f : f.face == Finish::Narrow ? .908f : 1, c->shape[2] = float(f.tail);
    c->shape[3] = f.tip == Finish::Unpainted ? 0.f : float(sc_tail_joints(cat.model));
    c->dressed = f.clothes != Clothes::none || f.marks != Finish::OwnMarks;
    for (int i = 0; i < m.paintCount; i++)
        if (m.paints[i].kind == SCPaintOutline)
            std::copy_n(m.paints[i].colour, 4, c->line);
    auto contrast = c->faceValues;
    const bool recolored = c->fitted.recolor();
    if (!recolored && f.coat) {
        const float value = luma(Finish::rgb(*f.coat).data());
        if ((f.setAction() == SCFlourishGnarp && !f.ownMemeCoat) || (!look && cat.name == L"Shadow"))
            contrast.fill(value);
        else if (!look && (cat.name == L"Mochi" || cat.name == L"Pebble"))
            for (float &v : contrast)
                v = (.36f + .64f * v) * value;
    }
    if (f.marks == Finish::Blaze)
        contrast[2] = luma(Finish::rgb(f.markDye.value_or(Finish::cream)).data());
    for (int i = 0; i < m.partCount; i++) {
        const auto &part = m.parts[i];
        const auto &p = m.paints[part.paint];
        if (c->faceParts.eyes && part.count) {
            const auto joint = m.vertices[m.indices[part.first]].bones[0];
            if ((joint >= 8 && joint <= 11) || (joint >= 13 && joint <= 16)) continue;
        }
        if (i == 3 && cat.dog && c->faceParts.nose) continue;
        // The opening now follows the head itself. Skip both flat inserts
        // bound to Jaw, while preserving their vertices and the shared rig.
        if (p.kind == SCPaintFlat && part.count && m.vertices[m.indices[part.first]].bones[0] == 6)
            continue;
        Paint paint{{p.colour[0], p.colour[1], p.colour[2], p.colour[3]}, p.kind, p.picture, {}, {}};
        if (!cat.dog && p.kind == SCPaintFlat && part.count) {
            const auto joint = m.vertices[m.indices[part.first]].bones[0];
            if (joint == 11 || joint == 16) {
                // Closing the iris and rim together prevents gaps in a wink.
                if (joint == 11)
                    c->lidL = eyelid(p.colour, contrast[0]);
                else
                    c->lidR = eyelid(p.colour, contrast[1]);
                if (cat.family == SCSpeciesRabbit)
                    c->lidL[0] = 2;
                continue;
            }
            if (joint == 8 || joint == 13)
                paint.partHint = 3;
        }
        if (p.kind == SCPaintDyed || p.kind == SCPaintByAngle) {
            if (recolored && p.kind == SCPaintByAngle)
                paint.room[0] = 11;
            // A dog's nose is the first small part after his trunk, tail and head, and stays as it is.
            if (i == 2) {
                paint.partHint = cat.dog ? 2 : cat.family == SCSpeciesRabbit ? 6 : 1;
                paint.muzzleTone = contrast[2];
                paint.noseScale = c->sockets.noseScale;
                paint.muzzleScale = c->sockets.muzzleScale;
                paint.hasDetail = c->detail ? 1 : 0;
                if (!cat.dog && c->fitted.regions[FurColors::Nose])
                    tint(paint.colour, *c->fitted.regions[FurColors::Nose], 2.f);
            }
            if (!recolored && !look && f.coat && !(cat.dog && i == 3)) {
                tint(paint.colour, *f.coat);
                paint.room[0] = markings(cat.name);
            }
            if ((f.setAction() == SCFlourishGnarp || f.setAction() == SCFlourishGeeble) &&
                !f.ownMemeCoat && f.coat && !(cat.dog && i == 3)) {
                tint(paint.colour, *f.coat);
                paint.room[0] = cat.name == L"Shadow" ? 1u : 10u;
            }
            if (i == 0 && f.wear != Wear::none)
                paint.room[1] = f.fabric << 8 | uint32_t(f.pattern) << 4 | uint32_t(f.wear);
            if (i == 0 && f.clothes != Clothes::none)
                paint.extra[0] = f.clothColour() << 8 | uint32_t(f.clothes);
            if (i == 1 && f.tip != Finish::Unpainted)
                paint.extra[0] = f.tipColor.value_or(0xfff2d2) << 8 | 128u | f.tip;
            if (i <= 2 && f.marks != Finish::OwnMarks)
                paint.extra[1] = f.markDye.value_or(Finish::cream) << 8 | uint32_t(i) << 4 | f.marks;
        } else if (p.kind == SCPaintByMap && p.picture == 1 && part.count > 0) {
            const auto &start = m.vertices[m.indices[part.first]];
            const bool right = start.position[0] < 0;
            const auto joint = start.bones[0];
            if (joint == 8 || joint == 9 || joint == 13 || joint == 14) {
                paint.partHint = cat.dog ? 4 : 3;
                paint.kind = 6;
                paint.colour[3] = -1;
            }
            auto eye = right && f.otherEye ? f.otherEye : f.eyes;
            if (!eye && look)
                eye = look->info.iris;
            if (eye) {
                paint.kind = 6;
                tint(paint.colour, *eye, cat.dog ? .718f : cat.name == L"Shadow" ? .752f : .66f);
            }
            if (f.glint != Finish::Natural) {
                if (paint.kind != 6)
                    paint.colour[3] = -1;
                paint.kind = 6;
                paint.room[0] = f.glint;
                paint.room[1] = f.glintColor.value_or(0xfff8de);
            }
        } else if (p.kind == SCPaintByMap && p.picture == 2 && f.beans) {
            paint.kind = 7;
            tint(paint.colour, *f.beans);
        }
        if (i == 2 && c->headCount) {
            c->headPaint = paint;
            // Pond pets use the fitted jaw and custom ink, without a canine cleft.
            c->headPaint.partHint = c->fit.profile ? 7 : 5;
        } else {
            c->parts.push_back({part.first, part.count, paint});
        }
    }
    if (look)
        tint(c->line, look->info.outline, .78f);
    if (f.coat) {
        // A pale coat needs a dark line on a white desktop, and a dark one a pale line.
        const auto d = Finish::rgb(*f.coat);
        const bool dark = d[0] * .21f + d[1] * .72f + d[2] * .07f < .35f;
        const float pale[] = {1, .96f, .87f, .83f}, ink[] = {d[0] * .33f + .16f, d[1] * .33f + .13f, d[2] * .33f + .18f, .70f};
        std::copy_n(dark ? pale : ink, 4, c->line);
    }
    return remember(std::move(c));
}
/// The surfaces he is drawn on before the finished picture. They grow to the largest picture
/// asked for and are then used over and over.
bool Studio::ready(Easel &easel, Size s, UINT samples) {
    if (easel.size.wide >= s.wide && easel.size.high >= s.high)
        return true;
    s = {std::max(s.wide, easel.size.wide), std::max(s.high, easel.size.high)};
    Easel e;
    e.size = s;
    // A very large picture gets by with fewer, and takes half the memory.
    const UINT fine = double(s.wide) * s.high > 1200. * 1200. ? std::min(samples, 4u) : samples;
    e.rough = texture(d3d.get(), s, DXGI_FORMAT_B8G8R8A8_UNORM, fine, D3D11_BIND_RENDER_TARGET);
    e.distance = texture(d3d.get(), s, DXGI_FORMAT_D32_FLOAT, fine, D3D11_BIND_DEPTH_STENCIL);
    e.clean = texture(d3d.get(), s, DXGI_FORMAT_B8G8R8A8_UNORM, 1, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET);
    if (!e.rough || !e.distance || !e.clean ||
        FAILED(d3d->CreateRenderTargetView(e.rough.get(), nullptr, e.roughTarget.put())) ||
        FAILED(d3d->CreateDepthStencilView(e.distance.get(), nullptr, e.distanceTarget.put())) ||
        FAILED(d3d->CreateShaderResourceView(e.clean.get(), nullptr, e.cleanView.put())))
        return false;
    easel = e;
    return true;
}
std::shared_ptr<Studio::Canvas> Studio::canvas(Size s) {
    s = {std::max(1, s.wide), std::max(1, s.high)};
    auto c = std::make_shared<Canvas>();
    c->size = s;
    c->texture = texture(d3d.get(), s, DXGI_FORMAT_B8G8R8A8_UNORM, 1, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET);
    if (!c->texture || FAILED(d3d->CreateRenderTargetView(c->texture.get(), nullptr, c->target.put())) ||
        FAILED(d3d->CreateShaderResourceView(c->texture.get(), nullptr, c->view.put())))
        return nullptr;
    const auto surface = c->texture.as<IDXGISurface>();
    const auto how = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,
                                             D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    const HRESULT r = context2d->CreateBitmapFromDxgiSurface(surface.get(), &how, c->page.put());
    if (FAILED(r))
        note("canvas %dx%d can't be written on: %08lx", s.wide, s.high, r);
    return c;
}
std::shared_ptr<Studio::Canvas> Studio::wrap(IDXGISurface *surface, float dpi) {
    auto c = std::make_shared<Canvas>();
    DXGI_SURFACE_DESC d{};
    if (!surface || FAILED(surface->GetDesc(&d)) || FAILED(surface->QueryInterface(__uuidof(ID3D11Texture2D), c->texture.any())) ||
        FAILED(d3d->CreateRenderTargetView(c->texture.get(), nullptr, c->target.put())))
        return nullptr;
    c->size = {int(d.Width), int(d.Height)};
    const auto how = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                             D2D1::PixelFormat(d.Format, D2D1_ALPHA_MODE_IGNORE), dpi, dpi);
    if (FAILED(context2d->CreateBitmapFromDxgiSurface(surface, &how, c->page.put())))
        return nullptr;
    return c;
}
void Studio::clear(Canvas &c, Colour k) {
    const float v[] = {k.r * k.a, k.g * k.a, k.b * k.a, k.a};
    context->ClearRenderTargetView(c.target.get(), v);
}
bool Studio::draw(const Cat &cat, const SCPortrait &p, Canvas &to, double x, double y, bool outline, bool body,
                  const RECT *within, bool mouthInk, int artTool, FrameSelection face) {
    return render(stage, samples, cat, p, to, x, y, outline, body, within, mouthInk, false, artTool, face);
}
bool Studio::paperPet(const Cat &cat, const SCPortrait &p, Canvas &to, double x, double y,
                      const RECT &within, const Paper &paper) {
    // The cut still works if the separate lighting texture was unavailable.
    if (!paperSurface || !paperSurface->finish || !paperSurface->sign || !paperData ||
        !pour(context.get(), paperData.get(), &paper, sizeof paper))
        return false;
    return render(stage, samples, cat, p, to, x, y, true, true, &within, true, false, SCArtNone, {}, &paper);
}
bool Studio::piece(const Cat &cat, int slot, Canvas &to, double magnification) {
    if (slot < SCSetHead || slot > SCSetBack || !cat.finish.wearing()[slot])
        return false;
    const bool pack = slot == SCSetBack;
    const double yaw = pack ? -1.14 : cat.finish.pieces[SCSetDetail] == SCFlourishSolo ? .98 : pieceSlots[slot].yaw;
    SCPortrait p{};
    sc_model_portrait(cat.motion(), SCIdle, .05, yaw, to.size.wide * magnification, &p);
    const auto head = projectFace(p, {}, {0, -.75, 1.89, 1}, -2.);
    if (!head)
        return false;
    const double x = to.size.wide * .5 - (pack ? 0 : head->x);
    const double y = to.size.high * .5 + (pack ? p.span * 1.38 : -head->y);
    clear(to);
    return render(stage, samples, cat, p, to, x, y, false, false, nullptr, false, true);
}
bool Studio::render(Easel &easel, UINT samples, const Cat &cat, const SCPortrait &p, Canvas &to, double x, double y,
                    bool outline, bool body, const RECT *within, bool mouthInk, bool pieceOnly, int artTool,
                    FrameSelection face, const Paper *inside) {
    Coat *c = coat(cat);
    if (!c || p.boneCount <= 0 || (pieceOnly && !c->kitCount))
        return false;
    // Only the part of a large page that he needs, or it would all be gone over again.
    const double unit = p.span, tile = unit * 4.76;
    RECT box{LONG(std::floor(x - tile * .80)), LONG(std::floor(y - tile * 1.02)), LONG(std::ceil(x + tile * .80)), LONG(std::ceil(y + tile * .50))};
    const RECT page{0, 0, to.size.wide, to.size.high};
    if (!IntersectRect(&box, &box, &page) || (within && !IntersectRect(&box, &box, within)))
        return true;
    // Whole pixels, so that nothing changes by where the part begins.
    const Size part{int(box.right - box.left), int(box.bottom - box.top)};
    if (!ready(easel, part, samples))
        return false;
    const double cy = std::cos(p.yaw), sy = std::sin(p.yaw), ce = std::cos(p.elevation), se = std::sin(p.elevation);
    View v{};
    v.turn[0] = float(cy), v.turn[1] = float(sy), v.turn[2] = float(ce), v.turn[3] = float(se);
    v.place[0] = float(x - box.left), v.place[1] = float(y - box.top), v.place[2] = float(unit);
    // Tile coordinates already include the Windows display scale. A full
    // outline swallows the thin whiskers on these two stock heads.
    const bool whiskers = !cat.imported && (cat.name == L"Nimbus" || cat.name == L"Lilac");
    const double edge = tile * 4.2 / 384;
    const double line = whiskers ? std::min(edge, std::max(.85, tile * 1.12 / 384)) : edge;
    v.place[3] = outline ? float(line) : 0;
    v.area[0] = float(easel.size.wide), v.area[1] = float(easel.size.high);
    std::copy_n(c->line, 4, v.line);
    std::copy_n(c->shape, 4, v.shape);
    std::copy_n(c->lidL.data(), 4, v.lidL);
    std::copy_n(c->lidR.data(), 4, v.lidR);
    v.socket[0] = c->sockets.eyeX;
    v.socket[1] = c->sockets.eyeZ;
    v.socket[2] = c->sockets.eyeScale;
    static_assert(SCMouthGecko == 2 && SCMouthTurtle == 3);
    v.socket[3] = float(templeProfile(cat));
    const auto *held = body && artTool != SCArtNone && p.impactAlpha <= 0 && !p.reaction && p.desk <= 0
                           ? c->implement(d3d.get(), cat, artTool)
                           : nullptr;
    auto drawn = p;
    if (held) {
        drawn.face.jaw = c->headCount ? .27f : .16f;
        drawn.face.articulation = 0;
    }
    v.area[3] = drawn.face.articulation;
    v.feeling[0] = p.face.pupil, v.feeling[1] = p.face.glint, v.feeling[2] = p.face.joy, v.feeling[3] = drawn.face.jaw;

    auto *d = context.get();
    ID3D11ShaderResourceView *const none[6] = {};
    if (body && c->activeFeatures) {
        v.featureFlags[0] = cat.dog ? 1 : cat.family == SCSpeciesRabbit ? 2 : 0;
        v.featureFlags[1] = c->activeFeatures;
        if (c->inkFeatures) {
            // The motion sampler sees the original expression, before the
            // pose copy acquires a muzzle, custom lip joint or other edits.
            if (!faces) faces = std::make_unique<FaceCache>();
            if (!faces->bind(d3d.get(), d, *c, p, v, face)) return false;
            v.ink = sc_face_ink_motion(cat.model, &p);
        }
    }
    d->PSSetShaderResources(0, 2, none);
    d->HSSetShader(nullptr, nullptr, 0);
    d->DSSetShader(nullptr, nullptr, 0);
    d->GSSetShader(nullptr, nullptr, 0);
    d->RSSetState(both.get());
    d->VSSetConstantBuffers(0, 1, viewData.list());
    d->VSSetConstantBuffers(1, 1, skinData.list());
    d->VSSetConstantBuffers(2, 1, paintData.list());
    d->VSSetConstantBuffers(4, 1, signData.list());
    d->PSSetConstantBuffers(0, 1, viewData.list());
    d->PSSetConstantBuffers(2, 1, paintData.list());
    d->PSSetConstantBuffers(3, 1, poolData.list());
    d->PSSetConstantBuffers(4, 1, signData.list());
    d->PSSetSamplers(0, 1, linear.list());

    // His shape.
    const float nothing[4] = {};
    v.origin[2] = -c->kit.tipY;
    v.origin[3] = c->pose(cat, drawn, body, pieceOnly);
    pour(d, viewData.get(), &v, sizeof v);
    pour(d, skinData.get(), drawn.skin, size_t(drawn.boneCount) * 48);
    d->ClearRenderTargetView(easel.roughTarget.get(), nothing);
    d->ClearDepthStencilView(easel.distanceTarget.get(), D3D11_CLEAR_DEPTH, 1, 0);
    d->OMSetRenderTargets(1, easel.roughTarget.list(), easel.distanceTarget.get());
    D3D11_VIEWPORT window{0, 0, float(easel.size.wide), float(easel.size.high), 0, 1};
    RECT scissor{0, 0, part.wide, part.high};
    d->RSSetViewports(1, &window);
    d->RSSetScissorRects(1, &scissor);
    d->OMSetBlendState(solid.get(), nullptr, 0xffffffff);
    d->OMSetDepthStencilState(nearer.get(), 0);
    d->IASetInputLayout(layout.get());
    d->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    const UINT stride = sizeof(SCVertex), offset = 0;
    const UINT strides[] = {stride, c->mapUV ? 8u : 0u, c->inkV ? 4u : 0u};
    const UINT offsets[] = {0, 0, 0};
    ID3D11Buffer *streams[] = {c->vertices.get(), c->mapUV ? c->mapUV.get() : c->vertices.get(),
                               c->inkV ? c->inkV.get() : clearInk.get()};
    d->IASetVertexBuffers(0, 3, streams, strides, offsets);
    d->IASetIndexBuffer(c->indices.get(), DXGI_FORMAT_R32_UINT, 0);
    d->VSSetShader(poseVertex.get(), nullptr, 0);
    d->PSSetShader(c->dressed && dressedShader() ? dressedPixel.get() : paintPixel.get(), nullptr, 0);
    if (c->detail) d->PSSetShaderResources(2, 1, c->detail.list());
    for (const auto &run : c->parts) {
        if (!body)
            break;
        Paint paint = run.paint;
        if (!mouthInk && (paint.partHint == 1 || paint.partHint == 6))
            paint.partHint = 0;
        pour(d, paintData.get(), &paint, sizeof paint);
        if (!c->pictures.empty())
            d->PSSetShaderResources(0, 1, c->pictures[std::min(c->pictures.size() - 1, size_t(run.paint.picture))].list());
        d->DrawIndexed(run.count, run.first, 0);
    }
    if (body && c->headCount) {
        if (c->jawInkV) d->IASetVertexBuffers(2, 1, c->jawInkV.list(), strides + 2, &offset);
        d->IASetVertexBuffers(0, 1, c->jawV.list(), &stride, &offset);
        d->IASetIndexBuffer(c->jawI.get(), DXGI_FORMAT_R32_UINT, 0);
        const auto &head = c->headPaint;
        if (!c->pictures.empty())
            d->PSSetShaderResources(0, 1, c->pictures[std::min(c->pictures.size() - 1, size_t(head.picture))].list());
        pour(d, paintData.get(), &head, sizeof head);
        d->DrawIndexed(c->headCount, 0, 0);
        Paint lining{};
        lining.kind = SCPaintDyed;
        pour(d, paintData.get(), &lining, sizeof lining);
        d->DrawIndexed(c->mouthCount, c->headCount, 0);
    }
    if (c->inkV && (c->kitCount || c->wearCount || c->faceCount || held || c->trimCount))
        d->IASetVertexBuffers(2, 1, clearInk.list(), &offset, &offset);
    const auto drawPersonal = [&] {
        Paint surface{};
        surface.kind = 9;
        pour(d, paintData.get(), &surface, sizeof surface);
        if (c->faceCount) {
            d->IASetVertexBuffers(0, 1, c->faceV.list(), &stride, &offset);
            d->IASetIndexBuffer(c->faceI.get(), DXGI_FORMAT_R32_UINT, 0);
            d->DrawIndexed(c->faceCount, 0, 0);
        }
        if (c->wearCount) {
            d->IASetVertexBuffers(0, 1, c->wearV.list(), &stride, &offset);
            d->IASetIndexBuffer(c->wearI.get(), DXGI_FORMAT_R32_UINT, 0);
            d->DrawIndexed(c->wearCount, 0, 0);
        }
    };
    const bool personal = body && (c->faceCount || c->wearCount);
    // Preserve the order (including equal-depth ties) of v1–3 designs.
    if (personal && !c->detailed)
        drawPersonal();
    if ((body || pieceOnly) && c->kitCount) {
        Paint outfit{};
        outfit.kind = 9;
        pour(d, paintData.get(), &outfit, sizeof outfit);
        d->IASetVertexBuffers(0, 1, c->kitV.list(), &stride, &offset);
        d->IASetIndexBuffer(c->kitI.get(), DXGI_FORMAT_R32_UINT, 0);
        d->DrawIndexed(c->kitCount, 0, 0);
    }
    if (held) {
        Paint paint{};
        paint.kind = 9;
        pour(d, paintData.get(), &paint, sizeof paint);
        d->IASetVertexBuffers(0, 1, held->vertices.list(), &stride, &offset);
        d->IASetIndexBuffer(held->indices.get(), DXGI_FORMAT_R32_UINT, 0);
        d->DrawIndexed(held->count, 0, 0);
    }
    if (body && c->trimCount) {
        auto trim = c->trim;
        if (trim.capePhase >= 0 && std::isfinite(p.expressionPhase))
            trim.capePhase = float(std::clamp(p.expressionPhase, 0., 1.));
        pour(d, paintData.get(), &trim, sizeof trim);
        d->IASetVertexBuffers(0, 1, c->trimVertices.list(), &stride, &offset);
        d->IASetIndexBuffer(c->trimIndices.get(), DXGI_FORMAT_R32_UINT, 0);
        d->DrawIndexed(c->trimCount, 0, 0);
    }
    if (personal && c->detailed) {
        // Slots 49–63 also animate a dog's muzzle. Only after the body,
        // tongue, normal wardrobe and props have consumed their matrices
        // may we repurpose those slots on the private drawing copy.
        sc_detail_pose(cat.model, c->detailStyle, &drawn);
        pour(d, skinData.get(), drawn.skin, sizeof drawn.skin);
        drawPersonal();
    }
    if (samples > 1)
        d->ResolveSubresource(easel.clean.get(), 0, easel.rough.get(), 0, DXGI_FORMAT_B8G8R8A8_UNORM);
    else
        d->CopyResource(easel.clean.get(), easel.rough.get());

    // The shade under him, the line around him, and the small signs about him.
    Pools pools{};
    int count = 0;
    for (int i = 0; i < p.poolCount && body; i++) {
        const double px = p.pools[i][0], py = p.pools[i][1], pz = p.pools[i][2], radius = p.pools[i][3];
        const double gap = std::max(0., pz - radius * .83), weight = p.pools[i][4] * std::exp(-gap * 1.82);
        if (weight < .006)
            continue;
        const double across = px * cy - py * sy + .046 * pz, away = px * sy + py * cy - .055 * pz;
        pools.at[count][0] = float(v.place[0] + unit * across);
        pools.at[count][1] = float(v.place[1] - unit * away * se);
        pools.at[count][2] = float(1 / (unit * (radius * .88 + .18 * gap)));
        pools.at[count][3] = float(1 / (unit * (radius * .42 + .133 * gap)));
        pools.weight[count++][0] = float(weight);
    }
    pour(d, poolData.get(), &pools, sizeof pools);
    v.area[0] = float(part.wide), v.area[1] = float(part.high), v.area[2] = float(count);
    v.origin[0] = float(box.left), v.origin[1] = float(box.top);
    pour(d, viewData.get(), &v, sizeof v);
    d->OMSetRenderTargets(1, to.target.list(), nullptr);
    d->OMSetDepthStencilState(flat.get(), 0);
    d->OMSetBlendState(over.get(), nullptr, 0xffffffff);
    window = {0, 0, float(part.wide), float(part.high), 0, 1};
    window.TopLeftX = float(box.left), window.TopLeftY = float(box.top);
    d->RSSetViewports(1, &window);
    d->RSSetScissorRects(1, &box);
    d->IASetInputLayout(nullptr);
    // Mask the assembled animal in final canvas coordinates. This includes
    // the shadow and outline even when the internal render tile is cropped.
    if (inside)
        d->PSSetConstantBuffers(5, 1, paperData.list());
    const auto pin = [&](bool behind) {
        d->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        d->VSSetShader(signVertex.get(), nullptr, 0);
        d->PSSetShader(inside ? paperSurface->sign.get() : signPixel.get(), nullptr, 0);
        d->PSSetShaderResources(1, 1, signs.list());
        if (p.impactAlpha > 0) {
            if (behind == (p.impactAge > .345f)) {
                const Sign mark{{v.place[0], v.place[1] - float(tile * .133), float(tile * .495), 1.f},
                                {1.f, 0.f, p.impactAlpha, -1.f}};
                Paint ink{};
                tint(ink.colour, c->ink, p.impactAge);
                pour(d, paintData.get(), &ink, sizeof ink);
                pour(d, signData.get(), &mark, sizeof mark);
                d->Draw(4, 0);
            }
            return;
        }
        for (int i = 0; i < p.markCount; i++) {
            const auto &m = p.marks[i];
            if ((m.behind != 0) != behind)
                continue;
            const Sign s{{float(v.place[0] + m.at.x), float(v.place[1] + m.at.y), float(m.size / 2), float(m.squash)},
                         {float(std::cos(m.angle)), float(std::sin(m.angle)), float(m.alpha), float(m.kind)}};
            pour(d, signData.get(), &s, sizeof s);
            d->Draw(4, 0);
        }
    };
    pin(true);
    d->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    d->VSSetShader(wholeVertex.get(), nullptr, 0);
    d->PSSetShader(inside ? paperSurface->finish.get() : finishPixel.get(), nullptr, 0);
    d->PSSetShaderResources(0, 1, easel.cleanView.list());
    d->Draw(3, 0);
    pin(false);
    if (inside) {
        ID3D11Buffer *empty = nullptr;
        d->PSSetConstantBuffers(5, 1, &empty);
    }
    d->PSSetShaderResources(0, c->inkFeatures ? 6 : 3, none);
    ID3D11RenderTargetView *const nowhere = nullptr;
    d->OMSetRenderTargets(1, &nowhere, nullptr);
    return true;
}
std::shared_ptr<Studio::Canvas> Studio::still(const Cat &cat, int clip, double phase, double yaw, int side, bool outline) {
    auto c = canvas({side, side});
    if (!c)
        return nullptr;
    clear(*c);
    // A little smaller than a cell would allow, or a flung tail would not fit.
    SCPortrait p{};
    sc_model_portrait(cat.motion(), clip, phase, yaw, side / 1.54 * .9, &p);
    return draw(cat, p, *c, side / 2., side * sc_pivot_y(), outline) ? c : nullptr;
}
// Downsample on the GPU, without a CPU round trip or a change to the live pet's AA.
bool Studio::reducePortrait(Canvas &to) {
    if (!portraitPixel) {
        const auto code = compile("portraitPixel", "ps_4_0");
        if (!code || FAILED(d3d->CreatePixelShader(code->data(), code->size(), nullptr, portraitPixel.put())))
            return false;
    }
    auto *d = context.get();
    const D3D11_VIEWPORT view{0, 0, float(to.size.wide), float(to.size.high), 0, 1};
    const RECT clip{0, 0, to.size.wide, to.size.high};
    d->RSSetViewports(1, &view);
    d->RSSetScissorRects(1, &clip);
    d->OMSetRenderTargets(1, to.target.list(), nullptr);
    d->OMSetBlendState(solid.get(), nullptr, 0xffffffff);
    d->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    d->VSSetShader(wholeVertex.get(), nullptr, 0);
    d->PSSetShader(portraitPixel.get(), nullptr, 0);
    d->PSSetShaderResources(0, 1, portraitImage->view.list());
    d->Draw(3, 0);
    ID3D11ShaderResourceView *none = nullptr;
    d->PSSetShaderResources(0, 1, &none);
    d->OMSetRenderTargets(0, nullptr, nullptr);
    return true;
}
std::shared_ptr<Studio::Canvas> Studio::bust(const Cat &cat, double brow, int side) {
    auto c = canvas({side, side});
    if (!c)
        return nullptr;
    const auto face = [&](Easel &surface, UINT count, Canvas &dest, int width) {
        clear(dest);
        SCPortrait p{};
        if (cat.imported) {
            sc_model_portrait(cat.motion(), SCSit, .02, -.42, width * .99, &p);
            return render(surface, count, cat, p, dest, width * .54, width * .83);
        }
        const bool tall = cat.finish.tall();
        const auto extra = StudioBounds::forPet(cat);
        double zoom = cat.finish.silhouette() ? 1.21 : tall ? 1.34 : 1.62;
        double center = tall ? .64 : brow, eyeLineX = .5;
        // The 144-pixel gallery tile is anchored by the head. Keep the
        // tail and frills in frame even when the visible template is
        // renamed or the user chooses a different movement guide.
        if (cat.name == L"Lotus") {
            zoom = .89;
            eyeLineX = .325;
            center = tall ? .56 : .50;
        } else if (cat.name == L"Kiwi") {
            zoom = .88;
            eyeLineX = .30;
            center = tall ? .54 : .445;
        } else if (cat.name == L"Shelly") {
            zoom = std::min(zoom, 1.20);
            eyeLineX = .34;
            center = tall ? .59 : .53;
        } else if (cat.name == L"Oat" || cat.name == L"Clove") {
            zoom = std::min(zoom, tall ? 1.21 : 1.37);
            eyeLineX = .39;
            center = tall ? .455 : .375;
        } else if (cat.name == L"Nimbus" || cat.name == L"Lilac") {
            zoom = std::min(zoom, 1.02);
            eyeLineX = .455;
            center = .40;
        } else if (cat.name == L"Burr" || cat.name == L"Posy") {
            zoom = std::min(zoom, 1.36);
            eyeLineX = .37;
            center = tall ? .59 : .545;
        }
        zoom /= 1. + .31 * extra.crown + .14 * extra.sides;
        sc_model_portrait(cat.motion(), SCSit, .02, -.42, width * zoom, &p);
        return render(surface, count, cat, p, dest, width * eyeLineX - p.head.x, width * center - p.head.y);
    };
    // On some drivers hardware MSAA changes colours between fixed-pose draws.
    // Give saved faces and cached wardrobe thumbnails a stable 3 x 3 sample grid.
    // Cap the scratch surface and keep a fallback for memory-constrained devices.
    if (side > 0 && side <= 384) {
        const int high = 3 * side;
        if (!portraitImage || portraitImage->size.wide < high)
            portraitImage = canvas({high, high});
        if (portraitImage && face(portrait, 1, *portraitImage, high) && reducePortrait(*c))
            return c;
    }
    return face(stage, samples, *c, side) ? c : nullptr;
}
std::shared_ptr<Studio::Canvas> Studio::load(const Cat &cat, double yaw, int side) {
    auto c = canvas({side, side});
    if (!c)
        return nullptr;
    clear(*c);
    SCPortrait p{};
    sc_model_portrait(cat.motion(), SCIdle, .052, yaw, side * 188 / 164., &p);
    const double high = cat.dachshund() ? 1.26 : 1.41;
    return draw(cat, p, *c, side * .5 + std::sin(yaw) * .18 * p.span, side * .5 + (high * std::cos(p.elevation) + .18 * std::cos(yaw) * std::sin(p.elevation)) * p.span)
               ? c : nullptr;
}
vector<uint8_t> Studio::face(const Cat &cat, double brow) {
    constexpr int side = 144;
    const auto c = bust(cat, brow, side);
    vector<uint8_t> pixels(side * side * 4);
    if (!c || !read(*c, {side, side}, pixels.data(), side * 4))
        return {};
    return encode(pixels.data(), side, side);
}
bool Studio::overlayReady() {
    if (waitingForCopy && WaitForSingleObject(copied, 0) == WAIT_OBJECT_0)
        waitingForCopy = false;
    return !waitingForCopy;
}
bool Studio::read(Canvas &from, Size part, void *to, size_t row, Readback mode) {
    const bool overlay = mode == Readback::Overlay;
    if (!to || !from.texture || part.wide < 1 || part.high < 1 || part.wide > from.size.wide ||
        part.high > from.size.high || row < size_t(part.wide) * 4 || (overlay && !overlayReady()))
        return false;
    if (!staging || stagingSize.wide < part.wide || stagingSize.high < part.high) {
        stagingSize = {(std::max(part.wide, stagingSize.wide) + 63) / 64 * 64, (std::max(part.high, stagingSize.high) + 63) / 64 * 64};
        staging = texture(d3d.get(), stagingSize, DXGI_FORMAT_B8G8R8A8_UNORM, 1, 0, D3D11_USAGE_STAGING);
        if (!staging)
            return false;
    }
    const D3D11_BOX box{0, 0, 0, UINT(part.wide), UINT(part.high), 1};
    context->CopySubresourceRegion(staging.get(), 0, 0, 0, 0, from.texture.get(), 0, &box);
    D3D11_MAPPED_SUBRESOURCE m{};
    const auto map = [&] {
        return context->Map(staging.get(), 0, D3D11_MAP_READ, overlay ? D3D11_MAP_FLAG_DO_NOT_WAIT : 0, &m);
    };
    HRESULT hr = map();
    if (overlay && hr == DXGI_ERROR_WAS_STILL_DRAWING) {
        // A desktop frame is expendable. The window thread still has to
        // respond to Windows and follow the next input when the GPU is busy.
        // The event only covers submitted commands. In particular, the
        // driver can batch CopySubresourceRegion past a nonblocking Map.
        context->Flush();
        if (!copied)
            copied = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        const auto device = d3d.as<IDXGIDevice2>();
        if (copied && device && SUCCEEDED(device->EnqueueSetEvent(copied))) {
            if (WaitForSingleObject(copied, 48) != WAIT_OBJECT_0) {
                waitingForCopy = true;
                return false;
            }
            hr = map();
        }
        if (hr == DXGI_ERROR_WAS_STILL_DRAWING) {
            // Some drivers have no event support or finish mapping a
            // moment after the signal. Keep the second wait finite too.
            const double limit = now() + .048;
            do {
                Sleep(1);
                hr = map();
            } while (hr == DXGI_ERROR_WAS_STILL_DRAWING && now() < limit);
        }
    }
    if (FAILED(hr))
        return false;
    if (overlay) {
        // All desktop layers have clear margins. Test the mapped texture
        // before overwriting the last good DIB. Black fur itself is valid.
        const auto opaque = [&](int x, int y) {
            const auto *p = static_cast<const uint8_t *>(m.pData) + size_t(y) * m.RowPitch;
            return p[size_t(x) * 4 + 3] == 255;
        };
        const int x = part.wide - 1, y = part.high - 1;
        if (opaque(0, 0) && opaque(x, 0) && opaque(0, y) && opaque(x, y) &&
            opaque(x / 2, 0) && opaque(x / 2, y) && opaque(0, y / 2) && opaque(x, y / 2)) {
            context->Unmap(staging.get(), 0);
            note("discarded opaque desktop frame");
            return false;
        }
    }
    for (int y = 0; y < part.high; y++)
        std::memcpy(static_cast<uint8_t *>(to) + size_t(y) * row, static_cast<const uint8_t *>(m.pData) + size_t(y) * m.RowPitch,
                    size_t(part.wide) * 4);
    context->Unmap(staging.get(), 0);
    return true;
}
bool Studio::lost() const { return d3d->GetDeviceRemovedReason() != S_OK; }
} // namespace win

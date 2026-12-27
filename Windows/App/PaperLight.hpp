#pragma once
// A lit height field in the pet's small overlay. No desktop texture,
// wallpaper file or screen readback. CSS-style direction is positive down.
namespace win {
inline constexpr char paperShader[] = R"SHADER(
cbuffer Sheet : register(b0) {
    float4 center;    // pose origin, pet size and time
    float4 travel;    // heading, amount visible, trot phase, speed
    float4 features;  // ear height and width, muzzle length and tail
    float4 edge;      // lift, side, front pass, window count
    float4 covers[64];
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
float3 reliefAt(float2 p, float z, float stepY) {
    float2 head=float2(.254+.026*z,-.127-.020*stepY-.016*z);
    float3 h=.206*pad(p-float2(-.056,.009),float2(.825,.518));
    h+=.084*pad(p-float2(-.274,.005+.031*z),float2(.491,.402));
    h+=.225*pad(p-head,float2(.475,.444));
    h+=.046*pad(p-head-float2(.227+features.z*.53,.076),float2(.253+features.z,.197));
    [unroll] for(int n=0;n<2;n++){
        float side=n?1.:-1.;
        float2 tip=head+float2(side*.142-.024-.019*stepY,-.088-features.x+.020*side*z);
        float2 root=head+float2(side*.124,-.088);
        h+=.103*pad(p-lerp(root,tip,.64),float2(.076+features.y,.157+features.x*.57));
        h+=.065*pad(p-tip,float2(.044+features.y,.126+features.x*.18));
        float2 toes=float2(.246+side*.082+.074*side*z,.208+.034*side*stepY);
        h+=(.027+.014*side*stepY)*pad(p-toes,float2(.202,.148));
        h+=(.024-.011*side*stepY)*pad(p-float2(-.278+side*(.065-.076*z),.201-.027*side*stepY),float2(.193,.147));
    }
    // Overlapping cushions make one continuous, tapering tail impression.
    [unroll] for(int i=0;i<7;i++){
        float t=i/6.;
        float2 at=float2(-.301-.519*t,-.016-t*(.234+.061*sin(center.w*4.1-2.3*t))+.078*sin(4.8*t)*t);
        h+=.034*(1.-t*.39)*features.w*pad(p-at,float2(.182,.193-.041*t)*(.63+.37*features.w));
    }
    return h;
}
float4 paperLight(float4 pos:SV_Position) : SV_Target {
    float2 p=(pos.xy-center.xy)/center.z;
    float2 u=float2(p.x*travel.x,p.y+.249);
    float z=sin(travel.z), tread=sin(2.*travel.z-.65);
    u.y += .024*tread+.012*cos(center.w*4.);
    float stretch=.919+.066*travel.w+.024*tread;
    u.x /= stretch;
    float3 form=reliefAt(u,z,tread)*travel.y;
    float level=form.x;
    // The light always comes from the upper left of the screen, even on
    // the return trip. Use the same slopes at any pixel density.
    float2 slope=form.yz*float2(travel.x/stretch,1.);
    float3 normal=normalize(float3(-slope,1.0));
    float contrast=dot(normal, float3(-.50,-.72,.55))-.55;
    float ridgeLight=pow(saturate(dot(normal, float3(-.31,-.483,.818))),9.);
    float shine=saturate(max(0.,contrast)*.63+max(0.,ridgeLight-.169)*.137+.088*level);
    float shade=saturate(max(0.,-contrast)*.376);
    float2 contact=u-float2(.063*travel.x,.125);
    float shadow = (.325*dome(contact,float2(.896,.566))
        +.122*dome(contact-float2(.22,-.18),float2(.58,.54)))*travel.y;
    float mask=smoothstep(.006,.106,level);
    float a=saturate(shade+shadow*(1.-mask));
    float3 color=float3(.066,.054,.104)*a;
    color=color*(1.-shine)+float3(.982,.997,1.)*shine;
    a=shine+(1.-shine)*a;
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
        float3 c=lerp(float3(.205,.185,.246),float3(.741,.723,.724),curling);
        c=lerp(c,float3(.997,.983,.94),rounded);
        c-=.071*smoothstep(.86,1.,t);
        c+=.052*exp2(-pow(abs(t-.805)*6.3,2.));
        c-=.074*y;
        float lip=saturate(1.-abs(dist+.085)/max(1.,px*.017));
        float alpha=saturate(min(dist+.5,x*px+.5))*saturate(depth*px*.65);
        alpha=max(alpha,lip*saturate(depth*px*.31)*saturate(x*px+.5));
        return float4(lerp(saturate(c),float3(1.,.995,.964),lip)*alpha,alpha);
    }
    if(lift>.001 && x>=0) {
        float cast=saturate(1.-max(0.,x-width)/(.004+depth*.308));
        cast=cast*cast*saturate(depth*4.)*.50;
        color=lerp(color,float3(.046,.034,.079),cast);
        a=lerp(a,1.,cast);
    }
    // Occlude the actual footprint, not its centre point. A tail can
    // still be visible after the head has gone behind a nearby window.
    [loop] for(int i=0;i<(int)edge.w;++i) {
        float4 b=covers[i];
        if(p.x>=b.x && p.x<b.z && p.y>=b.y && p.y<b.w)return float4(0.,0.,0.,0.);
    }
    return float4(color,a);
}
)SHADER";
} // namespace win

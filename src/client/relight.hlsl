// Single packed atlas, compatible with SDL's textured triangle pipeline.
// The upper half is base/normal-height, lower half ORM-team/emission-circuit.
Texture2D<float4> atlas : register(t0,space2);
SamplerState linearClamp : register(s0,space2);
cbuffer Frame : register(b0,space3) {
    float4 sun;
    float4 sky;
    float4 team;
    float4 layout;  // atlas side, world span, height range, terrain flag
    float4 gates[8];
    float4 lamps[34];
    float4 radiance[34];
    float4 shade[64];
    float4 micro[9];
    float4 bounce;
    float4 lod;
    float4 crop;
    float4 coarse;
    float4 omit;
    float4 grade;
    float4 water;
    float4 direct;
    float4 moon;
    float4 lunar;
};
float visibilityAt(uint2 pos) {
    if (team.w>1.5) {
        uint lane=(uint)shade[pos.y*2+pos.x/16][(pos.x/4)%4];
        return 1-.65*float((lane>>(6*(pos.x%4)))&63u)/63.;
    }
    uint ix=pos.y*16+pos.x;
    return 1-shade[ix/4][ix%4];
}
float sunlight(float2 tc) {
    if (team.w<.5) return 1;
    uint cells=team.w>1.5?32u:16u;
    float2 q=clamp(tc*(2*cells)-.5,0,float(cells-1));
    uint2 a=uint2(q),b=min(uint2(cells-1,cells-1),a+1);
    float2 t=frac(q);
    return lerp(lerp(visibilityAt(a),visibilityAt(uint2(b.x,a.y)),t.x),
                lerp(visibilityAt(uint2(a.x,b.y)),visibilityAt(b),t.x),t.y);
}
float luma(float3 a) { return dot(a,float3(.2126,.7152,.0722)); }
// Grade only ambient and directional illumination. Status lamps, welds
// and the movable comparison source keep their own chromaticity.
float3 gradeField(float3 c) {
    return max(0.,lerp(c,luma(c).xxx,grade.w)*(1.+grade.z));
}
float3 film(float3 c) {
    c=max(0.,c);
    // A linear toe preserves midtones. Only compress the highlight shoulder.
    float3 d=max(c-.65,0.);
    return sqrt(saturate(min(c,.65)+.35*d/(d+.35)));
}
float3 lightResponse(float3 n,float3 view,float3 l,float3 albedo,float rough,float metal) {
    float nl=saturate(dot(n,l));
    float3 h=(l+view)*rsqrt(max(.0001,dot(l+view,l+view)));
    float nv=max(.10,dot(n,view));
    float nh=saturate(dot(n,h)), vh=saturate(dot(view,h));
    float a2=max(.003,rough*rough*rough*rough);
    float d=nh*nh*(a2-1)+1;
    float k=(rough+1)*(rough+1)*.125;
    float vis=1/(4*(nv*(1-k)+k)*(nl*(1-k)+k));
    float3 f0=lerp(.04,albedo,metal);
    float3 f=f0+(1-f0)*pow(saturate(1-vh),5.);
    return nl*((1-f)*(1-metal)*albedo+(1.-omit.z)*f*min(12.,a2*vis/(d*d)));
}
// The top plane is an ordinary map-sized RGB surface. Coverage is signed
// about 128 (constructed surface). Water and natural detail cannot overlap.
// The second plane holds the relief gradients, roughness and diffuse AO.
// A wrapped detail sample appears progressively as the camera gets closer.
float3 flowAt(float2 p,float2 size) {
    float2 q=frac(p/layout.z)*layout.z+float2(layout.z+3,2*layout.y+1);
    return atlas.SampleLevel(linearClamp,q/size,0).rgb-.5;
}
float4 soil(float2 uv) {
    if (layout.w<1.5) return atlas.SampleLevel(linearClamp,uv,0); // startup probe
    uint widthPx,heightPx;
    atlas.GetDimensions(widthPx,heightPx);
    float2 size=float2(widthPx,heightPx);
    float2 p=clamp(uv*size,.5,float2(widthPx,layout.y)-.5);
    float4 paint=atlas.SampleLevel(linearClamp,p/size,0);
    float4 attr=atlas.SampleLevel(linearClamp,(p+float2(0,layout.y))/size,0);
    float wet=saturate(1-paint.a*(255./128.));
    float natural=saturate((paint.a*255-128)/127.);
    float2 slope=(attr.rg*255.-128.)/116.;
    float rough=attr.b;
    float3 base=paint.rgb;
    // Fine aggregate is sampled in world space. Preserve information in
    // zoomed-in road and soil without temporal noise or screen-space grain.
    if (water.z<.5 && wet<.5) {
        float2 q=frac(p*2.13/layout.z)*layout.z+float2(1,2*layout.y+1);
        float4 flake=atlas.SampleLevel(linearClamp,q/size,0);
        base+=(flake.b-.502)*.92*smoothstep(.7,1.65,lod.x);
    }
    float ao=attr.a;
    float detail=natural*smoothstep(1.,2.85,lod.x);
    if (detail>0.) {
        float2 q=frac(p*2.83/layout.z)*layout.z+float2(1,2*layout.y+1);
        float4 grain=atlas.SampleLevel(linearClamp,q/size,0);
        slope+=detail*(grain.rg*255.-128.)/136.;
        base+=detail*(grain.b-.502)*lerp(.53,.71,water.z);
        ao*=lerp(1.,grain.a,.30*detail);
        rough=saturate(rough+detail*(grain.b-.502)*.64);
    }
    if (wet>0. && water.y<.5) {
        float3 slow=flowAt(p*float2(1.17,2.31)+team.w*float2(1.,-2.5),size);
        float3 fast=flowAt(p*float2(2.59,4.96)+slow.bg*7.+team.w*float2(-3.5,4.),size);
        slope+=wet*(slow.xy*.55+fast.yx*.36)*float2(.82,1.2);
        rough=clamp(rough+wet*(.21*slow.b+.09*fast.g),.24,1.);
        base+=wet*(slow.b*.057+fast.b*.036);
    }
    slope*=(1.-omit.x)*(1.-water.x);
    rough=lerp(rough,.72,omit.y);
    ao=lerp(ao,1.,omit.w);
    float3 n=normalize(float3(slope,1.));
    // These outputs bypass the BRDF. The existing field atmosphere is still
    // applied once, so inspect raw channels at fixed noon.
    if (team.x>.5) {
        if (team.x<1.5) return float4(saturate(base),1);
        if (team.x<2.5) return float4(n*.5+.5,1);
        if (team.x<3.5) return float4(rough.xxx,1);
        return float4(ao.xxx,1);
    }
    const float3 view=float3(0,.61566,.78801);
    float3 albedo=base*base;
    // Nonmetals. Sky diffuse remains when a facet faces away from the sun.
    // Field lighting applies its time-of-day tint after terrain and tracks.
    float3 hdr=albedo*(1.-grade.y)*direct.w*(.22+.78*ao);
    // Broaden the strongest water glints to avoid a white lattice at noon.
    float3 beam=lightResponse(n,view,sun.xyz,albedo,rough,0.);
    // Retain the warm directional accent. The separate field pass supplies
    // the broad tint on terrain, unlike already shaded building cutouts.
    hdr+=.82*sun.w*lerp(float3(1.,1.,1.),direct.rgb,.52)*lerp(beam,beam/(1.+1.35*beam),wet);
    if (moon.w>0.) hdr+=moon.w*lunar.rgb*lightResponse(n,view,moon.xyz,albedo,rough,0.);
    float horizon=1.-saturate(dot(n,view));
    hdr+=(1.-omit.z)*(1.-grade.y)*float3(.22,.39,.55)*(.013+.25*wet)*(.1+1.8*horizon*horizon)*(1.-rough);
    hdr=gradeField(hdr);
    // A movable neutral test source, gated by player visibility. It affects
    // the terrain only and shares the same BRDF as direct sunlight.
    if (lamps[0].w>0.) {
        float2 d=lamps[0].xy-p;
        float f=saturate(1.-dot(d,d)*lamps[0].w);
        float3 l=normalize(float3(d.x,d.y/.78801,lamps[0].z));
        hdr+=f*f*1.42*lightResponse(n,view,l,albedo,rough,0.);
    }
    return float4(film(hdr),1);
}
// A disabled circuit contributes zero even when a neighbouring texel is
// live. Decode and gate each tap before interpolating linear radiance.
float4 emissionAt(int2 pos) {
    float4 e=atlas.Load(int3(pos,0));
    uint group=min(31u,(uint)round(e.a*255));
    if (group==31u && gates[7].w<0) {
        float day=saturate(sun.w);
        return float4(0,0,0,lerp(e.b,lerp(e.r,e.g,day),saturate(day*4.)));
    }
    return float4(e.rgb*e.rgb*gates[group/4][group%4],0.);
}
void layerAt(float2 q,float2 side,float top,out float4 base,out float4 nh,out float4 props,out float4 glow) {
    float2 pos=clamp(q,.5,side-.5);
    float2 texel=.5/float2(max(crop.z,coarse.z),crop.w+coarse.w);
    float2 a=pos+float2(0,top);
    base=atlas.SampleLevel(linearClamp,a*texel,0);
    nh=atlas.SampleLevel(linearClamp,(a+float2(side.x,0))*texel,0);
    props=atlas.SampleLevel(linearClamp,(a+float2(0,side.y))*texel,0);
    if (lod.w>.5) {
        float2 xy=a+side-.5;
        int2 lo=int2(floor(xy)),hi=min(lo+1,int2(side*2+float2(0,top))-1);
        float2 t=frac(xy);
        glow=lerp(lerp(emissionAt(lo),emissionAt(int2(hi.x,lo.y)),t.x),
                  lerp(emissionAt(int2(lo.x,hi.y)),emissionAt(hi),t.x),t.y);
        return;
    }
    float3 e=atlas.SampleLevel(linearClamp,(a+side)*texel,0).rgb;
    uint g=min(31u,(uint)round(atlas.Load(int3(int2(a+side),0)).a*255));
    glow=(g==31u && gates[7].w<0)?emissionAt(int2(a+side)):float4(e*e*gates[g/4][g%4],0.);
}
// SDL's shipped DXIL is cross-compiled. Its vertex outputs are TEXCOORD0
// (float4 colour) and TEXCOORD1 (float2 UV), regardless of HLSL source names.
float4 main(float4 vertex : TEXCOORD0,float2 uv : TEXCOORD1) : SV_Target {
    if(layout.w>.5) return soil(uv)*vertex;
    // Reconstruct canvas coordinates for lights, shadows and the adjacent tier.
    float2 local=uv*2*float2(max(crop.z,coarse.z),crop.w+coarse.w);
    float2 tc=(local+crop.xy)*.5/layout.x;
    float4 paint,normalH,orm;
    float4 emit;
    layerAt(local,crop.zw,0,paint,normalH,orm,emit);
    if(lod.x>0) {
        float4 baseB,nhB,propsB;
        float4 glowB;
        float2 lower=tc*2*lod.x-coarse.xy;
        layerAt(lower,coarse.zw,2*crop.w,baseB,nhB,propsB,glowB);
        if (any(lower<0) || any(lower>=coarse.zw)) baseB.a=0;
        float alpha=lerp(baseB.a,paint.a,lod.y);
        float t=paint.a*lod.y/max(.00001,alpha);
        paint=float4(lerp(baseB.rgb,paint.rgb,t),alpha);
        normalH=lerp(nhB,normalH,t);
        orm=lerp(propsB,orm,t);
        emit=lerp(glowB,emit,t);
    }
    float3 albedo=lerp(paint.rgb,team.rgb*(.34+1.25*luma(paint.rgb)),orm.w);
    albedo*=albedo;
    float3 n=normalize(lerp(normalH.xyz*2-1,float3(0,0,1),omit.x));
    orm.r=lerp(orm.r,1.,omit.w);
    orm.g=lerp(orm.g,.72,omit.y);
    float3 v=float3(0,.61566,.78801);
    float3 p=float3(tc*2*layout.y,normalH.a*layout.z);
    p.y+=p.z*.61566;
    // Analytic sky/ground environment. Filter the reflected horizon by
    // the roughness cone; metals tint the reflection, not the diffuse sky.
    float nv=saturate(dot(n,v));
    orm.g=saturate(sqrt(orm.g*orm.g+.045*lod.z*saturate(1.4-dot(n,v))));
    // Give polished metal a finite daylight reflection lobe. Roll
    // off isolated highlights on near-mirror roofs without flattening paint.
    orm.g=sqrt(orm.g*orm.g+.036*orm.b*pow(1.-orm.g,2.)*sun.w);
    float horizon=saturate(.5+(2*nv*n.z-v.z)/(.42+1.65*orm.g));
    float3 env=lerp(bounce.rgb,float3(.74,.86,1.),horizon)*(1+.18*(1-orm.g)*dot(n.xy,sun.xy)*sun.w);
    float3 f0=lerp(.04,albedo,orm.b);
    float3 fresnel=f0+(1-f0)*pow(saturate(1-nv),5.)*(1-.7*orm.g);
    float3 diffuse=albedo*(.28+.18*saturate(n.z))*(1-.66*orm.b);
    float3 reflection=(1.-omit.z)*env*fresnel*(.95-.45*orm.g);
    float3 hdr=(diffuse+reflection)*(.12+.88*orm.r)*sky.rgb+sky.w;
    hdr+=sun.w*sunlight(tc)*lightResponse(n,v,sun.xyz,albedo,orm.g,orm.b)*direct.rgb;
    if (moon.w>0.) hdr+=moon.w*lunar.rgb*lightResponse(n,v,moon.xyz,albedo,orm.g,orm.b);
    hdr=lerp(hdr,luma(hdr)*(.24+1.48*team.rgb),emit.a);
    hdr=gradeField(hdr);
    [loop] for(int i=0;i<34;++i) {
        if(radiance[i].w<=0) break;
        float3 delta=lamps[i].xyz-p;
        float distance2=max(.001,dot(delta,delta));
        float gain=saturate(1-distance2*lamps[i].w);
        float lens=micro[i/4][i%4];
        if(lens>0) {
            float2 delta2=delta.xy-float2(0,delta.z*.61566);
            float core=saturate(1-dot(delta2,delta2)*lens);
            hdr+=radiance[i].rgb*radiance[i].w*(core*core*1.45+.09*gain*gain);
        }
        if(lens<0 && gain>0) {
            float returned=-lens*radiance[i].w*gain*gain*orm.r*(1.-.60*orm.b);
            hdr+=returned*radiance[i].rgb*albedo;
        }
        if(gain>0 && radiance[i].w>0 && dot(n,delta)>0)
            hdr+=lightResponse(n,v,delta*rsqrt(distance2),albedo,orm.g,orm.b)*radiance[i].rgb*(radiance[i].w*gain*gain);
    }
    hdr+=emit.rgb*2.5*(1.-grade.x);
    return float4(film(hdr),paint.a)*vertex;
}

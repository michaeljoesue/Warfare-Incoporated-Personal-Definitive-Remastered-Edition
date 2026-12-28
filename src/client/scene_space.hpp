#pragma once
#include "surface_light.hpp"
#include "terrain.hpp"
#include <algorithm>
#include <cmath>

namespace wi::basin::ui::space {
// One sample per map pixel, independent of output resolution and zoom.
// A height is measured from the ground. The camera projects only .61566
// of it onto screen Y. Never feed these data back into World or Atlas.
constexpr float lift=.61566148f;
struct Occluder {
    int owner=0;
    bool detailed=false;
    bool blocks(int emitter,int receiver) const {
        return owner && owner!=emitter && owner!=receiver && !detailed;
    }
};
struct Site {
    int id=0,left=0,top=0,size=0;
    float fade=1,cx=0,cy=0,halfW=0,halfH=0,anchorX=0,anchorY=0;
    std::vector<SurfaceFrame::Caster> columns;
    std::vector<SurfaceFrame::Interval> moving;
    std::vector<Uint8> height;
    std::vector<SDL_FPoint> outline;
    std::vector<SDL_FPoint> edge;
    int at(int x,int y) const {
        x-=left;y-=top;
        return x<0 || x>=size || y<0 || y>=size ? -1 : int(height[y*size+x])-1;
    }
    void start(const SurfaceFrame& f,int owner,float x,float y,float opacity) {
        id=owner;fade=opacity;
        cx=x;cy=y;anchorX=x-f.shiftX;anchorY=y-f.shiftY;
        halfW=f.cols*16.f;halfH=f.rows*16.f;
        columns=f.columns;
        size=int(std::ceil(f.span));
        left=int(std::round(x-f.span*f.ax/f.n));
        top=int(std::round(y-f.span*f.ay/f.n));
        height.assign(size*size,0);
        for (auto p:f.foundation) outline.push_back({x+p.x,y+p.y});
    }
    void add(const SurfaceFrame& f) {
        moving.insert(moving.end(),f.moving.begin(),f.moving.end());
        for (int y=0;y<size;++y) {
            const int row=std::min(f.n-1,int((y+.5f)*f.n/f.span))-f.rect.y;
            if (row<0 || row>=f.rect.h) continue;
            for (int x=0;x<size;++x) {
                const int col=std::min(f.n-1,int((x+.5f)*f.n/f.span))-f.rect.x;
                if (col<0 || col>=f.rect.w) continue;
                const int i=2*f.rect.w*row+col;
                if (f.atlas[i].a<108) continue;
                auto& h=height[y*size+x];
                h=Uint8(1+std::min(254,int(.5f+f.atlas[i+f.rect.w].a*f.maxZ/255)));
            }
        }
    }
    // Ground coordinates, in map pixels. A raised walkway has a lower
    // bound, so a ray below its deck must remain visible.
    bool intersects(float x,float y,float z) const {
        const int i=int(std::floor(x-cx+size*.5f)),j=int(std::floor(y-cy+size*.5f));
        if (i<0 || j<0 || i>=size || j>=size || columns.empty()) return false;
        const auto& column=columns[j*size+i];
        return column.high && z+.25f>=column.low && z<=column.high+.25f;
    }
    void perimeter() {
        if (!outline.empty()) {
            auto a=outline.back();
            for (auto b:outline) {
                int n=std::max(1,int(std::ceil(std::hypot(b.x-a.x,b.y-a.y)*.5f)));
                for (int i=0;i<n;++i)
                    edge.push_back({a.x+(b.x-a.x)*i/n,a.y+(b.y-a.y)*i/n});
                a=b;
            }
            return;
        }
        // Legacy WI7B: back-project visible surfaces to their feet. Prefer
        // near-floor samples for the side edges.
        for (int x=0;x<size;x+=2) {
            int lo=1000,hi=-1;
            for (int y=0;y<size;++y) {
                const int z=int(height[y*size+x])-1;
                if (z<0) continue;
                const int foot=y+int(lift*z+.5f);
                lo=std::min(lo,foot);hi=std::max(hi,foot);
            }
            if (hi>=lo) {
                edge.push_back({left+x+.5f,top+lo+.5f});
                edge.push_back({left+x+.5f,top+hi+.5f});
            }
        }
        for (int y=0;y<size;y+=2) {
            int first=-1,last=-1;
            for (int x=0;x<size;++x) {
                const int z=int(height[y*size+x])-1;
                if (z<0 || z>6) continue;
                if (first<0) first=x;
                last=x;
            }
            for (int x:{first,last}) if (x>=0)
                edge.push_back({left+x+.5f,top+y+.5f+lift*(height[y*size+x]-1)});
        }
    }
};

// Orthographic sun map. Use max coverage, not additive black splats.
// A conservative depth bias lets raised machinery shade lower surfaces.
struct SunMap {
    // Ground coverage and receiver depth have different jobs. A single
    // truss sample must not blacken an entire 2x2 shadow-map cell.
    struct Block {
        int id=0;
        float z=0,opacity=0;
        Uint8 mask=0;
        float footprint() const {
            constexpr float area[]{0,.25f,.25f,.5f,.25f,.5f,.5f,.75f,.25f,.5f,.5f,.75f,.5f,.75f,.75f,1};
            return opacity*area[mask];
        }
    };
    float sx=0,sy=0;
    int left=0,top=0,w=0,h=0;
    std::vector<Block> data;
    int index(float x,float y,float z) const {
        const int i=int(std::floor((x+sx*z-left)*.5f)),j=int(std::floor((y+sy*z-top)*.5f));
        return i<0 || i>=w || j<0 || j>=h ? -1:j*w+i;
    }
    void reset(int x,int y,int cols,int rows,Sun sun) {
        left=x;top=y;w=cols;h=rows;
        const float slope=1/std::sqrt(sun.z*sun.z+.128f);
        sx=-sun.x*slope; sy=lift-sun.y*.78801f*slope;
        data.assign(w*h,{});
    }
    void project(const Site& s) {
        auto sample=[&](float x,float y,float z) {
            const float u=x+sx*z-left,v=y+sy*z-top;
            if (u<0 || v<0 || u>=w*2 || v>=h*2) return;
            const int px=int(u),py=int(v);
            auto& dst=data[(py/2)*w+px/2];
            dst.mask|=Uint8(1u<<((px&1)+2*(py&1)));
            if (z>dst.z) {dst.id=s.id;dst.z=z;dst.opacity=s.fade;}
        };
        // Project vertical intervals, including the unseen side of the model.
        // Stop at the real lower bound for raised decks. Keep the animated
        // visible layer below as a supplement for tools outside the proxy.
        if (!s.columns.empty()) {
            const float originX=s.cx-s.size/2+.5f,originY=s.cy-s.size/2+.5f;
            const float reach=std::max(std::abs(sx),std::abs(sy-lift));
            auto interval=[&](int x,int y,int low,int high) {
                if (!high || low>high) return;
                const int steps=int(std::ceil((high-low)*reach));
                const float dz=float(high-low)/std::max(1,steps);
                for (int j=0;j<=steps;++j) {
                    const float z=high-dz*j;
                    if (z>0) sample(originX+x,originY+y-lift*z,z);
                }
            };
            for (int y=0;y<s.size;++y) for (int x=0;x<s.size;++x) {
                const auto c=s.columns[y*s.size+x];
                interval(x,y,c.low,c.high);
            }
            // Do not fill the vertical gap between the roof and moving hook.
            for (const auto& c:s.moving) interval(c.x,c.y,c.low,c.high);
        }
        for (int y=0;y<s.size;++y) for (int x=0;x<s.size;++x) {
            int z=int(s.height[y*s.size+x])-1;
            if (z<1) continue;
            sample(s.left+x+.5f,s.top+y+.5f,float(z));
        }
    }
    float ground(int i,int j) const {
        const int k=j*w+i;
        if (i<2 || j<2 || i+2>=w || j+2>=h) return data[k].footprint();
        const auto& c=data[k];
        float near=0,far=0,z=c.z;
        for (int d:{1,-1,w,-w}) {
            const auto& next=data[k+d];
            near+=next.footprint();
            far+=data[k+2*d].footprint();
            z=std::max(z,next.z);
        }
        // Tight edges at grade. A higher caster broadens the penumbra.
        return std::lerp(.62f*c.footprint()+.095f*near,
                         .25f*c.footprint()+.125f*near+.0625f*far,std::min(1.f,z/26.f));
    }
    float shade(int id,float x,float y,float z,bool self=true,bool others=true) const {
        const int k=index(x,y,z);
        if (k<0) return 0;
        auto& b=data[k];
        if (b.id==id?!self:!others) return 0;
        return b.z>z+(b.id==id?4.f:1.f) ? b.opacity:0;
    }
    void receive(const Site& s,LightArgs& args,bool fine=false,bool self=true,bool others=true) const {
        if (data.empty()) return;
        // A float represents all 24-bit integers exactly. Store four adjacent
        // 6-bit coverage samples per lane for the 32x32 receiver. Both modes
        // trace the same 64x64 set of rays and affect direct sunlight only.
        const int cells=fine?32:16, taps=fine?2:4;
        for (int by=0;by<cells;++by) for (int bx=0;bx<cells;++bx) {
            float sum=0,total=0;
            for (int j=0;j<taps;++j) for (int i=0;i<taps;++i) {
                const int x=s.left+(2*(bx*taps+i)+1)*s.size/128,y=s.top+(2*(by*taps+j)+1)*s.size/128;
                const int z=s.at(x,y);
                if (z<0) continue;
                sum+=shade(s.id,x+.5f,y+.5f,float(z),self,others);total+=1;
            }
            if (sum>0) args.team[3]=fine?2.f:1.f;
            if (fine) {
                const unsigned value=unsigned(63*sum/std::max(1.f,total)+.5f);
                auto& lane=args.shade[by*2+bx/16][(bx/4)%4];
                if (bx%4==0) lane=0;
                lane+=float(value<<(6*(bx%4)));
            } else args.shade[by*4+bx/4][bx%4]=.65f*sum/std::max(1.f,total);
        }
    }
};
inline unsigned mix(unsigned x) {
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16);
}
inline float noise(unsigned seed) { return (mix(seed)&65535)/65535.f; }
inline SDL_Color dustColor(Biome biome) {
    if (biome==Biome::snow) return {222,236,249,255};
    return biome==Biome::grass?SDL_Color{157,137,105,255}:SDL_Color{221,176,112,255};
}
// World coordinates keep the broken bank of displaced material anchored
// when camera translation changes the texture origin.
inline float earth(int x,int y) {
    return noise(unsigned(x/7)*241u+unsigned(y/7)*1721u)*.59f+
           noise(unsigned(x/3)*631u+unsigned(y/3)*283u)*.41f;
}
struct Edge { Uint8 soil=0,contact=0,ridge=0; };
inline void imprint(const Site& s,std::vector<Edge>& edges,int left,int top,int w,int h) {
    if (!s.columns.empty()) {
        // Compacted, weathered ground fills the corners of a square build
        // site. It follows the placement grid independently of roof overhang.
        const float hx=s.halfW,hy=s.halfH;
        const int a=int((s.anchorX-left-hx)*.5f),b=int((s.anchorY-top-hy)*.5f);
        for (int j=std::max(0,b);j<std::min(h,b+int(hy)+1);++j)
        for (int i=std::max(0,a);i<std::min(w,a+int(hx)+1);++i) {
            const int x=left+2*i+1,y=top+2*j+1;
            const float dx=hx-std::abs(x-s.anchorX),dy=hy-std::abs(y-s.anchorY);
            const float m=std::min({dx,dy,(dx+dy-.4f*hx)*.72f});
            const float wear=earth(x,y);
            auto& e=edges[j*w+i];
            e.soil=std::max(e.soil,Uint8(113*s.fade*std::clamp((m+13*wear-5)/10,0.f,1.f)));
        }
    }
    for (auto p:s.edge) {
        const int px=int(std::floor((p.x-left)*.5f)),py=int(std::floor((p.y-top)*.5f));
        for (int j=std::max(0,py-5);j<=std::min(h-1,py+5);++j)
        for (int i=std::max(0,px-5);i<=std::min(w-1,px+5);++i) {
            const float dx=left+i*2+1-p.x,dy=top+j*2+1-p.y,d=dx*dx+dy*dy;
            if (d>100) continue;
            auto& e=edges[j*w+i];
            const float wear=earth(left+i*2+1,top+j*2+1);
            const float depth=std::max(0.f,1-d/(15+85*wear));
            e.soil=std::max(e.soil,Uint8(s.fade*(67+91*wear)*depth));
            e.contact=std::max(e.contact,Uint8(s.fade*(58+31*wear)*std::max(0.f,1-d/(6+8*wear))));
            const float bank=std::max(0.f,1-std::abs(depth-.4f)*2.1f);
            e.ridge=std::max(e.ridge,Uint8(s.fade*127*wear*bank));
        }
    }
}
}

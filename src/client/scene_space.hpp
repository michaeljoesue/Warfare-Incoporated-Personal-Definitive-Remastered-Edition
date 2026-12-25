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
struct Site {
    int id=0,left=0,top=0,size=0;
    float fade=1,cx=0,cy=0,halfW=0,halfH=0,anchorX=0,anchorY=0;
    std::vector<SurfaceFrame::Caster> columns;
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
        for (int y=0;y<size;++y) {
            const int line=2*f.n*std::min(f.n-1,int((y+.5f)*f.n/f.span));
            for (int x=0;x<size;++x) {
                const int i=line+std::min(f.n-1,int((x+.5f)*f.n/f.span));
                if (f.atlas[i].a<108) continue;
                auto& h=height[y*size+x];
                h=Uint8(1+std::min(254,int(.5f+f.atlas[i+f.n].a*f.maxZ/255)));
            }
        }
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
    struct Block { int id=0; float z=0,opacity=0; };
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
        // Project vertical intervals, including the unseen side of the model.
        // Stop at the real lower bound for raised decks. Keep the animated
        // visible layer below as a supplement for tools outside the proxy.
        if (!s.columns.empty()) {
            const float originX=s.cx-s.size/2+.5f,originY=s.cy-s.size/2+.5f;
            const float reach=std::max(std::abs(sx),std::abs(sy-lift));
            for (int y=0;y<s.size;++y) for (int x=0;x<s.size;++x) {
                const auto c=s.columns[y*s.size+x];
                if (!c.high || c.low>c.high) continue;
                const int steps=int(std::ceil((c.high-c.low)*reach));
                for (int j=0;j<=steps;++j) {
                    float z=c.high-(c.high-c.low)*float(j)/std::max(1,steps);
                    int k=index(originX+x,originY+y-lift*z,z);
                    if (k>=0 && z>data[k].z) data[k]={s.id,z,s.fade};
                }
            }
        }
        for (int y=0;y<s.size;++y) for (int x=0;x<s.size;++x) {
            int z=int(s.height[y*s.size+x])-1;
            if (z<1) continue;
            const int k=index(s.left+x+.5f,s.top+y+.5f,float(z));
            if (k>=0 && z>data[k].z) data[k]={s.id,float(z),s.fade};
        }
    }
    float shade(int id,float x,float y,float z) const {
        const int k=index(x,y,z);
        if (k<0) return 0;
        auto& b=data[k];
        return b.z>z+(b.id==id?4.f:1.f) ? b.opacity:0;
    }
    void receive(const Site& s,LightArgs& args) const {
        if (data.empty()) return;
        for (int by=0;by<16;++by) for (int bx=0;bx<16;++bx) {
            float sum=0,total=0;
            for (int j=0;j<4;++j) for (int i=0;i<4;++i) {
                const int x=s.left+(bx*8+i*2+1)*s.size/128,y=s.top+(by*8+j*2+1)*s.size/128;
                const int z=s.at(x,y);
                if (z<0) continue;
                sum+=shade(s.id,x+.5f,y+.5f,float(z));total+=1;
            }
            if (sum>0) args.team[3]=1; // enable filtered direct-light attenuation
            args.shade[by*4+bx/4][bx%4]=.65f*sum/std::max(1.f,total);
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
struct Edge { Uint8 soil=0,contact=0; };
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
            const float wear=noise(unsigned(x/5)*233u+unsigned(y/5));
            auto& e=edges[j*w+i];
            e.soil=std::max(e.soil,Uint8(137*s.fade*std::clamp((m+6*wear)/9,0.f,1.f)));
        }
    }
    for (auto p:s.edge) {
        const int px=int(std::floor((p.x-left)*.5f)),py=int(std::floor((p.y-top)*.5f));
        for (int j=std::max(0,py-5);j<=std::min(h-1,py+5);++j)
        for (int i=std::max(0,px-5);i<=std::min(w-1,px+5);++i) {
            const float dx=left+i*2+1-p.x,dy=top+j*2+1-p.y,d=dx*dx+dy*dy;
            if (d>100) continue;
            auto& e=edges[j*w+i];
            e.soil=std::max(e.soil,Uint8(s.fade*142*(1-d/100)));
            e.contact=std::max(e.contact,Uint8(s.fade*76*std::max(0.f,1-d/12)));
        }
    }
}
}

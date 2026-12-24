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
    float fade=1;
    std::vector<Uint8> height;
    std::vector<SDL_FPoint> outline;
    std::vector<SDL_FPoint> edge;
    int at(int x,int y) const {
        x-=left;y-=top;
        return x<0 || x>=size || y<0 || y>=size ? -1 : int(height[y*size+x])-1;
    }
    void start(const SurfaceFrame& f,int owner,float x,float y,float opacity) {
        id=owner;fade=opacity;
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
// The receiver compares its own height and skips self-casters.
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
        sx=-sun.x/(sun.z+.47f); sy=lift-sun.y*.78801f/(sun.z+.47f);
        data.assign(w*h,{});
    }
    void project(const Site& s) {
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
        return b.id!=id && b.z>z+1 ? b.opacity:0;
    }
    void receive(const Site& s,LightArgs& args) const {
        if (data.empty()) return;
        for (int by=0;by<8;++by) for (int bx=0;bx<8;++bx) {
            float sum=0,total=0;
            for (int j=0;j<4;++j) for (int i=0;i<4;++i) {
                const int x=s.left+(bx*8+i*2+1)*s.size/64,y=s.top+(by*8+j*2+1)*s.size/64;
                const int z=s.at(x,y);
                if (z<0) continue;
                sum+=shade(s.id,x+.5f,y+.5f,float(z));total+=1;
            }
            if (sum>0) args.team[3]=1; // enable filtered direct-light attenuation
            args.shade[by*2+bx/4][bx%4]=.76f*sum/std::max(1.f,total);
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
    for (auto p:s.edge) {
        const int px=int(std::floor((p.x-left)*.5f)),py=int(std::floor((p.y-top)*.5f));
        for (int j=std::max(0,py-5);j<=std::min(h-1,py+5);++j)
        for (int i=std::max(0,px-5);i<=std::min(w-1,px+5);++i) {
            const float dx=left+i*2+1-p.x,dy=top+j*2+1-p.y,d=dx*dx+dy*dy;
            if (d>100) continue;
            auto& e=edges[j*w+i];
            e.soil=std::max(e.soil,Uint8(s.fade*112*(1-d/100)));
            e.contact=std::max(e.contact,Uint8(s.fade*122*std::max(0.f,1-d/26)));
        }
    }
}
}

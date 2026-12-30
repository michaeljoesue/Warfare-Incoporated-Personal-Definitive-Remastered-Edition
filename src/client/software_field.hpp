#pragma once
#include "daylight.hpp"
#include <algorithm>
#include <array>
#include <vector>
#ifdef _MSC_VER
#include <execution>
#endif

namespace wi::basin::ui {
// The SDL software renderer normally allocates and bilinearly scales a
// temporary surface on every copy. A contact shadow is almost all clear.
// Keep the shared projection and filter it directly into disjoint bands of
// the existing software framebuffer. All SDL calls stay on the main thread.
struct SoftwareField {
    // Apply ambient multiply and haze once, inside the same map clip.
    // Coverage is sampled from the alpha plane which made the SDL mask.
    // A mask with no readable plane (old art) uses the complete SDL pass.
    bool sky(const std::vector<NightMask>& masks,SDL_Color light,SDL_Color haze) const {
        if (clip.w>8192) return false;
        struct Region { SDL_Rect rect; const NightMask* mask; };
        std::vector<Region> regions;
        for (const auto& m:masks) {
            if (m.texture && !m.plane) return false;
            const auto& b=m.bounds;
            SDL_Rect dst{int(b.x*scale),int(b.y*scale),int(b.w*scale),int(b.h*scale)};
            if (dst.w<=0 || dst.h<=0 || dst.w>8192 || dst.h>8192) return false;
            if (SDL_HasRectIntersection(&clip,&dst)) regions.push_back({dst,&m});
        }
        std::array<Uint32,256> red{},green{},blue{};
        for (int n=0;n<256;++n) {
            red[n]=Uint32(std::min(255,n*light.r/255+haze.r))<<16;
            green[n]=Uint32(std::min(255,n*light.g/255+haze.g))<<8;
            blue[n]=Uint32(std::min(255,n*light.b/255+haze.b));
        }
        paint([&](int start,int end) {
            std::array<Uint8,8192> coverage;
            for (int y=start;y<end;++y) {
                if (regions.empty()) {
                    auto* row=rowAt(y)+clip.x;
                    for (int x=0;x<clip.w;++x) {
                        const auto src=row[x];
                        row[x]=red[(src>>16)&255]|green[(src>>8)&255]|blue[src&255];
                    }
                    continue;
                }
                std::fill_n(coverage.begin(),clip.w,Uint8(0));
                for (const auto& region:regions) {
                    const auto& d=region.rect;
                    const auto& m=*region.mask;
                    if (y<d.y || y>=d.y+d.h) continue;
                    const int first=std::max(clip.x,d.x),last=std::min(clip.x+clip.w,d.x+d.w);
                    if (last<=first) continue;
                    if (!m.texture) {
                        std::fill(coverage.begin()+(first-clip.x),coverage.begin()+(last-clip.x),Uint8(255));
                        continue;
                    }
                    const auto v=sample(y-d.y,m.rows,d.h);
                    const auto* a=m.plane->data()+v.lo*2*m.cols;
                    const auto* b=m.plane->data()+v.hi*2*m.cols;
                    for (int x=first;x<last;++x) {
                        const auto u=sample(x-d.x,m.cols,d.w);
                        const int opacity=mix(mix(a[u.lo].a,b[u.lo].a,v.weight),
                                              mix(a[u.hi].a,b[u.hi].a,v.weight),u.weight);
                        const int k=opacity*int(255*m.opacity)/255;
                        auto& prev=coverage[x-clip.x];
                        prev=Uint8(k+prev*(255-k)/255);
                    }
                }
                auto* row=rowAt(y)+clip.x;
                for (int x=0;x<clip.w;++x) {
                    const int a=coverage[x];
                    if (a==255) continue;
                    const auto src=row[x];
                    const auto toned=red[(src>>16)&255]|green[(src>>8)&255]|blue[src&255];
                    if (!a) { row[x]=toned;continue; }
                    auto channel=[&](int shift) {
                        return Uint32((((src>>shift)&255)*a+((toned>>shift)&255)*(255-a))/255)<<shift;
                    };
                    row[x]=channel(16)|channel(8)|channel(0);
                }
            }
        });
        return true;
    }

    SDL_Surface* surface=nullptr;
    SDL_Rect clip{};
    float scale=1;
    bool acquire(SDL_Renderer* r) {
        if (SDL_GetRenderTarget(r) || SDL_strcmp(SDL_GetRendererName(r),"software") ||
            SDL_getenv("WI_R3_REFERENCE_CPU") || !SDL_RenderClipEnabled(r)) return false;
        auto* window=SDL_GetRenderWindow(r);
        if (!window || !SDL_WindowHasSurface(window)) return false;
        auto* s=SDL_GetWindowSurface(window);
        if (!s || s->format!=SDL_PIXELFORMAT_XRGB8888 || SDL_MUSTLOCK(s) || !s->pixels) return false;
        SDL_Rect rect{};
        int lw=0,lh=0;
        float sy=0;
        SDL_RendererLogicalPresentation mode{};
        if (!SDL_GetRenderLogicalPresentation(r,&lw,&lh,&mode) ||
            (mode!=SDL_LOGICAL_PRESENTATION_DISABLED && (lw!=s->w || lh!=s->h)) ||
            !SDL_GetRenderScale(r,&scale,&sy) || scale!=sy || scale<=0 ||
            SDL_RenderViewportSet(r) || !SDL_GetRenderClipRect(r,&rect)) return false;
        SDL_Rect pixels{int(rect.x*scale),int(rect.y*scale),int(rect.w*scale),int(rect.h*scale)};
        const SDL_Rect screen{0,0,s->w,s->h};
        if (!SDL_GetRectIntersection(&pixels,&screen,&clip) || !SDL_FlushRenderer(r)) return false;
        surface=s;
        return true;
    }
    Uint32* rowAt(int y) const {
        return reinterpret_cast<Uint32*>(static_cast<Uint8*>(surface->pixels)+y*surface->pitch);
    }
    template<class Draw> void paint(Draw draw) const {
#ifdef _MSC_VER
        std::array<int,32> bands{};
        for (int i=0;i<int(bands.size());++i) bands[i]=i;
        std::for_each(std::execution::par,bands.begin(),bands.end(),[&](int i) {
            draw(clip.y+clip.h*i/32,clip.y+clip.h*(i+1)/32);
        });
#else
        draw(clip.y,clip.y+clip.h);
#endif
    }
    // SDL linear filtering uses pixel centres and clamps outside taps.
    struct Tap {int lo,hi,weight;};
    static Tap sample(int i,int from,int to) {
        const int s=std::clamp(((2*i+1)*from*64)/to-64,0,128*(from-1));
        return {s/128,std::min(from-1,s/128+1),s%128};
    }
    static int mix(int a,int b,int t) {return (a*(128-t)+b*t)>>7;}
    template<bool add=false>
    bool blit(const SDL_FRect& box,int w,int h,const void* data,int pitch,float opacity) const {
        const int x0=int(box.x*scale),y0=int(box.y*scale);
        const int dx=int(box.w*scale),dy=int(box.h*scale);
        if (dx<1 || dy<1 || dx>8192 || dy>8192 || w>4096 || h>4096) return false;
        std::vector<Tap> taps(dx);
        for (int x=0;x<dx;++x) taps[x]=sample(x,w,dx);
        const auto source=[&](int y) {
            return reinterpret_cast<const SDL_Color*>(static_cast<const Uint8*>(data)+pitch*y);
        };
        paint([&](int start,int end){
            for (int y=std::max(start,y0);y<std::min(end,y0+dy);++y) {
                const auto v=sample(y-y0,h,dy);
                const auto* a=source(v.lo);
                const auto* b=source(v.hi);
                auto* out=rowAt(y);
                for (int x=std::max(clip.x,x0);x<std::min(clip.x+clip.w,x0+dx);++x) {
                    const auto& u=taps[x-x0];
                    const auto& p=a[u.lo];const auto& q=a[u.hi];
                    const auto& s=b[u.lo];const auto& t=b[u.hi];
                    if constexpr (add) {
                        if (!(p.r|p.g|p.b|q.r|q.g|q.b|s.r|s.g|s.b|t.r|t.g|t.b)) continue;
                    } else if (!(p.a|q.a|s.a|t.a)) continue;
                    auto filter=[&](int l,int m,int n,int o) {
                        return mix(mix(l,n,v.weight),mix(m,o,v.weight),u.weight);
                    };
                    const int alpha=add?255:filter(p.a,q.a,s.a,t.a)*int(255*opacity)/255;
                    if (!alpha) continue;
                    const auto old=out[x];
                    auto blend=[&](int shift,int color) {
                        if constexpr (add) return std::min(255u,((old>>shift)&255)+Uint32(color))<<shift;
                        else return Uint32((((old>>shift)&255)*(255-alpha)+color*alpha)/255)<<shift;
                    };
                    out[x]=blend(16,filter(p.r,q.r,s.r,t.r))|blend(8,filter(p.g,q.g,s.g,t.g))|
                           blend(0,filter(p.b,q.b,s.b,t.b));
                }
            }
        });
        return true;
    }
    // HD strips contain premultiplied color. Classic strips opt in only
    // for binary alpha. Opaque pixels overwrite the previous
    // surface. Match the software base + additive pass without a second
    // SDL copy. Body, barrel and clip still follow the ordinary draw order.
    void vehicle(SDL_FRect box,const SDL_Color* data,const std::array<float,3>& lights,SDL_Rect visible) const {
        int mod[3]{},extra[3]{};
        for (int i=0;i<3;++i) {
            mod[i]=int(255*std::clamp(lights[i],0.f,1.f));
            extra[i]=int(255*std::clamp(lights[i]-1.f,0.f,1.f));
        }
        const int x0=int(box.x),y0=int(box.y),w=int(box.w),h=int(box.h);
        const int left=std::max(visible.x,x0),right=std::min(visible.x+visible.w,x0+w);
        if (left>=right) return;
        for (int y=std::max(visible.y,y0);y<std::min(visible.y+visible.h,y0+h);++y) {
            const auto* src=data+(y-y0)*w;
            auto* dst=rowAt(y);
            for (int x=left;x<right;++x) {
                const auto& p=src[x-x0];
                if (!p.a) continue;
                const Uint32 old=dst[x];
                auto tint=[&](int c,int i) {
                    const int background=int((old>>(16-8*i))&255)*(255-p.a)/255;
                    return Uint32(std::min(255,background+c*mod[i]/255+c*extra[i]/255));
                };
                dst[x]=(tint(p.r,0)<<16)|(tint(p.g,1)<<8)|tint(p.b,2);
            }
        }
    }
    // Axis-aligned tracks are short, constant-width lines. Rasterize only
    // at 1:1, preserving the current clip, alpha and deposition order.
    void track(int x,int y,int x1,int y1,SDL_Color tint) const {
        if ((x!=x1 && y!=y1) || !SDL_GetRectAndLineIntersection(&clip,&x,&y,&x1,&y1)) return;
        const int sx=(x1>x)-(x1<x),sy=(y1>y)-(y1<y);
        const int k=255-tint.a;
        const Uint32 color=(Uint32(tint.r*tint.a/255)<<16)|(Uint32(tint.g*tint.a/255)<<8)|Uint32(tint.b*tint.a/255);
        for (;;) {
            auto& dst=rowAt(y)[x];
            dst=color+(((((dst>>16)&255)*k)/255)<<16)+(((((dst>>8)&255)*k)/255)<<8)+((dst&255)*k)/255;
            if (x==x1 && y==y1) break;
            x+=sx;y+=sy;
        }
    }
    // The light and dust masks are monochrome. Retain stamp order per
    // row and modulate only once, with the same clipped radius as SDL.
    struct Stamp {
        SDL_Rect dest;
        const Uint8* mask;
        int w,h;
        SDL_Color tint;
        bool add;
    };
    std::vector<Stamp> stamps;
    void queue(const SDL_FRect& box,const Uint8* mask,int w,int h,SDL_Color tint,bool add) {
        SDL_Rect dst{int(box.x*scale),int(box.y*scale),int(box.w*scale),int(box.h*scale)};
        if (dst.w>0 && dst.h>0 && SDL_HasRectIntersection(&dst,&clip))
            stamps.push_back({dst,mask,w,h,tint,add});
    }
    void submit() {
        if (stamps.empty()) return;
        paint([&](int start,int end) {
            for (const auto& s:stamps) {
                const auto& d=s.dest;
                const int y0=std::max(start,d.y),y1=std::min(end,d.y+d.h);
                if (y0>=y1) continue;
                const int x0=std::max(clip.x,d.x),x1=std::min(clip.x+clip.w,d.x+d.w);
                for (int y=y0;y<y1;++y) {
                    auto* out=rowAt(y);
                    const auto v=sample(y-d.y,s.h,d.h);
                    const auto* a=s.mask+v.lo*s.w;
                    const auto* b=s.mask+v.hi*s.w;
                    for (int x=x0;x<x1;++x) {
                        const int k=x-d.x;
                        const int alpha=[&] {
                            if (s.w==d.w && s.h==d.h) return int(a[k])*s.tint.a/255;
                            const auto u=sample(k,s.w,d.w);
                            return mix(mix(a[u.lo],b[u.lo],v.weight),mix(a[u.hi],b[u.hi],v.weight),u.weight)*s.tint.a/255;
                        }();
                        if (!alpha) continue;
                        const auto old=out[x];
                        auto blend=[&](int shift,int color) {
                            const int prior=(old>>shift)&255;
                            const int base=s.add?prior:prior*(255-alpha)/255;
                            return Uint32(std::min(255,base+color*alpha/255))<<shift;
                        };
                        out[x]=blend(16,s.tint.r)|blend(8,s.tint.g)|blend(0,s.tint.b);
                    }
                }
            }
        });
        stamps.clear();
    }
};
// Only active while the ordinary depth-sorted body pass paints consecutive
// vehicles. Record the clip for each draw, including doorway slices. No
// SDL calls on workers, no reordering across a turret, sprite or fallback.
class VehicleBatch {
    struct Copy {
        SDL_FRect box;
        const SDL_Color* source;
        std::array<float,3> lights;
        SDL_Rect clip;
    };
    SoftwareField canvas;
    SDL_Renderer* renderer=nullptr;
    std::vector<Copy> work;
    inline static thread_local VehicleBatch* active=nullptr;
public:
    VehicleBatch(SDL_Renderer* r,bool eligible) {
        if (eligible && !active && canvas.acquire(r) && canvas.scale==1) {
            renderer=r;
            active=this;
        }
    }
    ~VehicleBatch() { if (active==this) active=nullptr; }
    static void flush() {
        if (!active || active->work.empty()) return;
        auto& field=active->canvas;
        auto& list=active->work;
        auto paintRows=[&](int start,int end) {
            for (const auto& item:list) {
                const int lo=std::max(start,std::max(item.clip.y,int(item.box.y)));
                const int hi=std::min(end,std::min(item.clip.y+item.clip.h,int(item.box.y)+int(item.box.h)));
                if (hi>lo) field.vehicle(item.box,item.source,item.lights,{item.clip.x,lo,item.clip.w,hi-lo});
            }
        };
        if (list.size()<12) paintRows(field.clip.y,field.clip.y+field.clip.h);
        else field.paint(paintRows);
        list.clear();
    }
    void accept(bool mobile) {
        if (!mobile) finish();
        else if (renderer && !active) active=this;
    }
    void finish() {
        if (active==this) { flush();active=nullptr; }
    }
    static bool draw(SDL_Renderer* r,SDL_FRect box,const SDL_Color* pixels) {
        // The source belongs to the selected picture/livery. A batch
        // ends before a target, camera scale or picture size can change.
        if (active && active->renderer==r) {
            SDL_Rect clip{},visible{};
            if (!SDL_RenderClipEnabled(r) || !SDL_GetRenderClipRect(r,&clip)) return false;
            if (!SDL_GetRectIntersection(&clip,&active->canvas.clip,&visible)) return true;
            auto& list=active->work;
            if (list.empty() && !SDL_FlushRenderer(r)) return false;
            list.push_back({box,pixels,actorLight,visible});
            return true;
        }
        SoftwareField plain;
        if (!plain.acquire(r) || plain.scale!=1) return false;
        plain.vehicle(box,pixels,actorLight,plain.clip);
        return true;
    }
};
}

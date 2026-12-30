#include "basin_view.hpp"
#include "scene_space.hpp"
#include "yard_sample.hpp"
#include "canvas.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#ifdef _MSC_VER
#include <execution>
#endif

namespace wi::basin::ui {
namespace {
float sat(float x) { return std::clamp(x,0.f,1.f); }
int at(float x,float y) { return cell(int(std::floor(x/tile)),int(std::floor(y/tile))); }
float square(float v) { return v*v; }
void controls(LightArgs& args,const R2& o,const DayLighting& light) {
    args.omit[0]=!o.on(R2::Normals);args.omit[1]=!o.on(R2::Roughness);
    args.omit[2]=!o.on(R2::Specular);args.omit[3]=!o.on(R2::AO);
    args.grade[0]=!o.on(R2::Emission);args.grade[1]=!o.on(R2::Sky);
    args.grade[2]=light.exposure;
    args.grade[3]=light.desaturation;
    args.sun=light.sun;
    args.moon=light.moon;
    args.direct[3]=light.terrainSky;
    for (int i=0;i<3;++i) {
        args.direct[i]=light.direct[i];
        args.lunar[i]=light.lunar[i];
    }
    args.water[0]=!o.on(R2::Relief);args.water[1]=!o.on(R2::Water);args.water[2]=!o.on(R2::Landscape);
}
struct Flash { Beam light; float age; int seed; int otherOnly=0; };
constexpr int lifetime=125;
constexpr int resolution=2;
float beamProfile(float along,float across) {
    if (along<0) return 0;
    return square(sat(1-square(across/(.05f+.38f*along))));
}
float attenuation(float d) { return square(sat(1-d))/(1+4*d); }
Tex7 falloff(SDL_Renderer* r,SDL_BlendMode blend,bool cone=false) {
    constexpr int size=64;
    Tex7 t(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,size,size),SDL_DestroyTexture);
    SDL_Color pixels[size*size];
    for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
        const float u=(x-31.5f)/32,v=(y-31.5f)/32;
        const float profile=cone?beamProfile(u,v):1.f;
        pixels[y*size+x]={255,255,255,Uint8(255*profile*attenuation(square(u)+square(v)))};
    }
    if (!t || !SDL_UpdateTexture(t.get(),nullptr,pixels,4*size) ||
        !SDL_SetTextureBlendMode(t.get(),blend)) return {};
    SDL_SetTextureScaleMode(t.get(),SDL_SCALEMODE_LINEAR);
    return t;
}
// SDL software rotation allocates and resamples a full square per vehicle.
// Cache just the lit rectangle of each heading, at 1:1 gameplay scale.
// This approximates the continuous angle within 1.41 degrees on the CPU.
// Camera scale, sunlight and fog clearance still vary on every draw.
// The SDL software renderer normally allocates and bilinearly scales a
// temporary surface on every copy. A contact shadow is almost all clear.
// Keep the shared projection and filter it directly into disjoint bands of
// the existing software framebuffer. All SDL calls stay on the main thread.
struct SoftwareField {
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
    bool shadow(const SDL_FRect& box,int w,int h,const void* data,int pitch) const {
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
                    if (!(p.a|q.a|s.a|t.a)) continue;
                    auto filter=[&](int l,int m,int n,int o) {
                        return mix(mix(l,n,v.weight),mix(m,o,v.weight),u.weight);
                    };
                    const int alpha=filter(p.a,q.a,s.a,t.a);
                    if (!alpha) continue;
                    const auto old=out[x];
                    auto blend=[&](int shift,int color) {
                        return Uint32((((old>>shift)&255)*(255-alpha)+color*alpha)/255)<<shift;
                    };
                    out[x]=blend(16,filter(p.r,q.r,s.r,t.r))|blend(8,filter(p.g,q.g,s.g,t.g))|
                           blend(0,filter(p.b,q.b,s.b,t.b));
                }
            }
        });
        return true;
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
                        const auto u=sample(x-d.x,s.w,d.w);
                        const int alpha=mix(mix(a[u.lo],b[u.lo],v.weight),mix(a[u.hi],b[u.hi],v.weight),u.weight)*s.tint.a/255;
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
struct BeamStamp {
    Tex7 texture;
    SDL_FRect bounds{};
    std::vector<Uint8> alpha;
    static constexpr int headings=128,reach=65;
    void draw(SDL_Renderer* r,int index,float x,float y,float radius,float gain,SoftwareField* field) {
        if (!texture) {
            const float angle=index*(6.283185307f/headings);
            const float dx=std::sin(angle),dy=-std::cos(angle);
            constexpr int n=2*reach;
            std::vector<SDL_Color> pixels(n*n);
            int left=n,top=n,right=0,bottom=0;
            for (int j=0;j<n;++j) for (int i=0;i<n;++i) {
                const float u=(i+.5f-reach)/reach,v=(j+.5f-reach)/reach;
                const float f=beamProfile(u*dx+v*dy,v*dx-u*dy)*attenuation(u*u+v*v);
                if (f<1.f/255) continue;
                pixels[j*n+i]={255,235,184,Uint8(255*f)};
                left=std::min(left,i);right=std::max(right,i);
                top=std::min(top,j);bottom=std::max(bottom,j);
            }
            const int w=right-left+1,h=bottom-top+1;
            if (w<=0 || h<=0) return;
            Tex7 t(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,w,h),SDL_DestroyTexture);
            if (!t || !SDL_UpdateTexture(t.get(),nullptr,pixels.data()+top*n+left,4*n) ||
                !SDL_SetTextureBlendMode(t.get(),SDL_BLENDMODE_ADD)) return;
            alpha.resize(w*h);
            for (int j=0;j<h;++j) for (int i=0;i<w;++i) alpha[j*w+i]=pixels[(top+j)*n+left+i].a;
            bounds={float(left-reach),float(top-reach),float(w),float(h)};
            texture=std::move(t);
        }
        const float z=radius/reach;
        SDL_FRect dest{x+z*bounds.x,y+z*bounds.y,z*bounds.w,z*bounds.h};
        if (field) {
            field->queue(dest,alpha.data(),int(bounds.w),int(bounds.h),{255,235,184,Uint8(255*sat(gain))},true);
            return;
        }
        SDL_SetTextureAlphaModFloat(texture.get(),gain);
        SDL_RenderTexture(r,texture.get(),nullptr,&dest);
    }
};
// Work in world pixels. Shrink soft lobes at the edge of visibility so a
// light cannot brighten the boundary or leak out of the player's sight.
float clearance(const View& v,float x,float y,float radius) {
    const auto& w=v.world;
    if (!w.visible(v.side,at(x,y))) return 0;
    const int x0=int(std::floor((x-radius)/tile)),x1=int((x+radius)/tile);
    const int y0=int(std::floor((y-radius)/tile)),y1=int((y+radius)/tile);
    for (int j=y0;j<=y1;++j) for (int i=x0;i<=x1;++i) if (!w.visible(v.side,cell(i,j))) {
        const float dx=x-std::clamp(x,float(i*tile),float((i+1)*tile));
        const float dy=y-std::clamp(y,float(j*tile),float((j+1)*tile));
        radius=std::min(radius,std::max(0.f,std::sqrt(dx*dx+dy*dy)-1));
    }
    return radius;
}
void puff(SDL_Renderer* r,const Tex7& tex,SDL_FPoint base,float x,float y,
          float radius,SDL_Color tint,float strength,float aspect=1) {
    if (!tex || radius<.5f || strength<.004f) return;
    SDL_SetTextureColorMod(tex.get(),tint.r,tint.g,tint.b);
    SDL_SetTextureAlphaModFloat(tex.get(),sat(strength));
    SDL_FRect dest{base.x+x-radius,base.y+y-radius*aspect,2*radius,2*radius*aspect};
    SDL_RenderTexture(r,tex.get(),nullptr,&dest);
}
}
struct Relight::Scene {
    std::shared_ptr<Pipeline> pipeline;
    Materials bank;
    std::unique_ptr<Materials> study;
    YardSample sample;
    YardSample::Uploads uploads;
    YardSample::Uploads* collect=nullptr;
    std::array<YardSample,3> stations;
    std::vector<Beam> lenses;
    std::vector<SDL_Vertex> tread;
    struct Drift { float x,y,radius,gain; SDL_Color tint; };
    std::vector<Drift> drifts;
    DayLighting daylight{};
    Sun sun{};
    float night=0,seconds=0;
    Tex7 halo,soft,shadow,headlight;
    std::array<BeamStamp,BeamStamp::headings> beams;
    int sw=0,sh=0;
    std::unordered_set<int> painted;
    std::vector<Flash> flashes;
    std::vector<Beam> fixtures;
    struct Light {
        Beam beam; int owner;
        std::vector<std::size_t> nearby{};
    };
    std::vector<Light> lamps;
    // Only the visibility of a ray is reusable. Recompute colour, strength,
    // ground normals, gain, grade and the light's extent on every frame.
    struct OcclusionSite {
        int id,size;
        float x,y;
        std::vector<SurfaceFrame::Caster> columns;
        bool matches(const space::Site& s) const {
            return id==s.id && size==s.size && x==s.cx && y==s.cy &&
                columns.size()==s.columns.size() && std::equal(columns.begin(),columns.end(),s.columns.begin(),
                    [](auto a,auto b){return a.low==b.low && a.high==b.high;});
        }
    };
    std::vector<OcclusionSite> walls;
    std::array<space::Occluder,tiles> previousBlockers{};
    std::array<bool,tiles> openGround{};
    struct Rays {
        int owner=0,x0=0,y0=0;
        float x=0,y=0,z=0;
        std::vector<std::size_t> nearby;
        // Odd world pixels at a 2 px pitch. Each parallel stripe owns
        // distinct rows. 0 unknown, 1 closed, 2 open.
        static constexpr int side=64;
        std::array<Uint8,side*side> cell{};
        void bind(const Light& light) {
            const auto& b=light.beam;
            if (owner==light.owner && x==b.x && y==b.y && z==b.z && nearby==light.nearby) return;
            owner=light.owner;x=b.x;y=b.y;z=b.z;nearby=light.nearby;
            x0=2*int(std::floor(x*.5f))-side+1;
            y0=2*int(std::floor((y+z*.36f)*.5f))-side+1;
            cell.fill(0);
        }
        Uint8* at(int px,int py) {
            const unsigned u=unsigned(px-x0),v=unsigned(py-y0);
            if (u>=2*side || v>=2*side || ((u|v)&1)) return nullptr;
            return &cell[v/2*side+u/2];
        }
    };
    std::vector<Rays> rays;
    void prepareRays(const View&);
    std::array<space::Occluder,width*height> blockers{};
    Tex7 pools,foliage;
    int plantPhase=-1;
    std::vector<SDL_Color> lightmap;
    std::vector<SDL_FPoint> mounts;
    void environment(SDL_Renderer*,const View&);
    void guides(SDL_Renderer*,const View&) const;
    bool clear(const View&,const Light&,float x,float y,int target=0,float z=0) const;
    std::array<float,3> receiver(const View&,float x,float y,float z,bool local,int& count) const;
    struct Door { int pos,facing,side,born; std::vector<SDL_FPoint> points; bool depth; };
    std::vector<Door> doors;
    std::vector<space::Site> sites;
    std::map<int,std::size_t> indices;
    // Only the soil field is static. Keep exactly the inputs of imprint(),
    // never its lighting, visibility, sun projection or moving intervals.
    struct Footing {
        float x,y,halfW,halfH,fade;
        bool solid;
        std::vector<SDL_FPoint> edge;
        bool matches(const space::Site& s) const {
            return x==s.anchorX && y==s.anchorY && halfW==s.halfW && halfH==s.halfH &&
                fade==s.fade && solid==!s.columns.empty() && edge.size()==s.edge.size() &&
                std::equal(edge.begin(),edge.end(),s.edge.begin(),
                    [](SDL_FPoint a,SDL_FPoint b){return a.x==b.x && a.y==b.y;});
        }
    };
    std::vector<Footing> footprints;
    std::array<int,4> soilRegion{};
    std::vector<space::Edge> edges;
    void soil(int x,int y,int w,int h) {
        const std::array<int,4> region{x,y,w,h};
        if (region==soilRegion && footprints.size()==sites.size() &&
            !SDL_getenv("WI_R3_REFERENCE_CAST") &&
            std::equal(footprints.begin(),footprints.end(),sites.begin(),
                [](const Footing& f,const space::Site& s){return f.matches(s);})) return;
        edges.assign(w*h,{});
        footprints.clear();
        for (const auto& s:sites) {
            space::imprint(s,edges,x,y,w,h);
            footprints.push_back({s.anchorX,s.anchorY,s.halfW,s.halfH,s.fade,!s.columns.empty(),s.edge});
        }
        soilRegion=region;
    }
    space::SunMap projection;
    Counts stats{};
    bool surveying=false,directDepth=false;
    struct Layers { std::vector<Materials::Frame> body,front; };
    std::map<int,Layers> pending;
    // Six native 512-square histories at most (~31 MiB). The immutable
    // material and lighting comparisons still run on every hit, including
    // after load/seek, even if a different actor inherits the same id.
    struct ReceiverHistory { int id; std::shared_ptr<SurfaceFrame::LitRows> rows; };
    std::list<ReceiverHistory> software;
    std::shared_ptr<SurfaceFrame::LitRows>* history(int id) {
        auto it=std::find_if(software.begin(),software.end(),[&](const auto& entry){return entry.id==id;});
        if (it!=software.end()) software.splice(software.begin(),software,it);
        else {
            software.push_front({id,{}});
            if (software.size()>6) software.pop_back();
        }
        return &software.front().rows;
    }
    std::size_t held=0;
    std::unordered_set<const SurfaceFrame*> pinned;
    struct Source { SurfaceFrame::Emitter fx; int owner,born; unsigned seed; int stop=0; };
    std::vector<Source> sources;
    std::vector<Source> cooling;
    int lastTick=-1;
    void particles(SDL_Renderer*,const View&);
    explicit Scene(SDL_Renderer* r):pipeline(Pipeline::acquire(r)),halo(falloff(r,SDL_BLENDMODE_ADD)),soft(falloff(r,SDL_BLENDMODE_BLEND)),
        headlight(falloff(r,SDL_BLENDMODE_ADD,true)) {}
    void cast(SDL_Renderer*,const View&);
};
Actor::Spot Relight::display(const Actor& unit,int ticks,double fraction) const {
    if (scene && unit.exitFacing>=0 && valid(unit.exitFrom)) {
        const int kind=unit.kind<eagle?hrc:vts;
        for (const auto& d:scene->doors) if (d.pos==unit.exitFrom && d.facing==unit.exitFacing &&
            d.side==unit.side && d.born<=unit.born && d.points.size()==std::size_t(kind==hrc?2:1)) {
            const auto bay=apron(kind,d.pos,d.facing);
            const auto& origin=d.points[unit.pos==bay.cells[0] || kind==vts?0:1];
            const auto landing=unit.place(fraction);
            const double t=std::clamp((ticks-unit.born+fraction)/unit.crossing(),0.,1.);
            const double half=footprint(kind,d.facing).w*16.;
            return {std::lerp(col(d.pos)*32.+half+origin.x,landing.x,t),
                    std::lerp(row(d.pos)*32.+half+origin.y,landing.y,t)};
        }
    }
    return unit.display(ticks,fraction);
}
bool Relight::depthDoor(const Actor& a) const {
    return scene && specialists && std::any_of(scene->doors.begin(),scene->doors.end(),[&](const auto& d) {
        return d.depth && d.pos==a.exitFrom && d.facing==a.exitFacing && d.side==a.side && d.born<=a.born;
    });
}
bool Relight::mapped(int id) const {
    return scene && scene->indices.contains(id);
}
Relight::Counts Relight::counts() const {
    if (!scene) return {};
    auto data=scene->stats;
    data.decodes=scene->bank.decodes;
    data.decodeNS=scene->bank.decodeNS;
    if (scene->study) {
        data.decodes+=scene->study->decodes;
        data.decodeNS+=scene->study->decodeNS;
    }
    return data;
}
bool Relight::unit(SDL_Renderer* r,const View& v,const Actor& a,const std::function<bool()>& draw) const {
    if (!scene || !portable(a.kind)) return draw();
    struct RestoreLight {
        std::array<float,3> previous=actorLight;
        ~RestoreLight() { actorLight=previous; }
    } lightScope;
    const auto pos=v.point(a),origin=v.base();
    if (!scene->sites.empty())
        actorLight=scene->receiver(v,pos.x-origin.x,pos.y-origin.y,7,options.on(R2::Units),scene->stats.litUnits);
    // Compensate dark team paint before the common atmospheric pass.
    // Limit the fill on already lit sprites; do not brighten their backdrop.
    if (options.on(R2::NightFill) && scene->night>0) {
        const float factor=scene->night*(a.kind<eagle?.55f:.24f);
        for (int i=0;i<3;++i)
            actorLight[i]+=factor*(i==2?.67f:1.f)*sat(1.8f-actorLight[i]);
    }
    if (scene->sites.empty()) return draw();
    if (a.exitFrom>=0) {
        if (!depthDoor(a)) return draw();
        if (scene->night>0) ++scene->stats.ambientCrossings;
    }
    const auto p=pos,base=origin;
    // Clip only actors near a material. Keep map clipping and draw the actual
    // sprite (including its turret), without changing selection or the radar.
    constexpr int reach=44;
    SDL_Rect bounds{int(std::floor(p.x))-reach,int(std::floor(p.y))-reach,2*reach+1,2*reach+1};
    SDL_Rect old{},box=bounds;
    const bool clipped=SDL_RenderClipEnabled(r);
    if (clipped && (!SDL_GetRenderClipRect(r,&old) || !SDL_GetRectIntersection(&bounds,&old,&box))) return draw();
    const int wx=int(std::round(box.x-base.x)),wy=int(std::round(box.y-base.y));
    // A thin overlap needs only the intersecting rows of the height map.
    // Combine walls before drawing. Keep the old per-pixel depth test as
    // an independent oracle for doors, partial map clips and moving units.
    const float foot=p.y-base.y+(a.kind<eagle?5.f:8.f);
    const auto obstructionHeight=[&](int y){
        return std::clamp((foot-y-.5f)/space::lift,0.f,a.kind<eagle?17.f:19.f)+1;
    };
    constexpr int stride=2*reach+1;
    std::array<Uint8,stride*stride> hidden{};
    bool masked=false;
    if (scene->directDepth) {
        for (int y=0;y<box.h;++y) for (int x=0;x<box.w;++x)
            for (const auto& s:scene->sites) if (s.fade>.5f && s.at(wx+x,wy+y)>obstructionHeight(wy+y)) {
                hidden[y*stride+x]=1;
                masked=true;
                break;
            }
    } else for (const auto& s:scene->sites) {
        if (s.fade<=.5f) continue;
        const int x0=std::max(wx,s.left),x1=std::min(wx+box.w,s.left+s.size);
        if (x0>=x1) continue;
        const int end=std::min(wy+box.h,s.top+s.size);
        for (int y=std::max(wy,s.top);y<end;++y) {
            const auto* in=s.height.data()+(y-s.top)*s.size+(x0-s.left);
            auto* out=hidden.data()+(y-wy)*stride+(x0-wx);
            // Stored heights are offset by one. Compare integer heights
            // against the floor of the same nonnegative row threshold.
            const int threshold=int(obstructionHeight(y))+1;
            int any=0;
            for (int x=0;x<x1-x0;++x) {
                const int occluded=in[x]>threshold;
                out[x]|=Uint8(occluded);
                any|=occluded;
            }
            masked|=any!=0;
        }
    }
    if (!masked) return draw();
    // Adjacent scan lines with the same visible run share a single SDL clip.
    std::vector<SDL_Rect> runs;
    for (int y=0;y<box.h;++y) {
        int start=0;
        for (int x=0;x<=box.w;++x) {
            if (x<box.w && !hidden[y*stride+x]) continue;
            if (x>start) {
                const SDL_Rect row{box.x+start,box.y+y,x-start,1};
                if (!runs.empty() && runs.back().x==row.x && runs.back().w==row.w &&
                    runs.back().y+runs.back().h==row.y) ++runs.back().h;
                else runs.push_back(row);
            }
            start=x+1;
        }
    }
    ++scene->stats.clipped;
    struct Restore {
        SDL_Renderer* r;
        const SDL_Rect* old;
        ~Restore() { SDL_SetRenderClipRect(r,old); }
    } restore{r,clipped?&old:nullptr};
    bool local=runs.empty();
    for (auto& rect:runs) {
        wi::ui::require(SDL_SetRenderClipRect(r,&rect));
        local=draw() || local;
    }
    return local;
}

bool Relight::gpu() const { return scene && scene->pipeline->pass; }
int Relight::surfaces() const { return scene?int(scene->painted.size()):0; }
int Relight::rejected() const { return scene?scene->bank.errors+(scene->study?scene->study->errors:0):0; }
bool Relight::painted(int id) const { return scene && scene->painted.contains(id); }
bool Relight::terrain(SDL_Renderer* r,const View& v,bool beginPass) const {
    if (!gpu()) return false;
    if (!beginPass) return SDL_SetGPURenderState(r,nullptr);
    LightArgs args{};
    controls(args,options,scene->daylight);
    args.layout[0]=float(v.biome); args.layout[1]=float(height*tile);
    args.layout[2]=float(Terrain::detailSide); args.layout[3]=2;
    args.team[3]=scene->seconds;args.lod[0]=v.scale()*v.screen.density;
    if (v.match.free() && !v.spectator) {
        args.team[0]=float(v.soilChannel);
        if (v.soilLamp && !v.soilChannel && valid(v.locate(v.x,v.y))) {
            const auto at=v.toMap(v.x,v.y),origin=v.base();
            const float x=at.x-origin.x,y=at.y-origin.y;
            const float radius=clearance(v,x,y,78.f);
            if (radius>1.f) {
                args.lamps[0][0]=x;args.lamps[0][1]=y;
                args.lamps[0][2]=31.f;args.lamps[0][3]=1.f/(radius*radius);
            }
        }
    }
    return scene->pipeline->bind(r,args);
}
void Relight::advance(const World& w) {
    while (!marks.empty() && (w.ticks-marks.front().tick>lifetime || w.ticks<marks.back().tick)) marks.pop_front();
    auto record=[&](float x,float y,float dx,float dy,bool crater) {
        const int p=at(x,y);
        if (!valid(p) || w.surface(p)=='~') return;
        unsigned viewers=0;
        for (int s=0;s<w.sides();++s) if (w.visible(s,p)) viewers|=1u<<s;
        if (!viewers) return;
        if (marks.size()>=2048) marks.pop_front();
        marks.push_back({x,y,dx,dy,w.ticks,viewers,crater});
    };
    for (const auto& a:w.all) {
        if (!a.alive() || a.kind<eagle || !portable(a.kind) || a.next<0 ||
            (a.kind==bullpup && a.service) || (w.ticks+a.id)%3) continue;
        const auto p=a.place(),q=a.place(.5);
        const float dx=float(q.x-p.x),dy=float(q.y-p.y),length=std::hypot(dx,dy);
        if (length>.01f) record(float(p.x),float(p.y),dx/length,dy/length,false);
    }
    for (const auto& e:w.effects) if (e.damage<=forced && e.kind>=eagle && e.due==w.ticks) {
        const bool ruin=e.damage==destroyed;
        record(col(e.dest)*32.f+16*(ruin?footprint(e.kind,e.facing).w:1),row(e.dest)*32.f+16*(ruin?footprint(e.kind,e.facing).h:1),0,0,true);
    }
}
void Relight::prepare(SDL_Renderer* r,const std::filesystem::path& audio) {
    if (!scene) scene=std::make_shared<Scene>(r);
    if (scene->bank.root.empty() && !audio.empty()) scene->bank.scan(audio.parent_path());
}
void Relight::begin(SDL_Renderer* r,const View& v,const DayLighting& frame) {
    prepare(r,v.art.audio);
    auto& s=*scene;
    if (!yardB && !s.study && yardStudy!=YardStudy::disabled && !v.art.audio.empty()) {
        s.study=std::make_unique<Materials>();
        s.study->scan(v.art.audio.parent_path()/"r1");
    }
    if (s.study) {s.study->decodeNS=0;s.study->decodes=0;}
    s.lenses.clear();s.lamps.clear();s.mounts.clear();
    s.daylight=frame;
    s.sun=frame.sun;
    s.night=lampLevel(frame.air.darkness);
    s.painted.clear(); s.flashes.clear(); s.fixtures.clear(); s.doors.clear();
    const double now=v.world.ticks+double(v.subTick);
    s.seconds=float(std::fmod(now/12.5,4096.));
    for (const auto& e:v.world.effects) {
        if ((!options.on(R2::Flashes) && !options.on(R2::Hits)) || now<e.start || e.damage>forced) continue;
        const float age=float(now-e.due),elapsed=float(now-e.start);
        const bool ruin=e.damage==destroyed;
        const float x=col(e.origin)*32.f+16,y=row(e.origin)*32.f+16;
        const float u=col(e.dest)*32.f+16*(ruin?footprint(e.kind,e.facing).w:1);
        const float t=row(e.dest)*32.f+16*(ruin?footprint(e.kind,e.facing).h:1);
        if (!ruin && elapsed<3 && v.world.visible(v.side,e.origin)) {
            const float len=std::max(.01f,std::hypot(u-x,t-y));
            s.flashes.push_back({{x+13*(u-x)/len,y+13*(t-y)/len,12,30,1,.67f,.27f,.82f*(1-elapsed/3)},-1,e.origin});
        }
        if (age<0 && (e.kind==rocket || e.kind==hydra || e.kind==trooper) &&
            v.world.visible(v.side,e.origin) && v.world.visible(v.side,e.dest)) {
            const float f=elapsed/std::max(1,e.due-e.start);
            s.flashes.push_back({{x+f*(u-x),y+f*(t-y),17,21,1,.54f,.18f,.58f},-1,e.origin});
        }
        if (age>=0 && age<9 && v.world.visible(v.side,e.dest))
            s.flashes.push_back({{u,t,ruin?29.f:14.f,ruin?78.f:39.f,1,.44f,.105f,
                (1-age/9)*(ruin?1.48f:.92f)},age,e.dest+e.due});
    }
    s.sites.clear();s.indices.clear();s.stats={};s.projection.data.clear();
    s.bank.decodeNS=0;s.bank.decodes=0;s.held=0;s.pinned.clear();s.pending.clear();s.sources.clear();
    if (v.world.ticks<s.lastTick) s.cooling.clear();
    else if (v.world.ticks==s.lastTick) {
        // Paused edits, repairs and repeated draws can show several states
        // at the very same tick. Only the last one may leave a trail. Keep
        // sources from earlier simulated ticks so they still cool naturally.
        std::erase_if(s.cooling,[&](const Scene::Source& t){return t.stop==s.lastTick;});
    }
    s.lastTick=v.world.ticks;
    // Gather only visible, resolved layers. No drawing or world mutation here.
    const auto lo=v.toMap(ox,oy),hi=v.toMap(ox+v.mapW(),oy+v.mapH());
    s.directDepth=SDL_getenv("WI_R3_REFERENCE_CAST")!=nullptr;
    s.surveying=true;
    s.uploads.clear();
    s.collect=gpu() && !SDL_getenv("WI_R2_STANDARD_UPLOAD") && !SDL_getenv("WI_R3_SINGLE_UPLOAD")?
              &s.uploads:nullptr;
    if (v.showArt) for (const auto& a:v.world.all) {
        if (!a.alive() || portable(a.kind) || (!s.bank.mounted[a.kind] && !(yardB && a.kind==hq) && !(specialists && rotatable(a.kind))) ||
            !v.world.seen(v.side,a)) continue;
        const auto p=v.point(a);
        if (p.x-16<lo.x-225 || p.y-16<lo.y-225 || p.x-16>hi.x+225 || p.y-16>hi.y+225) continue;
        object(r,v,a,p.x-16,p.y-16);
    }
    s.surveying=false;
    s.collect=nullptr;
    if (!s.uploads.empty()) {
        const auto start=SDL_GetTicksNS();
        s.stats.grouped=s.sample.flush(s.uploads);
        s.stats.groupNS=SDL_GetTicksNS()-start;
        s.stats.poseNS+=s.stats.groupNS;
        s.stats.updateNS+=s.stats.groupNS;
    }
    // Never scan the actor list for each lighting sample. Only visible
    // structures may block a pool, so concealed objects cannot betray fog.
    if (!s.lamps.empty()) {
        s.blockers.fill({});
        // Collect the actual visible meshes once per emitter. Include the
        // parts outside the building footprint. Never query unseen sites.
        for (auto& light:s.lamps) for (std::size_t i=0;i<s.sites.size();++i) {
            const auto& wall=s.sites[i];
            if (wall.id==light.owner || wall.columns.empty()) continue;
            const auto& b=light.beam;
            const float reach=b.radius+.5f*wall.size+2;
            if (std::abs(b.x-wall.cx)<=reach && std::abs(b.y+b.z*space::lift-wall.cy)<=reach+12)
                light.nearby.push_back(i);
        }
        for (const auto& a:v.world.all) {
            if (!a.alive() || portable(a.kind) || !v.world.seen(v.side,a)) continue;
            for (int y=0;y<a.def().h;++y) for (int x=0;x<a.def().w;++x) {
                const int p=offset(a.pos,x,y);
                if (valid(p)) {
                    const auto entry=s.indices.find(a.id);
                    s.blockers[p]={a.id,entry!=s.indices.end() && !s.sites[entry->second].columns.empty()};
                }
            }
        }
    }
    s.stats.sites=int(s.sites.size());
    for (auto& flash:s.flashes) {
        auto& b=flash.light;
        b.radius=clearance(v,b.x,b.y,b.radius);
    }
}
#include "environment.inc"
// Project the footprint in the direction opposite the sun. Contact and
// penumbra share a max mask, so overlapping actors cannot double-darken.
void Relight::Scene::cast(SDL_Renderer* r,const View& v) {
    const auto base=v.base(),lo=v.toMap(ox,oy),hi=v.toMap(ox+v.mapW(),oy+v.mapH());
    const float left=std::floor((lo.x-base.x)/resolution)*resolution-2;
    const float top=std::floor((lo.y-base.y)/resolution)*resolution-2;
    const int w=int((hi.x-lo.x)/resolution)+5,h=int((hi.y-lo.y)/resolution)+5;
    if (!shadow || w!=sw || h!=sh) {
        sw=w;sh=h;
        shadow.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,w,h),SDL_DestroyTexture);
        if (!shadow || !SDL_SetTextureBlendMode(shadow.get(),SDL_BLENDMODE_BLEND)) return;
        SDL_SetTextureScaleMode(shadow.get(),SDL_SCALEMODE_LINEAR);
    }
    void* buf=nullptr;
    int pitch=0;
    if (!SDL_LockTexture(shadow.get(),nullptr,&buf,&pitch)) return;
    auto line=[&](int j){return reinterpret_cast<SDL_Color*>(static_cast<Uint8*>(buf)+j*pitch);};
    for (int j=0;j<h;++j) std::fill_n(line(j),w,SDL_Color{9,16,25,0});
    const int l=int(left),t0=int(top);
    const bool longShadows=v.lighting7.mode==LightMode::shadows && sun.power>0;
    if (!sites.empty()) {
        soil(l,t0,w,h);
        if (longShadows) {
            projection.reset(l,t0,w,h,sun);
            for (const auto& s:sites) projection.project(s);
        }
        const auto tint=space::dustColor(v.biome);
        for (int j=0;j<h;++j) for (int i=0;i<w;++i) {
            const auto& e=edges[j*w+i];
            const int x=l+i*2+1,y=t0+j*2+1;
            const float cover=longShadows?projection.ground(i,j):0.f;
            if (!e.soil && !cover) continue;
            const int tileIndex=at(float(x),float(y));
            if (!valid(tileIndex) || !v.world.visible(v.side,tileIndex)) continue;
            const float grain=space::noise(unsigned(y)*31337u+unsigned(x));
            const char surface=v.world.surface(tileIndex);
            const bool dry=surface!='~' && surface!='=' && surface!='#';
            const float track=surface=='+'?.24f:1.f;
            const float driftRidge=dry && v.lighting7.options.on(R2::Footing)?track*e.ridge*(v.biome==Biome::snow?.84f:v.biome==Biome::grass?.21f:.61f):0;
            const float dust=dry && v.lighting7.options.on(R2::Footing)?track*e.soil*(.20f+.39f*grain):0.f;
            const float contact=dry && v.lighting7.options.on(R2::Contact)?e.contact*(1-.53f*night):0.f;
            const float shade=std::max(contact,cover*sun.power*136);
            const float alpha=dust+driftRidge+shade;
            if (alpha<1) continue;
            const float pressure=v.biome==Biome::snow?.75f:v.biome==Biome::grass?.82f:.86f;
            auto channel=[&](float dirt,float black){
                const float crest=std::min(255.f,dirt*(1.04f+.15f*grain));
                return Uint8((pressure*dirt*dust+crest*driftRidge+black*shade)/alpha);
            };
            line(j)[i]={channel(tint.r,12),channel(tint.g,17),channel(tint.b,24),Uint8(std::min(235.f,alpha))};
            if (contact) ++stats.contacts;
            if (cover>0) ++stats.shade;
        }
    }
    if (v.lighting7.mode==LightMode::shadows) for (const auto& a:v.world.all) {
        if (indices.contains(a.id)) continue;
        if (!a.alive() || (a.kind==bullpup && a.service) || !v.world.seen(v.side,a)) continue;
        const auto p=a.display(v.world.ticks,v.subTick);
        const float x=float(p.x)+(a.def().w-1)*16,y=float(p.y)+(a.def().h-1)*16;
        const bool mobile=portable(a.kind);
        const float rx=mobile?(a.kind<eagle?3.f:9.f):a.def().w*13.f,ry=mobile?rx*.65f:a.def().h*12.f;
        if (mobile && !longShadows) {
            if (!v.lighting7.options.on(R2::Contact)) continue;
            // Outside 1.36 times the squared radius both contributions
            // are exactly zero when the sun has set.
            const int x0=std::max(0,int((x-left-1.2f*rx-1)/resolution));
            const int x1=std::min(w,int((x-left+1.2f*rx+1)/resolution)+1);
            const int y0=std::max(0,int((y-top-1.2f*ry-1)/resolution));
            const int y1=std::min(h,int((y-top+1.2f*ry+1)/resolution)+1);
            for (int j=y0;j<y1;++j) {
                const float b=top+j*resolution+1;
                const float y2=square(std::abs(b-y)/ry);
                for (int i=x0;i<x1;++i) {
                    const float u=left+i*resolution+1;
                    const float d=square(std::abs(u-x)/rx)+y2;
                    if (d>=1.36f || !v.world.visible(v.side,at(u,b))) continue;
                    auto& alpha=line(j)[i].a;
                    alpha=std::max(alpha,Uint8(98.f*sat((1.36f-d)*2.1f)*(1-.65f*night)));
                }
            }
            continue;
        }
        const float ht=mobile?7.f:std::min(41.f,ry+7);
        const float scale=ht/std::sqrt(sun.z*sun.z+.128f);
        const float dx=-scale*sun.x,dy=-scale*sun.y*.78801f;
        const float inv=1/std::max(.01f,square(dx/rx)+square(dy/ry));
        const float fade=mobile?1.f:placement(v.world,a,v.subTick);
        const int i0=std::max(0,int((x-left+std::min(dx,0.f)-rx-10)/resolution));
        const int i1=std::min(w,int((x-left+std::max(dx,0.f)+rx+10)/resolution));
        const int j0=std::max(0,int((y-top+std::min(dy,0.f)-ry-10)/resolution));
        const int j1=std::min(h,int((y-top+std::max(dy,0.f)+ry+10)/resolution));
        auto edge=[&](float u,float v0) {
            u=std::abs(u)/rx; v0=std::abs(v0)/ry;
            return mobile?u*u+v0*v0:std::max(u,v0)+.14f*std::min(u,v0);
        };
        for (int j=j0;j<j1;++j) for (int i=i0;i<i1;++i) {
            const float u=left+i*resolution+1,v0=top+j*resolution+1;
            if (!v.world.visible(v.side,at(u,v0))) continue;
            const float a0=u-x,b0=v0-y,t=sat((dx*a0/square(rx)+dy*b0/square(ry))*inv);
            const float contact=v.lighting7.options.on(R2::Contact)*98.f*sat((1.36f-edge(a0,b0))*2.1f)*(1-.65f*night);
            const float castLight=116*sun.power*sat((1.21f-edge(a0-dx*t,b0-dy*t))*(3.1f-1.8f*t));
            auto& alpha=line(j)[i].a;
            alpha=std::max(alpha,Uint8(std::max(contact,castLight)*fade));
        }
    }
    const SDL_FRect dest{base.x+left,base.y+top,float(w*resolution),float(h*resolution)};
    SoftwareField native;
    const bool drawn=!pipeline->pass && native.acquire(r) && native.shadow(dest,w,h,buf,pitch);
    SDL_UnlockTexture(shadow.get());
    if (!drawn) SDL_RenderTexture(r,shadow.get(),nullptr,&dest);
}
void Relight::ground(SDL_Renderer* r,const View& v) const {
    if (!scene) return;
    if (mode==LightMode::shadows || !scene->sites.empty()) {
        const auto started=SDL_GetTicksNS();
        scene->cast(r,v);
        scene->stats.castNS+=SDL_GetTicksNS()-started;
    }
    const auto base=v.base(),lo=v.toMap(ox,oy),hi=v.toMap(ox+v.mapW(),oy+v.mapH());
    scene->environment(r,v);
    SoftwareField floor;
    auto* direct=!scene->pipeline->pass && (!marks.empty() || scene->night>0) && floor.acquire(r)?&floor:nullptr;
    // Directional vehicle lights belong on the ground, behind sprites.
    // Do not synthesize light pools at buildings without authored sockets.
    if (options.on(R2::Headlights) && scene->night>0 && scene->headlight) {
        auto* beam=scene->headlight.get();
        SDL_SetTextureColorMod(beam,255,235,184);
        SDL_SetTextureAlphaModFloat(beam,scene->night*.83f);
        for (const auto& a:v.world.all) {
            if (!a.ready() || a.kind<eagle || !portable(a.kind) || (a.kind==bullpup && a.service) ||
                !v.world.seen(v.side,a)) continue;
            const auto p=display(a,v.world.ticks,v.subTick);
            const float x=float(p.x)+base.x,y=float(p.y)+base.y;
            if (x<lo.x-65 || x>hi.x+65 || y<lo.y-65 || y>hi.y+65) continue;
            const int turn=(a.dir-a.oldDir+12)%8-4;
            const double face=a.next>=0 && a.motion.elapsed<4?
                a.oldDir+turn*(a.motion.elapsed+v.subTick)/4.:a.dir;
            const float radius=clearance(v,float(p.x),float(p.y),65);
            if (radius<8) continue;
            if (!scene->pipeline->pass) {
                constexpr int n=BeamStamp::headings;
                const int index=(int(std::round(face*n/8))+n)%n;
                scene->beams[index].draw(r,index,x,y,radius,scene->night*.83f,direct);
                continue;
            }
            const SDL_FRect dest{x-radius,y-radius,2*radius,2*radius};
            SDL_RenderTextureRotated(r,beam,nullptr,&dest,45*face-90,nullptr,SDL_FLIP_NONE);
        }
    }
    if (direct) direct->submit();
    const SDL_Color color=v.biome==Biome::snow?SDL_Color{70,100,131,255}:SDL_Color{42,27,14,255};
    auto& tread=scene->tread;
    auto& drifts=scene->drifts;
    tread.clear();drifts.clear();
    const bool batch=scene->pipeline->pass!=nullptr;
    auto flush=[&] {
        if (!tread.empty()) wi::ui::require(SDL_RenderGeometry(r,nullptr,tread.data(),int(tread.size()),nullptr,0));
        if (direct && !direct->stamps.empty()) {
            wi::ui::require(SDL_FlushRenderer(r));
            direct->submit();
        }
        for (const auto& d:drifts) puff(r,scene->soft,base,d.x,d.y,d.radius,d.tint,d.gain);
        tread.clear();drifts.clear();
    };
    for (const auto& m:marks) {
        const float x=m.x+base.x,y=m.y+base.y;
        if (x<lo.x-22 || x>hi.x+22 || y<lo.y-22 || y>hi.y+22 ||
            !(m.viewers&(1u<<v.side)) || !v.world.visible(v.side,at(m.x,m.y))) continue;
        const float age=v.world.ticks-m.tick+v.subTick;
        const float f=sat(1-age/lifetime);
        if (v.world.fog && clearance(v,m.x,m.y,m.crater?16.f:8.f)<(m.crater?16.f:8.f)) continue;
        if (m.crater) {
            if (!options.on(R2::Crater)) continue;
            flush();
            puff(r,scene->soft,base,m.x,m.y,16,{15,11,8,255},.88f*f,.76f);
        } else {
            if (!batch) SDL_SetRenderDrawColor(r,color.r,color.g,color.b,Uint8(84*f));
            if (options.on(R2::Tracks)) for (float d:{-5.f,5.f}) {
                const float u=x+d*m.dy,t=y-d*m.dx;
                if (!batch) SDL_RenderLine(r,u-4*m.dx,t-4*m.dy,u+4*m.dx,t+4*m.dy);
                else {
                    // Keep the two wheel paths at native width. Paint
                    // airborne dust over the tread, retaining crater order.
                    const SDL_FColor tint{color.r/255.f,color.g/255.f,color.b/255.f,Uint8(84*f)/255.f};
                    auto vertex=[&](float along,float across) {
                        return SDL_Vertex{{u+.5f+along*m.dx-across*m.dy,t+.5f+along*m.dy+across*m.dx},tint,{}};
                    };
                    const auto a=vertex(-4.5f,-.5f),b=vertex(4.5f,-.5f),c=vertex(4.5f,.5f),d0=vertex(-4.5f,.5f);
                    tread.insert(tread.end(),{a,b,c,a,c,d0});
                }
            }
            if (options.on(R2::Dust) && age<10) {
                const auto dirt=space::dustColor(v.biome);
                const float u=m.x+age*(.44f+.23f*std::sin(scene->seconds*.27f));
                const float t=m.y+age*(.15f*std::cos(scene->seconds*.19f)-space::lift);
                const float radius=clearance(v,u,t,6+age);
                if (batch) drifts.push_back({u,t,radius,(1-age*.1f)*.42f,dirt});
                else if (direct && scene->soft && radius>=.5f) {
                    // As on the GPU, dust lies over the treads deposited
                    // since the previous crater. Craters flush both layers.
                    static const auto opacity=[] {
                        std::array<Uint8,64*64> values{};
                        for (int i=0;i<64*64;++i) values[i]=Uint8(255*attenuation(
                            square((i%64-31.5f)/32)+square((i/64-31.5f)/32)));
                        return values;
                    }();
                    const float gain=(1-age*.1f)*.42f;
                    if (gain>=.004f) direct->queue({base.x+u-radius,base.y+t-radius,2*radius,2*radius},
                        opacity.data(),64,64,{dirt.r,dirt.g,dirt.b,Uint8(255*gain)},false);
                } else puff(r,scene->soft,base,u,t,radius,dirt,(1-age*.1f)*.42f);
            }
        }
    }
    flush();
}
void Relight::spill(SDL_Renderer* r,const View& v) const {
    if (!scene) return;
    auto glow=[&](const Beam& b,float scale) {
        const SDL_Color c{Uint8(sat(b.r)*255),Uint8(sat(b.g)*255),Uint8(sat(b.b)*255),255};
        puff(r,scene->halo,v.base(),b.x,b.y,b.radius,c,b.gain*scale);
        puff(r,scene->halo,v.base(),b.x,b.y,b.radius*.26f,c,b.gain*.48f);
    };
    if (options.on(R2::Flashes)) for (const auto& f:scene->flashes) if (!f.otherOnly) glow(f.light,.34f+.34f*scene->night);
    if (options.on(R2::Bloom)) for (const auto& b:scene->fixtures) {
        auto wide=b;
        wide.radius=clearance(v,b.x,b.y,std::min(24.f,b.radius*.85f));
        wide.gain*=.22f;
        glow(wide,.33f);
    }
    if (!options.on(R2::Lens)) return;
    // Lens scatter is drawn after the structures. It does not illuminate
    // terrain, trigger another emitter or inherit the sprite alpha edge.
    for (const auto& light:scene->lenses) {
        const SDL_Color tint{Uint8(light.r*255),Uint8(light.g*255),Uint8(light.b*255),255};
        puff(r,scene->halo,v.base(),light.x,light.y,light.radius,tint,light.gain);
    }
}
// Particle positions are functions of simulation time. A stopped emitter
// retains only its last short tail, never a live simulation-side component.
void Relight::Scene::particles(SDL_Renderer* r,const View& v) {
    const auto& w=v.world;
    const auto base=v.base();
    const auto lo=v.toMap(ox,oy),hi=v.toMap(ox+v.mapW(),oy+v.mapH());
    const float windX=.44f+.23f*std::sin(seconds*.27f),windY=.15f*std::cos(seconds*.19f);
    const bool far=v.scale()<.85f;
    const int budget=far?160:512;
    auto particle=[&](float x,float y,float z,float size,SDL_Color color,float alpha,bool hot=false) {
        if (stats.particles>=budget || alpha<.005f || x+base.x<lo.x-size || x+base.x>hi.x+size ||
            y+base.y<lo.y-size || y+base.y>hi.y+size) return;
        for (const auto& s:sites) if (s.fade>.5f) {
            const int depth=s.at(int(std::floor(x)),int(std::floor(y)));
            if (depth<0) continue;
            const float separation=z+1-depth;
            if (separation<=0) return;
            if (!hot) alpha*=sat(separation/(1+.27f*size));
        }
        size=clearance(v,x,y,size);
        if (size<.5f) return;
        if (!hot) {
            float light=1-.56f*night;
            if (!projection.data.empty()) {
                const int k=projection.index(x,y,z);
                if (k>=0 && projection.data[k].z>z+1)
                    light*=1-.28f*sun.power*projection.data[k].opacity;
            }
            float red=color.r*light,green=color.g*light,blue=color.b*(light+.12f*night);
            auto scatter=[&](const Beam& b) {
                if (b.radius<=0) return;
                const float u=(square(x-b.x)+square(y-b.y)+square(z-b.z))/square(b.radius);
                if (u>=1) return;
                float f=81*sat(b.gain)*square(1-u);
                // An intervening workpiece screens in-scattered light.
                for (const auto& s:sites) {
                    const int depth=s.at(int(std::floor((x+b.x)*.5f)),int(std::floor((y+b.y)*.5f)));
                    if (depth>(z+b.z)*.5f+2) { f*=.18f; break; }
                }
                red+=f*b.r;green+=f*b.g;blue+=f*b.b;
            };
            if (v.lighting7.options.on(R2::Flashes)) for (const auto& flash:flashes) scatter(flash.light);
            for (const auto& beam:fixtures) scatter(beam);
            color.r=Uint8(std::min(red,255.f));color.g=Uint8(std::min(green,255.f));color.b=Uint8(std::min(blue,255.f));
        }
        puff(r,hot?halo:soft,base,x,y,size,color,alpha);
        ++stats.particles;
    };
    auto plume=[&](const Source& src,int stop) {
        const auto& p=src.fx;
        constexpr R2::Item kind[]{R2::Smoke,R2::Steam,R2::Damage,R2::Electric,R2::Sparks,R2::Dust,R2::Damage};
        if (p.type>=0 && p.type<7 && p.type!=4 && !v.lighting7.options.on(kind[p.type])) return;
        if (stats.particles>=budget || !w.visible(v.side,at(p.x,p.y))) return;
        const bool arc=p.type==4 || p.type==3;
        const bool dust=p.type==5;
        const float life=arc?6.f:dust?13.f:26.f;
        const int period=arc?1:dust?3:4;
        const int step=period*(far?2:1);
        const int last=std::min(stop,w.ticks);
        const bool measured=Relight::yardB && p.type==4 && src.owner &&
                            w.get(src.owner) && w.get(src.owner)->kind==hq && w.get(src.owner)->facing<=0 &&
                            w.get(src.owner)->hp*2>=w.get(src.owner)->def().hp;
        // The measured contact already has a lens and a material response.
        // Keep a small incandescent tip without adding a second broad flare.
        if (measured && last==w.ticks) {
            particle(p.x,p.y,p.z+2,2.2f,{152,217,255,255},.32f*p.gain,true);
        } else if (p.type==4 && last==w.ticks) {
            const float pulse=.77f+.23f*std::sin(seconds*78+float(src.seed%71));
            particle(p.x,p.y,p.z+2,9,{59,135,255,255},.66f*pulse*p.gain,true);
            particle(p.x,p.y,p.z+2,4,{174,226,255,255},p.gain,true);
            particle(p.x,p.y,p.z+2,1.9f,{255,253,237,255},p.gain,true);
        }
        if (p.type==4 && !v.lighting7.options.on(R2::Sparks)) return;
        for (int tick=last-last%step;tick>=src.born && w.ticks-tick<life;tick-=step) {
            const float age=w.ticks-tick+v.subTick,u=age/life;
            if (u>=1) continue;
            const unsigned hash=space::mix(src.seed^unsigned(tick)*101u);
            if (p.type==3 && hash%6) continue;
            const float drift=space::noise(hash)*2-1,spread=space::noise(hash+1)*2-1;
            const float speed=arc?2.7f:dust?.55f:1.f;
            const float dz=age*(speed*p.dz+(arc?1.4f*spread-.84f*age:dust?0:.19f*(1-u)));
            if (!arc && p.z+dz<0) continue;
            const float dx=age*(windX+speed*(p.dx+drift*(arc?1.25f:.46f)));
            const float dy=age*(windY+speed*(p.dy+spread*.53f))-space::lift*dz;
            if (arc) {
                // Reconstruct short incandescent trails analytically from
                // the launch tick, even at fractional speed or after a pause.
                const auto tint=u<.13f || p.type==3?SDL_Color{166,231,255,255}:
                    u<.44f?SDL_Color{255,210,102,255}:SDL_Color{255,114,36,255};
                for (int ray=0;ray<(far?1:3);++ray) {
                    const float angle=6.2831853f*space::noise(hash+5*ray);
                    const float launch=(p.type==4?5.9f:3.6f)*(.62f+.52f*space::noise(hash+5*ray+1));
                    const float vx=windX+speed*p.dx+launch*std::cos(angle);
                    const float vy=windY+speed*p.dy+.78801f*launch*std::sin(angle);
                    const float vz=speed*p.dz+2.2f*space::noise(hash+5*ray+2);
                    const float fall=std::sqrt(vz*vz+3.8f*p.z);
                    const float impact=(vz+fall)/1.9f;
                    const float rebound=v.lighting7.options.on(R2::Bounce)?.31f*fall:0.f;
                    if (age>=impact && age<impact+rebound/.95f) ++stats.bounces;
                    for (int trail=0;trail<(far?1:5);++trail) {
                        const float t=age-trail*.105f;
                        if (t<0) break;
                        const float after=std::max(0.f,t-impact);
                        const float distance=t-after*.57f;
                        const float sparkZ=after>0?after*(rebound-.95f*after):p.z+t*(vz-.95f*t);
                        if (sparkZ<0) continue;
                        const float tx=p.x+vx*distance,ty=p.y+vy*distance-space::lift*(sparkZ-p.z);
                        const int tileIndex=at(tx,ty);
                        if (after>0 && (!valid(tileIndex) || w.surface(tileIndex)=='~')) continue;
                        particle(tx,ty,sparkZ+1,far?2.3f:1.45f,after>0?SDL_Color{255,140,52,255}:tint,
                                 p.gain*sat(1.65f*(1-u))*(1-.18f*trail)*(after>0?.48f:1.f)*
                                 (measured?(.26f+.59f*sat(t*2)):1.f),true);
                    }
                }
                if (p.type==4 && !far) {
                    const float rise=age*(.74f+.16f*age),curl=std::sin(3*u+drift)*age*.38f;
                    particle(p.x+windX*age+curl,p.y-space::lift*rise,p.z+rise,
                             3+1.4f*age,{175,201,219,255},.3f*(1-u)*p.gain);
                }
            } else {
                const SDL_Color tint=dust?space::dustColor(v.biome):p.type==2?SDL_Color{65,61,58,255}:
                    p.type==1?SDL_Color{217,230,232,255}:SDL_Color{158,153,147,255};
                const float density=p.type==2?.87f:dust?.61f:.32f;
                const float curl=std::sin(4*u+drift*3),r0=4+u*13;
                const float alpha=density*p.gain*(1-u)*(.74f+.26f*spread);
                particle(p.x+dx+u*3*curl,p.y+dy,p.z+dz,r0,tint,alpha);
                if (!dust && !far) {
                    particle(p.x+dx-r0*.32f*curl,p.y+dy-r0*.24f,p.z+dz+2,r0*.71f,tint,.52f*alpha);
                    particle(p.x+dx+r0*.37f*spread,p.y+dy+r0*.18f,p.z+dz,r0*.53f,tint,.36f*alpha);
                }
            }
        }
    };
    // The built-in damage signal remains a fallback when no artist supplied
    // an outlet. Destruction sockets come from the ruin frame if installed.
    for (const auto& e:w.effects) {
        if (e.start>w.ticks || !w.visible(v.side,e.origin)) continue;
        const bool ruin=e.damage==destroyed;
        if (!ruin && e.damage!=wounded && e.damage!=salvaged) continue;
        if (portable(e.kind) || e.kind==wall) continue;
        const int pos=ruin?e.dest:e.origin;
        const auto d=footprint(e.kind,e.facing);
        const float x=col(pos)*32.f+16*d.w,y=row(pos)*32.f+16*d.h;
        if (!w.visible(v.side,pos)) continue;
        if (e.damage==salvaged) {
            for (int j=0;j<4;++j) {
                const float sx=j&1?1.f:-1.f,sy=j&2?1.f:-1.f;
                plume({{5,x+sx*12*d.w,y+sy*12*d.h,1,sx*.5f,sy*.5f,.7f,1.4f},0,e.start,unsigned(pos*4+j)},e.start+4);
            }
            continue;
        }
        if (!ruin && std::any_of(sources.begin(),sources.end(),[&](const Source& s){
            const auto* a=w.get(s.owner);
            return s.fx.type==2 && a && a->pos==pos;
        })) continue;
        if (ruin && std::any_of(sources.begin(),sources.end(),[&](const Source& s){
            return s.fx.type==6 && s.owner==pos;
        })) continue;
        plume({{2,x,y-10,28,0,0,1,1},0,e.start,unsigned(pos)},e.start+20);
    }
    for (const auto& s:sources) {
        if (stats.particles>=budget) break;
        if (s.fx.type==6) {
            auto smoke=s;smoke.fx.type=2;
            plume(smoke,s.born+20);
            continue;
        }
        plume(s,w.ticks);
    }
    // Freeze the final arc origin as a moving tool comes to rest. Keep at
    // most one terminal sample per nozzle, even across repeated pause draws.
    std::erase_if(cooling,[&](const Source& tail) {
        const auto* a=w.get(tail.owner);
        return !a || !a->alive() || a->born!=tail.born || w.ticks-tail.stop>26 ||
               !w.seen(v.side,*a) || !w.visible(v.side,at(tail.fx.x,tail.fx.y));
    });
    for (const auto& s:sources) if (s.fx.type!=6) {
        auto old=std::find_if(cooling.begin(),cooling.end(),[&](const Source& t){
            return t.seed==s.seed && t.owner==s.owner && t.fx.type==s.fx.type;
        });
        if (old==cooling.end()) {
            if (cooling.size()>=512) continue;
            cooling.push_back(s);
            old=cooling.end()-1;
        } else *old=s;
        old->stop=w.ticks;
    }
    for (const auto& t:cooling) if (t.stop<w.ticks) {
        if (t.fx.type==2 || t.fx.type==3) ++stats.damageTails;
        plume(t,t.stop);
    }
}
void Relight::sparks(SDL_Renderer* r,const View& v) const {
    if (!scene) return;
    const auto started=SDL_GetTicksNS();
    scene->particles(r,v);
    scene->stats.particleNS+=SDL_GetTicksNS()-started;
    if (options.guides) scene->guides(r,v);
    if (!options.on(R2::Hits)) return;
    for (const auto& f:scene->flashes) {
        if (f.age<0 || f.light.radius<4) continue;
        for (int i=0;i<7;++i) {
            const float angle=float(f.seed%73)+i*2.4f;
            const float d=(1+f.age)*(1.4f+.38f*(i%4));
            const float x=f.light.x+d*std::cos(angle),y=f.light.y+d*std::sin(angle)-f.age*(4-.48f*f.age);
            if (clearance(v,x,y,3.5f)<3.5f) continue;
            puff(r,scene->halo,v.base(),x,y,3.5f,{255,184,63,255},f.light.gain);
        }
    }
}
bool Relight::object(SDL_Renderer* r,const View& v,const Actor& a,float x,float y,bool preview,
                     const std::function<void()>& crossing) const {
    if (!scene) return false;
    // The placement ghost uses the same material and footprint as a placed
    // site, but cannot own a light, cast, door, particle or production state.
    const auto& w=v.world;
    const bool ruin=!a.alive(),powered=!ruin && !v.art.shortage[a.side];
    const int state=ruin?2:int(2*a.hp<a.def().hp);
    const int siteIndex=a.kind==generator?0:a.kind==hrc?1:a.kind==vts?2:-1;
    // A legacy factory has a different footprint/exit convention. Never
    // project it into a modern gate by interpreting -1 as north.
    const int facing=std::max(0,a.facing);
    const int view=state*4+facing;
    const bool supported=facing<4 && (!view || (specialists && YardSample::expanded()));
    const bool modern=yardB && (!preview || specialists) && a.kind==hq && supported;
    const bool special=specialists && siteIndex>=0 && supported && (a.facing>=0 || a.kind==generator);
    if (!modern && !special && !scene->bank.mounted[a.kind]) return false;
    const double age=std::max(0.,w.ticks-a.born+double(v.subTick));
    const GeneratorClock clock(age);
    const int sample=options.on(R2::Rotors)?int(std::fmod(age,25.)*4.8+2e-6)%120:0;
    LightArgs args{};
    controls(args,options,scene->daylight);
    const auto& skyNow=scene->daylight.air;
    args.sky[0]=square(skyNow.red/255);args.sky[1]=square(skyNow.green/255);args.sky[2]=square(skyNow.blue/255);
    // Diffuse skylight and reflected earth remain when direct sun reaches
    // zero. Use the same twilight curve as the ground and local lamps.
    if (!options.on(R2::Sky)) args.sky[0]=args.sky[1]=args.sky[2]=0;
    if (options.on(R2::NightFill)) {
        args.sky[0]+=.124f*skyNow.darkness;args.sky[1]+=.119f*skyNow.darkness;
        args.sky[2]+=.083f*skyNow.darkness;
    }
    const auto soil=space::dustColor(v.biome);
    args.bounce[0]=.46f*soil.r/255;args.bounce[1]=.46f*soil.g/255;args.bounce[2]=.46f*soil.b/255;
    if (!options.on(R2::GroundBounce)) args.bounce[0]=args.bounce[1]=args.bounce[2]=0;
    const Uint32 color=factionColor[w.banner[a.side]];
    for (int i=0;i<3;++i) args.team[i]=float((color>>(16-i*8))&255)/255;
    const float night=scene->night;
    const bool current=(special || modern) && integratedCircuits;
    auto& gate=args.gates;
    gate[0]=powered?1.f:0.f;
    gate[1]=powered?night:0;
    const float doorPulse=GeneratorClock::entrance(clock.cool);
    bool stalled=false;
    if (!ruin && a.kind!=hrc && a.kind!=vts) {
        gate[2]=night*GeneratorClock::beacon(clock.blink);
        if (powered && (a.kind!=generator || !state || special) && clock.cool<GeneratorClock::coolPulse)
            gate[3]=doorPulse;
    }
    std::string pose="idle";
    int paidFrame=-1,workPose=0;
    if (!ruin && a.kind==generator) pose="rotor-"+std::to_string(sample);
    if (!ruin && a.kind==hq) {
        const auto yc=YardClock::at(w,a,v.subTick);
        const bool work=a.yard.ready>=0 || (a.n && a.work<duration(a.queue[0])*100);
        pose=work?"work-"+std::to_string(yc.work*2+yc.half):"idle-"+std::to_string(sample%60);
        stalled=work && yc.stalled;
        if (work && !stalled) paidFrame=yc.work*2+yc.half;
        gate[4]=yc.welding()?1.f:0.f;
        if (modern) {
            workPose=work && options.on(R2::Work)?yc.work*2+yc.half:0;
            scene->sample.controls(age,powered,night,workPose,!work || yc.suppressArc(),args);
            if (yardC) {
                args.lod[3]=yardProbe.oldFilter?0.f:1.f;
                for (int i=0;i<5;++i) if (!(yardProbe.circuits & (1u<<i))) gate[i]=0;
            }
            if (scene->surveying) {
                scene->stats.beacon=gate[2];scene->stats.entrance=gate[3];
                scene->stats.rotor=sample%60;scene->stats.work=workPose;
            }
        }
        gate[7]=powered && work && !yc.stalled?1.f:0.f;
    }
    if (!ruin && factory(a.kind) && a.n)
        stalled=!a.enabled || !a.canPayTraining(w.team[a.side].credits);
    if (!ruin && a.kind==hrc) {
        const auto bc=BarracksClock::at(w,a,v.subTick);
        gate[5]=bc.reader();
        if (bc.frame>=0) {
            const bool dispatch=bc.frame>=bc.last,queued=bc.frame>=bc.queued;
            const int index=bc.frame-(queued?bc.queued:dispatch?bc.last:0);
            pose=std::string(queued?"queued-":dispatch?"dispatch-":"production-")+std::to_string(index*2+bc.half);
            gate[6]=powered?1.f:0.f;
            gate[7]=powered?bc.opening():0.f;
        }
    }
    if (!ruin && a.kind==vts) {
        pose="idle-"+std::to_string(sample%60);
        if (a.dispatch) {
            const double frameTime=a.dispatch-1+(a.exitBlocked()?0.:double(v.subTick));
            const int frameIndex=std::min(203,int(frameTime*4.8+2e-6));
            pose=std::string(a.n?"queued-":"dispatch-")+std::to_string(frameIndex);
        } else if (a.n) {
            const double paid=a.work+(stalled?0.:(v.art.shortage[a.side]?
                ((w.ticks&1)+double(v.subTick))*.5:v.subTick));
            const int index=int(paid*4.8+2e-6);
            pose=index<48?"startup-"+std::to_string(index):"production-"+std::to_string((index-48)%72);
        } else if (a.cancelTick>=0) {
            const int index=int((w.ticks-a.cancelTick+double(v.subTick))*4.8+2e-6);
            if (index<18) pose="cancel-"+std::to_string(index);
        }
        gate[7]=powered && (a.dispatch || (a.n && !stalled))?1.f:0.f;
    }
    // Use the actual queue clock and the lane chosen by the simulation.
    // Power and work gates never enter the saved world or the geometry cache.
    int mechanism=0,rotor=0;
    bool activeHeader=false;
    if (special && !ruin) {
        args.lod[3]=1;
        Counts ghostMetrics;
        auto& metrics=preview?ghostMetrics:scene->stats;
        rotor=a.kind==hrc?0:sample%60;
        if (a.kind==generator) {
            metrics.turbine=rotor;
            metrics.warning=gate[2];
            metrics.pilot=gate[3];
        } else if (a.kind==hrc) {
            const auto bc=BarracksClock::at(w,a,v.subTick);
            const bool release=bc.frame>=bc.last;
            const auto exits=apron(hrc,a.pos,a.facing);
            int lane=0;
            if (current && !release) lane=a.n?std::max(0,w.productionLane(a)):a.fadingLane;
            if (release) {
                if (a.recruit>=0) lane=std::max(0,w.dispatchLane(a));
                else {
                    // Reconstruct from simulation records on every draw.
                    // A camera cut, seek or fresh load has no render history.
                    const int born=w.ticks-(a.dispatch-a.openAt()-1);
                    int best=4;
                    for (const auto& effect:w.effects)
                        if (effect.damage==built && effect.side==a.side && effect.start==born &&
                            effect.kind<eagle && exits.contains(effect.origin)) {
                            lane=int(effect.origin==exits.cells[1]);best=0;break;
                        }
                    if (best) for (const auto& u:w.all) {
                        if (!u.alive() || u.kind>=eagle || u.born!=born || u.side!=a.side ||
                            (u.exitFrom>=0 && u.exitFrom!=a.pos)) continue;
                        for (int i=0;i<2;++i) {
                            const int d=std::abs(col(u.pos)-col(exits.cells[i]))+std::abs(row(u.pos)-row(exits.cells[i]));
                            if (d<best) {best=d;lane=i;}
                        }
                    }
                }
                mechanism=lane*126+((bc.frame-bc.last)%bc.dispatchFrames)*2+bc.half;
            }
            const int stage=bc.frame<0?0:2*bc.frame+bc.half;
            const float reader=release?.84f:bc.frame<0?.09f:.48f-.39f*std::cos((stage%72)*.08726646f);
            gate[5]=lane?.09f:reader;
            gate[8]=lane?reader:.09f;
            gate[6]=powered && bc.frame>=0 && (!lane || a.n)?1.f:0.f;
            gate[9]=powered && lane?1.f:0.f;
            if (current) {
                const float level=powered?float(a.roomLevel(w.ticks,v.subTick)):0.f;
                const float room=level*(.48f+.70f*night);
                // The paid exit stays lit while the next recruit starts work.
                const int next=a.n?std::max(0,w.productionLane(a)):lane;
                gate[6]=(!lane || (release && a.n && !next))?room:0.f;
                gate[9]=(lane || (release && a.n && next))?room:0.f;
                const float opening=release && powered?float(Actor::eased(mechanism%126,6)*
                    (1.-Actor::eased(mechanism%126-102,23))):0.f;
                gate[19]=lane?0.f:opening;
                gate[20]=lane?opening:0.f;
                gate[17]=powered?1.f-gate[19]:0.f;
                gate[18]=powered?1.f-gate[20]:0.f;
                gate[5]*=.92f-.405f*night;
                gate[8]*=.92f-.405f*night;
            }
            metrics.infantryDoor=mechanism;
            metrics.reader=reader;metrics.room=std::max(gate[6],gate[9]);
        } else {
            const bool release=a.dispatch!=0;
            if (release) {
                const double time=a.dispatch-1+(a.exitBlocked()?0.:double(v.subTick));
                mechanism=std::min(203,int(time*4.8+2e-6));
            }
            const int phase=std::int64_t(age*4.8+2e-6)%76;
            const auto pulse=[&](int t) {
                return powered?GeneratorClock::entrance((t%76)/2)*(.46f+.54f*night):0.f;
            };
            gate[8]=pulse(phase);gate[9]=pulse(phase+38);
            gate[10]=release?1.f:.22f;
            gate[12]=release?1.f:0.f;
            const double fraction=stalled?0.:v.art.shortage[a.side]?((w.ticks&1)+double(v.subTick))*.5:v.subTick;
            const int tick=int((a.work+fraction)*4.8+2e-6)%72;
            const float alternate=.5f-.5f*std::cos(tick*.08726646f);
            activeHeader=release || a.n;
            gate[11]=powered && !activeHeader?1.f:0.f;
            const float fade=release && !a.n?sat((204-mechanism)/22.f):1.f;
            gate[13]=powered && activeHeader?fade*(release?1.f:.15f+.85f*alternate):0.f;
            gate[14]=powered && activeHeader?fade*(release?1.f:1.f-.85f*alternate):0.f;
            if (current) {
                const float level=powered?float(a.roomLevel(w.ticks,v.subTick)):0.f;
                const float open=release?float(Actor::eased(mechanism,15)*(1.-Actor::eased(mechanism-183,20))):0.f;
                // Emergency supply belongs to the jamb and inset floor strip only.
                gate[10]=(release?1.f:a.n?.09f+.78f*alternate:.09f)*(.62f+.38f*night);
                gate[12]=open*(.66f+.86f*night);
                gate[15]=level*(.48f+.70f*night);
                gate[16]=powered?open:0.f;
                const float following=release && a.n?float(Actor::eased(mechanism-182,21)):0.f;
                const float both=release?1.f-following:0.f;
                gate[13]=level*std::lerp(.15f+.85f*alternate,1.f,both);
                gate[14]=level*std::lerp(1.f-.85f*alternate,1.f,both);
                gate[11]=powered && !activeHeader?1.f:0.f;
            }
            metrics.vehicleDoor=mechanism;metrics.factoryFan=rotor;
            metrics.roof=gate[15];metrics.jamb=gate[10];metrics.feet=gate[0];
            metrics.sill=gate[12];metrics.headerA=gate[13];metrics.headerB=gate[14];
        }
    }
    const float zoom=v.scale();
    // Software shades every source texel. For a 441 px wide yard at
    // 300% choose the 512 tier until the display needs more samples.
    // Explicit inspection tiers always show their full native resolution.
    const bool nativeCPU=(special || modern) && !gpu() && zoom*v.screen.density<=3.f;
    const int tier=options.tier?options.tier-1:zoom>=2.11f && !nativeCPU?2:zoom>=1.21f?1:0;
    const float blend=options.tier || !options.on(R2::Transition)?1.f:sat((zoom-(tier==2?2.11f:1.21f))/.28f);
    args.lod[1]=blend*blend*(3-2*blend);
    args.lod[2]=sat(.94f/std::max(.5f,zoom)-.23f);
    // The optional sample lives alongside the original bank. An absent
    // pose falls through to the complete shipping layers as one unit.
    // Read the selected pose in both survey and paint. Whole poses supply
    // height, contact, masks and sockets together. Preview stays complete.
    const auto assembly=!preview && !ruin && a.transition?
        scene->bank.assembly(a.kind,state,a.facing,tier,a.selling(),placement(w,a,v.subTick)):Materials::Frame{};
    const bool candidate=!assembly && yardStudy!=YardStudy::disabled && scene->study && !preview &&
                         a.kind==hq && !state && a.facing<=0 && scene->study->banks.contains(hq);
    auto studyFrame=candidate?scene->study->get(hq,0,pose,tier,0):Materials::Frame{};
    const bool study=modern || bool(studyFrame);
    // Only the original front carries measured response patches. All
    // other views light the current surface using their projected lamps.
    const bool hybrid=study && !view && yardStudy==YardStudy::hybrid;
    auto& bank=studyFrame?*scene->study:scene->bank;
    auto get=[&](const std::string& action,const std::string& part,int quality) {
        if (special) {
            const auto start=SDL_GetTicksNS();
            auto& banked=scene->stations[siteIndex];
            banked.site=siteIndex;banked.view=view;
            using Response=YardSample::Response;
            const bool solid=options.on(R2::Moving) && mode==LightMode::shadows && args.sun.power>0;
            auto image=banked.frame(quality,mechanism,rotor,activeHeader?Response::coldHeader:Response::realtime,
                                    solid,false,scene->collect);
            const auto elapsed=SDL_GetTicksNS()-start;
            auto& stats=scene->stats;
            stats.poseNS+=elapsed;
            stats.siteNS[siteIndex]+=elapsed;
            stats.siteRefresh[siteIndex]+=banked.last.updateNS;
            stats.siteBytes[siteIndex]=banked.last.cacheBytes;
            stats.projectNS+=banked.last.projectNS;
            stats.proxyNS+=banked.last.shadowNS;
            stats.rasterNS+=banked.last.rasterNS;
            stats.stampNS+=banked.last.stampNS;
            stats.updateNS+=banked.last.updateNS;
            return image;
        }
        if (modern) {
            const auto begin=SDL_GetTicksNS();
            using Response=YardSample::Response;
            auto response=hybrid?Response::nearest:Response::realtime;
            if (yardC && hybrid) {
                if (yardProbe.omitStalled && !gate[4]) response=Response::noWeld;
                else if (!yardProbe.nearest) response=Response::continuous;
            }
            const bool solid=options.on(R2::Moving) && yardC && !yardProbe.oldShadow && mode==LightMode::shadows && args.sun.power>0;
            scene->sample.view=view;
            auto rendered=scene->sample.frame(quality,workPose,sample%60,response,solid,false,scene->collect);
            scene->stats.poseNS+=SDL_GetTicksNS()-begin;
            const auto& timing=scene->sample.last;
            scene->stats.projectNS+=timing.projectNS;
            scene->stats.proxyNS+=timing.shadowNS;
            scene->stats.rasterNS+=timing.rasterNS;
            scene->stats.stampNS+=timing.stampNS;
            scene->stats.localNS+=timing.lightNS;
            scene->stats.updateNS+=timing.updateNS;
            scene->stats.stampBytes=timing.cacheBytes;
            return rendered;
        }
        auto layer=bank.get(a.kind,state,action,quality,a.facing,part);
        if (!study && !layer && action!="idle") layer=bank.get(a.kind,state,"idle",quality,a.facing,part);
        return layer;
    };
    std::vector<Materials::Frame> body,front;
    auto ready=scene->pending.find(a.id);
    if (!preview && !ruin && !scene->surveying && ready!=scene->pending.end()) {
        body=std::move(ready->second.body);front=std::move(ready->second.front);
        scene->pending.erase(ready);
    } else {
        auto frame=assembly?assembly:studyFrame?studyFrame:get(pose,"",tier);
        if (!frame) return false;
        // Hold all decoded layers until the pass finishes, even across LRU eviction.
        body.push_back(frame);
        const int size=64*a.def().w;
        const int loadedTier=frame->n==size?0:frame->n==size*2?1:tier;
        for (const auto& part:frame->parts) {
            std::string key=pose;
            if (part.clock && !ruin) {
                const auto sampleTime=std::int64_t(age*.08*part.fps+1e-6);
                key="frame-"+std::to_string((sampleTime+part.phase)%part.count);
            }
            auto layer=get(key,part.name,loadedTier);
            if (!layer || !layer->parts.empty() || layer->circuits!=frame->circuits ||
                layer->span!=frame->span || layer->maxZ!=frame->maxZ ||
                std::abs(layer->ax/layer->n-frame->ax/frame->n)>.00001f ||
                std::abs(layer->ay/layer->n-frame->ay/frame->n)>.00001f) return false;
            (part.front?front:body).push_back(std::move(layer));
        }
    }
    const auto& frame=body.front();
    // Preset 3 keeps the legacy broken-front rule. A named entrance can
    // keep the same pulse in the damaged rear view via its own mask.
    for (std::size_t i=0;i<frame->circuits.size() && !ruin;++i) {
        const auto& c=frame->circuits[i];
        if (!(c.mask&(1<<state)) || (!c.supply && !powered) || (c.supply==2 && powered)) continue;
        float gain=0;
        switch (c.trigger) {
        case 3: gain=doorPulse; break;
        case 8: gain=1; break;
        case 9: gain=night; break;
        case 10: gain=a.dispatch?1.f:0.f; break;
        case 11: gain=a.n && !stalled?1.f:0.f; break;
        case 12: gain=stalled?1.f:0.f; break;
        default: gain=gate[c.trigger]; break;
        }
        const auto t=(std::int64_t(age*4.8+2e-6)+c.phase)%c.period;
        gate[8+i]=gain*c.curve[std::size_t(t)*c.curve.size()/c.period];
    }
    if (!options.on(R2::Beacon)) gate[2]=0;
    if (!options.on(R2::Entrance)) gate[3]=0;
    if (!options.on(R2::Weld)) gate[4]=0;
    if (!options.on(R2::Task)) gate[0]=gate[1]=0;
    if (a.kind==hrc) {
        if (!options.on(R2::Reader)) gate[5]=gate[8]=0;
        if (!options.on(R2::Hall)) gate[6]=gate[9]=0;
        if (current && !options.on(R2::Task)) gate[17]=gate[18]=gate[19]=gate[20]=0;
    }
    if (a.kind==vts) {
        if (current && !options.on(R2::Factory)) gate[15]=gate[16]=0;
        if (!options.on(R2::Factory)) gate[8]=gate[9]=gate[11]=gate[13]=gate[14]=0;
        if (!options.on(R2::Sill)) gate[10]=gate[12]=0;
    }
    if (!options.on(R2::Lights)) std::fill_n(gate,32,0.f);
    // Reserved for first-bounce data. It is not a powered lamp.
    if (current && a.kind==hq) gate[31]=-1.f;
    const float cx=x+a.def().w*16+frame->shiftX,cy=y+a.def().h*16+frame->shiftY;
    if (scene->surveying) {
        const auto base=v.base();
        const float px=cx-base.x,py=cy-base.y;
        const float progress=placement(w,a,v.subTick);
        const float fade=assembly?1.f:progress;
        if (assembly) ++scene->stats.assemblyPoses;
        scene->indices[a.id]=scene->sites.size();
        auto& site=scene->sites.emplace_back();
        site.start(*frame,a.id,px,py,fade);
        if (!site.columns.empty()) ++scene->stats.casters;
        std::size_t cost=0;
        bool hasArc=false,litArc=false;
        unsigned which=0;
        enum class ArcSource { emitter, nozzle, light };
        auto emit=[&](SurfaceFrame::Emitter fx,ArcSource source=ArcSource::emitter) {
            fx.x+=px;fx.y+=py;
            const unsigned seed=space::mix(unsigned(a.id)*37+which++);
            if (fx.gain<=0 || !w.visible(v.side,at(fx.x,fx.y))) return;
            if (fx.type==4) {
                if (!gate[4]) return;
                hasArc=true;
                ++scene->stats.arcs;
                if (source==ArcSource::emitter) ++scene->stats.explicitArcs;
                if (source==ArcSource::nozzle) ++scene->stats.steered;
            }
            if (special && (fx.type==0 || fx.type==1)) {
                if (fx.type==0 && (!a.n || a.dispatch || !a.enabled)) return;
                ++scene->stats.exhaust;
            } else if (modern && fx.type==1) ++scene->stats.vents;
            else if ((fx.type==0 || fx.type==1) && (!powered || (a.kind!=generator && !gate[7]))) return;
            if ((fx.type==2 || fx.type==3) && !state) return;
            if (fx.type==3 && !powered && (modern || special)) return;
            if (fx.type==3) ++scene->stats.liveSparks;
            if (fx.type==2) fx.gain*=sat(1.5f-2.f*a.hp/a.def().hp);
            if (fx.type==5) {
                if (progress>=1) return;
                // The final deployment pulse can also signal frame removal.
                fx.gain*=progress<.22f?1.f:progress>.8f?1.35f:.28f;
            }
            if (fx.type==6) return; // resolved on the wreck, not on the live structure
            fx.gain*=fx.type==5?1.f:fade;
            scene->sources.push_back({fx,a.id,a.born,seed});
            if (options.on(R2::Electric) && fx.type==3 && space::mix(seed^unsigned(w.ticks)*101u)%6==0)
                scene->flashes.push_back({{fx.x,fx.y,fx.z,12,.26f,.62f,1,fx.gain*.63f},-1,a.id});
        };
        for (const auto* stack:{&body,&front}) for (const auto& layer:*stack) {
            site.add(*layer);
            // Register each real external source once in the survey, before
            // shading any receiver. Beacon and entry pulse stay on the owner.
            for (const auto& b:layer->sockets) {
                const float x0=px+b.x,y0=py+b.y;
                if (options.guides && w.visible(v.side,at(x0,y0))) scene->mounts.push_back({x0,y0});
                const float gain=b.gain*gate[b.group]*fade;
                if (gain<.005f || b.group==2 || b.group==3 || b.group==4) continue;
                const bool threshold=special && ((a.kind==hrc && (b.group==6 || b.group==9)) ||
                    (a.kind==vts && (b.group==10 || b.group==12)));
                if (!b.ground && !threshold) continue;
                const float radius=clearance(v,x0,y0,std::clamp(2.2f*b.radius+26.f,26.f,58.f));
                if (radius>2) scene->lamps.push_back({{x0,y0,b.z,radius,b.r,b.g,b.b,
                    std::min(1.45f,gain)*(.16f+.84f*night)},a.id});
            }
            if (!scene->pinned.contains(layer.get())) cost+=Materials::cost(layer);
            for (auto fx:layer->emitters) emit(fx);
        }
        if (modern && !hasArc) std::erase_if(scene->cooling,[&](const Scene::Source& src) {
            return src.owner==a.id && src.fx.type==4;
        });
        scene->stats.intervals+=int(site.moving.size());
        site.perimeter();
        if (!options.on(R2::Moving)) site.moving.clear();
        // An existing weld light can also locate the nozzle. Do not add
        // another light for it. An explicit moving emitter takes precedence.
        if (gate[4] && !special) {
            for (const auto* stack:{&body,&front}) for (const auto& layer:*stack)
                for (const auto& b:layer->sockets) if (!litArc && gate[b.group]>0 &&
                    (b.group==4 || (b.group>=8 && frame->circuits[b.group-8].trigger==4))) {
                    // Respect authored fade-out samples. A socket may be
                    // present throughout an animation with near-zero power.
                    const float energy=b.gain*gate[b.group];
                    if (energy<.005f) continue;
                    if (!hasArc) {
                        auto dir=layer->nozzle;
                        const bool directed=square(dir[0])+square(dir[1])+square(dir[2])>.5f;
                        if (!directed) dir={0,0,1};
                        emit({4,b.x,b.y,b.z,dir[0],dir[1],dir[2],std::sqrt(sat(energy/6.f))},
                             directed?ArcSource::nozzle:ArcSource::light);
                    }
                    // The owner receives its own authored light exactly once.
                    scene->flashes.push_back({{px+b.x,py+b.y,b.z,b.radius,b.r,b.g,b.b,
                                              b.gain*gate[b.group]*fade},-1,a.id,a.id});
                    litArc=true;
                }
            if (hasArc && !litArc) {
                for (const auto& src:scene->sources) if (src.owner==a.id && src.fx.type==4) {
                    const auto& p=src.fx;
                    scene->flashes.push_back({{p.x,p.y,p.z,17,.31f,.78f,1,p.gain},-1,a.id});
                    break;
                }
            }
        }
        if (progress<1 && !site.edge.empty()) {
            for (int i=0;i<4;++i) {
                const auto p=site.edge[site.edge.size()*i/4];
                emit({5,p.x-px,p.y-py,1,0,0,1,.75f});
            }
        }
        // Bound temporary strong references even on maximally zoomed maps.
        if (scene->held+cost<=Materials::budget) {
            for (const auto* stack:{&body,&front}) for (const auto& layer:*stack)
                scene->pinned.insert(layer.get());
            scene->held+=cost;
            scene->pending.emplace(a.id,Scene::Layers{std::move(body),std::move(front)});
        }
        return true;
    }
    if (!preview && !ruin && mapped(a.id) && mode==LightMode::shadows && args.sun.power>0)
        scene->projection.receive(scene->sites[scene->indices.at(a.id)],args,special || (modern && yardC && !yardProbe.oldShadow),
                                  options.on(R2::Self),options.on(R2::Receive));
    if (ruin && !preview) for (const auto& event:w.effects)
        if (event.damage==destroyed && event.kind==a.kind && event.dest==a.pos) {
            for (auto fx:frame->emitters) if (fx.type==6) {
                fx.x+=cx-v.base().x;fx.y+=cy-v.base().y;
                scene->sources.push_back({fx,a.pos,event.start,unsigned(a.pos)});
            }
            break;
        }
    if (study || special) {
        // Common exposure for both paths. Lift only the material skylight
        // at night. Leave direct lamps, the UI and terrain alone.
        const float exposure=1.f+.66f*night;
        for (int k=0;k<3;++k) args.sky[k]*=exposure;
    }
    // Raised roofs face the sky even when the lit side of the facade
    // turns away. Avoid losing the barracks and workshop in deep shade.
    if (special && options.on(R2::Sky)) {
        const float openSky=a.kind==hrc?1.38f:a.kind==vts?1.16f:1.05f;
        const float fill=options.on(R2::NightFill)?night*(a.kind==hrc?.29f:a.kind==vts?.38f:0.f):0.f;
        for (int c=0;c<3;++c) args.sky[c]*=openSky+fill*(c==2?.74f:1.f);
    }
    const float pixel=frame->span/frame->n;
    const SDL_FRect dest{cx-frame->ax*pixel,cy-frame->ay*pixel,frame->span,frame->span};
    args.layout[0]=float(frame->n);args.layout[1]=frame->span;args.layout[2]=frame->maxZ;
    int used=0;
    auto add=[&](const Beam& b,float response=0.f) {
        if (b.gain<=0 || b.radius<.1f || used>=34) return;
        args.micro[used/4][used%4]=response;
        auto& p=args.lamps[used];auto& q=args.radiance[used++];
        p[0]=b.x+v.base().x-dest.x;p[1]=b.y+v.base().y-dest.y+b.z*.61566f;
        p[2]=b.z;p[3]=1/square(b.radius);
        q[0]=b.r;q[1]=b.g;q[2]=b.b;q[3]=b.gain;
    };
    if (options.on(R2::Flashes)) for (const auto& flash:scene->flashes) {
        const auto& b=flash.light;
        if (used>=2) break;
        if (flash.otherOnly && (flash.otherOnly==a.id || preview)) continue;
        if (std::abs(cx-v.base().x-b.x)<b.radius+frame->span*.5f &&
            std::abs(cy-v.base().y-b.y)<b.radius+frame->span*.5f) add(b);
    }
    int neighborLimit=34;
    if (current) for (const auto* stack:{&body,&front}) for (const auto& layer:*stack)
        for (const auto& light:layer->sockets) if (light.gain*gate[light.group]>0) --neighborLimit;
    if (!preview && options.on(R2::Neighbours)) for (const auto& source:scene->lamps) {
        // Reserve capacity for the building's own active fixtures, including the rear windows.
        if (current && used>=neighborLimit) break;
        if (source.owner==a.id || used>=6) continue;
        auto light=source.beam;
        const float x0=cx-v.base().x,y0=cy-v.base().y;
        const float u=x0+std::clamp(light.x-x0,-a.def().w*16.f,a.def().w*16.f);
        const float t=y0+std::clamp(light.y-y0,-a.def().h*16.f,a.def().h*16.f);
        if (square(u-light.x)+square(t-light.y)>=square(light.radius) ||
            !scene->clear(v,source,u,t,a.id)) continue;
        light.gain*=1.13f;
        add(light,-.74f);
        ++scene->stats.neighbors;
    }
    const float materialOpacity=assembly?1.f:buildFade;
    const auto first=scene->fixtures.size();
    for (const auto* stack:{&body,&front}) for (const auto& layer:*stack)
    for (const auto& socket:layer->sockets) {
        const float gain=socket.gain*gate[socket.group];
        if (gain<=0) continue;
        Beam b{cx-v.base().x+socket.x,cy-v.base().y+socket.y,socket.z,socket.radius,
               socket.r,socket.g,socket.b,gain};
        b.radius=clearance(v,b.x,b.y,b.radius);
        const int code=special || socket.group<8?socket.group:frame->circuits[socket.group-8].trigger;
        const bool dorm=special && a.kind==hrc && (code==6 || code==9);
        const bool header=(special && a.kind==vts && (code==11 || code==13 || code==14)) ||
                          (current && a.kind==hrc && code>=17 && code<=20);
        const bool pilot=current && a.kind==vts && (code==8 || code==9);
        const bool sill=special && a.kind==vts && code==12;
        // Near-field bounce is evaluated on the owner's surface only. Keep
        // the spill radius, fog clipping and the actual supply gates intact.
        // Door lights already have an emitting surface. Give nearby
        // receivers a short diffuse bounce instead of another lens.
        const float response=pilot?.58f:dorm?-.40f:header?-.29f:sill?-.24f:
                             code==2?.58f:code==3?.66f:code==4?.28f:0.f;
        const bool authored=code==2 || code==3 || code==4;
        if (!preview && (study || special) && (code==2 || code==4) && b.radius>0) {
            // Recheck the actual outer radius, including the last texel.
            auto lens=b;
            lens.radius=clearance(v,b.x,b.y,code==2?13.f:18.f);
            lens.gain=(code==2?.40f:modern?.11f:.23f)*sat(gain)*materialOpacity;
            if ((modern || special) && yardC) {
                const float coverage=sat(lens.radius/(code==2?13.f:18.f));
                lens.gain*=coverage*coverage*(3.f-2.f*coverage);
                if (yardProbe.omitLens) lens.gain=0;
            }
            if (lens.radius>=.5f && lens.gain>.004f) scene->lenses.push_back(lens);
        }
        // Cold entrance lamps are material-only. Never put them in the
        // lens or ground lists. The hybrid bank stores the three isolated
        // owner responses in emission slots 2/3/4, before film mapping.
        if (pilot || dorm || header || sill || (special && code==1 && (a.kind==hrc || a.kind==vts))) {
            auto local=b;
            local.radius=clearance(v,b.x,b.y,socket.radius*(1.f+night*(header?1.7f:.46f)));
            local.gain*=1.f+night*(dorm?.24f:header?.36f:.5f);
            if (options.on(R2::Local)) add(local,response);
        } else if (options.on(R2::Local) && (!hybrid || !authored)) add(b,study && code==4?(modern?.58f:.84f):response);
        // Entrance light belongs to the material, not to the surrounding lawn.
        if (!preview && socket.ground && socket.group!=3 &&
            (special || socket.group<8 || frame->circuits[socket.group-8].trigger!=3) && b.radius>0) {
            b.radius*=.72f;b.gain=std::min(1.f,gain)*materialOpacity;
            scene->fixtures.push_back(b);
        }
    }
    // Preserve the hit cue on structures that no longer pass through Art::draw.
    if (!preview && a.id==v.struck && SDL_GetTicks()<v.struckUntil)
        args.sky[3]=.36f;
    if (study && !hybrid && !modern) {
        // Suppress only after socket, neighbour and particle evaluation.
        gate[2]=gate[3]=gate[4]=0;
    }
    const float opacity=preview?.55f:materialOpacity;
    bool drew=false;
    auto paint=[&](const Materials::Frame& layer) {
        args.layout[0]=float(layer->n);
        Materials::Frame lower;
        if (!assembly && tier && blend<1 && layer->n<=1024) {
            std::string partName,action=pose;
            const auto pos=layer->name.find("/parts/");
            if (pos!=std::string::npos) {
                const auto end=layer->name.find('/',pos+7);
                partName=layer->name.substr(pos+7,end-pos-7);
                for (const auto& p:frame->parts) if (p.name==partName && p.clock && !ruin) {
                    const auto step=std::int64_t(age*.08*p.fps+1e-6);
                    action="frame-"+std::to_string((step+p.phase)%p.count);
                }
            }
            lower=get(action,partName,tier-1);
            // Padding follows each tier's sampling lattice. A lower-resolution
            // fan can be wider than the native window. Bound total allocation,
            // not either individual dimension.
            if (lower && (lower->n>=layer->n ||
                2*std::max(lower->rect.w,layer->rect.w)*(lower->rect.h+layer->rect.h)>5*layer->rect.w*layer->rect.h ||
                lower->span!=layer->span || lower->maxZ!=layer->maxZ ||
                lower->circuits!=layer->circuits || std::abs(lower->ax/lower->n-layer->ax/layer->n)>.00001f ||
                std::abs(lower->ay/lower->n-layer->ay/layer->n)>.00001f)) lower.reset();
            if (lower) ++scene->stats.blends;
        }
        auto setWindow=[](float* out,SDL_Rect box) {
            out[0]=float(box.x);out[1]=float(box.y);out[2]=float(box.w);out[3]=float(box.h);
        };
        setWindow(args.crop,layer->rect);
        setWindow(args.coarse,lower?lower->rect:SDL_Rect{});
        args.lod[0]=lower?float(lower->n):0.f;
        const bool bound=scene->pipeline->bind(r,args);
        bool ok=false;
        try {
            if (bound && !layer->image) {
                const auto started=SDL_GetTicksNS();
                if (!layer->prepare(r,true)) { SDL_SetGPURenderState(r,nullptr); return false; }
                scene->stats.uploadNS+=SDL_GetTicksNS()-started;
            }
            const auto before=layer->pairBytes;
            const bool keep=!bound && !preview && !ruin && !lower && layer->recycledShell &&
                !layer->image && layer->n<=512 && layer->rect.w==layer->n && layer->rect.h==layer->n &&
                !SDL_getenv("WI_R3_REFERENCE_CPU");
            ok=layer->draw(r,dest,args,bound,opacity,lower.get(),keep?scene->history(a.id):nullptr);
            if (lower && !modern && !special) bank.accountPair(layer,before);
        }
        catch (const std::runtime_error&) { ++scene->bank.errors; }
        catch (...) { if (bound) SDL_SetGPURenderState(r,nullptr); throw; }
        if (bound) SDL_SetGPURenderState(r,nullptr);
        if (ok && !preview) v.art.nightMasks.push_back({layer->silhouette,layer->window(dest),opacity});
        return ok;
    };
    for (const auto& layer:body) {
        if (!paint(layer)) {
            if (modern || special) throw std::runtime_error("R1 study: material rendering failed");
            if (!drew) scene->fixtures.resize(first);
            return drew;
        }
        drew=true;
    }
    if (!preview && !ruin && a.facing>=0 && !frame->thresholds.empty())
        scene->doors.push_back({a.pos,a.facing,a.side,a.born,frame->thresholds,special});
    if (crossing) crossing();
    for (const auto& layer:front) if (!paint(layer)) ++scene->bank.errors;
    if (preview) {
        scene->fixtures.resize(first);
        if (drew && (special || modern)) {
            scene->stats.previewKind=a.kind;
            scene->stats.previewFacing=facing;
        }
        return drew;
    }
    if (!ruin) scene->painted.insert(a.id);
    if (special || modern) {
        scene->stats.viewMask[siteIndex+1]|=1<<view;
        const int px=a.def().w*64;
        scene->stats.tierMask[siteIndex+1]|=frame->n==px?1:frame->n==px*2?2:frame->n==px*4?4:8;
    }
    if (special) ++scene->stats.station[siteIndex];
    if (study) {
        ++scene->stats.studyYards;
        scene->stats.studyHalos=int(scene->lenses.size());
    }
    // Spend at most one warm-frame slot on a predictable future layer.
    // Keep texture creation on the render thread. Never drive game time,
    // stall a visible frame waiting for a worker or prefetch loose PNGs.
    if (!assembly && !study && !special && !ruin && !scene->bank.decodes && !scene->stats.prefetched &&
        scene->bank.banks.contains(a.kind)) {
        for (const auto& part:frame->parts) {
            std::string next;
            if (part.clock) {
                const auto t=std::int64_t(age*.08*part.fps+1e-6);
                next="frame-"+std::to_string((t+1+part.phase)%part.count);
            } else if (paidFrame>=0 && paidFrame<719)
                next="work-"+std::to_string(paidFrame+1);
            else continue;
            auto warm=scene->bank.get(a.kind,state,next,tier,a.facing,part.name);
            if (warm && scene->bank.decodes) {
                try {
                    const auto started=SDL_GetTicksNS();
                    if (warm->prepare(r,gpu())) ++scene->stats.prefetched;
                    scene->stats.uploadNS+=SDL_GetTicksNS()-started;
                }
                catch (const std::runtime_error&) { ++scene->bank.errors; }
                break;
            }
        }
    }
    return true;
}
}

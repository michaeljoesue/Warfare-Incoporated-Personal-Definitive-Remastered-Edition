#include "basin_view.hpp"
#include "canvas.hpp"
#include <algorithm>
#include <cmath>

namespace wi::basin::ui {
Atmosphere sky(double phase) {
    // Each half-day is one continuous curve. Dawn and dusk cross the
    // midpoint with the same slope instead of pausing at independent keys.
    constexpr Atmosphere noon{},midnight{51,70,108,2,4,12,1};
    const double sinceNoon=std::fmod(phase+3.,4.);
    const float t=float(std::min(sinceNoon,4.-sinceNoon)*.5);
    const float dark=t*t*(3-2*t);
    const float twilight=4*dark*(1-dark);
    const bool evening=sinceNoon<2;
    // A subtle rose morning and a warmer copper evening. The tint fades
    // to zero at both endpoints, leaving daylight and moonlight untouched.
    auto mix=[=](float day,float night,float morning,float sunset) {
        return day+(night-day)*dark+twilight*(evening?sunset:morning);
    };
    return {mix(noon.red,midnight.red,13,40),mix(noon.green,midnight.green,-3,-12),
            mix(noon.blue,midnight.blue,0,-24),mix(noon.hazeR,midnight.hazeR,3,5),
            mix(noon.hazeG,midnight.hazeG,-.5f,-1),mix(noon.hazeB,midnight.hazeB,-2,-3),dark};
}
float intensity(const Actor& a,bool shortage,double ticks) {
    if (!a.ready() || a.kind==wall || (a.kind==replicator && !a.enabled)) return 0;
    // The R11 damaged artwork already has a different set of working lamps.
    if (a.kind==generator || a.kind==hq) return shortage?0.f:1.f;
    const double phase=ticks+a.id*3.17;
    float gain=1;
    if (2*a.hp<a.def().hp) gain=std::fmod(phase,31.)<2.5?.18f:.68f+.11f*float(std::sin(phase*1.37));
    if (shortage && !portable(a.kind)) gain*=std::fmod(ticks,25.)<4?.08f:.35f;
    return gain;
}
namespace {
using wi::ui::require;
using Pixel=SDL_Color;
constexpr int step=4,spanPx=width*tile/step;
using Texture=std::shared_ptr<SDL_Texture>;
struct Tint { float r,g,b; };
constexpr Tint amber{255,157,59},ice{57,194,245},signal{255,42,12},lamp{255,230,150};
constexpr Tint workLight{244,205,152};
Uint8 byte(float x) { return Uint8(std::min(x,255.f)+.0f); }
Texture surface(SDL_Renderer* r,SDL_BlendMode blend) {
    Texture t(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,spanPx,spanPx),SDL_DestroyTexture);
    require(bool(t));
    require(SDL_SetTextureBlendMode(t.get(),blend));
    require(SDL_SetTextureScaleMode(t.get(),SDL_SCALEMODE_LINEAR));
    return t;
}
}
// A pair of small world-aligned light maps. A diffuse pass preserves detail
// on the ground, and an additive pass handles lamps and flashes. Work is
// bounded by the viewport and by each light's local rectangle.
struct Lighting::Buffer {
    Texture diffuse,emission,screenLayer;
    std::vector<Pixel> base,add;
    int x0=0,y0=0,w=0,h=0;
    explicit Buffer(SDL_Renderer* r):diffuse(surface(r,SDL_BLENDMODE_MOD)),emission(surface(r,SDL_BLENDMODE_ADD)) {}
    void start(const View& v,Atmosphere s) {
        const auto from=v.toMap(ox,oy),to=v.toMap(ox+v.mapW(),oy+v.mapH()),b=v.base();
        x0=std::max(0,int((from.x-b.x)/step)-1);
        y0=std::max(0,int((from.y-b.y)/step)-1);
        w=std::min(spanPx,int((to.x-b.x)/step)+2)-x0;
        h=std::min(spanPx,int((to.y-b.y)/step)+2)-y0;
        base.assign(w*h,Pixel{byte(s.red),byte(s.green),byte(s.blue),255});
        add.assign(w*h,Pixel{byte(s.hazeR),byte(s.hazeG),byte(s.hazeB),255});
    }
    void glow(float x,float y,float radius,Tint color,float gain,float dx=0,float dy=0) {
        if (gain<=.001f) return;
        x=x/step-x0-.5f; y=y/step-y0-.5f; radius/=step;
        const int left=std::max(0,int(x-radius)),right=std::min(w-1,int(x+radius));
        const int top=std::max(0,int(y-radius)),bottom=std::min(h-1,int(y+radius));
        if (right<left || bottom<top) return;
        const float scale=1/(radius*radius);
        const bool beam=dx!=0 || dy!=0;
        for (int j=top;j<=bottom;++j) for (int i=left;i<=right;++i) {
            const float u=i-x,v=j-y;
            float falloff=1-(u*u+v*v)*scale;
            if (falloff<=0) continue;
            if (beam) {
                const float along=u*dx+v*dy,across=u*dy-v*dx;
                if (along<=0) continue;
                const float spread=1.5f+along*.43f;
                falloff*=std::max(0.f,1-across*across/(spread*spread));
            }
            const float f=falloff*falloff*gain;
            auto& p=base[j*w+i]; auto& q=add[j*w+i];
            p.r=byte(p.r+f*color.r); p.g=byte(p.g+f*color.g); p.b=byte(p.b+f*color.b);
            q.r=byte(q.r+f*color.r*.34f); q.g=byte(q.g+f*color.g*.34f); q.b=byte(q.b+f*color.b*.34f);
        }
    }
    // Fade the world tint inside the Generator. The moving yard uses its
    // full-resolution silhouette in finish() instead of this coarse grid.
    void authored(const GeneratorArt& art,int state,float x,float y,float night) {
        constexpr int radius=10;
        const int x1=int(x/step)-x0,y1=int(y/step)-y0;
        for (int j=std::max(0,y1-radius);j<std::min(h,y1+radius+1);++j)
            for (int i=std::max(0,x1-radius);i<std::min(w,x1+radius+1);++i) {
                // Bilinear filtering spreads a lit texel beyond its centre.
                // Keep the exemption inside opaque artwork, including rubble.
                const float u=(i+x0+.5f)*step-x,v=(j+y0+.5f)*step-y;
                float f=art.coverage(state,u,v);
                constexpr float inset=step*.625f;
                if (f>0) for (float dx:{-inset,inset}) for (float dy:{-inset,inset})
                    f=std::min(f,art.coverage(state,u+dx,v+dy));
                f*=night;
                auto& p=base[j*w+i]; auto& q=add[j*w+i];
                p.r=byte(p.r+(255-p.r)*f); p.g=byte(p.g+(255-p.g)*f); p.b=byte(p.b+(255-p.b)*f);
                q.r=byte(q.r*(1-.85f*f)); q.g=byte(q.g*(1-.85f*f)); q.b=byte(q.b*(1-.85f*f));
            }
    }
    void fixtures(const View& v,float night) {
        const auto& world=v.world;
        const double ticks=double(world.ticks)+v.subTick;
        const float lamps=lampLevel(night);
        const bool custom=v.showArt && v.art.sharp && v.art.reactor.ready();
        const bool yard=v.showArt && v.art.yard.ready();
        if (custom) for (const auto& e:world.effects)
            if (e.damage==destroyed && e.kind==generator && e.start<=ticks && world.visible(v.side,e.dest))
                authored(v.art.reactor,2,col(e.dest)*32.f+32,row(e.dest)*32.f+32,night);
        for (const auto& a:world.all) {
            if (!a.ready() || a.kind<eagle || a.kind==wall || (a.kind==bullpup && a.service) ||
                !world.seen(v.side,a)) continue;
            const auto p=a.place(v.subTick);
            const float x=float(p.x)+(a.def().w-1)*16,y=float(p.y)+(a.def().h-1)*16;
            const float f=lamps*intensity(a,v.art.shortage[a.side],ticks);
            if (portable(a.kind)) {
                const int delta=(a.dir-a.oldDir+12)%8-4;
                const double face=a.next>=0 && a.motion.elapsed<4?
                    a.oldDir+delta*(a.motion.elapsed+v.subTick)/4.:a.dir;
                const float dx=float(std::sin(face*.7853981634)),dy=-float(std::cos(face*.7853981634));
                glow(x+dx*7,y+dy*7,65,lamp,f*.43f,dx,dy);
                for (int s:{-5,5}) glow(x+dx*10+dy*s,y+dy*10-dx*s,7,lamp,f*.64f);
            } else if (tower(a.kind) || a.kind==command) {
                const float pulse=.55f+.4f*float(std::cos(ticks*.502655));
                glow(x,y-12,15,signal,f*pulse);
                if (a.kind==command) glow(x,y+22,56,amber,f*.53f);
            } else if (a.kind==hq && yard) {
                const auto& art=v.art.yard;
                const auto clock=YardClock::at(world,a,v.subTick);
                const auto& t=art.lights(clock);
                // Only the ground-facing fixtures light the apron. The two
                // high walkway lights end on the wall, inside the sprite.
                const auto& fixed=art.lamps();
                auto pool=[&](SDL_FPoint p,float radius,Tint tint,float gain) {
                    glow(x+p.x,y+p.y,radius,tint,f*gain);
                };
                pool(fixed[YardLamp::foot].ground,20,amber,.52f);
                pool(fixed[YardLamp::gate].ground,24,workLight,.34f);
                pool(fixed[YardLamp::stores].ground,15,{190,215,228},.17f);
                pool(fixed[YardLamp::flood].ground,32,workLight,.45f);
                pool(t.crane.ground,21,{199,222,235},.24f);
                // The short service lamp reaches the threshold only.
                pool(fixed[YardLamp::service].lens,18,workLight,.38f);
                glow(x+t.beacon.x,y+t.beacon.y,12,signal,art.beacon(clock,night)*.48f);
                // Only the spill uses gain. The arc is baked into the weld planes.
                glow(x+t.weld.x,y+t.weld.y,19,ice,night*t.arc*.58f);
            } else if (a.kind==generator) {
                if (custom) {
                    const int state=int(2*a.hp<a.def().hp);
                    const GeneratorClock clock(ticks-a.born);
                    const auto& art=v.art.reactor;
                    // Overlapping work lights cover the 2x2 pad. Let their
                    // spill fade out less than a tile beyond its edge.
                    glow(x,y,58,workLight,f*.39f);
                    for (const auto& point:art.lamps(state)) {
                        const float px=x+point.x,py=y+point.y,level=point.emission[clock.rotor];
                        if (point.tint==GeneratorLamp::signal)
                            glow(px,py,point.radius,signal,art.beacon(clock,night)*.48f*level);
                        // Recessed lamps light the sprite, never the terrain.
                        else if (point.tint==GeneratorLamp::amber)
                            glow(px,py,std::min(54.f,point.radius*1.18f+2.f),amber,f*.64f*level);
                    }
                    authored(art,state,x,y,night);
                } else {
                    glow(x,y-12,53,workLight,f*.36f);
                    glow(x,y+25,39,amber,f*.41f);
                }
            } else if (a.kind==replicator || a.kind==radar) {
                glow(x,y-6,a.kind==radar?54.f:87.f,ice,f*.56f);
            } else {
                glow(x,y+22,62,amber,f*.47f);
                for (float s:{-1.f,1.f}) glow(x+s*a.def().w*10,y+16,19,lamp,f*.73f);
            }
        }
        for (const auto& e:world.effects) {
            if (ticks<e.start || e.damage>forced) continue;
            const float age=float(ticks-e.due);
            if (e.damage!=destroyed && world.visible(v.side,e.origin) && ticks-e.start<3) {
                const float dx=float(col(e.dest)-col(e.origin)),dy=float(row(e.dest)-row(e.origin));
                const float len=std::max(.01f,std::hypot(dx,dy));
                glow(col(e.origin)*32+16+dx/len*13,row(e.origin)*32+13+dy/len*13,31,amber,
                     night*float(1-(ticks-e.start)/3));
            }
            if (age<0 || age>=9 || !world.visible(v.side,e.dest)) continue;
            const bool ruin=e.damage==destroyed;
            const int w0=ruin?spec[e.kind].w:1,h0=ruin?spec[e.kind].h:1;
            glow(col(e.dest)*32.f+16*w0,row(e.dest)*32.f+16*h0,ruin?75.f:37.f,amber,night*(1-age/9)*(ruin?1.5f:.9f));
        }
    }
    void mask(const View& v,Atmosphere s) {
        if (!v.world.fog) return;
        // Filter back to ambient on both sides of the boundary. A white
        // multiplier here would restore daylight on the visible fringe.
        const Pixel ambient{byte(s.red),byte(s.green),byte(s.blue),255};
        const Pixel haze{byte(s.hazeR),byte(s.hazeG),byte(s.hazeB),255};
        const int stride=tile/step;
        for (int j=std::max(0,(y0-1)/stride);j<=std::min(height-1,(y0+h)/stride);++j)
            for (int i=std::max(0,(x0-1)/stride);i<=std::min(width-1,(x0+w)/stride);++i) {
                const int p=cell(i,j);
                if (v.world.visible(v.side,p)) continue;
                for (int y=std::max(0,j*stride-y0-1);y<std::min(h,(j+1)*stride-y0+1);++y)
                    for (int x=std::max(0,i*stride-x0-1);x<std::min(w,(i+1)*stride-x0+1);++x) {
                        base[y*w+x]=ambient; add[y*w+x]=haze;
                    }
            }
    }
    void finish(SDL_Renderer* r,const View& v,Atmosphere s) {
        const auto origin=v.base();
        const SDL_Rect rect{0,0,w,h};
        const SDL_FRect clip{0,0,float(w),float(h)},dst{origin.x+x0*step,origin.y+y0*step,float(w*step),float(h*step)};
        const auto& masks=v.art.yardMasks;
        if (!masks.empty()) {
            int widthPx=0,heightPx=0;
            require(SDL_GetRenderOutputSize(r,&widthPx,&heightPx));
            if (!screenLayer || screenLayer->w!=widthPx || screenLayer->h!=heightPx) {
                screenLayer.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_TARGET,
                                                    widthPx,heightPx),SDL_DestroyTexture);
                require(bool(screenLayer));
                require(SDL_SetTextureScaleMode(screenLayer.get(),SDL_SCALEMODE_NEAREST));
            }
        }
        // The night sprite already contains moonlight. Mask the two world
        // light maps AFTER upsampling, using the exact sprite alpha, scale
        // and placement. A shrunken 4px grid mask used to darken the outer
        // metal twice. Expanding that mask would brighten the ground instead.
        auto layer=[&](const Texture& t,const auto& pixels,SDL_BlendMode mode) {
            require(SDL_UpdateTexture(t.get(),&rect,pixels.data(),4*w));
            require(SDL_SetTextureBlendMode(t.get(),masks.empty()?mode:SDL_BLENDMODE_NONE));
            if (masks.empty()) {
                require(SDL_RenderTexture(r,t.get(),&clip,&dst));
                return;
            }
            const bool mod=mode==SDL_BLENDMODE_MOD;
            const Uint8 neutral=mod?255:0;
            auto* target=SDL_GetRenderTarget(r);
            require(SDL_SetRenderTarget(r,screenLayer.get()));
            require(SDL_SetRenderLogicalPresentation(r,int(v.screen.w),int(v.screen.h),SDL_LOGICAL_PRESENTATION_STRETCH));
            require(SDL_SetRenderScale(r,v.scale(),v.scale()));
            require(SDL_SetRenderDrawColor(r,neutral,neutral,neutral,255));
            require(SDL_RenderClear(r));
            require(SDL_RenderTexture(r,t.get(),&clip,&dst));
            // Retain the rose/copper twilight tint relative to the neutral
            // transition between noon and midnight, without a second night.
            const auto moon=sky(3);
            auto tint=[&](float now,float end) {
                const float shift=now-(255+(end-255)*s.darkness);
                return byte(mod?std::clamp(255+shift,0.f,255.f):std::max(0.f,shift*.34f));
            };
            for (const auto& mask:masks) {
                require(SDL_SetTextureColorMod(mask.texture.get(),tint(s.red,moon.red),
                        tint(s.green,moon.green),tint(s.blue,moon.blue)));
                require(SDL_RenderTexture(r,mask.texture.get(),nullptr,&mask.bounds));
            }
            require(SDL_SetRenderTarget(r,target));
            require(SDL_SetTextureBlendMode(screenLayer.get(),mode));
            require(SDL_RenderTexture(r,screenLayer.get(),nullptr,nullptr));
        };
        layer(diffuse,base,SDL_BLENDMODE_MOD); layer(emission,add,SDL_BLENDMODE_ADD);
    }
};
void Lighting::paint(SDL_Renderer* r,const View& v,Atmosphere s) {
    if (s.darkness<=0) return;
    if (!buffer) buffer=std::make_shared<Buffer>(r);
    buffer->start(v,s);
    buffer->fixtures(v,s.darkness);
    buffer->mask(v,s);
    buffer->finish(r,v,s);
}
}

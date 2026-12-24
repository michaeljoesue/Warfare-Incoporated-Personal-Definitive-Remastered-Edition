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
    if (!a.ready() || a.kind==wall) return 0;
    // The damaged Generator artwork already has a different set of working lamps.
    if (a.kind==generator || a.kind==hq || a.kind==hrc) return shortage?0.f:1.f;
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
// One smooth optical profile for all lenses, independent of map resolution.
// Keep a narrow bright core and let the slope reach zero at the rim.
Texture lensProfile(SDL_Renderer* r) {
    constexpr int size=64;
    std::array<Pixel,size*size> pixels{};
    for (int j=0;j<size;++j) for (int i=0;i<size;++i) {
        const float x=(2*i+1.f)/size-1,y=(2*j+1.f)/size-1,d=x*x+y*y;
        const float rim=std::max(0.f,1-d);
        const auto value=byte(255*rim*rim/(1+3*d));
        pixels[j*size+i]={value,value,value,255};
    }
    Texture t(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,size,size),SDL_DestroyTexture);
    require(t && SDL_UpdateTexture(t.get(),nullptr,pixels.data(),4*size));
    require(SDL_SetTextureBlendMode(t.get(),SDL_BLENDMODE_ADD));
    require(SDL_SetTextureScaleMode(t.get(),SDL_SCALEMODE_LINEAR));
    return t;
}
}
// A pair of small world-aligned light maps. A diffuse pass preserves detail
// on the ground, and an additive pass handles lamps and flashes. Work is
// bounded by the viewport and by each light's local rectangle.
struct Lighting::Buffer {
    struct Halo { SDL_FRect bounds; Pixel color; };
    Texture diffuse,emission,screenLayer,lens;
    std::vector<Halo> halos;
    std::vector<Pixel> base,add;
    int x0=0,y0=0,w=0,h=0;
    explicit Buffer(SDL_Renderer* r):diffuse(surface(r,SDL_BLENDMODE_MOD)),emission(surface(r,SDL_BLENDMODE_ADD)) {}
    void start(const View& v,Atmosphere s) {
        halos.clear();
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
    void halo(const View& v,float x,float y,float radius,Tint tint,float gain) {
        if (gain<=.001f || x+radius<x0*step || y+radius<y0*step ||
            x-radius>(x0+w)*step || y-radius>(y0+h)*step) return;
        // A lens inside fog cannot reveal its position. Near a visibility
        // boundary let its rim fade out before reaching the first unseen tile.
        const float reach=radius;
        if (v.world.fog) {
            for (int j=int((y-reach)/tile);j<=int((y+reach)/tile);++j)
                for (int i=int((x-reach)/tile);i<=int((x+reach)/tile);++i) {
                    if (i<0 || j<0 || i>=width || j>=height || v.world.visible(v.side,cell(i,j))) continue;
                    const float dx=x-std::clamp(x,float(i*tile),float((i+1)*tile));
                    const float dy=y-std::clamp(y,float(j*tile),float((j+1)*tile));
                    radius=std::min(radius,std::sqrt(dx*dx+dy*dy));
                }
            if (radius<1) return;
            gain*=radius/reach;
        }
        const auto origin=v.base();
        halos.push_back({{origin.x+x-radius,origin.y+y-radius,2*radius,2*radius},
                         {byte(tint.r*gain),byte(tint.g*gain),byte(tint.b*gain),255}});
    }
    void fixtures(const View& v,float night) {
        const auto& world=v.world;
        const double ticks=double(world.ticks)+v.subTick;
        const float lamps=lampLevel(night);
        const bool custom=v.showArt && v.art.reactor.ready();
        const bool yard=v.showArt && v.art.yard.ready();
        for (const auto& a:world.all) {
            if (!a.ready() || a.kind<eagle || a.kind==wall || (a.kind==bullpup && a.service) ||
                !world.seen(v.side,a) || v.lighting7.painted(a.id)) continue;
            const auto p=a.place(v.subTick);
            const float x=float(p.x)+(a.def().w-1)*16,y=float(p.y)+(a.def().h-1)*16;
            const float opacity=portable(a.kind)?1.f:placement(world,a,v.subTick);
            const float f=lamps*intensity(a,v.art.shortage[a.side],ticks)*opacity;
            if (portable(a.kind)) {
                const int delta=(a.dir-a.oldDir+12)%8-4;
                const double face=a.next>=0 && a.motion.elapsed<4?
                    a.oldDir+delta*(a.motion.elapsed+v.subTick)/4.:a.dir;
                const float dx=float(std::sin(face*.7853981634)),dy=-float(std::cos(face*.7853981634));
                glow(x+dx*7,y+dy*7,65,lamp,f*.43f,dx,dy);
                for (int s:{-5,5}) glow(x+dx*10+dy*s,y+dy*10-dx*s,7,lamp,f*.64f);
            } else if (tower(a.kind)) {
                const float pulse=.55f+.4f*float(std::cos(ticks*.502655));
                glow(x,y-12,15,signal,f*pulse);
            } else if (a.kind==hrc) {
                const auto clock=BarracksClock::at(world,a,v.subTick);
                if (v.showArt && v.art.barracks.ready()) {
                    // The battery readers survive an outage. The frame itself
                    // supplies their phase, including stalls and door handoff.
                    const int state=int(2*a.hp<a.def().hp);
                    for (const auto& point:v.art.barracks.lamps(state,clock,!v.art.shortage[a.side])) {
                        const auto c=point.color;
                        halo(v,x+point.x,y+point.y,point.radius,{float(c.r),float(c.g),float(c.b)},lamps*opacity);
                        // Only the low bench lamp reaches the walkway. The
                        // tower windows scatter light around their own frames.
                        if (point.byBench) glow(x+point.x-3,y+point.y+5,14,amber,f*.14f);
                    }
                    // Aim the two low lamps down the ramps, like the Generator
                    // foot lamps. Only the near shutter opens. Its blue interior
                    // takes over as the warm light on the shutter lifts away.
                    glow(x+7,y+38,17,workLight,f*(.19f-.10f*clock.opening()));
                    glow(x+37,y+15,17,workLight,f*.19f);
                } else {
                    halo(v,x-13,y+25,7,ice,lamps*opacity*clock.reader()*.24f);
                    halo(v,x+2,y+9,14,amber,f*.22f);
                    glow(x+2,y+36,17,workLight,f*(.19f-.10f*clock.opening()));
                    if (clock.frame>=0) for (int i=0;i<4;++i)
                        halo(v,x-31,y-32+i*18,12,ice,f*.19f);
                }
            } else if (a.kind==hq && !yard) {
                const auto clock=YardClock::at(world,a,v.subTick);
                constexpr float pulse[]{.16f,1,1,.93f,.52f,.1f};
                if (clock.cool<GeneratorClock::coolPulse) for (int sign:{-1,1})
                    halo(v,x+sign*10,y+52,6,ice,f*pulse[clock.cool]*.22f);
            } else if (a.kind==hq && yard) {
                const auto& art=v.art.yard;
                const auto clock=YardClock::at(world,a,v.subTick);
                const auto& t=art.lights(clock);
                // Only the ground-facing fixtures light the apron. The two
                // high walkway lights end on the wall, inside the sprite.
                const auto& fixed=art.lamps();
                auto pool=[&](const YardLamp& light,float radius,Tint tint,float gain) {
                    const auto spot=light.ground;
                    glow(x+spot.x,y+spot.y,radius,tint,f*gain*.55f);
                    halo(v,x+light.lens.x,y+light.lens.y,std::min(14.f,radius*.68f),tint,f*gain*.48f);
                };
                pool(fixed[YardLamp::foot],20,amber,.52f);
                pool(fixed[YardLamp::gate],24,workLight,.34f);
                pool(fixed[YardLamp::stores],15,{190,215,228},.17f);
                pool(fixed[YardLamp::flood],32,workLight,.45f);
                pool(t.crane,21,{199,222,235},.24f);
                // The short service lamp reaches the threshold only.
                const auto door=fixed[YardLamp::service].lens;
                pool({door,door},18,workLight,.38f);
                halo(v,x+t.beacon.x,y+t.beacon.y,13,signal,opacity*art.beacon(clock,night)*.34f);
                // The welding arc has an independent supply.
                glow(x+t.weld.x,y+t.weld.y,19,ice,opacity*night*t.arc*.25f);
                halo(v,x+t.weld.x,y+t.weld.y,15,ice,opacity*night*t.arc*.29f);
            } else if (a.kind==generator) {
                if (custom) {
                    const int state=int(2*a.hp<a.def().hp);
                    const GeneratorClock clock(ticks-a.born);
                    const auto& art=v.art.reactor;
                    for (const auto& point:art.lamps(state)) {
                        const float px=x+point.x,py=y+point.y,level=point.emission[clock.rotor];
                        if (point.tint==GeneratorLamp::signal)
                            halo(v,px,py,point.radius,signal,opacity*art.beacon(clock,night)*.34f*level);
                        // Only the two low sconces reach the ground. Aim each
                        // pool just ahead of its lens, away from the doorway.
                        else if (point.foot) {
                            glow(px+std::copysign(1.5f,point.x),py+6,point.radius,amber,f*.16f*level);
                            halo(v,px,py,point.radius,amber,f*.30f*level);
                        }
                    }
                } else {
                    glow(x,y-12,53,workLight,f*.36f);
                    glow(x,y+25,39,amber,f*.41f);
                }
            } else {
                glow(x,y+22,62,amber,f*.47f);
                for (float s:{-1.f,1.f}) glow(x+s*a.def().w*10,y+16,19,lamp,f*.73f);
            }
        }
        if (v.lighting7.active()) return; // The same combat lights work at noon and at night.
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
            const int w0=ruin?footprint(e.kind,e.facing).w:1,h0=ruin?footprint(e.kind,e.facing).h:1;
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
    void finish(SDL_Renderer* r,const View& v,Atmosphere s,const std::function<void()>& foreground) {
        const auto origin=v.base();
        const SDL_Rect rect{0,0,w,h};
        const SDL_FRect clip{0,0,float(w),float(h)},dst{origin.x+x0*step,origin.y+y0*step,float(w*step),float(h*step)};
        const auto& masks=v.art.nightMasks;
        if (!masks.empty() || foreground) {
            int widthPx=0,heightPx=0;
            require(SDL_GetRenderOutputSize(r,&widthPx,&heightPx));
            if (!screenLayer || screenLayer->w!=widthPx || screenLayer->h!=heightPx) {
                screenLayer.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_TARGET,
                                                    widthPx,heightPx),SDL_DestroyTexture);
                require(bool(screenLayer));
                require(SDL_SetTextureScaleMode(screenLayer.get(),SDL_SCALEMODE_NEAREST));
            }
        }
        auto* target=SDL_GetRenderTarget(r);
        auto beginLayer=[&](Uint8 rgb,Uint8 alpha) {
            require(SDL_SetRenderTarget(r,screenLayer.get()));
            require(SDL_SetRenderLogicalPresentation(r,int(v.screen.w),int(v.screen.h),SDL_LOGICAL_PRESENTATION_STRETCH));
            require(SDL_SetRenderScale(r,v.scale(),v.scale()));
            require(SDL_SetRenderDrawColor(r,rgb,rgb,rgb,alpha));
            require(SDL_RenderClear(r));
        };
        auto composite=[&](SDL_BlendMode mode) {
            require(SDL_SetRenderTarget(r,target));
            require(SDL_SetTextureBlendMode(screenLayer.get(),mode));
            require(SDL_RenderTexture(r,screenLayer.get(),nullptr,nullptr));
        };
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
            beginLayer(neutral,255);
            require(SDL_RenderTexture(r,t.get(),&clip,&dst));
            // Retain the rose/copper twilight tint relative to the neutral
            // transition between noon and midnight, without a second night.
            const auto moon=sky(3);
            auto tint=[&](float now,float end) {
                const float shift=now-(255+(end-255)*s.darkness);
                return byte(mod?std::clamp(255+shift,0.f,255.f):std::max(0.f,shift*.34f));
            };
            for (const auto& mask:masks) {
                if (!mask.texture) {
                    require(SDL_SetRenderDrawColor(r,neutral,neutral,neutral,255));
                    require(SDL_RenderFillRect(r,&mask.bounds));
                    continue;
                }
                require(SDL_SetTextureAlphaModFloat(mask.texture.get(),mask.opacity));
                if (mask.shaded) require(SDL_SetTextureColorMod(mask.texture.get(),neutral,neutral,neutral));
                else require(SDL_SetTextureColorMod(mask.texture.get(),tint(s.red,moon.red),
                        tint(s.green,moon.green),tint(s.blue,moon.blue)));
                require(SDL_RenderTexture(r,mask.texture.get(),nullptr,&mask.bounds));
            }
            composite(mode);
        };
        layer(diffuse,base,SDL_BLENDMODE_MOD); layer(emission,add,SDL_BLENDMODE_ADD);
        // Lens scatter crosses the building silhouette. Smoke and other
        // foreground effects still cover it, as does the final shroud.
        if (!halos.empty() && !lens) lens=lensProfile(r);
        for (const auto& light:halos) {
            require(SDL_SetTextureColorMod(lens.get(),light.color.r,light.color.g,light.color.b));
            require(SDL_RenderTexture(r,lens.get(),nullptr,&light.bounds));
        }
        if (foreground) {
            // Reuse the full-resolution target. Blending onto transparent
            // black produces premultiplied colour, including overlapping
            // puffs. The unmasked diffuse field lights each puff exactly
            // once. Ground glow stays behind it. MOD preserves coverage.
            beginLayer(0,0);
            foreground();
            require(SDL_SetTextureBlendMode(diffuse.get(),SDL_BLENDMODE_MOD));
            require(SDL_RenderTexture(r,diffuse.get(),&clip,&dst));
            composite(SDL_BLENDMODE_BLEND_PREMULTIPLIED);
        }
    }
};
void Lighting::paint(SDL_Renderer* r,const View& v,Atmosphere s,const std::function<void()>& foreground) {
    if (s.darkness<=0) {
        if (foreground) foreground();
        return;
    }
    if (!buffer) buffer=std::make_shared<Buffer>(r);
    buffer->start(v,s);
    buffer->fixtures(v,s.darkness);
    buffer->mask(v,s);
    buffer->finish(r,v,s,foreground);
}
}

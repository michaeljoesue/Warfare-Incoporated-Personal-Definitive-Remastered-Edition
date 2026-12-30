#include "basin_view.hpp"
#include "canvas.hpp"
#include "software_field.hpp"
#include "relight.hpp"
#include <algorithm>
#include <cmath>

namespace wi::basin::ui {
namespace {
struct DayKey {
    std::array<float,3> direction,tint,ambient,haze;
    float intensity,exposure,desaturation;
};
// World +Y faces the camera. Directions stay in world space when a building
// turns. Tint is linear incident light, ambient/haze use the SDL byte scale.
constexpr DayKey keys[]{
    {{-.911f,.064f,.394f},{1.24f,.78f,.49f},{164,159,172},{4,2,4},.69f,.044f,.045f},
    {{-.629f,.143f,.890f},{1.08f,1,.92f},{255,255,255},{0,0,0},.92f,0,0},
    {{ .944f,.102f,.346f},{1.34f,.63f,.32f},{180,156,153},{6,1,3},.73f,.036f,-.012f},
    {{-.696f,.183f,.657f},{.47f,.67f,1},{51,70,108},{2,4,12},0,.12f,.18f}
};
Sun ray(float x,float y,float z,float power) {
    const float k=1/std::sqrt(x*x+y*y+z*z);
    return {x*k,y*k,z*k,power};
}
}
DayLighting daylightAt(double phase,const RenderOptions& options,bool snow) {
    return daylightAt(phase,options,snow,Relight::sunPath);
}
DayLighting daylightAt(double phase,const RenderOptions& options,bool snow,SunPath path) {
    const double cycle=phase-4*std::floor(phase/4);
    const float offset=float(cycle>=3?cycle-5:cycle-1);
    const bool evening=offset>0;
    const float distance=std::abs(offset);
    const float dark=lampLevel(distance*.5f),night=lampLevel(dark);
    const auto& day=keys[1];
    auto edge=keys[evening?2:0];
    // The north-up field uses the terrain directions, not the isolated
    // turntable light. Source +Y is north, renderer +Y is south.
    if (path==SunPath::northUp) {
        edge.direction=evening?std::array<float,3>{-.925f,.085f,.372f}
                              :std::array<float,3>{ .919f,.065f,.389f};
    }
    const auto& midnight=keys[3];
    // Retain the accepted lamp clock. A quadratic through the two endpoints
    // and the twilight sample has a nonzero slope through dawn and sunset.
    auto blend=[=](float a,float b,float c) {
        return a+(c-a)*dark+4*dark*(1-dark)*(b-.5f*(a+c));
    };
    auto air=[&](int k) { return blend(day.ambient[k],edge.ambient[k],midnight.ambient[k]); };
    auto haze=[&](int k) { return blend(day.haze[k],edge.haze[k],midnight.haze[k]); };
    DayLighting d{};
    d.air={air(0),air(1),air(2),haze(0),haze(1),haze(2),dark};
    // Interpolate the angle along the sky, not the chord between vectors.
    // The low sun keeps descending while it fades. Reset the direction only
    // when the disc is entirely dark, before the next morning.
    const float t=std::min(distance,1.f),u=lampLevel(t);
    const auto bearing=[](const DayKey& key) {return std::atan2(key.direction[0],key.direction[2]);};
    const float sign=bearing(edge)>bearing(day)?1.f:-1.f;
    const float edgeRate=sign>0?1.15f:.68f;
    const float twilight=std::clamp((distance-1)*2.5f,0.f,1.f);
    const float horizon=1-lampLevel(twilight);
    const float hidden=lampLevel(std::clamp((distance-1.4f)/.6f,0.f,1.f));
    const float angle=(std::lerp(bearing(day),bearing(edge),u)+
        sign*t*(1-t)*(.84f*(1-t)-edgeRate*t)+
        sign*.4f*edgeRate*twilight*(1-.5f*twilight))*(1-hidden);
    const auto lateral=[](const DayKey& key) {
        const auto& v=key.direction;
        return v[1]/std::sqrt(v[0]*v[0]+v[2]*v[2]);
    };
    const float y=std::lerp(lateral(day),lateral(edge),u)*(1-hidden);
    const float strength=horizon*std::lerp(day.intensity,edge.intensity,u);
    const bool direct=options.on(RenderOptions::Sunlight);
    d.sun=ray(std::sin(angle),y,std::cos(angle),direct?strength:0.f);
    // The final field pass already applies sky colour to both backends.
    // Replace lost horizontal irradiance under grazing light, without
    // compensating the player for switching off the directional light.
    const float overhead=std::clamp(d.sun.z*strength/.75f,0.f,1.f);
    d.terrainSky=.83f-.36f*overhead+.055f*u*horizon;
    const auto& m=midnight.direction;
    const float rise=lampLevel(std::clamp((distance-1.f)*1.4f,0.f,1.f));
    d.moon=ray(m[0],m[1],m[2],direct?.086f*rise:0.f);
    d.lunar=midnight.tint;
    for (int i=0;i<3;++i) d.direct[i]=std::lerp(day.tint[i],edge.tint[i],u*(1-hidden));
    if (options.on(RenderOptions::Grade)) {
        d.air.red+=13*night;d.air.green+=10*night;d.air.blue+=3*night;
        // Snow already has a cool diffuse base. At night soften the
        // second blue tint, preserving luminance and both twilight keys.
        if (snow) {
            auto neutral=[rise](float& r,float& g,float& b) {
                const float y=.2126f*r+.7152f*g+.0722f*b;
                for (auto p:{&r,&g,&b}) *p=std::lerp(*p,y,.55f*rise);
            };
            neutral(d.air.red,d.air.green,d.air.blue);
            neutral(d.air.hazeR,d.air.hazeG,d.air.hazeB);
        }
        d.exposure=std::lerp(day.exposure,edge.exposure,u)*(1-rise)+midnight.exposure*rise;
        d.desaturation=std::lerp(day.desaturation,edge.desaturation,u)*(1-rise)+midnight.desaturation*rise;
    }
    return d;
}
Atmosphere sky(double phase) {
    RenderOptions raw;
    raw.toggle(RenderOptions::Grade);
    return daylightAt(phase,raw).air;
}
Sun solarDirection(double phase) { return daylightAt(phase,{}).sun; }
namespace {
using wi::ui::require;
Uint8 byte(float x) { return Uint8(std::clamp(x,0.f,255.f)); }
}
// Ambient light for the map and sprites without a material shader. Local
// sources, moving lights, shadows and particles belong exclusively to Relight.
struct Lighting::Buffer {
    std::shared_ptr<SDL_Texture> screenLayer;
    void finish(SDL_Renderer* r,const View& v,Atmosphere s,const std::function<void()>& foreground,SDL_Rect crossing) {
        const auto& masks=v.art.nightMasks;
        {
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
        auto beginLayer=[&](SDL_Color color) {
            require(SDL_SetRenderTarget(r,screenLayer.get()));
            require(SDL_SetRenderLogicalPresentation(r,int(v.screen.w),int(v.screen.h),SDL_LOGICAL_PRESENTATION_STRETCH));
            require(SDL_SetRenderScale(r,v.scale(),v.scale()));
            require(SDL_SetRenderDrawColor(r,color.r,color.g,color.b,color.a));
            require(SDL_RenderClear(r));
        };
        auto composite=[&](SDL_BlendMode mode) {
            require(SDL_SetRenderTarget(r,target));
            require(SDL_SetTextureBlendMode(screenLayer.get(),mode));
            require(SDL_RenderTexture(r,screenLayer.get(),nullptr,nullptr));
        };
        const SDL_Color skyColor{byte(s.red),byte(s.green),byte(s.blue),255};
        auto layer=[&](SDL_Color color,SDL_BlendMode mode) {
            beginLayer(color);
            // Exclude already shaded material exactly once, including its
            // antialiased edge and placement opacity at the current zoom.
            const Uint8 neutral=mode==SDL_BLENDMODE_MOD?255:0;
            for (const auto& mask:masks) {
                if (!mask.texture) {
                    require(SDL_SetRenderDrawColor(r,neutral,neutral,neutral,255));
                    require(SDL_RenderFillRect(r,&mask.bounds));
                    continue;
                }
                require(SDL_SetTextureAlphaModFloat(mask.texture.get(),mask.opacity));
                require(SDL_SetTextureColorMod(mask.texture.get(),neutral,neutral,neutral));
                require(SDL_RenderTexture(r,mask.texture.get(),nullptr,&mask.bounds));
            }
            composite(mode);
        };
        const SDL_Color haze{byte(s.hazeR),byte(s.hazeG),byte(s.hazeB),255};
        SoftwareField field;
        if (SDL_getenv("WI_MASK_PASS") || !field.acquire(r) || !field.sky(masks,skyColor,haze)) {
            layer(skyColor,SDL_BLENDMODE_MOD);
            layer(haze,SDL_BLENDMODE_ADD);
        }
        if (foreground) {
            beginLayer({0,0,0,0});
            foreground();
            require(SDL_SetTextureColorMod(screenLayer.get(),skyColor.r,skyColor.g,skyColor.b));
            require(SDL_SetRenderTarget(r,target));
            SDL_Rect original{},visible{};
            if (crossing.w && !SDL_getenv("WI_MASK_PASS") && SDL_RenderClipEnabled(r) &&
                SDL_GetRenderClipRect(r,&original) && SDL_GetRectIntersection(&original,&crossing,&visible)) {
                require(SDL_SetRenderClipRect(r,&visible));
                composite(SDL_BLENDMODE_BLEND_PREMULTIPLIED);
                require(SDL_SetRenderClipRect(r,&original));
            } else composite(SDL_BLENDMODE_BLEND_PREMULTIPLIED);
            require(SDL_SetTextureColorMod(screenLayer.get(),255,255,255));
        }
    }
};
void Lighting::paint(SDL_Renderer* r,const View& v,Atmosphere s,const std::function<void()>& foreground,SDL_Rect crossing) {
    if (s.darkness<=0) {
        if (foreground) foreground();
        return;
    }
    // With no material cutouts or foreground, each layer is a constant.
    // Submit the same multiply and add inside the map clip, avoiding two
    // full-screen target switches and two intermediate texture samples.
    if (v.art.nightMasks.empty() && !foreground && !SDL_getenv("WI_MASK_PASS") &&
        (v.lighting7.gpu() || !SDL_strcmp(SDL_GetRendererName(r),"software"))) {
        SoftwareField sw;
        if (!v.lighting7.gpu() && sw.acquire(r) &&
            sw.sky(v.art.nightMasks,{byte(s.red),byte(s.green),byte(s.blue),255},
                                    {byte(s.hazeR),byte(s.hazeG),byte(s.hazeB),255})) return;
        SDL_BlendMode previous{};
        Uint8 red,green,blue,alpha;
        require(SDL_GetRenderDrawBlendMode(r,&previous));
        require(SDL_GetRenderDrawColor(r,&red,&green,&blue,&alpha));
        require(SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_MOD));
        require(SDL_SetRenderDrawColor(r,byte(s.red),byte(s.green),byte(s.blue),255));
        require(SDL_RenderFillRect(r,nullptr));
        require(SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_ADD));
        require(SDL_SetRenderDrawColor(r,byte(s.hazeR),byte(s.hazeG),byte(s.hazeB),255));
        require(SDL_RenderFillRect(r,nullptr));
        require(SDL_SetRenderDrawColor(r,red,green,blue,alpha));
        require(SDL_SetRenderDrawBlendMode(r,previous));
        return;
    }
    if (!buffer) buffer=std::make_shared<Buffer>();
    buffer->finish(r,v,s,foreground,crossing);
}
}

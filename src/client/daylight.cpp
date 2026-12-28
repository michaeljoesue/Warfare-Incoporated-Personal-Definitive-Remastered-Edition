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
Atmosphere atmosphere(double phase,const R2& options) {
    auto result=sky(phase);
    if (options.on(R2::Grade)) {
        const float t=lampLevel(result.darkness);
        result.red+=13*t;result.green+=10*t;result.blue+=3*t;
    }
    return result;
}
namespace {
using wi::ui::require;
Uint8 byte(float x) { return Uint8(std::clamp(x,0.f,255.f)); }
}
// Ambient light for the map and sprites without a material shader. Local
// sources, moving lights, shadows and particles belong exclusively to Relight.
struct Lighting::Buffer {
    std::shared_ptr<SDL_Texture> screenLayer;
    void finish(SDL_Renderer* r,const View& v,Atmosphere s,const std::function<void()>& foreground) {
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
        layer(skyColor,SDL_BLENDMODE_MOD);
        layer({byte(s.hazeR),byte(s.hazeG),byte(s.hazeB),255},SDL_BLENDMODE_ADD);
        if (foreground) {
            beginLayer({0,0,0,0});
            foreground();
            require(SDL_SetTextureColorMod(screenLayer.get(),skyColor.r,skyColor.g,skyColor.b));
            composite(SDL_BLENDMODE_BLEND_PREMULTIPLIED);
            require(SDL_SetTextureColorMod(screenLayer.get(),255,255,255));
        }
    }
};
void Lighting::paint(SDL_Renderer* r,const View& v,Atmosphere s,const std::function<void()>& foreground) {
    if (s.darkness<=0) {
        if (foreground) foreground();
        return;
    }
    // With no material cutouts or foreground, each layer is a constant.
    // Submit the same multiply and add inside the map clip, avoiding two
    // full-screen target switches and two intermediate texture samples.
    if (v.art.nightMasks.empty() && !foreground && v.lighting7.gpu() && !SDL_getenv("WI_MASK_PASS")) {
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
    buffer->finish(r,v,s,foreground);
}
}

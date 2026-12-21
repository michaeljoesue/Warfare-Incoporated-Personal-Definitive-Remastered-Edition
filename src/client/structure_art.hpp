#pragma once
#include "wi/basin.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <memory>
#include <vector>

namespace wi::basin::ui::material {
using Pixel=SDL_Color;
using Image=std::vector<Pixel>;
using Texture=std::shared_ptr<SDL_Texture>;
Uint8 channel(float value);
Pixel paint(Pixel p,Uint8 mask,int side);
Texture texture(SDL_Renderer*,const Image&,int size);
Texture silhouette(SDL_Renderer*,const Image&,int size);

// Include the window's logical presentation in the projected sprite size.
// Both building packs keep at least 4/3 source texels per pixel at a switch.
inline int tier(SDL_Renderer* r,float extent,int smallest) {
    float zoom=1;
    SDL_GetRenderScale(r,&zoom,nullptr);
    int w=0,h=0;
    SDL_FRect view{};
    SDL_RendererLogicalPresentation mode{};
    if (SDL_GetRenderLogicalPresentation(r,&w,&h,&mode) && w>0 &&
        SDL_GetRenderLogicalPresentationRect(r,&view) && view.w>0) zoom*=view.w/w;
    return extent*zoom<=smallest*.75f?2:extent*zoom<=smallest*1.5f?1:0;
}

struct Radiance {
    float r=0,g=0,b=0;
    float level() const { return (r+2*g+b)*.25f; }
    Radiance operator+(Radiance v) const { return {r+v.r,g+v.g,b+v.b}; }
    Radiance operator*(float v) const { return {r*v,g*v,b*v}; }
};
// The Generator's 512 px mask spans 74 world pixels. Preserve the light
// energy and the 4.625 px falloff when sampling a different structure or tier.
inline constexpr Radiance entranceTint{3,25,34};
inline float entranceGain(float lamps) { return .18f+.82f*lamps; }
template<class Mask> std::vector<float> entranceGlow(int size,int grid,float span,Mask mask) {
    std::vector<float> glow(grid*grid);
    const float pitch=(span/size)*(512.f/74);
    const int radius=std::max(1,int(std::round(grid*4.625f/span)));
    for (int p=0;p<size*size;++p) {
        const Uint8 m=mask(p);
        if (!m) continue;
        const float energy=m/255.f*pitch*pitch;
        const int x=p%size*grid/size,y=p/size*grid/size;
        for (int j=std::max(0,y-radius);j<=std::min(grid-1,y+radius);++j)
            for (int i=std::max(0,x-radius);i<=std::min(grid-1,x+radius);++i) {
                const float f=std::max(0.f,1.f-float((i-x)*(i-x)+(j-y)*(j-y))/(radius*radius));
                glow[j*grid+i]+=energy*f*f*f;
            }
    }
    for (auto& value:glow) value=value/(value+3.f);
    return glow;
}
// The artist's Power plane includes beam direction, shadows and moving
// occluders. Use it at full resolution for direct light. A short filtered
// copy supplies only the softer coloured light reflected by nearby surfaces.
template<int sizePx,int block=8> struct Reflections {
    static constexpr int side=sizePx/block;
    static_assert(sizePx%block==0 && side>=2);
    using Grid=std::array<Radiance,side*side>;
    Grid field{},temp{};
    static void spread(const Grid& input,Grid& output) {
        // Separable triangular kernel. Transpose each pass so both are
        // contiguous reads. The filter radius is eight blocks of the material.
        for (int y=0;y<side;++y) for (int x=0;x<side;++x) {
            Radiance total;
            for (int k=std::max(-8,-x);k<=std::min(8,side-1-x);++k)
                total=total+input[side*y+x+k]*float(9-std::abs(k));
            output[side*x+y]=total*(1.f/81);
        }
    }
    template<class Source> void build(Source source) {
        for (int y=0;y<side;++y) for (int x=0;x<side;++x) {
            int r=0,g=0,b=0;
            for (int j=0;j<block;++j) for (int k=0;k<block;++k) {
                const int i=(block*y+j)*sizePx+block*x+k;
                const Pixel light=source(i);
                r+=light.a*light.r; g+=light.a*light.g; b+=light.a*light.b;
            }
            constexpr float scale=1.f/(255*block*block);
            field[side*y+x]={r*scale,g*scale,b*scale};
        }
        spread(field,temp);
        spread(temp,field);
    }
    Radiance sample(int i,int resolution=sizePx) const {
        const float stride=float(resolution)/side;
        const float u=std::clamp((float(i%resolution)+.5f)/stride-.5f,0.f,float(side-1));
        const float v=std::clamp((float(i/resolution)+.5f)/stride-.5f,0.f,float(side-1));
        const int x=std::min(int(u),side-2),y=std::min(int(v),side-2);
        auto row=[&](int j) {
            const int k=j*side+x;
            return field[k]*(1-(u-x))+field[k+1]*(u-x);
        };
        return row(y)*(1-(v-y))+row(y+1)*(v-y);
    }
};
// Apply the same incident-light response to every authored building.
// With no incident light the material stays at its original night value.
struct SurfaceLight {
    float shade;
    Radiance bounce;
};
inline SurfaceLight illuminate(float darkness,float lamp,Pixel power,Radiance local) {
    const float direct=(power.r+2*power.g+power.b)*.25f;
    const float indirect=local.level();
    const float fill=.34f*direct/(direct+9)+.32f*indirect/(indirect+7);
    return {darkness-lamp*fill,local*(lamp*9/(20+indirect))};
}
inline float reflectance(Pixel p) {
    return std::min(1.f,(p.r+2*p.g+p.b)/184.f);
}
}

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
// The compatible sprite tiers keep at least 4/3 source texels per pixel at a switch.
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
}

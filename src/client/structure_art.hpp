#pragma once
#include <SDL3/SDL.h>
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
void icons(SDL_Renderer*,const std::filesystem::path&,Texture (&out)[2]);
}

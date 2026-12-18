#pragma once
#include <SDL3/SDL.h>
#include <cmath>
#include <stdexcept>
#include <string>

namespace wi::client {
inline void require(bool ok) { if (!ok) throw std::runtime_error(SDL_GetError()); }
using Color=Uint32;
// Flat boxes, lines and the built-in font. Everything the menus, the small
// maps and the built-in picture set are made of.
struct Canvas {
    SDL_Renderer* r;
    explicit Canvas(SDL_Renderer* renderer):r(renderer) {}
    void color(Color c) { require(SDL_SetRenderDrawColor(r,Uint8(c>>16),Uint8(c>>8),Uint8(c),255)); }
    void box(float x,float y,float w,float h,Color c) {
        color(c);
        SDL_FRect b{std::floor(x),std::floor(y),std::ceil(w),std::ceil(h)};
        require(SDL_RenderFillRect(r,&b));
    }
    void line(float x,float y,float xx,float yy,Color c) {
        color(c); require(SDL_RenderLine(r,x,y,xx,yy));
    }
    void label(float x,float y,const std::string& s,Color c,int scale=1) {
        color(c);
        if (scale>1) require(SDL_SetRenderScale(r,float(scale),float(scale)));
        require(SDL_RenderDebugText(r,x/scale,y/scale,s.c_str()));
        if (scale>1) require(SDL_SetRenderScale(r,1,1));
    }
    void mark(float x,float y,float s,Color c) {
        for (float i:{-1.f,1.f}) for (float j:{-1.f,1.f}) {
            line(x+i*s,y+j*s,x+i*s*.42f,y+j*s,c);
            line(x+i*s,y+j*s,x+i*s,y+j*s*.42f,c);
        }
    }
};
}

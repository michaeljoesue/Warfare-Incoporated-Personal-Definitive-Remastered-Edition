#pragma once
#include <SDL3/SDL.h>
#include <cmath>
#include <stdexcept>
#include <string>

namespace wi::ui {
inline void require(bool ok) { if (!ok) throw std::runtime_error(SDL_GetError()); }
using Color=Uint32;
// Flat boxes, lines and the built-in font. Everything the menus and the
// built-in picture set are made of.
class Canvas {
    float zoom=1,left=0,top=0;
    // Real pixels per layout unit.
    float density=1;
    // Edges fall on whole pixels, so neighbours neither gap nor blur.
    float snap(float v) const { const float n=density*zoom; return (std::floor(v*n+.05f)+(n==1?0:.03f))/n; }
    float size(float v) const {
        const float n=density*zoom;
        return n==1?std::ceil(v):(std::ceil(v*n-.05f)+.06f)/n;
    }
public:
    SDL_Renderer* r;
    // Everything drawn is this opaque, so a building can fade in.
    float opacity=1;
    explicit Canvas(SDL_Renderer* renderer,float pixels=1):density(pixels),r(renderer) {}
    // Everything after this is drawn larger or smaller about the corner.
    void magnify(float by) { zoom=by; require(SDL_SetRenderScale(r,by,by)); }
    // Where the origin of everything after this lies.
    void move(float x,float y) { left=x; top=y; }
    float offsetX() const { return left; }
    void color(Color c) { require(SDL_SetRenderDrawColor(r,Uint8(c>>16),Uint8(c>>8),Uint8(c),Uint8(255*opacity))); }
    SDL_FRect box(float x,float y,float w,float h,Color c,Uint8 alpha=255) {
        require(SDL_SetRenderDrawColor(r,Uint8(c>>16),Uint8(c>>8),Uint8(c),Uint8(alpha*opacity)));
        SDL_FRect b{snap(x+left),snap(y+top),size(w),size(h)};
        require(SDL_RenderFillRect(r,&b));
        return b;
    }
    void line(float x,float y,float xx,float yy,Color c) {
        color(c); require(SDL_RenderLine(r,x+left,y+top,xx+left,yy+top));
    }
    void label(float x,float y,const std::string& s,Color c,int scale=1) {
        color(c);
        if (scale>1) require(SDL_SetRenderScale(r,zoom*scale,zoom*scale));
        require(SDL_RenderDebugText(r,(x+left)/scale,(y+top)/scale,s.c_str()));
        if (scale>1) require(SDL_SetRenderScale(r,zoom,zoom));
    }
};
}

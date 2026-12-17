#include "art.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace wi::client {
namespace {
// Build the immutable trial textures once, even when zoom changes.
struct Bitmap {
    int width, height;
    std::vector<Uint32> pixels;
    Bitmap(int w, int h) : width(w), height(h), pixels(w*h) {}
    void set(int x, int y, Uint32 rgb) {
        if (x >= 0 && y >= 0 && x < width && y < height)
            pixels[y*width+x] = rgb | 0xff000000u;
    }
    void box(int x, int y, int w, int h, Uint32 rgb) {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) set(x+i,y+j,rgb);
    }
    Texture upload(SDL_Renderer* r) {
        Texture tex(SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,
                                      width,height), SDL_DestroyTexture);
        require(tex && SDL_UpdateTexture(tex.get(),nullptr,pixels.data(),width*4));
        require(SDL_SetTextureBlendMode(tex.get(),SDL_BLENDMODE_BLEND));
        require(SDL_SetTextureScaleMode(tex.get(),SDL_SCALEMODE_NEAREST));
        return tex;
    }
};

unsigned hash(int x, int y) {
    unsigned v = unsigned(x)*0x9e3779b1u ^ unsigned(y)*0x85ebca77u;
    v = (v ^ (v >> 16))*0x7feb352du;
    return v ^ (v >> 15);
}
Uint32 shade(Uint32 rgb, int offset) {
    auto channel = [&](int n) { return Uint32(std::clamp(int((rgb>>n)&255)+offset,0,255)); };
    return (channel(16)<<16) | (channel(8)<<8) | channel(0);
}

Texture canyon(SDL_Renderer* r, const Grid& map) {
    constexpr int tile = 24;
    Bitmap out(map.width()*tile,map.height()*tile);
    auto rock = [&](int x,int y) {
        const Cell p{std::clamp(x,0,out.width-1)/tile,std::clamp(y,0,out.height-1)/tile};
        return !map.passable(p);
    };
    // The mask follows the collision grid. Small chips and bevels are visual only.
    std::vector<unsigned char> mask(out.pixels.size());
    for (int y=0;y<out.height;++y) for (int x=0;x<out.width;++x) {
        const int u = x + int(hash(x/7,y/4)%5) - 2;
        const int v = y + int(hash(y/5,x/5)%5) - 2;
        int solid = 0;
        for (int dy : {-5,0,5}) for (int dx : {-5,0,5}) solid += rock(u+dx,v+dy);
        mask[y*out.width+x] = solid >= 5;
    }
    auto high = [&](int x,int y) {
        return mask[std::clamp(y,0,out.height-1)*out.width + std::clamp(x,0,out.width-1)] != 0;
    };
    for (int y=0;y<out.height;++y) for (int x=0;x<out.width;++x) {
        const unsigned seed = hash(x,y);
        const int grain = int(seed%7)-3;
        const int patch = int(hash(x/6,y/4)%7)-3;
        const double wave = std::sin(0.041*x+0.067*y) + std::sin(0.09*y - 0.02*x);
        const int ripple = int(9*wave) + (int(5*std::sin(x*0.04))+y+100)%23/5;
        Uint32 color = shade(0xcc945e,grain+patch+ripple);
        if (seed%123 == 0) color = 0xf2c389;
        if (seed%211 == 0) color = 0xac7045;
        if (high(x-6,y-8)) color = shade(0x855139,patch+grain);
        else if (high(x+3,y+4) || high(x-3,y-3)) color = shade(0xe0a365,grain);
        if (high(x,y)) {
            const int strata = int(hash((x+y/3)/5,y/12)%16)-8;
            color = shade(0x985139,grain+strata+patch);
            if (!high(x-3,y-3)) color = shade(0xecab68,grain+patch);
            if (!high(x+3,y+4)) color = shade(0x713833,strata);
            if (!high(x+1,y+8)) color = shade(0x613436,strata+grain);
            if (!high(x+1,y+3)) color = shade(0x432c32,strata+grain);
            if (high(x+1,y+8) && !high(x+1,y+10)) color = shade(0xc07643,strata);
            if (high(x-6,y-6) && high(x+6,y+12) && high(x+6,y-4) && high(x-6,y+12))
                color = shade(0xb66842,patch+grain+int(wave*4));
        }
        out.set(x,y,color);
    }
    // Small gravel clusters in the sand give the eye fixed points while scrolling.
    for (int i=0;i<155;++i) {
        const int x = int(hash(i,7)%out.width), y = int(hash(i,8)%out.height);
        if (high(x,y) || high(x-6,y-8)) continue;
        for (int j=0;j<4;++j) {
            const int a = x+int(hash(j,i)%12), b = y+int(hash(i,j)%8);
            const int w = 1+int(hash(i+1,j)%4);
            out.box(a+1,b+1,w,1,0x885238);
            out.box(a,b,w,1,0xf2bc7a);
        }
    }
    return out.upload(r);
}

Texture vehicle(SDL_Renderer* r) {
    Bitmap b(24,24);
    for (int y : {3,16}) {
        b.box(2,y,18,5,0x12232b);
        b.box(3,y+1,16,3,0x455664);
        for (int x=4;x<19;x+=3) b.box(x,y,1,4,0x243541);
        b.box(5,y+1,8,1,0x8193a0);
    }
    b.box(2,6,19,12,0x132530);
    b.box(3,7,16,10,0x3b8596);
    b.box(4,6,13,9,0xe9e9cc);
    b.box(3,7,4,9,0x18c8bf);
    b.box(5,8,2,7,0x114f5f);
    b.box(8,8,9,8,0x162836);
    b.box(9,8,7,6,0x5696a0);
    b.box(10,8,6,2,0x8cf6df);
    b.box(14,10,2,4,0x286172);
    b.box(17,7,3,9,0xb7c2ac);
    b.box(19,8,2,7,0x347182);
    for (int y : {7,14}) b.box(20,y,2,2,0xfff5ac);
    b.box(2,9,1,5,0xe77c44);
    return b.upload(r);
}

// Five columns per glyph, most significant row at the top.
Texture letters(SDL_Renderer* r) {
    constexpr const char* chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+./:<>%[]";
    constexpr Uint8 rows[][7] = {
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
        {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{31,4,4,4,4,4,31},
        {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,6,8,16,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14},{0,0,0,31,0,0,0},{0,4,4,31,4,4,0},
        {0,0,0,0,0,6,6},{1,1,2,4,8,16,16},{0,6,6,0,6,6,0},
        {1,2,4,8,4,2,1},{16,8,4,2,4,8,16},{17,2,2,4,8,8,17},
        {14,8,8,8,8,8,14},{14,2,2,2,2,2,14}
    };
    static_assert(std::size(rows) == std::string_view(chars).size());
    Bitmap b(128*6,8);
    for (int i=0;chars[i];++i)
        for (int y=0;y<7;++y) for (int x=0;x<5;++x)
            if (rows[i][y] & (16>>x)) b.set(chars[i]*6+x,y,0xffffff);
    return b.upload(r);
}
} // namespace

Art::Art(SDL_Renderer* renderer, const Grid& map)
    : terrain(canyon(renderer,map)), rover(vehicle(renderer)), font(letters(renderer)),
      scout(infantryAtlas(renderer)) {}
} // namespace wi::client

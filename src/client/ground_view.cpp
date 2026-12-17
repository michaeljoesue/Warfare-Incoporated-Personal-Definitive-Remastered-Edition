#include "ground_view.hpp"
#include "wi/copper.hpp"
#include "art.hpp"
#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace wi::copper::ui {
namespace {
std::vector<std::string> crossing() {
    // Ford art spans the entire passable width, not just the well cell.
    std::vector<std::string> map(rows,std::string(cols,'.'));
    for (int j=0;j<rows;++j) for (int i=0;i<cols;++i) {
        if (i==pump[0].x) map[j][i]=terrain().open(i,j)?'+':'~';
        else if (!terrain().open(i,j)) map[j][i]='#';
        else if (j==pump[0].y || j==pump[1].y) map[j][i]='=';
    }
    return map;
}
}
GroundView::GroundView():layout(crossing()) {}
void GroundView::reset() {
    owner=nullptr; current=-1; pass=Pass{}; fallback=false;
}
GroundView::Pass GroundView::build(SDL_Renderer* r,land::Theme theme,
                                   const std::filesystem::path& directory,bool local) {
    using client::require;
    const auto manifest=local?land::readManifest(directory):land::Manifest{};
    Pass result;
    land::Sheet sheet;
    for (const auto& p:cells) {
        const auto key=p.key;
        if (result.base.contains(key)) continue;
        auto& base=result.base[key];
        base.ticks=6;
        const int frames=key.kind==land::Kind::water?8:1;
        for (int i=0;i<frames;++i) base.frames.push_back(sheet.insert(land::paint(theme,key,i)));
        const auto match=manifest.find(key);
        if (match==manifest.end()) continue;
        const auto& src=match->second;
        auto& clip=result.overlays[key];
        clip.ticks=src.ticks;
        clip.anchorX=src.anchorX; clip.anchorY=src.anchorY;
        for (const auto& name:src.files) {
            auto image=land::loadFrame(directory,name);
            if (clip.anchorX>=image.width || clip.anchorY>=image.height)
                throw std::runtime_error("terrain anchor outside frame");
            clip.frames.push_back(sheet.insert(image));
        }
    }
    if (!manifest.empty() && result.overlays.empty()) throw std::runtime_error("no matching terrain keys");
    constexpr int side=land::Sheet::side;
    result.texture.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,side,side));
    require(bool(result.texture));
    require(SDL_UpdateTexture(result.texture.get(),nullptr,sheet.pixels.data(),side*int(sizeof(land::Pixel))));
    require(SDL_SetTextureScaleMode(result.texture.get(),SDL_SCALEMODE_LINEAR));
    require(SDL_SetTextureBlendMode(result.texture.get(),SDL_BLENDMODE_BLEND));
    return result;
}
void GroundView::draw(SDL_Renderer* r,const std::filesystem::path& root,land::Theme theme,
                      std::uint32_t tick,float x,float y,float scale,land::Window area,
                      const std::filesystem::path* preview) {
    using client::require;
    if (!pass.texture || owner!=r || current!=int(theme)) {
        reset();
        cells=layout.visible({0,0,cols,rows});
        auto directory=preview?*preview:root/"terrain"/land::names[int(theme)];
        try {
            pass=build(r,theme,directory,true);
            if (preview && pass.overlays.empty()) throw std::runtime_error("sample pack not found");
        }
        catch (const std::exception& error) {
            std::fprintf(stderr,"Terrain pack rejected: %s\n",error.what());
            pass=build(r,theme,directory,false);
            fallback=true;
        }
        owner=r; current=int(theme);
    }
    if (shown.x!=area.x || shown.y!=area.y || shown.w!=area.w || shown.h!=area.h) {
        clipped=layout.visible(area);
        shown=area;
    }
    auto drawFrame=[&](const land::Placement& cell,const land::Clip& clip) {
        const auto frame=clip.frame(tick);
        const SDL_FRect src{float(frame.x),float(frame.y),float(frame.w),float(frame.h)};
        const float ratio=scale/128.f;
        SDL_FRect dest{x+(cell.x-area.x)*scale-clip.anchorX*ratio,y+(cell.y-area.y)*scale-clip.anchorY*ratio,
                       frame.w*ratio,frame.h*ratio};
        // Intersect overhanging art with the logical map, before the SDL letterbox.
        auto crop=src;
        if (dest.x<x) { crop.x+=(x-dest.x)/ratio; dest.w-=x-dest.x; dest.x=x; }
        if (dest.y<y) { crop.y+=(y-dest.y)/ratio; dest.h-=y-dest.y; dest.y=y; }
        dest.w=std::min(dest.w,x+area.w*scale-dest.x);
        dest.h=std::min(dest.h,y+area.h*scale-dest.y);
        if (dest.w<=0 || dest.h<=0) return;
        crop.w=dest.w/ratio; crop.h=dest.h/ratio;
        require(SDL_RenderTexture(r,pass.texture.get(),&crop,&dest));
    };
    for (const auto& cell:clipped) drawFrame(cell,pass.base.at(cell.key));
    // Neighbouring anchors may extend into the cropped region.
    if (!pass.overlays.empty()) for (const auto& cell:cells) {
        auto found=pass.overlays.find(cell.key);
        if (found!=pass.overlays.end()) drawFrame(cell,found->second);
    }
}
}

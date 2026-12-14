#include "art.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace wi::client {
namespace {
constexpr Uint32 ink=0x0d181e, panel=0x14262d, edge=0x335059, ice=0xe4f0e9;
constexpr Uint32 faint=0x91aeb0, mint=0x60f2cf, gold=0xffce63, coral=0xff836d;
SDL_FRect rect(Rect q) { return {float(q.left),float(q.top),float(q.width),float(q.height)}; }

struct Paint {
    SDL_Renderer* r;
    const Art& art;
    const Scene& s;
    void color(Uint32 c) {
        require(SDL_SetRenderDrawColor(r,Uint8(c>>16),Uint8(c>>8),Uint8(c),255));
    }
    void fill(Rect q, Uint32 c) {
        color(c);
        auto box = rect(q);
        require(SDL_RenderFillRect(r,&box));
    }
    void box(double x, double y, double w, double h, Uint32 c) {
        fill(s.pixels({x,y,w,h}),c);
    }
    void frame(Rect q, Uint32 c) {
        auto box = rect(q);
        color(c);
        require(SDL_RenderRect(r,&box));
    }
    void label(Point p, std::string_view text, double size, Uint32 c) {
        SDL_Texture* t = art.font.get();
        require(SDL_SetTextureColorMod(t,Uint8(c>>16),Uint8(c>>8),Uint8(c)));
        for (unsigned char ch : text) {
            if (ch != ' ') {
                SDL_FRect src{6.f*ch,0,5,7};
                const auto dst = rect({std::round(p.x),std::round(p.y),5*size,7*size});
                require(SDL_RenderTexture(r,t,&src,&dst));
            }
            p.x += 6*size;
        }
    }
    void text(double x,double y,std::string_view str,double size,Uint32 c) {
        label({s.left+x*s.scale,s.top+y*s.scale},str,size*s.scale,c);
    }
    void image(SDL_Texture* t, Rect dest, double angle=0) {
        const auto dst = rect(dest);
        require(SDL_RenderTextureRotated(r,t,nullptr,&dst,angle,nullptr,SDL_FLIP_NONE));
    }
    void crosshair(Point at, double radius, Uint32 c) {
        const double w = std::max(1.0,2*s.scale), len = radius*0.42;
        for (int a : {-1,1}) for (int b : {-1,1}) {
            const double x = at.x+radius*a, y = at.y+radius*b;
            fill({x-(a>0?len:0),y-(b>0?w:0),len,w},c);
            fill({x-(a>0?w:0),y-(b>0?len:0),w,len},c);
        }
    }
    void marker(Cell cell, const char* letter, Uint32 c) {
        const Point p = s.screen({cell.x+0.5,cell.y+0.5});
        const double u = s.scale;
        fill({p.x-12*u,p.y-12*u,24*u,24*u},ink);
        crosshair(p,15*u,c);
        label({p.x-5*u,p.y-7*u},letter,2*u,c);
    }
    void battlefield() {
        const auto& v = s.view;
        const double tile = v.pixelsPerCell, unit = s.scale;
        SDL_Rect clip{int(std::round(v.content.left)),int(std::round(v.content.top)),
                      int(std::round(v.content.width)),int(std::round(v.content.height))};
        require(SDL_SetRenderClipRect(r,&clip));
        const auto origin = s.screen({0,0});
        image(art.terrain.get(),{origin.x,origin.y,tile*v.map.width,tile*v.map.height});
        for (const auto cell : s.sim.world().route()) {
            const auto p = s.screen({cell.x+0.5,cell.y+0.5});
            const double d = tile*0.07;
            fill({p.x-d-unit,p.y-d-unit,2*d+2*unit,2*d+2*unit},0x573b2d);
            fill({p.x-d,p.y-d,2*d,2*d},0xffeda6);
        }
        marker(beaconA,"A",gold);
        marker(beaconB,"B",coral);
        if (auto dest = s.sim.destination())
            crosshair(s.screen({dest->x+0.5,dest->y+0.5}),tile*0.49,gold);
        if (s.rejected)
            crosshair(s.screen({s.rejected->x+0.5,s.rejected->y+0.5}),tile*0.49,coral);
        if (!s.dragging) if (auto hover = viewport::pick(v,s.cursor)) {
            const auto p = s.screen({double(hover->x),double(hover->y)});
            frame({p.x,p.y,tile,tile},s.sim.world().map().passable(*hover)?ice:coral);
        }
        const auto p = s.screen(s.sim.center(s.smooth));
        const auto dir = s.sim.direction();
        const double angle = dir.x == 1 ? 0 : dir.x == -1 ? 180 : dir.y == 1 ? 90 : 270;
        const Rect body{p.x-tile*0.5,p.y-tile*0.5,tile,tile};
        auto* t = art.rover.get();
        require(SDL_SetTextureColorMod(t,65,40,35));
        image(t,{body.left+tile*.07,body.top+tile*.11,tile,tile},angle);
        require(SDL_SetTextureColorMod(t,255,255,255));
        image(t,body,angle);
        crosshair(p,tile*.54,ink);
        crosshair(p,tile*.50,mint);
        require(SDL_SetRenderClipRect(r,nullptr));
    }
    void button(Rect b, const char* key, const char* caption, Uint32 accent) {
        const bool hover = s.over(b);
        fill(s.pixels(b),hover ? edge : 0x203840);
        box(b.left,b.top,3,b.height,accent);
        text(b.left+14,b.top+14,key,2,accent);
        text(b.left+41,b.top+14,caption,2,ice);
    }
    void sidebar() {
        box(1080,54,200,612,panel);
        box(1080,54,2,612,edge);
        text(1094,72,"SECTOR",2,ice);
        text(1220,72,"01",2,mint);
        const Rect m = s.pixels(radar);
        require(SDL_SetTextureColorMod(art.terrain.get(),155,181,186));
        image(art.terrain.get(),m);
        require(SDL_SetTextureColorMod(art.terrain.get(),255,255,255));
        const auto blip = [&](Point p, Uint32 c) {
            box(radar.left+p.x*6-3,radar.top+p.y*6-3,6,6,c);
        };
        blip({beaconA.x+0.5,beaconA.y+0.5},gold);
        blip({beaconB.x+0.5,beaconB.y+0.5},coral);
        blip(s.sim.center(s.smooth),mint);
        const auto& v = s.view;
        frame({m.left+v.origin.x*6*s.scale,m.top+v.origin.y*6*s.scale,
               m.width*36*s.scale/v.pixelsPerCell,m.height*36*s.scale/v.pixelsPerCell},ice);
        box(1094,226,172,2,edge);
        box(1094,244,54,54,ink);
        image(art.rover.get(),s.pixels({1097,247,48,48}));
        text(1160,250,"ROVER 01",2,ice);
        text(1160,276,s.rejected?"REJECTED":s.status,1.6,s.rejected?coral:mint);
        text(1094,322,"ROUTE",2,faint);
        const auto& w = s.sim.world();
        const std::string count = std::to_string(w.remaining());
        text(1266-12.0*static_cast<double>(count.size()),322,count,2,ice);
        std::string note = "STANDING BY";
        if (s.rejected) note = std::string(s.status);
        else if (w.remaining()) note = "STEPS LEFT";
        else if (s.completedMoves) note = std::to_string(s.completedMoves)+" STEPS";
        text(1094,351,note,2,s.rejected?coral:gold);
        box(1094,390,172,2,edge);
        button(sendA,"A","GO TO A",gold);
        button(sendB,"B","TEST B",coral);
        button(stopButton,"S","STOP",ice);
        button(homeButton,"F","FIT MAP",mint);
    }
    void hud() {
        box(0,0,1280,54,ink);
        box(0,52,1280,2,edge);
        for (int j=0;j<3;++j) box(20+j*9,23-j*5,6,14+j*5,mint);
        text(64,17,"CANYON PASS",3,ice);
        text(296,21,"T01",2,faint);
        text(440,21,s.sim.clock.suspended()?"PAUSED":"LIVE",2,s.sim.clock.suspended()?gold:mint);
        text(594,21,"TAB",2,faint);
        text(648,21,s.fast?"2X":"1X",2,ice);
        text(735,21,"I",2,faint);
        text(761,21,s.smooth?"SMOOTH":"STEPPED",2,ice);
        text(914,21,"ZOOM",2,faint);
        text(980,21,std::to_string(int(std::round(s.view.pixelsPerCell/(36*s.scale)*100)))+"%",2,ice);
        text(1100,21,"TICK",2,faint);
        text(1164,21,std::to_string(s.sim.world().tick()%10000000),2,ice);
        box(0,666,1280,54,ink);
        box(0,666,1280,2,edge);
        text(20,687,"RMB",2,mint); text(70,687,"MOVE",2,ice);
        text(163,687,"MMB",2,mint); text(213,687,"DRAG",2,ice);
        text(314,687,"CTRL+WHEEL",2,mint); text(450,687,"ZOOM",2,ice);
        text(568,687,"SPACE",2,mint); text(643,687,"PAUSE",2,ice);
        text(778,687,"R",2,mint); text(806,687,"RESET",2,ice);
        text(1170,687,"ESC",2,faint); text(1220,687,"EXIT",2,ice);
    }
};
} // namespace

void draw(SDL_Renderer* renderer, const Art& art, const Scene& scene) {
    Paint p{renderer,art,scene};
    p.color(0x070f14);
    require(SDL_RenderClear(renderer));
    p.battlefield();
    p.sidebar();
    p.hud();
}
} // namespace wi::client

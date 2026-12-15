#include "p3_view.hpp"
#include <string>
#include <cmath>

namespace wi::client::cross {
namespace {
constexpr Uint32 ink=0x0b1b22,slate=0x122830,edge=0x2c444b,paper=0xe8f3ee;
constexpr Uint32 muted=0x91acae,mint=0x65f4ce,gold=0xffbd65,coral=0xff856e;

struct Painter {
    SDL_Renderer* r;
    const Art& art;
    const View& v;

    void tint(Uint32 c) const {
        require(SDL_SetRenderDrawColor(r,Uint8(c>>16),Uint8(c>>8),Uint8(c),255));
    }
    void box(float x,float y,float w,float h,Uint32 c) const {
        const SDL_FRect rect{x,y,w,h};
        tint(c); require(SDL_RenderFillRect(r,&rect));
    }
    void label(float x,float y,std::string_view str,float size,Uint32 c) const {
        auto* font=art.font.get();
        require(SDL_SetTextureColorMod(font,Uint8(c>>16),Uint8(c>>8),Uint8(c)));
        for (unsigned char ch:str) {
            if (ch!=' ') {
                const SDL_FRect src{6.f*ch,0,5,7},dst{std::round(x),std::round(y),5*size,7*size};
                require(SDL_RenderTexture(r,font,&src,&dst));
            }
            x+=size*6;
        }
    }
    void number(float right,float y,unsigned n,float size,Uint32 c) const {
        const auto str=std::to_string(n);
        label(right-float(str.size())*size*6,y,str,size,c);
    }
    static void mod(SDL_Texture* texture,Uint32 color) {
        require(SDL_SetTextureColorMod(texture,Uint8(color>>16),Uint8(color>>8),Uint8(color)));
    }
    float x(float a) const { return centerX+(a-v.cx)*v.scale; }
    float y(float b) const { return centerY+(b-v.cy)*v.scale; }
    std::string seconds(unsigned ticks) const {
        const auto cs=ticks*8;
        return std::to_string(cs/100)+"."+(cs%100<10?"0":"")+std::to_string(cs%100)+" S";
    }
    void right(float px,float py,std::string_view text,float size,Uint32 color) const {
        label(px-6*size*float(text.size()),py,text,size,color);
    }
    void arrow(float px,float py,int direction,Uint32 color) const {
        for (int i=-3;i<=3;++i)
            box(px-direction*std::abs(i)*2,py+2*i,4,2,color);
    }
    void terrain() const {
        const auto& s=v.traffic.stats();
        const SDL_Rect clip{0,60,960,600};
        require(SDL_SetRenderClipRect(r,&clip));
        const float z=v.scale;
        const SDL_FRect dst{x(0),y(0),z*128,z*128};
        auto* ground=art.terrain.get();
        mod(ground,0xffffff);
        require(SDL_RenderTexture(r,ground,nullptr,&dst));
        const int active=s.owner;
        const bool hold=!v.open || s.draining;
        const auto color=hold?coral:active<0?paper:active?gold:mint;
        for (int i=59;i<=69;++i) {
            for (float k:{64.01f,64.92f}) {
                box(x(float(i)),y(k),z,std::max(1.f,.09f*z),0x574235);
                box(x(i+.12f),y(k),.45f*z,std::max(1.f,.09f*z),0xffdc89);
            }
        }
        for (unsigned d:{0u,1u}) {
            const float px=x(float(p3::mouth[d])+.5f),py=y(64.5f);
            const auto lamp=hold?coral:active==int(d)?color:edge;
            for (float offset:{-.69f,.69f}) {
                box(px-5,py+offset*z-3,10,6,ink);
                box(px-3,py+offset*z-1,6,2,lamp);
            }
        }
        // A board on the ridge keeps the central lane visible.
        const float gx=x(64.5f),gy=y(64.5f)-std::max(36.f,2.f*z);
        const auto status=v.traffic.complete()?"DONE":!v.open?"HOLD":
                          s.draining?"CLEAR":active<0?"READY":active?"WEST":"EAST";
        box(gx-49,gy-12,98,25,ink);
        box(gx-49,gy+11,98,2,color);
        label(gx-float(std::string_view(status).size())*5,gy-6,status,1.7f,color);
        if (active>=0 && v.open && !s.draining && !v.traffic.complete()) {
            arrow(gx+(active?-34:34),gy,active?-1:1,color);
            arrow(gx+(active?-40:40),gy,active?-1:1,color);
        }
        unsigned i=0;
        for (const auto& u:v.traffic.members()) {
            const unsigned side=v.traffic.side(i);
            const auto pose=v.poses.sample(i++,v.alpha,v.smooth);
            const float px=x(float(pose.center.x)),py=y(float(pose.center.y)),d=z*.95f;
            if (px<-z || px>field.w+z || py<field.y-z || py>field.y+field.h+z) continue;
            auto* rover=art.rover.get();
            SDL_FRect body{px-d*.42f,py-d*.39f,d,d};
            mod(rover,0x4a2d23);
            require(SDL_RenderTextureRotated(r,rover,nullptr,&body,pose.degrees,nullptr,SDL_FLIP_NONE));
            body.x=px-d/2; body.y=py-d/2;
            mod(rover,side?0xffae53:0x65ffff);
            require(SDL_RenderTextureRotated(r,rover,nullptr,&body,pose.degrees,nullptr,SDL_FLIP_NONE));
            const float badge=std::max(2.f,d*.22f);
            box(px-badge/2,py-badge/2,badge,badge,side?gold:mint);
            if (u.wait && u.motion.to==p3::entry(side)) {
                const float span=d*.64f;
                box(px-span,py-span,2*span,2,ink);
                box(px-span+1,py-span,2*span-2,2,paper);
            }
        }
        require(SDL_SetRenderClipRect(r,nullptr));
    }

    void map() const {
        const float k=radar.w/128;
        auto* ground=art.terrain.get();
        mod(ground,0x8e8580);
        require(SDL_RenderTexture(r,ground,nullptr,&radar));
        mod(ground,0xffffff);
        for (unsigned i=0;i<p3::count;++i) {
            const auto p=v.poses.sample(i,v.alpha,v.smooth).center;
            box(radar.x+float(p.x)*k-1,radar.y+float(p.y)*k-1,2,2,v.traffic.side(i)?gold:mint);
        }
        const float w=field.w/v.scale,h=field.h/v.scale;
        const SDL_FRect visible{radar.x+(v.cx-w/2)*k,radar.y+(v.cy-h/2)*k,k*w,k*h};
        tint(paper); require(SDL_RenderRect(r,&visible));
        label(985,166,"W",2,muted); label(1243,166,"E",2,muted);
    }
    void stream(unsigned d,float top) const {
        const auto& t=v.traffic.stats().side[d];
        const auto color=d?gold:mint;
        box(978,top,284,124,0x162f37);
        box(978,top,3,124,color);
        arrow(d?998:1003,top+17,d?-1:1,color);
        label(1016,top+11,d?"WESTBOUND":"EASTBOUND",1.85f,color);
        right(1250,top+11,std::to_string(t.passed)+" / "+std::to_string(t.total),1.8f,paper);
        box(992,top+32,256,4,edge);
        if (t.passed) box(992,top+32,256.f*t.passed/t.total,4,color);
        const auto line=[&](float y,std::string_view key,std::string value) {
            label(994,top+y,key,1.6f,muted);
            right(1250,top+y,value,1.65f,paper);
        };
        line(47,"PARKED",std::to_string(t.arrived));
        line(66,"WAITING",std::to_string(t.waiting));
        line(85,"GATE MAX",seconds(t.gatePeak));
        line(104,"STOP MAX",seconds(t.longest));
    }
    void hud() const {
        const auto& s=v.traffic.stats();
        const auto& cfg=v.traffic.options();
        box(960,60,320,600,slate);
        box(960,60,2,600,edge);
        arrow(25,29,-1,gold); arrow(49,29,1,mint);
        label(68,20,"NEEDLE PASS",2.7f,paper);
        label(277,24,"P3 / TWO WAY",1.9f,muted);
        const auto state=v.traffic.complete()?"COMPLETE":v.clock.suspended()?"PAUSED":
                         !v.open?"GATE HELD":s.draining?"CLEARING":"IN TRANSIT";
        label(462,23,state,2,!v.open?coral:v.clock.suspended()?gold:mint);
        label(661,23,std::to_string(rates[v.rate])+"X",2,paper);
        right(935,23,seconds(s.ticks),2.1f,paper);
        label(982,23,"T03.19",1.9f,muted);
        right(1257,23,std::to_string(s.side[0].arrived+s.side[1].arrived)+" / 500 IN",1.8f,mint);
        map();
        label(985,285,"BATCH",1.6f,muted);
        label(1081,285,"INSIDE",1.6f,muted);
        label(1188,285,"TURNS",1.6f,muted);
        label(985,306,std::to_string(cfg.batch),2.4f,paper);
        label(1081,306,std::to_string(s.inside),2.4f,paper);
        label(1188,306,std::to_string(s.turns),2.4f,paper);
        box(982,336,274,1,edge);
        if (s.ticks<cfg.delay)
            label(985,352,"WEST IN "+seconds(cfg.delay-s.ticks),1.7f,gold);
        else {
            label(985,352,"ROAD",1.65f,muted);
            right(1254,352,v.traffic.complete()?"ALL PARKED":!v.open?(s.inside?"DRAINING":"HELD"):
                  s.draining?"SWITCHING":s.owner<0?"OPEN":s.owner?"WESTBOUND":"EASTBOUND",
                  1.75f,!v.open?coral:s.owner==1?gold:mint);
        }
        stream(0,384); stream(1,520);
        box(0,660,1280,60,ink);
        box(0,660,1280,2,edge);
        const auto key=[&](float px,float py,std::string_view k,std::string_view title) {
            label(px,py,k,1.65f,mint);
            label(px+float(k.size())*10+7,py,title,1.65f,paper);
        };
        key(20,675,"SPACE",v.clock.paused()?"RESUME":"PAUSE");
        key(172,675,"TAB","SPEED"); key(300,675,"B","BATCH");
        key(410,675,"G",v.open?"HOLD":"RELEASE"); key(544,675,"F","OVERVIEW");
        key(710,675,"J","CLOSE UP"); key(862,675,"V",v.smooth?"SMOOTH ON":"SMOOTH OFF");
        key(1044,675,"R","RESET"); key(1166,675,"ESC","EXIT");
        key(20,697,"F2","AT THE GATE"); key(220,697,"F3","350 / 150");
        key(398,697,"F4","150 / 350"); key(580,697,"F5","WEST DELAY");
        key(792,697,"WHEEL","ZOOM"); key(966,697,"MMB","PAN"); key(1115,697,"MAP","JUMP");
    }
};
} // namespace

void drawPass(SDL_Renderer* r,const Art& art,const View& v) {
    Painter painter{r,art,v};
    painter.tint(ink);
    require(SDL_RenderClear(r));
    painter.terrain();
    painter.hud();
}
} // namespace wi::client::cross

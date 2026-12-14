#include "p2_view.hpp"
#include <string>

namespace wi::client::pass {
namespace {
constexpr Uint32 ink=0x0b1b22,slate=0x122830,edge=0x2c444b,paper=0xe8f3ee;
constexpr Uint32 muted=0x91acae,mint=0x65f4ce,gold=0xffc768,coral=0xff856e;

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
    viewport::Point center(const flow::Member& u) const {
        const auto& m=u.motion;
        return interpolate(m.from,m.to,(m.part-1+v.alpha)/m.duration);
    }

    void terrain() const {
        const SDL_Rect clip{0,60,960,600};
        require(SDL_SetRenderClipRect(r,&clip));
        const float size=v.scale*128;
        const SDL_FRect dst{x(0),y(0),size,size};
        auto* ground=art.terrain.get();
        mod(ground,0xffffff);
        require(SDL_RenderTexture(r,ground,nullptr,&dst));
        // Survey marks point to the only crossing in the ridge.
        const float z=v.scale;
        for (int i=54;i<=74;++i)
            box(x(float(i)+.18f),y(64.44f),.48f*z,.12f*z,0xf6c780);
        for (int i:{-1,1}) {
            const float sy=y(64.5f+float(i)*.85f);
            box(x(62.7f),sy-4,3.6f*z,8,ink);
            box(x(63),sy-2,3*z,4,v.open?mint:coral);
        }
        if (!v.open) box(x(64.35f),y(63.8f),.30f*z,z*1.4f,coral);
        box(x(64.5f)-36,y(60.5f)-12,72,24,ink);
        label(x(64.5f)-27,y(60.5f)-6,v.open?"OPEN":"HOLD",1.9f,v.open?mint:coral);
        const auto tx=x(104.5f),ty=y(64.5f);
        box(tx-11,ty-11,22,22,ink);
        label(tx-5,ty-7,"B",2,gold);
        for (const auto& u:v.column.members()) {
            const auto p=center(u);
            const float px=x(float(p.x)),py=y(float(p.y)),d=z*.94f;
            if (px<-z || px>field.w+z || py<field.y-z || py>field.y+field.h+z) continue;
            const double angle=u.heading.x>0?0:u.heading.x<0?180:u.heading.y>0?90:270;
            auto* rover=art.rover.get();
            SDL_FRect body{px-d/2+d*.08f,py-d/2+d*.11f,d,d};
            mod(rover,0x4c3022);
            require(SDL_RenderTextureRotated(r,rover,nullptr,&body,angle,nullptr,SDL_FLIP_NONE));
            body.x=px-d/2; body.y=py-d/2;
            mod(rover,u.arrived?0xbaffd4:0xffffff);
            require(SDL_RenderTextureRotated(r,rover,nullptr,&body,angle,nullptr,SDL_FLIP_NONE));
            if (u.wait && !u.arrived) box(px-d*.3f,py-d*.5f,d*.6f,std::max(1.f,d*.09f),gold);
        }
        require(SDL_SetRenderClipRect(r,nullptr));
    }

    void mini() const {
        auto* ground=art.terrain.get();
        mod(ground,0x807f8a);
        require(SDL_RenderTexture(r,ground,nullptr,&radar));
        mod(ground,0xffffff);
        const float k=radar.w/128;
        for (const auto& u:v.column.members()) {
            const auto p=center(u);
            box(radar.x+float(p.x)*k-1,radar.y+float(p.y)*k-1,2,2,u.wait?gold:mint);
        }
        const float w=field.w/v.scale,h=field.h/v.scale;
        const SDL_FRect visible{radar.x+(v.cx-w/2)*k,radar.y+(v.cy-h/2)*k,k*w,k*h};
        tint(paper); require(SDL_RenderRect(r,&visible));
    }

    void meter(float top,std::string_view title,unsigned n,Uint32 color) const {
        label(986,top,title,2,muted);
        number(1197,top-3,n,2.5f,color);
        label(1204,top,"/500",2,muted);
        box(986,top+25,268,7,edge);
        if (n) box(986,top+25,268*float(n)/p2::count,7,color);
    }
    void hud() const {
        const auto& s=v.column.stats();
        box(0,0,1280,60,ink);
        for (int i=0;i<3;++i) box(22+10.f*i,30-6.f*i,6,12+6.f*i,mint);
        label(70,19,"NEEDLE PASS",3,paper);
        label(300,23,"T03.8 / P2",2,muted);
        const auto paused=v.clock.suspended();
        const auto state=v.column.complete()?"COMPLETE":paused?"PAUSED":
            v.column.planning()?"PLANNING":!v.open?"GATE HELD":"IN TRANSIT";
        label(505,23,state,2,paused || !v.open?gold:mint);
        label(703,23,std::to_string(rates[v.rate])+"X",2,paper);
        label(790,23,"TICK",2,muted);
        number(934,23,s.ticks,2,paper);
        box(960,0,320,660,slate);
        box(960,0,2,660,edge);
        label(986,22,"COLUMN 01",2.2f,paper);
        label(1184,24,"500",2.2f,mint);
        box(986,58,268,2,edge);
        label(986,78,v.merge==flow::Merge::pairs?"MERGE / PAIR":
              v.merge==flow::Merge::pressure?"MERGE / LOAD":"MERGE / WAIT",1.6f,mint);
        label(1185,78,"128X128",1.6f,muted);
        mini();
        meter(357,"PASSED",s.passed,mint);
        meter(410,"ARRIVED",s.arrived,paper);
        label(986,472,"WAITING",1.75f,gold);
        label(1130,472,"PEAK WAIT",1.75f,muted);
        label(986,498,std::to_string(s.waiting),3,gold);
        const auto cs=StepClock::period/10'000'000*s.longest;
        label(1130,499,std::to_string(cs/100)+"."+(cs%100<10?"0":"")+
              std::to_string(cs%100)+" S",2.35f,paper);
        box(986,544,268,1,edge);
        label(986,566,"SEARCH",1.8f,muted);
        label(1142,566,v.budget==p2::full?"FULL":"SLICED",1.8f,mint);
        label(986,596,"NODES",1.65f,muted);
        number(1256,596,s.expanded,1.75f,paper);
        label(986,625,"PEAK / TICK",1.65f,muted);
        number(1256,625,s.peak,1.75f,paper);
        box(0,660,1280,60,ink);
        box(0,660,1280,2,edge);
        const auto key=[&](float pos,std::string_view k,std::string_view action) {
            label(pos,684,k,1.9f,mint);
            label(pos+float(k.size())*12+9,684,action,1.9f,paper);
        };
        key(22,"SPACE",paused?"RESUME":"PAUSE");
        key(202,"TAB","SPEED");
        key(338,"G",v.open?"CLOSE":"OPEN");
        key(450,"M","MERGE");
        key(554,"P","PLAN");
        key(646,"R","REPLAY");
        key(768,"F","CENTER");
        key(890,"WHEEL","ZOOM");
        key(1038,"LMB","PAN");
        key(1152,"ESC","EXIT");
    }
};
} // namespace

void drawPass(SDL_Renderer* r,const Art& art,const View& v) {
    Painter paint{r,art,v};
    paint.tint(ink);
    require(SDL_RenderClear(r));
    paint.terrain();
    paint.hud();
}
} // namespace wi::client::pass

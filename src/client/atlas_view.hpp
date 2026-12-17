#pragma once
#include "wi/fleet.hpp"
#include <SDL3/SDL.h>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace wi::atlas::ui {
inline void require(bool ok) { if (!ok) throw std::runtime_error(SDL_GetError()); }

inline Fleet readMap(std::istream& in) {
    std::vector<std::string> rows;
    std::string line;
    struct Start { int x,y,type; };
    std::vector<Start> units;
    int x=-1,y=-1;
    while (std::getline(in,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        if (line.empty() || line.size()>256 || rows.size()>=256) throw std::invalid_argument("Map dimensions");
        for (int j=0;j<int(line.size());++j) {
            auto& c=line[j];
            if (c=='@') {
                if (x>=0) throw std::invalid_argument("Multiple goals");
                x=j; y=int(rows.size()); c='.';
            } else if (c>='1' && c<='4') {
                units.push_back({j,int(rows.size()),c-'1'}); c='.';
            }
        }
        rows.push_back(line);
    }
    if (x<0 || units.empty() || units.size()>1000) throw std::invalid_argument("Map needs 1-1000 units and a goal");
    Fleet f{Terrain(rows)};
    for (auto u:units) require(f.add(u.x,u.y,Kind(u.type)));
    require(f.order(x,y));
    return f;
}

inline Fleet scene(int mode,unsigned seed) {
    if (mode==1) {
        Fleet f(landscape(68,38,seed));
        f.add(4,20,Kind::heavy);
        f.order(63,10);
        return f;
    }
    if (mode==5) {
        std::vector<std::string> rows(31,std::string(55,'.'));
        for (auto& line:rows) line[27]=line[28]='#';
        Fleet f{Terrain(rows)};
        for (int i=0;i<24;++i) f.add(4+i/6*2,10+2*(i%6),Kind(i%4));
        f.order(48,16);
        return f;
    }
    if (mode==6) {
        std::vector<std::string> rows(11,std::string(25,'#'));
        rows[5]=std::string(25,'.'); rows[4][12]='.';
        Fleet f{Terrain(rows)};
        f.add(1,5,Kind::heavy); f.add(23,5,Kind::heavy,1);
        f.order(23,5); f.order(1,5,1);
        return f;
    }
    if (mode==7) {
        const char* base=SDL_GetBasePath();
        require(base!=nullptr);
        const std::string_view path(base);
        std::ifstream file(std::filesystem::path(std::u8string(path.begin(),path.end()))/"atlas.map");
        return readMap(file);
    }
    return exercise(mode==2?100:mode==3?500:1000,seed);
}

struct Camera {
    float zoom,left,top;
    Camera(const Terrain& t,int w,int h) {
        zoom=std::min((w-72.f)/t.width(),(h-192.f)/t.height());
        left=(w-t.width()*zoom)/2;
        top=(h-t.height()*zoom)/2-5;
    }
    float x(double px) const { return left+float(px/32.)*zoom; }
    float y(double py) const { return top+float(py/32.)*zoom; }
    Point tile(float x,float y) const {
        return {int(std::floor((x-left)/zoom)),int(std::floor((y-top)/zoom))};
    }
};

struct View {
    int mode=3;
    unsigned seed=1;
    Fleet fleet=scene(mode,seed);
    bool running=true,paused=false,paths=true;
    int speed=1,selected=-1;
    Point hover{-1,-1};
    int revision=1;
    std::string message;
    int timeout=0;
    void tell(std::string s) { message=std::move(s); timeout=150; }
    void reset(int next,unsigned which) {
        try {
            Fleet fresh=scene(next,which);
            fleet=std::move(fresh);
            mode=next; seed=which; selected=-1;
            ++revision; paused=false; timeout=0; speed=1;
        } catch (const std::invalid_argument&) { tell("CHECK ATLAS.MAP"); }
    }
    void gate(int row) {
        bool a=fleet.toggle(27,row);
        if (a && !fleet.toggle(28,row)) { fleet.toggle(27,row); a=false; }
        if (a) ++revision;
        tell(a?"GATE CHANGED":"ROAD BUSY");
    }
    void event(const SDL_Event& e,const Camera& cam) {
        if (e.type==SDL_EVENT_QUIT) running=false;
        if (e.type==SDL_EVENT_MOUSE_MOTION) hover=cam.tile(e.motion.x,e.motion.y);
        if (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN) {
            hover=cam.tile(e.button.x,e.button.y);
            const auto [x,y]=hover;
            if (e.button.button==SDL_BUTTON_RIGHT) {
                if (SDL_GetModState()&SDL_KMOD_CTRL) {
                    if (fleet.toggle(x,y)) { ++revision; tell("TERRAIN CHANGED"); }
                    else tell("EDIT BLOCKED");
                } else {
                    const int g=mode==6 && (SDL_GetModState()&SDL_KMOD_SHIFT)?1:0;
                    tell(fleet.order(x,y,g)?"RALLY SET":"INVALID RALLY");
                }
            } else if (e.button.button==SDL_BUTTON_LEFT) {
                selected=-1;
                float best=std::max(9.f,cam.zoom*.65f);
                for (int i=0;i<int(fleet.units().size());++i) {
                    auto p=fleet.pose(i);
                    auto d=std::hypot(cam.x(p.x)-e.button.x,cam.y(p.y)-e.button.y);
                    if (d<best) { best=d; selected=i; }
                }
            }
        }
        if (e.type!=SDL_EVENT_KEY_DOWN || e.key.repeat) return;
        auto k=e.key.key;
        if (k>=SDLK_F1 && k<=SDLK_F7) reset(1+int(k-SDLK_F1),seed);
        else if (k==SDLK_LEFT || k==SDLK_RIGHT || k==SDLK_UP || k==SDLK_DOWN) {
            bool ok=fleet.translate((k==SDLK_RIGHT)-(k==SDLK_LEFT),(k==SDLK_DOWN)-(k==SDLK_UP));
            tell(ok?"FORMATION STEP":"STOP FIRST / CHECK CLEARANCE");
        }
        else if (k==SDLK_N) reset(mode,seed%100+1);
        else if (k==SDLK_R) reset(mode,seed);
        else if (k==SDLK_ESCAPE) running=false;
        else if (k==SDLK_SPACE) paused=!paused;
        else if (k==SDLK_TAB) speed=speed==8?1:speed*2;
        else if (k==SDLK_L) paths=!paths;
        else if (k==SDLK_G && mode==5) gate(8);
        else if (k==SDLK_H && mode==5) gate(22);
        else if (k==SDLK_S) { fleet.stop(0); fleet.stop(1); tell("STOP AFTER CURRENT LEG"); }
    }
};
using Color=Uint32;
constexpr Color ink=0x0d1c22,panel=0x132931,rule=0x35515a,fog=0x94b6bd,paper=0xe7f2f2;
constexpr Color green=0xbde879,teal=0x6de5ce,amber=0xffc16e,red=0xf08065;
inline constexpr Color palette[]{green,teal,0x83bcff,amber};
struct Canvas {
    SDL_Renderer* r;
    int width=0,height=0,revision=0;
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> ground{nullptr,SDL_DestroyTexture};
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
    void backdrop(const Terrain& t,const Camera& cam,int rev) {
        ground.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,width,height));
        require(ground && SDL_SetRenderTarget(r,ground.get()));
        color(ink); require(SDL_RenderClear(r));
        const float z=cam.zoom,mw=t.width()*z,mh=t.height()*z;
        box(cam.left-2,cam.top-2,mw+4,mh+4,rule);
        box(cam.left,cam.top,mw,mh,0x1b353a);
        for (int i=0;i<t.width();i+=4)
            line(cam.left+i*z,cam.top,cam.left+i*z,cam.top+mh,0x244148);
        for (int j=0;j<t.height();j+=4)
            line(cam.left,cam.top+j*z,cam.left+mw,cam.top+j*z,0x244148);
        for (int i=0;i<t.width();++i) for (int j=0;j<t.height();++j) {
            float x=cam.left+z*i,y=cam.top+z*j;
            if (t.open(i,j)) {
                if ((i*123+j*77)%13==0) box(x+z*.5f,y+z*.3f,2,1,0x335259);
                continue;
            }
            const auto tint=((i*5+j*17)%7<3)?0x52616a:0x4c5b62;
            box(x,y,z,z,0x101f26);
            box(x,y,z-1,z-2,tint);
            if (t.open(i,j-1)) box(x,y,z-1,2,0x91a1a0);
            if (t.open(i+1,j)) box(x+z-2,y,2,z-1,0x293f48);
            if (z>=16) line(x+2,y+z*.5f,x+z*.4f,y+2,0x61717a);
        }
        box(0,0,float(width),71,panel);
        box(0,height-79.f,float(width),79,panel);
        box(0,70,float(width),1,rule);
        box(0,height-79.f,float(width),1,rule);
        box(20,17,5,36,teal);
        label(38,17,"ATLAS",paper,3);
        label(39,46,"T03.34   /   MOVEMENT",fog);
        const char* names[]={"INFANTRY","LIGHT","HEAVY","MINER"};
        for (int i=0;i<4;++i) {
            box(26+111.f*i,height-63.f,8,8,palette[i]);
            label(42+111.f*i,height-63.f,names[i],paper);
        }
        label(26,height-33.f,"F1 SOLO   F2 100   F3 500   F4 1K   F5 GATES   F6 PASS   F7 MAP     N NEXT   R RESET   SPACE PAUSE   TAB SPEED   L PATHS",fog);
        require(SDL_SetRenderTarget(r,nullptr)); revision=rev;
    }
    void mark(float x,float y,float s,Color c) {
        for (float i:{-1.f,1.f}) for (float j:{-1.f,1.f}) {
            line(x+i*s,y+j*s,x+i*s*.42f,y+j*s,c);
            line(x+i*s,y+j*s,x+i*s,y+j*s*.42f,c);
        }
    }

    int draw(const View& v,int w,int h) {
        const auto& f=v.fleet;
        const auto& m=f.metrics();
        const auto& t=f.terrain();
        Camera cam(t,w,h);
        if (!ground || revision!=v.revision || width!=w || height!=h) {
            width=w; height=h; backdrop(t,cam,v.revision);
        }
        require(SDL_RenderTexture(r,ground.get(),nullptr,nullptr));
        const auto num=[](auto n){return std::to_string(n);};
        const char* names[]={"","ROUTE","COLUMN","CONVOY","STRESS","GATES","PASSING","CUSTOM"};
        const std::string state=v.paused?"PAUSED":f.done()?"ARRIVED":f.holding()?"HOLD":"RUNNING";
        auto badge=[&](float x,const char* title,std::string value,Color c) {
            label(x,15,title,fog); label(x,33,value,c,2);
        };
        const float space=(w-220.f)/6;
        badge(220,"FIELD",names[v.mode],paper);
        badge(220+space,"SEED",num(v.seed),fog);
        badge(220+2*space,"ACTIVE",num(m.moving),teal);
        badge(220+3*space,"PARKED",num(m.arrived)+"/"+num(f.units().size()),paper);
        badge(220+4*space,"YIELDS",num(m.yields),amber);
        badge(220+5*space,"STATE",state,f.holding()?red:green);
        float z=cam.zoom;
        if (v.paths) {
            auto& route=f.route();
            for (std::size_t i=1;i<route.size();++i) {
                auto a=route[i-1],b=route[i];
                line(cam.x(a.x),cam.y(a.y),cam.x(b.x),cam.y(b.y),green);
                box(cam.x(b.x)-2,cam.y(b.y)-2,5,5,amber);
            }
            for (const auto& car:f.units()) if (car.moving())
                line(cam.x(car.start.x),cam.y(car.start.y),cam.x(car.end.x),cam.y(car.end.y),0x45777a);
        }
        int visible=0;
        for (int i=0;i<int(f.units().size());++i) {
            auto& car=f.units()[i];
            auto p=f.pose(i);
            float x=cam.x(p.x),y=cam.y(p.y);
            const auto c=car.group?red:palette[int(car.kind)];
            float a=std::max(1.5f,std::min(17.f,z*car.radius()/32.f));
            float u=float(std::cos(p.angle)),b=float(std::sin(p.angle));
            if (x<0 || x>=w || y<0 || y>=h) continue;
            ++visible;
            box(x-a-1,y-a,2*a+2,2*a+2,ink);
            box(x-a,y-a,2*a,2*a,c);
            if (a>3) {
                box(x-a*.54f,y-a*.57f,a*1.08f,a*1.16f,panel);
                if (car.kind!=Kind::infantry) {
                    box(x-a*.45f,y-a*.34f,a*.9f,a*.68f,c);
                    line(x,y,x+u*a*1.36f,y+b*a*1.36f,paper);
                }
            } else box(x+u*a-1,y+b*a-1,2,2,paper);
            if (i==v.selected) mark(x,y,a+5,paper);
        }
        for (int g=0;g<2;++g) {
            auto p=f.target(g);
            if (p.x<0) continue;
            float x=cam.x(p.x),y=cam.y(p.y);
            auto c=g?red:amber;
            mark(x,y,std::max(8.f,z*.57f),c);
            line(x,y,x,y-17,c); box(x,y-18,11,6,c);
        }
        if (v.hover.x>=0 && v.hover.y>=0 && v.hover.x<t.width() && v.hover.y<t.height()) {
            auto p=centre(v.hover.x,v.hover.y);
            mark(cam.x(p.x),cam.y(p.y),std::max(4.f,z/2),t.open(v.hover.x,v.hover.y)?teal:red);
        }
        std::string status="RMB RALLY   CTRL + RMB WALL   S STOP";
        if (v.mode==5) status="G UPPER GATE   H LOWER GATE";
        if (v.mode==6) status="SHIFT + RMB SECOND ORDER";
        if (v.selected>=0) {
            const auto& a=f.units()[v.selected];
            status="ID "+num(v.selected+1)+"   WAIT "+num(a.wait)+"   MAX "+num(a.longest)+" TICKS";
        }
        label(484,h-63.f,v.timeout?v.message:status,v.timeout?amber:teal);
        label(w-154.f,h-63.f,num(v.speed)+"X  /  "+num(m.ticks)+" TICKS",paper);
        return visible;
    }
};
}

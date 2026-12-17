#include "art.hpp"

#include <algorithm>
#include <bit>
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
    void vehicle(Point p, double angle, bool chosen, bool hot) {
        const double tile = s.view.pixelsPerCell*(s.fleet() ? .78 : 1.0);
        const Rect body{p.x-tile*0.5,p.y-tile*0.5,tile,tile};
        auto* t = art.rover.get();
        require(SDL_SetTextureColorMod(t,65,40,35));
        image(t,{body.left+tile*.07,body.top+tile*.11,tile,tile},angle);
        require(SDL_SetTextureColorMod(t,255,255,255));
        image(t,body,angle);
        if (chosen || hot) {
            crosshair(p,tile*.54,ink);
            crosshair(p,tile*.50,hot?ice:mint);
        }
    }
    void fog(Point origin,double pitch,bool miniature) {
        require(SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND));
        for (int y=0;y<17;++y) for (int x=0;x<30;++x) {
            const auto light = s.squad->light({x,y});
            if (light==ux::Light::visible) continue;
            const double left = std::round(origin.x+pitch*x);
            const double top = std::round(origin.y+pitch*y);
            const Rect q{left,top,std::round(origin.x+pitch*(x+1))-left,
                                 std::round(origin.y+pitch*(y+1))-top};
            if (light==ux::Light::unknown) {
                fill(q,0x142932);
                if (!miniature) {
                    const double d = pitch*.06;
                    fill({left,top,d,d},0x31505b);
                }
            } else {
                const auto area = rect(q);
                require(SDL_SetRenderDrawColor(r,8,24,37,154));
                require(SDL_RenderFillRect(r,&area));
            }
        }
        require(SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE));
    }
    void teamField(Point origin,double tile) {
        // Lane markings and posts belong to the map, below the visibility layer.
        for (int x=8;x<=19;++x) {
            const auto at = s.screen({x+0.25,8.5});
            fill({at.x,at.y,tile*.5,tile*.06},0xe8b97c);
        }
        fog(origin,tile,false);
        const auto& team = *s.squad;
        if (const auto* plan=s.fleet()) {
            const auto center=s.screen({traffic::gate.x+.5,traffic::gate.y+.5});
            const double x=center.x, y=center.y;
            for (int side : {-1,1}) {
                const double row=y+side*tile*.52;
                fill({x-tile*.46,row-tile*.08,tile*.92,tile*.16},ink);
                fill({x-tile*.32,row-tile*.04,tile*.64,tile*.08},plan->closed()?coral:mint);
            }
            if (plan->closed()) {
                fill({x-tile*.25,y-tile*.45,tile*.5,tile*.9},ink);
                for (int n=-2;n<=2;++n)
                    fill({x-tile*.19,y+tile*(n*.17-.05),tile*.38,tile*.1},coral);
            }
        }
        for (unsigned i=0;i<team.slots();++i) {
            if (const auto* work=team.dispatch(); work && work->pending() &&
                (!work->rolling() || (work->affected()!=team.activeMask() && (work->affected() & ux::bit(i))))) continue;
            if (!(team.selection() & ux::bit(i))) continue;
            // Dense selections show one route. Smaller selections and the
            // hovered member retain individual waypoints and labels.
            if (team.slots()==traffic::column && std::popcount(team.selection())>6 &&
                i!=lead() && !(s.pending.pick(s.cursor)&ux::bit(i))) continue;
            const auto& path = team.rover(i).path;
            for (Cell c : path) {
                if (team.light(c)==ux::Light::unknown) continue;
                const auto p = s.screen({c.x+0.5,c.y+0.5});
                fill({p.x-tile*.055,p.y-tile*.055,tile*.11,tile*.11},0xffeca5);
            }
            if (!path.empty()) {
                const auto c = path.back();
                crosshair(s.screen({c.x+0.5,c.y+0.5}),tile*.46,gold);
            }
        }
        if (const auto* work=team.dispatch(); work && work->pending() && work->target()) {
            const auto c=*work->target();
            crosshair(s.screen({c.x+.5,c.y+.5}),tile*.54,gold);
        }
        if (const auto c=s.pending.contact) marker(*c,"X",0xff90e2);
    }
    void scout(const ux::Image& unit,bool chosen,bool hot) {
        const auto p=unit.center;
        const double tile=s.view.pixelsPerCell;
        if (chosen || hot) {
            SDL_FPoint ring[41];
            for (int i=0;i<=40;++i) {
                const double angle=i*std::acos(-1.0)/20;
                ring[i]={float(p.x+std::cos(angle)*tile*.37),
                         float(p.y+std::sin(angle)*tile*.163)};
            }
            color(ink);
            require(SDL_RenderLines(r,ring,41));
            for (auto& q:ring) q.y-=float(std::max(1.,s.scale));
            color(hot?ice:mint);
            require(SDL_RenderLines(r,ring,41));
        }
        const auto src=infantryClip(unit.feet);
        const double u=tile/52;
        const auto dst=rect({p.x-32*u,p.y-52*u,64*u,72*u});
        require(SDL_RenderTexture(r,art.scout.get(),&src,&dst));
    }

    unsigned lead() const {
        return s.squad->selection()?unsigned(std::countr_zero(s.squad->selection())):0u;
    }
    void gaitBar() {
        constexpr const char* names[]{"N","NE","E","SE","S","SW","W","NW"};
        const auto id=lead();
        const auto foot=s.squad->feet(id,s.smooth);
        const auto active=foot.walking();
        const auto dir=names[foot.facing];
        const auto tag=active?(foot.slot<=3?"L":"R"):foot.slot?"IDLE":"REST";
        text(1094,401,std::to_string(id+1)+" "+dir,1.6,ice);
        text(1148,401,tag,1.45,active?mint:faint);
        for (unsigned i=0;i<6;++i)
            box(1190+13*i,401,10,10,active && foot.slot==i+1?(i<3?mint:gold):edge);
    }

    void teamOverlay() {
        const auto hot = s.dragging || s.selecting ? 0u : s.pending.pick(s.cursor);
        for (const auto& image : s.pending.images) {
            const auto id = ux::bit(image.slot);
            const bool foot=s.squad->infantry();
            if (foot) scout(image,(s.squad->selection()&id)!=0,(hot&id)!=0);
            else vehicle(image.center,image.degrees,(s.squad->selection()&id)!=0,(hot&id)!=0);
            const auto* work=s.squad->dispatch();
            const bool rerouting=work && work->rolling() && work->affected()!=s.squad->activeMask() &&
                (work->affected() & id);
            if (s.squad->slots()==traffic::column && !rerouting && !(hot&id) &&
                (!(s.squad->selection()&id) || std::popcount(s.squad->selection())>6)) continue;
            const double u=s.scale;
            const auto p=image.center;
            const double y=p.y-s.view.pixelsPerCell*(foot?.93:.5)-16*u;
            const double half=(image.slot>=9?11:7)*u;
            fill({p.x-half,y,half*2,14*u},ink);
            label({p.x-half+3.5*u,y+2*u},std::to_string(image.slot+1),1.4*u,rerouting?gold:mint);
        }
        if (!s.selecting) return;
        const double x = std::min(s.anchor.x,s.cursor.x)*s.view.dpi.x;
        const double y = std::min(s.anchor.y,s.cursor.y)*s.view.dpi.y;
        const double w = std::abs(s.anchor.x-s.cursor.x)*s.view.dpi.x;
        const double h = std::abs(s.anchor.y-s.cursor.y)*s.view.dpi.y;
        if (std::hypot(w,h)<=4*s.scale) return;
        const Rect area{x,y,w,h};
        const auto dest=rect(area);
        require(SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND));
        require(SDL_SetRenderDrawColor(r,72,240,204,45));
        require(SDL_RenderFillRect(r,&dest));
        require(SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE));
        frame(area,mint);
    }
    void teamInfo() {
        const auto& team = *s.squad;
        const auto mask = team.selection();
        text(1160,250,"TEAM "+std::to_string(std::popcount(mask)),2,ice);
        std::string note(s.status);
        if (s.fleet() && s.fleet()->adjusted() && note=="EN ROUTE") note="ADJUSTED";
        const bool rolling=team.dispatch() && team.dispatch()->rolling();
        if (team.splitIn() && note=="EN ROUTE") note="SPLIT IN "+std::to_string(team.splitIn());
        if (rolling) note=team.dispatch()->affected()==team.activeMask()?"EXTENDING":"REROUTING";
        text(1160,276,note,1.45,rolling || note=="PLANNING"?gold:s.rejected?coral:mint);
        if (team.infantry() && !team.dispatch()->pending()) gaitBar();
        else if (const auto* work=team.dispatch()) {
            text(1094,401,"P",1.6,mint);
            text(1112,401,std::to_string(team.budget()),1.6,team.budget()==traffic::Dispatch::inspectBudget?gold:ice);
            text(1160,401,"NODES",1.4,faint);
            text(1215,401,std::to_string(work->expanded()),1.6,work->pending()?gold:mint);
        }
        const bool large=team.slots()>ux::count;
        const bool dense=team.slots()==traffic::column;
        for (unsigned i=0;i<team.slots();++i) {
            const double x = 1094+(dense?22*(i%8):large?29*(i%6):44*i);
            const double y = dense?304+21*(i/8):large?307+27*(i/6):311;
            const double w = dense?19:large?26:38, h = dense?16:large?21:28;
            const bool chosen = (mask & ux::bit(i))!=0;
            const bool changing=rolling && (team.dispatch()->affected() & ux::bit(i));
            box(x,y,w,h,changing?gold:chosen?mint:edge);
            if (s.fleet() && s.fleet()->lane(i).wait) box(x,y+h+1,w,3,gold);
            const double font=dense?1.35:large?1.55:2;
            text(x+w*.5-(i>=9?5.5:2.5)*font,y+h*.5-3.5*font,
                 std::to_string(i+1),font,chosen || changing?ink:ice);
        }
        text(1094,dense?373:366,"GROUPS",1.5,faint);
        for (unsigned n=1;n<=10;++n) {
            const auto group=team.group(n%10);
            text(1158+10*(n-1),dense?373:366,std::to_string(n%10),1.4,
                 group ? (group==mask?mint:gold) : edge);
        }
    }
    void battlefield() {
        const auto& v = s.view;
        const double tile = v.pixelsPerCell, unit = s.scale;
        SDL_Rect clip{int(std::round(v.content.left)),int(std::round(v.content.top)),
                      int(std::round(v.content.width)),int(std::round(v.content.height))};
        require(SDL_SetRenderClipRect(r,&clip));
        const auto origin = s.screen({0,0});
        image(art.terrain.get(),{origin.x,origin.y,tile*v.map.width,tile*v.map.height});
        if (s.squad) teamField(origin,tile);
        for (const auto cell : s.sim.world().route()) {
            const auto p = s.screen({cell.x+0.5,cell.y+0.5});
            const double d = tile*0.07;
            fill({p.x-d-unit,p.y-d-unit,2*d+2*unit,2*d+2*unit},0x573b2d);
            fill({p.x-d,p.y-d,2*d,2*d},0xffeda6);
        }
        marker(beaconA,"A",gold);
        marker(beaconB,"B",coral);
        if (const auto* plan=s.fleet()) for (Cell cell:plan->barriers()) {
            if (s.squad->light(cell)==ux::Light::unknown) continue;
            const auto p=s.screen({cell.x+.5,cell.y+.5});
            const double x=p.x,y=p.y;
            fill({x-tile*.45,y-tile*.45,tile*.9,tile*.9},ink);
            for (int i=-1;i<=1;++i) {
                fill({x-tile*.38,y+tile*(.24*i-.08),tile*.76,tile*.16},coral);
                fill({x-tile*.12,y+tile*(.24*i-.08),tile*.24,tile*.16},ice);
            }
        }
        if (auto dest = s.sim.destination())
            crosshair(s.screen({dest->x+0.5,dest->y+0.5}),tile*0.49,gold);
        if (s.rejected)
            crosshair(s.screen({s.rejected->x+0.5,s.rejected->y+0.5}),tile*0.49,coral);
        if (!s.dragging) if (auto hover = viewport::pick(v,s.cursor)) {
            const auto p = s.screen({double(hover->x),double(hover->y)});
            const bool unknown = s.squad && s.squad->light(*hover)==ux::Light::unknown;
            const auto& grid=s.fleet()?s.fleet()->navigation():s.sim.world().map();
            if (!s.selecting) frame({p.x,p.y,tile,tile},unknown?faint:(grid.passable(*hover)?ice:coral));
        }
        if (s.squad) teamOverlay();
        else {
            const auto dir=s.sim.direction();
            const double angle=dir.x==1?0:dir.x==-1?180:dir.y==1?90:270;
            vehicle(s.screen(s.sim.center(s.smooth)),angle,true,false);
        }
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
        if (s.squad) {
            fog({m.left,m.top},6*s.scale,true);
            if (auto c=s.pending.contact) blip({c->x+.5,c->y+.5},0xff90e2);
        }
        blip({beaconA.x+0.5,beaconA.y+0.5},gold);
        blip({beaconB.x+0.5,beaconB.y+0.5},coral);
        if (const auto* plan=s.fleet()) for (Cell cell:plan->barriers())
            if (s.squad->light(cell)!=ux::Light::unknown)
                blip({cell.x+.5,cell.y+.5},coral);
        if (s.squad) {
            for (unsigned i=0;i<s.squad->slots();++i)
                blip(s.pending.radar[i],(s.squad->selection() & ux::bit(i)) ? mint : ice);
        } else blip(s.sim.center(s.smooth),mint);
        const auto& v = s.view;
        frame({m.left+v.origin.x*6*s.scale,m.top+v.origin.y*6*s.scale,
               m.width*36*s.scale/v.pixelsPerCell,m.height*36*s.scale/v.pixelsPerCell},ice);
        box(1094,226,172,2,edge);
        box(1094,244,54,54,ink);
        if (s.squad && s.squad->infantry()) {
            const auto src=infantryClip(s.squad->feet(lead(),s.smooth));
            const auto dst=rect(s.pixels({1095,244,52,58.5}));
            require(SDL_RenderTexture(r,art.scout.get(),&src,&dst));
        } else image(art.rover.get(),s.pixels({1097,247,48,48}));
        if (s.squad) teamInfo();
        else {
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
        }
        box(1094,390,172,2,edge);
        button(sendA,"A","GO TO A",gold);
        button(sendB,"B",s.squad?"GO TO B":"TEST B",coral);
        button(stopButton,"S","STOP",ice);
        button(homeButton,"F","FIT MAP",mint);
    }
    void hud() {
        box(0,0,1280,54,ink);
        box(0,52,1280,2,edge);
        for (int j=0;j<3;++j) box(20+j*9,23-j*5,6,14+j*5,mint);
        const bool boots=s.squad && s.squad->infantry();
        text(64,17,boots?"INFANTRY":s.squad?"RELAY PASS":"CANYON PASS",3,ice);
        text(296,21,s.fleet()?"T03.30 ["+std::to_string(s.roster)+"]":s.squad?"UX01":"T01",1.85,faint);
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
        if (const auto* plan=s.fleet()) {
            const auto hotkey=[&](double x,std::string_view key,std::string_view action,Uint32 tint) {
                text(x,687,key,1.9,tint);
                text(x+12*static_cast<double>(key.size())+8,687,action,1.9,ice);
            };
            hotkey(18,"X","24",gold);
            hotkey(94,"Z","BLOCKS",gold);
            hotkey(234,"G",plan->closed()?"SHUT":"OPEN",mint);
            hotkey(330,"F7",boots?"CARS":"INFANTRY",mint);
            if (plan->barriers().empty()) {
                hotkey(475,"SPACE","PAUSE",mint);
                hotkey(636,"R","RESET",mint);
                hotkey(742,"F5",s.roster==traffic::size?"12 UNITS":"4 UNITS",mint);
            } else {
                hotkey(475,"CTRL+RMB","EDIT",gold);
                hotkey(684,"BACKSPACE","CLEAR",mint);
            }
            hotkey(892,"F6","SAVE",gold);
            hotkey(1012,"F9","LOAD",gold);
            hotkey(1141,"ESC","EXIT",faint);
            if (!s.notice.empty()) {
                const double width=12*static_cast<double>(s.notice.size())+42;
                const auto tint=s.noticeError?coral:mint;
                box(18,72,width,38,ink);
                box(18,72,4,38,tint);
                text(40,84,s.notice,2,tint);
            } else if (!plan->barriers().empty() && plan->count()!=traffic::column) {
                box(18,72,363,55,ink);
                box(18,72,4,55,coral);
                text(34,83,"BARRIERS  "+std::to_string(plan->barriers().size()),1.85,coral);
                text(207,83,"REV  "+std::to_string(s.squad->dispatch()->version()),1.85,faint);
                text(34,106,plan->state()==traffic::State::held?
                     "CLEAR A PATH TO RESUME":"CTRL+RMB   ADD OR REMOVE",1.68,ice);
            } else if (plan->count()==traffic::column) {
                const auto& team=*s.squad;
                const unsigned passed=team.crossed(),waiting=team.queued();
                box(18,72,360,52,ink);
                text(30,83,"PASSED "+std::to_string(passed)+"/24",1.7,mint);
                text(166,83,"WAIT "+std::to_string(waiting),1.7,waiting?gold:ice);
                text(265,83,"PEAK "+std::to_string(team.longestWait()),1.7,ice);
                for (unsigned i=0;i<traffic::column;++i)
                    box(30+i*14,105,12,6,i<passed?mint:edge);
            }
            return;
        }
        text(20,687,"RMB",2,mint); text(70,687,"MOVE",2,ice);
        text(163,687,"MMB",2,mint); text(213,687,"DRAG",2,ice);
        text(314,687,"CTRL+WHEEL",2,mint); text(450,687,"ZOOM",2,ice);
        text(568,687,"SPACE",2,mint); text(643,687,"PAUSE",2,ice);
        text(778,687,"R",2,mint); text(806,687,"RESET",2,ice);
        if (s.squad) { text(888,687,"F4",2,mint); text(925,687,"T03.30",2,ice); }
        text(1024,687,"F2",2,mint); text(1061,687,s.squad?"T01":"T03.30",2,ice);
        text(1170,687,"ESC",2,faint); text(1220,687,"EXIT",2,ice);
    }
};
} // namespace

void draw(SDL_Renderer* renderer, const Art& art, Scene& scene) {
    if (scene.squad) scene.pending = scene.squad->compose(scene.view,scene.smooth);
    Paint p{renderer,art,scene};
    p.color(0x070f14);
    require(SDL_RenderClear(renderer));
    p.battlefield();
    p.sidebar();
    p.hud();
}
} // namespace wi::client

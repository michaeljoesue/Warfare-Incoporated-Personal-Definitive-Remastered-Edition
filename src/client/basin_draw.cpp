#include "basin_view.hpp"
#include "canvas.hpp"
#include "software_field.hpp"
#include "yard_sample.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
namespace wi::basin::ui {
namespace {
using wi::ui::Canvas;
using wi::ui::Color;
using std::to_string;
constexpr Color ink=0x0c181f,slate=0x162c34,edge=0x29434a,muted=0x9eb9ba,
    paper=0xf7eed5,gold=0xfeb55d,blue=0x63e4c6,red=0xff8172,light=0x6acbed;
const char* factionName(const World& w,int side) {
    return sideName(w,side);
}
void outline(Canvas& c,float u,float v,float w,float h,Color color) {
    c.line(u,v,u+w,v,color); c.line(u,v+h,u+w,v+h,color);
    c.line(u,v,u,v+h,color); c.line(u+w,v,u+w,v+h,color);
}
void meter(Canvas& c,float x,float y,float w,int value,int top,Color color) {
    c.box(x,y,w,5,ink);
    if (top>0 && value>0) c.box(x,y,w*std::min(top,value)/top,5,color);
}
void button(Canvas& c,float x,float y,float w,float h,const std::string& label,Color bg,Color fg,int scale=1) {
    c.box(x,y,w,h,bg);
    c.label(x+w*.5f-float(label.size())*4*scale,y+h*.5f-4*scale,label,fg,scale);
}
std::string job(int k) { return spec[k].name; }
std::string timeText(int t) {
    t=t*2/25; return to_string(t/60)+(t%60<10?":0":":")+to_string(t%60);
}
// A temporary marker for the live resource count, independent of sprite packs.
void oreMarker(Canvas& c,float x,float y,int p,int amount) {
    const int pieces=amount>=40?3:amount>=20?2:1;
    const int style=(p*71+col(p)*row(p)*19+p*p*3)%509;
    for (int j=0;j<pieces;++j) {
        const float u=x+12+(j-(pieces-1)*.5f)*8+(style+j)%3-1;
        const float v=y+18+(style+j*5)%7;
        const int h=7+(style+7*j)%9;
        c.box(u,v-h+4,8,float(h),0x23647c);
        c.box(u+2,v-h,5,float(h+2),0x58b7d1);
        c.box(u+3,v-h-2,3,5,0xcff4ec);
        c.line(u+3,v-h+3,u+3,v,0x94e5e1);
    }
}
std::vector<SDL_FRect> terrain(Canvas& c,View& v) {
    std::vector<SDL_FRect> shroud;
    const auto base=v.base(),from=v.toMap(ox,oy),to=v.toMap(ox+v.mapW(),oy+v.mapH());
    const SDL_FRect bounds{base.x,base.y,float(width*tile),float(height*tile)};
    const SDL_FRect visible{from.x,from.y,to.x-from.x,to.y-from.y};
    const bool packed=v.lighting7.terrain(c.r,v,true);
    bool ok=v.ground.draw(c.r,v.world,bounds,v.biome,visible,packed,v.lighting7.options.ground());
    if (packed) {
        wi::ui::require(v.lighting7.terrain(c.r,v,false));
        if (!ok) ok=v.ground.draw(c.r,v.world,bounds,v.biome,visible,false,v.lighting7.options.ground());
    }
    wi::ui::require(ok);
    const int x0=std::max(0,int((from.x-base.x)/tile)),x1=std::min(width-1,int((to.x-base.x)/tile));
    const int y0=std::max(0,int((from.y-base.y)/tile)),y1=std::min(height-1,int((to.y-base.y)/tile));
    for (int j0=y0;j0<=y1;++j0) for (int i0=x0;i0<=x1;++i0) {
        const int p=cell(i0,j0);
        const float x=base.x+tile*i0,y=base.y+tile*j0;
        if (!v.world.known(v.side,p)) {
            // Cover unexplored ground after lighting, with a sharp edge
            // independent of the resolution of the filtered light maps.
            const int first=i0;
            while (i0<x1 && !v.world.known(v.side,cell(i0+1,j0))) ++i0;
            shroud.push_back({x,y,float((i0-first+1)*tile),float(tile)});
            continue;
        }
        if (!v.world.visible(v.side,p)) {
            c.box(x,y,32,32,0x091520,168);
            continue;
        }
        if (const int amount=v.world.ore[p]) oreMarker(c,x,y,p,amount);
    }
    return shroud;
}
// Further than some pixels outside the part of the map on screen.
bool off(const View& v,float x,float y,float margin) {
    const auto from=v.toMap(ox,oy),to=v.toMap(ox+v.mapW(),oy+v.mapH());
    return x<from.x-margin || y<from.y-margin || x>to.x+margin || y>to.y+margin;
}
void scars(Canvas& c,const View& v) {
    for (const auto& m:v.world.scars) {
        const int p=cell(m.x/32,m.y/32);
        if (!v.world.known(v.side,p)) continue;
        const float x=v.base().x+m.x,y=v.base().y+m.y;
        if (off(v,x,y,64)) continue;
        if (!v.showArt || !v.art.show(c.r,symbol,3+m.kind,0,x,y,0))
            for (int i=-1;i<2;++i) c.box(x-6-m.kind*3,y+i*(3+m.kind),12.f+m.kind*6,2.f+m.kind,0x3a322a);
    }
}
// Temporary art follows the same simulation clocks as the private packs.
// Pixel positions here belong only to the built-in drawings.
void fixture(Canvas& c,const View& v,float x,float y,float w,float h,Color color,float level) {
    c.box(x,y,w,h,ink);
    if (level<=0) return;
    const auto bounds=c.box(x,y,w,h,color,Uint8(std::min(level,1.f)*255+.5f));
    // The simulation already dimmed this lamp. Leave the casing and ground
    // under ambient light, just as for the textured building masks.
    if (v.art.darkness>0) v.art.nightMasks.push_back({{},bounds});
}
void fan(Canvas& c,float x,float y,float radius,float angle) {
    c.box(x-radius-1,y-radius-1,2*radius+2,2*radius+2,ink);
    for (int i=0;i<5;++i) {
        const float a=angle+i*1.25663706f;
        const float dx=std::cos(a)*radius,dy=std::sin(a)*radius;
        c.line(x,y,x+dx,y+dy,muted);
        c.line(x+1,y,x+dx+1,y+dy,0x768e96);
    }
    c.box(x-2,y-2,4,4,slate);
}
void machinery(Canvas& c,const View& v,const Actor& a,float x,float y) {
    const bool yard=a.kind==hq,live=a.ready() && a.connected(),power=live && !v.art.shortage[a.side];
    const float night=lampLevel(v.art.darkness);
    const GeneratorClock gen(live?v.world.ticks-a.born+double(v.subTick):0.);
    const YardClock crane=yard && live?YardClock::at(v.world,a,v.subTick):YardClock{};
    const int blink=yard?crane.blink:gen.blink,cool=yard?crane.cool:gen.cool;
    const float beacon=live?night*GeneratorClock::beacon(blink):0;
    const float door=power && (yard || !a.damagedAppearance())?GeneratorClock::entrance(cool):0;
    const float w=a.def().w*32.f,h=a.def().h*32.f;
    if (yard) {
        for (int i=0;i<3;++i) fan(c,x+29+i*35,y+24,10,-crane.fan*.20943951f);
        c.box(x+20,y+45,88,56,ink);
        c.box(x+25,y+49,78,48,0x384852);
        const float u=x+26+35*(1-std::cos(crane.work*.017453293f));
        c.box(x+17,y+40,94,4,muted);
        c.box(u,y+42,6,33,slate);
        c.box(u-2,y+72,10,5,gold);
        if (crane.welding()) {
            fixture(c,v,u,y+78,5,5,paper,1.f);
            for (int i:{-1,1}) c.line(u+2,y+80,u+2+i*(4+crane.work%6),y+87,light);
        }
    } else {
        fan(c,x+32,y+26,17,gen.rotor*.10471976f);
    }
    for (int sign:{-1,1}) {
        fixture(c,v,x+w/2+sign*(w/2-9)-2,y+8,4,4,0xff3425,beacon);
        fixture(c,v,x+w/2+sign*(w/2-12)-3,y+h-16,6,4,gold,power?night:0);
        fixture(c,v,x+w/2+sign*10-2,y+h-14,4,4,light,door);
    }
}
void quarters(Canvas& c,const View& v,const Actor& a,float x,float y) {
    const auto clock=a.connected()?BarracksClock::at(v.world,a,v.subTick):BarracksClock{};
    const bool power=a.ready() && a.connected() && !v.art.shortage[a.side];
    const float night=lampLevel(v.art.darkness);
    for (int i:{7,63}) {
        c.box(x+i,y+13,26,58,0x34484e);
        for (int j=0;j<4;++j)
            fixture(c,v,x+i+4,y+18+13*j,18,6,light,power && i==7 && clock.frame>=0?1.f:0.f);
    }
    c.box(x+31,y+13,34,65,ink); c.box(x+34,y+16,28,48,0x35645c);
    c.box(x+36,y+34,24,8,paper); c.box(x+44,y+26,8,24,paper);
    c.box(x+38,y+60,24,20,ink);
    const float shutter=11*(1-clock.opening());
    if (shutter>0) {
        c.box(x+39,y+61,shutter,18,muted);
        c.box(x+61-shutter,y+61,shutter,18,muted);
    }
    fixture(c,v,x+39,y+56,22,3,gold,power?night:0);
    fixture(c,v,x+33,y+70,4,6,0x80eeff,a.ready() && a.connected()?clock.reader():0);
}
void fallback(Canvas& c,const View& v,const Actor& a,float x,float y,Color color) {
    const float clock=v.world.ticks+v.subTick;
    const int k=a.kind;
    const float w=32.f*a.def().w,h=32.f*a.def().h;
    if (k<hrc) {
        if (k<eagle) {
            const float aim=(a.dir-2)*.785398163f;
            const float dx=std::cos(aim),dy=std::sin(aim);
            const bool moving=a.next>=0 || a.exitFrom>=0;
            const float stride=moving?std::sin(clock*.93f)*4:0;
            const float bob=moving?std::abs(stride)*.45f:std::sin(clock*.14f);
            for (int sign:{-1,1}) {
                const float side=sign*4.f;
                c.box(x+13+sign*stride*dx-dy*side,y+20+sign*stride*dy+dx*side,6,6,ink);
                c.box(x+14+sign*stride*dx-dy*side,y+20+sign*stride*dy+dx*side,4,4,muted);
            }
            const float cx=x+16,cy=y+14-bob;
            c.box(cx-8,cy-4,16,13,ink); c.box(cx-6,cy-3,12,10,color);
            c.box(cx-5,cy-9,10,8,slate); c.box(cx-4,cy-9,8,3,color);
            c.box(cx+dx*3-3,cy+dy*3-6,6,3,paper);
            const float barrel=(k==trooper?15.f:12.f)-a.flash;
            const float ex=cx+barrel*dx,ey=cy+barrel*dy;
            for (int i=-1;i<=1;++i) c.line(cx,cy+i,ex,ey+i,i?ink:muted);
            if (k==raider) c.box(ex-2,ey-2,5,5,gold);
            else if (a.flash) c.box(ex-2,ey-2,5,5,a.flash==3?paper:gold);
        } else {
            c.box(x+2,y+6,28,22,ink); c.box(x+5,y+7,22,18,0x596b68);
            c.box(x+6,y+8,20,4,color); c.box(x+6,y+20,20,4,color);
            if (k==bullpup || k==dominion) {
                c.box(x+8,y+9,15,14,ink); c.label(x+12,y+12,k==bullpup?"B":"D",gold);
            } else {
                const float angle=turreted(k)?(a.turret-4)*.392699082f:(a.dir-2)*.785398163f;
                for (int j=0;j<3;++j) c.line(x+16,y+15+j,x+16+17*std::cos(angle),y+15+j+17*std::sin(angle),j==1?paper:ink);
                c.box(x+10,y+10,12,12,ink); c.label(x+12,y+12,std::string(1,a.def().name[0]),color);
            }
        }
        return;
    }
    c.box(x+1,y+1,w-2,h-2,0x282827);
    c.box(x+3,y+2,w-6,h-9,0x52646b);
    c.box(x+3,y+2,w-6,4,color);
    if (k==wall) { c.box(x+5,y+8,22,13,0x98a19c); return; }
    for (int i=0;i<a.def().w;++i) {
        const float u=x+32*i;
        c.box(u+6,y+10,20,h-24,0x253c42);
        for (float j=0;j<h-28;j+=6) c.box(u+7,y+11+j,18,3,0x708182);
    }
    if (k==gatling || k==rocket) {
        c.box(x+9,y+7,14,16,ink); c.label(x+12,y+11,k==rocket?"R":"G",gold);
    } else if (k==generator || k==hq) machinery(c,v,a,x,y);
    if (k==hrc) {
        quarters(c,v,a,x,y);
    } else if (k==vts) {
        c.box(x+15,y+9,66,45,ink);
        for (int j=0;j<4;++j) c.box(x+19,y+13+6*j,58,4,0x879795);
        for (int i=0;i<8;++i) c.box(x+17+i*8,y+36,5,4,gold);
        c.box(x+39,y+14,18,6,0x465b5c);
    } else if (k==processor) {
        for (int i:{11,60}) {
            c.box(x+i,y+5,23,37,ink); c.box(x+i+3,y+8,17,31,0x727f80);
            c.box(x+i+4,y+11,14,7,light); c.box(x+i+5,y+21,5,16,0x9fb3ad);
        }
        c.box(x+36,y+28,22,19,ink); c.box(x+37,y+27,20,3,gold);
    } else if (k==warehouse) {
        for (int i:{7,33}) for (int j:{10,26}) {
            c.box(x+i,y+j,23,14,ink); c.box(x+i+2,y+j+2,19,10,0xa8794d);
            c.box(x+i+6,y+j+2,3,10,0xeac388);
        }
    }
}
// Ruins and placement previews take the same route, including Dominion deployment.
void structurePose(Canvas& c,const View& v,int k,float x,float y,int side,bool ghost,int facing=-1) {
    const auto& art=v.art;
    const int state=ghost?0:2;
    const bool power=ghost && !art.shortage[side];
    auto* masks=ghost?nullptr:&art.nightMasks;
    if (v.showArt) {
        if (ghost) {
            Actor site{};
            site.id=1; site.kind=k; site.facing=v.placementFacing(); site.hp=spec[k].hp; site.side=side; site.born=v.world.ticks;
            if (v.lighting7.object(c.r,v,site,x,y,true)) return;
        }
        if (k==hrc && art.barracks.draw(c.r,x,y,v.world.banner[side],state,{},art.darkness,power,false,ghost,masks)) return;
    }
    if (ghost) {
        Actor preview;
        preview.kind=k; preview.side=side; preview.facing=v.placementFacing();
        fallback(c,v,preview,x,y,factionColor[v.world.banner[side]]);
    } else {
        const auto& shape=footprint(k,facing);
        const float w=32.f*shape.w,h=32.f*shape.h;
        c.box(x+5,y+9,w-10,h-17,0x373737);
        for (int i=0;i<shape.w;++i) {
            c.box(x+8+32*i,y+12+7*(i%2),16,h-38,0x555452);
            c.box(x+10+32*i,y+h-22,12,8,0x25292c);
        }
    }
}
bool drawBodyRaw(Canvas& c,const View& v,const Actor& a,const std::function<void()>& crossing={}) {
    const auto center=v.point(a);
    float x=center.x-16,y=center.y-16;
    if (off(v,x,y,225)) return false;
    const auto& w=v.world;
    Color color=factionColor[v.world.banner[a.side]];
    if (portable(a.kind)) {
        auto shade=[&](int i) {
            const int shift=16-8*i;
            return Uint32(std::min(255.f,actorLight[i]*float((color>>shift)&255)))<<shift;
        };
        color=shade(0)|shade(1)|shade(2);
    }
    const float widthPx=a.def().w*32.f;
    const float mid=x+widthPx*.5f;
    v.art.beat=v.subTick;
    buildFade=portable(a.kind)?1:placement(w,a,v.subTick);
    c.opacity=buildFade;
    const bool relit=v.showArt && v.lighting7.object(c.r,v,a,x,y,false,crossing);
    const bool local=relit || (v.showArt && !(a.kind==vts && a.facing>=0) && v.art.draw(c.r,a,w,x,y));
    if (local && !relit && a.id==v.struck && SDL_GetTicks()<v.struckUntil) {
        v.art.glow=true; v.art.draw(c.r,a,w,x,y); v.art.glow=false;
    }
    if (!local) { VehicleBatch::flush();fallback(c,v,a,x,y,color); }
    if (!relit && a.facing>=0 && rotatable(a.kind)) {
        // The retained flat sprites have one view. Mark the actual door
        // even if no directional material has been installed yet.
        const int dx[]{1,-1,-1,1},dy[]{1,1,-1,-1};
        c.box(mid+dx[a.facing]*(widthPx*.5f-8)-4,
              y+widthPx*.5f+dy[a.facing]*(widthPx*.5f-8)-4,8,8,gold);
    }
    buildFade=1; c.opacity=1;
    if (a.kind==processor && a.operating() && !local) {
        if (const auto* truck=w.get(w.docked(a.id));truck && truck->service) {
            const bool leaving=!truck->cargo && truck->service>=dockIn;
            const float far=leaving?30.f+2*(truck->service-dockIn):80.f-2*truck->service;
            const int door=std::clamp(int(70-far)/4,0,5);
            c.box(x+32,y+29,32,34,ink);
            c.box(x+33,y+29,30,32-6.f*door,muted);
            float slot=y+far-12;
            c.box(x+36,slot,24,22,color); c.box(x+39,slot+2,18,16,slate);
            c.box(x+39,slot+2,18.f*truck->cargo/100,16,light);
            if (truck->service>=dockIn && truck->cargo)
                for (int j=0;j<4;++j) c.box(x+40.f+4*j,y+34.f-(w.ticks+j*5)%20,3,4,light);
        }
    }
    if (a.kind==bullpup && a.timer && valid(a.goal)) {
        const float v0=float(a.timer)/8;
        c.box((v.px(a.goal)+14)*(1-v0)+(x+14)*v0,(v.py(a.goal)+14)*(1-v0)+(y+14)*v0,5,5,light);
    }
    if (!relit && !a.selling() && a.kind==vts && a.n && w.powered(a)) {
        for (int i=0;i<4;++i) c.box(x+28+i*11,y+5,8,3,(w.ticks/3)%4==i?gold:ink);
    }
    if (!local && a.ready() && a.damagedAppearance() && !portable(a.kind) && a.kind!=wall) {
        for (int i=0;i<3;++i) {
            float t=float((w.ticks+i*7)%21);
            c.box(mid+.3f*t,y-t,3+t*.4f,3+t*.4f,i%2?0x766862:0x474449);
        }
    }
    return local;
}
bool drawBody(Canvas& c,const View& v,const Actor& a,const std::function<void()>& crossing={}) {
    if (!portable(a.kind) || (a.exitFrom>=0 && !Relight::specialists)) return drawBodyRaw(c,v,a,crossing);
    return v.lighting7.unit(c.r,v,a,[&]{return drawBodyRaw(c,v,a,crossing);});
}
void indicators(Canvas& c,const View& v,const Actor& a,bool local,bool showHealth) {
    const auto center=v.point(a);
    float x=center.x-16,y=center.y-16;
    if (off(v,x,y,225)) return;
    const auto& w=v.world;
    const bool chosen=std::find(v.selected.begin(),v.selected.end(),a.id)!=v.selected.end();
    const Color color=factionColor[v.world.banner[a.side]];
    const float widthPx=a.def().w*32.f,heightPx=a.def().h*32.f;
    const float mid=x+widthPx*.5f;
    if (chosen) {
        outline(c,x-1,y-1,widthPx+1,heightPx+1,paper);
        int p=a.goal;
        if (const auto* b=w.get(a.target);b && w.seen(v.side,*b)) p=b->pos;
        if (a.action==haul && w.get(a.home)) p=w.get(a.home)->pos;
        if (a.rally>=0) p=a.rally;
        if (valid(p)) {
            float u=mid,q=y+heightPx*.5f;
            for (int j=0;j<=a.stops;++j) {
                if (j) {
                    p=a.route[j-1];
                    if (const auto* b=w.get(a.refs[j-1]);b && w.seen(v.side,*b)) p=b->pos;
                }
                const float endX=v.px(p)+16.f,endY=v.py(p)+16.f;
                for (int i=0;i<24;++i) c.box(u+(endX-u)*i/24,q+(endY-q)*i/24,2,2,j?gold:paper);
                if (!v.showArt || !v.art.show(c.r,targetRing,0,0,endX,endY,false,false,w.ticks/2))
                    outline(c,endX-5,endY-5,10,10,gold);
                u=endX; q=endY;
            }
        }
    }
    const bool barracksArt=a.kind==hrc;
    if (!portable(a.kind) && a.def().w>1 && (!local || chosen) && !barracksArt && (local || (a.kind!=generator && a.kind!=hq))) {
        std::string label=a.def().name;
        if (a.kind==generator) label="GEN";
        if (a.kind==hq) label="YARD";
        if (a.kind==warehouse) label="STORE";
        button(c,mid-4*float(label.size())-4,y+heightPx-19,float(label.size())*8+8,16,label,ink,color);
    }
    const auto strips=factory(a.kind)?factoryStrips(a):
        FactoryStrips{Relight::specialists && a.exitFrom>=0?crossingHealth:-3.f,heightPx-5.f};
    if (showHealth || chosen || a.hp<a.def().hp)
        meter(c,x+3,y+strips.health,widthPx-6,a.hp,a.def().hp,color);
    if (a.kind==bullpup) meter(c,x+2,y+27,28,a.cargo,100,light);
    // Keep the footprint readable even at either transparent endpoint.
    // Frozen orders are retained for accounting, never shown as active work.
    if (a.transition) {
        const auto tint=a.selling()?gold:blue;
        for (int dx:{0,1}) for (int dy:{0,1}) {
            const float u=x+dx*(widthPx-2),v0=y+dy*(heightPx-2);
            c.box(u-6*dx,v0,8,2,tint); c.box(u,v0-6*dy,2,8,tint);
        }
        if (a.selling() || !a.connected()) return;
    }
    // The yard shows no bar. Its building appears when placed.
    if (a.n && a.kind!=hq) meter(c,x+2,y+strips.training,widthPx-4,a.work,duration(a.queue[0]),gold);
    const bool broke=a.recruit<0 && (a.repair || a.n) && w.team[a.side].credits==0;
    const bool power=w.powered(a);
    if (!a.ready() || a.repair || !power || broke) {
        const int icon=!power?0:broke?1:2;
        // Lift status badges above the roof when there is screen room.
        // Anchor them to the inside corner if the roof meets the HUD.
        const bool detailed=local && v.lighting7.mapped(a.id);
        const float badgeX=detailed?x+widthPx-16:mid;
        const float badgeY=detailed && y-34>=v.toMap(ox,oy).y?y-19:y+13;
        if (!a.ready() || !v.showArt || !v.art.show(c.r,symbol,icon,0,badgeX,badgeY,false)) {
            const char* state=!a.ready()?"SITE":broke?"CR":a.repair?"+":"OFF";
            button(c,badgeX-16,badgeY-7,32,14,state,ink,a.repair?blue:gold);
        }
    }
}
// Three passes: ground marks, lit foreground effects, and the signal
// boxes and words, which come after the lighting so the night keeps them
// readable.
enum class Pass { ground,lit,signals };
void effects(Canvas& c,const View& v,Pass pass) {
    const bool ground=pass==Pass::ground;
    const int time=v.world.ticks;
    for (const auto& e:v.world.effects) {
        if (e.start>time) continue;
        const float x=v.px(e.origin)+16.f,y=v.py(e.origin)+16.f;
        const float u=v.px(e.dest)+16.f,t=v.py(e.dest)+16.f;
        if (pass==Pass::signals && e.damage<built) continue;
        if (e.damage==wounded) continue;
        if (e.damage>=built) {
            if (pass!=Pass::signals || !v.world.visible(v.side,e.dest)) continue;
            // A placed building fades in instead. The yard's finished
            // building and infantry show no READY box, only the audio cue.
            if (e.damage==placed || (e.damage==built && (e.kind<=raider || !portable(e.kind)))) continue;
            const auto& d=footprint(e.kind,e.facing);
            const float pulse=float(time-e.start)+v.subTick;
            const float pad=2+pulse*.7f;
            const Color tint=e.damage==salvaged?gold:factionColor[v.world.banner[e.side]];
            outline(c,x-16-pad,y-16-pad,d.w*32+pad*2,d.h*32+pad*2,tint);
            const char* label[]{"READY","CAPTURED","DEPLOYED","SOLD"};
            float line=y-31-pulse,labelX=x-12;
            if (e.damage==built) {
                // Signals outlive the occupant. Only follow the original
                // recruit while it still occupies this visible apron.
                const auto* a=v.world.get(v.world.at(e.origin));
                if (a && a->kind==e.kind && a->side==e.side && a->born==e.start && a->exitFrom>=0) {
                    const auto top=v.toMap(ox,oy);
                    line=readyTextY(y,v.point(*a).y,pulse,top.y);
                    if (a->exitFacing>=0) {
                        const float bay=v.px(a->exitFrom);
                        labelX=readyTextX(x,line>y,bay,bay+tile*footprint(vts,a->exitFacing).w,
                                          top.x,v.toMap(ox+v.mapW(),oy).x);
                    }
                }
            }
            c.label(labelX,line,label[e.damage-built],tint);
            continue;
        }
        const int age=time-e.due;
        if (e.damage==destroyed) {
            if (!v.world.visible(v.side,e.dest)) continue;
            const bool person=e.kind<eagle,building=!portable(e.kind);
            const float cx=u+(footprint(e.kind,e.facing).w-1)*16,cy=t+(footprint(e.kind,e.facing).h-1)*16;
            if (ground) {
                // Bodies and ruins lie under everything that still moves.
                if (v.showArt && person) v.art.once(c.r,e.kind,24,u,t,v.world.banner[e.side],age,true);
                Actor ruin{};
                ruin.kind=e.kind; ruin.facing=e.facing; ruin.side=e.side; ruin.pos=e.dest;
                if (building && v.showArt && v.lighting7.object(c.r,v,ruin,u-16,t-16)) continue;
                if (e.kind==hq || e.kind==generator || e.kind==hrc || (e.kind==vts && e.facing>=0)) {
                    structurePose(c,v,e.kind,u-16,t-16,e.side,false,e.facing);
                } else if (v.showArt && building && e.kind!=wall) {
                    v.art.harmed=v.art.closing=false;
                    v.art.show(c.r,e.kind,2,0,u-16,t-16,v.world.banner[e.side]);
                }
                if ((!v.showArt || !v.art.length(e.kind,24)) && person) {
                    const float drop=std::min(1.f,age*.12f),pivot=cx+(e.side?-1:1)*drop*10;
                    for (int i=-3;i<=3;++i)
                        c.line(cx+i,cy+6,pivot+i,cy-8+14*drop,i==-3 || i==3?ink:factionColor[v.world.banner[e.side]]);
                    c.box(pivot-3,cy-11+14*drop,7,6,muted);
                }
                continue;
            }
            if (person) continue;
            const int clip=building && e.kind!=wall?blast:burst;
            if (v.showArt && v.art.length(clip,0)) {
                v.art.once(c.r,clip,0,cx,building && e.kind!=wall?cy+8:cy,0,age);
                continue;
            }
            const float f=age/(building?18.f:10.f),r=building?36.f:20.f;
            if (f<1) for (int j=0;j<12;++j) {
                const float d=r*(f+.16f)*(j%2?.72f:1.18f),size=2+(1-f)*r*.32f;
                c.box(cx+std::cos(j*2.4f)*d,cy+std::sin(j*2.4f)*d-f*f*24,size,size,
                    f>.6f?0x615554:j%3==0?gold:j%3==1?0xe36a34:paper);
            }
            continue;
        }
        if (ground) continue;
        const int sprite=e.kind==rocket || e.kind==hydra || e.kind==trooper?missile:e.kind==cyclops?shell:
                         e.kind==liberator || e.kind==broadsword?slug:sparks;
        const int facing=(10+int(std::lround(std::atan2(t-y,u-x)*4/3.14159265f)))%8;
        if (age<0) {
            if (!v.world.visible(v.side,e.origin)) continue;
            const float f=std::min(1.f,(time-e.start+v.subTick)/std::max(1,e.due-e.start));
            // Shots leave the muzzle, not the middle of the vehicle.
            const float len=std::max(1.f,std::hypot(u-x,t-y)),muzzle=std::min(14.f,len*.4f);
            const bool painted=v.showArt && v.art.has(e.kind,0);
            const auto tip=v.art.muzzle(e.kind,u-x,t-y);
            const float sx=x+(painted?tip.x:(u-x)*muzzle/len),sy=y+(painted?tip.y:(t-y)*muzzle/len-(turreted(e.kind)?6:2));
            const float xx=sx+(u-sx)*f,yy=sy+(t-sy)*f;
            if (v.showArt && sprite==missile) {
                // One puff every other update, each staying where it was born.
                const int flight=std::max(1,e.due-e.start);
                for (int n=e.start;n<time;n+=2) {
                    const float g=float(n-e.start)/flight;
                    v.art.once(c.r,missile,2,sx+(u-sx)*g,sy+(t-sy)*g,0,time-n);
                }
            }
            const bool turned=sprite==missile;
            if (!v.showArt || !v.art.show(c.r,sprite,0,turned?facing:0,xx,yy,0,false,turned?-1:time-e.start)) {
                c.line(xx-(u-sx)*.12f,yy-(t-sy)*.12f,xx,yy,gold);
                c.box(xx-2,yy-2,5,5,paper);
            }
            continue;
        }
        if (!v.world.visible(v.side,e.dest)) continue;
        // Aim wanders by up to a quarter tile, as it always has.
        const unsigned roll=unsigned(e.from)*2654435761u^unsigned(e.start)*40503u;
        const float cx=u+(int(roll>>9&7)-3)*2.f,cy=t+(int(roll>>13&7)-3)*2.f;
        if (v.showArt && v.art.length(sprite,1)) {
            if (sprite==sparks && v.art.length(dust,0)) v.art.once(c.r,dust,int(roll>>17)%3,cx,cy,0,age);
            else v.art.once(c.r,sprite,1,cx,cy,0,age);
            continue;
        }
        const float f=age/4.f;
        if (f<1) for (int j=0;j<8;++j) {
            const float d=7*(f+.16f)*(j%2?.72f:1.18f),size=2+(1-f)*2.2f;
            c.box(cx+std::cos(j*2.4f)*d,cy+std::sin(j*2.4f)*d,size,size,f>.6f?0x615554:j%3?gold:paper);
        }
    }
}
// A unit only travels two minimap pixels per cell. Distribute its square
// across neighbouring pixels by coverage so a fraction of a pixel is visible.
void movingMarker(Canvas& c,SDL_FPoint at,Color tint,float density,const SoftwareField* pixels) {
    const float x=std::clamp(at.x-miniScale*.5f,float(miniX),float(miniX+(width-1)*miniScale));
    const float y=std::clamp(at.y-miniScale*.5f,float(miniY),float(miniY+(height-1)*miniScale));
    // Work in physical pixels. At fractional UI sizes two logical pixel
    // boxes can otherwise snap to the same pixel and overpaint one another.
    struct Span { float first,length,weight; };
    // Keep the physical width integral but the centre fractional. Otherwise
    // the two partly covered edges vary the visual speed as they cross pixels.
    const float size=std::max(2.f,std::round(miniScale*density));
    auto split=[&](float centre) {
        const float start=centre*density-size*.5f,lo=std::floor(start),fraction=start-lo;
        return std::array<Span,3>{{{lo,1,1-fraction},{lo+1,size-1,1},{lo+size,1,fraction}}};
    };
    const auto xs=split(x+c.offsetX()+miniScale*.5f),ys=split(y+miniScale*.5f);
    for (auto u:xs) for (auto v:ys) {
        const float a=u.weight*v.weight;
        if (a<=0) continue;
        const auto weight=Uint8(std::lround(a*255));
        if (pixels) {
            // At density 1 every subspan is one physical pixel. Reuse
            // the same fractional centre, weights and actor draw order.
            const SDL_Point p{int(u.first),int(v.first)};
            if (SDL_PointInRect(&p,&pixels->clip)) {
                auto& old=pixels->rowAt(p.y)[p.x];
                const auto blend=[&](int shift) {
                    return ((((old>>shift)&255)*(255-weight))/255+(((tint>>shift)&255)*weight)/255)<<shift;
                };
                old=blend(16)|blend(8)|blend(0);
            }
        } else c.box(u.first/density-c.offsetX(),v.first/density,u.length/density,v.length/density,tint,weight);
    }
}
void control(Canvas& c,View& v,Actor* a) {
    const auto& w=v.world;
    const auto g=w.grid(v.side);
    const auto& s=w.team[v.side];
    // The frame covers whatever the map drew past its edges.
    const float W=v.screen.w,H=v.screen.h,right=ox+v.mapW(),low=oy+v.mapH();
    c.box(0,0,W,oy-2,ink); c.box(0,oy-2,ox-2,H-oy+2,ink); c.box(right+2,oy-2,W-right,H-oy+2,ink); c.box(0,low+2,W,H-low,ink);
    for (float n:{1.f,2.f}) outline(c,ox-n,oy-n,v.mapW()+2*n-1,v.mapH()+2*n-1,edge);
    c.box(0,0,W,77,slate);
    button(c,24,20,40,48,"<",edge,paper,2);
    const bool free=v.match.free();
    const auto title=v.match.title();
    const bool brief=title.size()<8;
    c.label(83,brief?19.f:21.f,title,paper,brief?3:1);
    c.label(84,brief?52.f:39.f,free?"SANDBOX   /   NO AI":"SKIRMISH",muted);
    if (!free) c.label(84,55,std::string(sideName(w,v.side))+(w.alliance[v.side]?"  TEAM "+to_string(w.alliance[v.side]):"  SOLO"),gold);
    auto stat=[&](float x,const char* label,std::string value,Color tint) {
        c.label(x,17,label,muted); c.label(x,39,value,tint,2);
    };
    stat(263,"CREDITS / STORAGE",to_string(s.credits)+"/"+to_string(g.storage),gold);
    stat(507,"POWER / LOAD",to_string(g.power)+"/"+to_string(g.load),g.brownout()?red:blue);
    stat(679,"UNITS / BASE",to_string(g.mobiles)+"/"+to_string(g.structures),paper);
    stat(842,"GAME TIME",timeText(w.ticks),paper);
    // From here on in panel coordinates.
    c.move(v.shift(),0);
    const bool review=v.spectator || v.reviewing();
    if (review && !v.spectator) button(c,panel,20,192,48,"ESC RESULTS",gold,ink,2);
    else if (!review) {
        button(c,panel,20,112,48,v.paused?"RUN":"PAUSE",v.paused?gold:edge,v.paused?ink:paper,2);
        button(c,1192,20,72,48,to_string(v.speed)+"X",edge,paper,2);
    }
    if (!free && !v.spectator) {
        c.box(1272,20,144,48,edge);
        for (int i=0;i<w.sides();++i) {
            const bool out=!w.active(i) || (w.sides()==2 && w.result && w.result!=i+1);
            const auto color=out?muted:factionColor[v.world.banner[i]];
            c.box(1282.f+34*i,28,22,6,color);
            c.label(1282.f+34*i,46,out?"OUT":i?(w.allied(0,i)?"ALY":"AI"+to_string(i)):"YOU",paper);
        }
    } else if (!v.spectator) button(c,1272,20,144,48,std::string(factionName(w,v.side))+" F2",factionColor[v.world.banner[v.side]],ink,2);
    if (!review) for (int j=0;j<fieldTabCount;++j)
        button(c,float(panel+fieldTabWidth*j),oy,fieldTabWidth-3,42,fieldTabs[j],j==v.tab?blue:edge,j==v.tab?ink:paper);
    c.box(panel,144,344,437,slate);
    int n=0;
    if (!review) for (const auto& entry:v.items()) {
        const float x=float(panel+n%2*172),y=144.f+(n/2)*58;
        const bool active=entry.k==v.tool,hot=v.x-v.shift()>=x && v.x-v.shift()<x+168 && v.y>=y && v.y<y+54;
        const bool lock=v.tab<2 && w.requirement(v.side,entry.k);
        c.box(x,y,168,54,active?gold:hot?0x32535a:edge);
        c.box(x,y,3,54,active?paper:lock?muted:v.tab>=2?gold:blue);
        if (entry.progress>=0) {
            // The job in hand fills its button from the left.
            const Color fill=entry.progress>=1?gold:entry.held?muted:blue;
            c.box(x+3,y,165*entry.progress,54,fill,entry.progress>=1?70:46);
            c.box(x+3,y+50,165*entry.progress,4,fill);
        }
        const bool image=v.tab<3 && (v.showArt || Art::temporaryPortrait(entry.k)) &&
            v.art.portrait(c.r,entry.k,c.offsetX()+x+20,y+26,w.banner[v.side]);
        const int scale=entry.title.size()<=(image?7u:9u)?2:1;
        const float left=x+(image?37:11);
        c.label(left,y+(scale==1?13:7),entry.title,active?ink:lock?muted:paper,scale);
        c.label(left,y+34,entry.detail,active?ink:lock?muted:gold);
        ++n;
    }
    if (review && !v.spectator) {
        c.label(panel+12,105,"FIELD REVIEW",paper,2);
        button(c,panel,144,344,52,"F7 REPORT",edge,blue,2);
        c.label(panel+14,230,"BATTLE ENDED",gold,2);
        c.label(panel+14,274,"USE THE MINIMAP TO LOOK AROUND",paper);
        c.label(panel+14,306,v.hint(wi::ui::replayKey)+" REPLAY",paper);
    } else if (!review && v.tab==0) {
        c.label(1256,391,"BUILD, THEN PLACE",muted);
        c.label(1256,411,"3 TILES   TOWER 4",gold);
    }
    const auto tone=[&](int p) -> Color {
        const Color ground=v.ground.color(v.biome,p);
        return !w.known(v.side,p)?ink:!w.visible(v.side,p)?(ground&0xfefefe)>>1:
            w.ore[p]?light:ground;
    };
    // At whole-pixel scale contiguous opaque ground cells share a fill.
    // Keep fractional edge rounding and moving marker coverage untouched.
    const bool whole=std::floor(v.screen.density)==v.screen.density;
    // The opaque base is exactly two physical pixels per field cell at
    // native scale. Keep moving markers on their fractional coverage path.
    SoftwareField radar;
    const SDL_Rect miniBounds{int(miniX+c.offsetX()),miniY,2*width,2*height};
    bool direct=false;
    if (v.screen.density==1 && !SDL_strcmp(SDL_GetRendererName(c.r),"software") &&
        !SDL_RenderClipEnabled(c.r)) {
        wi::ui::require(SDL_SetRenderClipRect(c.r,&miniBounds));
        direct=radar.acquire(c.r) && radar.scale==1 && radar.clip.x==miniBounds.x && radar.clip.y==miniBounds.y &&
               radar.clip.w==miniBounds.w && radar.clip.h==miniBounds.h;
        wi::ui::require(SDL_SetRenderClipRect(c.r,nullptr));
    }
    for (int p=0;p<tiles;) {
        const auto color=tone(p);
        int end=p+1;
        if (whole) while (end<tiles && col(end) && tone(end)==color) ++end;
        if (direct) {
            const int x=miniBounds.x+2*col(p),y=miniBounds.y+2*row(p);
            std::fill_n(radar.rowAt(y)+x,2*(end-p),color);
            std::fill_n(radar.rowAt(y+1)+x,2*(end-p),color);
        } else c.box(float(miniX+2*col(p)),float(miniY+2*row(p)),2.f*(end-p),2,color);
        p=end;
    }
    for (const auto& b:w.all) if (b.alive() && !portable(b.kind) && w.seen(v.side,b)) {
        const int p=b.pos;
        c.box(float(miniX+2*col(p)),float(miniY+2*row(p)),2.f*b.def().w,2.f*b.def().h,
              factionColor[v.world.banner[b.side]]);
    }
    if (direct) wi::ui::require(SDL_FlushRenderer(c.r));
    for (const auto& b:w.all) if (b.alive() && portable(b.kind) && w.seen(v.side,b))
        movingMarker(c,v.radarPoint(b),factionColor[v.world.banner[b.side]],v.screen.density,direct?&radar:nullptr);
    const float z=v.scale();
    outline(c,miniX+v.cam.x/16,miniY+v.cam.y/16,std::min(2.f*width,v.mapW()/z/16)-1,std::min(2.f*height,v.mapH()/z/16)-1,paper);
    c.label(1223,454,"ZOOM   "+to_string(int(std::lround(v.cam.zoom*100)))+"%",gold);
    if (review) { c.move(0,0); return; }
    if (free && v.tab==3) button(c,1220,477,194,50,v.page?"< TOOLS":"F11  MAPS >",edge,gold,2);
    else {
        c.label(1223,476,v.placementFacing()>=0?"WHEEL ROTATES":v.placingBuilding()?"PLACE BUILDING":"WHEEL TO ZOOM",paper);
        c.label(1223,496,"MIDDLE DRAG TO PAN",muted);
        c.label(1223,516,free?"F11   MAP EDITOR":a && factory(a->kind)?v.hint(wi::ui::loopKey)+" LOOP "+v.hint(wi::ui::repeatKey)+" AGAIN":"G GUARD   P PATROL",muted);
    }
    if (v.tab==2) {
        button(c,1220,540,94,38,"< PREV",edge,paper);
        button(c,1318,540,96,38,to_string(v.page+1)+"/2 NEXT >",edge,paper);
    } else button(c,1220,540,194,38,std::string("F4   ")+(w.fog==2?"CLASSIC FOG":w.fog?"MODERN FOG":"FULL VISION"),edge,blue);
    c.box(panel,594,344,131,slate);
    if (a) {
        const auto who=v.selected.size()>1?to_string(v.selected.size())+" SELECTED":a->def().name;
        c.label(1086,607,who,paper,2);
        c.label(1086,637,"HP "+to_string(a->hp)+"/"+to_string(a->def().hp)+"  ID "+to_string(a->id)+
                (a->repair?"  REPAIRING":""),factionColor[v.world.banner[a->side]]);
        if (w.blockedRally(*a,a->rally)) c.label(1290,637,"RALLY BLOCKED",red);
        const Actor* owner=a;
        if (owner->transition) {
            const int tenths=(owner->remaining(w.ticks)*8+9)/10;
            c.label(1086,662,std::string(owner->selling()?"SELLING":"BUILDING")+"   "+
                    to_string(tenths/10)+"."+to_string(tenths%10)+" S   /   "+
                    (legacyProtection(*owner,v.rules)?"INVULNERABLE":"VULNERABLE"),gold);
            c.label(1086,689,owner->selling()?"REFUND ON COMPLETION":"SELL LOCKED UNTIL COMPLETE",muted);
        } else if (owner->n && owner->kind==hq) {
            const int k=owner->queue[0],full=duration(k)*100,step=w.constructionPace(owner->side);
            const int next=int(std::int64_t(cost(k))*std::min(full,owner->work+step)/full)-owner->paid;
            const std::string label=owner->work>=full?"READY TO PLACE":!owner->enabled?"ON HOLD":
                s.credits<next?"NO FUNDS":job(k);
            c.label(1086,663,label+"   "+to_string(owner->paid)+"/"+to_string(cost(k)),gold);
        } else if (owner->recruit>=0) {
            // Never attach the next order's balance to the soldier at the door.
            c.label(1086,661,job(owner->recruit)+" PAID   /   "+
                    (owner->exitBlocked()?"EXIT BLOCKED":"DISPATCHING"),owner->exitBlocked()?red:gold);
            if (owner->n) {
                const int k=owner->queue[0];
                const char* state=!owner->enabled?"HELD ":!owner->canPayTraining(s.credits)?"NO FUNDS ":"";
                c.label(1086,685,"NEXT "+job(k)+" "+state+to_string(owner->paid)+"/"+to_string(cost(k))+
                        (owner->repeat>=0?" REP Q":" Q")+to_string(owner->n),paper);
                meter(c,1086,707,315,owner->work,duration(k),gold);
            }
        } else if (owner->n) {
            const int k=owner->queue[0];
            std::string label=!w.powered(*owner)?"OFFLINE":!owner->enabled?"ON HOLD":owner->work==duration(k)?"EXIT BLOCKED":
                !owner->canPayTraining(s.credits)?"NO FUNDS":job(k);
            c.label(1086,663,label+(owner->repeat>=0?" REP Q ":"   Q ")+to_string(owner->n)+"   "+to_string(owner->paid)+"/"+to_string(cost(k)),gold);
            meter(c,1086,690,315,owner->work,duration(k),gold);
        } else {
            constexpr const char* action[]{"READY","MOVING","TARGET","MINING","RETURN","ADVANCE","HOLD FIRE","GROUND FIRE","GUARD AREA","ESCORT","PATROL","DEPLOYING"};
            std::string state=action[a->action];
            if (!w.powered(*a)) state="OFFLINE";
            else if (factory(a->kind) && g.brownout()) state="LOW POWER   HALF SPEED";
            if (a->dispatch) state="DISPATCHING";
            if (a->kind==processor && w.docked(a->id)) {
                const auto* truck=w.get(w.docked(a->id));
                state=truck->service<dockIn?"DOCKING":!truck->cargo?"DEPARTING":g.storage-s.credits<oreValue?"STORAGE FULL":"UNLOADING";
                state+="   LOAD "+to_string(truck->cargo)+"/100";
            }
            if (a->kind==bullpup && a->action==haul && !w.first(a->side,processor)) state="NO PROCESSOR";
            else if (a->kind==bullpup && a->action==haul && a->service>=dockIn && a->cargo && g.storage-s.credits<oreValue) state="STORAGE FULL";
            else if (a->ticket) state="QUEUED";
            else if (a->service) state=a->service<dockIn?"DOCKING":a->cargo?"UNLOADING":"DEPARTING";
            c.label(1086,662,state+(a->kind==bullpup?"   LOAD "+to_string(a->cargo)+"/100":""),gold);
            const auto& d=a->def();
            std::string line="POWER "+to_string(a->connected()?d.watts:0)+"   STORE "+to_string(capacity(a->kind));
            if (portable(a->kind) || d.range) line="RNG "+to_string(d.range)+"  HIT "+to_string(burstHit(a->kind,guard))+"/"+to_string(burstHit(a->kind,eagle))+"/"+to_string(burstHit(a->kind,hq))+"  MOVE "+to_string(d.speed);
            c.label(1086,692,line,muted);
        }
    } else {
        c.label(1087,613,"FIELD CONSOLE",paper,2); c.label(1087,654,"SELECT A UNIT OR STRUCTURE",muted);
        c.label(1087,688,"F1 GUIDE   F7 REPORT",blue);
    }
    const auto main=v.primary(a);
    const std::string commands[]{v.hint(wi::ui::hold)+" STOP",
        main==View::deployOrder?"D DEPLOY":main==View::mineOrder?"M MINE":v.hint(wi::ui::attack)+" ADVANCE",
        a && a->repair?"R STOP REPAIR":"R REPAIR","SELL",v.hint(wi::ui::cancel)+" CANCEL","H FIRE MODE",
        v.hint(wi::ui::saveKey)+" SAVE",v.hint(wi::ui::loadKey)+" LOAD"};
    for (int j=0;j<8;++j) if (v.canCommand(j==1?main:View::Command(j),a))
        button(c,panel+j%2*172.f,736+j/2*36.f,168,32,commands[j],j>=6?edge:slate,j==3?gold:paper);
    c.move(0,0);
}
void overlay(Canvas& c,const View& v) {
    c.move(std::floor(v.shift()/2),std::floor((v.screen.h-designH)/2));
    if (v.report) {
        const auto& s=v.world.team[v.side];
        const auto g=v.world.grid(v.side);
        c.box(372,165,688,560,ink); outline(c,372,165,688,560,blue);
        c.label(410,201,std::string(factionName(v.world,v.side))+"   /   FIELD REPORT",factionColor[v.world.banner[v.side]],3);
        int yy=271;
        auto totals=[&](const char* label,int left,int right){
            c.label(410,float(yy),label,muted,2);
            c.label(813,float(yy),to_string(left)+" / "+to_string(right),paper,2);
            yy+=49;
        };
        totals("CREDITS / STORAGE",s.credits,g.storage);
        totals("DELIVERED / SPENT",s.delivered,s.spent);
        totals("POWER / DRAIN",g.power,g.load);
        totals("UNITS / STRUCTURES",g.mobiles,g.structures);
        totals("TRAINED / BUILT",s.trained,s.builtCount);
        totals("KILLS / TOTAL LOST",s.kills,s.lost);
        c.label(410,float(yy),"CAPTURED",muted,2);
        c.label(813,float(yy),to_string(s.captured),paper,2);
        c.label(410,692,"REPORT PAUSED   /   PRESS A KEY TO RETURN",paper);
        return;
    }
    if (!v.help && !v.leave && !v.confirm) return;
    if (v.help) {
        c.box(246,149,948,602,ink);
        outline(c,246,149,948,602,blue);
        c.label(286,185,v.match.title()+"   /   FIELD GUIDE",gold,3);
        const bool free=v.match.free();
        const std::string lines[]{
            v.hint(wi::ui::pause)+" RUN  "+v.hint(wi::ui::rateKey)+" SPEED  . STEP  "+
                (free?"F2 SWITCH TEAM":"ESC BATTLE MENU"),
            "DRAG SELECT   SHIFT ADD   "+v.hint(wi::ui::selectAll)+" ALL   CTRL+0-9 GROUP",
            "RIGHT CLICK MOVE OR ATTACK    SHIFT ADD WAYPOINT",
            "YARD BUILDS   WHEEL ROTATES SITE   FACTORIES TRAIN",
            "R REPAIR   D DEPLOY   M MINE   H HOLD FIRE",
            v.hint(wi::ui::attack)+" ADVANCE   G GUARD OR ESCORT   P PATROL",
            "RIGHT CLICK JOB TO HOLD, AGAIN TO CANCEL ONE",
            "SELECT A FACTORY THEN RIGHT CLICK FOR RALLY",
            v.hint(wi::ui::replayKey)+" REPLAY  "+v.hint(wi::ui::saveKey)+" SAVE  "+v.hint(wi::ui::loadKey)+
                " LOAD  SHIFT+"+v.hint(wi::ui::loadKey)+" BACKUP",
            "SHIFT+"+v.hint(wi::ui::replayKey)+" SAVE REPLAY    MIDDLE PAN    WHEEL ZOOM",
            "F7 REPORT  SHIFT F8 LIGHTING  F10 TERRAIN  F12 LIGHT  SHIFT F12 CYCLE",
            free?"SPAWN FREE UNITS   TOOLS EDIT   F11 MAP FILES":"DESTROY ENEMY YARDS AND DOMINIONS TO WIN",
            free?"SHIFT F10 TEST LAMP   CTRL F10 MATERIAL   ESC LEAVE":"TEAMS SHARE VISION   ESC FOR SAVE SLOTS"};
        for (int j=0;j<int(std::size(lines));++j)
            c.label(286,242+j*38.f,lines[j],j>=10?blue:paper,lines[j].size()>54?1:2);
    } else {
        c.box(405,339,630,240,ink);
        outline(c,405,339,630,240,gold);
        const bool save=v.confirm==saveMap;
        const std::string title=save?"WRITE "+(v.mapSlot?v.mapName():std::string("Basin-1.map"))+"?":
            v.confirm==openMap?(v.droppedMap.empty()?"OPEN "+v.mapName()+"?":"OPEN DROPPED MAP?"):
            v.leave?"LEAVE SANDBOX?":"REPLACE CURRENT MAP?";
        c.label(453,384,title,paper,2);
        c.label(453,438,save?"REPLACE MAP FILE AND KEEP BACKUP":"UNSAVED CHANGES WILL BE LOST.",muted,2);
        button(c,490,488,202,52,"ENTER   YES",gold,ink,2);
        button(c,747,488,202,52,"ESC   BACK",edge,paper,2);
    }
}
}
void View::replayOverlay(SDL_Renderer* r) const {
    Canvas c(r,screen.density);
    const auto& v=*playback;
    const auto& w=v.world;
    const int sideId=watching();
    const auto color=factionColor[w.banner[sideId]];
    const int start=anchor->world.ticks,span=world.ticks-start,now=w.ticks-start;
    const bool seek=seekGoal>=0;
    const float f=screen.h-designH,track=screen.w-48;
    c.move(shift(),0);
    c.box(panel,20,344,48,edge);
    c.label(panel+14,36,"REPLAY",gold,2);
    button(c,1264,20,152,48,"ESC   EXIT",gold,ink);
    c.label(panel,104,"OBSERVER",paper,2);
    c.label(panel+198,110,fromFile?"FROM LIBRARY":"INSTANT REPLAY",muted);
    button(c,panel,144,344,48,std::string("F2    VIEW    /    ")+sideName(w,sideId),color,ink);
    button(c,panel,202,344,48,fullVision?"F4    FULL VISION":"F4    RECORDED FOG",edge,paper);
    button(c,panel,260,344,48,std::string("F10   TERRAIN /    ")+terrainName(v.biome),edge,paper);
    c.label(panel+14,336,probe?"CHECKING LEGACY REPLAY":"DRAG TIMELINE TO SEEK",gold);
    c.label(panel+14,362,"SHIFT + ARROWS    JUMP 10 SEC",paper);
    c.label(panel+14,388,"0   RESTART      HOME   BASE",paper);
    c.label(panel+14,414,"WHEEL ZOOM    MIDDLE DRAG PAN",muted);
    c.label(1223,490,"MINIMAP",paper);
    c.label(1223,513,"CLICK OR DRAG",muted);
    c.box(panel,596,344,screen.h-698,slate);
    c.label(panel+16,613,"FIELD REPORT",paper,2);
    const auto& stats=w.team[sideId];
    const auto grid=w.grid(sideId);
    auto row=[&](int index,const char* label,int value) {
        const float y=654.f+index*27;
        c.label(panel+16,y,label,muted); c.label(panel+201,y,to_string(value),paper);
    };
    row(0,"UNITS TRAINED",stats.trained);
    row(1,"STRUCTURES",grid.structures);
    row(2,"KILLS",stats.kills);
    row(3,"LOSSES",stats.lost);
    row(4,"CREDITS DELIVERED",stats.delivered);
    c.move(0,f);
    c.box(24,819,track,6,edge);
    if (probe) {
        const int elapsed=probe->world.ticks-start;
        c.box(24,819,track*elapsed/span,6,gold);
        c.label(24,862,"CHECKING RULES   "+to_string(1+int(Rules::vision)-int(probe->rules))+
                " / "+to_string(int(Rules::vision))+"     "+to_string(elapsed*100/span)+"%     ESC TO EXIT",paper,2);
        return;
    }
    c.box(24,819,track*now/span,6,blue);
    const float knob=24+track*(seek?seekGoal-start:now)/span;
    c.box(knob-4,812,8,20,seek?gold:paper);
    button(c,24,850,140,36,hint(wi::ui::pause)+(replayPaused?"  PLAY":"  PAUSE"),blue,ink);
    button(c,172,850,88,36,hint(wi::ui::rateKey)+" "+to_string(replaySpeed)+"X",edge,paper);
    button(c,268,850,96,36,".   STEP",edge,paper);
    button(c,372,850,100,36,"0  START",edge,paper);
    button(c,480,850,88,36,"-10S",edge,paper);
    button(c,576,850,88,36,"+10S",edge,paper);
    c.label(697,862,seek?"SEEKING":replayPaused?"PAUSED":"PLAYING",seek?gold:blue,2);
    const auto at=timeText(seek?seekGoal-start:now);
    const auto clock=at+"  /  "+timeText(span);
    c.label(screen.w-24-float(clock.size())*16.f,862,clock,paper,2);
}
void View::draw(SDL_Renderer* r,bool alwaysBars) {
    if (playback) {
        // Fog and faction are render overrides only. Restore both even
        // if SDL aborts a frame. Never reveal cells to the AI.
        {
            struct Restore {
                View& view; int side,fog;
                ~Restore(){ view.side=side; view.world.fog=fog; }
            } restore{*playback,playback->side,playback->world.fog};
            playback->lighting7.mode=lighting7.mode;
            playback->lighting7.options=lighting7.options;
            playback->lighting7.options.resetSession();
            playback->side=watching();
            if (fullVision) playback->world.fog=0;
            playback->draw(r,alwaysBars);
        }
        replayOverlay(r);
        return;
    }
    // The diagnostic run drains each pass. Benchmark runs must leave this
    // off so that SDL can keep its normal command batching.
    const bool trace=SDL_getenv("WI_PROFILE_PASSES")!=nullptr;
    Uint64 previousPass=trace?SDL_GetTicksNS():0;
    auto pass=[&](const char* name) {
        if (!trace) return;
        wi::ui::require(SDL_FlushRenderer(r));
        const auto now=SDL_GetTicksNS();
        std::printf(" %s=%.3f",name,(now-previousPass)/1e6);
        previousPass=SDL_GetTicksNS();
    };
    if (trace) std::printf("PASSES tick=%d",world.ticks);
    if (showArt) art.load(r);
    pass("art");
    Canvas c(r,screen.density);
    c.color(ink); wi::ui::require(SDL_RenderClear(r));
    auto* a=spectator?nullptr:focus();
    clampView();
    const auto solarFrame=daylightAt(world.light.position(world.ticks,subTick),lighting7.options,biome==Biome::snow);
    const auto& skyNow=solarFrame.air;
    art.darkness=skyNow.darkness;
    art.nightMasks.clear();
    for (int team=0;team<world.sides();++team) art.shortage[team]=world.grid(team).brownout();
    // The map has its own magnification. The frame drawn later tidies its edge.
    c.magnify(scale());
    const auto corner=toMap(ox,oy),extent=toMap(mapW(),mapH());
    const SDL_Rect clip{int(corner.x),int(corner.y),int(extent.x)+2,int(extent.y)+2};
    wi::ui::require(SDL_SetRenderClipRect(r,&clip));
    lighting7.begin(r,*this,solarFrame);
    pass("begin");
    const auto shroud=terrain(c,*this);
    pass("terrain");
    lighting7.ground(r,*this);
    pass("ground");
    scars(c,*this);
    effects(c,*this,Pass::ground);
    pass("scars");
    // Whatever stands further south covers what is behind it.
    std::vector<std::pair<float,const Actor*>> order;
    for (const auto& b:world.all)
        if (b.alive() && world.seen(side,b) && !(b.kind==bullpup && b.service && world.docked(b.home)==b.id)) {
            const int lift=b.exitFrom>=0?10:b.kind<eagle?5:portable(b.kind)?7:b.kind==hrc?43:b.kind==processor?32:
                           b.kind==wall || tower(b.kind)?14:30;
            // Resolve profiled buildings before clipping ordinary passers-by.
            const float depth=point(b).y-(portable(b.kind)?0:16)+2.f*lift;
            order.push_back({depth-(lighting7.mapped(b.id)?10000.f:0.f),&b});
        }
    std::stable_sort(order.begin(),order.end(),[](auto& one,auto& other){return one.first<other.first;});
    std::array<bool,limit> painted{};
    // Draw just the unit crossing this factory's threshold between its
    // surface layers. Do not promote every lintel over unrelated actors.
    std::array<int,tiles> bay{};
    std::array<int,limit> paired{};
    std::array<bool,limit> deferred{};
    for (int i=0;i<int(order.size());++i) {
        const auto& b=*order[i].second;
        if (factory(b.kind) && b.facing>=0) bay[b.pos]=i+1;
    }
    for (int i=0;i<int(order.size());++i) {
        const auto& b=*order[i].second;
        if (!valid(b.exitFrom) || b.exitFacing<0 || !bay[b.exitFrom]) continue;
        const int owner=bay[b.exitFrom]-1;
        const auto& factoryActor=*order[owner].second;
        if (factoryActor.facing!=b.exitFacing || factoryActor.kind!=(b.kind<eagle?hrc:vts) ||
            factoryActor.born>b.born || factoryActor.side!=b.side) continue;
        paired[owner]=i+1; deferred[i]=true;
    }
    // A relit door is depth-clipped, not a two-layer flat sprite. Its
    // silhouette must not exempt a departing sprite from the night tint.
    std::vector<int> departures;
    VehicleBatch vehicles(r,showArt && order.size()>=12 && !lighting7.gpu());
    for (std::size_t i=0;i<order.size();++i) if (!deferred[i]) {
        const auto& actor=*order[i].second;
        vehicles.accept(mobileVehicle(actor.kind) && actor.id!=struck && actor.exitFrom<0 &&
                        !(actor.kind==bullpup && actor.timer));
        if (!paired[i]) { painted[i]=drawBody(c,*this,actor); continue; }
        const int j=paired[i]-1;
        bool rendered=false;
        auto cross=[&] {
            if (skyNow.darkness>0 && lighting7.depthDoor(*order[j].second)) departures.push_back(j);
            else painted[j]=drawBody(c,*this,*order[j].second);
            rendered=true;
        };
        painted[i]=drawBody(c,*this,*order[i].second,cross);
        if (!rendered) cross();
    }
    vehicles.finish();
    pass("bodies");
    // Ruins and living buildings have authored night materials. Smoke,
    // shots and blasts in front of them must not inherit their cutouts.
    const bool lit=std::any_of(world.effects.begin(),world.effects.end(),[&](const auto& e) {
        return e.start<=world.ticks && e.damage<built && e.damage!=wounded;
    });
    if (!lit && departures.empty()) lighting.paint(r,*this,skyNow);
    else {
        // READY and other signal boxes belong to the later HUD pass.
        // A lone depth-tested recruit needs no full-map alpha copy. Use
        // a generous guard outside the 44-unit door clip on every side.
        SDL_Rect crossing{};
        if (!lit && !lighting7.gpu()) for (int j:departures) {
            const auto p=point(*order[j].second);
            const SDL_Rect box{int(p.x)-96,int(p.y)-96,193,193};
            if (!crossing.w) crossing=box;
            else {
                SDL_Rect both{};
                wi::ui::require(SDL_GetRectUnion(&crossing,&box,&both));
                crossing=both;
            }
        }
        lighting.paint(r,*this,skyNow,[&]{
            for (int j:departures) painted[j]=drawBody(c,*this,*order[j].second);
            if (lit) effects(c,*this,Pass::lit);
        },crossing);
    }
    pass("sky");
    lighting7.spill(r,*this);
    lighting7.sparks(r,*this);
    effects(c,*this,Pass::signals);
    art.nightMasks.clear();
    for (const auto& span:shroud) c.box(span.x,span.y,span.w,span.h,0x101d24);
    pass("fx");
    const int hovered=pick(x,y);
    for (std::size_t i=0;i<order.size();++i) {
        const auto& actor=*order[i].second;
        indicators(c,*this,actor,painted[i],alwaysBars || hovered==actor.id);
    }
    if (drag && !spectator) {
        const auto at=toMap(x,y),b=base();
        outline(c,b.x+startX,b.y+startY,at.x-b.x-startX,at.y-b.y-startY,blue);
    }
    const int p=locate(x,y);
    const auto& v=*this;
    if (!spectator && valid(p)) {
        if (tool>=0 && tool<count) {
            const int facing=placementFacing();
            const auto& d=footprint(tool,facing);
            const bool ok=world.fits(tool,p,0,facing) && (brush || world.near(side,p,tool,facing));
            const auto color=ok?blue:red;
            if (rotatable(tool))
                structurePose(c,v,tool,v.px(p),v.py(p),side,true);
            outline(c,float(v.px(p)),float(v.py(p)),32.f*d.w-1,32.f*d.h-1,color);
            int lane=0;
            for (int q:apron(tool,p,facing)) {
                if (valid(q)) outline(c,v.px(q),v.py(q),31,31,tool==vts && facing>=0 && lane?paper:gold);
                ++lane;
            }
        } else if (tool==unfold) {
            const bool ok=a && world.canSettle(a->id,p);
            structurePose(c,v,hq,v.px(p),v.py(p),side,true);
            outline(c,float(v.px(p)),float(v.py(p)),32.f*spec[hq].w-1,32.f*spec[hq].h-1,ok?blue:red);
        } else outline(c,float(v.px(p)),float(v.py(p)),31,31,tool>=0?gold:paper);
    }
    wi::ui::require(SDL_SetRenderClipRect(r,nullptr));
    c.magnify(1);
    control(c,*this,a);
    pass("ui");
    if (trace) std::printf("\n");
    if (Relight::yardB) {
        const auto counts=lighting7.counts();
        const int yards=counts.studyYards;
        if (Relight::specialists) {
            // Use the gap between the command bar and the map. The review
            // counter must never hide a north-facing exit or health strip.
            c.label(ox,oy-13,YardSample::stationLabel(Relight::stationVersions)+"   Y "+to_string(yards)+"  G "+to_string(counts.station[0])+
                    "  B "+to_string(counts.station[1])+"  W "+to_string(counts.station[2]),paper,1);
        } else {
            c.box(ox+8,oy+8,260,21,ink);
            c.label(ox+14,oy+14,std::string(Relight::yardC?"R1-C ":"R1-B ")+Relight::yardVersion+"  "+
                    (Relight::yardStudy==YardStudy::hybrid?"HYBRID":"REALTIME")+
                    "  DRAWN "+to_string(yards),yards?paper:gold,1);
        }
    }
    if (world.result) button(c,ox+mapW()/2-167,oy+10,334,34,world.result==3?"DRAW":
        !match.free()?(world.result==1?"VICTORY":"DEFEAT"):world.result==1?"WEST VICTORY":"EAST VICTORY",ink,gold,2);
    if (spectator) return;
    if (reviewing()) {
        c.label(24,screen.h-80,"FIELD REVIEW   /   ESC RETURNS TO RESULTS",paper,2);
        overlay(c,*this);
        return;
    }
    std::string tip=directive==defend?"GUARD AREA OR ESCORT AN ALLY":directive==patrol?"PATROL   /   CLICK OTHER END":assault?"ATTACK MOVE   /   CLICK DESTINATION":
        std::string(paused?"PAUSED   /   "+hint(wi::ui::pause)+" TO RUN    ":"RIGHT CLICK TO MOVE, MINE OR ATTACK    ")+(match.free()?"F2 SWITCH TEAM":"LAST TEAM STANDING   ESC MENU");
    if (world.visible(side,p) && world.ore[p]) tip="GALAXITE   "+to_string(world.ore[p])+"   /   SEND A BULLPUP";
    if (auto* hover=world.get(hovered);hover && world.seen(side,*hover)) tip=std::string(factionName(world,hover->side))+"   "+hover->def().name+
        "   /   HP "+to_string(hover->hp)+"   /   "+to_string(col(p))+", "+to_string(row(p));
    if (tool>=0) tip=(brush?"FREE TOOL   /   ":"BUILD   /   ")+std::string(tool<count?spec[tool].name:
        tool==waterBrush?"RIVER":tool==bridgeBrush?"BRIDGE":tool==roadBrush?"ROAD":
        tool==unfold?"CONSTRUCTION YARD":tool==addOre?"ORE":tool==addRock?"ROCK":tool==damage?"DAMAGE":"ERASE")+"   /   RIGHT CLICK TO CANCEL";
    if (placementFacing()>=0) tip=std::string(footprint(tool==unfold?hq:tool,rotation).name)+
        "   /   "+to_string(rotation*90)+" DEG   /   WHEEL ROTATE   /   RIGHT CLICK CANCEL";
    if (const float rx=x-shift();rx>=panel && rx<1416 && y>=144 && y<434) {
        const int hover=2*(int(y-144)/58)+int(rx-panel)/172;
        const auto list=items();
        if (hover<int(list.size()) && list[hover].k<count) {
            const auto& item=list[hover];
            const auto& d=footprint(item.k,rules>=Rules::facings?0:-1);
            tip=std::string(d.name)+"   "+to_string(d.price)+" CR   HP "+to_string(d.hp)+
                (d.speed?"   MOVE "+to_string(d.speed):"   POWER "+to_string(d.watts))+
                (d.range?"   RANGE "+to_string(d.range):"");
        }
    }
    if (SDL_GetTicks()<until) tip=message;
    const auto room=std::size_t((mapW()-12)/16);
    if (tip.size()>room) tip.resize(room);
    const float foot=screen.h-designH;
    c.label(24,foot+816,tip,tool>=0?gold:paper,2);
    const char* phases[]{"DAWN","DAY","DUSK","NIGHT"};
    const auto& sun=world.light;
    const int phaseNow=sun.nearest(world.ticks);
    button(c,24,foot+850,154,36,hint(wi::ui::replayKey)+"   REPLAY",slate,hasReplay()?blue:muted);
    button(c,182,foot+850,182,36,"SAVE REPLAY",slate,hasReplay()?paper:muted);
    button(c,476,foot+850,126,36,std::string("F12   ")+phases[phaseNow],slate,phaseNow==3?light:gold);
    button(c,608,foot+850,82,36,sun.minutes?to_string(sun.minutes)+" MIN":"FIXED",slate,sun.minutes?blue:paper);
    if (sun.minutes) c.box(476,foot+884,214*float(sun.position(world.ticks,subTick))/4,2,blue);
    button(c,704,foot+850,166,36,std::string("F10   ")+terrainName(biome),slate,gold);
    button(c,884,foot+850,164,36,"F1   GUIDE",slate,blue);
    overlay(c,*this);
}
}

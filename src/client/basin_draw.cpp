#include "basin_view.hpp"
#include "canvas.hpp"
#include <algorithm>
#include <cmath>
namespace wi::basin::ui {
namespace {
using wi::ui::Canvas;
using wi::ui::Color;
using std::to_string;
constexpr Color ink=0x0c181f,slate=0x162c34,edge=0x29434a,muted=0x9eb9ba,
    paper=0xf7eed5,gold=0xfeb55d,blue=0x63e4c6,red=0xff8172,light=0x6acbed;
constexpr Color factionColor[]{blue,red,0xffcf48,0xc88bff};
const char* factionName(const World& w,int side) {
    return w.sides()==4?riverColors[side]:side?"EAST":"WEST";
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
std::string job(int k) { return k<count?spec[k].name:k==count?"BARRACKS TECH":"VTS TECH"; }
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
    wi::ui::require(v.ground.draw(c.r,v.world,bounds,v.biome));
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
    const bool yard=a.kind==hq,live=a.ready(),power=live && !v.art.shortage[a.side];
    const float night=lampLevel(v.art.darkness);
    const GeneratorClock gen(live?v.world.ticks-a.born+double(v.subTick):0.);
    const YardClock crane=yard && live?YardClock::at(v.world,a,v.subTick):YardClock{};
    const int blink=yard?crane.blink:gen.blink,cool=yard?crane.cool:gen.cool;
    const float beacon=live && blink<15?night*(.5f+.5f*std::cos(blink*.39269908f)):0;
    constexpr float pulse[]{.16f,1,1,.93f,.52f,.1f};
    static_assert(std::size(pulse)==GeneratorClock::coolPulse);
    const float door=power && (yard || a.hp*2>=a.def().hp) && cool<GeneratorClock::coolPulse?pulse[cool]:0;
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
    const auto clock=BarracksClock::at(v.world,a,v.subTick);
    const bool power=a.ready() && !v.art.shortage[a.side];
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
    fixture(c,v,x+33,y+70,4,6,0x80eeff,a.ready()?clock.reader():0);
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
            if (k==scout) c.box(cx-10,cy-3,5,10,0x908457);
            if (k==marksman) c.box(cx-7,cy-6,14,10,0x405452);
            c.box(cx-5,cy-9,10,8,slate); c.box(cx-4,cy-9,8,3,color);
            c.box(cx+dx*3-3,cy+dy*3-6,6,3,paper);
            const float barrel=(k==marksman?18.f:k==trooper?15.f:12.f)-a.flash;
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
    if (k==replicator) {
        c.box(x+26,y+8,108,104,ink);
        c.box(x+32,y+11,96,95,0x254551);
        for (int i:{40,104}) {
            c.box(x+i-8,y+50,32,58,ink);
            for (int j=0;j<5;++j) c.box(x+i-4,y+56+j*10,24,4,edge);
        }
        for (int i=0;i<5;++i) {
            const float d=float(i*4);
            outline(c,x+62+d,y+17+d,40-d*2,40-d*2,a.enabled?(i%2?light:blue):edge);
        }
        for (int i:{10,136}) for (int j=0;j<5;++j)
            c.box(x+i,y+19+18*j,13,5,a.enabled?gold:muted);
    } else if (k==lab) {
        c.box(x+13,y+10,38,29,0x133442);
        for (int i=0;i<6;++i) c.box(x+15.f+i*6,y+32.f-(i*7)%18,4,5.f+(i*7)%18,light);
        c.line(x+37,y+13,x+37,y,muted); c.box(x+36,y+1,3,3,gold);
    } else if (k==hrc) {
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
    } else if (k==radar) {
        c.box(x+30,y+15,4,31,paper); c.box(x+19,y+38,27,5,slate);
        for (int j=-14;j<=14;++j) {
            const float offsetY=float(26-j/2-j*j/22);
            c.box(x+32+j,y+offsetY,2,4,0xcad3c9);
        }
        c.line(x+31,y+24,x+23,y+8,paper); c.box(x+21,y+6,5,5,gold);
    } else if (k==warehouse) {
        for (int i:{7,33}) for (int j:{10,26}) {
            c.box(x+i,y+j,23,14,ink); c.box(x+i+2,y+j+2,19,10,0xa8794d);
            c.box(x+i+6,y+j+2,3,10,0xeac388);
        }
    }
    if (k==command) { c.box(x+11,y-11,2,22,paper); c.box(x+13,y-10,17,9,color);
        c.box(x+w/2-22,y+8,44,36,0x283b42);
        c.box(x+w/2-19,y+11,38,25,0x98a6a0);
        c.box(x+w/2-17,y+23,34,6,slate);
        for (int i=-1;i<2;++i) c.box(x+w/2-11+i*9+9,y+24,5,3,light);
    }
}
// Ruins and placement previews take the same route, including Dominion deployment.
void structurePose(Canvas& c,const View& v,int k,float x,float y,int side,bool ghost) {
    const auto& art=v.art;
    const int state=ghost?0:2;
    const bool power=ghost && !art.shortage[side];
    auto* masks=ghost?nullptr:&art.nightMasks;
    if (v.showArt) {
        if (k==generator && art.reactor.draw(c.r,x,y,side,state,0,art.darkness,power,false,ghost,masks)) return;
        if (k==hq && art.yard.draw(c.r,x,y,side,state,{},art.darkness,power,false,ghost,masks)) return;
        if (k==hrc && art.barracks.draw(c.r,x,y,side,state,{},art.darkness,power,false,ghost,masks)) return;
    }
    if (ghost) {
        Actor preview;
        preview.kind=k; preview.side=side;
        fallback(c,v,preview,x,y,factionColor[side]);
    } else {
        const float w=32.f*spec[k].w,h=32.f*spec[k].h;
        c.box(x+5,y+9,w-10,h-17,0x373737);
        for (int i=0;i<spec[k].w;++i) {
            c.box(x+8+32*i,y+12+7*(i%2),16,h-38,0x555452);
            c.box(x+10+32*i,y+h-22,12,8,0x25292c);
        }
    }
}
bool drawBody(Canvas& c,const View& v,const Actor& a) {
    const auto center=v.point(a);
    float x=center.x-16,y=center.y-16;
    if (off(v,x,y,225)) return false;
    const auto& w=v.world;
    const Color color=factionColor[a.side];
    const float widthPx=a.def().w*32.f,heightPx=a.def().h*32.f;
    const float mid=x+widthPx*.5f;
    v.art.beat=v.subTick;
    const bool local=v.showArt && v.art.draw(c.r,a,w,x,y);
    if (local && a.id==v.struck && SDL_GetTicks()<v.struckUntil) {
        v.art.glow=true; v.art.draw(c.r,a,w,x,y); v.art.glow=false;
    }
    if (!local) fallback(c,v,a,x,y,color);
    if (a.kind==processor && a.ready() && !local) {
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
    if (a.builder && !local) {
        const auto* builder=w.get(a.builder);
        const int h=builder?int(heightPx)*builder->work/duration(a.kind):0;
        for (int i=4;i<widthPx;i+=12) c.box(x+i,y,2,heightPx-h,ink);
        c.box(x,y+heightPx-h-2,widthPx,2,gold);
        c.box(x+(w.ticks*3)%int(widthPx-4),y+heightPx-h-5,4,6,paper);
    } else if (!a.builder && a.kind==vts && a.n && w.powered(a)) {
        for (int i=0;i<4;++i) c.box(x+28+i*11,y+5,8,3,(w.ticks/3)%4==i?gold:ink);
    }
    if (!local && a.ready() && a.hp*2<a.def().hp && !portable(a.kind) && a.kind!=wall) {
        for (int i=0;i<3;++i) {
            float t=float((w.ticks+i*7)%21);
            c.box(mid+.3f*t,y-t,3+t*.4f,3+t*.4f,i%2?0x766862:0x474449);
        }
    }
    return local;
}
void indicators(Canvas& c,const View& v,const Actor& a,bool local,bool showHealth) {
    const auto center=v.point(a);
    float x=center.x-16,y=center.y-16;
    if (off(v,x,y,225)) return;
    const auto& w=v.world;
    const bool chosen=std::find(v.selected.begin(),v.selected.end(),a.id)!=v.selected.end();
    const Color color=factionColor[a.side];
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
    if (a.builder && local) {
        if (const auto* builder=w.get(a.builder))
            meter(c,x+3,y+heightPx-5,widthPx-6,builder->work,duration(a.kind),gold);
    }
    const bool barracksArt=a.kind==hrc;
    if (!portable(a.kind) && a.def().w>1 && (!local || chosen) && !barracksArt && (local || (a.kind!=generator && a.kind!=hq))) {
        std::string label=a.def().name;
        if (a.kind==radar) label="S.C.";
        if (a.kind==generator) label="GEN";
        if (a.kind==hq) label="YARD";
        if (a.kind==warehouse) label="STORE";
        if (a.kind==command) label="CMD";
        button(c,mid-4*float(label.size())-4,y+heightPx-19,float(label.size())*8+8,16,label,ink,color);
    }
    if (showHealth || chosen || a.hp<a.def().hp)
        meter(c,x+3,y-3,widthPx-6,a.hp,a.def().hp,color);
    if (a.kind==replicator) {
        const auto* user=w.get(w.at(offset(a.pos,2,-1)));
        const bool engaged=user && user->action==duplicate && user->target==a.id;
        if (v.showArt && v.art.show(c.r,padLight,int(engaged && a.enabled),0,x+80,y-16,false,false,w.ticks))
            outline(c,x+64,y-32,31,31,engaged?gold:blue);
        button(c,x+67,y-21,26,16,"IN",ink,blue);
        for (int j:{1,3}) button(c,x+32*j,y+130,32,16,"OUT",ink,gold);
    }
    if (a.kind==bullpup) meter(c,x+2,y+27,28,a.cargo,100,light);
    if (a.n) meter(c,x+2,barracksArt?y+3:y+heightPx-5,widthPx-4,a.work,duration(a.queue[0]),gold);
    const bool broke=(a.repair || a.n) && w.team[a.side].credits==0;
    if (!a.ready() || a.repair || !w.powered(a) || broke) {
        const int icon=!w.powered(a)?0:broke?1:2;
        if (!a.ready() || !v.showArt || !v.art.show(c.r,symbol,icon,0,mid,y+13,false)) {
            const char* state=!a.ready()?"SITE":broke?"CR":a.repair?"+":"OFF";
            button(c,mid-16,y+6,32,14,state,ink,a.repair?blue:gold);
        }
    }
}
// Smoke, remains and blasts run at the pace their strips were drawn for.
void smoke(Canvas& c,const View& v,const Effect& e,float x,float y,int puffs) {
    const auto& d=spec[e.kind];
    unsigned roll=unsigned(e.origin)*2654435761u^unsigned(e.start)*40503u;
    auto dice=[&](int n){ roll=roll*1664525u+1013904223u; return int((roll>>9)%unsigned(n)); };
    const int rise=std::max(1,v.art.length(plume,0)),loop=std::max(1,v.art.length(plume,1));
    for (;puffs>0;--puffs) {
        const int late=dice(8),age=v.world.ticks-e.start-late,loops=4+dice(4);
        const float u=x-16+dice(d.w*32),t=y-16+24+dice(std::max(1,d.h*32-16));
        if (age<0) continue;
        if (!v.showArt || !v.art.length(plume,0)) {
            if (age<40) c.box(u+age*.2f,t-age*.8f,4+age*.2f,4+age*.2f,0x5c5450);
        } else if (age<rise) v.art.show(c.r,plume,0,0,u,t,0,false,age);
        else if (age<rise+loop*loops) v.art.show(c.r,plume,1,0,u,t,0,false,age-rise);
    }
}
void effects(Canvas& c,const View& v,bool ground) {
    const int time=v.world.ticks;
    for (const auto& e:v.world.effects) {
        if (e.start>time) continue;
        const float x=v.px(e.origin)+16.f,y=v.py(e.origin)+16.f;
        const float u=v.px(e.dest)+16.f,t=v.py(e.dest)+16.f;
        if (e.damage==wounded) {
            if (!ground && v.world.visible(v.side,e.origin))
                smoke(c,v,e,x,y,std::max(1,(2+(e.origin+e.start)%3)/(spec[e.kind].w==1?2:1)));
            continue;
        }
        if (e.damage>=built) {
            if (ground || !v.world.visible(v.side,e.dest)) continue;
            // The infantry READY label and pulse would cover the door
            // and reader during the walk. Keep the original audio cue.
            if (e.damage==built && e.kind<=raider) continue;
            const auto& d=spec[e.kind];
            const float pulse=float(time-e.start)+v.subTick;
            const float pad=2+pulse*.7f;
            const Color tint=e.damage==salvaged?gold:factionColor[e.side];
            if (e.damage==copied) {
                for (int i:{1,3}) outline(c,x+i*32-12-pad,y+128-12-pad,24+pad*2,24+pad*2,gold);
            } else outline(c,x-16-pad,y-16-pad,d.w*32+pad*2,d.h*32+pad*2,tint);
            const char* label[]{"READY","CAPTURED","COPIED","DEPLOYED","SOLD","UPGRADED"};
            c.label(x-12,y-31-pulse,label[e.damage-built],tint);
            continue;
        }
        const int age=time-e.due;
        if (e.damage==destroyed) {
            if (!v.world.visible(v.side,e.dest)) continue;
            const bool person=e.kind<eagle,building=!portable(e.kind);
            const float cx=u+(spec[e.kind].w-1)*16,cy=t+(spec[e.kind].h-1)*16;
            if (ground) {
                // Bodies and ruins lie under everything that still moves.
                if (v.showArt && person) v.art.once(c.r,e.kind,24,u,t,e.side,age,true);
                if (e.kind==hq || e.kind==generator || e.kind==hrc) {
                    structurePose(c,v,e.kind,u-16,t-16,e.side,false);
                } else if (v.showArt && building && e.kind!=wall) {
                    v.art.harmed=v.art.closing=false;
                    v.art.show(c.r,e.kind,2,0,u-16,t-16,e.side);
                }
                if ((!v.showArt || !v.art.length(e.kind,24)) && person) {
                    const float drop=std::min(1.f,age*.12f),pivot=cx+(e.side?-1:1)*drop*10;
                    for (int i=-3;i<=3;++i)
                        c.line(cx+i,cy+6,pivot+i,cy-8+14*drop,i==-3 || i==3?ink:factionColor[e.side]);
                    c.box(pivot-3,cy-11+14*drop,7,6,muted);
                }
                continue;
            }
            if (building && e.kind!=wall) smoke(c,v,e,u,t,1+(e.origin+e.start)%3);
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
                         e.kind==liberator || e.kind==broadsword?slug:e.kind==scout || e.kind==marksman?tracer:sparks;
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
            const bool turned=sprite==missile || sprite==tracer;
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
void movingMarker(Canvas& c,SDL_FPoint at,Color tint,float density) {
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
        c.box(u.first/density-c.offsetX(),v.first/density,u.length/density,v.length/density,
              tint,Uint8(std::lround(a*255)));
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
    const bool free=v.match.free(),tools=v.match.tools();
    const auto title=v.match.title();
    const bool brief=title.size()<8;
    c.label(83,brief?19.f:21.f,title,paper,brief?3:1);
    c.label(84,brief?52.f:39.f,free?"SANDBOX   /   NO AI":v.match.story()?"STORY MISSION":v.match.setup.fourWay()?"FREE FOR ALL":"SKIRMISH",muted);
    if (!free) c.label(84,55,levelNames[v.match.setup.level],gold);
    auto stat=[&](float x,const char* label,std::string value,Color tint) {
        c.label(x,17,label,muted); c.label(x,39,value,tint,2);
    };
    stat(263,"CREDITS / STORAGE",to_string(s.credits)+"/"+to_string(g.storage),gold);
    stat(507,"POWER / LOAD",to_string(g.power)+"/"+to_string(g.load),g.brownout()?red:blue);
    stat(679,"UNITS / BASE",to_string(g.mobiles)+"/"+to_string(g.structures),paper);
    stat(842,"GAME TIME",timeText(w.ticks),paper);
    c.label(965,17,"TICK",muted); c.label(965,44,to_string(w.ticks),muted);
    // From here on in panel coordinates.
    c.move(v.shift(),0);
    button(c,panel,20,112,48,v.paused?"RUN":"PAUSE",v.paused?gold:edge,v.paused?ink:paper,2);
    button(c,1192,20,72,48,to_string(v.speed)+"X",edge,paper,2);
    if (v.match.setup.fourWay()) {
        c.box(1272,20,144,48,edge);
        for (int i=0;i<4;++i) {
            const auto color=w.active(i)?factionColor[i]:muted;
            c.box(1282+34*i,28,22,6,color);
            c.label(1282+34*i,46,!w.active(i)?"OUT":i?"AI"+to_string(i):"YOU",color);
        }
    } else button(c,1272,20,144,48,std::string(factionName(w,v.side))+(tools?" F2":""),factionColor[v.side],ink,2);
    constexpr const char* titles[]{"BUILD","TRAIN","TECH","SPAWN","TOOLS"};
    for (int j=0;j<(tools?5:3);++j) button(c,panel+69.f*j,oy,66,42,titles[j],j==v.tab?blue:edge,j==v.tab?ink:paper);
    c.box(panel,144,344,437,slate);
    int n=0;
    for (const auto& entry:v.items()) {
        const float x=float(panel+n%2*172),y=144.f+(n/2)*58;
        const bool active=entry.k==v.tool,hot=v.x-v.shift()>=x && v.x-v.shift()<x+168 && v.y>=y && v.y<y+54;
        const bool lock=v.tab<3 && w.requirement(v.side,entry.k);
        c.box(x,y,168,54,active?gold:hot?0x32535a:edge);
        c.box(x,y,3,54,active?paper:lock?muted:v.tab>=3?gold:blue);
        const bool image=v.showArt && v.tab<4 && v.art.portrait(c.r,entry.k,c.offsetX()+x+20,y+26,v.side);
        const int scale=entry.title.size()<=(image?7u:9u)?2:1;
        const float left=x+(image?37:11);
        c.label(left,y+(scale==1?13:7),entry.title,active?ink:lock?muted:paper,scale);
        c.label(left,y+34,entry.detail,active?ink:lock?muted:gold);
        ++n;
    }
    if (v.tab==0) {
        c.label(1256,391,"BUILD NEAR BASE",muted);
        c.label(1256,411,"3 TILES   TOWER 4",gold);
    }
    if (v.tab==2) {
        c.label(1088,232,"RESEARCH",blue,2);
        c.label(1088,273,"BARRACKS    TROOPER AND RAIDER",paper);
        c.label(1088,298,"VTS    HYDRA AND LIBERATOR",paper);
        c.label(1088,317,"       CYCLOPS AND DOMINION",paper);
        c.label(1088,352,"UPGRADING PAUSES THE FACTORY LINE.",muted);
        c.label(1088,384,"MINED  +"+to_string(s.delivered),gold,2);
    }
    for (int p=0;p<tiles;++p) {
        const int x=miniX+2*col(p), y=miniY+2*row(p);
        const Color ground=v.ground.color(v.biome,p);
        const auto tone=!w.known(v.side,p)?ink:!w.visible(v.side,p)?(ground&0xfefefe)>>1:
            w.ore[p]?light:ground;
        c.box(float(x),float(y),2,2,tone);
    }
    for (const auto& b:w.all) if (b.alive() && !portable(b.kind) && w.seen(v.side,b)) {
        const int p=b.pos;
        c.box(float(miniX+2*col(p)),float(miniY+2*row(p)),2.f*b.def().w,2.f*b.def().h,
              b.kind==replicator?gold:factionColor[b.side]);
    }
    for (const auto& b:w.all) if (b.alive() && portable(b.kind) && w.seen(v.side,b))
        movingMarker(c,v.radarPoint(b),factionColor[b.side],v.screen.density);
    if (const auto* story=v.match.story();story && valid(story->beacon) && !v.match.linked)
        outline(c,miniX+2.f*col(story->beacon)-4,miniY+2.f*row(story->beacon)-4,9,9,w.ticks/6%2?gold:paper);
    const float z=v.scale();
    outline(c,miniX+v.cam.x/16,miniY+v.cam.y/16,std::min(2.f*width,v.mapW()/z/16)-1,std::min(2.f*height,v.mapH()/z/16)-1,paper);
    c.label(1223,454,"ZOOM   "+to_string(int(std::lround(v.cam.zoom*100)))+"%",gold);
    if (free && v.tab==4) button(c,1220,477,194,50,v.page?"< TOOLS":"F11  MAPS >",edge,gold,2);
    else {
        c.label(1223,476,"WHEEL TO ZOOM",paper);
        c.label(1223,496,"MIDDLE DRAG TO PAN",muted);
        c.label(1223,516,free?"F11   MAP EDITOR":a && factory(a->kind)?"C REPEAT  T REORDER":"G GUARD   P PATROL",muted);
    }
    if (v.tab==3) {
        button(c,1220,540,94,38,"< PREV",edge,paper);
        button(c,1318,540,96,38,to_string(v.page+1)+"/3 NEXT >",edge,paper);
    } else button(c,1220,540,194,38,std::string(tools?"F4   ":"")+(w.fog==2?"CLASSIC FOG":w.fog?"MODERN FOG":"FULL VISION"),edge,tools?blue:muted);
    c.box(panel,594,344,131,slate);
    if (a) {
        const auto who=v.selected.size()>1?to_string(v.selected.size())+" SELECTED":a->def().name;
        c.label(1086,607,who,paper,2);
        c.label(1086,637,"HP "+to_string(a->hp)+"/"+to_string(a->def().hp)+"  ID "+to_string(a->id)+
                (a->repair?"  REPAIRING":""),factionColor[a->side]);
        const Actor* owner=a->builder?w.get(a->builder):a;
        if (owner && owner->n) {
            const int k=owner->queue[0];
            std::string label=owner->recruit>=0 && owner->dispatch>doorOpen?"EXIT BLOCKED":
                !w.powered(*owner)?"OFFLINE":owner->work==duration(k)?"EXIT BLOCKED":
                owner->kind==hrc && !s.credits?"NO FUNDS":
                s.credits<(k>=count?std::min(cost(k)-owner->paid,3):(owner->work+1)*cost(k)/duration(k)-owner->paid)?"NO FUNDS":job(k);
            c.label(1086,663,label+(owner->repeat>=0?" REP Q ":"   Q ")+to_string(owner->n)+"   "+to_string(owner->paid)+"/"+to_string(cost(k)),gold);
            meter(c,1086,690,315,owner->work,duration(k),gold);
        } else {
            constexpr const char* action[]{"READY","MOVING","TARGET","MINING","RETURN","COPY","ADVANCE","HOLD FIRE","GROUND FIRE","GUARD AREA","ESCORT","PATROL","DEPLOYING"};
            std::string state=action[a->action];
            if (!w.powered(*a)) state="OFFLINE";
            else if (factory(a->kind) && g.brownout()) state="LOW POWER   HALF SPEED";
            if (a->dispatch) state=a->recruit>=0 && a->dispatch>doorOpen?"EXIT BLOCKED":"DISPATCHING";
            if (a->kind==processor && w.docked(a->id)) {
                const auto* truck=w.get(w.docked(a->id));
                state=truck->service<dockIn?"DOCKING":!truck->cargo?"DEPARTING":g.storage<=s.credits?"STORAGE FULL":"UNLOADING";
                state+="   LOAD "+to_string(truck->cargo)+"/100";
            }
            if (a->action==duplicate) if (const auto* gate=w.get(a->target)) {
                const int fee=a->def().price/3;
                state=!gate->enabled?"COPY OFFLINE":s.credits<fee?"COPY NEEDS FUNDS":
                    w.at(offset(gate->pos,1,4)) || w.at(offset(gate->pos,3,4))?"EXITS BLOCKED":"REPLICATING";
                state+="  "+to_string(fee)+" CR";
            }
            if (a->kind==bullpup && a->action==haul && !w.first(a->side,processor)) state="NO PROCESSOR";
            else if (a->kind==bullpup && a->action==haul && a->service && s.credits>=g.storage) state="STORAGE FULL";
            else if (a->ticket) state="QUEUED";
            else if (a->service) state=a->service<dockIn?"DOCKING":a->cargo?"UNLOADING":"DEPARTING";
            c.label(1086,662,state+(a->kind==bullpup?"   LOAD "+to_string(a->cargo)+"/100":""),gold);
            const auto& d=a->def();
            std::string line="POWER "+to_string(d.watts)+"   STORE "+to_string(capacity(a->kind));
            if (portable(a->kind) || d.range) line="RNG "+to_string(d.range)+"  HIT "+to_string(d.infantry)+"/"+to_string(d.vehicle)+"/"+to_string(d.building)+"  MOVE "+to_string(d.speed);
            c.label(1086,692,line,muted);
        }
    } else {
        c.label(1087,613,"FIELD CONSOLE",paper,2); c.label(1087,654,"SELECT A UNIT OR STRUCTURE",muted);
        c.label(1087,688,"F1 GUIDE   F7 REPORT",blue);
    }
    const char* commands[]{"S   STOP",a && a->kind==dominion?"D   DEPLOY":a && a->kind==bullpup?"M   MINE":"F   ADVANCE",
        "R   REPAIR","SELL","X   CANCEL",a && a->kind==replicator?"H   POWER":"H   FIRE MODE","F6  SAVE","F9  LOAD"};
    for (int j=0;j<8;++j) button(c,panel+j%2*172.f,736+j/2*36.f,168,32,commands[j],j>=6?edge:slate,j==3?gold:paper);
    c.move(0,0);
}
void objectives(Canvas& c,const View& v) {
    const auto* story=v.match.story();
    if (!story) return;
    const auto& m=v.match;
    const float x=ox+10,top=oy+10,tall=14+22*float(story->goals.size());
    c.box(x,top,372,tall,ink); c.box(x,top,3,tall,gold);
    int deadline=0;
    for (const auto& r:story->rules) if (r.when==When::clock && r.then==Then::lose) deadline=r.value;
    float y=top+11;
    for (const auto& g:story->goals) {
        const bool done=m.done(g);
        std::string state;
        const int now=m.progress(g.when);
        switch (g.when) {
            case When::relayLost: state=to_string(now)+"%"; break;
            case When::clock: state=timeText(std::max(0,g.value-now)); break;
            case When::holding: state=done?"LINKED":now?to_string(now*100/g.value)+"%":timeText(std::max(0,deadline-m.world.ticks)); break;
            default: if (g.value>0) state=to_string(std::min(g.value,now))+"/"+to_string(g.value);
        }
        c.box(x+12,y-1,9,9,done?blue:edge);
        c.label(x+30,y,g.text,done?blue:paper);
        c.label(x+360-8*float(state.size()),y,state,gold);
        y+=22;
    }
}
void overlay(Canvas& c,const View& v) {
    c.move(std::floor(v.shift()/2),std::floor((v.screen.h-designH)/2));
    if (v.report) {
        const auto& s=v.world.team[v.side];
        const auto g=v.world.grid(v.side);
        c.box(372,165,688,560,ink); outline(c,372,165,688,560,blue);
        c.label(410,201,std::string(factionName(v.world,v.side))+"   /   FIELD REPORT",factionColor[v.side],3);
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
        totals("COPIED / CAPTURED",s.copies,s.captured);
        totals("KILLS / LOSSES",s.kills,s.lost);
        c.label(410,646,"BARRACKS  "+std::string(s.tech&1?"ADV":"STD")+"    VTS  "+(s.tech&2?"ADV":"STD"),gold,2);
        c.label(410,692,"REPORT PAUSED   /   PRESS A KEY TO RETURN",paper);
        return;
    }
    if (!v.help && !v.leave && !v.confirm) return;
    if (v.help) {
        c.box(246,149,948,602,ink);
        outline(c,246,149,948,602,blue);
        c.label(286,185,v.match.title()+"   /   FIELD GUIDE",gold,3);
        const char* lines[]{
            v.match.tools() && !v.match.setup.fourWay()?"SPACE RUN    TAB SPEED    . ONE UPDATE    F2 TEAM":"SPACE RUN    TAB SPEED    . ONE UPDATE    ESC MENU",
            "DRAG SELECT    SHIFT ADD    A ALL    CTRL+0-9 GROUP",
            "RIGHT CLICK MOVE OR ATTACK    SHIFT APPEND WAYPOINT",
            "CONSTRUCTION YARD   BARRACKS / VTS TRAIN   R&D UPGRADES",
            "BULLPUP M MINE    RIGHT CLICK ORE OR PROCESSOR",
            "RAIDER TAKES BUILDINGS    DOMINION D DEPLOYS YARD",
            "RIGHT CLICK REPLICATOR   KEEP NORTH / SOUTH CLEAR",
            "SELECT A FACTORY THEN RIGHT CLICK TO SET ITS RALLY",
            v.match.tools()?"SPAWN BYPASSES COST AND TECH    TOOLS CHANGE MAP":"J LAST ALARM    END UNIT    B SIGNAL IN MISSION 2",
            "F5 REPLAY   F6 SAVE   F9 LOAD   SHIFT+F9 BACKUP",
            "WHEEL ZOOMS   MIDDLE DRAG OR ARROWS PAN   HOME BASE",
            "G GUARD / ESCORT   P PATROL   F7 REPORT   F10 TERRAIN",
            "F12 LIGHT    SHIFT F12 CYCLE LENGTH    F11 MAPS"};
        for (int j=0;j<13;++j) c.label(286,242+j*38.f,lines[j],j>=10?blue:paper,2);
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
void View::draw(SDL_Renderer* r,bool alwaysBars) {
    if (playback) {
        playback->draw(r,alwaysBars);
        Canvas badge(r,screen.density);
        button(badge,ox+mapW()/2-200,oy+10,395,36,"REPLAY   F5 STOP   TAB SPEED",ink,gold);
        return;
    }
    if (showArt) art.load(r);
    Canvas c(r,screen.density);
    c.color(ink); wi::ui::require(SDL_RenderClear(r));
    auto* a=focus();
    clampView();
    art.hd.frame();
    const auto skyNow=sky(world.light.position(world.ticks,subTick));
    art.darkness=skyNow.darkness;
    art.nightMasks.clear();
    for (int team=0;team<world.sides();++team) art.shortage[team]=world.grid(team).brownout();
    // The map has its own magnification. The frame drawn later tidies its edge.
    c.magnify(scale());
    const auto corner=toMap(ox,oy),extent=toMap(mapW(),mapH());
    const SDL_Rect clip{int(corner.x),int(corner.y),int(extent.x)+2,int(extent.y)+2};
    wi::ui::require(SDL_SetRenderClipRect(r,&clip));
    const auto shroud=terrain(c,*this);
    scars(c,*this);
    effects(c,*this,true);
    // Whatever stands further south covers what is behind it.
    std::vector<std::pair<float,const Actor*>> order;
    for (const auto& b:world.all)
        if (b.alive() && world.seen(side,b) && !(b.kind==bullpup && b.service && world.docked(b.home)==b.id)) {
            const int lift=b.exitFrom>=0?10:b.kind<eagle?5:portable(b.kind)?7:b.kind==hrc?43:b.kind==processor?32:b.kind==replicator?84:
                           b.kind==wall || tower(b.kind)?14:30;
            order.push_back({point(b).y-(portable(b.kind)?0:16)+2.f*lift,&b});
        }
    std::stable_sort(order.begin(),order.end(),[](auto& l,auto& r){return l.first<r.first;});
    std::array<bool,limit> painted{};
    for (std::size_t i=0;i<order.size();++i) painted[i]=drawBody(c,*this,*order[i].second);
    // Ruins and living buildings have authored night materials. Smoke,
    // shots and blasts in front of them must not inherit their cutouts.
    if (world.effects.empty()) lighting.paint(r,*this,skyNow);
    else lighting.paint(r,*this,skyNow,[&]{ effects(c,*this,false); });
    art.nightMasks.clear();
    for (const auto& span:shroud) c.box(span.x,span.y,span.w,span.h,0x101d24);
    const int hovered=pick(x,y);
    for (std::size_t i=0;i<order.size();++i) {
        const auto& actor=*order[i].second;
        indicators(c,*this,actor,painted[i],alwaysBars || hovered==actor.id);
    }
    if (const auto* story=match.story();story && valid(story->beacon) && !match.linked) {
        const float reach=32.f*story->reach+16,bx=px(story->beacon)+16,by=py(story->beacon)+16;
        const float pulse=float(world.ticks%25)*.3f;
        outline(c,bx-reach,by-reach,2*reach,2*reach,gold); outline(c,bx-8-pulse,by-8-pulse,16+2*pulse,16+2*pulse,paper);
        button(c,bx-34,by-reach-18,68,16,"BEACON",ink,gold);
    }
    if (drag) {
        const auto at=toMap(x,y),b=base();
        outline(c,b.x+startX,b.y+startY,at.x-b.x-startX,at.y-b.y-startY,blue);
    }
    const int p=locate(x,y);
    const auto& v=*this;
    if (valid(p)) {
        if (tool>=0 && tool<count) {
            const auto& d=spec[tool];
            const bool ok=world.fits(tool,p) && (brush || world.near(side,p,tool));
            const auto color=ok?blue:red;
            if (tool==generator || tool==hrc || tool==hq)
                structurePose(c,v,tool,v.px(p),v.py(p),side,true);
            outline(c,float(v.px(p)),float(v.py(p)),32.f*d.w-1,32.f*d.h-1,color);
            if (factory(tool) || tool==processor) outline(c,float(v.px(p)),v.py(p)+32.f*d.h,32.f*d.w-1,31,gold);
        } else if (tool==unfold) {
            const bool ok=a && world.canSettle(a->id,p);
            structurePose(c,v,hq,v.px(p),v.py(p),side,true);
            outline(c,float(v.px(p)),float(v.py(p)),32.f*spec[hq].w-1,32.f*spec[hq].h-1,ok?blue:red);
        } else outline(c,float(v.px(p)),float(v.py(p)),31,31,tool>=0?gold:paper);
    }
    wi::ui::require(SDL_SetRenderClipRect(r,nullptr));
    c.magnify(1);
    control(c,*this,a);
    objectives(c,*this);
    if (world.result) button(c,ox+mapW()/2-167,oy+10,334,34,world.result==3?"DRAW":
        world.sides()==4?(world.result==1?"VICTORY":"DEFEAT"):world.result==1?"WEST VICTORY":"EAST VICTORY",ink,gold,2);
    std::string tip=directive==defend?"GUARD AREA OR ESCORT AN ALLY":directive==patrol?"PATROL   /   CLICK OTHER END":assault?"ATTACK MOVE   /   CLICK DESTINATION":
        std::string(paused?"PAUSED   /   SPACE TO RUN    ":"RIGHT CLICK TO MOVE, MINE OR ATTACK    ")+(match.free()?"F2 SWITCH TEAM":match.setup.fourWay()?"LAST BASE STANDING":match.tools()?"F2 TEAM   ESC MENU":"ESC MENU");
    if (world.visible(side,p) && world.ore[p]) tip="GALAXITE   "+to_string(world.ore[p])+"   /   SEND A BULLPUP";
    if (auto* hover=world.get(hovered);hover && world.seen(side,*hover)) tip=std::string(factionName(world,hover->side))+"   "+hover->def().name+
        "   /   HP "+to_string(hover->hp)+"   /   "+to_string(col(p))+", "+to_string(row(p));
    if (tool>=0) tip=(brush?"FREE TOOL   /   ":"BUILD   /   ")+std::string(tool<count?spec[tool].name:
        tool==waterBrush?"RIVER":tool==bridgeBrush?"BRIDGE":tool==roadBrush?"ROAD":
        tool==unfold?"CONSTRUCTION YARD":tool==addOre?"ORE":tool==addRock?"ROCK":tool==damage?"DAMAGE":"ERASE")+"   /   RIGHT CLICK TO CANCEL";
    if (const float rx=x-shift();rx>=panel && rx<1416 && y>=144 && y<434) {
        const int hover=2*(int(y-144)/58)+int(rx-panel)/172;
        const auto list=items();
        if (hover<int(list.size()) && list[hover].k<count) {
            const auto& item=list[hover];
            const auto& d=spec[item.k];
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
    const auto artLabel=showArt && art.types?to_string(art.types)+"/25 "+(art.sharp && !art.hd.empty()?"HD":"CLASSIC"):"BUILT-IN";
    c.label(24,foot+863,"F3 "+artLabel+"  F5 REPLAY  F7 REPORT  F8 ART  ESC "+(match.free()?"BACK":"MENU"),muted);
    const char* phases[]{"DAWN","DAY","DUSK","NIGHT"};
    const auto& sun=world.light;
    const int phaseNow=sun.nearest(world.ticks);
    button(c,476,foot+850,126,36,std::string("F12   ")+phases[phaseNow],slate,phaseNow==3?light:gold);
    button(c,608,foot+850,82,36,sun.minutes?to_string(sun.minutes)+" MIN":"FIXED",slate,sun.minutes?blue:paper);
    if (sun.minutes) c.box(476,foot+884,214*float(sun.position(world.ticks,subTick))/4,2,blue);
    button(c,704,foot+850,166,36,std::string("F10   ")+terrainName(biome),slate,gold);
    button(c,884,foot+850,164,36,"F1   GUIDE",slate,blue);
    overlay(c,*this);
}
}

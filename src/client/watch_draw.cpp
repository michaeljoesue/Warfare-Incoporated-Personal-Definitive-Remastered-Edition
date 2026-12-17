#include "watch_view.hpp"
#include "art.hpp"
#include "atlas_view.hpp"
#include <algorithm>
#include <cmath>

namespace wi::watch::ui {
namespace {
using atlas::ui::Canvas;
using atlas::ui::Color;
using std::to_string;
constexpr Color night=0x0c171d,card=0x14282f,edge=0x35494c,white=0xf3eedc,muted=0x99b6b4;
constexpr Color mint=0x64e4c6,gold=0xffc069,coral=0xff775f,blue=0x96c7ff;
constexpr Color stripe[]{mint,blue,gold};

void meter(Canvas& c,float u,float v,float w,float h,int n,int full,Color tone) {
    c.box(u,v,w,h,0x09181e);
    if (n>0) c.box(u,v,w*n/full,h,tone);
}
void boulder(Canvas& c,float u,float v,int seed) {
    float z=float(seed%7);
    c.box(u,v,42,42,0x453735);
    c.box(u+2,v,39,35,0x6a4436);
    c.box(u+3,v+2,35,25,0x955c41);
    c.box(u+6,v+2,30,17+z,0xb6774e);
    c.box(u+7,v+2,21+z,3,0xe3a973);
    c.box(u+10+z,v+8,14,2,0xc8895c);
    c.box(u+27,v+20,10,4,0x75402e);
    c.box(u+3+z,v+24,6,7,0x774835);
    c.line(u+23,v+22,u+17,v+28,0x663528);
}
void arena(Canvas& c) {
    c.box(left-2,top-2,right-left+4,bottom-top+4,edge);
    for (int j=0;j<height;++j) for (int i=0;i<width;++i) {
        const auto u=left+tile*i,v=top+tile*j;
        const int r=(i*67+j*79+i*j*41)%193;
        if (!ground().open(i,j)) { boulder(c,u,v,r); continue; }
        const bool road=(i<15 && j==6) || (i>=13 && (j==4 || j==8)) ||
            ((i==14 || i==19) && j>4 && j<8);
        const Color sand[]{0x534c3c,0x524c3d,0x514a3b,0x544d3e,0x514c3f};
        c.box(u,v,tile,tile,road?0x675942:sand[r%5]);
        if (road) {
            for (float d:{9.f,30.f}) {
                c.box(u,v+d,42,3,0x554833);
                c.box(u,v+d+3,42,1,0x837257);
                c.box(u+5,v+d,3,3,0x675942);
                c.box(u+27,v+d,3,3,0x675942);
            }
        } else if (r%9==1) {
            c.box(u+9,v+15,16,5,0x363a2b);
            c.box(u+13,v+10,5,8,0x737439);
            c.box(u+17,v+13,8,4,0x8b8a53);
            c.box(u+20,v+9,3,5,0xa7a45e);
        }
        c.box(u+5+r%30,v+5+r%23,4,2,0x3b382d);
        c.box(u+5+r%30,v+4+r%23,3,1,0x9c855a);
        c.box(u+5+r%25,v+10+r%27,2,2,0x736247);
        if (!(i%2) && !(j%2)) { c.box(u,v,4,1,0x8b795a); c.box(u,v,1,4,0x8b795a); }
    }
    for (int i=0;i<21;++i) {
        c.box(x(line),top+8+i*25.f,2,12,0x88af93);
        c.box(x({23,0}),top+8+i*25.f,2,12,0xcc7654);
    }
    for (int j:{4,6,8}) c.mark(x(line),y({9,j}),17,0xb6e4c3);
    for (int j:{2,6,10}) {
        const float u=x({23,j}),v=y({23,j});
        for (int k=0;k<2;++k) {
            c.line(u+9+k*8,v-6,u+3+k*8,v,coral);
            c.line(u+3+k*8,v,u+9+k*8,v+6,coral);
        }
    }
    auto tag=[&](float u,const std::string& text,Color tone) {
        c.box(u,top+8,float(text.size())*8+18,20,night);
        c.label(u+9,top+14,text,tone);
    };
    tag(left+9,"WEST  /  01",white);
    tag(x(line)-46,"HOLD LINE",mint);
    tag(right-117,"EAST ENTRY",coral);
}
void beacon(Canvas& c,const Match& m) {
    const float u=x(relay),v=y(relay);
    const Color tone=m.baseHP()>35?mint:coral;
    c.box(u-20,v-12,46,36,0x2b2b27);
    c.box(u-21,v-18,42,34,night);
    c.box(u-18,v-16,36,28,0x697a78);
    c.box(u-14,v-12,28,19,0x344951);
    for (int j=0;j<4;++j) c.box(u-11,v-10+j*4.f,22,2,0x192b32);
    c.box(u-17,v+8,34,3,tone);
    if (m.baseHP()) {
        for (int i:{-1,1}) {
            c.line(u+i*12,v-8,u,v-53,white);
            c.line(u+i*10,v-7,u,v-30,muted);
        }
        c.box(u-2,v-56,4,45,0xc4d8cf);
        c.box(u-9,v-37,18,4,0x354952);
        c.box(u-8,v-38,16,2,white);
        c.box(u-4,v-58,8,8,m.clock()%60<32?tone:gold);
    }
    c.box(u-35,v+24,70,22,night);
    c.label(u-21,v+27,"RELAY",white);
    meter(c,u-30,v+38,60,4,m.baseHP(),towerHP,tone);
}

Frame positions(const Match& m) {
    Frame f;
    for (int i=0;i<m.size();++i) {
        const auto& a=m.unit(i);
        if (!a.alive()) continue;
        const float part=float(m.clock()%beat)/beat;
        f.marks[f.size++]={x(a.at)+(x(a.next)-x(a.at))*part,y(a.at)+(y(a.next)-y(a.at))*part,i};
    }
    std::sort(f.marks.begin(),f.marks.begin()+f.size,[](Mark a,Mark b) {
        return a.y==b.y?a.id<b.id:a.y<b.y;
    });
    return f;
}
void troops(Canvas& c,SDL_Texture* texture,const View& v,const Frame& f) {
    const auto& m=v.sim;
    if (v.selected && field(v.mouse.x,v.mouse.y)) {
        const auto cmd=v.context(v.mouse.x,v.mouse.y);
        if (cmd.verb==Verb::move)
            c.mark(x(cmd.cell),y(cmd.cell),19,m.accepts(cmd)?white:coral);
    }
    for (int j=0;j<f.size;++j) {
        const auto [u,b,i]=f.marks[j];
        const auto& a=m.unit(i);
        const bool ally=i<guards;
        const bool selected=ally && (v.selected&(1u<<i));
        const auto tone=ally?stripe[i]:coral;
        if (selected && (a.order==Verb::move || a.order==Verb::retreat)) {
            const auto gx=x(a.goal),gy=y(a.goal);
            for (int k=1;k<20;++k) c.box(u+(gx-u)*k/20,b+(gy-b)*k/20,2,2,tone);
            c.mark(gx,gy,9,tone);
        }
        if (a.flashed && m.clock()-a.flashed<7) {
            const float tx=x(a.aim),ty=y(a.aim)-(a.aim==relay?6:19);
            c.line(u,b-18,tx,ty,ally?0xffe7aa:coral);
            c.box(tx-3,ty-3,7,7,gold);
            c.box(tx-1,ty-1,3,3,white);
        }
        if (selected) c.mark(u,b-11,20,tone);
        if (!ally && f.pick(v.mouse.x,v.mouse.y)==i) c.mark(u,b-11,20,coral);
        const auto pose=a.gait.pose(1);
        const auto clip=client::infantryClip(pose);
        const SDL_FRect dest{u-26,b-42.25f,52,58.5f};
        client::require(SDL_SetTextureColorMod(texture,255,ally?255:125,ally?255:102));
        client::require(SDL_RenderTexture(c.r,texture,&clip,&dest));
        const auto bearing=ux::compass[pose.facing];
        const float gx=u+bearing.x*15,gy=b-17+bearing.y*8;
        c.line(u,b-16,gx,gy+1,night);
        c.line(u,b-17,gx,gy,white);
        if (a.flashed && m.clock()-a.flashed<5) c.box(gx-2,gy-2,5,5,gold);
        if (ally) {
            c.box(u-9,b+6,18,13,night);
            c.label(u-4,b+8,to_string(i+1),tone);
        } else {
            c.line(u-5,b+5,u,b+10,coral); c.line(u,b+10,u+5,b+5,coral);
        }
        c.box(u-16,b-48,32,6,night);
        meter(c,u-15,b-47,30,4,a.hp,ally?guardHP:raiderHP,a.hit && m.clock()-a.hit<8?white:tone);
    }
    if (v.dragging) {
        const auto a=v.press,b=v.mouse;
        c.line(a.x,a.y,a.x,b.y,mint); c.line(a.x,b.y,b.x,b.y,mint);
        c.line(b.x,b.y,b.x,a.y,mint); c.line(b.x,a.y,a.x,a.y,mint);
    }
}

std::string actionLabel(const Pawn& a) {
    if (!a.alive()) return "DOWN";
    if (a.order==Verb::retreat) return "RETREAT";
    if (a.order==Verb::move) return "MOVING";
    if (a.order==Verb::attack) return "FOCUS";
    return a.reload?"FIRING":"GUARD";
}
std::string eventLabel(const Record& e) {
    switch (e.event) {
        case Event::open: return "SIGNAL ON";
        case Event::close: return "SIGNAL OFF";
        case Event::decide: return "AI PLAN 0"+to_string(e.actor);
        case Event::deploy: return "WAVE 0"+to_string(e.actor)+"   +"+to_string(e.value);
        case Event::shot:
            if (e.value==tower) return "RELAY HIT";
            return e.actor<guards?"GUARD "+to_string(e.actor+1)+" FIRED":"GUARD "+to_string(e.value+1)+" HIT";
        case Event::down: return e.actor<guards?"GUARD DOWN":"RAIDER DOWN";
        case Event::won: return "RELAY SECURE";
        case Event::lost: return "RELAY LOST";
    }
    return {};
}
void side(Canvas& c,const View& v) {
    const auto& m=v.sim;
    c.box(1106,116,298,584,card);
    c.label(1124,136,"SQUAD  /  01",white,2);
    c.label(1124,163,"LMB SELECT    SHIFT ADD    A ALL",muted);
    for (int i=0;i<guards;++i) {
        const auto& a=m.unit(i);
        const float b=183+68.f*i;
        const bool active=v.selected&(1u<<i);
        c.box(1114,b,282,64,active?0x233f45:0x192e34);
        c.box(1114,b,4,64,active?stripe[i]:edge);
        c.label(1132,b+12,"0"+to_string(i+1),stripe[i],2);
        c.label(1192,b+12,actionLabel(a),a.alive()?white:coral,2);
        c.label(1350,b+16,to_string(a.hp),muted);
        meter(c,1132,b+43,245,6,a.hp,guardHP,stripe[i]);
    }
    c.label(1125,412,"START ATTACK",muted);
    c.label(1125,434,m.switching()?"QUEUED":m.enabled()?"ONLINE":"OFFLINE",m.enabled()?mint:gold,2);
    c.label(1272,439,m.scenario()==Mode::manual?"G / MANUAL":"AUTO / 102",muted);
    c.box(1124,470,260,1,edge);
    c.label(1125,490,"TICK        EVENT",muted);
    const auto& log=m.log();
    if (log.empty()) c.label(1125,529,"NO CONTACT",muted);
    int row=0;
    for (auto j=log.size()>6?log.size()-6:0;j<log.size();++j) {
        const auto& e=log[j];
        const float b=518+row++*29.f;
        c.label(1125,b,to_string(e.tick),muted);
        c.label(1221,b,eventLabel(e),e.event==Event::shot?white:gold);
    }
}
}

Frame draw(SDL_Renderer* r,SDL_Texture* infantry,const View& v) {
    const auto& m=v.sim;
    Canvas c(r);
    c.color(night); client::require(SDL_RenderClear(r));
    c.box(0,0,screenW,94,card);
    c.box(36,21,6,50,gold);
    c.label(56,22,"RIDGEWATCH",white,3);
    c.label(57,60,"T05.1   /   SIGNAL CORPS",muted);
    auto badge=[&](float u,const char* name,std::string value,Color color) {
        c.label(u,23,name,muted);
        c.label(u,48,value,color,2);
    };
    badge(373,"RELAY",to_string(m.baseHP())+"%",m.baseHP()>35?mint:coral);
    badge(532,"CREDITS / GOAL",to_string(m.credits())+" / 108",gold);
    badge(752,"WAVE",to_string(m.wave())+" / 2",white);
    badge(899,"RAIDERS",to_string(m.enemies()),m.enemies()?coral:muted);
    badge(1031,"SEED",to_string(m.seed()),white);
    badge(1147,"TICK",to_string(m.clock()),white);
    badge(1302,"SPEED",v.paused?"PAUSE":to_string(v.speed)+"X",v.paused?gold:mint);
    c.label(left,116,m.scenario()==Mode::delivery?"01  /  HOLD THE RELAY":"02  /  MANUAL SIGNAL",white,2);
    c.label(598,121,"DEFEND THE RELAY   /   REPULSE TWO WAVES   /   REACH 108",muted);
    arena(c);
    beacon(c,m);
    const auto frame=positions(m);
    troops(c,infantry,v,frame);
    side(c,v);
    const char* keys[]{"D","S","X","G"};
    const char* orders[]{"DEFEND","HOLD","RETREAT","SIGNAL"};
    for (int j=0;j<4;++j) {
        const float u=36+262.f*j;
        const bool off=j==3 && m.scenario()!=Mode::manual;
        const auto tone=off?muted:j==0?mint:white;
        c.box(u,728,251,56,j==0?0x214540:card);
        c.box(u+13,741,30,30,night);
        c.label(u+21,748,keys[j],tone,2);
        c.label(u+58,748,orders[j],tone,2);
    }
    const bool ended=m.outcome()!=Outcome::active;
    c.box(1106,728,298,56,ended?gold:v.paused?mint:muted);
    c.label(1136,748,ended?"R   RESTART":v.paused?(m.clock()?"SPACE   RESUME":"SPACE   START"):"SPACE   PAUSE",night,2);
    std::string hint="Right-click ground to move or a raider to focus fire. Drag to select.";
    if (!m.wave() && m.scenario()==Mode::manual && !m.enabled()) hint="G toggles the signal. While offline no new wave can be planned.";
    if (v.paused) hint=m.commands().empty()?"D positions the squad at the line. Press SPACE to start.":"Orders set. Press SPACE to run.";
    if (SDL_GetTicks()<v.expires) hint=v.status;
    if (ended) {
        const bool win=m.outcome()==Outcome::won;
        const auto tone=win?mint:coral;
        c.box(339,365,444,112,night);
        c.box(339,365,444,4,tone);
        c.label(374,391,win?"RELAY SECURE":"RELAY LOST",tone,3);
        c.label(375,444,"TICK "+to_string(m.clock())+"    /    R TO RESTART",white);
        hint=win?"Both waves repelled. Relay intact. The convoy reached its target.":"The relay fell. Press R and move your squad forward with D.";
    }
    c.label(37,811,hint,white,2);
    c.label(38,866,"F1 CONVOY    F2 MANUAL    1-3 SELECT    A ALL    TAB SPEED    R RESET    N SEED    F6 SAVE    F9 LOAD    ESC EXIT",muted);
    return frame;
}
}

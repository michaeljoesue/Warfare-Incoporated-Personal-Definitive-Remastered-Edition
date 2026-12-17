#include "p2_view.hpp"
#include <string>
#include <cmath>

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
    const char* flag(Cell p) const {
        return p==p2::rally?"B":p==p2::north?"C":p==p2::south?"N":"X";
    }
    void marker(float px,float py,float radius,Uint32 color) const {
        for (float m:{-1.f,1.f}) {
            box(px+m*radius-1.5f,py-3,3,6,ink);
            box(px-3,py+m*radius-1.5f,6,3,ink);
            box(px+m*radius-1,py-2,2,4,color);
            box(px-2,py+m*radius-1,4,2,color);
        }
    }

    void highlight(float px,float py,float d) const {
        const auto h=std::max(4.f,d*.56f);
        const float t=h>8?2.f:1.25f;
        const float w=std::max(2.f,h*.68f);
        for (float a:{-1.f,1.f}) for (float b:{-1.f,1.f}) {
            box(px+a*h-(a>0?w:0),py+b*h-(b>0?t:0),w,t,mint);
            box(px+a*h-(a>0?t:0),py+b*h-(b>0?w:0),t,w,mint);
        }
    }
    void flags(bool small) const {
        const auto active=v.shownGoal();
        std::vector<Cell> goals;
        if (v.column.grouped()) for (const auto& u:v.column.members())
            if (u.goal!=active && std::find(goals.begin(),goals.end(),u.goal)==goals.end())
                goals.push_back(u.goal);
        goals.push_back(active);
        for (auto goal:goals) {
            const auto color=goal==active?gold:paper;
            if (small) {
                const float k=radar.w/128;
                const float tx=radar.x+(goal.x+.5f)*k,ty=radar.y+(goal.y+.5f)*k;
                marker(tx,ty,6,color); box(tx-2,ty-2,4,4,color);
                continue;
            }
            const float tx=x(goal.x+.5f),ty=y(goal.y+.5f);
            const float radius=std::max(11.f,v.scale*.62f);
            if (goal==active && v.cue==Cue::changed)
                marker(tx,ty,radius+float(v.feedback)*1.6e-8f,gold);
            marker(tx,ty,radius,color);
            const float tagY=ty-radius-29<field.y?ty+radius+5:ty-radius-27;
            box(tx-11,tagY,22,22,ink);
            label(tx-5,tagY+4,flag(goal),2,color);
        }
    }

    void routes() const {
        if (v.panel!=Panel::timing || !v.column.split() || v.selected.count()>24) return;
        const float d=std::clamp(v.scale*.17f,2.f,4.f);
        const int width=v.grid.width();
        const auto roster=v.column.members();
        for (unsigned i=0;i<p2::count;++i) {
            if (!v.selected[i]) continue;
            const auto& u=roster[i];
            if (u.bay<0 || u.arrived) continue;
            // Only show confirmed reservations, including the old
            // suffix while a replacement is still pending.
            for (int k:u.exit) {
                const auto px=x(float(k%width)+.5f),py=y(float(k/width)+.5f);
                box(px-d/2-1,py-d/2-1,d+2,d+2,ink);
                box(px-d/2,py-d/2,d,d,u.diverting?gold:mint);
            }
        }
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
        routes();
        const bool partial=!v.selected.all();
        std::size_t i=0;
        for (const auto& u:v.column.members()) {
            const auto [p,angle]=v.poses.sample(i++,v.alpha,v.smooth);
            const float px=x(float(p.x)),py=y(float(p.y)),d=z*.94f;
            if (px<-z || px>field.w+z || py<field.y-z || py>field.y+field.h+z) continue;
            auto* rover=art.rover.get();
            SDL_FRect body{px-d/2+d*.08f,py-d/2+d*.11f,d,d};
            mod(rover,0x4c3022);
            require(SDL_RenderTextureRotated(r,rover,nullptr,&body,angle,nullptr,SDL_FLIP_NONE));
            body.x=px-d/2; body.y=py-d/2;
            if (partial && v.selected[i-1]) mod(rover,0x80ffdc);
            else mod(rover,u.arrived?0xbaffd4:0xffffff);
            require(SDL_RenderTextureRotated(r,rover,nullptr,&body,angle,nullptr,SDL_FLIP_NONE));
            if (partial && v.selected[i-1]) highlight(px,py,d);
            if (v.panel==Panel::orders && v.priorBookings[i-1]) {
                // This mark follows the issue-time roster, not the current selection.
                const float a=std::max(3.f,.29f*d);
                box(px-a/2-1,py-.6f*d-1,a+2,a+2,ink);
                box(px-a/2,py-.6f*d,a,a,v.column.stats().retained?0x81d9ff:gold);
            }
            if (v.panel==Panel::parking) {
                const auto state=v.queues.status(v.column,i-1);
                // Top bar = stationary, lower square = yielding. Keep
                // selection corners visible when both markers apply.
                if (state.waiting) {
                    const float w=.68f*d,h=std::max(2.f,.15f*d);
                    box(px-w/2-1,py-.5f*d-1,w+2,h+2,ink);
                    box(px-w/2,py-.5f*d,w,h,state.booked?gold:coral);
                }
                if (state.yielding) {
                    const float a=std::max(3.f,.27f*d);
                    box(px-a/2-1,py+.28f*d-1,a+2,a+2,ink);
                    box(px-a/2,py+.28f*d,a,a,0x81d9ff);
                }
            } else if (u.wait && !u.arrived)
                box(px-d*.3f,py-d*.5f,d*.6f,std::max(1.f,d*.09f),gold);
        }
        flags(false);
        if (v.boxing) {
            SDL_FRect rect{std::min(v.lastX,v.anchorX),std::min(v.lastY,v.anchorY),
                           std::abs(v.lastX-v.anchorX),std::abs(v.lastY-v.anchorY)};
            tint(mint); require(SDL_RenderRect(r,&rect));
        }
        require(SDL_SetRenderClipRect(r,nullptr));
    }

    void mini() const {
        auto* ground=art.terrain.get();
        mod(ground,0x807f8a);
        require(SDL_RenderTexture(r,ground,nullptr,&radar));
        mod(ground,0xffffff);
        const float k=radar.w/128;
        const bool partial=!v.selected.all();
        std::size_t i=0;
        for (const auto& u:v.column.members()) {
            const auto p=v.poses.sample(i++,v.alpha,v.smooth).center;
            const bool picked=partial && v.selected[i-1];
            const float d=picked?3.f:2.f;
            box(radar.x+float(p.x)*k-d/2,radar.y+float(p.y)*k-d/2,d,d,
                picked?mint:partial?0xc1c4aa:u.wait?gold:mint);
        }
        const float w=field.w/v.scale,h=field.h/v.scale;
        const SDL_FRect visible{radar.x+(v.cx-w/2)*k,radar.y+(v.cy-h/2)*k,k*w,k*h};
        tint(paper); require(SDL_RenderRect(r,&visible));
        flags(true);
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
        const bool reference=v.column.parking()==flow::Parking::original;
        const bool legacy=v.column.repeat()==flow::Repeat::legacy;
        const bool prior=v.column.repeat()==flow::Repeat::adaptive;
        label(300,23,reference?"T03.15 / REF":legacy?"T03.16 / REF":
              prior?"T03.17 / REF":"T03.18 / P2",2,reference || legacy || prior?gold:muted);
        const auto paused=v.clock.suspended();
        const auto state=v.column.complete()?"COMPLETE":paused?"PAUSED":
            v.column.routing()?"PLANNING":!v.open?"GATE HELD":"IN TRANSIT";
        label(505,23,state,2,paused || !v.open?gold:mint);
        label(703,23,std::to_string(rates[v.rate])+"X",2,paper);
        label(790,23,"TICK",2,muted);
        number(934,23,s.ticks,2,paper);
        box(960,0,320,660,slate);
        box(960,0,2,660,edge);
        label(986,22,v.routes==flow::Routes::octile?"8 WAY":"4 WAY",2.2f,paper);
        label(1168,24,v.smooth?"SMOOTH":"RAW",2.0f,mint);
        box(986,58,268,2,edge);
        label(986,78,v.merge==flow::Merge::pairs?"MERGE / PAIR":
              v.merge==flow::Merge::pressure?"MERGE / LOAD":"MERGE / WAIT",1.6f,mint);
        label(1185,78,v.budget==p2::full?"FULL":"SLICED",1.6f,muted);
        mini();
        meter(357,"PASSED",s.passed,mint);
        meter(410,"ARRIVED",s.arrived,paper);
        unsigned ready=0;
        for (unsigned i=0;i<p2::count;++i)
            if (v.selected[i] && v.column.members()[i].arrived) ++ready;
        box(986,457,268,1,edge);
        const auto goal=v.shownGoal();
        const auto duration=[](unsigned ticks,unsigned cars=1) {
            const auto cs=(StepClock::period/10'000'000*ticks+cars/2)/cars;
            return std::to_string(cs/100)+"."+(cs%100<10?"0":"")+
                   std::to_string(cs%100)+" S";
        };
        if (v.panel==Panel::parking) {
            label(986,473,"EAST PARKING",1.8f,paper);
            if (!v.column.split() || v.queues.units.empty()) {
                label(986,508,"SELECTED",1.65f,muted);
                number(1255,508,unsigned(v.selected.count()),1.75f,mint);
                if (v.routes==flow::Routes::axial) label(986,544,"D FOR LIVE ORDERS",1.65f,gold);
                else {
                    label(986,544,"F8  PARKING TRIAL",1.65f,muted);
                    label(986,575,"C NORTH   N SOUTH",1.65f,gold);
                }
            } else {
                const auto east=v.queues.parking(v.column);
                const auto row=[&](float top,std::string_view name,std::string value,Uint32 color) {
                    label(986,top,name,1.6f,color);
                    label(1255-10.2f*float(value.size()),top,value,1.7f,paper);
                };
                row(499,"NO BAY",std::to_string(east.unbooked),coral);
                row(524,"BOOKED WAIT",std::to_string(east.booked),gold);
                row(549,"YIELDING",std::to_string(east.yielding),0x81d9ff);
                row(574,"NEXT START",east.next?duration(east.next):std::string("--"),muted);
                row(599,"MAX WAIT",duration(east.longest),muted);
            }
        } else if (v.panel==Panel::search) {
            if (!v.response.total) {
                label(986,474,"ROUTE SEARCH",1.85f,paper);
                label(986,513,"F9   PARKED",1.7f,mint);
                label(986,543,"F10  GATE OPEN",1.7f,mint);
                label(986,573,"F11  SHORT GAP",1.7f,mint);
                label(986,601,"SHIFT FOR T03.17",1.6f,muted);
            } else {
                const auto row=[&](float top,std::string_view name,std::string value,Uint32 color) {
                    label(986,top,name,1.6f,muted);
                    label(1255-10.2f*float(value.size()),top,value,1.7f,color);
                };
                row(474,"NODES",std::to_string(s.expanded-v.orderNodes),mint);
                row(499,"PEAK / TICK",std::to_string(v.peakNodes),paper);
                row(524,"SEARCHES",std::to_string(s.searches-v.orderSearches),paper);
                row(549,"RETRIES",std::to_string(s.retries),gold);
                row(574,"RETRY NODES",std::to_string(s.retryNodes),gold);
                const int hundredths=int(std::lround(100*std::sqrt(double(v.parkingRadius2()))));
                const auto radius=std::to_string(hundredths/100)+"."+(hundredths%100<10?"0":"")+std::to_string(hundredths%100);
                row(599,"PARKED MAX",s.arrived?radius+" CELLS":"--",0x81d9ff);
            }
        } else if (v.panel==Panel::orders) {
            const auto& a=v.response;
            if (!a.total) {
                label(986,474,"LATEST ORDER",1.8f,mint);
                label(986,515,"F9  REPEAT TRIAL",1.7f,paper);
                label(986,546,"N  SEND SOUTH",1.7f,gold);
                label(986,578,"SHIFT F9  T03.17",1.7f,muted);
            } else {
                const auto line=[&](float top,std::string_view name,std::string value,Uint32 color) {
                    label(986,top,name,1.6f,muted);
                    label(1255-10.2f*float(value.size()),top,value,1.7f,color);
                };
                const auto ratio=[](unsigned n,std::size_t total) {
                    return std::to_string(n)+" / "+std::to_string(total);
                };
                line(474,"ELAPSED",duration(s.ticks-a.issued),paper);
                line(499,"STARTED",ratio(a.started,a.total),mint);
                line(524,"LAST START",a.last?duration(a.last):std::string("--"),paper);
                line(549,"PEAK STOP",duration(v.peakStop),gold);
                line(574,"KEPT",ratio(s.retained,v.priorBookings.count()),0x81d9ff);
                line(599,"NODES",std::to_string(s.expanded-v.orderNodes),paper);
            }
        } else if (v.panel==Panel::queues) {
            const auto& log=v.queues;
            if (log.units.empty()) {
                label(986,475,"QUEUE TIMES",1.9f,mint);
                label(986,511,"SELECTED",1.65f,muted);
                number(1255,510,unsigned(v.selected.count()),1.8f,paper);
                if (v.routes==flow::Routes::axial) label(986,546,"D FOR LIVE ORDERS",1.8f,gold);
                else {
                    label(986,546,"C  SEND NORTH",1.8f,gold);
                    label(986,574,"N  SEND SOUTH",1.8f,gold);
                }
            } else {
                // Gate waits are serial in P2. East and west queues can
                // contain many vehicles, so show per-vehicle averages.
                unsigned gate=0,peak=0,west=0,east=0,yielded=0;
                for (const auto& q:log.units) {
                    gate+=q.gate;
                    peak=std::max(peak,q.gate);
                    west+=q.west;
                    east+=q.unbooked+q.launch;
                    yielded+=q.yielding!=0;
                }
                const auto row=[&](float top,std::string_view name,std::string value,Uint32 color) {
                    label(986,top,name,1.6f,muted);
                    label(1255-10.2f*float(value.size()),top,value,1.7f,color);
                };
                row(474,"ELAPSED",duration(log.last-log.issued),mint);
                row(499,"GATE TOTAL",duration(gate),gold);
                row(524,"GATE MAX",duration(peak),paper);
                row(549,"WEST AVG",duration(west,p2::count),paper);
                row(574,"EAST AVG",duration(east,p2::count),paper);
                row(599,"YIELDED",std::to_string(yielded)+" / 500",mint);
            }
        } else if (v.panel==Panel::timing) {
            const auto& a=v.response;
            label(986,474,"STARTED",1.75f,mint);
            const auto count=std::to_string(a.started)+" / "+std::to_string(a.total);
            label(1255-11.4f*float(count.size()),473,count,1.9f,mint);
            const auto row=[&](float top,std::string_view title,unsigned ticks) {
                label(986,top,title,1.65f,muted);
                const auto value=ticks?duration(ticks):std::string("--");
                label(1255-10.8f*float(value.size()),top,value,1.8f,ticks?paper:muted);
            };
            row(501,"FIRST",a.first);
            row(529,"HALF",a.half);
            row(557,"LAST",a.last);
        } else if (v.panel==Panel::diagnostics) {
            label(986,474,"PEAK WAIT",1.7f,muted);
            label(1155,474,duration(s.longest),1.7f,gold);
            label(986,501,"NODES",1.65f,muted);
            number(1255,500,s.expanded,1.8f,paper);
            label(986,529,"PEAK / TICK",1.65f,muted);
            number(1255,528,s.peak,1.8f,paper);
        } else {
            const auto group=v.active<0?std::string("SELECTED"):"GROUP "+std::to_string(v.active+1);
            label(986,474,group,1.75f,mint);
            number(1255,472,unsigned(v.selected.count()),2.2f,mint);
            label(986,501,"AT RALLY",1.65f,muted);
            number(1255,500,ready,1.85f,paper);
            for (int i=0;i<9;++i) {
                const float left=986+30.f*i;
                box(left,525,26,23,v.active==i?mint:v.groups[i].any()?edge:ink);
                label(left+9,531,std::to_string(i+1),1.6f,
                      v.active==i?ink:v.groups[i].any()?paper:muted);
            }
        }
        if (v.panel==Panel::timing) {
            if (v.response.total) {
                label(986,591,"KEPT "+std::to_string(s.retained),1.6f,mint);
                label(1103,591,"REROUTED "+std::to_string(s.diverted),1.6f,gold);
            } else label(986,591,"GIVE A RALLY ORDER",1.6f,gold);
        } else if (v.panel==Panel::diagnostics) {
            label(986,562,"ROUTES KEPT",1.65f,muted);
            const auto kept=std::to_string(s.inherited)+" / "+std::to_string(s.candidates);
            label(1255-10.8f*float(kept.size()),561,kept,1.8f,mint);
            label(986,590,"GATE REUSE",1.65f,muted);
            number(1255,589,s.continued,1.8f,mint);
        } else if (v.panel==Panel::selection) {
            label(986,563,"ORDER "+std::to_string(v.column.serial()-1),1.6f,muted);
            label(1123,563,std::string(flag(goal))+" "+std::to_string(goal.x)+" / "+
                  std::to_string(goal.y),1.65f,gold);
            label(986,591,"WAITING",1.6f,muted);
            number(1256,590,s.waiting,1.75f,gold);
        }
        const char* tip=v.cue==Cue::changed?"RALLY UPDATED":
            v.cue==Cue::unchanged?"ALREADY TARGETED":
            v.cue==Cue::invalid?"PICK OPEN GROUND EAST":
            v.cue==Cue::saved?"GROUP SAVED":v.cue==Cue::missing?"GROUP EMPTY":
            v.cue==Cue::empty || v.selected.none()?"SELECT UNITS FIRST":
            v.panel==Panel::search?(v.active==1 && v.selected.count()==125 && v.column.serial()==3?
                "N  SEND 125 SOUTH":"U FOR ORDER TIMES"):
            v.panel==Panel::orders?(v.active==1 && v.selected.count()==125 && v.column.serial()==3?
                "N  SEND 125 SOUTH":"U FOR SELECTION"):
            v.panel==Panel::parking?"ALL 500 / E TO CLOSE":
            v.panel==Panel::queues?(v.queues.units.empty()?"Q FOR SELECTION":"ALL 500 / Q TO CLOSE"):
            v.panel==Panel::timing?"T FOR SELECTION":
            v.panel==Panel::diagnostics?(v.handoff==flow::Handoff::carry?"F2  CARRY / RESET":"F2  REBUILD / RESET"):
            v.routes==flow::Routes::axial?"D FOR LIVE ORDERS":
            v.response.total?"T FOR START TIMES":"CTRL 1 TO 9 SAVES";
        label(986,625,tip,1.8f,v.cue==Cue::invalid || v.cue==Cue::baseline?coral:mint);
        box(0,660,1280,60,ink);
        box(0,660,1280,2,edge);
        const auto key=[&](float pos,std::string_view k,std::string_view action) {
            label(pos,684,k,1.65f,mint);
            label(pos+float(k.size())*10+7,684,action,1.65f,paper);
        };
        key(22,"LMB","SELECT");
        key(146,"RMB","RALLY");
        key(258,"A","ALL");
        key(331,"1 TO 9","RECALL");
        key(489,"B C N","FLAGS");
        key(623,"H","FIND");
        key(710,"SPACE",paused?"RESUME":"PAUSE");
        key(855,"TAB","SPEED");
        key(970,"G",v.open?"CLOSE":"OPEN");
        key(1065,"R","RESET");
        key(1152,"L","SEARCH");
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

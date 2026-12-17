#include "p3_view.hpp"
#include <string>
#include <cmath>

namespace wi::client::cross {
namespace {
constexpr Uint32 ink=0x0b1b22,slate=0x122830,edge=0x2c444b,paper=0xe8f3ee;
constexpr Uint32 lime=0xc9f788,lilac=0xe6bcff;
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
    static void mod(SDL_Texture* texture,Uint32 color) {
        require(SDL_SetTextureColorMod(texture,Uint8(color>>16),Uint8(color>>8),Uint8(color)));
    }
    float x(float a) const { return centerX+(a-v.cx)*v.scale; }
    float y(float b) const { return v.midY()+(b-v.cy)*v.scale; }
    std::string centiseconds(std::uint64_t cs) const {
        return std::to_string(cs/100)+"."+(cs%100<10?"0":"")+std::to_string(cs%100)+" S";
    }
    std::string seconds(unsigned ticks) const { return centiseconds(std::uint64_t(ticks)*8); }
    void right(float px,float py,std::string_view text,float size,Uint32 color) const {
        label(px-6*size*float(text.size()),py,text,size,color);
    }
    void arrow(float px,float py,int direction,Uint32 color) const {
        for (int i=-3;i<=3;++i)
            box(px-direction*std::abs(i)*2,py+2*i,4,2,color);
    }
    // The rock islands occupy the exact cells removed from the two
    // approach graphs. Keep the number plates off the drivable edges.
    void approaches() const {
        const auto& s=v.traffic.stats();
        const float z=v.scale;
        for (unsigned d:{0u,1u}) {
            const Cell anchor=p3::bank(d,3,3);
            const float cx=x(anchor.x+.5f),cy=y(anchor.y+.5f);
            const float size=p3::reach*z,l=cx-size/2,t=cy-size/2;
            const auto accent=d?gold:mint;
            const float facing=float(p3::sign[d]);
            box(l+2,t+3,size,size,0x794734);
            box(l,t,size,size,0x523628);
            box(l+2,t+2,size-4,size-5,0x986349);
            box(l+3,t+3,size-6,size-8,0xbb8056);
            box(l+4,t+3,size-8,2,0xeab479);
            for (int j=1;j<10;++j) {
                const float a=l+z*(.16f+float(17*j%43)*.1f);
                const float b=t+z*(.28f+float(29*j%41)*.1f);
                box(a,b,z*.34f,z*.17f,0x9a6140);
                box(a,b,z*.24f,1,0xe9ad72);
            }
            // Axial roads on the two inner sides of each island.
            for (int i=0;i<=p3::reach;++i) for (int lane=0;lane<2;++lane) {
                const auto pos=p3::bank(d,lane?0:i,lane?i:0);
                const float px=x(pos.x+.5f),py=y(pos.y+.5f);
                box(px-z*.5f,py-z*.5f,z+.5f,z+.5f,0x805944);
                box(px-z*.42f,py-z*.42f,z*.84f,z*.84f,0x9d6e52);
                if (lane) box(px-1,py-z*.2f,2,z*.4f,accent);
                else box(px-z*.2f,py-1,z*.4f,2,accent);
            }
            for (unsigned lane=0;lane<2;++lane) {
                const auto n=d*2+lane;
                const auto pos=p3::inlet(n);
                const bool closed=(s.blocks&(1u<<n))!=0;
                const auto color=closed?coral:accent;
                const float px=x(pos.x+.5f),py=y(pos.y+.5f);
                const float bx=px-(lane?0.f:facing*z*.5f);
                const float by=py-(lane?facing*z*.5f:0.f);
                const float mx=cx+(lane?1.f:-1.f)*1.24f*z*facing;
                const float my=cy+(lane?-1.f:1.f)*1.24f*z*facing;
                const float w=std::clamp(z*1.28f,14.f,34.f);
                box(mx-w/2,my-w/2,w,w,ink);
                box(mx-w/2+1,my+w/2-4,w-2,3,color);
                const float font=w/12.f;
                label(mx-font*2.5f,my-font*4.4f,std::to_string(n+1),font,color);
                for (float offset:{-.48f,.48f}) {
                    const float xx=bx+(lane?offset*z:0.f),yy=by+(lane?0.f:offset*z);
                    box(xx-3,yy-3,6,6,ink); box(xx-2,yy-2,4,4,color);
                }
                if (closed && !s.roads[n].clearing) {
                    if (lane) box(bx-z*.5f,by-3,z,6,ink);
                    else box(bx-3,by-z*.5f,6,z,ink);
                    for (int i=0;i<5;++i) {
                        const float posn=(float(i)*.2f-.5f)*z;
                        const auto stripe=i%2?paper:coral;
                        if (lane) box(bx+posn,by-2,z*.2f,4,stripe);
                        else box(bx-2,by+posn,4,z*.2f,stripe);
                    }
                }
            }
        }
    }
    // Draw from completed waypoints to the same interpolated position
    // as the sprite. Never extend the trail to a future goal.
    void trail(const SDL_FRect* chart=nullptr) const {
        if (!v.selected() || !v.showTrail) return;
        const auto i=v.watched;
        const auto& trip=v.trails.paths[i];
        const auto& peak=v.traffic.stop(i);
        const auto& m=v.traffic.members()[i].motion;
        const auto pos=v.point(i);
        const auto tx=[&](float a){return chart?chart->x+a*chart->w/128:x(a);};
        const auto ty=[&](float a){return chart?chart->y+a*chart->h/128:y(a);};
        const auto end=trip.size()-unsigned(m.from!=m.to && m.part==m.duration);
        const auto route=[&](Uint32 color,int width) {
            tint(color);
            float a=tx(trip.front().cell.x+.5f),b=ty(trip.front().cell.y+.5f);
            const auto segment=[&](float c,float d) {
                if (a==c && b==d) return;
                const bool alongX=std::abs(c-a)>=std::abs(d-b);
                for (int n=-width;n<=width;++n) {
                    const float dx=alongX?0.f:float(n),dy=alongX?float(n):0.f;
                    require(SDL_RenderLine(r,a+dx,b+dy,c+dx,d+dy));
                }
                a=c; b=d;
            };
            for (std::size_t n=1;n<end;++n)
                segment(tx(trip[n].cell.x+.5f),ty(trip[n].cell.y+.5f));
            segment(tx(float(pos.x)),ty(float(pos.y)));
        };
        const bool close=!chart && v.scale>=15;
        route(ink,close?2:1);
        route(0x87eaff,close?1:0);
        if (chart) {
            if (peak.longest) {
                const float a=tx(peak.cell.x+.5f),b=ty(peak.cell.y+.5f);
                box(a-4,b-4,8,8,ink);
                box(a-3,b-3,6,6,gold);
                box(a-1,b-1,2,2,ink);
            }
            return;
        }
        // A small coral square marks each stop. Outline the longest stop
        // in gold, even when the unit has since driven out of view.
        for (std::size_t n=0;n<end;++n) {
            const auto& visit=trip[n];
            if (!visit.waited) continue;
            const float a=tx(visit.cell.x+.5f),b=ty(visit.cell.y+.5f);
            const bool longest=visit.cell==peak.cell && visit.waited==peak.longest;
            const float size=longest?(close?6.f:4.f):(close?3.f:1.5f);
            box(a-size-1,b-size-1,2*size+2,2*size+2,ink);
            box(a-size,b-size,2*size,2*size,longest?gold:coral);
            if (longest) box(a-2,b-2,4,4,ink);
        }
    }
    // Mark the pool of available spaces before admission. After a car
    // commits, leave only its actual goal lit until the car parks.
    void reservations() const {
        const float d=std::clamp(v.scale*.18f,1.6f,4.f);
        const auto mark=[&](Cell p,Uint32 color) {
            const float px=x(p.x+.5f),py=y(p.y+.5f);
            box(px-d-1,py-d-1,d*2+2,d*2+2,ink);
            box(px-d,py-d,d*2,d*2,color);
        };
        for (const auto& plan:v.traffic.rallies()) {
            const auto shown=plan.members&v.selection.ids;
            if (v.selected() && shown.none()) continue;
            for (Cell p:plan.reserved) mark(p,lilac);
            for (unsigned i=0;i<p3::count;++i) if (plan.members[i]) {
                const auto& u=v.traffic.members()[i];
                if (u.assigned && !u.arrived) mark(u.goal,paper);
            }
        }
    }
    void candidate(const SDL_FRect* chart=nullptr) const {
        const auto* hint=v.preview();
        if (!hint) return;
        const auto& q=hint->plan;
        const bool ok=q.status==p3::RallyStatus::accepted;
        const auto accent=ok?mint:coral;
        const float a=hint->cell.x+.5f,b=hint->cell.y+.5f;
        const float px=chart?chart->x+a*chart->w/128:x(a);
        const float py=chart?chart->y+b*chart->h/128:y(b);
        if (!chart) {
            // Outlines are proposals. Solid dots and flags remain orders.
            const float d=std::clamp(v.scale*.29f,2.f,7.f);
            for (const auto p:q.slots) {
                const float u=x(p.x+.5f),w=y(p.y+.5f);
                const SDL_FRect border{u-d-1,w-d-1,d*2+2,d*2+2};
                const SDL_FRect inner{u-d,w-d,d*2,d*2};
                tint(ink); require(SDL_RenderRect(r,&border));
                tint(ok?mint:gold); require(SDL_RenderRect(r,&inner));
            }
        }
        const float half=chart?5.f:9.f;
        if (ok) {
            for (float i:{-1.f,1.f}) for (float j:{-1.f,1.f}) {
                const float u=px+i*half,w=py+j*half;
                const float l=u-(i>0?half*.65f:0),t=w-(j>0?half*.65f:0);
                box(l-1,w-2,half*.65f+3,5,ink);
                box(u-2,t-1,5,half*.65f+3,ink);
                box(l,w-1,half*.65f+1,3,accent);
                box(u-1,t,3,half*.65f+1,accent);
            }
        } else {
            for (int pass=0;pass<2;++pass) {
                const float h=pass?1.f:2.f;
                for (float delta=-half;delta<=half;++delta) for (float j:{-1.f,1.f})
                    box(px+delta-h,py+delta*j-h,2*h+1,2*h+1,pass?accent:ink);
            }
        }
    }
    void flags(const SDL_FRect* chart=nullptr) const {
        for (const auto& plan:v.traffic.rallies()) {
            if (v.selected() && (plan.members&v.selection.ids).none()) continue;
            const float a=plan.target.x+.5f,b=plan.target.y+.5f;
            if (chart) {
                const float px=chart->x+a*chart->w/128,py=chart->y+b*chart->h/128;
                box(px-5,py-1,11,3,ink); box(px-1,py-5,3,11,ink);
                box(px-4,py,9,1,lilac); box(px,py-4,1,9,lilac);
            } else {
                const float px=x(a),py=y(b);
                box(px-2,py-24,5,25,ink);
                box(px-1,py-23,2,23,paper);
                box(px,py-24,19,13,ink);
                box(px+2,py-22,15,9,lilac);
                box(px-4,py-1,9,3,ink);
                box(px-3,py,7,1,lilac);
            }
        }
    }
    void drawSelection() const {
        const auto& pick=v.selection;
        const bool preview=pick.box.visible();
        if (!preview && pick.ids.count()<2) return;
        const auto hits=preview?v.boxed():Members{};
        const auto b=pick.box.bounds();
        if (preview) {
            require(SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND));
            require(SDL_SetRenderDrawColor(r,53,233,204,46));
            require(SDL_RenderFillRect(r,&b));
            require(SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE));
            tint(ink); require(SDL_RenderRect(r,&b));
            const SDL_FRect inner{b.x+1,b.y+1,std::max(1.f,b.w-2),std::max(1.f,b.h-2)};
            tint(mint); require(SDL_RenderRect(r,&inner));
        }
        const Members shown=preview?(pick.box.add?pick.ids|hits:hits):pick.ids;
        for (unsigned i=0;i<p3::count;++i) {
            if (!shown[i] || (i==v.watched && !preview)) continue;
            const auto p=v.point(i);
            const float px=x(float(p.x)),py=y(float(p.y));
            if (!View::inside(px,py,v.area())) continue;
            const auto color=hits[i]?paper:lime;
            const float d=std::max(3.f,v.scale*.45f);
            // Short underlines at overview scale leave adjacent cars readable.
            box(px-d,py+d-2,2*d,4,ink);
            box(px-d+1,py+d-1,2*d-2,2,color);
            if (v.scale>=14) {
                for (float sign:{-1.f,1.f}) {
                    const float xx=px+sign*d;
                    box(xx-2,py-d,4,6,ink);
                    box(xx-1,py-d+1,2,4,color);
                    box(xx-1,py+d-4,2,5,color);
                }
            }
        }
        if (preview) {
            const float left=std::clamp(b.x,4.f,field.w-136);
            const float top=b.y>=field.y+30?b.y-28:b.y+5;
            box(left,top,132,24,ink);
            label(left+9,top+6,std::string(pick.box.add?"TOTAL ":"BOX   ")+
                  std::to_string(shown.count()),1.8f,mint);
        }
    }

    void groupStats(float left) const {
        unsigned east=0,waiting=0,parked=0;
        const auto& picked=v.selection;
        for (unsigned i=0;i<p3::count;++i) if (picked.ids[i]) {
            const auto& u=v.traffic.members()[i];
            if (!v.traffic.side(i)) ++east;
            if (u.wait) ++waiting;
            if (u.arrived) ++parked;
        }
        const auto size=unsigned(picked.ids.count());
        label(left+16,92,"SELECTED "+std::to_string(size),2.f,lime);
        right(left+277,94,picked.active>=0?"GROUP "+std::to_string(digit(unsigned(picked.active))):
              "CUSTOM",1.7f,muted);
        const float w=260.f*east/float(size);
        box(left+17,119,w,4,mint);
        box(left+17+w,119,260-w,4,gold);
        label(left+17,134,"EAST "+std::to_string(east),1.8f,mint);
        right(left+277,134,"WEST "+std::to_string(size-east),1.8f,gold);
        label(left+17,163,"WAIT "+std::to_string(waiting),1.65f,paper);
        right(left+277,163,"PARKED "+std::to_string(parked),1.65f,paper);
        box(left+12,193,272,31,slate);
        label(left+20,202,"N  UNIT "+std::to_string(v.watched+1),1.7f,paper);
        const auto& car=v.traffic.members()[v.watched];
        right(left+274,202,v.following?"FOLLOWING":car.arrived?"PARKED":
              car.wait?seconds(car.wait):!v.traffic.stats().ticks ||
              (v.traffic.side(v.watched) && v.traffic.stats().ticks<=v.traffic.options().delay)?
              "NOT STARTED":"MOVING",1.6f,mint);
    }

    void inspect() const {
        if (v.watched==p3::count) return;
        const auto i=v.watched;
        const auto& car=v.traffic.members()[i];
        const auto& peak=v.traffic.stop(i);
        const bool west=v.traffic.side(i)!=0;
        const auto accent=west?gold:mint;
        const auto title="UNIT "+std::to_string(i+1);
        const auto pos=v.poses.sample(i,v.alpha,v.smooth).center;
        const float px=x(float(pos.x)),py=y(float(pos.y));
        const float d=std::max(9.f,v.scale*.8f);
        // Paint the brackets after all vehicles, including neighbours.
        for (float a:{-1.f,1.f}) for (float b:{-1.f,1.f}) {
            const float xx=px+a*d,yy=py+b*d;
            box(xx-(a>0?8.f:2.f),yy-2,10,5,ink);
            box(xx-2,yy-(b>0?8.f:2.f),5,10,ink);
            box(xx-(a>0?7.f:1.f),yy-1,9,3,paper);
            box(xx-1,yy-(b>0?7.f:1.f),3,9,paper);
        }
        const auto tag=std::to_string(i+1);
        if (View::inside(px,py,v.area())) {
            const auto tx=std::clamp(px,22.f,field.w-22);
            const auto ty=py-d-25<field.y?py+d+6:py-d-25;
            box(tx-21,ty,42,19,ink);
            label(tx-5*float(tag.size()),ty+3,tag,1.7f,accent);
        }

        const float left=v.panelLeft();
        box(left,78,294,194,ink);
        const bool multi=v.selection.ids.count()>1;
        box(left,78,4,194,multi?lime:accent);
        if (multi) groupStats(left);
        else {
            label(left+17,92,title,2.1f,accent);
            right(left+276,93,v.following?"FOLLOWING":west?"WEST":"EAST",1.8f,accent);
            box(left+17,119,259,1,edge);
            const auto line=[&](float top,std::string_view name,std::string value,Uint32 color) {
                label(left+17,top,name,1.65f,muted);
                right(left+276,top,value,1.8f,color);
            };
            line(130,"NOW",car.arrived?"PARKED":car.wait?seconds(car.wait):
                 !v.traffic.stats().ticks || (west && v.traffic.stats().ticks<=v.traffic.options().delay)?
                 "NOT STARTED":"MOVING",paper);
            line(153,"LONGEST STOP",seconds(peak.longest),gold);
            line(176,"STOP CELL",peak.longest?"X "+std::to_string(peak.cell.x)+
                 "  Y "+std::to_string(peak.cell.y):"-",paper);
            line(199,"TOTAL WAIT",seconds(peak.total),paper);
        }
        const auto button=[&](float offset,float w,std::string_view text,bool on) {
            box(left+offset,232,w,30,on?0x20514f:edge);
            if (on) box(left+offset,260,w,2,mint);
            label(left+offset+(w-9.f*float(text.size()))/2,241,text,1.5f,on?mint:paper);
        };
        button(12,86,v.following?"C FREE":"C FOLLOW",v.following);
        button(103,82,"L TRAIL",v.showTrail);
        button(190,94,v.comparison()?"T COMPARE":"I CLEAR",false);
    }

    void terrain() const {
        const auto& s=v.traffic.stats();
        const SDL_Rect clip{0,60,960,int(v.area().h)};
        require(SDL_SetRenderClipRect(r,&clip));
        const float z=v.scale;
        const SDL_FRect dst{x(0),y(0),z*128,z*128};
        auto* ground=art.terrain.get();
        mod(ground,0xffffff);
        require(SDL_RenderTexture(r,ground,nullptr,&dst));
        if (v.traffic.options().split) approaches();
        reservations();
        const int active=s.owner;
        const bool hold=!v.open || s.draining;
        const auto color=hold?coral:active<0?paper:active?gold:mint;
        for (int i=p3::mouth[0];i<=p3::mouth[1];++i) {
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
        const bool compact=v.traffic.options().split && z<12;
        const float half=compact?31.f:49.f;
        box(gx-half,gy-12,2*half,25,ink);
        box(gx-half,gy+11,2*half,2,color);
        label(gx-float(std::string_view(status).size())*5,gy-6,status,1.7f,color);
        if (!compact && active>=0 && v.open && !s.draining && !v.traffic.complete()) {
            arrow(gx+(active?-34:34),gy,active?-1:1,color);
            arrow(gx+(active?-40:40),gy,active?-1:1,color);
        }
        const auto vehicle=[&](unsigned i) {
            const auto& u=v.traffic.members()[i];
            const unsigned side=v.traffic.side(i);
            const auto pose=v.poses.sample(i,v.alpha,v.smooth);
            const float px=x(float(pose.center.x)),py=y(float(pose.center.y)),d=z*.95f;
            if (px<-z || px>field.w+z || py<field.y-z || py>field.y+v.area().h+z) return;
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
        };
        for (unsigned i=0;i<p3::count;++i) if (i!=v.watched) vehicle(i);
        // Keep the route visible through a standing queue, then draw the
        // selected vehicle above the line and its stop markers.
        trail();
        if (v.selected()) vehicle(v.watched);
        flags();
        candidate();
        drawSelection();
        inspect();
        require(SDL_SetRenderClipRect(r,nullptr));
    }

    void map(const SDL_FRect& chart) const {
        const float k=chart.w/128;
        auto* ground=art.terrain.get();
        mod(ground,0x8e8580);
        require(SDL_RenderTexture(r,ground,nullptr,&chart));
        mod(ground,0xffffff);
        for (unsigned i=0;i<p3::count;++i) {
            const auto p=v.poses.sample(i,v.alpha,v.smooth).center;
            box(chart.x+float(p.x)*k-1,chart.y+float(p.y)*k-1,2,2,v.traffic.side(i)?gold:mint);
        }
        if (v.selection.ids.count()>1) {
            for (unsigned i=0;i<p3::count;++i) if (v.selection.ids[i]) {
                const auto p=v.point(i);
                box(chart.x+float(p.x)*k-1,chart.y+float(p.y)*k-1,3,3,lime);
            }
        }
        trail(&chart);
        flags(&chart);
        if (v.watched<p3::count) {
            const auto p=v.poses.sample(v.watched,v.alpha,v.smooth).center;
            const float px=chart.x+float(p.x)*k,py=chart.y+float(p.y)*k;
            box(px-4,py-4,9,9,ink);
            box(px-3,py-3,7,7,paper);
            box(px-1,py-1,3,3,coral);
        }
        const float w=field.w/v.scale,h=v.area().h/v.scale;
        const SDL_FRect visible{chart.x+(v.cx-w/2)*k,chart.y+(v.cy-h/2)*k,k*w,k*h};
        tint(paper); require(SDL_RenderRect(r,&visible));
        candidate(&chart);
        if (!v.traffic.options().split) {
            label(985,166,"W",2,muted); label(1243,166,"E",2,muted);
        }
    }
    void stream(unsigned d,float top) const {
        const auto& t=v.traffic.stats().side[d];
        const auto color=d?gold:mint;
        box(978,top,284,124,0x162f37);
        box(978,top,3,124,color);
        arrow(d?998.f:1003.f,top+17,d?-1:1,color);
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
    void roads() const {
        const auto& s=v.traffic.stats();
        const auto row=[&](float y,std::string_view title,unsigned value) {
            label(1146,y,title,1.55f,muted);
            right(1250,y,std::to_string(value),1.8f,paper);
        };
        row(84,"BATCH",v.traffic.options().batch);
        row(114,"INSIDE",s.inside);
        row(144,"TURNS",s.turns);
        label(1146,175,v.releaseAt?"CLEAR IN":"PASS",1.5f,muted);
        if (v.releaseAt) label(1146,195,seconds(v.releaseAt-s.ticks),1.8f,coral);
        else label(1146,195,v.traffic.complete()?"DONE":!v.open?"HELD":s.draining?"SWITCH":
                  s.owner<0?"OPEN":s.owner?"WEST":"EAST",1.8f,!v.open?coral:s.owner==1?gold:mint);
        label(982,237,"ROAD",1.5f,muted);
        label(1044,237,"STATE",1.5f,muted);
        right(1145,237,"IN",1.5f,muted);
        right(1252,237,"RESTART",1.5f,muted);
        for (unsigned n=0;n<4;++n) {
            const auto& gate=s.roads[n];
            const float top=roadList+float(n)*roadHeight;
            const bool shut=(s.blocks&(1u<<n))!=0;
            const auto base=n<2?mint:gold;
            box(978,top,284,roadHeight-2,shut?0x482e2b:0x18353d);
            box(978,top,3,roadHeight-2,base);
            label(992,top+6,std::to_string(n+1),1.9f,base);
            arrow(1017,top+12,n<2?1:-1,base);
            label(1044,top+7,gate.clearing?"DRAIN":shut?"SHUT":"OPEN",1.6f,shut?coral:paper);
            right(1145,top+7,std::to_string(gate.entered),1.6f,paper);
            right(1252,top+7,gate.resumed?seconds(gate.resumed):gate.pending?"WAIT":"-",
                  1.55f,gate.resumed?mint:muted);
        }
    }

    void pace() const {
        const auto& s=v.traffic.stats();
        const auto& a=s.side[0].pace;
        const auto& b=s.side[1].pace;
        box(0,560,960,100,slate);
        box(0,560,960,2,edge);
        box(447,572,2,77,edge);
        const auto values=[&](float y,std::string title,const p3::Pace& p,Uint32 color) {
            label(465,y,title,1.7f,color);
            right(663,y,std::to_string(p.restarts),1.9f,paper);
            right(763,y,std::to_string(p.oneCell),1.9f,paper);
            right(851,y,std::to_string(p.brief),1.9f,paper);
            right(940,y,std::to_string(p.spacing),1.9f,gold);
        };
        label(465,574,"PACE",1.65f,muted);
        right(663,574,"RESTARTS",1.55f,muted);
        right(763,574,"1 CELL",1.55f,muted);
        right(851,574,"BRIEF",1.55f,muted);
        right(940,574,"GAP T",1.55f,muted);
        if (v.watched<p3::count) {
            const auto id=v.watched;
            label(20,573,"UNIT "+std::to_string(id+1)+"   LAST 8 S",1.8f,paper);
            right(421,573,"NOW",1.6f,muted);
            box(20,596,400,23,ink);
            for (unsigned j=0;j<View::window && j<v.observed();++j) {
                const auto mark=v.history[id][(v.observed()-1-j)%View::window];
                const auto color=mark==View::Mark::roll?mint:mark==View::Mark::space?gold:
                                 mark==View::Mark::wait?coral:edge;
                box(416-4.f*j,596,4,23,color);
            }
            for (int i=0;i<=8;++i) box(20+50.f*i,619,1,4,muted);
            label(20,632,"ROLL",1.6f,mint);
            label(113,632,"GAP",1.6f,gold);
            label(206,632,"STOP",1.6f,coral);
            label(307,632,"OFF / DONE",1.55f,muted);
            values(602,"UNIT "+std::to_string(id+1),v.traffic.stop(id).pace,mint);
            values(631,"ALL 500",{a.restarts+b.restarts,a.oneCell+b.oneCell,
                                a.brief+b.brief,a.spacing+b.spacing},paper);
        } else {
            label(20,573,"STOP AND GO",1.85f,mint);
            label(20,602,"1 CELL   STOP AFTER ONE MOVE",1.6f,paper);
            label(20,631,"BRIEF    STOP UP TO 0.16 S",1.6f,paper);
            values(602,"EAST",a,mint);
            values(631,"WEST",b,gold);
        }
    }

    void transit() const {
        const auto& choice=v.selection;
        Members ids=choice.ids;
        if (ids.none()) ids.set();
        const auto current=v.trails.transit.sum(ids);
        const bool old=v.baseline || v.priorRules;
        box(0,560,960,100,slate);
        box(0,560,960,2,edge);
        const std::string title=choice.ids.none()?"ALL 500":choice.active>=0?
            "GROUP "+std::to_string(digit(unsigned(choice.active))):"PICK "+std::to_string(current.size);
        label(17,572,title,1.65f,lime);
        right(238,572,"AVG WAIT",1.65f,muted);
        right(353,572,"MAX STOP",1.65f,muted);
        right(466,572,"PASSED",1.65f,muted);
        right(584,572,"FIRST OUT",1.65f,muted);
        right(693,572,"ALL OUT",1.65f,muted);
        right(807,572,"PARKED",1.65f,muted);
        right(939,572,"ALL IN",1.65f,muted);
        const auto stamp=[&](unsigned tick) {
            return tick?seconds(tick):std::string("-");
        };
        const auto row=[&](float y,std::string_view rule,Uint32 color,bool live,const TransitTotals& t) {
            const auto inkText=live?paper:muted;
            if (live) {
                box(0,y-6,960,29,0x1d3941);
                box(0,y-6,4,29,color);
                label(12,y,">",1.7f,color);
            }
            label(29,y,rule,1.7f,color);
            right(238,y,centiseconds(t.meanCs()),1.73f,inkText);
            right(353,y,seconds(t.peak),1.73f,inkText);
            const auto progress=[&](float end,const Milestone& mark) {
                right(end,y,std::to_string(mark.count)+"/"+std::to_string(t.size),1.73f,inkText);
                box(end-82,y+16,82,3,ink);
                if (mark.count) box(end-82,y+16,82.f*mark.count/float(t.size),3,color);
            };
            progress(466,t.passed);
            right(584,y,stamp(t.passed.first),1.73f,inkText);
            right(693,y,stamp(t.passed.completeAt(t.size)),1.73f,inkText);
            progress(807,t.parked);
            right(939,y,stamp(t.parked.completeAt(t.size)),1.73f,inkText);
        };
        if (!v.comparison()) {
            row(598,"LIVE",mint,true,current);
            label(18,632,"TOTAL WAIT  "+centiseconds(current.wait*8),1.65f,muted);
            label(339,632,"FIRST IN  "+stamp(current.parked.first),1.65f,muted);
            right(939,632,"P  COMPARE DEMO",1.65f,mint);
            return;
        }
        const auto prior=v.legacyPair?"T03.21":"T03.22";
        row(old?630.f:598.f,old?prior:"T03.23",old?gold:mint,true,current);
        if (v.paired) {
            row(old?598.f:630.f,old?"T03.23":prior,old?mint:gold,false,v.otherTransit.sum(ids));
        } else {
            const float y=old?598.f:630.f;
            label(29,y,old?"T03.23":prior,1.7f,muted);
            label(148,y,v.selected()?"T  COMPARE AT THIS TIME":"A  SELECT ALL THEN T TO COMPARE",1.65f,muted);
        }
    }

    void schedule() const {
        using Mode=p3::RoadPlan::Mode;
        const auto& s=v.traffic.stats();
        const auto& cfg=v.traffic.options();
        const auto& plan=v.plan;
        const bool timed=plan.mode()==Mode::scheduled;
        const bool manual=plan.mode()==Mode::manual;
        const auto next=plan.next();
        box(0,560,960,100,slate);
        box(0,560,960,2,edge);
        box(490,573,2,74,edge);
        label(20,573,timed?"ROAD PLAN  "+std::to_string(plan.applied())+" / 12":
              manual?"MANUAL CONTROL":"OPEN RUN",1.75f,paper);
        if (next) right(468,573,"NEXT IN "+seconds(next->after-s.ticks),1.7f,gold);
        else right(468,573,timed?"PLAN FINISHED":manual?"AUTO OFF":"NO CLOSURES",1.7f,muted);
        // The four strips share a linear time axis. Stop the cursor at
        // the end of the plan, even when parking takes much longer.
        const auto pos=[](unsigned tick) {
            return 42.f+426.f*float(tick)/float(p3::works.back().after);
        };
        for (unsigned n=0;n<4;++n) {
            const auto tintRoad=n<2?mint:gold;
            const float y=596.f+14.f*float(n);
            label(21,y,std::to_string(n+1),1.45f,tintRoad);
            const unsigned bit=1u<<n;
            if (timed) {
                unsigned from=0,mask=0;
                for (const auto& event:p3::works) {
                    const float start=pos(from);
                    const auto roadColor=(mask&bit)?coral:(n<2?0x32736c:0x906939);
                    box(start,y+1,pos(event.after)-start-2,9,roadColor);
                    if (mask&bit) box(start,y+4,pos(event.after)-start-2,2,0x672d26);
                    from=event.after;
                    mask=event.mask;
                }
            } else {
                box(42,y+1,340,9,(s.blocks&bit)?coral:(n<2?0x32736c:0x906939));
                right(466,y,(s.blocks&bit)?"SHUT":"OPEN",1.45f,(s.blocks&bit)?coral:tintRoad);
            }
        }
        if (timed) {
            const float cursor=pos(std::min(s.ticks,p3::works.back().after));
            box(cursor-1,593,3,60,paper);
            box(cursor-4,592,9,4,paper);
        }
        label(512,573,"TEAM",1.65f,muted);
        right(701,573,"FIRST",1.65f,muted);
        right(816,573,"MAX GAP",1.65f,muted);
        right(937,573,"DONE",1.65f,muted);
        for (unsigned d:{0u,1u}) {
            const float y=d?632.f:604.f;
            const auto& side=s.side[d];
            const auto delay=d?cfg.delay:0u;
            const bool waiting=s.ticks<delay;
            const auto color=d?gold:mint;
            label(512,y,waiting?"WEST IN":d?"WEST":"EAST",1.8f,color);
            right(701,y,waiting?seconds(delay-s.ticks):side.firstPass?
                  seconds(side.firstPass-delay):"-",1.75f,waiting?gold:paper);
            right(816,y,side.passed>=2?seconds(side.maxGap):"-",1.75f,paper);
            right(937,y,side.finish?seconds(side.finish):"-",1.75f,color);
        }
    }

    bool rallyLine(float left) const {
        using Status=p3::RallyStatus;
        std::string msg;
        if (const auto* hint=v.preview()) {
            const auto& q=hint->plan;
            const auto p=hint->cell;
            const auto n=std::to_string(q.eligible.count());
            const auto available=std::to_string(q.capacity);
            const bool ok=q.status==Status::accepted;
            switch (q.status) {
            case Status::accepted:
                msg=std::string(p.y<p3::row?"EAST  ":"WEST  ")+n+"/"+
                    std::to_string(v.selection.ids.count())+" READY   "+available+" FREE";
                break;
            case Status::noRoom: msg="NO ROOM   "+available+" FREE / "+n+" NEEDED"; break;
            case Status::invalid: msg="USE OPEN GROUND BEYOND EXIT"; break;
            case Status::wrongSide: msg="EAST > TOP RIGHT   WEST > BOTTOM LEFT"; break;
            case Status::committed: msg="VEHICLES ALREADY ENTERED"; break;
            case Status::empty: return false;
            }
            label(left,675,ok?"RMB / ENTER":"CANNOT SEND",1.65f,ok?mint:coral);
            label(left+134,675,msg,1.65f,paper);
            right(1256,675,"X "+std::to_string(p.x)+"  Y "+std::to_string(p.y),1.65f,muted);
            return true;
        }
        if (v.noticeLeft) {
            switch (v.notice.status) {
            case Status::empty: msg="SELECT VEHICLES FIRST"; break;
            case Status::invalid: msg="USE OPEN GROUND BEYOND THE EXIT"; break;
            case Status::wrongSide: msg="WRONG SIDE  EAST > TOP RIGHT   WEST > BOTTOM LEFT"; break;
            case Status::committed: msg="TOO LATE  VEHICLES ALREADY ENTERED"; break;
            case Status::noRoom: msg="NO ROOM FOR GROUP  TRY ANOTHER POINT"; break;
            case Status::accepted: break;
            }
        }
        if (!msg.empty()) {
            label(left,675,"RMB RALLY   "+msg,1.65f,coral);
            return true;
        }
        Members marked;
        unsigned points=0,parked=0;
        Cell goal{};
        for (const auto& plan:v.traffic.rallies()) {
            const auto ids=v.selection.ids&plan.members;
            if (ids.none()) continue;
            marked|=ids; ++points; goal=plan.target;
        }
        if (v.noticeLeft) {
            const auto n=unsigned(v.notice.accepted.count());
            msg=std::to_string(n)+" SENT   "+std::to_string(v.requested-n)+" SKIPPED";
        } else if (points) {
            for (unsigned i=0;i<p3::count;++i)
                if (marked[i] && v.traffic.members()[i].arrived) ++parked;
            msg=std::to_string(parked)+"/"+std::to_string(marked.count())+" AT RALLY";
        }
        if (v.replaySkipped) msg+="   REPLAY SKIPPED "+std::to_string(v.replaySkipped);
        else if (points==1) msg+="   X "+std::to_string(goal.x)+"  Y "+std::to_string(goal.y);
        else if (points>1) msg+="   "+std::to_string(points)+" ORDERS";
        if (msg.empty()) return false;
        label(left,675,"RMB RALLY",1.65f,lilac);
        label(left+117,675,msg,1.65f,paper);
        right(1256,675,"D DEMO",1.65f,mint);
        return true;
    }
    void driveTest() const {
        const auto& lab=v.driveLab;
        const auto& run=lab.run();
        constexpr float z=DriveTrial::zoom,cy=DriveTrial::mid;
        const auto accent=lab.shown?gold:mint;
        const auto active=run.owner?gold:mint;
        const SDL_Rect clip{0,64,1280,402};
        require(SDL_SetRenderClipRect(r,&clip));
        const SDL_FRect dst{640-64.5f*z,cy-64.5f*z,128*z,128*z};
        auto* ground=art.terrain.get();
        mod(ground,0xefe0d3);
        require(SDL_RenderTexture(r,ground,nullptr,&dst));

        // Draw the very same guideway as the controller, including the
        // two shared shoulders at the single-lane crossing.
        for (int layer=0;layer<3;++layer) for (unsigned side:{0u,1u})
            for (int px=24;px<1256;++px) {
                const auto p=drive::sample(side,(px-640.)/z);
                const float py=std::round(cy+float(p.y-64.5)*z);
                if (layer==0) box(float(px),py-14,1,30,0x493126);
                if (layer==1) box(float(px),py-11,1,23,0x906044);
                if (layer==2 && px%22<9)
                    box(float(px),py-1,1,2,std::abs(px-640)<102?paper:side?gold:mint);
            }
        for (unsigned d:{0u,1u}) {
            const float x0=d?880.f:400.f;
            const float y0=cy+(d?58.f:-58.f);
            const bool go=!run.complete() && lab.live.open && run.owner==d && run.batch<4;
            for (float dy:{-20.f,20.f}) {
                box(x0-5,y0+dy-5,10,10,ink);
                box(x0-3,y0+dy-3,6,6,go?mint:coral);
            }
            const float lx=d?1027.f:30.f,ty=d?392.f:102.f;
            box(lx,ty,224,44,ink);
            box(lx,ty,4,44,d?gold:mint);
            label(lx+15,ty+15,d?"WEST":"EAST",2,d?gold:mint);
            right(lx+208,ty+15,std::to_string(run.passed[d])+"/12 OUT",1.8f,paper);
        }
        box(536,114,208,66,ink);
        box(536,114,208,3,!lab.live.open?coral:active);
        label(555,129,run.complete()?"ALL PARKED":!lab.live.open?"GATE HELD":
              run.owner?"WESTBOUND":"EASTBOUND",2.25f,!lab.live.open?coral:active);
        label(555,157,"BATCH  "+std::to_string(run.batch)+"/4",1.8f,muted);
        arrow(724,139,run.owner?-1:1,active);
        for (unsigned i=0;i<drive::total;++i) {
            const auto p=lab.pose(i);
            const float a=float(p.x),b=float(p.y);
            auto* rover=art.rover.get();
            SDL_FRect body{a-9,b-8,21,21};
            mod(rover,0x493126);
            require(SDL_RenderTextureRotated(r,rover,nullptr,&body,p.degrees,nullptr,SDL_FLIP_NONE));
            body.x=a-10.5f; body.y=b-10.5f;
            mod(rover,i<drive::perSide?0x67ffff:0xffb266);
            require(SDL_RenderTextureRotated(r,rover,nullptr,&body,p.degrees,nullptr,SDL_FLIP_NONE));
            if (i==lab.watched) {
                const SDL_FRect outline{a-13,b-13,26,26};
                tint(paper); require(SDL_RenderRect(r,&outline));
                box(a-16,b-38,32,20,ink);
                label(a-(i<9?5:10),b-34,std::to_string(i+1),1.7f,lime);
            }
        }
        require(SDL_SetRenderClipRect(r,nullptr));
        label(28,20,"DRIVE LAB",3,paper);
        label(225,25,lab.shown?"STEADY":"BRISK",2,accent);
        label(401,25,lab.live.done()?"COMPLETE":lab.paused?"PAUSED":"LIVE",2,lab.paused?gold:mint);
        label(561,25,std::to_string(DriveTrial::speeds[lab.rate])+"X",2,muted);
        label(706,25,"T03.30   /   24 VEHICLES",1.85f,muted);
        right(1252,21,seconds(run.tick),2.45f,paper);

        const auto& car=run.cars[lab.watched];
        const auto cfg=drive::settings(run.profile);
        const auto speed=unsigned(car.speed)*1250/drive::unit;
        box(0,466,1280,190,slate);
        box(22,486,342,150,ink);
        label(40,504,"UNIT "+std::to_string(lab.watched+1),2,lime);
        right(346,504,car.arrived?"PARKED":car.speed?"MOVING":"WAITING",1.95f,paper);
        label(40,542,"SPEED",1.8f,muted);
        right(346,541,std::to_string(speed/100)+"."+ (speed%100<10?"0":"")+
              std::to_string(speed%100)+" CELLS/S",2,paper);
        box(40,567,306,6,edge);
        box(40,567,306.f*car.speed/cfg.cruise,6,accent);
        label(40,597,"STOPS "+std::to_string(car.stops),1.75f,muted);
        right(346,597,"WAIT "+seconds(car.wait),1.75f,paper);
        label(397,497,"PROFILE",1.8f,muted);
        right(700,497,"PARKED",1.8f,muted);
        right(831,497,"STOPS",1.8f,muted);
        right(1022,497,"MAX WAIT",1.8f,muted);
        right(1239,497,"FINISH",1.8f,muted);
        for (unsigned j:{0u,1u}) {
            const auto& trial=lab.live.runs[j];
            const float py=542+54.f*j;
            if (lab.shown==j) {
                box(384,py-14,873,44,0x1e3940);
                box(384,py-14,4,44,accent);
            }
            label(400,py,j?"STEADY":"BRISK",2,j?gold:mint);
            right(700,py,std::to_string(trial.parked)+"/24",2,paper);
            right(831,py,std::to_string(trial.stops),2,paper);
            right(1022,py,seconds(trial.longest),2,paper);
            right(1239,py,trial.complete()?seconds(trial.tick):"-",2,paper);
        }
        const auto key=[&](float px,std::string_view k,std::string_view action) {
            label(px,683,k,1.85f,mint);
            label(px+12*float(k.size())+6,683,action,1.85f,paper);
        };
        key(22,"E","BACK"); key(123,"T","SWITCH"); key(248,"G",lab.live.open?"HOLD":"OPEN");
        key(343,"SPACE",lab.paused?"RESUME":"PAUSE"); key(525,"TAB","SPEED");
        key(666,"N","NEXT"); key(776,"F6",lab.bookmark?"SAVED":"MARK");
        key(918,"F9","RESTORE"); key(1100,"R","RESTART");
    }
    void hud() const {
        const auto& s=v.traffic.stats();
        const auto& cfg=v.traffic.options();
        box(960,60,320,600,slate);
        box(960,60,2,600,edge);
        arrow(25,29,-1,gold); arrow(49,29,1,mint);
        label(68,20,"NEEDLE PASS",2.7f,paper);
        if (v.comparison()) {
            const auto mode=v.plan.mode();
            label(277,24,"F"+std::to_string(8+unsigned(v.trial))+
                  (mode==p3::RoadPlan::Mode::manual?" / MANUAL":v.reference?" / OPEN":" / AUTO"),1.9f,muted);
            if (!v.transitVisible()) {
                if (v.pacePanel) pace(); else schedule();
            }
        } else label(277,24,cfg.split?"P3 / 4 ROADS":"P3 / TWO WAY",1.9f,muted);
        if (v.transitVisible()) transit();
        const auto state=v.traffic.complete()?"COMPLETE":v.clock.suspended()?"PAUSED":
                         !v.open?"GATE HELD":s.draining?"CLEARING":s.blocks==15?"ALL SHUT":s.blocks?"DIVERSION":"IN TRANSIT";
        label(462,23,state,2,!v.open?coral:v.clock.suspended()?gold:mint);
        label(661,23,std::to_string(rates[v.rate])+"X",2,paper);
        right(935,23,seconds(v.observed()),2.1f,paper);
        label(982,23,!v.comparison()?"T03.30":v.priorRules?"T03.21":v.baseline?"T03.22":"T03.23",1.8f,cfg.adaptive?mint:muted);
        right(1257,23,std::to_string(s.side[0].arrived+s.side[1].arrived)+" / 500 PARKED",1.8f,mint);
        map(cfg.split?smallMap:radar);
        if (cfg.split) roads();
        else {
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
        }
        stream(0,384); stream(1,520);
        box(0,660,1280,60,ink);
        box(0,660,1280,2,edge);
        const auto key=[&](float px,float py,std::string_view k,std::string_view title) {
            label(px,py,k,1.65f,mint);
            label(px+float(k.size())*10+7,py,title,1.65f,paper);
        };
        if (v.selection.showSlots()) {
            for (unsigned n=0;n<groupCount;++n) {
                const auto b=slotBox(n);
                const auto count=v.selection.groups[n].ids.count();
                const bool on=v.selection.active==int(n);
                box(b.x,b.y,b.w,b.h,on?0x285143:count?edge:slate);
                box(b.x,b.y,b.w,3,on?lime:count?mint:edge);
                label(b.x+6,b.y+8,std::to_string(digit(n)),1.55f,on?lime:count?mint:muted);
                if (count) right(b.x+38,b.y+25,std::to_string(count),1.8f,paper);
                else box(b.x+28,b.y+31,10,2,edge);
            }
            if (!rallyLine(511)) {
                key(511,675,"CTRL+0-9","SAVE"); key(659,675,"ALT+0-9","RECALL");
                key(814,675,"SHIFT","ADD"); key(948,675,"A","ALL");
                key(1037,675,"I",v.selected()?"CLEAR":"INSPECT");
                if (v.selected()) key(1154,675,"RMB","RALLY");
                else key(1154,675,"Y","PREVIEW");
            }
            key(511,697,"SPACE",v.clock.paused()?"RESUME":"PAUSE");
            if (v.selected()) {
                key(659,697,"C",v.following?"FREE CAM":"FOLLOW");
                key(787,697,"L","TRAIL"); key(886,697,"N","NEXT");
                key(982,697,"U",v.transitVisible()?"HIDE DATA":"STATS");
                if (v.comparison()) key(1138,697,"T","COMPARE");
                else key(1138,697,"R","RESET");
            } else {
                key(659,697,"LMB","BOX"); key(787,697,"F","OVERVIEW");
                key(945,697,"TAB","SPEED"); key(1086,697,"R","RESET");
            }
            return;
        }
        key(20,675,"SPACE",v.clock.paused()?"RESUME":"PAUSE");
        key(172,675,"TAB","SPEED");
        if (!rallyLine(300)) {
            key(300,675,"B","BATCH");
            key(410,675,"G",v.open?"HOLD":"RELEASE"); key(544,675,"F","OVERVIEW");
            if (v.selected()) key(710,675,"RMB","RALLY"); else key(710,675,"Y","PREVIEW");
            key(862,675,"V",v.smooth?"SMOOTH ON":"SMOOTH OFF");
            key(1044,675,"R","RESET"); key(1166,675,"ESC","EXIT");
        }
        if (v.selected()) {
            key(20,697,"I","CLEAR");
            key(125,697,"C",v.following?"FREE CAM":"FOLLOW");
            key(264,697,"L",v.showTrail?"HIDE TRAIL":"SHOW TRAIL");
            if (v.comparison()) {
                key(425,697,"T",v.priorRules||v.baseline?"VS T03.23":v.legacyPair?"VS T03.21":"VS T03.22");
                key(581,697,"K",v.pacePanel?"ROADS":"STATS");
            } else key(425,697,"LMB","PICK VEHICLE");
            box(712,701,28,3,0x87eaff);
            label(751,697,"ROUTE",1.65f,paper);
            box(840,699,8,8,coral); label(857,697,"STOP",1.65f,paper);
            box(937,697,12,12,gold); box(941,701,4,4,ink);
            label(961,697,"LONGEST",1.65f,paper);
            key(1090,697,"U",v.transitVisible()?"HIDE DATA":"GROUP STATS");
        } else if (v.comparison()) {
            key(20,697,"F9-12","TEST"); key(148,697,"H","PACE"); key(250,697,"CTRL+H","OLD");
            key(379,697,"K",v.pacePanel?"ROADS":"STATS"); key(484,697,"T",v.baseline?"T03.23":"T03.22");
            key(611,697,"I","INSPECT"); key(736,697,"P","DATA");
            key(830,697,"1-4","TOGGLE"); key(966,697,"0","CLEAR"); key(1082,697,"M","GROUP DEMO");
        } else if (cfg.split) {
            key(20,697,"F1-5","CLASSIC"); key(196,697,"F6","4 ROADS");
            key(354,697,"F7","DETOUR"); key(514,697,"F8","ALL SHUT");
            key(689,697,"1-4","ROADS"); key(804,697,"E","DRIVE"); key(927,697,"LMB","BOX");
            key(1050,697,"F9-12","TEST"); key(1160,697,"M","GROUPS");
        } else {
            key(20,697,"F2","AT THE GATE"); key(220,697,"F3","350 / 150");
            key(398,697,"F4","150 / 350"); key(580,697,"F5","WEST DELAY");
            key(792,697,"F6","4 ROADS"); key(966,697,"U","STATS"); key(1115,697,"P","REPORT");
        }
    }
};
} // namespace

void drawPass(SDL_Renderer* r,const Art& art,const View& v) {
    Painter painter{r,art,v};
    painter.tint(ink);
    require(SDL_RenderClear(r));
    if (v.driveLab.visible) { painter.driveTest(); return; }
    painter.terrain();
    painter.hud();
}
} // namespace wi::client::cross

#include "basin_view.hpp"
#include <algorithm>
#include <cmath>
namespace wi::basin::ui {
namespace {
int visibleUnit(const World& w,float x,float y) {
    for (const auto& a:w.all) if (a.alive() && portable(a.kind)) {
        const float f=a.next<0?0.f:float(a.progress)/((a.dir&1)?362:256);
        const float u=px(a.pos)+16.f+(a.next<0?0.f:(px(a.next)-px(a.pos))*f);
        const float v=py(a.pos)+16.f+(a.next<0?0.f:(py(a.next)-py(a.pos))*f);
        if (std::abs(u-x)<16 && std::abs(v-y)<16) return a.id;
    }
    return w.at(locate(x,y));
}
bool inside(float x,float y,int u,int v,int w,int h) { return x>=u && x<u+w && y>=v && y<v+h; }
}
int locate(float x,float y) {
    return inside(x,y,ox,oy,width*tile,height*tile)?cell(int(x-ox)/tile,int(y-oy)/tile):-1;
}
Actor* View::focus() {
    std::erase_if(selected,[&](int id){ const auto* a=world.get(id); return !a || a->side!=side; });
    return selected.empty()?nullptr:world.get(selected.front());
}
void View::tell(std::string msg) { message=std::move(msg); until=SDL_GetTicks()+2500; }
void View::reset(int layout) {
    preset=layout; world=World::start(layout);
    groups={}; selected.clear(); side=tab=page=phase=confirm=0; speed=1;
    tool=-1; drag=assault=brush=help=leave=false; paused=true;
    if (int id=world.first(side,hq)) selected.push_back(id);
    until=0;
}
std::vector<Item> View::items() {
    std::vector<Item> list;
    auto add=[&](int k) {
        const auto* err=world.requirement(side,k);
        const std::string name=k<count?spec[k].name:k==count?"ADVANCED HRC":"ADVANCED VTS";
        list.push_back({k,name,err?std::string(err):std::to_string(cost(k))+" CR"});
    };
    if (!tab) {
        for (int k:{generator,processor,hrc,vts,radar,lab,warehouse,gatling,rocket}) add(k);
    } else if (tab==1) {
        for (int k:{guard,trooper,raider,eagle,broadsword,hydra,liberator,cyclops,bullpup,dominion}) add(k);
    } else if (tab==2) {
        add(count); add(count+1);
    } else if (tab==3) {
        for (int k=page*10;k<std::min(int(count),page*10+10);++k)
            list.push_back({k,spec[k].name,k<hrc?"UNIT":"STRUCTURE"});
    } else {
        list={{addOre,"GALAXITE","50 ORE"},{addRock,"ROCK","BLOCK"},
              {eraseTile,"ERASE","ANY TILE"},{damage,"DAMAGE","-50 HP"},
              {grant,"ADD CREDITS","+5000"},{clearMoney,"EMPTY FUNDS","0 CR"},
              {grow,"REGROWTH",world.regrowth==0?"OFF":world.regrowth==1?"100 SEC":"200 SEC"},
              {baseMap,"HQ START","RESET"},{readyMap,"OUTPOSTS","RESET"},{blankMap,"EMPTY MAP","RESET"}};
    }
    return list;
}
void View::choose(int k) {
    tool=-1; assault=false; drag=false; brush=false;
    if (tab==3 || (k>=addOre && k<=damage)) { brush=true; tool=k; return; }
    if (tab==4) {
        auto& b=world.team[side];
        if (k==grant) b.credits=std::min(b.credits+5000,50000000);
        if (k==clearMoney) b.credits=0;
        if (k==grow) world.regrowth=(world.regrowth+1)%3;
        if (k>=baseMap) confirm=k-baseMap+1;
        return;
    }
    if (const auto* lock=world.requirement(side,k)) { tell(lock); return; }
    auto* a=focus();
    const int id=world.producer(side,k,a?a->id:0);
    if (!tab) {
        if (!id || world.get(id)->n) { tell("HQ BUSY   /   SELECT A FREE HEADQUARTERS"); return; }
        tool=k; selected={id}; return;
    }
    if (const auto* error=world.order(id,k)) tell(error);
    else { selected={id}; tell(k>=count?"RESEARCH STARTED":"ORDER QUEUED   /   X CANCELS THE LAST JOB"); }
}
void View::apply(int p) {
    if (!valid(p) || tool<0) return;
    if (!brush) {
        auto* a=focus();
        if (const auto* error=world.order(a?a->id:0,tool,p)) { tell(error); return; }
        tool=-1; tell("SITE RESERVED   /   SPACE RUNS THE CLOCK"); return;
    }
    if (tool<count) {
        const int id=world.spawn(side,tool,p);
        if (!id) { tell("CHECK SPACE, EXITS AND FIELD LIMIT"); return; }
        selected={id};
        if (tool==bullpup) world.get(id)->action=seek;
        tell("PLACED   /   RIGHT CLICK TO FINISH"); return;
    }
    if (tool==damage) {
        if (auto* a=world.get(world.at(p))) {
            if (a->hp<=50) world.erase(a->id); else a->hp-=50;
        }
    } else if (tool==eraseTile && world.at(p)) world.erase(world.at(p));
    else if (!world.paint(p,tool==addOre?50:tool==addRock?-1:0)) tell("TILE RESERVED");
}
void View::target(int p,bool more) {
    if (tool>=0) { tool=-1; brush=false; until=0; return; }
    if (!focus() || !valid(p)) { tell("SELECT A UNIT OR FACTORY"); return; }
    auto* b=world.get(visibleUnit(world,x,y));
    if (b && portable(b->kind) && b->side!=side) p=b->pos;
    std::array<bool,tiles> assigned{};
    const char* error=nullptr;
    int accepted=0;
    for (int id:selected) {
        auto* a=world.get(id);
        int dest=p;
        if (!b && !world.rock[p] && !world.ore[p] && portable(a->kind) && selected.size()>1) {
            int best=100000000;
            for (int j=0;j<tiles;++j) {
                const int dx=col(j)-col(p),dy=row(j)-row(p);
                const int travelX=col(j)-col(a->pos),travelY=row(j)-row(a->pos);
                const int rank=(dx*dx+dy*dy)*2048+travelX*travelX+travelY*travelY;
                if (rank>=best || assigned[j] || !world.fits(a->kind,j,id)) continue;
                best=rank; dest=j;
            }
            assigned[dest]=true;
        }
        if (const auto* e=world.direct(id,dest,more,assault)) error=e; else ++accepted;
    }
    if (!accepted && error) tell(error); else if (error) tell("PARTIAL ORDER   /   "+std::string(error));
    else if (factory(focus()->kind)) tell("RALLY POINT SET");
    else tell(assault?"ATTACK MOVE":"ORDER ACCEPTED");
    assault=false;
}
void View::command(int which) {
    auto* a=focus();
    tool=-1; brush=assault=drag=false;
    const auto file=folder/"basin-v1.sav";
    if (which==6) { tell(write(file,world)?"SANDBOX SAVED":"SAVE FAILED"); return; }
    if (which==7 || which==10) {
        auto source=file;
        if (which==10) source+=".bak";
        if (!read(source,world)) { tell("SLOT MISSING OR INVALID"); return; }
        selected.clear(); groups={}; paused=true; phase=0;
        tell("SANDBOX RESTORED   /   PAUSED"); return;
    }
    if (which==8) { side=1-side; selected.clear(); until=0; return; }
    if (which==9) { help=true; return; }
    if (!a) { tell("SELECT A UNIT OR STRUCTURE"); return; }
    if (which==0) {
        for (int id:selected) {
            auto* v=world.get(id);
            v->action=idle; v->target=v->stops=v->timer=v->wait=0; v->goal=-1;
        }
        tell("STOP   /   GUARD IN PLACE");
    }
    if (which==1) {
        if (a->kind==dominion) tell(world.deploy(a->id)?"HQ DEPLOYED":"STOP ON CLEAR GROUND");
        else if (a->kind==bullpup) {
            for (int id:selected) if (auto* v=world.get(id);v->kind==bullpup) {
                v->action=v->cargo?haul:seek; v->timer=v->target=v->stops=0; v->goal=-1;
            }
            tell("MINING CYCLE ACTIVE");
        } else { assault=true; tell("RIGHT CLICK THE DESTINATION"); }
    }
    if (which==2) {
        if (portable(a->kind) || !a->ready() || a->kind==wall || a->kind==replicator || a->hp==a->def().hp) tell("SELECT A DAMAGED BUILDING");
        else { a->repair=!a->repair; tell(a->repair?"REPAIR ON   /   1 CREDIT PER HP":"REPAIR OFF"); }
    }
    if (which==3) tell(world.sell(a->id)?"SOLD   /   HALF COST RETURNED":"CANNOT SELL");
    if (which==4) tell(world.cancel(a->builder?a->builder:a->id)?"CANCELLED   /   PAID COST REFUNDED":"QUEUE EMPTY");
    if (which==5) {
        if (a->kind==replicator) { a->enabled=!a->enabled; tell(a->enabled?"REPLICATOR ON":"REPLICATOR OFF"); return; }
        if (a->kind==dominion) { command(1); return; }
        if (a->kind==bullpup) { command(1); return; }
        const bool hold=a->action!=guarding;
        for (int id:selected) if (auto* v=world.get(id);v->def().range && v->kind!=raider) {
            v->action=hold?guarding:idle; v->target=v->stops=0; v->goal=-1;
        }
        tell(hold?"HOLD FIRE":"WEAPONS FREE");
    }
}
void View::tick() {
    if (!rate()) return;
    phase+=5;
    if (phase>=24) { phase-=24; world.step(); }
}
void View::event(const SDL_Event& e) {
    if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) { paused=true; drag=false; return; }
    const bool key=e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat;
    const auto code=key?e.key.key:0;
    const bool down=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN,up=e.type==SDL_EVENT_MOUSE_BUTTON_UP;
    if (e.type==SDL_EVENT_MOUSE_MOTION) { x=e.motion.x; y=e.motion.y; return; }
    if (down || up) { x=e.button.x; y=e.button.y; }
    const bool left=down && e.button.button==SDL_BUTTON_LEFT;
    if (leave || confirm || help) {
        if (help) { if (key || down) help=false; return; }
        if (code==SDLK_ESCAPE || (left && inside(x,y,747,488,202,52))) { leave=false; confirm=0; return; }
        if (code==SDLK_RETURN || (left && inside(x,y,490,488,202,52))) {
            if (leave) exitRequested=true; else reset(confirm-1);
        }
        return;
    }
    if (key) {
        const bool shift=(e.key.mod&SDL_KMOD_SHIFT)!=0;
        if (code==SDLK_ESCAPE) {
            if (tool>=0 || assault || drag) { tool=-1; brush=assault=drag=false; until=0; }
            else leave=true;
        }
        if (code==SDLK_SPACE) paused=!paused;
        if (code==SDLK_TAB) speed=speed==8?1:speed*2;
        if (code==SDLK_PERIOD && paused) world.step();
        if (code==SDLK_F1) command(9);
        if (code==SDLK_F2) command(8);
        if (code==SDLK_F3) { showArt=!showArt; if (showArt) art=Art{}; }
        if (code==SDLK_F6) command(6);
        if (code==SDLK_F9) command(shift?10:7);
        if (code==SDLK_S) command(0);
        if (code==SDLK_F || code==SDLK_D || code==SDLK_M) command(1);
        if (code==SDLK_R) command(2);
        if (code==SDLK_X) command(4);
        if (code==SDLK_H) command(5);
        if (code==SDLK_A) {
            selected.clear(); tool=-1;
            for (const auto& a:world.all) if (a.alive() && a.side==side && portable(a.kind)) selected.push_back(a.id);
        }
        if (code>=SDLK_0 && code<=SDLK_9) {
            auto& group=groups[side][code-SDLK_0];
            focus();
            if (e.key.mod&SDL_KMOD_CTRL) group=selected;
            else { tool=-1; selected=group; focus(); }
        }
        return;
    }
    if (!down && !up) return;
    const bool shift=(SDL_GetModState()&SDL_KMOD_SHIFT)!=0;
    const int p=locate(x,y);
    if (down && e.button.button==SDL_BUTTON_RIGHT) { drag=false; target(p,shift); return; }
    if (left) {
        if (inside(x,y,1072,20,112,48)) { paused=!paused; return; }
        if (inside(x,y,1192,20,72,48)) { speed=speed==8?1:speed*2; return; }
        if (inside(x,y,1272,20,144,48)) { command(8); return; }
        if (inside(x,y,24,18,40,50)) { leave=true; return; }
        if (inside(x,y,884,850,164,36)) { command(9); return; }
        if (inside(x,y,panel,oy,345,42)) {
            tab=int(x-panel)/69; page=0; tool=-1; brush=assault=false; until=0; return;
        }
        if (inside(x,y,panel,144,344,390)) {
            const int n=int(y-144)/39;
            const auto list=items(); if (n<int(list.size())) choose(list[n].k);
            return;
        }
        if (tab==3 && inside(x,y,panel,540,344,42)) {
            page=(page+(x<1244?2:1))%3; tool=-1; return;
        }
        if (inside(x,y,panel,736,344,144)) {
            command(int(y-736)/36*2+int(x-panel)/172); return;
        }
        if (!valid(p)) return;
        if (tool>=0) { apply(p); return; }
        if (assault) { target(p,shift); return; }
        drag=true; startX=x; startY=y; pressed=visibleUnit(world,x,y);
    }
    if (up && drag && e.button.button==SDL_BUTTON_LEFT) {
        drag=false;
        const bool click=std::hypot(x-startX,y-startY)<5;
        if (!shift) selected.clear();
        const auto* hit=world.get(pressed);
        for (const auto& a:world.all) if (a.alive() && a.side==side) {
            if (click) {
                if (!hit || hit->side!=side || (hit->id!=a.id && (e.button.clicks!=2 || a.kind!=hit->kind))) continue;
            } else {
                const int u=px(a.pos)+16,v=py(a.pos)+16;
                if (!portable(a.kind) || u<std::min(x,startX) || u>std::max(x,startX) ||
                    v<std::min(y,startY) || v>std::max(y,startY)) continue;
            }
            auto it=std::find(selected.begin(),selected.end(),a.id);
            if (it==selected.end()) selected.push_back(a.id);
            else if (click && shift) selected.erase(it);
        }
        until=0;
    }
}
}

#include "basin_view.hpp"
#include <algorithm>
#include <cmath>
namespace wi::basin::ui {
int View::pick(float u,float v) const {
    if (!valid(locate(u,v))) return 0;
    const auto& w=world;
    int hit=0;
    float nearest=512;
    for (const auto& a:w.all) if (a.alive() && portable(a.kind) && w.seen(side,a)) {
        const auto here=point(a);
        const float dx=std::abs(here.x-u),dy=std::abs(here.y-v);
        if (dx<16 && dy<16 && dx*dx+dy*dy<nearest) {
            nearest=dx*dx+dy*dy; hit=a.id;
        }
    }
    if (hit) return hit;
    // A reservation still owns its departure cell. It is not a second
    // clickable copy of the vehicle after its sprite has left.
    const auto* building=w.get(w.at(locate(u,v)));
    return building && !portable(building->kind)?building->id:0;
}
namespace {
constexpr int saveVersion=5;
std::filesystem::path slot(const std::filesystem::path& folder,int version,bool backup) {
    return folder/("basin-v"+std::to_string(version)+(backup?".sav.bak":".sav"));
}
std::filesystem::path loadSlot(const std::filesystem::path& folder,bool backup) {
    // Fall back only for missing files. A damaged newer save must stay visible.
    for (int version=saveVersion;version>1;--version) {
        auto path=slot(folder,version,backup);
        if (std::filesystem::exists(path)) return path;
    }
    return slot(folder,1,backup);
}
bool inside(float x,float y,int u,int v,int w,int h) { return x>=u && x<u+w && y>=v && y<v+h; }
}
void View::present(float fraction) {
    if (!rate()) return;
    auto& display=playback?*playback:*this;
    display.subTick=std::clamp((phase+5.f*fraction)/24.f,display.subTick,1.f);
}
SDL_FPoint View::point(const Actor& a) const {
    SDL_FPoint p{px(a.pos)+16.f,py(a.pos)+16.f};
    if (a.next>=0) {
        const float t=float(a.motion.fraction(subTick));
        p.x+=(px(a.next)-px(a.pos))*t; p.y+=(py(a.next)-py(a.pos))*t;
    }
    return p;
}
int View::locate(float u,float v) const {
    return inside(u,v,ox,oy,across*tile,downMap*tile)?
        cell(leftCol+int(u-ox)/tile,topRow+int(v-oy)/tile):-1;
}
void View::center(int p) {
    if (!valid(p)) return;
    drag=false;
    leftCol=std::clamp(col(p)-across/2,0,width-across);
    topRow=std::clamp(row(p)-downMap/2,0,height-downMap);
}
void View::home() {
    if (auto* base=world.get(world.first(side,hq))) center(base->pos);
    else if (auto* a=focus()) center(a->pos);
}
// The crews' original voices, by unit.
void View::respond(const Actor& a,const char* what) {
    constexpr const char* crew[]{"Male03","Major02","Major01","Andy","Andy","Male01","Major02","Major01","Male06","Major01","Major01","Male01"};
    if (portable(a.kind)) say(std::string(crew[a.kind])+what);
    else if (std::string_view(what)=="Select") say("ReactorSelect");
}
void View::watch() {
    for (const auto& e:world.effects) if (e.due==world.ticks && (e.damage==shot || e.damage==forced) && e.side!=side) {
        const auto* hit=world.get(world.at(e.dest));
        if (!hit || hit->side!=side) continue;
        // One warning per incident. A quiet spell starts a new one.
        const bool fresh=world.ticks-troubleTick>375 || trouble<0 || span(trouble,e.dest)>12;
        trouble=e.dest; troubleTick=world.ticks;
        if (!fresh) continue;
        if (hit->kind==bullpup) { say("GalaxMinerUnderAttack"); tell("BULLPUP UNDER ATTACK   /   J TO LOOK"); }
        else if (!portable(hit->kind)) { say("GameBaseUnderAttack"); tell("BASE UNDER ATTACK   /   J TO LOOK"); }
        else tell("UNITS UNDER ATTACK   /   J TO LOOK");
    }
}
void View::step() {
    subTick=0;
    const int prior=world.result;
    world.step();
    watch();
    if (!prior && world.result) {
        paused=true; tell("BATTLE ENDED   /   SPACE TO KEEP PLAYING");
    }
}
Actor* View::focus() {
    std::erase_if(selected,[&](int id){ const auto* a=world.get(id); return !a || a->side!=side; });
    return selected.empty()?nullptr:world.get(selected.front());
}
void View::tell(std::string msg) { message=std::move(msg); until=SDL_GetTicks()+2500; }
void View::reset(int layout) {
    leftCol=topRow=0; scrolling=false; trouble=-1; troubleTick=-100000; voices.clear();
    preset=layout; world=World::start(layout);
    groups={}; selected.clear(); side=tab=page=phase=confirm=0; speed=1;
    clearTool(); report=help=leave=false; paused=true;
    if (int id=world.first(side,hq)) selected.push_back(id);
    subTick=0; until=0; recordFromHere();
}
void View::recordFromHere() {
    tape.clear(); overflow=replayOk=false;
    anchor=std::make_unique<World>(world);
    initialSelection=selected; initialSide=side; initialLeft=leftCol; initialTop=topRow;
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
void View::clearTool() {
    directive=0;
    tool=-1;
    brush=assault=drag=false;
}
void View::choose(int k) {
    clearTool();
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
    else { selected={id}; say(k>=count?"Nothing":k<eagle?"HumanResourceCenterRecruit":"VehicleTransportStationManufacture"); tell(k>=count?"RESEARCH STARTED":"ORDER QUEUED   /   X CANCELS THE LAST JOB"); }
}
void View::apply(int p) {
    if (!valid(p) || tool<0) return;
    if (tool==unfold) {
        auto* a=focus();
        const auto* error=world.settleAt(a?a->id:0,p);
        if (error) { tell(error); return; }
        respond(*a,"Move"); tool=-1; tell("DEPLOYING THERE"); return;
    }
    if (!brush) {
        auto* a=focus();
        if (const auto* error=world.order(a?a->id:0,tool,p)) { tell(error); return; }
        say("HeadquartersConstruct"); tool=-1; tell("SITE RESERVED   /   SPACE RUNS THE CLOCK"); return;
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
    auto* b=world.get(valid(mapCell(x,y))?world.at(p):pick(x,y));
    if (b && !world.seen(side,*b)) b=nullptr;
    if (b && portable(b->kind) && b->side!=side) p=b->pos;
    // Right click on the selected Dominion itself starts a deployment.
    if (b && b->kind==dominion && b==focus() && selected.size()==1 && !directive) { command(1); return; }
    const char* error=nullptr;
    int accepted=0;
    for (int id:selected) {
        if (directive) {
            const int ally=directive==defend && b && b->side==side?b->id:0;
            if (world.protect(id,p,directive==patrol,ally)) ++accepted;
            else error="CHOOSE ARMED UNITS AND A VALID DESTINATION";
        } else if (const auto* e=world.direct(id,p,more,assault)) error=e; else ++accepted;
    }
    if (!accepted && error) tell(error); else if (error) tell("PARTIAL ORDER   /   "+std::string(error));
    else if (factory(focus()->kind)) tell("RALLY POINT SET");
    else tell(assault?"ATTACK MOVE":"ORDER ACCEPTED");
    if (accepted) if (const auto* lead=focus();lead && portable(lead->kind)) {
        const bool hostile=b && b->side!=side && b->kind!=replicator;
        if (b) { struck=b->id; struckUntil=SDL_GetTicks()+160; }
        if (lead->kind==bullpup && lead->action==haul) say("GalaxMinerDeliver");
        else if (lead->kind==bullpup && lead->action==seek) say("GalaxMinerMine");
        else respond(*lead,hostile?"Attack":"Move");
    }
    directive=0; assault=false;
}
void View::command(int which) {
    auto* a=focus();
    if (which==6) {
        if (anchor) tell(write(slot(folder,saveVersion,false),world)?"SANDBOX SAVED":"SAVE FAILED");
        return;
    }
    if (which==7 || which==10) {
        if (!anchor) return;
        if (!read(loadSlot(folder,which==10),world)) { tell("SLOT MISSING OR INVALID"); return; }
        selected.clear(); groups={}; paused=true; phase=tab=page=0; subTick=0; home();
        clearTool(); recordFromHere();
        tell("SANDBOX RESTORED   /   PAUSED"); return;
    }
    clearTool();
    if (which==8) { side=1-side; selected.clear(); home(); until=0; return; }
    if (which==9) { help=true; return; }
    if (!a) { tell("SELECT A UNIT OR STRUCTURE"); return; }
    if (which==0) {
        for (int id:selected) {
            auto* v=world.get(id);
            v->clearOrders();
        }
        tell("STOP   /   GUARD IN PLACE");
    }
    if (which==1) {
        if (selected.size()>1 && std::any_of(selected.begin(),selected.end(),[&](int id){
                auto* u=world.get(id);
                return u && portable(u->kind) && u->def().period;
            })) { assault=true; tell("RIGHT CLICK THE DESTINATION"); return; }
        if (a->kind==dominion) { tool=unfold; brush=false; tell("CLICK WHERE THE HQ GOES"); }
        else if (a->kind==bullpup) {
            for (int id:selected) if (auto* v=world.get(id);v->kind==bullpup) {
                v->clearOrders(); v->action=v->cargo?haul:seek;
            }
            tell("MINING CYCLE ACTIVE");
        } else { assault=true; tell("RIGHT CLICK THE DESTINATION"); }
    }
    if (which==2) {
        if (portable(a->kind) || !a->ready() || a->kind==wall || a->kind==replicator || a->hp==a->def().hp) tell("SELECT A DAMAGED BUILDING");
        else { a->repair=!a->repair; say(a->repair?"ReactorRepair":"ReactorAbortRepair"); tell(a->repair?"REPAIR ON   /   1 CREDIT PER HP":"REPAIR OFF"); }
    }
    if (which==3) tell(world.sell(a->id)?"SOLD   /   HALF COST RETURNED":"CANNOT SELL");
    if (which==4) say(a->kind==hq || a->builder?"HeadquartersAbortConstruction":"VehicleTransportStationAbortManufacture");
    if (which==4) tell(world.cancel(a->builder?a->builder:a->id)?"CANCELLED   /   PAID COST REFUNDED":"QUEUE EMPTY");
    if (which==5) {
        if (a->kind==replicator) { a->enabled=!a->enabled; say(a->enabled?"ReplicatorOn":"ReplicatorOff"); tell(a->enabled?"REPLICATOR ON":"REPLICATOR OFF"); return; }
        if (a->kind==dominion) { command(1); return; }
        if (a->kind==bullpup) { command(1); return; }
        const bool hold=a->action!=guarding;
        for (int id:selected) if (auto* v=world.get(id);v->def().range && v->kind!=raider) {
            v->clearOrders(); v->action=hold?guarding:idle;
        }
        tell(hold?"HOLD FIRE":"WEAPONS FREE");
    }
}
void View::tick(int pulses) {
    if (!rate()) return;
    phase+=pulses;
    if (phase>=24) { phase-=24; if (playback) replayTick(); else step(); }
}
void View::replayTick() {
    auto& copy=*playback;
    while (cursor<tape.size() && tape[cursor].time==copy.world.ticks) {
        const auto& cmd=tape[cursor++];
        copy.subTick=cmd.subTick;
        copy.process(cmd.event,cmd.modifiers);
    }
    copy.paused=false; copy.speed=speed; copy.until=0;
    if (copy.world.ticks<world.ticks) { copy.step(); return; }
    replayOk=copy.world==world && cursor==tape.size();
    playback.reset(); paused=true; phase=0;
    tell(replayOk?"REPLAY VERIFIED   /   RETURNED TO LIVE GAME":"REPLAY MISMATCH   /   LIVE GAME PRESERVED");
}
void View::event(const SDL_Event& e) {
    const bool key=e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat;
    if (playback) {
        if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST || (key && (e.key.key==SDLK_ESCAPE || e.key.key==SDLK_F5))) {
            playback.reset(); paused=true; phase=0; tell("REPLAY STOPPED");
        } else if (key && e.key.key==SDLK_TAB) speed=speed==8?1:speed*2;
        return;
    }
    if (key && e.key.key==SDLK_F5 && !report && !help && !leave && !confirm) {
        if (overflow || !anchor || anchor->ticks>=world.ticks) { tell("NO COMPLETE REPLAY"); return; }
        playback=std::make_unique<View>(folder);
        playback->world=*anchor; playback->side=initialSide; playback->preset=preset;
        playback->leftCol=initialLeft; playback->topRow=initialTop;
        playback->art=art; playback->showArt=showArt;
        playback->selected=initialSelection;
        cursor=0; phase=0; paused=true; replayOk=false; return;
    }
    const auto modifiers=SDL_GetModState();
    const bool record=key || (e.type==SDL_EVENT_KEY_DOWN &&
        (e.key.key==SDLK_LEFT || e.key.key==SDLK_RIGHT || e.key.key==SDLK_UP || e.key.key==SDLK_DOWN)) || e.type==SDL_EVENT_MOUSE_BUTTON_DOWN || e.type==SDL_EVENT_MOUSE_BUTTON_UP ||
        (scrolling && e.type==SDL_EVENT_MOUSE_MOTION) || e.type==SDL_EVENT_MOUSE_WHEEL ||
        e.type==SDL_EVENT_WINDOW_FOCUS_LOST;
    if (record && !(key && !report && !help && !leave && !confirm && (e.key.key==SDLK_F6 || e.key.key==SDLK_F9))) {
        if (tape.size()<65536) tape.push_back({world.ticks,e,modifiers,subTick});
        else overflow=true;
    }
    process(e,modifiers);
}
void View::process(const SDL_Event& e,SDL_Keymod modifiers) {
    if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) { paused=true; scrolling=drag=false; return; }
    const bool key=e.type==SDL_EVENT_KEY_DOWN;
    const auto code=key?e.key.key:0;
    const bool down=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN,up=e.type==SDL_EVENT_MOUSE_BUTTON_UP;
    if (e.type==SDL_EVENT_MOUSE_MOTION) {
        x=e.motion.x; y=e.motion.y;
        if (scrolling) center(mapCell(x,y));
        return;
    }
    if (up) scrolling=false;
    if (down || up) { x=e.button.x; y=e.button.y; }
    const bool left=down && e.button.button==SDL_BUTTON_LEFT;
    if (report) { if (key || down) report=false; return; }
    if (leave || confirm || help) {
        if (help) { if (key || down) help=false; return; }
        if (code==SDLK_ESCAPE || (left && inside(x,y,747,488,202,52))) { leave=false; confirm=0; return; }
        if (code==SDLK_RETURN || (left && inside(x,y,490,488,202,52))) {
            if (leave) exitRequested=true; else reset(confirm-1);
        }
        return;
    }
    if (e.type==SDL_EVENT_MOUSE_WHEEL) {
        int dy=int(e.wheel.y)*3;
        if (modifiers&SDL_KMOD_SHIFT) leftCol=std::clamp(leftCol-dy,0,width-across);
        else topRow=std::clamp(topRow-dy,0,height-downMap);
        drag=false; return;
    }
    if (key && (e.key.key==SDLK_LEFT || e.key.key==SDLK_RIGHT || e.key.key==SDLK_UP || e.key.key==SDLK_DOWN)) {
        leftCol=std::clamp(leftCol+3*((code==SDLK_RIGHT)-(code==SDLK_LEFT)),0,width-across);
        topRow=std::clamp(topRow+3*((code==SDLK_DOWN)-(code==SDLK_UP)),0,height-downMap);
        drag=false; return;
    }
    if (key) {
        if (e.key.repeat) return;
        const bool shift=(e.key.mod&SDL_KMOD_SHIFT)!=0;
        if (code==SDLK_ESCAPE) {
            if (tool>=0 || directive || assault || drag) { clearTool(); until=0; }
            else leave=true;
        }
        if (code==SDLK_SPACE) paused=!paused;
        if (code==SDLK_TAB) speed=speed==8?1:speed*2;
        if (code==SDLK_PERIOD && paused && anchor) step();
        if (code==SDLK_HOME) home();
        if (code==SDLK_END && focus()) center(focus()->location());
        if (code==SDLK_F4) {
            world.reveal(); world.fog=(world.fog+2)%3;
            tell(world.fog==2?"ORIGINAL FOG   /   EXPLORED GROUND STAYS VISIBLE":world.fog?"MODERN FOG   /   EXPLORED GROUND GOES DARK":"FULL MAP");
        }
        if (code==SDLK_J && valid(trouble)) center(trouble);
        if (code==SDLK_T && focus() && factory(focus()->kind)) {
            auto* a=focus();
            if (a->last<0) tell("QUEUE A UNIT FIRST");
            else if (const auto* err=world.order(a->id,a->last)) tell(err);
            else tell("ORDER REPEATED");
        }
        if (code==SDLK_C && focus() && factory(focus()->kind)) {
            auto* a=focus();
            if (a->repeat>=0) { a->repeat=-1; tell("REPEAT OFF"); }
            else if (a->n) { a->repeat=a->queue[a->n-1]; tell("REPEAT "+std::string(spec[a->repeat].name)); }
            else tell("QUEUE A UNIT FIRST");
        }
        if (code==SDLK_F8) {
            tell("LOCAL "+std::to_string(art.types)+"   DOCS "+std::to_string(art.documents)+
                 "   FRAMES "+std::to_string(art.frames)+"   HD "+std::to_string(art.hd.pictures)+"   BAD "+std::to_string(art.rejected+art.missing+art.hd.broken)); return;
        }
        if (code==SDLK_F7) { report=true; drag=scrolling=false; return; }
        if ((code==SDLK_G || code==SDLK_P) && focus()) {
            clearTool();
            directive=code==SDLK_G?defend:patrol;
            tell(directive==patrol?"PATROL   /   CLICK OTHER END":"GUARD   /   CLICK GROUND OR AN ALLY");
        }
        if (code==SDLK_F1) command(9);
        if (code==SDLK_F2) command(8);
        if (code==SDLK_F3) {
            // HD, classic, built-in.
            if (showArt && art.sharp && !art.hd.empty()) art.sharp=false;
            else if (showArt) showArt=false;
            else { showArt=true; art=Art{}; }
        }
        if (code==SDLK_F6 && anchor) command(6);
        if (code==SDLK_F9 && anchor) command(shift?10:7);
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
    const bool shift=(modifiers&SDL_KMOD_SHIFT)!=0;
    const int minimap=mapCell(x,y);
    if (valid(minimap) && down) {
        if (left) { center(minimap); scrolling=true; }
        else if (e.button.button==SDL_BUTTON_RIGHT) target(minimap,shift);
        return;
    }
    const int p=locate(x,y);
    if (down && e.button.button==SDL_BUTTON_RIGHT) {
        drag=false;
        if (valid(p) && tool<0 && (modifiers&SDL_KMOD_CTRL)) {
            focus(); int accepted=0;
            for (int id:selected) accepted+=int(world.fireAt(id,p));
            tell(accepted?"FIRING AT GROUND":"NO ELIGIBLE WEAPONS"); return;
        }
        target(p,shift); return;
    }
    if (left) {
        if (inside(x,y,1072,20,112,48)) { paused=!paused; return; }
        if (inside(x,y,1192,20,72,48)) { speed=speed==8?1:speed*2; return; }
        if (inside(x,y,1272,20,144,48)) { command(8); return; }
        if (inside(x,y,24,18,40,50)) { leave=true; return; }
        if (inside(x,y,884,850,164,36)) { command(9); return; }
        if (inside(x,y,panel,oy,345,42)) {
            tab=int(x-panel)/69; page=0; directive=0; tool=-1; brush=assault=false; until=0; return;
        }
        if (inside(x,y,panel,144,344,290)) {
            const int n=2*(int(y-144)/58)+int(x-panel)/172;
            const auto list=items(); if (n<int(list.size())) choose(list[n].k);
            return;
        }
        if (inside(x,y,1220,540,196,38)) {
            if (tab!=3) { world.reveal(); world.fog=(world.fog+2)%3; return; }
            page=(page+(x<1318?2:1))%3; tool=-1; return;
        }
        if (inside(x,y,panel,736,344,144)) {
            command(int(y-736)/36*2+int(x-panel)/172); return;
        }
        if (!valid(p)) return;
        if (tool>=0) { apply(p); return; }
        if (assault || directive) { target(p,shift); return; }
        drag=true; startX=x; startY=y; pressed=pick(x,y);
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
                const auto [u,v]=point(a);
                if (!portable(a.kind) || u<std::min(x,startX) || u>std::max(x,startX) ||
                    v<std::min(y,startY) || v>std::max(y,startY)) continue;
            }
            auto it=std::find(selected.begin(),selected.end(),a.id);
            if (it==selected.end()) selected.push_back(a.id);
            else if (click && shift) selected.erase(it);
        }
        until=0;
        if (const auto* a=focus()) respond(*a,"Select");
    }
}
}

#include "basin_view.hpp"
#include <algorithm>
#include <cmath>
namespace wi::basin::ui {
int View::pick(float u,float v) const {
    const int tileAt=locate(u,v);
    if (!valid(tileAt)) return 0;
    const auto& w=world;
    const auto spot=toMap(u,v);
    int hit=0;
    float nearest=512;
    for (const auto& a:w.all) if (a.alive() && portable(a.kind) && w.seen(side,a)) {
        const auto here=point(a);
        const float dx=std::abs(here.x-spot.x),dy=std::abs(here.y-spot.y);
        if (dx<16 && dy<16 && dx*dx+dy*dy<nearest) {
            nearest=dx*dx+dy*dy; hit=a.id;
        }
    }
    if (hit) return hit;
    // A reservation still owns its departure cell. It is not a second
    // clickable copy of the vehicle after its sprite has left.
    const auto* building=w.get(w.at(tileAt));
    return building && !portable(building->kind)?building->id:0;
}
namespace {
std::filesystem::path slot(const std::filesystem::path& folder,bool backup=false) {
    return folder/(backup?"basin-v6.sav.bak":"basin-v6.sav");
}
bool inside(float x,float y,float u,float v,float w,float h) { return x>=u && x<u+w && y>=v && y<v+h; }
}
void View::present(float fraction) {
    if (!rate()) return;
    auto& display=playback?*playback:*this;
    display.subTick=std::clamp((phase+5.f*fraction)/24.f,display.subTick,1.f);
}
SDL_FPoint View::point(const Actor& a) const {
    const auto at=lighting7.display(a,world.ticks,subTick);
    const auto b=base();
    return {float(b.x+at.x),float(b.y+at.y)};
}
int View::locate(float u,float v) const {
    if (!inside(u,v,ox,oy,mapW(),mapH())) return -1;
    const auto at=toMap(u,v),b=base();
    return cell(int(std::floor((at.x-b.x)/tile)),int(std::floor((at.y-b.y)/tile)));
}
float View::scale() const {
    const float density=gridDensity();
    return std::max(1.f,std::round(tile*cam.zoom*density))/(tile*density);
}
SDL_FPoint View::base() const {
    const float z=scale(),pixels=z*gridDensity();
    auto along=[&](float edge,float room,int span,float at) {
        const float left=room>span*z?edge/z+(room/z-span)/2:edge/z-at;
        return std::round(left*pixels)/pixels;
    };
    return {along(ox,mapW(),width*tile,cam.x),along(oy,mapH(),height*tile,cam.y)};
}
void View::clampView() {
    cam.zoom=std::clamp(cam.zoom,leastZoom,mostZoom);
    const float z=scale();
    cam.x=std::clamp(cam.x,0.f,std::max(0.f,width*tile-mapW()/z));
    cam.y=std::clamp(cam.y,0.f,std::max(0.f,height*tile-mapH()/z));
}
void View::fit(Screen to) {
    if (to.w==screen.w && to.h==screen.h && to.density==screen.density) return;
    // The middle of the picture stays where it is.
    const float mx=cam.x+mapW()/scale()/2,my=cam.y+mapH()/scale()/2;
    screen=to;
    // Resizing the spectator window cannot cancel a recorded box selection.
    if (!spectator) drag=false;
    aim(mx,my);
}
void View::aim(float mx,float my) {
    clampView();
    cam.x=mx-mapW()/scale()/2; cam.y=my-mapH()/scale()/2;
    clampView();
}
void View::zoomAt(float u,float v,float steps) {
    if (!inside(u,v,ox,oy,mapW(),mapH())) { u=ox+mapW()/2; v=oy+mapH()/2; }
    const auto before=toMap(u,v),b=base();
    const float mx=before.x-b.x,my=before.y-b.y,old=cam.zoom;
    cam.zoom=std::clamp(old*std::pow(1.15f,steps),leastZoom,mostZoom);
    const float z=scale();
    cam.x=mx-(u-ox)/z; cam.y=my-(v-oy)/z;
    clampView();
}
void View::center(int p) {
    if (valid(p)) aim(col(p)*tile+16.f,row(p)*tile+16.f);
}
bool View::look(const SDL_Event& e) {
    const float z=scale();
    switch (e.type) {
        case SDL_EVENT_MOUSE_WHEEL: {
            const float n=e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-e.wheel.y:e.wheel.y;
            zoomAt(x,y,std::clamp(n,-3.f,3.f)); return true;
        }
        case SDL_EVENT_MOUSE_MOTION:
            if (grabbing) { cam.x-=(e.motion.x-x)/z; cam.y-=(e.motion.y-y)/z; clampView(); }
            x=e.motion.x; y=e.motion.y;
            if (scrolling) center(mapCell(x-shift(),y));
            return true;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            x=e.button.x; y=e.button.y;
            if (e.button.button==SDL_BUTTON_MIDDLE) { grabbing=inside(x,y,ox,oy,mapW(),mapH()); return true; }
            if (e.button.button==SDL_BUTTON_LEFT && valid(mapCell(x-shift(),y))) {
                scrolling=true; center(mapCell(x-shift(),y)); return true;
            }
            return false;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (e.button.button==SDL_BUTTON_MIDDLE) { grabbing=false; return true; }
            if (e.button.button==SDL_BUTTON_LEFT && scrolling) { scrolling=false; return true; }
            return false;
        case SDL_EVENT_KEY_DOWN:
            switch (e.key.key) {
                case SDLK_LEFT: cam.x-=96/z; break;
                case SDLK_RIGHT: cam.x+=96/z; break;
                case SDLK_UP: cam.y-=96/z; break;
                case SDLK_DOWN: cam.y+=96/z; break;
                case SDLK_HOME: home(); break;
                case SDLK_END: if (focus()) center(focus()->pos); break;
                case SDLK_J: center(alerts[side].cell); break;
                case SDLK_PAGEUP: zoomAt(-1,-1,1); break;
                case SDLK_PAGEDOWN: zoomAt(-1,-1,-1); break;
                case SDLK_BACKSPACE: zoomAt(-1,-1,std::log(1/cam.zoom)/std::log(1.15f)); break;
                default: return false;
            }
            clampView(); return true;
        default: return false;
    }
}
// Full screen only: the pointer pushes the map from the edge of the screen.
void View::glide(float seconds) {
    if (drag || grabbing || scrolling || report || help || leave || confirm) return;
    const float v=900*seconds/scale();
    cam.x+=v*(int(x>=screen.w-2)-int(x<=1)); cam.y+=v*(int(y>=screen.h-2)-int(y<=1));
    clampView();
}
void View::home() {
    if (auto* base=world.get(world.first(side,hq))) center(base->pos);
    else if (auto* a=focus()) center(a->pos);
}
// The crews' original voices, by unit.
void View::respond(const Actor& a,const char* what) {
    constexpr const char* crew[]{"Male03","Major02","Major01","Male01","Major02","Major01","Male06","Major01","Major01","Male01"};
    static_assert(std::size(crew)==hrc);
    if (portable(a.kind)) say(std::string(crew[a.kind])+what);
    else if (std::string_view(what)=="Select") {
        if (auto cue=structureSound(a.kind,"Select");!cue.empty()) say(std::move(cue));
    }
}
void View::watch() {
    for (const auto& e:world.effects) if (e.due==world.ticks && (e.damage==shot || e.damage==forced) && e.side!=side) {
        const auto* hit=world.get(world.at(e.dest));
        if (!hit || hit->transition || hit->side!=side) continue;
        // One warning per incident. A quiet spell starts a new one.
        auto& alert=alerts[side];
        const bool fresh=alert.cell<0 || world.ticks-alert.tick>375 || span(alert.cell,e.dest)>12;
        alert={e.dest,world.ticks};
        if (!fresh) continue;
        if (hit->kind==bullpup) { say("GalaxMinerUnderAttack"); tell("BULLPUP UNDER ATTACK   /   J TO LOOK"); }
        else if (!portable(hit->kind)) { say("GameBaseUnderAttack"); tell("BASE UNDER ATTACK   /   J TO LOOK"); }
        else tell("UNITS UNDER ATTACK   /   J TO LOOK");
    }
}
void View::step() {
    subTick=0;
    const int prior=world.result;
    match.step(rules);
    if (!probe && !world.all.empty()) lighting7.advance(world);
    watch();
    for (const auto& line:match.news) { tell(line); until+=3000; }
    if (!prior && world.result) {
        paused=true;
        if (match.free()) tell("BATTLE ENDED   /   "+hint(wi::ui::pause)+" TO KEEP PLAYING");
        else if (anchor) wish=openMenu; // A replay never opens a live results page.
    }
}
Actor* View::focus() {
    std::erase_if(selected,[&](int id){ const auto* a=world.get(id); return !a || a->side!=side; });
    return selected.empty()?nullptr:world.get(selected.front());
}
void View::tell(std::string msg) { message=std::move(msg); until=SDL_GetTicks()+2500; }
void View::adopt(Match next) {
    match=std::move(next);
    scrolling=grabbing=false; wish=none;
    groups={}; selected.clear(); side=tab=page=phase=confirm=0;
    clearTool(); report=help=leave=false; paused=true; showArt=true;
    if (int id=world.first(side,hq)) selected.push_back(id);
    cam.x=cam.y=0; subTick=0; until=0; home(); recordFromHere();
}
void View::reset(int layout) {
    if (!match.free()) return;
    cam.x=cam.y=0; scrolling=grabbing=false;
    preset=layout; match={}; world=World::start(layout);
    groups={}; selected.clear(); side=tab=page=phase=confirm=0; speed=1;
    clearTool(); report=help=leave=false; paused=true;
    if (int id=world.first(side,hq)) selected.push_back(id);
    subTick=0; until=0; recordFromHere();
}
// Only classify a failed read. A missing slot, an unreadable file and
// a rejected save version need different recovery actions.
std::string saveReadError(const std::filesystem::path& path,const char* missing) {
    std::error_code error;
    const auto status=std::filesystem::status(path,error);
    if (status.type()==std::filesystem::file_type::not_found) return missing;
    if (error || !std::filesystem::is_regular_file(status)) return "CANNOT READ SAVE FILE";
    return incompatibleSave(path)?"INCOMPATIBLE SAVE VERSION":"SAVE FILE DAMAGED";
}
std::string View::sandboxReadError(bool backup) const {
    return saveReadError(slot(folder,backup),"NO SANDBOX SAVE");
}
bool View::restore(bool backup) {
    if (!read(slot(folder,backup),world)) return false;
    match.setup={};
    if (side>=world.sides()) side=0;
    selected.clear(); groups={}; paused=true; phase=tab=page=0; subTick=0; home();
    clearTool(); recordFromHere();
    return true;
}
void View::recordFromHere() {
    lighting7.marks.clear();
    lighting7.scene.reset(); // discard cached positions and dying effects from another timeline
    // A load starts a new timeline. Do not reuse the previous alert cooldown.
    alerts={}; voices.clear();
    tape.clear(); checkpoints.clear(); overflow=replayOk=autoSaved=false;
    anchor=std::make_unique<Match>(match);
    initialSelection=selected; initialSide=side;
}
std::string View::mapName() const {
    return mapSlot?"Basin-"+std::to_string(mapSlot)+".map":"TwinFords.map";
}
void View::mapAction(int action) {
    if (!anchor || !match.free()) return;
    if (action==saveMap) {
        const int dest=mapSlot?mapSlot:1;
        const std::string name="Basin-"+std::to_string(dest)+".map";
        std::error_code error;
        std::filesystem::create_directories(folder/"maps",error);
        if (error || !writeMap(folder/"maps"/name,world)) { tell("CANNOT SAVE MAP   /   FINISH MOVES FIRST"); return; }
        mapSlot=dest;
        tell("MAP SAVED   /   "+name);
        return;
    }
    auto path=std::move(droppedMap);
    droppedMap.clear();
    if (path.empty()) {
        if (mapSlot) path=folder/"maps"/mapName();
        else {
            const char* basePath=SDL_GetBasePath();
            if (!basePath) { tell("GAME DIRECTORY UNAVAILABLE"); return; }
            const std::string dir(basePath);
            path=std::filesystem::path(std::u8string(dir.begin(),dir.end()))/mapName();
        }
    }
    Match next;
    if (!readMap(path,next.world)) { tell("MAP MISSING OR INVALID   /   FIELD PRESERVED"); return; }
    adopt(std::move(next));
    tell("MAP LOADED   /   "+hint(wi::ui::pause)+" TO RUN");
}
namespace {
std::string cancelled(int refund) {
    return refund>0?"CANCELLED   /   "+std::to_string(refund)+" CR REFUNDED":"CANCELLED   /   NO CHARGE";
}
const char* waitingMessage(const Actor& a) {
    return a.exitBlocked()?"ALREADY PAID   /   CLEAR THE EXIT":"ALREADY PAID   /   DISPATCHING";
}
}
std::vector<Item> View::items() {
    std::vector<Item> list;
    auto add=[&](int k) {
        const auto* err=world.requirement(side,k);
        std::string detail=err?std::string(err):std::to_string(cost(k))+" CR";
        float progress=-1; bool held=false;
        // The building in the yard shows how far it has come.
        if (const auto* yard=world.get(world.building(side));yard && !tab && yard->queue[0]==k) {
            const int full=duration(k)*100;
            held=!yard->enabled && yard->work<full;
            detail=yard->work>=full?"READY   /   PLACE":held?"ON HOLD":std::to_string(yard->work*100/full)+"%";
            progress=std::min(1.f,float(yard->work)/float(full));
        }
        // A unit shows its most advanced job and how many are queued.
        if (tab==1) {
            int queued=0,pending=0;
            bool blocked=false,head=false,running=false,funded=false;
            for (const auto& b:world.all) if (b.operating() && b.side==side && factory(b.kind)) {
                if (b.recruit==k) { ++pending; blocked|=b.exitBlocked(); }
                for (int i=0;i<b.n;++i) queued+=b.queue[i]==k;
                if (!b.n || b.queue[0]!=k) continue;
                head=true; running|=b.enabled!=0;
                funded|=b.enabled && (b.work==duration(k) || b.canPayTraining(world.team[side].credits));
                progress=std::max(progress,std::min(1.f,float(b.work)/float(duration(k))));
            }
            held=head && !running;
            if (pending) {
                detail=blocked?"EXIT BLOCKED":"DISPATCHING";
                if (pending>1 || queued) {
                    detail=std::string(blocked?"BLOCK ":"PAID ")+std::to_string(pending);
                    if (queued) detail+=" Q"+std::to_string(queued);
                }
            } else if (queued) {
                detail=held?"ON HOLD":!head?"QUEUED":!funded?"NO FUNDS":std::to_string(int(progress*100))+"%";
                if (queued>1) detail+="   X"+std::to_string(queued);
            }
        }
        list.push_back({k,footprint(k,rules>=Rules::facings?0:-1).name,detail,progress,held});
    };
    if (!tab) {
        for (int k:{generator,processor,hrc,vts,warehouse,gatling,rocket}) add(k);
    } else if (tab==1) {
        for (int k:{guard,trooper,raider,eagle,broadsword,hydra,liberator,cyclops,bullpup,dominion}) add(k);
    } else if (tab==2) {
        for (int k=page*10;k<std::min(int(count),page*10+10);++k)
            list.push_back({k,k==hq?"YARD":footprint(k,rules>=Rules::facings?0:-1).name,k<hrc?"UNIT":"STRUCTURE"});
    } else if (page && match.free()) {
        list={{waterBrush,"RIVER","BLOCKED"},{bridgeBrush,"BRIDGE","ON WATER"},
              {roadBrush,"ROAD","LINKS TO ROADS"},{addRock,"CLIFF","BLOCKED"},
              {addOre,"GALAXITE","50 ORE"},{eraseTile,"ERASE","UNIT OR TILE"},
              {priorMap,"< PREV","MAP FILE"},{nextMap,"NEXT >","MAP FILE"},
              {openMap,"OPEN MAP",mapName()},{saveMap,"SAVE MAP",mapSlot?mapName():"Basin-1.map"}};
    } else {
        list={{addOre,"GALAXITE","50 ORE"},{addRock,"ROCK","BLOCK"},
              {eraseTile,"ERASE","ANY TILE"},{damage,"DAMAGE","-50 HP"},
              {grant,"ADD CREDITS","+5000"},{clearMoney,"EMPTY FUNDS","0 CR"},
              {grow,"REGROWTH",world.regrowth==0?"OFF":world.regrowth==1?"100 SEC":"200 SEC"},
              {baseMap,"YARD START","RESET"},{readyMap,"OUTPOSTS","RESET"},{blankMap,"EMPTY MAP","RESET"}};
        if (!match.free()) list.resize(7);
    }
    return list;
}
void View::clearTool() {
    rotation=0; wheelRemainder=0;
    directive=0;
    tool=-1;
    brush=assault=drag=false;
}
void View::choose(int k) {
    clearTool();
    if (tab==2 || (k>=addOre && k<=damage) || (k>=waterBrush && k<=roadBrush)) { brush=true; tool=k; return; }
    if (tab==3) {
        auto& b=world.team[side];
        if (k==grant) b.credits=std::min(b.credits+5000,50000000);
        if (k==clearMoney) b.credits=0;
        if (k==grow) world.regrowth=(world.regrowth+1)%3;
        if (match.free() && k>=baseMap && k<=blankMap) confirm=k-baseMap+1;
        if (k==priorMap || k==nextMap) mapSlot=(mapSlot+(k==nextMap?1:9))%10;
        if (anchor && (k==openMap || k==saveMap)) { droppedMap.clear(); confirm=k; }
        return;
    }
    if (!tab) {
        // A finished building is placed. Otherwise the yard starts it, or
        // resumes it from hold.
        if (const int busy=world.building(side)) {
            const auto* yard=world.get(busy);
            if (world.finished(side) && yard->queue[0]==k) { tool=k; selected={busy}; tell(placementFacing()>=0?"WHEEL TO ROTATE   /   CLICK TO BUILD":"CLICK WHERE IT GOES   /   RIGHT CLICK KEEPS IT"); return; }
        }
        const int yard=world.producer(side,k,world.building(side));
        if (const auto* error=world.order(yard,k)) { tell(error); return; }
        selected={world.building(side)};
        say("HeadquartersConstruct"); tell("BUILDING   /   RIGHT CLICK HOLDS, AGAIN CANCELS");
        return;
    }
    // A held job goes on even if its requirement has since been lost, as it
    // would have had it never been held.
    if (rules<Rules::campaigns)
        if (const auto* lock=world.requirement(side,k)) { tell(lock); return; }
    if (world.resume(side,k)) { tell("RESUMED   /   RIGHT CLICK HOLDS"); return; }
    if (const auto* lock=world.requirement(side,k)) { tell(lock); return; }
    auto* a=focus();
    const int id=world.producer(side,k,a?a->id:0,rules);
    if (const auto* error=world.order(id,k)) tell(error);
    else { selected={id}; say(k<eagle?"HumanResourceCenterRecruit":"VehicleTransportStationManufacture"); tell("ORDER QUEUED   /   RIGHT CLICK HOLDS, AGAIN CANCELS ONE"); }
}
void View::apply(int p) {
    if (!valid(p) || tool<0) return;
    if (tool==unfold) {
        auto* a=focus();
        const auto* error=world.settleAt(a?a->id:0,p,placementFacing());
        if (error) { tell(error); return; }
        respond(*a,"Move"); tool=-1; tell("DEPLOYING THERE"); return;
    }
    if (!brush) {
        if (const auto* error=world.place(side,p,placementFacing(),rules)) { tell(error); return; }
        selected={world.at(p)}; tool=-1; tell("BUILDING PLACED"); return;
    }
    if (tool<count) {
        const int id=world.spawn(side,tool,p,placementFacing());
        if (!id) { tell("CHECK SPACE, EXITS AND FIELD LIMIT"); return; }
        selected={id};
        if (tool==bullpup) world.get(id)->action=seek;
        if (tool==hq && !match.free()) match.survey();
        tell("PLACED   /   RIGHT CLICK TO FINISH"); return;
    }
    if (tool==damage) {
        if (auto* a=world.get(world.at(p))) {
            if (a->transition) { tell("STRUCTURE PROTECTED"); return; }
            if (a->hp<=50) {
                // DAMAGE previews a destroyed structure. ERASE stays a clean
                // map edit. Neither tool awards credit for a combat kill.
                if (a->ready() && !portable(a->kind) && a->kind!=wall)
                    world.effects.push_back({a->kind,a->side,a->pos,a->pos,world.ticks,world.ticks,
                                             world.ticks+wreck,0,destroyed,0,a->facing});
                world.erase(a->id);
            } else a->hp-=50;
        }
    } else if (tool==eraseTile && world.at(p)) world.erase(world.at(p));
    else if (tool>=waterBrush && tool<=roadBrush) {
        if (!world.landscape(p,tool==waterBrush?'~':tool==bridgeBrush?'=':'+'))
            tell(tool==bridgeBrush?"PLACE ON FREE WATER":"CLEAR UNITS AND ORE FIRST");
    }
    else if (tool==eraseTile && (!world.land.empty() || (tab==3 && page && match.free()))) {
        if (!world.landscape(p,'.')) tell("TILE RESERVED");
    }
    else if (!world.paint(p,tool==addOre?50:tool==addRock?-1:0)) tell("TILE RESERVED");
}
void View::target(int p,bool more) {
    if (tool>=0) { tool=-1; brush=false; until=0; return; }
    if (!focus() || !valid(p)) { tell("SELECT A UNIT OR FACTORY"); return; }
    auto* b=world.get(valid(mapCell(x-shift(),y))?world.at(p):pick(x,y));
    if (b && !world.seen(side,*b)) b=nullptr;
    if (b && portable(b->kind) && b->side!=side) p=b->pos;
    // Right click on the selected Dominion itself starts a deployment.
    if (b && b->kind==dominion && b==focus() && selected.size()==1 && !directive) { command(deployOrder); return; }
    const char* error=nullptr;
    int accepted=0;
    for (int id:selected) {
        if (assault) {
            const auto& u=*world.get(id);
            if (!portable(u.kind) || !u.def().range || u.kind==raider) continue;
        }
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
        const bool hostile=b && !world.allied(b->side,side);
        if (b) { struck=b->id; struckUntil=SDL_GetTicks()+160; }
        if (lead->kind==bullpup && lead->action==haul) say("GalaxMinerDeliver");
        else if (lead->kind==bullpup && lead->action==seek) say("GalaxMinerMine");
        else respond(*lead,hostile?"Attack":"Move");
    }
    directive=0; assault=false;
}
bool View::canCommand(Command which,const Actor* a) const {
    if (reviewing()) return false;
    if (which==swapSide) return match.free();
    if (which==saveOrder || which==loadOrder || which==loadBackup) return !spectator;
    if (which==guide) return true;
    if (!a || a->selling()) return false;
    const bool structure=selected.size()==1 && !portable(a->kind) && a->kind!=wall;
    switch (which) {
        case stopOrder: return portable(a->kind) || tower(a->kind);
        case repairOrder: return structure && a->hp<a->def().hp;
        case sellOrder: return structure && a->canSell();
        case cancelOrder: return a->n>0;
        case deployOrder: return selected.size()==1 && a->kind==dominion;
        case mineOrder: case advanceOrder: case fireMode:
            return std::any_of(selected.begin(),selected.end(),[&](int id){
                const auto* u=world.get(id);
                if (!u) return false;
                if (which==mineOrder) return u->kind==bullpup;
                return u->def().range && u->kind!=raider && (which==fireMode || portable(u->kind));
            });
        default: return false;
    }
}
View::Command View::primary(const Actor* a) const {
    if (canCommand(deployOrder,a)) return deployOrder;
    if (!canCommand(advanceOrder,a) && canCommand(mineOrder,a)) return mineOrder;
    return advanceOrder;
}
void View::command(Command which) {
    auto* a=focus();
    if (!canCommand(which,a)) return;
    if (!match.free() && (which==saveOrder || which==loadOrder || which==loadBackup)) {
        if (anchor) wish=which==saveOrder?quickSave:which==loadOrder?quickLoad:quickBackup;
        return;
    }
    if (which==saveOrder) {
        if (anchor) tell(write(slot(folder),world)?"SANDBOX SAVED":"SAVE FAILED");
        return;
    }
    if (which==loadOrder || which==loadBackup) {
        if (!anchor) return;
        tell(restore(which==loadBackup)?"SANDBOX RESTORED   /   PAUSED":
             sandboxReadError(which==loadBackup));
        return;
    }
    clearTool();
    if (which==swapSide) { side=(side+1)%world.sides(); selected.clear(); voices.clear(); home(); until=0; return; }
    if (which==guide) { help=true; return; }
    if (which==stopOrder) {
        for (int id:selected) {
            auto* v=world.get(id);
            v->clearOrders();
        }
        tell("STOP   /   GUARD IN PLACE");
    }
    if (which==advanceOrder) { assault=true; tell("CLICK THE DESTINATION"); }
    if (which==deployOrder) { tool=unfold; tell("CLICK WHERE THE YARD GOES"); }
    if (which==mineOrder) {
        for (int id:selected) if (auto* v=world.get(id);v->kind==bullpup) {
            v->clearOrders(); v->action=v->cargo?haul:seek;
        }
        tell("MINING CYCLE ACTIVE");
    }
    if (which==repairOrder) {
        a->repair=!a->repair;
        say(structureSound(a->kind,a->repair?"Repair":"AbortRepair"));
        tell(a->repair?"REPAIR ON   /   1 CREDIT PER HP":"REPAIR OFF");
    }
    if (which==sellOrder) {
        const int refund=a->def().price/2+a->paid+(a->recruit>=0?cost(a->recruit):0);
        if (!world.sell(a->id,rules)) tell("CANNOT SELL");
        else if (rules>=Rules::structures) tell("SELLING   /   REFUND ON COMPLETION");
        else tell("SOLD   /   "+std::to_string(refund)+" CR RETURNED");
    }
    if (which==cancelOrder) {
        const bool holding=a->kind==hq && a->n && a->enabled && a->work<duration(a->queue[0])*100;
        const int before=world.team[side].credits;
        if (!world.cancel(a->id)) return;
        if (!holding) say(a->kind==hq?"HeadquartersAbortConstruction":
                          a->kind==hrc?"HumanResourceCenterAbortRecruiting":"VehicleTransportStationAbortManufacture");
        tell(holding?"ON HOLD   /   "+hint(wi::ui::cancel)+" AGAIN CANCELS":
             cancelled(world.team[side].credits-before));
    }
    if (which==fireMode) {
        const bool hold=std::any_of(selected.begin(),selected.end(),[&](int id){
            const auto* u=world.get(id);
            return u->def().range && u->kind!=raider && u->action!=guarding;
        });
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
void View::event(const SDL_Event& e) {
    const bool key=e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat;
    if (playback) { replayInput(e); return; }
    if (e.type==SDL_EVENT_DROP_FILE && match.free() && !leave && !confirm && !report && !help && e.drop.data) {
        const std::string name(e.drop.data);
        auto file=std::filesystem::path(std::u8string(name.begin(),name.end()));
        if (file.extension()!=".map") { tell("DROP A .MAP FILE"); return; }
        droppedMap=std::move(file);
        confirm=openMap;
        return;
    }
    if (confirm==openMap || confirm==saveMap) {
        // File operations never enter the replay. Loading starts a fresh tape.
        if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) { paused=true; return; }
        const bool left=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button==SDL_BUTTON_LEFT;
        const float u=left?e.button.x-shift()/2:0,v=left?e.button.y-(screen.h-designH)/2:0;
        const bool yes=(key && e.key.key==SDLK_RETURN) || (left && inside(u,v,490,488,202,52));
        if (yes || (key && e.key.key==SDLK_ESCAPE) || (left && inside(u,v,747,488,202,52))) {
            const int action=confirm;
            confirm=0;
            if (yes) mapAction(action);
            droppedMap.clear();
        }
        return;
    }
    // The terrain skin belongs to the viewer, never to an order or replay.
    const bool mouse=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN || e.type==SDL_EVENT_MOUSE_BUTTON_UP;
    const bool terrainButton=mouse && e.button.button==SDL_BUTTON_LEFT && !drag && !grabbing && !scrolling &&
        inside(e.button.x,e.button.y-(screen.h-designH),704,850,166,36);
    if (!help && !report && !leave && !confirm && (terrainButton || (key && e.key.key==SDLK_F10))) {
        if (e.type==SDL_EVENT_MOUSE_BUTTON_UP) return;
        if (key && match.free() && (e.key.mod&(SDL_KMOD_CTRL|SDL_KMOD_SHIFT))) {
            if (!lighting7.gpu()) {tell("TERRAIN INSPECTION REQUIRES GPU LIGHTING");return;}
            if (e.key.mod&SDL_KMOD_CTRL) {
                static constexpr const char* names[]{"LIT","BASE COLOR","NORMAL","ROUGHNESS","OCCLUSION"};
                soilChannel=(soilChannel+1)%5;
                soilLamp=false;
                tell(std::string("TERRAIN   /   ")+names[soilChannel]);
            } else {
                soilLamp=!soilLamp;soilChannel=0;
                tell(soilLamp?"TERRAIN   /   TEST LAMP ON":"TERRAIN   /   TEST LAMP OFF");
            }
            return;
        }
        biome=nextBiome(biome);
        tell(std::string("TERRAIN   /   ")+terrainName(biome));
        return;
    }
    if (!report && !help && !leave && !confirm) {
        const bool button=mouse && !reviewing() && !drag && !grabbing && !scrolling &&
            e.button.button==SDL_BUTTON_LEFT && inside(e.button.x,e.button.y-screen.h+designH,24,850,340,36);
        if ((key && e.key.key==SDLK_F5) || button) {
            if (e.type==SDL_EVENT_MOUSE_BUTTON_UP) return;
            if (!hasReplay()) tell(overflow?"REPLAY RECORDING LIMIT":"PLAY A LITTLE LONGER FIRST");
            else if (button?e.button.x>=182:bool(e.key.mod&SDL_KMOD_SHIFT))
                tell(saveReplay()?"REPLAY SAVED   /   MAIN MENU > REPLAYS":"REPLAY SAVE FAILED");
            else beginReplay();
            return;
        }
    }
    const auto modifiers=SDL_GetModState();
    const bool field=!report && !help && !leave && !confirm;
    const bool rotate=e.type==SDL_EVENT_MOUSE_WHEEL && field && !reviewing() && placingBuilding();
    SDL_Event input=e;
    if (rotate) {
        if (placementFacing()<0 || !std::isfinite(e.wheel.y)) return;
        const float delta=e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-e.wheel.y:e.wheel.y;
        wheelRemainder+=std::clamp(delta,-64.f,64.f);
        const int steps=int(wheelRemainder);
        wheelRemainder-=float(steps);
        if (!(steps%4)) return;
        input.wheel.y=float(steps%4);
        input.wheel.direction=SDL_MOUSEWHEEL_NORMAL;
    } else if (field && look(e)) return;
    // A repeated key that closes a modal panel must play back as well.
    const bool record=rotate || key || (e.type==SDL_EVENT_KEY_DOWN && (help || report || leave || confirm)) ||
        e.type==SDL_EVENT_MOUSE_BUTTON_DOWN || e.type==SDL_EVENT_MOUSE_BUTTON_UP ||
        e.type==SDL_EVENT_WINDOW_FOCUS_LOST;
    if (record && !reviewing() && !(key && !report && !help && !leave && !confirm && (e.key.key==SDLK_F6 || e.key.key==SDLK_F9))) {
        if (tape.size()<replayLimit) tape.push_back({world.ticks,input,modifiers,subTick,cam,{screen.w,screen.h,gridDensity()}});
        else if (!overflow) { overflow=true; tell("REPLAY RECORDING LIMIT"); }
    }
    process(input,modifiers);
}
void View::process(const SDL_Event& e,SDL_Keymod modifiers) {
    if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) { paused=true; scrolling=grabbing=drag=false; return; }
    const bool key=e.type==SDL_EVENT_KEY_DOWN;
    const auto code=key?e.key.key:0;
    const bool down=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN,up=e.type==SDL_EVENT_MOUSE_BUTTON_UP;
    if (e.type==SDL_EVENT_MOUSE_MOTION) { x=e.motion.x; y=e.motion.y; return; }
    if (down || up) { x=e.button.x; y=e.button.y; }
    const bool left=down && e.button.button==SDL_BUTTON_LEFT;
    // Dialogs sit in the middle, the panel on the right, the tips at the foot.
    const float mid=x-shift()/2,level=y-(screen.h-designH)/2,rx=x-shift(),foot=y-(screen.h-designH);
    if (report) { if (key || down) report=false; return; }
    if (leave || confirm || help) {
        if (help) { if (key || down) help=false; return; }
        if (code==SDLK_ESCAPE || (left && inside(mid,level,747,488,202,52))) { leave=false; confirm=0; return; }
        if (code==SDLK_RETURN || (left && inside(mid,level,490,488,202,52))) {
            if (leave) wish=leaveField; else if (!spectator) reset(confirm-1);
        }
        return;
    }
    // Camera, replay and visual preferences are handled before process().
    // The final field cannot issue orders or alter the completed match.
    if (reviewing()) {
        if (code==SDLK_ESCAPE || (left && (inside(x,y,24,18,40,50) || inside(rx,y,panel,20,192,48)))) wish=openMenu;
        if (code==SDLK_F7 || (left && inside(rx,y,panel,144,344,52))) report=true;
        return;
    }
    if (e.type==SDL_EVENT_MOUSE_WHEEL && placementFacing()>=0 && rules>=Rules::clearance) {
        rotation=(rotation+4+int(e.wheel.y))%4;
        tell("FACING "+std::to_string(rotation*90)+" DEG   /   WHEEL TO ROTATE");
        return;
    }
    const bool sunlight=key && !e.key.repeat && code==SDLK_F12;
    if (sunlight || (left && inside(x,foot,476,850,214,36) && !drag && !grabbing && !scrolling)) {
        auto& d=world.light;
        if (sunlight?bool(e.key.mod&SDL_KMOD_SHIFT):x>=608) {
            const int minutes=d.minutes==1?3:d.minutes==3?6:d.minutes==6?12:d.minutes==12?24:1;
            d.changePeriod(world.ticks,minutes);
        } else if (d.minutes) d={Daylight::dusk,0};
        else if (d.start==Daylight::day) d={Daylight::day,12,world.ticks};
        else d={(d.start+1)%4,0};
        tell(d.minutes?"DAY CYCLE   /   "+std::to_string(d.minutes)+" MIN    SHIFT F12 SPEED":
                       "FIXED LIGHT   /   F12 NEXT    SHIFT F12 RUN CYCLE");
        return;
    }
    if (key) {
        if (e.key.repeat) return;
        const bool shift=(e.key.mod&SDL_KMOD_SHIFT)!=0;
        if (code==SDLK_ESCAPE) {
            if (tool>=0 || directive || assault || drag) { clearTool(); until=0; }
            else if (match.free()) leave=true;
            else wish=openMenu;
        }
        if (code==SDLK_SPACE) paused=!paused;
        if (code==SDLK_TAB) speed=speed==8?1:speed*2;
        if (code==SDLK_PERIOD && paused && anchor) step();
        if (code==SDLK_F4) {
            world.reveal(rules); world.fog=(world.fog+2)%3;
            tell(world.fog==2?"ORIGINAL FOG   /   EXPLORED GROUND STAYS VISIBLE":world.fog?"MODERN FOG   /   EXPLORED GROUND GOES DARK":"FULL MAP");
        }
        if (code==SDLK_T && focus() && factory(focus()->kind)) {
            auto* a=focus();
            if (a->last<0) tell("QUEUE A UNIT FIRST");
            else if (const auto* err=world.order(a->id,a->last)) tell(err);
            else tell("ORDER REPEATED");
        }
        if (code==SDLK_C && focus() && !focus()->selling() && factory(focus()->kind)) {
            auto* a=focus();
            if (a->repeat>=0) { a->repeat=-1; tell("REPEAT OFF"); }
            else if (a->n) { a->repeat=a->queue[a->n-1]; tell("REPEAT "+std::string(spec[a->repeat].name)); }
            else tell("QUEUE A UNIT FIRST");
        }
        if (code==SDLK_F8) {
            if (art.badFiles()) {
                tell("MISSING "+std::to_string(art.missing)+" BAD "+std::to_string(art.rejected+art.hd.broken)+
                     " FALLBACK "+std::to_string(count-art.types)+" / "+art.firstProblem);
                return;
            }
            tell("LOCAL "+std::to_string(art.types)+"   DOCS "+std::to_string(art.documents)+
                 "   FRAMES "+std::to_string(art.frames)+"   HD "+std::to_string(art.hd.pictures)+"   BAD "+std::to_string(art.rejected+art.missing+art.hd.broken)); return;
        }
        if (code==SDLK_F7) { report=true; drag=scrolling=false; return; }
        if ((code==SDLK_G || code==SDLK_P) && canCommand(advanceOrder,focus())) {
            clearTool();
            directive=code==SDLK_G?defend:patrol;
            tell(directive==patrol?"PATROL   /   CLICK OTHER END":"GUARD   /   CLICK GROUND OR AN ALLY");
        }
        if (code==SDLK_F11 && match.free()) { clearTool(); tab=3; page=1; until=0; return; }
        if (code==SDLK_F1) command(guide);
        if (code==SDLK_F2) command(swapSide);
        if (code==SDLK_F3) {
            // HD, classic, built-in.
            if (showArt && art.sharp && !art.hd.empty()) art.sharp=false;
            else if (showArt) showArt=false;
            else { showArt=true; art=Art{}; }
        }
        if (code==SDLK_F6 && anchor) command(saveOrder);
        if (code==SDLK_F9 && anchor) command(shift?loadBackup:loadOrder);
        if (code==SDLK_S) command(stopOrder);
        if (code==SDLK_F) command(advanceOrder);
        if (code==SDLK_D) command(deployOrder);
        if (code==SDLK_M) command(mineOrder);
        if (code==SDLK_R && (rules>=Rules::clearance?placingBuilding():placementFacing()>=0)) {
            // Only pre-wheel recordings use R to turn a placement.
            if (spectator && rules==Rules::facings) rotation=(rotation+(shift?3:1))%4;
            return;
        }
        if (code==SDLK_R) command(repairOrder);
        if (code==SDLK_X) command(cancelOrder);
        if (code==SDLK_H) command(fireMode);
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
    const int minimap=mapCell(rx,y);
    if (valid(minimap) && down) {
        if (e.button.button==SDL_BUTTON_RIGHT) target(minimap,shift);
        return;
    }
    const int p=locate(x,y);
    if (down && e.button.button==SDL_BUTTON_RIGHT && inside(rx,y,panel,144,344,290)) {
        // As in OpenD2K, right clicking the building in the yard holds it,
        // and again cancels it and refunds what was paid.
        const int n=2*(int(y-144)/58)+int(rx-panel)/172;
        const auto list=items();
        if (tab==1 && n<int(list.size())) {
            const int before=world.team[side].credits;
            const int k=list[n].k,result=world.hold(side,k);
            if (!result) {
                for (const auto& b:world.all) if (b.operating() && b.side==side && b.recruit==k) {
                    tell(waitingMessage(b)); return;
                }
                tell("NOT IN PRODUCTION"); return;
            }
            say(k<eagle?"HumanResourceCenterAbortRecruiting":"VehicleTransportStationAbortManufacture");
            tell(result==1?"ON HOLD   /   RIGHT CLICK AGAIN CANCELS ONE":cancelled(world.team[side].credits-before));
            return;
        }
        if (!tab && n<int(list.size())) {
            auto* yard=world.get(world.building(side));
            if (!yard || yard->queue[0]!=list[n].k) { tell("NOT IN THE YARD"); return; }
            const bool holding=yard->enabled && yard->work<duration(yard->queue[0])*100;
            world.cancel(yard->id); selected={yard->id};
            if (!holding) say("HeadquartersAbortConstruction");
            tell(holding?"ON HOLD   /   RIGHT CLICK AGAIN CANCELS":"CANCELLED   /   PAID COST REFUNDED");
            if (tool>=0 && !brush && !world.building(side)) tool=-1;
        }
        return;
    }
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
        if (inside(rx,y,1072,20,112,48)) { paused=!paused; return; }
        if (inside(rx,y,1192,20,72,48)) { speed=speed==8?1:speed*2; return; }
        if (inside(rx,y,1272,20,144,48)) { command(swapSide); return; }
        if (inside(x,y,24,18,40,50)) { if (match.free()) leave=true; else wish=openMenu; return; }
        if (inside(x,foot,884,850,164,36)) { command(guide); return; }
        if (inside(rx,y,panel,oy,344,42)) {
            const int n=int(rx-panel)/fieldTabWidth;
            if (rx-panel-n*fieldTabWidth>=fieldTabWidth-3) return;
            tab=n; page=0; clearTool(); until=0; return;
        }
        if (inside(rx,y,panel,144,344,290)) {
            const int n=2*(int(y-144)/58)+int(rx-panel)/172;
            const auto list=items();
            if (n<int(list.size())) choose(list[n].k);
            return;
        }
        if (match.free() && tab==3 && inside(rx,y,1220,477,194,50)) {
            clearTool(); page=1-page; until=0; return;
        }
        if (inside(rx,y,1220,540,194,38)) {
            if (tab!=2) { world.reveal(rules); world.fog=(world.fog+2)%3; return; }
            clearTool(); page=1-page; return;
        }
        if (inside(rx,y,panel,736,344,144)) {
            const int i=int(y-736)/36*2+int(rx-panel)/172;
            if (int(rx-panel)%172<168 && int(y-736)%36<32)
                command(i==1?primary(focus()):Command(i));
            return;
        }
        if (!valid(p)) return;
        if (tool>=0) { apply(p); return; }
        if (assault || directive) { target(p,shift); return; }
        const auto at=toMap(x,y),b=base();
        drag=true; startX=at.x-b.x; startY=at.y-b.y; pressed=pick(x,y);
    }
    if (up && drag && e.button.button==SDL_BUTTON_LEFT) {
        drag=false;
        const auto at=toMap(x,y),b=base();
        const float endX=at.x-b.x,endY=at.y-b.y;
        const bool click=std::hypot(endX-startX,endY-startY)*scale()<5;
        if (!shift) selected.clear();
        const auto* hit=world.get(pressed);
        for (const auto& a:world.all) if (a.alive() && a.side==side) {
            if (click) {
                if (!hit || hit->side!=side || (hit->id!=a.id && (e.button.clicks!=2 || a.kind!=hit->kind))) continue;
            } else {
                const auto [u,v]=a.display(world.ticks,subTick);
                if (!portable(a.kind) || u<std::min(endX,startX) || u>std::max(endX,startX) ||
                    v<std::min(endY,startY) || v>std::max(endY,startY)) continue;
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

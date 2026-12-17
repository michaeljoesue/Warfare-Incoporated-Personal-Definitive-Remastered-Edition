#include "front.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <utility>

namespace wi::copper::ui {
namespace {
using std::to_string;
std::filesystem::path path(const std::filesystem::path& folder,int i,bool previous=false) {
    return folder/("crossing-"+to_string(i+1)+(previous?".sav.bak":".sav"));
}
}
void Front::tell(std::string s) { note=std::move(s); until=SDL_GetTicks()+2100; }
Menu Front::menu() const {
    Menu m;
    switch (page) {
        case Page::home: m.add("PLAY"); m.add("LOAD SAVED GAME"); m.add("OPTIONS"); m.add("EXIT"); break;
        case Page::play: m.add("SKIRMISH"); m.add("STORY MISSION"); m.add("SANDBOX   /   FREE PLAY"); break;
        case Page::story: m.add("STORY"); m.add("CUSTOM"); break;
        case Page::missions: m.add("01   HOLD THE RELAY"); m.add("02   MANUAL SIGNAL");
            m.add("03   TWIN PASSES"); m.add("04   BEACON RUN"); break;
        case Page::setup:
            m.add("START   /   COPPER CROSSING");
            m.add(std::string("RULES   /   ")+(profiled(rule)?rulesFor(rule).name:
                rule==Rule::drive?"T06 CONTINUOUS":rule==Rule::octile?"T06 8 DIRECTIONS":"T06 4 DIRECTIONS"));
            m.add("SEED   /   "+to_string(seed));
            m.add(std::string("CLASSIC ART   /   ")+art.status()); break;
        case Page::options: case Page::sound: case Page::keys: case Page::moreKeys:
        case Page::video: case Page::confirm: settingsMenu(m); break;
        case Page::loading: case Page::saving:
            for (int i=0;i<3;++i) m.add(to_string(i+1)+"   "+slots[i]);
            if (page==Page::loading) m.add(backup?"SHOW CURRENT SAVES":"SHOW PREVIOUS SAVES");
            break;
        case Page::pause:
            m.add("RESUME"); m.add("SAVE GAME"); m.add("LOAD SAVED GAME");
            m.add("OPTIONS"); m.add("FIELD GUIDE"); m.add("RESTART"); m.add("MAIN MENU"); break;
        case Page::finished:
            m.add("RESTART"); m.add("REPLAY"); m.add("MAIN MENU"); m.add("EXIT"); break;
        case Page::quit: m.add("EXIT GAME"); break;
        case Page::abandon: m.add("LEAVE WITHOUT SAVING"); break;
        case Page::restart: m.add("RESTART THIS MAP"); break;
        default: break;
    }
    if (page!=Page::home && page!=Page::pause && page!=Page::finished &&
        page!=Page::combat && page!=Page::ridge && page!=Page::confirm) m.add("BACK");
    return m;
}
void Front::visit(Page dest) {
    stack.emplace_back(page,focus);
    page=dest; focus=0; drag=false; shown={}; until=0;
    if (dest==Page::loading || dest==Page::saving) { backup=false; preview(); }
}
void Front::back() {
    if (stack.empty()) return;
    const auto old=stack.back();
    stack.pop_back();
    page=old.first; focus=old.second;
    drag=false; shown={}; until=0;
}
void Front::begin() {
    game=Session(rule,seed);
    ++audioEpoch; previousTick=limit+1; pulse=0; lastGroup=-1;
    game.speed=prefs.speed;
    slot=0;
    page=Page::combat; stack.clear();
    tape.reset(); shown={}; drag=false; paused=true; until=0;
}
void Front::preview() {
    for (int i=0;i<3;++i) {
        Preview w;
        auto error=inspect(path(folder,i,backup),w);
        slots[i]=error.empty()?("FORD V"+to_string(w.format)+"  "+to_string(w.tick/60)+"S  "+(profiled(w.rule)?rulesFor(w.rule).name:w.rule==Rule::drive?"DRV":w.rule==Rule::octile?"8D":"4D")+
                 "  #"+to_string(w.seed)):error;
    }
}
void Front::writeSlot(int i) {
    const auto err=save(path(folder,i),game);
    if (err.empty()) {
        slot=i;
        if (page==Page::saving) back();
        tell("SAVED   /   SLOT "+to_string(slot+1));
    } else tell(err);
}
void Front::readSlot(int i) {
    Session next;
    const auto error=load(path(folder,i,page==Page::loading && backup),next);
    if (!error.empty()) { tell(error); return; }
    game=std::move(next); tape.reset(); ++audioEpoch; previousTick=limit+1; pulse=0; lastGroup=-1;
    seed=game.world.seed; rule=game.world.rule; slot=i;
    page=game.world.result==Result::live?Page::combat:Page::finished;
    focus=0; drag=false; shown={}; paused=true; stack.clear();
    tell("LOADED   /   "+hot(pause)+" TO CONTINUE");
}
void Front::choose(int i) {
    if (i<0 || i>=menu().size) return;
    focus=i;
    if (menu().labels[i]=="BACK") { back(); return; }
    switch (page) {
        case Page::home:
            visit(i==0?Page::play:i==1?Page::loading:i==2?Page::options:Page::quit); break;
        case Page::play:
            if (i==2) {
                field=std::make_unique<basin::ui::View>(folder);
                field->reset(1); visit(Page::sandbox);
            } else visit(i?Page::story:Page::setup);
            break;
        case Page::story: visit(i?Page::custom:Page::missions); break;
        case Page::missions:
            ridge=watch::ui::View{};
            ridge.reset(watch::Mode(i),seed);
            visit(Page::ridge); break;
        case Page::setup:
            if (!i) begin();
            else if (i==1) {
                switch (rule) {
                    case Rule::classic: rule=Rule::modern; break;
                    case Rule::modern: rule=Rule::octile; break;
                    case Rule::octile: rule=Rule::drive; break;
                    case Rule::drive: rule=Rule::cardinal; break;
                    case Rule::cardinal: rule=Rule::classic; break;
                }
            } else if (i==2) seed=seed%100+1;
            else { art.enabled=!art.enabled; art.reset(); }
            break;
        case Page::loading:
            if (i==3) { backup=!backup; preview(); }
            else readSlot(i);
            break;
        case Page::saving: writeSlot(i); break;
        case Page::options: case Page::sound: case Page::keys: case Page::moreKeys:
        case Page::video: case Page::confirm: settings(i); break;
        case Page::pause:
            if (!i) { back(); paused=false; }
            else visit(i==1?Page::saving:i==2?Page::loading:i==3?Page::options:
                       i==4?Page::help:i==5?Page::restart:Page::abandon);
            break;
        case Page::finished:
            if (!i) begin();
            if (i==1) replay();
            if (i==2) { page=Page::home; stack.clear(); focus=0; }
            if (i==3) visit(Page::quit);
            break;
        case Page::quit: running=false; break;
        case Page::abandon: page=Page::home; stack.clear(); focus=0; tape.reset(); break;
        case Page::restart: begin(); break;
        default: break;
    }
}
void Front::action(int which) {
    if (tape) return;
    if (game.orders.size()>=maxOrders) { tell("ORDER LIMIT REACHED"); return; }
    const auto mask=game.selected;
    bool ok=false;
    switch (which) {
        case 0: ok=game.send(Order::train); break;
        case 1: ok=game.send(Order::automatic); break;
        case 2: ok=game.send(Order::assault,mask); break;
        case 3: ok=game.send(Order::hold,mask); break;
        case 4: ok=game.send(Order::cancel); break;
        default: return;
    }
    if (ok && which==4 && game.world.config().installments) { tell("LAST ORDER CANCELLED"); return; }
    if (ok) tell(which==0?"VEHICLE QUEUED":which==1?"FACTORY MODE CHANGED":
                 which==2?"ADVANCE ON EAST HQ":which==3?"HOLD GROUND":"ORDER REFUNDED");
    else tell(which==0?(game.world.config().installments?"QUEUE FULL":"CHECK CREDITS AND QUEUE"):which==4?"QUEUE EMPTY":"SELECT VEHICLES FIRST");
}
void Front::replay() {
    ++audioEpoch; previousTick=limit+1; pulse=0; lastGroup=-1;
    if (tape) {
        game=std::move(*tape);
        tape.reset(); paused=true; shown={};
        page=game.world.result==Result::live?Page::combat:Page::finished;
        focus=0;
        return;
    }
    if (!game.world.tick) { tell("NO RECORDING YET"); return; }
    tape=std::move(game);
    game=Session(tape->world.rule,tape->world.seed); game.speed=tape->speed;
    page=Page::combat; paused=false; shown={}; drag=false; until=0;
}
bool Front::consumeTime(Uint64& debt) {
    if (!rate()) return false;
    // The accumulator counts elapsed nanoseconds times 60. Five pulses
    // span one 60 Hz tick and 24 span one 80 ms sandbox update. Consume
    // fractional ticks too, so interpolation never runs past a step and
    // then snaps forward on the following frame.
    if (page==Page::sandbox) {
        constexpr Uint64 pulseCost=200000000;
        const int n=int(std::min<Uint64>(5,debt/pulseCost));
        if (!n) return false;
        field->tick(n);
        debt-=n*pulseCost;
    } else {
        if (debt<1000000000) return false;
        tick();
        debt-=1000000000;
    }
    return true;
}
void Front::tick() {
    if (page==Page::sandbox) { field->tick(); return; }
    if (page==Page::ridge) { ridge.tick(); return; }
    if (page!=Page::combat || paused) return;
    previousTick=game.world.tick;
    previous=game.world.units;
    if (tape) {
        const bool valid=game.playbackFrame(*tape);
        if (!valid || game.world.tick==tape->world.tick) {
            const auto ok=valid && game.playbackFrame(*tape);
            replay(); tell(ok?"REPLAY VERIFIED":"REPLAY MISMATCH");
        }
        return;
    }
    game.advance();
    highlight&=game.world.live();
    if (game.world.result!=Result::live) { paused=true; page=Page::finished; focus=0; drag=false; until=0; }
}
int Front::rate() const {
    if (page==Page::sandbox) return field->rate();
    if (page==Page::ridge)
        return !ridge.paused && ridge.sim.outcome()==watch::Outcome::active?ridge.speed:0;
    return page==Page::combat && !paused?game.speed:0;
}

void Front::event(const SDL_Event& e) {
    if (e.type==SDL_EVENT_QUIT) { running=false; return; }
    if (page==Page::sandbox) {
        if (e.type==SDL_EVENT_RENDER_DEVICE_RESET) {
            field->art=basin::ui::Art{};
            if (field->playback) field->playback->art=basin::ui::Art{};
        }
        SDL_Event input=e;
        if (e.type==SDL_EVENT_KEY_DOWN) {
            for (int i=0;i<bindCount;++i) if (prefs.key[i]==e.key.key) {
                input.key.key=defaults[i]; break;
            }
        }
        field->event(input);
        if (field->exitRequested) { field.reset(); back(); }
        return;
    }
    if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) {
        rebind=-1;
        if (page==Page::confirm) cancelPreview();
    }
    if (rebind>=0) {
        if (e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat) bind(e.key.key);
        return;
    }
    if (page==Page::ridge) {
        if (e.type==SDL_EVENT_KEY_DOWN && e.key.key==SDLK_ESCAPE) { back(); return; }
        ridge.event(e);
        return;
    }
    if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) { paused=true; drag=false; shown={}; return; }
    if (e.type==SDL_EVENT_WINDOW_RESIZED || e.type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        shown={}; drag=false;
    }
    const bool key=e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat;
    const bool down=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN;
    const bool up=e.type==SDL_EVENT_MOUSE_BUTTON_UP;
    const bool motion=e.type==SDL_EVENT_MOUSE_MOTION;
    if (!key && !down && !up && !motion) return;
    const SDL_Keycode k=key?e.key.key:0;
    if (motion) mouse={e.motion.x,e.motion.y};
    if (down || up) mouse={e.button.x,e.button.y};
    if (page!=Page::combat) {
        const auto n=menu().size;
        if (k==SDLK_ESCAPE) {
            if (page==Page::confirm) cancelPreview();
            else if (page==Page::home) visit(Page::quit);
            else if (page==Page::finished) choose(2);
            else back();
            return;
        }
        if (k==prefs.key[replayKey] && page==Page::finished) { replay(); return; }
        if (k==SDLK_UP) focus=(focus+n-1)%n;
        if (k==SDLK_DOWN) focus=(focus+1)%n;
        if (k==SDLK_RETURN) { choose(focus); return; }
        if (mouse.x>=mx && mouse.x<mx+mw && (motion || down)) {
            for (int i=0;i<n;++i) if (mouse.y>=my+i*pitch && mouse.y<my+i*pitch+mh) {
                focus=i;
                if (down && e.button.button==SDL_BUTTON_LEFT && e.button.clicks<=1) choose(i);
                break;
            }
        }
        return;
    }
    if (k==SDLK_ESCAPE) {
        if (tape) replay();
        else { paused=true; visit(Page::pause); }
        return;
    }
    if (k==prefs.key[pause]) paused=!paused;
    if (k==prefs.key[rateKey]) game.speed=game.speed==4?1:game.speed*2;
    if (k==prefs.key[replayKey]) { replay(); return; }
    if (tape) return;
    if (key) {
        if (k==prefs.key[saveKey]) writeSlot(slot);
        if (k==prefs.key[loadKey]) readSlot(slot);
        if (k==prefs.key[selectAll]) game.selected=game.world.live();
        for (int i=0;i<5;++i) if (k==prefs.key[i]) action(i);
        if (k>=SDLK_0 && k<=SDLK_9) {
            const int index=int((k-SDLK_0+9)%10);
            auto& g=game.teams[index];
            if (e.key.mod&SDL_KMOD_CTRL) {
                if (!game.selected) { tell("SELECT VEHICLES FIRST"); return; }
                g.assign(game.world,game.selected); lastGroup=-1;
                tell("GROUP "+std::to_string(k-SDLK_0)+" SAVED");
            } else if (auto picked=g.members(game.world)) {
                const auto now=SDL_GetTicks();
                if (lastGroup==index && now-groupAt<=Uint64(prefs.repeat)) {
                    pulse=now+1200; highlight=picked;
                    tell("LOCATED GROUP "+std::to_string(k-SDLK_0));
                }
                lastGroup=index; groupAt=now;
                game.selected=((e.key.mod&SDL_KMOD_SHIFT) || prefs.addKeys)?game.selected|picked:picked;
            } else tell("GROUP EMPTY");
        }
        return;
    }
    if (down) {
        const Cell aim=at(mouse.x,mouse.y);
        if (e.button.button==SDL_BUTTON_RIGHT) {
            drag=false;
            if (aim==off) return;
            if (aim==hq[1]) { action(2); return; }
            const bool more=(SDL_GetModState()&SDL_KMOD_SHIFT)!=0;
            if (game.orders.size()>=maxOrders) { tell("ORDER LIMIT REACHED"); return; }
            if (more) for (int i=0;i<capacity;++i) {
                const auto& a=game.world.units[i];
                if ((game.selected&(1u<<i)) && a.pending==int(a.route.size())) {
                    tell("WAYPOINT QUEUE FULL"); return;
                }
            }
            if (!game.send(more?Order::append:Order::move,game.selected,aim))
                tell(game.selected?"UNREACHABLE TILE":"SELECT VEHICLES FIRST");
            else tell(more?"WAYPOINT ADDED":"MOVE ORDERED");
            return;
        }
        if (e.button.button!=SDL_BUTTON_LEFT) return;
        if (aim!=off) {
            pressSerial=0;
            for (const auto& m:shown)
                if (m.serial && std::hypot(m.p.x-mouse.x,m.p.y-mouse.y)<=21) pressSerial=m.serial;
            drag=true; press=mouse; append=(SDL_GetModState()&SDL_KMOD_SHIFT)!=0;
        } else if (mouse.x>=panelX && mouse.x<1406) {
            for (int i=0;i<5;++i) {
                float b=actionY+i*56.f;
                if (mouse.y>=b && mouse.y<b+48) { action(i); return; }
            }
            if (mouse.y>=700 && mouse.y<750) { paused=true; visit(Page::pause); }
        }
    }
    if (up && drag && e.button.button==SDL_BUTTON_LEFT) {
        drag=false;
        Word mask=0;
        const bool click=std::hypot(press.x-mouse.x,press.y-mouse.y)<5;
        for (int i=0;i<capacity;++i) {
            const auto& m=shown[i];
            if (!m.serial || m.serial!=game.world.units[i].serial || !game.world.units[i].active()) continue;
            if (click) {
                if (pressSerial==m.serial) mask=1u<<i;
            } else if (m.p.x>=std::min(press.x,mouse.x) && m.p.x<=std::max(press.x,mouse.x) &&
                       m.p.y>=std::min(press.y,mouse.y) && m.p.y<=std::max(press.y,mouse.y)) mask|=1u<<i;
        }
        if (click && mask && e.button.clicks==2) mask=game.world.live();
        game.selected=append?(click?game.selected^mask:game.selected|mask):mask;
    }
}
}

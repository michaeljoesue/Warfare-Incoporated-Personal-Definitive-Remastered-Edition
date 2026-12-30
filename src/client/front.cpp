#include "front.hpp"
#include "canvas.hpp"
#include <algorithm>
#include <cmath>
#include <tuple>
#include <stdexcept>

namespace wi::ui {
using std::to_string;
void Front::tell(std::string s) { note=std::move(s); until=SDL_GetTicks()+2100; }
void Front::visit(Page dest) {
    stack.emplace_back(page,focus);
    page=dest; focus=0; until=0;
    if (dest==Page::replays) {
        library=basin::ui::listReplays(folder);
        libraryPage=0;
    }
    if (dest==Page::skirmish) {
        if (setup.legacy) setup={Mode::skirmish};
        previewMap(setup.map);
    }
    if (dest==Page::loading || dest==Page::saving) { backup=false; survey(); }
}
void Front::back() {
    if (stack.empty()) return;
    std::tie(page,focus)=stack.back();
    stack.pop_back();
    until=0;
}
// The layout is 1440 by 900 units or more. Windows says how large things
// should look, and whatever room is then left shows more of the map.
void Front::fit(SDL_Renderer* r) {
    int w=0,h=0;
    require(SDL_GetRenderOutputSize(r,&w,&h));
    if (w<1 || h<1) return;
    constexpr int dw=basin::ui::designW,dh=basin::ui::designH;
    most=std::min(w/float(dw),h/float(dh));
    const float system=window?std::max(.5f,SDL_GetWindowDisplayScale(window)):1.f;
    const float wanted=prefs.size?prefs.size/100.f:system*1.25f;
    const float density=std::min(most,wanted);
    const int lw=std::max(dw,int(std::lround(w/density))),lh=std::max(dh,int(std::lround(h/density)));
    const basin::ui::Screen now{float(lw),float(lh),w/float(lw)};
    int cw=0,ch=0; SDL_RendererLogicalPresentation mode{};
    if (!SDL_GetRenderLogicalPresentation(r,&cw,&ch,&mode) || cw!=lw || ch!=lh || mode!=SDL_LOGICAL_PRESENTATION_STRETCH)
        require(SDL_SetRenderLogicalPresentation(r,lw,lh,SDL_LOGICAL_PRESENTATION_STRETCH));
    screen=now;
    if (field) { field->fit(now); if (field->playback) field->playback->fit(now); }
}
std::filesystem::path Front::file(int i,bool old) const {
    return folder/("match-"+to_string(i+1)+(old?".sav.bak":".sav"));
}
void Front::survey() {
    for (int i=0;i<slotCount;++i) {
        Match m;
        const auto path=file(i,backup);
        if (!read(path,m)) {
            auto error=basin::ui::saveReadError(path,"EMPTY SLOT");
            slots[i]=error=="INCOMPATIBLE SAVE VERSION"?"INCOMPATIBLE VERSION":
                     error=="SAVE FILE DAMAGED"?"DAMAGED":error;
            continue;
        }
        const int seconds=m.world.ticks*2/25;
        slots[i]=m.title()+"   "+to_string(seconds/60)+(seconds%60<10?":0":":")+to_string(seconds%60);
    }
}
bool Front::save(int i) {
    if (!field || field->fromFile || field->playback || field->match.free() || !write(file(i),field->match)) { tell("SAVE FAILED"); return false; }
    slot=i; return true;
}
void Front::enter() {
    if (prepared) {
        field->art=std::move(prepared->art);
        field->ground=std::move(prepared->terrain);
        field->lighting7.scene=std::move(prepared->lights.scene);
        prepared.reset();
    }
    review.options.resetSession();hasReference=false;capture=0;lastFrame=0;frameTimes.clear();
    field->bindings=prefs.key;
    field->biome=field->match.free() || field->match.setup.legacy?biome:basin::ui::Biome(field->match.setup.map);
    field->fit(screen);
    page=Page::field; focus=0; until=0;
    stack={{Page::home,0}};
}
void Front::leave() {
    review.options.resetSession();
    hasReference=false; capture=0; lastFrame=0; frameTimes.clear();
    if (field && basin::ui::Relight::specialists && field->art.tried &&
        !field->art.badFiles() && !SDL_getenv("WI_LAZY_FIELD")) {
        field->lighting7.discardTimeline();
        field->art.nightMasks.clear();
        prepared=std::make_unique<FieldResources>();
        prepared->art=std::move(field->art);
        prepared->terrain=std::move(field->ground);
        prepared->lights.scene=std::move(field->lighting7.scene);
    }
    field.reset();
    page=Page::home; focus=0; stack.clear(); until=0;
}
bool Front::load(int i,bool old) {
    Match m;
    if (!read(file(i,old),m)) {
        const auto path=file(i,old);
        tell(basin::ui::saveReadError(path,"NO SAVED GAME THERE"));
        return false;
    }
    auto next=std::make_unique<basin::ui::View>(folder);
    if (field) next->art=field->art;
    next->fit(screen); next->adopt(std::move(m)); next->speed=prefs.speed;
    field=std::move(next); slot=i; setup=field->match.setup;
    enter();
    field->tell("LOADED   /   "+hot(pause)+" TO CONTINUE");
    return true;
}
void Front::start(const Setup& wanted) {
    Setup s=wanted;
    // Every battle runs its own way. The number is kept with the save.
    s.seed=fixedSeed?fixedSeed:int(SDL_GetTicksNS()/1000%1000000)+1;
    auto next=std::make_unique<basin::ui::View>(folder);
    if (field) next->art=field->art;
    next->fit(screen);
    if (s.legacy) { s.map=s.map==4?1:0; s.legacy=false; }
    if (const auto* err=s.problem()) { tell(err); return; }
    try { next->adopt(Match::begin(s,installedMaps())); }
    catch (const std::exception&) { tell("MAP MISSING OR INVALID"); return; }
    next->speed=prefs.speed;
    field=std::move(next);
    // The quick save goes to the first free slot, so nothing is lost to it.
    std::error_code error;
    for (int i=0;i<slotCount;++i) if (!std::filesystem::exists(file(i),error)) { slot=i; break; }
    enter();
    field->tell(duelObjective);
}
void Front::sandbox(bool saved) {
    auto next=std::make_unique<basin::ui::View>(folder);
    next->fit(screen); next->reset(1);
    if (saved && !next->restore(backup)) { tell(next->sandboxReadError(backup)); return; }
    next->speed=prefs.speed;
    field=std::move(next);
    enter();
}
void Front::playArchive(int index) {
    auto next=std::make_unique<basin::ui::View>(folder);
    next->bindings=prefs.key;
    next->fit(screen);
    if (!next->loadReplay(library[index].file) || !next->beginReplay()) {
        tell("REPLAY DAMAGED OR INCOMPATIBLE"); return;
    }
    field=std::move(next);
    page=Page::field;
}
void Front::choose(int i) {
    const auto rows=menu();
    if (i<0 || i>=int(rows.size())) return;
    focus=i;
    if (rows[i]=="BACK") { back(); return; }
    switch (page) {
        case Page::home: visit(i==0?Page::play:i==1?Page::loading:i==2?Page::options:i==3?Page::replays:Page::quit); break;
        case Page::replays:
            if (rows[i]=="NEXT PAGE" || rows[i]=="PREVIOUS PAGE") {
                libraryPage+=rows[i]=="NEXT PAGE"?1:-1;
                focus=0;
            } else playArchive(libraryPage*perPage+i);
            break;
        case Page::play:
            if (i==3) sandbox(false);
            else visit(i==0?Page::skirmish:i==1?Page::story:Page::custom);
            break;
        case Page::skirmish: lobbySelect(i); break;
        case Page::loading:
            if (i<slotCount) load(i,backup);
            else if (i==slotCount) sandbox(true);
            else { backup=!backup; survey(); }
            break;
        case Page::saving:
            if (save(i)) { back(); tell("SAVED   /   SLOT "+to_string(i+1)); }
            break;
        case Page::paused:
            if (i==0) { back(); field->paused=false; }
            if (i==1) visit(Page::saving);
            if (i==2) visit(Page::loading);
            if (i==3) visit(Page::options);
            if (i==4) {
                back();
                // The close key is on the replay tape. Record the corresponding
                // open action too, exactly as when entering via the keyboard.
                SDL_Event guide{}; guide.type=SDL_EVENT_KEY_DOWN; guide.key.key=SDLK_F1;
                field->event(guide);
            }
            if (i==5) visit(Page::restart);
            if (i==6) visit(Page::abandon);
            break;
        case Page::finished: {
            const auto& m=field->match;
            const auto again=m.setup;
            if (i==0) start(again);
            else if (i==1) back();
            else if (i==2) {
                if (field->beginReplay()) back();
                else tell("NO COMPLETE REPLAY");
            } else leave();
            break;
        }
        case Page::restart: { const auto again=field->match.setup; start(again); break; }
        case Page::abandon: leave(); break;
        case Page::quit: running=false; break;
        case Page::story: case Page::custom: case Page::field: break;
        default: settings(i);
    }
}
bool Front::consumeTime(Uint64& debt) {
    if (!rate()) return false;
    // The accumulator counts elapsed nanoseconds times 60. Five pulses
    // span one 60 Hz tick and 24 span one 80 ms update. Consume
    // fractional ticks too, so interpolation never runs past a step and
    // then snaps forward on the following frame.
    constexpr Uint64 pulseCost=200000000;
    const int n=int(std::min<Uint64>(5,debt/pulseCost));
    if (!n) return false;
    tick(n);
    debt-=n*pulseCost;
    return true;
}
void Front::tick(int pulses) {
    if (!field || page!=Page::field) return;
    field->tick(pulses);
    if (field->wish!=basin::ui::View::none || (field->fromFile && !field->playback)) handleFieldRequest();
}
void Front::handleFieldRequest() {
    using View=basin::ui::View;
    const auto wish=std::exchange(field->wish,View::none);
    if (field->fromFile) {
        if (!field->playback) {
            tell(field->message);
            field.reset();
            page=Page::replays;
        }
        return;
    }
    if (wish==View::leaveField) { leave(); visit(Page::play); focus=3; return; }
    if (wish==View::openMenu) {
        field->paused=true;
        visit(field->world.result?Page::finished:Page::paused);
        if (page==Page::finished && !field->autoSaved && field->hasReplay()) {
            field->autoSaved=field->saveReplay();
            tell(field->autoSaved?"REPLAY SAVED   /   MAIN MENU > REPLAYS":"REPLAY SAVE FAILED");
        }
    }
    if (wish==View::quickSave && save(slot)) field->tell("SAVED   /   SLOT "+to_string(slot+1));
    else if (wish==View::quickSave) field->tell("SAVE FAILED");
    if ((wish==View::quickLoad || wish==View::quickBackup) && !load(slot,wish==View::quickBackup))
        field->tell(note=="NO SAVED GAME THERE"?"NO SAVED GAME IN SLOT "+to_string(slot+1):note);
}
void Front::event(const SDL_Event& e) {
    if (e.type==SDL_EVENT_QUIT) { running=false; return; }
    if (e.type==SDL_EVENT_RENDER_DEVICE_RESET) prepared.reset();
    if (e.type==SDL_EVENT_RENDER_DEVICE_RESET && field) {
        field->art=basin::ui::Art{};
        field->lighting={};
        field->lighting7.scene.reset();
        field->ground={};
        if (field->playback) {
            field->playback->art=basin::ui::Art{};
            field->playback->lighting={};
            field->playback->lighting7.scene.reset();
            field->playback->ground={};
        }
    }
    if (renderPanel) { panelEvent(e); return; }
    if (page==Page::field && e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat &&
        (e.key.mod&SDL_KMOD_CTRL) && e.key.key==SDLK_F8 && !field->help && !field->report &&
        !field->confirm && !field->leave && !field->probe && !field->drag && !field->brush &&
        !field->grabbing && !field->scrolling && !field->scrubbing && field->seekGoal<0) {
        openPanel(); return;
    }
    if (page==Page::field) {
        field->bindings=prefs.key;
        SDL_Event input=e;
        if (e.type==SDL_EVENT_KEY_DOWN) {
            // Display choices don't belong to orders, saves or the replay tape.
            if (e.key.key==SDLK_F8 && (e.key.mod&SDL_KMOD_SHIFT) && !field->report && !field->help &&
                !field->leave && !field->confirm) {
                if (!e.key.repeat) {
                    prefs.lighting=basin::ui::nextLighting(prefs.lighting);
                    storePrefs();
                    auto& viewer=field->playback?*field->playback:*field;
                    viewer.tell(std::string("LIGHTING   /   ")+basin::ui::modeLabel(prefs.lighting));
                    if (field->playback) tell(viewer.message);
                }
                return;
            }
            if (e.key.key==prefs.key[barsKey] && !field->report && !field->help && !field->leave && !field->confirm) {
                if (!e.key.repeat) {
                    prefs.alwaysBars=!prefs.alwaysBars;
                    storePrefs();
                    auto& viewer=field->playback?*field->playback:*field;
                    viewer.tell(prefs.alwaysBars?"HP BARS   /   ALWAYS":"HP BARS   /   SELECTED, HOVERED OR DAMAGED");
                }
                return;
            }
            const auto it=std::find(prefs.key.begin(),prefs.key.end(),e.key.key);
            if (it!=prefs.key.end()) input.key.key=defaults[it-prefs.key.begin()];
            else if (std::find(defaults.begin(),defaults.end(),e.key.key)!=defaults.end())
                input.key.key=SDLK_UNKNOWN; // unbound defaults cannot fire twice
        }
        field->event(input);
        if (!field->fromFile) biome=field->biome;
        handleFieldRequest();
        return;
    }
    if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) {
        rebind=-1;
        return;
    }
    const bool key=e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat;
    if (rebind>=0) {
        if (key) bind(e.key.key);
        return;
    }
    if (page==Page::skirmish) { lobbyEvent(e); return; }
    const int n=int(menu().size());
    if (key) {
        const auto k=e.key.key;
        if (k==SDLK_ESCAPE) {
            if (page==Page::home) visit(Page::quit);
            else back();
        }
        if (k==SDLK_UP) focus=(focus+n-1)%n;
        if (k==SDLK_DOWN) focus=(focus+1)%n;
        if (k==SDLK_RETURN) choose(focus);
        return;
    }
    const bool down=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN;
    if (!down && e.type!=SDL_EVENT_MOUSE_MOTION) return;
    const float x=down?e.button.x:e.motion.x,y=(down?e.button.y:e.motion.y)-std::floor((screen.h-basin::ui::designH)/2);
    if (x<mx || x>=mx+mw) return;
    for (int i=0;i<n;++i) if (y>=my+i*pitch && y<my+i*pitch+mh) {
        focus=i;
        if (down && e.button.button==SDL_BUTTON_LEFT && e.button.clicks<=1) choose(i);
        break;
    }
}
}

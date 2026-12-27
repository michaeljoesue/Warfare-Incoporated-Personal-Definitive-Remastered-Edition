#include "basin_view.hpp"
#include <algorithm>
#include <cmath>

namespace wi::basin::ui {
bool View::beginReplay() {
    if (!hasReplay() || playback || spectator) return false;
    auto v=std::make_unique<View>(folder);
    v->spectator=true; v->rules=rules;
    v->bindings=bindings;
    v->match=*anchor;
    v->side=initialSide; v->selected=initialSelection; v->preset=preset;
    v->cam=cam; v->screen=screen;
    v->art=art; v->ground=ground; v->showArt=showArt; v->biome=biome;
    if (fromFile) v->home();
    playback=std::move(v);
    checkpoints.clear();
    cursor=0; livePhase=phase; phase=0; paused=true; replayOk=false;
    replaySpeed=1; viewSide=seekGoal=-1; fullVision=replayPaused=scrubbing=false;
    grabbing=scrolling=false;
    if (unversioned) startProbe(Rules::vision);
    return true;
}
void View::endReplay(bool complete) {
    replayOk=complete && cursor==tape.size() && playback->match==match;
    probe.reset(); playback.reset(); checkpoints.clear();
    paused=true; phase=livePhase; scrubbing=false; seekGoal=-1;
    tell(!complete?"REPLAY STOPPED":replayOk?"REPLAY VERIFIED":"REPLAY MISMATCH   /   ORIGINAL PRESERVED");
}

// Cache the interpreter as well as the simulation. An order can span a
// checkpoint (a drag, an armed placement tool, a group or a modal prompt).
// Never cache render resources, the viewer camera or the live file handles.
void View::copyPosition(const View& a,View& b) {
    b.lighting7.marks=a.lighting7.marks;
    b.match=a.match; b.side=a.side; b.selected=a.selected; b.groups=a.groups;
    b.tab=a.tab; b.page=a.page; b.tool=a.tool; b.rotation=a.rotation; b.brush=a.brush;
    b.directive=a.directive; b.assault=a.assault; b.pressed=a.pressed;
    b.drag=a.drag; b.startX=a.startX; b.startY=a.startY; b.confirm=a.confirm;
    b.report=a.report; b.help=a.help; b.leave=a.leave; b.mapSlot=a.mapSlot;
    b.alerts=a.alerts; b.paused=a.paused;
    b.voices.clear(); b.struckUntil=b.until=0; b.subTick=0;
}
void View::replayInputs(View& copy,std::size_t& index) const {
    while (index<tape.size() && tape[index].time==copy.world.ticks) {
        const auto& cmd=tape[index++];
        // Resolve input on the original screen while keeping the spectator
        // pointer, viewport and camera independent from the recording.
        auto camera=copy.cam; auto seat=copy.screen;
        const float mx=copy.x,my=copy.y;
        copy.subTick=cmd.subTick;
        copy.cam=cmd.cam; copy.screen=cmd.screen;
        copy.recordedGrid=true;
        copy.process(cmd.event,cmd.modifiers);
        copy.recordedGrid=false;
        copy.cam=camera; copy.screen=seat; copy.x=mx; copy.y=my;
    }
    copy.paused=false; copy.until=0;
}
void View::startProbe(Rules candidate) {
    probe=std::make_unique<View>(folder);
    probe->spectator=true;
    probe->rules=candidate;
    probe->bindings=bindings;
    probe->preset=preset;
    probe->screen=screen;
    probe->cam=playback->cam;
    copyPosition(*playback,*probe);
}
void View::pumpProbe() {
    // The visible field stays at the anchor. All inputs, including those on
    // the last tick, must produce the entire saved endpoint. Never patch the
    // result or fall through to a newer model on failure.
    const auto start=SDL_GetTicksNS();
    while (probe) {
        replayInputs(*probe,probe->cursor);
        if (probe->world.ticks==world.ticks) {
            const auto candidate=probe->rules;
            if (probe->cursor==tape.size() && probe->match==match) {
                rules=playback->rules=candidate;
                unversioned=false;
                probe.reset();
                return;
            }
            if (candidate==Rules::original) {
                endReplay(false);
                tell("REPLAY RULES MISMATCH   /   ORIGINAL PRESERVED");
                return;
            }
            startProbe(Rules(int(candidate)-1));
        } else {
            probe->step();
            probe->voices.clear();
        }
        if (SDL_GetTicksNS()-start>=8000000) return;
    }
}
void View::replayTick() {
    if (probe) { pumpProbe(); return; }
    auto& copy=*playback;
    replayInputs(copy,cursor);
    if (copy.world.ticks>=world.ticks) { endReplay(true); return; }
    copy.step();
    const int now=copy.world.ticks;
    if ((now-anchor->world.ticks)%375==0 && now<world.ticks &&
        std::none_of(checkpoints.begin(),checkpoints.end(),[&](const auto& p){return p->world.ticks==now;})) {
        if (checkpoints.size()==12) checkpoints.erase(checkpoints.begin());
        auto point=std::make_unique<View>(folder);
        copyPosition(copy,*point);
        point->cursor=cursor;
        checkpoints.push_back(std::move(point));
    }
}
void View::jumpTo(int tick) {
    seekGoal=std::clamp(tick,anchor->world.ticks,world.ticks);
    phase=0;
}
// Seeking uses the very same input and tick path as normal playback.
// Bound each slice so the window still responds during a long jump.
void View::pumpSeek() {
    if (!playback || seekGoal<0 || scrubbing) return;
    auto& copy=*playback;
    const View* best=nullptr;
    for (const auto& p:checkpoints) if (p->world.ticks<=seekGoal &&
        (!best || p->world.ticks>best->world.ticks)) best=p.get();
    if (copy.world.ticks>seekGoal || (best && best->world.ticks>copy.world.ticks)) {
        if (best) { copyPosition(*best,copy); cursor=best->cursor; }
        else {
            View origin(folder);
            origin.match=*anchor; origin.side=initialSide; origin.selected=initialSelection;
            copyPosition(origin,copy); cursor=0;
        }
    }
    const auto start=SDL_GetTicksNS();
    while (copy.world.ticks<seekGoal) {
        replayTick();
        if (SDL_GetTicksNS()-start>=8000000) break;
    }
    copy.voices.clear(); copy.subTick=0;
    if (copy.world.ticks==seekGoal) seekGoal=-1;
}
void View::replayInput(const SDL_Event& e) {
    auto& v=*playback;
    if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) {
        replayPaused=true; scrubbing=v.grabbing=v.scrolling=false; seekGoal=-1;
        return;
    }
    if (e.type==SDL_EVENT_KEY_DOWN && e.key.repeat && (e.key.mod&SDL_KMOD_SHIFT)) return;
    const bool key=e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat;
    const auto k=key?e.key.key:0;
    const bool down=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button==SDL_BUTTON_LEFT;
    const bool up=e.type==SDL_EVENT_MOUSE_BUTTON_UP && e.button.button==SDL_BUTTON_LEFT;
    const float mx=down || up?e.button.x:0,my=down || up?e.button.y:0;
    const float foot=screen.h-designH;
    auto hit=[&](float left,float top,float widthPx,float heightPx) {
        return down && mx>=left && mx<left+widthPx && my>=top && my<top+heightPx;
    };
    if (k==SDLK_ESCAPE || k==SDLK_F5 || hit(24,20,40,48) || hit(1264+shift(),20,152,48)) {
        endReplay(false); return;
    }
    if (probe) return;
    if (scrubbing && (up || e.type==SDL_EVENT_MOUSE_MOTION)) {
        const float u=up?mx:e.motion.x;
        const double ratio=std::clamp((u-24.)/(screen.w-48.),0.,1.);
        jumpTo(anchor->world.ticks+int(std::lround(ratio*(world.ticks-anchor->world.ticks))));
        if (up) scrubbing=false;
        return;
    }
    if (hit(24,foot+806,screen.w-48,35)) {
        scrubbing=true;
        const double ratio=(mx-24.)/(screen.w-48.);
        jumpTo(anchor->world.ticks+int(std::lround(ratio*(world.ticks-anchor->world.ticks))));
        return;
    }
    const bool shiftKey=key && (e.key.mod&SDL_KMOD_SHIFT);
    const int here=seekGoal<0?v.world.ticks:seekGoal;
    auto bottom=[&](float left,float w){return hit(left,foot+850,w,36);};
    if (k==SDLK_SPACE || bottom(24,140)) replayPaused=!replayPaused;
    else if (k==SDLK_TAB || bottom(172,88)) replaySpeed=replaySpeed==8?1:replaySpeed*2;
    else if (k==SDLK_PERIOD || bottom(268,96)) {
        replayPaused=true; phase=0;
        if (seekGoal>=0) jumpTo(here+1); else replayTick();
    } else if (k==SDLK_0 || bottom(372,100)) jumpTo(anchor->world.ticks);
    else if ((shiftKey && k==SDLK_LEFT) || bottom(480,88)) jumpTo(here-125);
    else if ((shiftKey && k==SDLK_RIGHT) || bottom(576,88)) jumpTo(here+125);
    else if (k==SDLK_F2 || hit(panel+shift(),144,344,48)) {
        viewSide=viewSide<0?(v.side+1)%v.world.sides():(viewSide+1)%v.world.sides();
        if (viewSide==v.side) viewSide=-1;
        const int baseId=v.world.first(watching(),hq);
        if (auto* yard=v.world.get(baseId)) v.center(yard->pos);
    } else if (k==SDLK_F4 || hit(panel+shift(),202,344,48)) fullVision=!fullVision;
    else if (k==SDLK_F10 || hit(panel+shift(),260,344,48)) v.biome=biome=nextBiome(biome);
    else if (k==SDLK_HOME && viewSide>=0) {
        if (auto* yard=v.world.get(v.world.first(watching(),hq))) v.center(yard->pos);
    } else v.look(e);
}
}

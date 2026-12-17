#include "scene.hpp"
#include "wi/quicksave.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace wi::client {
Scene::Scene(Grid grid, bool multi) : sim(std::move(grid)) {
    const auto& map = sim.world().map();
    if (map.width() != 30 || map.height() != 17 || !map.passable(beaconA) || !map.passable(beaconB))
        throw std::invalid_argument("Expected the T01 canyon map");
    view.map = {map.width(), map.height()};
    if (multi) squad.emplace(map);
}

Rect Scene::pixels(Rect box) const {
    return {left + box.left*scale, top + box.top*scale, box.width*scale, box.height*scale};
}
Point Scene::screen(Point world) const {
    return {view.content.left + (world.x - view.origin.x)*view.pixelsPerCell,
            view.content.top + (world.y - view.origin.y)*view.pixelsPerCell};
}
bool Scene::over(Rect box) const {
    const Rect b = pixels(box);
    const double x = cursor.x*view.dpi.x - b.left, y = cursor.y*view.dpi.y - b.top;
    return valid && x >= 0 && x < b.width && y >= 0 && y < b.height;
}
void Scene::resize(int w, int h, int pw, int ph, Nanoseconds now) {
    sim.clock.rebase(now);
    cancelInput();
    valid = false;
    if (w <= 0 || h <= 0 || pw <= 0 || ph <= 0) return;
    const double zoom = view.pixelsPerCell > 0 ? view.pixelsPerCell / (36*scale) : 1;
    scale = std::min(pw/1280.0, ph/720.0);
    left = (pw - 1280*scale)*0.5;
    top = (ph - 720*scale)*0.5;
    view.content = pixels(board);
    view.dpi = {double(pw)/w, double(ph)/h};
    view.pixelsPerCell = 36*scale*zoom;
    if (auto v = viewport::constrain(view)) { view = *v; valid = true; }
}

void Scene::pan(double x, double y) {
    view.origin.x += x / view.pixelsPerCell;
    view.origin.y += y / view.pixelsPerCell;
    view = viewport::constrain(view).value();
}
void Scene::zoom(Point at, double factor) {
    const double size = std::clamp(view.pixelsPerCell*factor,36*scale,144*scale);
    if (auto next = viewport::zoomAt(view,at,size)) view = *next;
}
void Scene::home() {
    cancelPan();
    view.pixelsPerCell = 36*scale;
    view.origin = {};
    dragging = false;
}

void Scene::columnTrial(Nanoseconds now) {
    if (!squad) return;
    roster=traffic::column;
    trial(true,true,now);
}

void Scene::march(Nanoseconds now) {
    if (!squad) return;
    cancelInput();
    home();
    sim.reset(now);
    notice.clear();
    rejected.reset();
    roster=traffic::size;
    view.pixelsPerCell=36*scale*2.125;
    view.origin={0,2.3};
    status=squad->march(sim.world().map())?"PLANNING":"NO PLAN";
}

void Scene::trial(bool enabled,bool crossing,Nanoseconds now,std::optional<bool> foot) {
    if (!squad) return;
    cancelInput();
    home();
    sim.reset(now);
    notice.clear();
    rejected.reset();
    const auto& map=sim.world().map();
    const bool ok=enabled?squad->deploy(map,roster,crossing,foot.value_or(squad->infantry()))
                         :squad->mode(map,false);
    status=ok?(crossing?"PLANNING":"READY"):"NO PLAN";
}

void Scene::order(Cell target, bool append) {
    if (squad && !squad->selection()) { status = "SELECT"; return; }
    const auto response = squad ? squad->order(sim.world().map(),target,append) : sim.order(target);
    rejected.reset();
    switch (response) {
    case Result::accepted:
        orderTick_ = sim.world().tick();
        completedMoves = 0;
        status = fleet()?"PLANNING":"EN ROUTE";
        break;
    case Result::already_there: completedMoves = 0; status = fleet()?"PLANNING":"ON SITE"; break;
    case Result::unreachable:
        rejected=target;
        status=fleet() && fleet()->state()==traffic::State::limit?"NO PLAN":"NO ROUTE";
        break;
    case Result::outside:
    case Result::blocked: rejected = target; status = "BLOCKED"; break;
    }
}
void Scene::stop() {
    if (squad) squad->stop();
    else sim.stop();
    rejected.reset();
    completedMoves = 0;
    status = "STOPPED";
}
void Scene::checkpoint(bool save,bool previous,Nanoseconds now) {
    TrialView camera{view.origin,view.pixelsPerCell/(36*scale),smooth};
    auto result=save?QuickSave::write(saveDirectory,sim,*squad,camera)
                    :QuickSave::read(saveDirectory,sim,*squad,camera,now,previous);
    // Read a previous trial when no new slot exists. Never rotate its files.
    if (!save && result==SaveResult::missing && saveDirectory.filename()=="T03.30")
        result=QuickSave::read(saveDirectory.parent_path()/"T03.7",sim,*squad,camera,now,previous);
    noticeUntil=now+2'500'000'000ULL;
    noticeError=result!=SaveResult::ok;
    if (noticeError) {
        switch (result) {
        case SaveResult::missing: notice=previous?"NO BACKUP":"NO SAVE"; break;
        case SaveResult::damaged: notice="DAMAGED SAVE"; break;
        case SaveResult::incompatible: notice="INCOMPATIBLE SAVE"; break;
        default: notice=save?"SAVE FAILED":"LOAD FAILED"; break;
        }
        return;
    }
    if (!save) {
        cancelInput();
        cursor={-1,-1};
        fast=sim.clock.fast();
        roster=squad->slots();
        smooth=camera.smooth;
        view.origin=camera.origin;
        view.pixelsPerCell=camera.zoom*36*scale;
        if (auto adjusted=viewport::constrain(view)) view=*adjusted;
        else home();
        completedMoves=0;
        rejected.reset();
        const auto* plan=squad->dispatch();
        if (plan->pending()) status="PLANNING";
        else if (plan->failed()) { status="NO PLAN"; rejected=plan->target(); }
        else if (fleet()->state()==traffic::State::held) status="HOLD";
        else status=(fleet()->state()==traffic::State::moving || squad->finishingStride())?"EN ROUTE":"READY";
    }
    notice=save?"SAVED":previous?"BACKUP LOADED":"LOADED";
    notice+="   TICK "+std::to_string(sim.world().tick());
}

FrameStep Scene::update(Nanoseconds now) {
    if (now>=noticeUntil) notice.clear();
    const auto n = sim.world().remaining();
    const auto frame = sim.update(now);
    if (squad) {
        moveCamera(now);
        squad->advance(frame);
        if (const auto* plan=fleet()) {
            const auto state=plan->state();
            const auto* work=squad->dispatch();
            if (work->pending()) status="PLANNING";
            else if (work->failed()) {
                rejected=work->target();
                status="NO PLAN";
            }
            else if (state==traffic::State::held) status="HOLD";
            else if (state==traffic::State::limit) status="NO PLAN";
            else if (state==traffic::State::ready && !squad->finishingStride() &&
                     (status=="EN ROUTE" || status=="PLANNING"))
                status="ARRIVED";
            else if (state==traffic::State::moving && (status=="HOLD" || status=="PLANNING"))
                status="EN ROUTE";
            return frame;
        }
        if (status == "EN ROUTE") {
            bool active = false;
            for (unsigned i=0;i<ux::count;++i) active |= !squad->rover(i).path.empty();
            if (!active) status = "ARRIVED";
        }
        return frame;
    }
    if (n && !sim.world().remaining()) {
        completedMoves = unsigned(sim.world().tick() - orderTick_ - (frame.steps - n));
        status = "ARRIVED";
        rejected.reset();
    }
    return frame;
}

void Scene::editBarrier(std::optional<Cell> tile,Nanoseconds now) {
    if (!fleet()) return;
    noticeUntil=now+1'800'000'000;
    noticeError=true;
    if (tile) {
        if (*tile==traffic::gate) { notice="G   TOGGLE PASS"; return; }
        switch (squad->barrier(*tile)) {
        case traffic::Edit::busy: notice="OCCUPIED OR CROSSING"; return;
        case traffic::Edit::invalid: notice="USE EXPLORED OPEN GROUND"; return;
        case traffic::Edit::removed: notice="BARRIER REMOVED"; break;
        case traffic::Edit::placed: notice="BARRIER SET"; break;
        }
    } else {
        if (!squad->clearBarriers()) { notice="NO BARRIERS"; return; }
        notice="BARRIERS CLEARED";
    }
    noticeError=false;
    rejected.reset();
    if (squad->dispatch()->pending()) status="PLANNING";
    else if (fleet()->state()==traffic::State::ready) status="READY";
}

void Scene::key(SDL_Keycode k, Nanoseconds now) {
    switch (k) {
    case SDLK_F2: switching = true; running = false; break;
    case SDLK_F4: trial(!fleet(),false,now); break;
    case SDLK_F5:
        if (fleet()) {
            roster=roster==traffic::size?traffic::convoy:traffic::size;
            trial(true,false,now);
        }
        break;
    case SDLK_X: if (fleet()) columnTrial(now); break;
    case SDLK_BACKSPACE: editBarrier({},now); break;
    case SDLK_Z:
        if (fleet()) {
            roster=traffic::size;
            trial(true,false,now,false);
            sim.clock.pause(false,now);
            order(beaconA);
            editBarrier(Cell{11,8},now);
            editBarrier(Cell{13,8},now);
            notice.clear();
        }
        break;
    case SDLK_W: if (fleet()) march(now); break;
    case SDLK_F7: if (fleet()) trial(true,false,now,!squad->infantry()); break;
    case SDLK_C:
        if (fleet()) {
            if (roster<traffic::convoy) roster=traffic::convoy;
            trial(true,true,now);
            squad->armSplit();
        }
        break;
    case SDLK_D: if (squad) trial(true,true,now); break;
    case SDLK_P: if (fleet()) squad->toggleBudget(); break;
    case SDLK_V: if (fleet() && !squad->infantry()) squad->curves=!squad->curves; break;
    case SDLK_G:
        if (fleet()) {
            if (!squad->gate()) status="GATE BUSY";
            else { rejected.reset(); status=squad->dispatch()->pending()?"PLANNING":"READY"; }
        }
        break;
    case SDLK_ESCAPE: running = false; break;
    case SDLK_SPACE: sim.clock.pause(!sim.clock.paused(),now); break;
    case SDLK_TAB: fast = !fast; sim.clock.doubleSpeed(fast,now); break;
    case SDLK_I: smooth = !smooth; break;
    case SDLK_R:
        if (fleet()) { trial(true,false,now); break; }
        sim.reset(now); rejected.reset(); completedMoves = 0;
        if (squad) { squad->reset(sim.world().map()); cancelInput(); }
        status = "READY"; home(); break;
    case SDLK_S: stop(); break;
    case SDLK_A: order(beaconA); break;
    case SDLK_B: order(beaconB); break;
    case SDLK_F: home(); break;
    case SDLK_EQUALS: case SDLK_MINUS: {
        const auto& r = view.content;
        zoom({(r.left+r.width/2)/view.dpi.x,(r.top+r.height/2)/view.dpi.y},
             k == SDLK_EQUALS ? 1.25 : 0.8);
        break;
    }
    default: break;
    }
}

void Scene::click(Uint8 button) {
    if (dragging) return;
    if (button == SDL_BUTTON_LEFT) {
        if (over(sendA)) order(beaconA);
        else if (over(sendB)) order(beaconB);
        else if (over(stopButton)) stop();
        else if (over(homeButton)) home();
        else if (auto c = viewport::minimapCell(pixels(radar),view.map,cursor,view.dpi)) {
            view.origin = {c->x+0.5 - view.content.width/(2*view.pixelsPerCell),
                           c->y+0.5 - view.content.height/(2*view.pixelsPerCell)};
            view = viewport::constrain(view).value();
        }
    } else if (auto cell = viewport::pick(view,cursor)) {
        if (button == SDL_BUTTON_RIGHT) order(*cell);
        if (button == SDL_BUTTON_MIDDLE) { dragging = true; grip_ = cursor; }
    }
}

void Scene::event(const SDL_Event& e, Nanoseconds now, SDL_Keymod mods) {
    switch (e.type) {
    case SDL_EVENT_QUIT: case SDL_EVENT_WINDOW_CLOSE_REQUESTED: running = false; return;
    case SDL_EVENT_RENDER_DEVICE_RESET: case SDL_EVENT_RENDER_TARGETS_RESET: rebuild = true; return;
    case SDL_EVENT_WINDOW_FOCUS_LOST: case SDL_EVENT_WINDOW_FOCUS_GAINED:
    case SDL_EVENT_WINDOW_MINIMIZED: case SDL_EVENT_WINDOW_RESTORED:
        if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST) focused = false;
        if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED) focused = true;
        if (e.type == SDL_EVENT_WINDOW_MINIMIZED) minimized = true;
        if (e.type == SDL_EVENT_WINDOW_RESTORED) minimized = false;
        sim.clock.focus(focused && !minimized,now);
        cancelInput();
        cursor = {-1,-1};
        return;
    case SDL_EVENT_WINDOW_MOVED: sim.clock.rebase(now); cameraTime_.reset(); return;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        if (!dragging && !selecting) cursor = {-1,-1};
        return;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button == SDL_BUTTON_MIDDLE) { dragging = false; return; }
        break;
    default: break;
    }
    if (!valid || !focused || minimized) return;
    if (squad && squadInput(e,now,mods)) return;
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN: if (!e.key.repeat) key(e.key.key,now); break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        cursor = {e.button.x,e.button.y};
        click(e.button.button);
        break;
    case SDL_EVENT_MOUSE_MOTION:
        cursor = {e.motion.x,e.motion.y};
        if (dragging) {
            pan((grip_.x-cursor.x)*view.dpi.x,(grip_.y-cursor.y)*view.dpi.y);
            grip_ = cursor;
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL: {
        cursor = {e.wheel.mouse_x,e.wheel.mouse_y};
        if (dragging || selecting || !over(board)) return;
        cancelPan();
        const double sign = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1;
        const double dy = sign*e.wheel.y;
        if (mods & SDL_KMOD_CTRL) zoom(cursor,std::pow(1.25,dy));
        else if (mods & SDL_KMOD_SHIFT) pan(-dy*72*scale,0);
        else pan(-sign*e.wheel.x*72*scale,-dy*72*scale);
        break;
    }
    default: break;
    }
}
} // namespace wi::client
